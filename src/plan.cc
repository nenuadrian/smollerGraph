#include "smollergraph/plan.h"

#include <algorithm>
#include <chrono>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"

namespace smollergraph {
namespace {

// A slot's variable, or _ and its number for a node the pattern didn't name.
std::string SlotName(const Plan& plan, int slot) {
  const std::string& variable = plan.slots[slot];
  return variable.empty() ? absl::StrCat("_", slot) : variable;
}

// A value as Cypher writes it: a string in quotes, and a number as it is.
std::string Literal(const Value& value) {
  if (const std::string* text = std::get_if<std::string>(&value)) {
    return absl::StrCat("'", *text, "'");
  }
  return ValueText(value);
}

// The name a node of the pattern has, if it gives it one, which the index can
// find.
std::optional<std::string> NameOf(const NodePattern& node) {
  for (const Property& property : node.properties) {
    const std::string* name = std::get_if<std::string>(&property.value);
    if (property.key == "name" && name != nullptr) return *name;
  }
  return std::nullopt;
}

// A slot holds both the node and the relationship followed to it. Apply
// their WHERE comparisons as soon as the slot has been filled.
void AddWhere(const Query& query, int slot, const std::string& relationship,
              Plan& plan) {
  const std::string& variable =
      relationship.empty() ? plan.slots[slot] : relationship;
  if (variable.empty()) return;
  for (const Comparison& comparison : query.where) {
    if (comparison.property.variable != variable) continue;
    plan.steps.push_back({.kind = Step::Kind::kFilter,
                          .from = slot,
                          .text = comparison.property.key,
                          .op = comparison.op,
                          .value = comparison.value,
                          .relationship = relationship});
  }
}

// Adds the filters on a node of the pattern, once the step `found` has put it
// in a slot: one for its label, one for each of its properties, and one for
// each comparison in WHERE on its variable. They come as early as they can, so
// the rows they drop are expanded no further. A seek has found the name
// already, and a label scan the label.
void AddFilters(const Query& query, const NodePattern& node, int slot,
                Step::Kind found, Plan& plan) {
  if (!node.label.empty() && found != Step::Kind::kNodeByLabelScan) {
    plan.steps.push_back({Step::Kind::kHasLabel, slot, -1, node.label});
  }
  for (const Property& property : node.properties) {
    if (found == Step::Kind::kNodeIndexSeek && property.key == "name") {
      continue;
    }
    plan.steps.push_back(
        {Step::Kind::kFilter, slot, -1, property.key, "=", property.value});
  }
  AddWhere(query, slot, {}, plan);
}

// How costly a node of the pattern is to find, when the plan starts from it:
// a name is found in the index, a label by a scan that keeps fewer rows, and
// otherwise each node in the graph is a start.
int CostToFind(const NodePattern& node) {
  if (NameOf(node)) return 0;
  if (!node.label.empty()) return 1;
  return 2;
}

// Adds a step that finds a node of the pattern, in a slot of its own: a seek
// in the index for a node with a name, a scan of a label for a node with a
// label, and otherwise a scan of all the nodes. Then come the filters on it.
// Returns its slot.
int AddFind(const Query& query, const NodePattern& node, Plan& plan) {
  plan.slots.push_back(node.variable);
  int slot = static_cast<int>(plan.slots.size()) - 1;
  if (std::optional<std::string> name = NameOf(node)) {
    plan.steps.push_back({Step::Kind::kNodeIndexSeek, -1, slot, *name});
  } else if (!node.label.empty()) {
    plan.steps.push_back({Step::Kind::kNodeByLabelScan, -1, slot, node.label});
  } else {
    plan.steps.push_back({Step::Kind::kAllNodesScan, -1, slot, ""});
  }
  AddFilters(query, node, slot, plan.steps.back().kind, plan);
  return slot;
}

// The types a step follows, joined by bars as Cypher writes them, such as
// MemberOf|AdminTo.
std::string Types(const Step& step) { return absl::StrJoin(step.types, "|"); }

// A relationship as Cypher writes it, with its arrow pointing the way it's
// followed, or with no arrow when it's followed both ways.
std::string Arrow(Direction direction, std::string_view type,
                  std::string_view variable = {}) {
  return absl::StrCat(direction == Direction::kIn ? "<-[" : "-[", variable, ":",
                      type, direction == Direction::kOut ? "]->" : "]-");
}

// Each slot holds the node and the relationship that led to it. A seek
// or a scan finds its node without following a relationship.
struct Row {
  std::vector<Hop> slots;
  Path path;
};

// About how many bytes a path, a row or a row of cells takes.
size_t Bytes(const Path& path) {
  return path.nodes.size() * sizeof(NodeId) +
         path.relationships.size() * sizeof(RelationshipId);
}

size_t Bytes(const Row& row) {
  return sizeof(Row) + row.slots.size() * sizeof(Hop) + Bytes(row.path);
}

// The memory and the time a run has used, against its limits.
class Budget {
 public:
  explicit Budget(const RunLimits& limits) : limits_(limits) {
    if (limits.time) deadline_ = Clock::now() + *limits.time;
  }

  void Take(size_t bytes) { held_ += bytes; }
  void Release(size_t bytes) { held_ -= bytes; }

  // Whether the run is within its limits. Each row asks, so that a step over
  // many rows stops partway.
  bool ok() const {
    return (!limits_.bytes || held_ <= *limits_.bytes) &&
           (!deadline_ || Clock::now() < *deadline_);
  }

  // The error for a run that's past a limit.
  absl::Status Error() const {
    constexpr std::string_view kAdvice =
        ", so start from a name or a label, or take fewer hops";
    if (limits_.bytes && held_ > *limits_.bytes) {
      return absl::ResourceExhaustedError(
          absl::StrCat("the query needs more than ", *limits_.bytes >> 20,
                       " MB for its rows", kAdvice));
    }
    return absl::DeadlineExceededError(absl::StrCat(
        "the query takes longer than ",
        limits_.time.value_or(std::chrono::milliseconds(0)).count(), " ms",
        kAdvice));
  }

 private:
  using Clock = std::chrono::steady_clock;
  RunLimits limits_;
  std::optional<Clock::time_point> deadline_;
  size_t held_ = 0;
};

std::optional<Value> Lookup(const Graph& graph, Hop hop, std::string_view key,
                            bool on_relationship) {
  if (on_relationship) {
    return graph.FindRelationshipProperty(hop.relationship, key);
  }
  return graph.FindProperty(hop.node, key);
}

// Adds the expands from the node in `slot` to the pattern's `node`, along
// `relationship` in `direction`, then the filters on `node`, and returns the
// slot it ends up in.
int AddExpands(const Query& query, const RelationshipPattern& relationship,
               Direction direction, const NodePattern& node, int slot,
               Plan& plan) {
  // Each hop is an expand into a slot of its own. The last hop's slot is the
  // pattern's node, and the ones before it are nodes it doesn't name.
  for (int hop = 0; hop < relationship.hops; ++hop) {
    bool last = hop == relationship.hops - 1;
    plan.slots.push_back(last ? node.variable : "");
    int to = static_cast<int>(plan.slots.size()) - 1;
    plan.steps.push_back({.kind = Step::Kind::kExpand,
                          .from = slot,
                          .to = to,
                          .direction = direction,
                          .types = relationship.types,
                          .relationship = relationship.variable});
    slot = to;
  }
  if (!relationship.variable.empty()) {
    AddWhere(query, slot, relationship.variable, plan);
  }
  AddFilters(query, node, slot, Step::Kind::kExpand, plan);
  return slot;
}

// Whether a property compares with a value as `op` says. A missing property
// is Cypher's null, which no comparison keeps. Values of different types are
// never equal, and have no order.
bool Compare(const std::optional<Value>& property, const std::string& op,
             const Value& value) {
  if (!property) return false;
  if (property->index() != value.index()) return op == "<>";
  if (op == "STARTS WITH" || op == "ENDS WITH" || op == "CONTAINS") {
    const auto* text = std::get_if<std::string>(&*property);
    if (text == nullptr) return false;
    const auto& part = std::get<std::string>(value);
    if (op == "STARTS WITH") return text->starts_with(part);
    if (op == "ENDS WITH") return text->ends_with(part);
    return text->find(part) != std::string::npos;
  }
  std::strong_ordering order = *property <=> value;
  if (op == "=") return order == 0;
  if (op == "<>") return order != 0;
  if (op == "<") return order < 0;
  if (op == "<=") return order <= 0;
  if (op == ">") return order > 0;
  return order >= 0;
}

// A projected expression's heading, also the name of a sort key.
std::string Heading(std::string_view variable, std::string_view key,
                    std::string_view function) {
  std::string name =
      key.empty() ? std::string(variable) : absl::StrCat(variable, ".", key);
  return function.empty() ? name : absl::StrCat(function, "(", name, ")");
}

bool Aggregates(const Plan& plan) {
  return std::ranges::any_of(plan.returns, [](const Column& column) {
    return column.function == "count";
  });
}

// Adds a column to the plan for each item the query returns, and returns the
// plan, or an error for an item it can't return.
absl::StatusOr<Plan> AddReturns(const Query& query, Plan plan) {
  plan.distinct = query.distinct;
  plan.limit = query.limit;
  for (const ReturnItem& item : query.returns) {
    std::string heading = Heading(item.variable, item.key, item.function);
    if (item.function == "count" && item.variable == "*") {
      plan.returns.push_back({.heading = std::move(heading),
                              .key = {},
                              .function = item.function});
      continue;
    }
    if (!query.path.empty() && item.variable == query.path) {
      // A path has no properties, so it's returned whole, or as a function
      // of it, and a shortest path counts hops, so it has no cost.
      if (!item.key.empty()) {
        return absl::InvalidArgumentError(
            absl::StrCat("the path ", item.variable, " has no properties"));
      }
      if (item.function == "cost" && query.shortest) {
        return absl::InvalidArgumentError(
            "a shortest path has no cost, as it counts hops");
      }
      plan.returns.push_back({.heading = std::move(heading),
                              .key = {},
                              .function = item.function});
      continue;
    }
    // An expand can bind two variables in its destination slot, the node
    // and the relationship it followed, even when it went backwards.
    auto found = std::find_if(
        plan.steps.begin(), plan.steps.end(), [&](const Step& step) {
          return step.to >= 0 && (plan.slots[step.to] == item.variable ||
                                  step.relationship == item.variable);
        });
    if (found == plan.steps.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no variable called ", item.variable));
    }
    bool on_relationship = found->relationship == item.variable;
    if (item.function != "count" &&
        (item.key.empty() || !item.function.empty())) {
      return absl::InvalidArgumentError(
          absl::StrCat(on_relationship ? "a relationship" : "a node",
                       " is returned by its properties, such as ",
                       item.variable, on_relationship ? ".weight" : ".name"));
    }
    plan.returns.push_back({.heading = std::move(heading),
                            .slot = found->to,
                            .key = item.key,
                            .function = item.function,
                            .on_relationship = on_relationship});
  }
  for (const OrderItem& item : query.order_by) {
    const std::string heading =
        Heading(item.property.variable, item.property.key, item.function);
    const auto column =
        std::ranges::find(plan.returns, heading, &Column::heading);
    if (column == plan.returns.end()) {
      return absl::InvalidArgumentError(
          absl::StrCat("ORDER BY needs a returned ",
                       item.function.empty()      ? "property"
                       : item.function == "count" ? "count expression"
                                                  : "path function",
                       ", not ", heading));
    }
    plan.order_by.push_back(
        {static_cast<size_t>(column - plan.returns.begin()), item.descending});
  }
  return plan;
}

// Among the types this database stores, Cypher sorts text before numbers and
// null last in ascending order. WHERE comparisons keep their separate rules.
std::strong_ordering SortOrder(const std::optional<Value>& a,
                               const std::optional<Value>& b) {
  if (!a || !b) return b.has_value() <=> a.has_value();
  if (a->index() != b->index()) {
    return std::holds_alternative<int64_t>(*a) <=>
           std::holds_alternative<int64_t>(*b);
  }
  return *a <=> *b;
}

// The projected value of one row. The count of a bare variable or * is
// one per match, because all variables in MATCH are bound. A property
// contributes only when it is present.
Cell ProjectCell(const Graph& graph, const Row& row, const Column& column) {
  if (column.function == "count") {
    bool present =
        column.key.empty() || Lookup(graph, row.slots[column.slot], column.key,
                                     column.on_relationship)
                                  .has_value();
    return {std::nullopt, int64_t{present ? 1 : 0}, {}};
  }
  if (column.slot >= 0) {
    Hop hop = row.slots[column.slot];
    return {.node = hop.node,
            .value = Lookup(graph, hop, column.key, column.on_relationship),
            .path = {},
            .relationship =
                column.on_relationship ? hop.relationship : kNoRelationship};
  }
  if (column.function == "length") {
    int64_t length = row.path.relationships.size();
    return {row.path.nodes[0], length, row.path};
  }
  if (column.function == "cost") {
    return {row.path.nodes[0], row.path.cost, row.path};
  }
  return {row.path.nodes[0], PathText(graph, row.path), row.path};
}

std::vector<Cell> Project(const Graph& graph, const Plan& plan,
                          const Row& row) {
  std::vector<Cell> cells;
  cells.reserve(plan.returns.size());
  for (const Column& column : plan.returns) {
    cells.push_back(ProjectCell(graph, row, column));
  }
  return cells;
}

size_t Bytes(const std::vector<Cell>& cells) {
  size_t bytes = sizeof(std::vector<Cell>);
  for (const Cell& cell : cells) {
    bytes += sizeof(Cell) + Bytes(cell.path);
    if (!cell.value) continue;
    const std::string* text = std::get_if<std::string>(&*cell.value);
    if (text != nullptr) bytes += text->size();
  }
  return bytes;
}

std::vector<std::optional<Value>> Values(const std::vector<Cell>& cells) {
  std::vector<std::optional<Value>> values;
  values.reserve(cells.size());
  for (const Cell& cell : cells) values.push_back(cell.value);
  return values;
}

// Aggregate by the typed values of the other returned columns, in first
// match order. As in DISTINCT, the first row supplies their origins, and a
// missing property is one shared null key. Stops early when the budget is
// spent.
std::vector<std::vector<Cell>> Aggregate(const Graph& graph, const Plan& plan,
                                         const std::vector<Row>& rows,
                                         Budget& budget) {
  std::vector<size_t> keys;
  std::vector<size_t> counts;
  keys.reserve(plan.returns.size());
  counts.reserve(plan.returns.size());
  for (size_t i = 0; i < plan.returns.size(); ++i) {
    (plan.returns[i].function == "count" ? counts : keys).push_back(i);
  }
  if (rows.empty() && keys.empty()) {
    // With no grouping columns there is one count row even on empty input.
    return {
        std::vector<Cell>(counts.size(), Cell{std::nullopt, int64_t{0}, {}})};
  }

  std::map<std::vector<std::optional<Value>>, size_t> groups;
  std::vector<std::vector<Cell>> result;
  for (const Row& row : rows) {
    if (!budget.ok()) break;
    std::vector<Cell> cells = Project(graph, plan, row);
    std::vector<std::optional<Value>> key;
    key.reserve(keys.size());
    for (size_t index : keys) key.push_back(cells[index].value);
    auto [found, added] = groups.try_emplace(std::move(key), result.size());
    if (added) {
      budget.Take(Bytes(cells));
      result.push_back(std::move(cells));
    } else {
      for (size_t index : counts) {
        std::get<int64_t>(result[found->second][index].value.value()) +=
            std::get<int64_t>(cells[index].value.value());
      }
    }
  }
  return result;
}

}  // namespace

std::string ValueText(const Value& value) {
  if (const int64_t* number = std::get_if<int64_t>(&value)) {
    return absl::StrCat(*number);
  }
  return std::get<std::string>(value);
}

absl::StatusOr<Plan> PlanQuery(const Query& query) {
  Plan plan;
  std::set<std::string_view> nodes;
  for (const NodePattern& node : query.nodes) {
    if (!node.variable.empty() && !nodes.insert(node.variable).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("the variable ", node.variable, " is on two nodes"));
    }
  }

  std::set<std::string_view> relationships;
  for (const RelationshipPattern& relationship : query.relationships) {
    const std::string& variable = relationship.variable;
    if (!variable.empty()) {
      if (relationship.hops != 1) {
        return absl::InvalidArgumentError(
            "a variable can't name a list of relationships yet");
      }
      if (nodes.contains(variable)) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the variable ", variable, " is on a node and a relationship"));
      }
      if (!relationships.insert(variable).second) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the variable ", variable, " is on two relationships"));
      }
    }
    if (relationship.hops == kAnyHops && query.path.empty()) {
      return absl::InvalidArgumentError(
          "a relationship with any number of hops needs shortestPath");
    }
  }

  for (const Comparison& comparison : query.where) {
    const std::string& variable = comparison.property.variable;
    if (!nodes.contains(variable) && !relationships.contains(variable)) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no variable called ", variable));
    }
  }

  if (!query.path.empty()) {
    if (query.relationships.size() != 1 ||
        query.relationships[0].hops != kAnyHops) {
      return absl::InvalidArgumentError(
          "a path needs two nodes, with a relationship of any number of hops "
          "between them, such as (a)-[:KNOWS*]-(b)");
    }
    const RelationshipPattern& relationship = query.relationships[0];
    // A path is a shortest one, or with a weight, a cheapest one.
    if (query.shortest == !relationship.weight.empty()) {
      return absl::InvalidArgumentError(
          "a path needs shortestPath, or WSHORTEST with a weight, not both");
    }
    // Both ends are found, each in the way that's cheapest for it, and then
    // the path between them.
    int from = AddFind(query, query.nodes[0], plan);
    int to = AddFind(query, query.nodes[1], plan);
    plan.steps.push_back({.kind = query.shortest ? Step::Kind::kShortestPath
                                                 : Step::Kind::kCheapestPath,
                          .from = from,
                          .to = to,
                          .direction = relationship.direction,
                          .weight = relationship.weight,
                          .types = relationship.types});
    return AddReturns(query, std::move(plan));
  }

  // The plan starts from the node of the pattern that's cheapest to find, the
  // first of them when there's a tie.
  size_t first = 0;
  for (size_t i = 1; i < query.nodes.size(); ++i) {
    if (CostToFind(query.nodes[i]) < CostToFind(query.nodes[first])) first = i;
  }
  AddFind(query, query.nodes[first], plan);
  // From the start, it expands to the pattern's right end, then to its left
  // end, following each relationship there from the node after it, so the
  // other way.
  int slot = 0;
  for (size_t i = first; i < query.relationships.size(); ++i) {
    slot = AddExpands(query, query.relationships[i],
                      query.relationships[i].direction, query.nodes[i + 1],
                      slot, plan);
  }
  slot = 0;
  for (size_t i = first; i > 0; --i) {
    const RelationshipPattern& relationship = query.relationships[i - 1];
    slot = AddExpands(query, relationship, Reversed(relationship.direction),
                      query.nodes[i - 1], slot, plan);
  }
  return AddReturns(query, std::move(plan));
}

Result Run(const Plan& plan, const Graph& graph) {
  return *Run(plan, graph, RunLimits{});
}

absl::StatusOr<Result> Run(const Plan& plan, const Graph& graph,
                           const RunLimits& limits) {
  Budget budget(limits);
  // A single row to begin with, with its slots still to fill.
  std::vector<Row> rows(1);
  rows.front().slots.resize(plan.slots.size(), {kNoRelationship, 0});
  bool expanded = false;
  size_t rows_bytes = 0;
  for (const Step& step : plan.steps) {
    std::vector<Row> next;
    size_t next_bytes = 0;
    auto keep = [&](const Row& row) {
      next_bytes += Bytes(row);
      budget.Take(Bytes(row));
      next.push_back(row);
    };
    for (const Row& row : rows) {
      if (!budget.ok()) return budget.Error();
      switch (step.kind) {
        case Step::Kind::kNodeIndexSeek:
          if (std::optional<NodeId> node = graph.Find(step.text)) {
            keep(row);
            next.back().slots[step.to] = {kNoRelationship, *node};
          }
          break;
        case Step::Kind::kAllNodesScan:
          for (NodeId node = 0; node < graph.node_count() && budget.ok();
               ++node) {
            keep(row);
            next.back().slots[step.to] = {kNoRelationship, node};
          }
          break;
        case Step::Kind::kNodeByLabelScan:
          for (NodeId node = 0; node < graph.node_count() && budget.ok();
               ++node) {
            if (graph.label(node) != step.text) continue;
            keep(row);
            next.back().slots[step.to] = {kNoRelationship, node};
          }
          break;
        case Step::Kind::kExpand:
          for (Hop hop : graph.Hops(row.slots[step.from].node, step.types,
                                    step.direction)) {
            if (!budget.ok()) break;
            // The first expand has nothing to check. Later ones can revisit
            // a node, but can't reuse a relationship, even in reverse.
            if (expanded &&
                std::ranges::find(row.slots, hop.relationship,
                                  &Hop::relationship) != row.slots.end()) {
              continue;
            }
            keep(row);
            next.back().slots[step.to] = hop;
          }
          break;
        case Step::Kind::kFilter:
          if (Compare(Lookup(graph, row.slots[step.from], step.text,
                             !step.relationship.empty()),
                      step.op, step.value)) {
            keep(row);
          }
          break;
        case Step::Kind::kHasLabel:
          if (graph.label(row.slots[step.from].node) == step.text) {
            keep(row);
          }
          break;
        case Step::Kind::kShortestPath:
        case Step::Kind::kCheapestPath: {
          NodeId from = row.slots[step.from].node;
          NodeId to = row.slots[step.to].node;
          PathSearch search =
              step.kind == Step::Kind::kShortestPath
                  ? ShortestPath(graph, from, to, step.types, step.direction)
                  : CheapestPath(graph, from, to, step.types, step.direction,
                                 step.weight);
          if (search.path) {
            keep(row);
            next.back().path = *std::move(search.path);
            next_bytes += Bytes(next.back().path);
            budget.Take(Bytes(next.back().path));
          }
          break;
        }
      }
    }
    if (step.kind == Step::Kind::kExpand) expanded = true;
    // Before the release, which could hide that the last row was cut short.
    if (!budget.ok()) return budget.Error();
    rows = std::move(next);
    budget.Release(rows_bytes);
    rows_bytes = next_bytes;
  }

  Result result;
  for (const Column& column : plan.returns) {
    result.columns.push_back(column.heading);
  }
  if (plan.limit == 0) return result;
  std::set<std::vector<std::optional<Value>>> seen;
  auto add = [&](std::vector<Cell> cells) {
    // DISTINCT keeps the first of rows that return the same values.
    if (plan.distinct && !seen.insert(Values(cells)).second) return;
    budget.Take((plan.distinct ? 2 : 1) * Bytes(cells));
    result.rows.push_back(std::move(cells));
  };
  if (Aggregates(plan)) {
    // All matching rows contribute before DISTINCT, sorting and LIMIT.
    for (auto& cells : Aggregate(graph, plan, rows, budget)) {
      add(std::move(cells));
    }
  } else {
    for (const Row& row : rows) {
      const bool full = plan.order_by.empty() && plan.limit &&
                        result.rows.size() >= *plan.limit;
      if (full || !budget.ok()) break;
      add(Project(graph, plan, row));
    }
  }
  if (!budget.ok()) return budget.Error();
  if (!plan.order_by.empty()) {
    std::stable_sort(result.rows.begin(), result.rows.end(),
                     [&](const auto& a, const auto& b) {
                       for (const SortKey& key : plan.order_by) {
                         auto order = SortOrder(a[key.column].value,
                                                b[key.column].value);
                         if (order != 0) {
                           return key.descending ? order > 0 : order < 0;
                         }
                       }
                       return false;
                     });
  }
  if (plan.limit && *plan.limit < result.rows.size()) {
    result.rows.resize(static_cast<size_t>(*plan.limit));
  }
  return result;
}

absl::StatusOr<Result> Execute(const Graph& graph, std::string_view text) {
  absl::StatusOr<Query> query = Parse(text);
  if (!query.ok()) return query.status();
  if (query->explain) {
    return absl::InvalidArgumentError(
        "EXPLAIN asks for the plan, which PlanQuery and Explain give");
  }
  absl::StatusOr<Plan> plan = PlanQuery(*query);
  if (!plan.ok()) return plan.status();
  return Run(*plan, graph);
}

std::string Explain(const Plan& plan) {
  std::string text;
  for (const Step& step : plan.steps) {
    switch (step.kind) {
      case Step::Kind::kNodeIndexSeek:
        absl::StrAppend(&text, "NodeIndexSeek (", SlotName(plan, step.to),
                        " {name: '", step.text, "'})\n");
        break;
      case Step::Kind::kAllNodesScan:
        absl::StrAppend(&text, "AllNodesScan (", SlotName(plan, step.to),
                        ")\n");
        break;
      case Step::Kind::kNodeByLabelScan:
        absl::StrAppend(&text, "NodeByLabelScan (", SlotName(plan, step.to),
                        ":", step.text, ")\n");
        break;
      case Step::Kind::kExpand:
        absl::StrAppend(&text, "Expand (", SlotName(plan, step.from), ")",
                        Arrow(step.direction, Types(step), step.relationship),
                        "(", SlotName(plan, step.to), ")\n");
        break;
      case Step::Kind::kFilter:
        absl::StrAppend(&text, "Filter ",
                        step.relationship.empty() ? SlotName(plan, step.from)
                                                  : step.relationship,
                        ".", step.text, " ", step.op, " ", Literal(step.value),
                        "\n");
        break;
      case Step::Kind::kHasLabel:
        absl::StrAppend(&text, "Filter ", SlotName(plan, step.from), ":",
                        step.text, "\n");
        break;
      case Step::Kind::kShortestPath:
        // A star after the types, as the path has any number of hops.
        absl::StrAppend(&text, "ShortestPath (", SlotName(plan, step.from), ")",
                        Arrow(step.direction, Types(step) + "*"), "(",
                        SlotName(plan, step.to), ")\n");
        break;
      case Step::Kind::kCheapestPath:
        absl::StrAppend(
            &text, "CheapestPath (", SlotName(plan, step.from), ")",
            Arrow(step.direction,
                  absl::StrCat(Types(step), "* WSHORTEST(", step.weight, ")")),
            "(", SlotName(plan, step.to), ")\n");
        break;
    }
  }
  if (Aggregates(plan)) absl::StrAppend(&text, "EagerAggregation\n");
  std::vector<std::string> headings;
  headings.reserve(plan.returns.size());
  for (const Column& column : plan.returns) headings.push_back(column.heading);
  absl::StrAppend(&text, plan.distinct ? "Return DISTINCT " : "Return ",
                  absl::StrJoin(headings, ", "), "\n");
  if (!plan.order_by.empty()) {
    std::vector<std::string> keys;
    keys.reserve(plan.order_by.size());
    for (const SortKey& key : plan.order_by) {
      keys.push_back(absl::StrCat(headings[key.column],
                                  key.descending ? " DESC" : " ASC"));
    }
    absl::StrAppend(&text, "Sort ", absl::StrJoin(keys, ", "), "\n");
  }
  if (plan.limit) absl::StrAppend(&text, "Limit ", *plan.limit, "\n");
  return text;
}

}  // namespace smollergraph

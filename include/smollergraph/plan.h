#ifndef SMOLLERGRAPH_PLAN_H_
#define SMOLLERGRAPH_PLAN_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"
#include "smollergraph/graph.h"
#include "smollergraph/parser.h"
#include "smollergraph/query.h"

namespace smollergraph {

// One step of a plan. A plan works on rows, which have a slot for each node
// of the pattern, and each step turns the rows it's given into the rows for
// the next step. The steps take their names from Neo4j's plans.
struct Step {
  enum class Kind {
    // A row for the node named `text`, in slot `to`, found in the index.
    kNodeIndexSeek,
    // A row for each node in the graph, in slot `to`.
    kAllNodesScan,
    // A row for each node with the label `text`, in slot `to`. With no index
    // on labels, it reads each node's record to find them.
    kNodeByLabelScan,
    // For each row, a row for each node that a relationship of any of the
    // `types` goes to from the node in slot `from`, in slot `to`, or comes
    // from, when its direction is in.
    kExpand,
    // The rows whose node or relationship in slot `from` has a property
    // `text` that compares with `value` as `op` says.
    kFilter,
    // The rows whose node in slot `from` has the label `text`.
    kHasLabel,
    // For each row, a shortest path from the node in slot `from` to the node
    // in slot `to`, along relationships of any of the `types`, and no row when
    // there's no path.
    kShortestPath,
    // The same for a cheapest path, whose relationships' `weight` adds up to
    // the least.
    kCheapestPath,
  };
  Kind kind;
  int from = -1;
  int to = -1;
  std::string text{};
  // A filter's operator, and the value it compares with.
  std::string op = "=";
  Value value{};
  // Which of its node's relationships an expand or a path follows.
  Direction direction = Direction::kOut;
  // The property a cheapest path adds up.
  std::string weight{};
  // The relationship types an expand or a path follows.
  std::vector<std::string> types{};
  // The variable of the relationship an expand finds or a filter tests.
  std::string relationship{};
};

// A column of what a plan returns: its heading, such as b.name, p or
// length(p), and the property of a node or relationship in a slot. With no
// slot it returns the row's path, its length or its cost. A count column
// counts each row or the rows whose property in its slot is present.
struct Column {
  std::string heading;
  int slot = -1;
  std::string key;
  std::string function;
  // Read the relationship an expand followed to this slot.
  bool on_relationship = false;
};

// One key of ORDER BY, resolved to its column in the projected rows.
struct SortKey {
  size_t column;
  bool descending;
};

// How to answer a query: where to start, and where to go from there.
struct Plan {
  std::vector<Step> steps;
  // The pattern's variable for each slot, or nothing for a node it didn't
  // give one.
  std::vector<std::string> slots;
  // What it returns, a column at a time, in order.
  std::vector<Column> returns;
  bool distinct = false;
  std::vector<SortKey> order_by;
  std::optional<uint64_t> limit;
};

// Plans a query, starting from the node of its pattern that's cheapest to
// find, or for a shortest path, finding both its nodes, and then the path.
// Returns an error when the query compares or returns a variable its pattern
// doesn't have, reuses a variable, or has a pattern it can't plan.
absl::StatusOr<Plan> PlanQuery(const Query& query);

// The plan's steps, a line each, in the order they run, as EXPLAIN shows them.
std::string Explain(const Plan& plan);

// A property and the node it belongs to, or for a relationship property,
// the relationship and the node reached along it. A missing property gives
// Cypher's null. A path or a function of it comes with its first node.
// An aggregate cell has no originating node or relationship.
struct Cell {
  std::optional<NodeId> node;
  std::optional<Value> value;
  Path path;
  RelationshipId relationship = kNoRelationship;
};

// What a query returns: a row for each match of its pattern, or each group
// if it aggregates, with a cell for each column.
struct Result {
  std::vector<std::string> columns;
  std::vector<std::vector<Cell>> rows;
};

// A value as sg query prints it: a number in digits, and a string as it is.
std::string ValueText(const Value& value);

// What a run may use, for a server that answers people it doesn't know.
struct RunLimits {
  // The memory its rows take at once, estimated from their contents.
  std::optional<size_t> bytes;
  std::optional<std::chrono::milliseconds> time;
};

// Runs a plan on a graph, a step at a time, each on all of the rows at once.
Result Run(const Plan& plan, const Graph& graph);

// The same, and stops with an error once the run is past a limit.
absl::StatusOr<Result> Run(const Plan& plan, const Graph& graph,
                           const RunLimits& limits);

// Parses, plans and runs a query in our subset of Cypher on a graph, in one
// call, as Kùzu's connection does with execute. Returns the parser's or the
// planner's error for a query it can't run, and an error for a query with
// EXPLAIN in front, as that asks for the plan, which PlanQuery and Explain
// give.
absl::StatusOr<Result> Execute(const Graph& graph, std::string_view text);

}  // namespace smollergraph

#endif  // SMOLLERGRAPH_PLAN_H_

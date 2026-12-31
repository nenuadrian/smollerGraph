#ifndef SMOLLERGRAPH_PARSER_H_
#define SMOLLERGRAPH_PARSER_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"
#include "smollergraph/graph.h"

namespace smollergraph {

// A node in a pattern, such as (a:Animal {name: 'Red fox'}). Its variable,
// its label and its properties are all optional: () matches any node, and
// gives it no variable.
struct NodePattern {
  std::string variable;
  std::string label;
  std::vector<Property> properties;
};

// The hops of a relationship written with a star and no number, such as
// -[:KNOWS*]-, which stands for any number of them.
inline constexpr int kAnyHops = 0;

// A relationship from a node in a pattern to the next one, such as -[:EATS]->,
// or -[:EATS*2]->, which is two of them in a row. One written <-[:EATS]- goes
// the other way, from the next node to this one, and one written -[:EATS]-,
// with no arrow, goes either way.
struct RelationshipPattern {
  // Its types: a relationship of any of them matches.
  std::vector<std::string> types;
  int hops = 1;
  // Which way to follow it from the node before it: out, in when it's written
  // with its arrow on the left, or both with no arrow.
  Direction direction = Direction::kOut;
  // The property a cheapest path adds up, as in -[:KNOWS* WSHORTEST(weight)]-,
  // which is how Kùzu writes it.
  std::string weight;
  // The name of a single relationship, such as r in -[r:KNOWS]->.
  std::string variable{};
};

// A node's or relationship's property, such as a.name or r.weight.
struct PropertyLookup {
  std::string variable;
  std::string key;
};

// A comparison in WHERE, such as b.weight_g < 1000: a property, an operator,
// which is one of =, <>, <, <=, >, >=, STARTS WITH, ENDS WITH or CONTAINS,
// and a value.
struct Comparison {
  PropertyLookup property;
  std::string op;
  Value value;
};

// What a query returns in a column: a variable's property, such as b.name,
// or with no key, a path's variable, such as p, which returns the path, or a
// function of the path: length(p), how many relationships it has, or cost(p),
// what its weights add up to. count() counts matching rows, or the rows
// whose named property is present. Its variable is "*" for count(*).
struct ReturnItem {
  std::string variable;
  std::string key;
  std::string function;
};

// A returned expression to sort by, such as a.weight_g, length(p) or count(a).
struct OrderItem {
  PropertyLookup property;
  bool descending = false;
  // The lookup names a path or count argument for a function. Its key may
  // be a property of the argument to count().
  std::string function{};
};

// A query in our subset of Cypher, such as
//   MATCH (a {name: 'Red fox'})-[:EATS]->(b) WHERE b.weight_g < 1000
//   RETURN DISTINCT b.name
// with EXPLAIN in front of it to ask for its plan. Relationship i joins node i
// to node i + 1.
struct Query {
  bool explain = false;
  // The path's variable, for a pattern written as p = shortestPath(...),
  // which asks for a shortest path between its two nodes, or as p = (...),
  // for a cheapest path.
  std::string path;
  bool shortest = false;
  std::vector<NodePattern> nodes;
  std::vector<RelationshipPattern> relationships;
  // The comparisons in WHERE, joined by AND, so a row has to pass them all.
  std::vector<Comparison> where;
  bool distinct = false;
  // What it returns, in order.
  std::vector<ReturnItem> returns;
  std::vector<OrderItem> order_by;
  // At most this many result rows, after aggregation, DISTINCT and ORDER BY.
  std::optional<uint64_t> limit;
};

// Reads a query. Returns an error that says what's wrong and where, when it
// isn't one our subset has.
absl::StatusOr<Query> Parse(std::string_view text);

// Reads properties as Cypher writes them, in braces, such as
// {legs: 4, diet: 'omnivore'}, with a string or a whole number for each key.
absl::StatusOr<std::vector<Property>> ParseProperties(std::string_view text);

}  // namespace smollergraph

#endif  // SMOLLERGRAPH_PARSER_H_

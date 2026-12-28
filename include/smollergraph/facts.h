#ifndef SMOLLERGRAPH_FACTS_H_
#define SMOLLERGRAPH_FACTS_H_

#include <istream>
#include <string>

#include "absl/status/status.h"
#include "smollergraph/graph.h"

namespace smollergraph {

// Reads facts into `graph`, one a line, written as Cypher patterns such as
// (Red fox)-[:EATS]->(Rabbit), or a node on its own, such as (Rabbit). A node
// can have a label after a colon, and nodes and relationships can have
// properties in braces, as in (Rabbit:Animal {legs: 4}). Blank lines and lines
// starting with # are skipped. At the first bad fact it stops and reports
// the line number (starting at 1), the reason and the original line.
absl::Status LoadFacts(std::istream& in, Graph& graph);

}  // namespace smollergraph

#endif  // SMOLLERGRAPH_FACTS_H_

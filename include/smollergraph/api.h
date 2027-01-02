#ifndef SMOLLERGRAPH_API_H_
#define SMOLLERGRAPH_API_H_

#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"
#include "smollergraph/graph.h"
#include "smollergraph/limits.h"

namespace smollergraph {

// What sg serve answers with, as JSON. It's kept apart from HTTP, so the tests
// can check it without a server.

// Returns `text` as a JSON string: in quotes, with quotes, backslashes and
// control characters escaped.
std::string JsonString(std::string_view text);

// Returns properties as a JSON object, with a field for each key.
std::string PropertiesJson(const std::vector<Property>& properties);

// Returns an error's message as JSON, for the UI to show.
std::string ErrorJson(std::string_view message);

// Returns a few of the graph's names that start with `prefix`, in order, for
// the UI to suggest.
std::string NamesJson(const Graph& graph, std::string_view prefix);

// Returns node `id`'s record as it's kept on disk: the label, the page, the
// offset in the page and the bytes, then the chains of relationships out and
// in, newest first, each with properties, the node at the other end and
// where it's kept, and the chain of properties, newest first, each with where
// it's kept. An id the graph doesn't have is an error.
absl::StatusOr<std::string> NodeJson(const Graph& graph, std::string_view id);

// Parses, plans and runs a query in our subset of Cypher, from a request. It
// answers with the columns and up to kMaxRows rows. Each cell pairs a
// `value` with the id of the source, `relationship` for a relationship
// property and `id` for a node or the first node of a path. Aggregate cells
// have only a value, with no origin to draw. The page draws
// up to kMaxDrawn nodes, including each node of a path and both ends of a
// returned relationship, with the relationships between them and their
// properties. The answer says how long the query took and how many pages it
// read. After EXPLAIN, it gives the plan. A query it can't run, or that goes
// past `limits`, gives an error.
inline constexpr size_t kMaxRows = 1000;
// How many of the most similar nodes the page draws.
inline constexpr size_t kSimilar = 10;
inline constexpr size_t kMaxDrawn = 500;
absl::StatusOr<std::string> QueryJson(const Graph& graph, std::string_view text,
                                      const RunLimits& limits = {});

// Returns the kSimilar nodes whose embeddings are most like node `id`'s, the
// most alike first, each with the name, the label and the cosine. An id the
// graph doesn't have is an error, and so is a graph without embeddings.
absl::StatusOr<std::string> SimilarJson(const Graph& graph,
                                        std::string_view id);

}  // namespace smollergraph

#endif  // SMOLLERGRAPH_API_H_

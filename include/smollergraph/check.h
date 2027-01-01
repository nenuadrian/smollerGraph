#ifndef SMOLLERGRAPH_CHECK_H_
#define SMOLLERGRAPH_CHECK_H_

#include <string>

#include "absl/status/status.h"

namespace smollergraph {

// Checks that the graph's relationship chains and name index agree with its
// nodes. Reads existing files only and returns the location of the first error.
absl::Status CheckGraph(const std::string& path);

}  // namespace smollergraph

#endif  // SMOLLERGRAPH_CHECK_H_

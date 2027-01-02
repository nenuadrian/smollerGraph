#ifndef SMOLLERGRAPH_LIMITS_H_
#define SMOLLERGRAPH_LIMITS_H_

#include <chrono>
#include <cstddef>
#include <optional>

namespace smollergraph {

// What a run may use, for a server that answers people it doesn't know.
struct RunLimits {
  // The memory the rows take at once, estimated from their contents.
  std::optional<size_t> bytes;
  std::optional<std::chrono::milliseconds> time;
};

}  // namespace smollergraph

#endif  // SMOLLERGRAPH_LIMITS_H_

#include "smollergraph/check.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "smollergraph/graph.h"
#include "smollergraph/name_index.h"
#include "smollergraph/pager.h"
#include "smollergraph/record_file.h"

namespace smollergraph {
namespace {

// Graph::Open and Pager::Open create missing files. A check instead opens
// only for input and returns errors, even for a short page or a bad header.
class InputPages {
 public:
  absl::Status Open(const std::filesystem::path& path) {
    name_ = path.filename().string();
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
      return absl::NotFoundError(absl::StrCat(name_, ": not a regular file"));
    }
    file_.open(path, std::ios::binary | std::ios::ate);
    std::streamoff size = file_.tellg();
    if (size < 0) {
      return absl::UnavailableError(absl::StrCat("can't read ", name_));
    }
    if (static_cast<uint64_t>(size) % kPageSize != 0) {
      return absl::DataLossError(
          absl::StrCat(name_, ": incomplete page ", size / kPageSize));
    }
    pages_ = static_cast<uint64_t>(size) / kPageSize;
    return absl::OkStatus();
  }

  uint64_t size() const { return pages_; }

  template <typename T>
  absl::Status Read(PageId id, T& value) {
    static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= kPageSize);
    file_.seekg(static_cast<std::streamoff>(id) * kPageSize);
    if (id >= pages_ ||
        !file_.read(reinterpret_cast<char*>(&value), sizeof(value))) {
      return absl::DataLossError(absl::StrCat(name_, ": can't read page ", id));
    }
    return absl::OkStatus();
  }

 private:
  std::ifstream file_;
  std::string name_;
  uint64_t pages_ = 0;
};

template <typename Record>
absl::Status ReadRecords(const std::filesystem::path& path,
                         std::vector<Record>& records) {
  InputPages pages;
  if (auto status = pages.Open(path); !status.ok()) {
    return status;
  }
  if (pages.size() == 0) return absl::OkStatus();  // No append yet.
  uint32_t count;
  if (auto status = pages.Read(0, count); !status.ok()) {
    return status;
  }
  constexpr uint32_t per_page = RecordFile<Record>::kPerPage;
  if (pages.size() !=
      1 + (static_cast<uint64_t>(count) + per_page - 1) / per_page) {
    return absl::DataLossError(absl::StrCat(path.filename().string(),
                                            " header: record count ", count,
                                            " doesn't match the file length"));
  }
  records.resize(count);
  for (size_t i = 0; i < records.size(); i += per_page) {
    Page page;
    if (auto status = pages.Read(RecordFile<Record>::PageOf(i), page);
        !status.ok()) {
      return status;
    }
    std::memcpy(records.data() + i, page.data(),
                sizeof(Record) * std::min<size_t>(per_page, count - i));
  }
  return absl::OkStatus();
}

absl::Status CheckChains(const std::vector<NodeRecord>& nodes,
                         const std::vector<RelationshipRecord>& rels,
                         bool outgoing) {
  std::vector<bool> seen(rels.size());
  const char* chain = outgoing ? "outgoing" : "incoming";
  for (NodeId n = 0; n < nodes.size(); ++n) {
    RelationshipId id = outgoing ? nodes[n].first_out : nodes[n].first_in;
    const char* file = "nodes";
    uint32_t source = n;
    while (id != kNoRelationship) {
      if (id >= rels.size()) {
        return absl::DataLossError(absl::StrCat(
            file, " record ", source, ": ", chain,
            " link to relationships record ", id, " is out of range"));
      }
      const auto& rel = rels[id];
      if ((outgoing ? rel.from : rel.to) != n) {
        return absl::DataLossError(absl::StrCat("relationships record ", id,
                                                ": wrong endpoint in ", chain,
                                                " chain of nodes record ", n));
      }
      if (seen[id]) {
        return absl::DataLossError(
            absl::StrCat(file, " record ", source, ": ", chain,
                         " chain cycles back to relationships record ", id));
      }
      seen[id] = true;
      file = "relationships";
      source = id;
      id = outgoing ? rel.next_out : rel.next_in;
    }
  }
  auto missing = std::find(seen.begin(), seen.end(), false);
  if (missing != seen.end()) {
    return absl::DataLossError(absl::StrCat("relationships record ",
                                            missing - seen.begin(),
                                            ": not in its ", chain, " chain"));
  }
  return absl::OkStatus();
}

absl::Status IndexError(PageId page, const std::string& message) {
  return absl::DataLossError(absl::StrCat("names page ", page, ": ", message));
}

}  // namespace

absl::Status NameIndex::Check(const std::string& path,
                              const std::vector<std::string_view>& node_names) {
  InputPages pages;
  if (auto status = pages.Open(path); !status.ok()) {
    return status;
  }
  Header header;
  if (auto status = pages.Read(0, header); !status.ok()) {
    return status;
  }
  if (header.pages != pages.size() || header.pages < 2) {
    return IndexError(0, "page count doesn't match the index");
  }
  // Visit leaves in search order, carrying the separator that names the first
  // key of each right subtree. Never use Find on an unchecked tree.
  struct Subtree {
    PageId id;
    PageId parent;
    std::optional<std::string> minimum;
    uint32_t depth;
  };
  std::vector<Subtree> todo{{header.root, 0, std::nullopt, 0}};
  std::vector<bool> visited(header.pages);
  visited[0] = true;
  std::vector<bool> indexed(node_names.size());
  std::optional<std::string_view> last_name;
  std::optional<uint32_t> leaf_depth;
  PageId last_leaf = 0;
  PageId next_leaf = 0;
  while (!todo.empty()) {
    Subtree tree = std::move(todo.back());
    todo.pop_back();
    if (tree.id == 0 || tree.id >= header.pages || visited[tree.id]) {
      return IndexError(tree.parent,
                        absl::StrCat("invalid or repeated child ", tree.id));
    }
    visited[tree.id] = true;
    Node node;
    if (auto status = pages.Read(tree.id, node); !status.ok()) {
      return status;
    }
    if (node.leaf > 1 || node.count > kEntries ||
        (node.count == 0 && !(node.leaf && tree.id == header.root))) {
      return IndexError(tree.id, "invalid page kind or entry count");
    }
    for (uint32_t i = 0; i < node.count; ++i) {
      if (NameOf(node.entries[i]).size() > kMaxName) {
        return IndexError(
            tree.id, absl::StrCat("record ", i, " has an unterminated name"));
      }
    }
    if (!node.leaf) {
      for (uint32_t i = node.count; i > 0; --i) {
        const Entry& entry = node.entries[i - 1];
        todo.push_back(
            {entry.value, tree.id, std::string(NameOf(entry)), tree.depth + 1});
      }
      todo.push_back(
          {node.first, tree.id, std::move(tree.minimum), tree.depth + 1});
      continue;
    }

    if (last_leaf != 0 && next_leaf != tree.id) {
      return IndexError(last_leaf, absl::StrCat("next leaf is ", next_leaf,
                                                ", expected ", tree.id));
    }
    if ((leaf_depth && *leaf_depth != tree.depth) ||
        (tree.minimum && *tree.minimum != NameOf(node.entries[0]))) {
      return IndexError(tree.id, "leaf doesn't match its parent");
    }
    last_leaf = tree.id;
    next_leaf = node.next;
    leaf_depth = tree.depth;
    for (uint32_t i = 0; i < node.count; ++i) {
      const Entry& entry = node.entries[i];
      auto name = NameOf(entry);
      if (entry.value >= node_names.size() || node_names[entry.value] != name) {
        return IndexError(
            tree.id, absl::StrCat("record ", i, " disagrees with nodes record ",
                                  entry.value));
      }
      if (indexed[entry.value] || (last_name && *last_name >= name)) {
        return IndexError(
            tree.id, absl::StrCat("record ", i,
                                  " repeats a node or is out of name order"));
      }
      indexed[entry.value] = true;
      last_name = node_names[entry.value];
    }
  }
  if (next_leaf != 0) return IndexError(last_leaf, "last leaf has a next link");
  auto orphan = std::find(visited.begin(), visited.end(), false);
  if (orphan != visited.end()) {
    return IndexError(orphan - visited.begin(), "not reachable from the root");
  }
  auto missing = std::find(indexed.begin(), indexed.end(), false);
  if (missing != indexed.end()) {
    return absl::DataLossError(absl::StrCat(
        "nodes record ", missing - indexed.begin(), ": missing from names"));
  }
  return absl::OkStatus();
}

absl::Status CheckGraph(const std::string& path) {
  const std::filesystem::path dir(path);
  std::vector<NodeRecord> nodes;
  std::vector<RelationshipRecord> rels;
  if (auto s = ReadRecords(dir / "nodes", nodes); !s.ok()) {
    return s;
  }
  if (auto s = ReadRecords(dir / "relationships", rels); !s.ok()) {
    return s;
  }
  for (bool outgoing : {true, false}) {
    if (auto s = CheckChains(nodes, rels, outgoing); !s.ok()) {
      return s;
    }
  }
  std::vector<std::string_view> names;
  names.reserve(nodes.size());
  for (const auto& node : nodes) {
    size_t size = strnlen(node.name, sizeof(node.name));
    if (size == sizeof(node.name)) {
      return absl::DataLossError(
          absl::StrCat("nodes record ", names.size(), ": unterminated name"));
    }
    names.emplace_back(node.name, size);
  }
  return NameIndex::Check((dir / "names").string(), names);
}

}  // namespace smollergraph

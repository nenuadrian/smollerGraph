#include "smollergraph/check.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <string>

#include "gtest/gtest.h"
#include "smollergraph/graph.h"
#include "smollergraph/record_file.h"

namespace smollergraph {
namespace {

class CheckTest : public ::testing::Test {
 protected:
  void SetUp() override {
    path_ = std::filesystem::path(::testing::TempDir()) /
            ("sg_check_" + std::to_string(std::random_device()()));
    owns_path_ = std::filesystem::create_directory(path_);
    ASSERT_TRUE(owns_path_);
    Graph graph;
    ASSERT_TRUE(graph.Open(path_.string()).ok());
    NodeId a = graph.AddNode("A");
    NodeId b = graph.AddNode("B");
    graph.AddRelationship(a, "T", b);
    graph.AddRelationship(a, "T", b);
    graph.AddRelationship(a, "T", a);
  }

  void TearDown() override {
    if (owns_path_) std::filesystem::remove_all(path_);
  }

  template <class Record>
  void WriteField(const char* file, uint32_t id, size_t offset,
                  uint32_t value) {
    std::fstream out(path_ / file,
                     std::ios::in | std::ios::out | std::ios::binary);
    ASSERT_TRUE(out);
    out.seekp(static_cast<std::streamoff>(RecordFile<Record>::PageOf(id)) *
                  kPageSize +
              RecordFile<Record>::OffsetOf(id) + offset);
    out.write(reinterpret_cast<const char*>(&value), sizeof(value));
    ASSERT_TRUE(out);
  }

  void ExpectError(const std::string& location) {
    absl::Status status = CheckGraph(path_.string());
    EXPECT_FALSE(status.ok());
    EXPECT_NE(std::string(status.message()).find(location), std::string::npos)
        << status;
  }

  // Include the file set as well as every byte, including ancillary stores
  // that the checker should not have to open.
  std::map<std::string, std::string> Files() const {
    std::map<std::string, std::string> files;
    for (const auto& entry : std::filesystem::directory_iterator(path_)) {
      std::ifstream input(entry.path(), std::ios::binary);
      files.emplace(entry.path().filename().string(),
                    std::string(std::istreambuf_iterator<char>(input), {}));
    }
    return files;
  }

  std::filesystem::path path_;
  bool owns_path_ = false;
};

TEST_F(CheckTest, AcceptsParallelRelationshipsSelfLoopsAndSplitIndex) {
  {
    Graph graph;
    ASSERT_TRUE(graph.Open(path_.string()).ok());
    // Enough shuffled-by-name insertions to grow an index with internal pages.
    for (int i = 0; i < 4000; ++i) graph.AddNode("node" + std::to_string(i));
  }
  EXPECT_EQ(CheckGraph(path_.string()), absl::OkStatus());
}

TEST_F(CheckTest, LeavesHealthyAndDamagedFilesUntouched) {
  auto healthy = Files();
  EXPECT_EQ(CheckGraph(path_.string()), absl::OkStatus());
  EXPECT_EQ(Files(), healthy);
  WriteField<NodeRecord>("nodes", 0, offsetof(NodeRecord, first_out), 200);
  auto damaged = Files();
  ExpectError("nodes record 0");
  EXPECT_EQ(Files(), damaged);
}

TEST_F(CheckTest, RejectsAChildPointingBackToTheIndexRoot) {
  {
    Graph graph;
    ASSERT_TRUE(graph.Open(path_.string()).ok());
    for (int i = 0; i < 150; ++i) graph.AddNode(std::to_string(i));
  }
  uint32_t root = 0;
  {
    std::fstream names(path_ / "names",
                       std::ios::in | std::ios::out | std::ios::binary);
    ASSERT_TRUE(names.read(reinterpret_cast<char*>(&root), sizeof(root)));
    ASSERT_NE(root, 0u);
    // An internal page starts with its leaf flag, count and first child.
    names.seekp(static_cast<std::streamoff>(root) * kPageSize +
                2 * sizeof(uint32_t));
    ASSERT_TRUE(
        names.write(reinterpret_cast<const char*>(&root), sizeof(root)));
  }
  ExpectError("names page " + std::to_string(root));
}

TEST_F(CheckTest, ReportsTheSourceOfADanglingLink) {
  WriteField<RelationshipRecord>("relationships", 1,
                                 offsetof(RelationshipRecord, next_out), 90);
  ExpectError("relationships record 1");
}

TEST_F(CheckTest, RejectsACycleInEitherDirection) {
  WriteField<RelationshipRecord>("relationships", 1,
                                 offsetof(RelationshipRecord, next_in), 1);
  ExpectError("relationships record 1");
  WriteField<RelationshipRecord>("relationships", 1,
                                 offsetof(RelationshipRecord, next_in), 0);
  WriteField<RelationshipRecord>("relationships", 1,
                                 offsetof(RelationshipRecord, next_out), 1);
  ExpectError("relationships record 1");
}

TEST_F(CheckTest, RequiresBothEndpointsToListEveryRelationship) {
  WriteField<NodeRecord>("nodes", 1, offsetof(NodeRecord, first_in), 0);
  ExpectError("relationships record 1");
}

TEST_F(CheckTest, RejectsAnIndexFromADifferentGraph) {
  auto other = path_ / "other";
  {
    Graph graph;
    ASSERT_TRUE(graph.Open(other.string()).ok());
    graph.AddNode("B");
    graph.AddNode("A");
  }
  std::filesystem::copy_file(other / "names", path_ / "names",
                             std::filesystem::copy_options::overwrite_existing);
  ExpectError("names page 1");
}

TEST_F(CheckTest, DoesNotCreateMissingFiles) {
  ASSERT_TRUE(std::filesystem::remove(path_ / "names"));
  ExpectError("names");
  EXPECT_FALSE(std::filesystem::exists(path_ / "names"));
}

TEST_F(CheckTest, DoesNotTrustTheCountPastTheLastPage) {
  std::filesystem::resize_file(path_ / "relationships", kPageSize);
  ExpectError("relationships");
}

}  // namespace
}  // namespace smollergraph

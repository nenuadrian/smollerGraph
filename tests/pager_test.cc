#include "smollergraph/pager.h"

#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <string>

#include "absl/status/status.h"
#include "gtest/gtest.h"

namespace smollergraph {
namespace {

TEST(PagerTest, ReadsBackWhatItWrote) {
  Pager pager;
  ASSERT_EQ(pager.OpenTemporary(), absl::OkStatus());
  Page page{};
  page[0] = std::byte{42};
  page[kPageSize - 1] = std::byte{7};
  pager.Write(0, page);
  pager.Write(1, Page{});
  EXPECT_EQ(pager.page_count(), 2);

  Page read;
  pager.Read(0, read);
  EXPECT_EQ(read, page);
}

TEST(PagerTest, KeepsItsPagesInTheFile) {
  std::string path = ::testing::TempDir() + "pager_test";
  std::remove(path.c_str());
  {
    Pager pager;
    ASSERT_EQ(pager.Open(path), absl::OkStatus());
    Page page{};
    page[100] = std::byte{1};
    pager.Write(0, page);
  }
  Pager pager;
  ASSERT_EQ(pager.Open(path), absl::OkStatus());
  EXPECT_EQ(pager.page_count(), 1);
  Page read;
  pager.Read(0, read);
  EXPECT_EQ(read[100], std::byte{1});
}

// A file cut short under the pager gives a read of less than a page, which
// the system doesn't count as an error, so errno still says what failed
// before, and the pager named that when it stopped the program. Windows' read
// says it's an input/output error already, and this checks the others'.
#ifndef _WIN32
TEST(PagerDeathTest, SaysAShortReadIsAnInputOutputError) {
  GTEST_FLAG_SET(death_test_style, "threadsafe");
  std::string path = ::testing::TempDir() + "pager_test_short";
  std::remove(path.c_str());
  Pager pager;
  ASSERT_EQ(pager.Open(path), absl::OkStatus());
  pager.Write(0, Page{});
  pager.Write(1, Page{});
  std::filesystem::resize_file(path, kPageSize);
  // An error from before, as a server's thread has had one.
  errno = ENOENT;
  Page page;
  EXPECT_DEATH(pager.Read(1, page), "can't read a page: Input/output error");
}
#endif

}  // namespace
}  // namespace smollergraph

#include "util/LibrarySort.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

TEST(LibrarySortTest, DirectoriesRemainBeforeBooks) {
  const std::vector<std::string> names = {"z-folder/", "a-book.epub"};
  std::vector<LibrarySortEntry> entries = {{0, "Zulu"}, {1, "Alpha"}};

  std::sort(entries.begin(), entries.end(), [&](const LibrarySortEntry& left, const LibrarySortEntry& right) {
    return libraryGroupSortEntryLess(left, right, names);
  });

  EXPECT_EQ(entries.front().fileIndex, 0u);
}

TEST(LibrarySortTest, GroupKeysSortBeforeTitlesAndIgnoreCase) {
  const std::vector<std::string> names = {"Zebra.epub", "Alpha.epub", "Beta.epub"};
  std::vector<LibrarySortEntry> entries = {{0, "mORROW"}, {1, "Adams"}, {2, "Adams"}};

  std::sort(entries.begin(), entries.end(), [&](const LibrarySortEntry& left, const LibrarySortEntry& right) {
    return libraryGroupSortEntryLess(left, right, names);
  });

  ASSERT_EQ(entries.size(), 3u);
  EXPECT_EQ(entries[0].fileIndex, 1u);
  EXPECT_EQ(entries[1].fileIndex, 2u);
  EXPECT_EQ(entries[2].fileIndex, 0u);
}

TEST(LibrarySortTest, CaseInsensitiveTiesUseRawNameForDeterminism) {
  const std::vector<std::string> names = {"alpha.epub", "Alpha.epub"};
  std::vector<LibrarySortEntry> entries = {{0, "Author"}, {1, "author"}};

  std::sort(entries.begin(), entries.end(), [&](const LibrarySortEntry& left, const LibrarySortEntry& right) {
    return libraryGroupSortEntryLess(left, right, names);
  });

  ASSERT_EQ(entries.size(), 2u);
  EXPECT_EQ(entries[0].fileIndex, 1u);
  EXPECT_EQ(entries[1].fileIndex, 0u);
}

TEST(LibrarySortTest, ScratchCacheStaysWithinHeapBudget) {
  const LibrarySortScratchPlan plan = planLibrarySortScratch(10, 20, 10000, 8000);

  EXPECT_TRUE(plan.cacheable);
  EXPECT_LE(plan.fixedBytes, plan.budget);
}

TEST(LibrarySortTest, ScratchCacheFallsBackWhenLargestBlockIsTooSmall) {
  const LibrarySortScratchPlan plan = planLibrarySortScratch(100, 10, 10000, 128);

  EXPECT_FALSE(plan.cacheable);
}

TEST(LibrarySortTest, ScratchCacheRejectsOverflowingEntryCounts) {
  const LibrarySortScratchPlan plan = planLibrarySortScratch(static_cast<size_t>(-1), 0, 10000, 8000);

  EXPECT_FALSE(plan.cacheable);
}

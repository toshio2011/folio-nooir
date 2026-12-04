#include "util/LibrarySort.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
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

TEST(LibrarySortTest, LargeCatalogUsesSortCacheOnlyWithinMeasuredHeapEnvelope) {
  const LibrarySortScratchPlan bounded = planLibrarySortScratch(120, 20, 320 * 1024, 64 * 1024);
  EXPECT_TRUE(bounded.cacheable);
  EXPECT_LE(bounded.fixedBytes, bounded.budget);

  const LibrarySortScratchPlan large = planLibrarySortScratch(10000, 1000, 320 * 1024, 24 * 1024);
  EXPECT_FALSE(large.cacheable);
  EXPECT_GT(large.fixedBytes, large.budget);
  EXPECT_LE(large.budget, 12 * 1024u);
}

TEST(LibrarySortTest, LargeCatalogSortIsStableAcrossInputOrdersAndKeepsFoldersFirst) {
  constexpr size_t kCount = 4096;
  std::vector<std::string> names;
  std::vector<LibrarySortEntry> entries;
  names.reserve(kCount);
  entries.reserve(kCount);
  for (size_t i = 0; i < kCount; ++i) {
    const std::string number = std::to_string(10000 + i);
    const bool directory = i % 97 == 0;
    names.push_back(directory ? "Shelf " + number + "/" : "Book " + number + ".epub");
    entries.push_back({i, "Author " + std::to_string((i * 17) % 31)});
  }

  const auto less = [&](const LibrarySortEntry& left, const LibrarySortEntry& right) {
    return libraryGroupSortEntryLess(left, right, names);
  };
  std::sort(entries.begin(), entries.end(), less);
  ASSERT_TRUE(std::is_sorted(entries.begin(), entries.end(), less));
  const auto firstBook = std::find_if(entries.begin(), entries.end(), [&](const LibrarySortEntry& entry) {
    return names[entry.fileIndex].empty() || names[entry.fileIndex].back() != '/';
  });
  ASSERT_NE(firstBook, entries.begin());
  EXPECT_TRUE(std::all_of(entries.begin(), firstBook, [&](const LibrarySortEntry& entry) {
    return !names[entry.fileIndex].empty() && names[entry.fileIndex].back() == '/';
  }));
  std::vector<size_t> expectedOrder;
  expectedOrder.reserve(entries.size());
  for (const LibrarySortEntry& entry : entries) expectedOrder.push_back(entry.fileIndex);

  std::mt19937 generator(0x1b68u);
  std::shuffle(entries.begin(), entries.end(), generator);
  std::sort(entries.begin(), entries.end(), less);
  ASSERT_EQ(entries.size(), kCount);
  for (size_t i = 0; i < entries.size(); ++i) EXPECT_EQ(entries[i].fileIndex, expectedOrder[i]);
}

TEST(LibrarySortTest, LowMemoryTitleFallbackIsAllocationFreeAndKeepsFoldersFirst) {
  const std::vector<std::string> names = {"z-book.epub", "A-shelf/", "Alpha.epub", "a-book.epub"};
  std::vector<size_t> files = {0, 1, 2, 3};
  std::sort(files.begin(), files.end(), [&](const size_t left, const size_t right) {
    return libraryTitleSortEntryLess(left, right, names);
  });

  ASSERT_EQ(files.size(), 4u);
  EXPECT_EQ(files[0], 1u);
  EXPECT_EQ(files[1], 3u);
  EXPECT_EQ(files[2], 2u);
  EXPECT_EQ(files[3], 0u);
}

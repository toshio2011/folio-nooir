#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

struct LibrarySortEntry {
  size_t fileIndex = 0;
  std::string groupKey;
};

struct LibrarySortScratchPlan {
  size_t budget = 0;
  size_t fixedBytes = 0;
  bool cacheable = false;
};

inline LibrarySortScratchPlan planLibrarySortScratch(const size_t fileCount, const size_t recentCount,
                                                     const size_t freeHeap, const size_t largestBlock) {
  const size_t budget = std::min(freeHeap / 4, largestBlock / 2);
  const size_t max = std::numeric_limits<size_t>::max();
  if (fileCount > max / sizeof(LibrarySortEntry) || recentCount > max / sizeof(const void*)) {
    return {budget, max, false};
  }

  const size_t entryBytes = fileCount * sizeof(LibrarySortEntry);
  const size_t recentBytes = recentCount * sizeof(const void*);
  if (entryBytes > max - recentBytes) return {budget, max, false};

  const size_t fixedBytes = entryBytes + recentBytes;
  const bool cacheable = recentBytes <= budget && entryBytes <= largestBlock && entryBytes <= budget - recentBytes;
  return {budget, fixedBytes, cacheable};
}

inline int compareLibrarySortText(const std::string_view left, const std::string_view right) {
  const size_t common = std::min(left.size(), right.size());
  for (size_t i = 0; i < common; ++i) {
    const int l = std::tolower(static_cast<unsigned char>(left[i]));
    const int r = std::tolower(static_cast<unsigned char>(right[i]));
    if (l != r) return l < r ? -1 : 1;
  }
  if (left.size() == right.size()) return 0;
  return left.size() < right.size() ? -1 : 1;
}

inline bool libraryGroupSortEntryLess(const LibrarySortEntry& left, const LibrarySortEntry& right,
                                      const std::vector<std::string>& names) {
  const std::string& leftName = names[left.fileIndex];
  const std::string& rightName = names[right.fileIndex];
  const bool leftDirectory = !leftName.empty() && leftName.back() == '/';
  const bool rightDirectory = !rightName.empty() && rightName.back() == '/';
  if (leftDirectory != rightDirectory) return leftDirectory;

  const int keyOrder = compareLibrarySortText(left.groupKey, right.groupKey);
  if (keyOrder != 0) return keyOrder < 0;
  const int titleOrder = compareLibrarySortText(leftName, rightName);
  if (titleOrder != 0) return titleOrder < 0;
  return leftName < rightName;
}

inline bool libraryTitleSortEntryLess(const size_t leftIndex, const size_t rightIndex,
                                      const std::vector<std::string>& names) {
  const std::string& leftName = names[leftIndex];
  const std::string& rightName = names[rightIndex];
  const bool leftDirectory = !leftName.empty() && leftName.back() == '/';
  const bool rightDirectory = !rightName.empty() && rightName.back() == '/';
  if (leftDirectory != rightDirectory) return leftDirectory;

  const int titleOrder = compareLibrarySortText(leftName, rightName);
  if (titleOrder != 0) return titleOrder < 0;
  return leftName < rightName;
}

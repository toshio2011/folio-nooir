#pragma once

#include <cstddef>
#include <cstdint>

namespace s3_native_font_test {

struct AllocationSnapshot {
  size_t fontHeapLive = 0;
  size_t fontHeapPeak = 0;
  size_t workspaceLive = 0;
  size_t cacheLive = 0;
  size_t workspaceAllocations = 0;
  size_t cacheAllocations = 0;
  size_t cacheFrees = 0;
};

bool configureAllocator();
void* allocateFontHeap(size_t bytes);
void deallocateFontHeap(void* block);
void* reallocateFontHeap(void* block, size_t oldBytes, size_t newBytes);
void* allocateWorkspace(size_t bytes);
void releaseWorkspace(void* block);
void* allocateGlyphCache(size_t bytes);
void releaseGlyphCache(void* block);
AllocationSnapshot allocationSnapshot();
void failNextFontAllocation();
void failNextWorkspaceAllocation();
void failNextGlyphCacheAllocation();

}  // namespace s3_native_font_test

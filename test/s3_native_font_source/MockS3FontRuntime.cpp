#include "MockS3FontRuntime.h"

#include <FtFont.h>
#include <HalStorage.h>

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <unordered_map>

namespace {
std::mutex g_mutex;
std::unordered_map<void*, size_t> g_fontAllocations;
std::unordered_map<void*, size_t> g_workspaceAllocations;
std::unordered_map<void*, size_t> g_cacheAllocations;
s3_native_font_test::AllocationSnapshot g_stats{};
bool g_allocatorConfigured = false;
bool g_failNextFontAllocation = false;
bool g_failNextWorkspaceAllocation = false;
bool g_failNextCacheAllocation = false;

void updatePeak() { g_stats.fontHeapPeak = std::max(g_stats.fontHeapPeak, g_stats.fontHeapLive); }
}  // namespace

namespace s3_native_font_test {
void* allocateFontHeap(const size_t bytes) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_failNextFontAllocation) {
      g_failNextFontAllocation = false;
      return nullptr;
    }
  }
  void* block = std::malloc(bytes);
  if (!block) return nullptr;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_fontAllocations[block] = bytes;
  g_stats.fontHeapLive += bytes;
  updatePeak();
  return block;
}

void deallocateFontHeap(void* block) {
  if (!block) return;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto found = g_fontAllocations.find(block);
    if (found != g_fontAllocations.end()) {
      g_stats.fontHeapLive -= found->second;
      g_fontAllocations.erase(found);
    }
  }
  std::free(block);
}

void* reallocateFontHeap(void* block, const size_t oldBytes, const size_t newBytes) {
  if (!block) return allocateFontHeap(newBytes);
  if (newBytes == 0) {
    deallocateFontHeap(block);
    return nullptr;
  }
  void* replacement = std::realloc(block, newBytes);
  if (!replacement) return nullptr;
  std::lock_guard<std::mutex> lock(g_mutex);
  auto found = g_fontAllocations.find(block);
  if (found != g_fontAllocations.end()) {
    g_stats.fontHeapLive -= found->second;
    g_fontAllocations.erase(found);
  } else {
    g_stats.fontHeapLive -= std::min(oldBytes, g_stats.fontHeapLive);
  }
  g_fontAllocations[replacement] = newBytes;
  g_stats.fontHeapLive += newBytes;
  updatePeak();
  return replacement;
}

void* allocateWorkspace(const size_t bytes) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_failNextWorkspaceAllocation) {
      g_failNextWorkspaceAllocation = false;
      return nullptr;
    }
  }
  void* block = std::malloc(bytes);
  if (!block) return nullptr;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_workspaceAllocations[block] = bytes;
  g_stats.workspaceLive += bytes;
  ++g_stats.workspaceAllocations;
  return block;
}

void releaseWorkspace(void* block) {
  if (!block) return;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto found = g_workspaceAllocations.find(block);
    if (found != g_workspaceAllocations.end()) {
      g_stats.workspaceLive -= found->second;
      g_workspaceAllocations.erase(found);
    }
  }
  std::free(block);
}

void* allocateGlyphCache(const size_t bytes) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_failNextCacheAllocation) {
      g_failNextCacheAllocation = false;
      return nullptr;
    }
  }
  void* block = std::malloc(bytes);
  if (!block) return nullptr;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_cacheAllocations[block] = bytes;
  g_stats.cacheLive += bytes;
  ++g_stats.cacheAllocations;
  return block;
}

void releaseGlyphCache(void* block) {
  if (!block) return;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto found = g_cacheAllocations.find(block);
    if (found != g_cacheAllocations.end()) {
      g_stats.cacheLive -= found->second;
      g_cacheAllocations.erase(found);
      ++g_stats.cacheFrees;
    }
  }
  std::free(block);
}

AllocationSnapshot allocationSnapshot() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_stats;
}

void failNextFontAllocation() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_failNextFontAllocation = true;
}

void failNextWorkspaceAllocation() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_failNextWorkspaceAllocation = true;
}

void failNextGlyphCacheAllocation() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_failNextCacheAllocation = true;
}

bool configureAllocator() {
  if (g_allocatorConfigured) return true;
  freeink::font::FtFont::MemoryCallbacks callbacks{};
  callbacks.allocate = [](void*, const size_t bytes) { return allocateFontHeap(bytes); };
  callbacks.deallocate = [](void*, void* block) { deallocateFontHeap(block); };
  callbacks.reallocate = [](void*, void* block, const size_t oldBytes, const size_t newBytes) {
    return reallocateFontHeap(block, oldBytes, newBytes);
  };
  g_allocatorConfigured = freeink::font::FtFont::configureMemory(&callbacks);
  return g_allocatorConfigured;
}
}  // namespace s3_native_font_test

namespace freeink_memory {
bool configureS3Allocator() { return s3_native_font_test::configureAllocator(); }
bool reserveAwareAllocatorInstalled() { return s3_native_font_test::configureAllocator(); }
void* allocateGlyphWorkspace(const size_t bytes) { return s3_native_font_test::allocateWorkspace(bytes); }
void releaseGlyphWorkspace(void* workspace) { s3_native_font_test::releaseWorkspace(workspace); }
void* allocateGlyphBitmapCache(const size_t bytes) { return s3_native_font_test::allocateGlyphCache(bytes); }
void releaseGlyphBitmapCache(void* cache) { s3_native_font_test::releaseGlyphCache(cache); }
}  // namespace freeink_memory

HalStorage Storage;

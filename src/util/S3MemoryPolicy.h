#pragma once

#include <cstddef>

// Keep short-lived S3 workspaces away from the last usable external-memory
// blocks. DMA/framebuffer owners and FreeRTOS stacks continue to choose their
// own capability masks; this policy is only for ordinary 8-bit transient data.
namespace s3_memory {

constexpr size_t kTransientPsramFreeReserve = 64u * 1024u;
constexpr size_t kTransientPsramLargestBlockReserve = 16u * 1024u;
constexpr size_t kFontBitmapPsramThreshold = 8u * 1024u;

constexpr bool canAllocatePsramWorkspace(const size_t workspaceBytes, const size_t largestAllocationBytes,
                                         const size_t freeBytes, const size_t largestFreeBlock,
                                         const size_t freeReserve = kTransientPsramFreeReserve,
                                         const size_t largestBlockReserve = kTransientPsramLargestBlockReserve) {
  if (workspaceBytes == 0 || largestAllocationBytes == 0 || freeBytes < workspaceBytes ||
      largestFreeBlock < largestAllocationBytes) return false;
  return freeBytes - workspaceBytes >= freeReserve &&
         largestFreeBlock - largestAllocationBytes >= largestBlockReserve;
}

constexpr bool canAllocatePsramTransient(const size_t requestedBytes, const size_t freeBytes,
                                         const size_t largestFreeBlock,
                                         const size_t freeReserve = kTransientPsramFreeReserve,
                                         const size_t largestBlockReserve = kTransientPsramLargestBlockReserve) {
  return canAllocatePsramWorkspace(requestedBytes, requestedBytes, freeBytes, largestFreeBlock,
                                   freeReserve, largestBlockReserve);
}

// Font bitmap caches are CPU-read-only during glyph drawing. Keep their
// metadata and lookup tables in internal DRAM, and move only a sufficiently
// large disposable bitmap arena to byte-addressable PSRAM when both external
// reserves survive the allocation.
constexpr bool shouldPlaceFontBitmapCacheInPsram(const size_t requestedBytes, const size_t freeBytes,
                                                const size_t largestFreeBlock) {
  return requestedBytes >= kFontBitmapPsramThreshold &&
         canAllocatePsramTransient(requestedBytes, freeBytes, largestFreeBlock);
}

// PSRAM placement must not waive the caller's independent internal-heap
// reserve. The application admission hook may impose stronger runtime floors.
constexpr bool canPlaceFontBitmapCacheInPsram(const size_t requestedBytes, const size_t psramFreeBytes,
                                              const size_t psramLargestBlock, const size_t internalFreeBytes,
                                              const size_t internalReserveBytes) {
  return internalFreeBytes >= internalReserveBytes &&
         shouldPlaceFontBitmapCacheInPsram(requestedBytes, psramFreeBytes, psramLargestBlock);
}
constexpr bool canAllocateInternalTransient(const size_t requestedBytes, const size_t freeBytes,
                                            const size_t largestFreeBlock, const size_t freeReserve,
                                            const size_t largestBlockReserve = 0) {
  if (requestedBytes == 0 || freeBytes < requestedBytes || largestFreeBlock < requestedBytes) return false;
  return freeBytes - requestedBytes >= freeReserve &&
         largestFreeBlock - requestedBytes >= largestBlockReserve;
}

constexpr size_t kFontInternalHeapReserve = 24u * 1024u;
constexpr bool canFallbackFontWorkspaceToInternal(const size_t requestedBytes, const size_t freeBytes,
                                                   const size_t largestFreeBlock,
                                                   const size_t internalReserve = kFontInternalHeapReserve) {
  return canAllocateInternalTransient(requestedBytes, freeBytes, largestFreeBlock, internalReserve);
}
enum class FontEnginePool : unsigned char { None, Psram, Internal };
constexpr FontEnginePool chooseFontEnginePool(const size_t requestedBytes,
                                               const size_t psramFreeBytes,
                                               const size_t psramLargestBlock,
                                               const size_t internalFreeBytes,
                                               const size_t internalLargestBlock,
                                               const size_t internalReserve = kFontInternalHeapReserve) {
  if (canAllocatePsramTransient(requestedBytes, psramFreeBytes, psramLargestBlock)) {
    return FontEnginePool::Psram;
  }
  if (canAllocateInternalTransient(requestedBytes, internalFreeBytes, internalLargestBlock, internalReserve)) {
    return FontEnginePool::Internal;
  }
  return FontEnginePool::None;
}

}  // namespace s3_memory

#include "FreeInkFontMemory.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

#include "S3MemoryPolicy.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include <FtFont.h>
#include <esp_heap_caps.h>
#endif

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
namespace {
enum class Pool : uint8_t { Psram = 1, Internal = 2 };
constexpr uint32_t kHeaderMagic = 0x46494E4Bu;
struct alignas(std::max_align_t) Header {
  size_t payloadBytes;
  uint32_t magic;
  Pool pool;
};

uint32_t capsFor(const Pool pool) {
  return pool == Pool::Psram ? (MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

bool g_reserveAwareAllocatorInstalled = false;

bool poolHasRoom(const Pool pool, const size_t totalBytes) {
  const size_t freeBytes = heap_caps_get_free_size(capsFor(pool));
  const size_t largest = heap_caps_get_largest_free_block(capsFor(pool));
  if (pool == Pool::Psram) {
    return s3_memory::canAllocatePsramTransient(totalBytes, freeBytes, largest);
  }
  return s3_memory::canAllocateInternalTransient(totalBytes, freeBytes, largest, s3_memory::kFontInternalHeapReserve);
}

void* allocateFrom(const Pool pool, const size_t payloadBytes) {
  if (payloadBytes > std::numeric_limits<size_t>::max() - sizeof(Header)) return nullptr;
  const size_t totalBytes = sizeof(Header) + payloadBytes;
  if (!poolHasRoom(pool, totalBytes)) return nullptr;
  auto* header = static_cast<Header*>(heap_caps_malloc(totalBytes, capsFor(pool)));
  if (!header) return nullptr;
  header->payloadBytes = payloadBytes;
  header->magic = kHeaderMagic;
  header->pool = pool;
  return header + 1;
}

void* allocate(void*, const size_t payloadBytes) {
  if (payloadBytes == 0 || payloadBytes > std::numeric_limits<size_t>::max() - sizeof(Header)) return nullptr;
  const size_t totalBytes = sizeof(Header) + payloadBytes;
  const auto pool =
      s3_memory::chooseFontEnginePool(totalBytes, heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
                                      heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
                                      heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                                      heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (pool == s3_memory::FontEnginePool::Psram) {
    if (void* p = allocateFrom(Pool::Psram, payloadBytes)) return p;
    return allocateFrom(Pool::Internal, payloadBytes);
  }
  if (pool == s3_memory::FontEnginePool::Internal) return allocateFrom(Pool::Internal, payloadBytes);
  return nullptr;
}

void deallocate(void*, void* block) {
  if (!block) return;
  auto* header = static_cast<Header*>(block) - 1;
  if (header->magic != kHeaderMagic) return;
  header->magic = 0;
  heap_caps_free(header);
}

void* reallocate(void* context, void* block, const size_t, const size_t newBytes) {
  if (!block) return allocate(context, newBytes);
  if (newBytes == 0) {
    deallocate(context, block);
    return nullptr;
  }
  if (newBytes > std::numeric_limits<size_t>::max() - sizeof(Header)) return nullptr;
  auto* oldHeader = static_cast<Header*>(block) - 1;
  if (oldHeader->magic != kHeaderMagic) return nullptr;
  const size_t totalBytes = sizeof(Header) + newBytes;
  if (newBytes > oldHeader->payloadBytes) {
    // Grow by allocate-copy-free so the full temporary peak is checked against
    // the reserve. Keep the allocation in its original region.
    void* replacement = allocateFrom(oldHeader->pool, newBytes);
    if (!replacement) replacement = allocate(context, newBytes);
    if (!replacement) return nullptr;
    std::memcpy(replacement, block, oldHeader->payloadBytes);
    deallocate(context, block);
    return replacement;
  }
  auto* resized = static_cast<Header*>(heap_caps_realloc(oldHeader, totalBytes, capsFor(oldHeader->pool)));
  if (!resized) return nullptr;
  resized->payloadBytes = newBytes;
  resized->magic = kHeaderMagic;
  return resized + 1;
}
}  // namespace
#endif

namespace freeink_memory {
bool configureS3Allocator() {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  freeink::font::FtFont::MemoryCallbacks callbacks{};
  callbacks.allocate = &allocate;
  callbacks.deallocate = &deallocate;
  callbacks.reallocate = &reallocate;
  g_reserveAwareAllocatorInstalled = freeink::font::FtFont::configureMemory(&callbacks);
  return g_reserveAwareAllocatorInstalled;
#else
  return false;
#endif
}

bool reserveAwareAllocatorInstalled() {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  return g_reserveAwareAllocatorInstalled;
#else
  return false;
#endif
}

void* allocateGlyphWorkspace(const size_t bytes) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  if (bytes == 0) return nullptr;
  const auto pool =
      s3_memory::chooseFontEnginePool(bytes, heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
                                      heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
                                      heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                                      heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  if (pool == s3_memory::FontEnginePool::Psram) {
    if (void* workspace = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) return workspace;
    // Heap state can change between the policy snapshot and malloc. Preserve a
    // bounded internal fallback instead of failing font load after a PSRAM race.
    const size_t internalFree = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const size_t internalLargest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (s3_memory::canFallbackFontWorkspaceToInternal(bytes, internalFree, internalLargest)) {
      return heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    }
    return nullptr;
  }
  if (pool == s3_memory::FontEnginePool::Internal) {
    return heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  }
#else
  (void)bytes;
#endif
  return nullptr;
}

void releaseGlyphWorkspace(void* workspace) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  heap_caps_free(workspace);
#else
  (void)workspace;
#endif
}

void* allocateGlyphBitmapCache(const size_t bytes) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  if (!s3_memory::canPlaceFontBitmapCacheInPsram(bytes, heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
                                                 heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT),
                                                 heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                                                 s3_memory::kFontInternalHeapReserve)) {
    return nullptr;
  }
  return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
  (void)bytes;
  return nullptr;
#endif
}

void releaseGlyphBitmapCache(void* cache) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  heap_caps_free(cache);
#else
  (void)cache;
#endif
}
}  // namespace freeink_memory

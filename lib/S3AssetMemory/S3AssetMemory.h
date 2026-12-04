#pragma once

// S3 resource-cache allocation adapter. C3's shared pack/cache components use
// the same ownership contract; this implementation routes bounded snapshots
// and workspaces to PSRAM while keeping ordinary fallbacks in host memory.

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <utility>

#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

struct HeapByteBufferDeleter {
  void operator()(uint8_t* pointer) const {
#if defined(ESP_PLATFORM)
    heap_caps_free(pointer);
#else
    std::free(pointer);
#endif
  }
};
using HeapByteBuffer = std::unique_ptr<uint8_t, HeapByteBufferDeleter>;

inline HeapByteBuffer makeHeapByteBufferNoThrow(size_t bytes) {
#if defined(ESP_PLATFORM)
  return HeapByteBuffer(static_cast<uint8_t*>(heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
#else
  return HeapByteBuffer(static_cast<uint8_t*>(std::malloc(bytes)));
#endif
}

inline HeapByteBuffer makePsramByteBufferNoThrow(size_t bytes) {
#if defined(ESP_PLATFORM)
  return HeapByteBuffer(static_cast<uint8_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
#else
  return makeHeapByteBufferNoThrow(bytes);
#endif
}

inline bool psramHeapAvailable() {
#if defined(ESP_PLATFORM)
  return heap_caps_get_total_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != 0;
#else
  return true;
#endif
}

enum class MemoryPool : uint8_t { None };

#if defined(CROSSINK_ASSET_CACHE_TEST_PSRAM)
inline bool failSnapshotAllocation = false;
#endif

template <typename T>
class HeapObject {
 public:
  HeapObject() = default;
  ~HeapObject() { reset(); }
  HeapObject(const HeapObject&) = delete;
  HeapObject& operator=(const HeapObject&) = delete;
  HeapObject(HeapObject&& other) noexcept : value_(other.value_), psram_(other.psram_) {
    other.value_ = nullptr;
    other.psram_ = false;
  }
  HeapObject& operator=(HeapObject&& other) noexcept {
    if (this != &other) {
      reset();
      value_ = other.value_;
      psram_ = other.psram_;
      other.value_ = nullptr;
      other.psram_ = false;
    }
    return *this;
  }
  bool init(MemoryPool = MemoryPool::None) {
    if (value_) return true;
#if defined(ESP_PLATFORM)
    void* storage = heap_caps_malloc(sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    psram_ = storage != nullptr;
    if (!storage) storage = heap_caps_malloc(sizeof(T), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
#else
    void* storage = std::malloc(sizeof(T));
#endif
    if (!storage) return false;
    value_ = new (storage) T();
    return true;
  }
  T* get() { return value_; }
  const T* get() const { return value_; }
  explicit operator bool() const { return value_ != nullptr; }
  T* operator->() { return value_; }
  const T* operator->() const { return value_; }
  void reset() {
    if (!value_) return;
    value_->~T();
#if defined(ESP_PLATFORM)
    heap_caps_free(value_);
#else
    std::free(value_);
#endif
    value_ = nullptr;
    psram_ = false;
  }

 private:
  T* value_ = nullptr;
  bool psram_ = false;
};

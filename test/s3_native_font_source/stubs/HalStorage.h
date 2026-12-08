#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>

namespace s3_test_storage {
inline std::atomic<size_t>& activeFiles() {
  static std::atomic<size_t> count{0};
  return count;
}
inline std::atomic<size_t>& peakFiles() {
  static std::atomic<size_t> count{0};
  return count;
}
inline void resetStats() {
  activeFiles().store(0);
  peakFiles().store(0);
}
inline void opened() {
  const size_t count = activeFiles().fetch_add(1) + 1;
  size_t peak = peakFiles().load();
  while (count > peak && !peakFiles().compare_exchange_weak(peak, count)) {
  }
}
inline void closed() { activeFiles().fetch_sub(1); }
}  // namespace s3_test_storage

class HalFile {
 public:
  HalFile() = default;
  explicit HalFile(const char* path) : path_(path ? path : ""), stream_(new std::ifstream(path_, std::ios::binary)) {
    if (stream_ && *stream_) {
      counted_ = true;
      s3_test_storage::opened();
    } else {
      stream_.reset();
    }
  }
  HalFile(const HalFile&) = delete;
  HalFile(HalFile&& other) noexcept
      : path_(std::move(other.path_)), stream_(std::move(other.stream_)), counted_(other.counted_) {
    other.counted_ = false;
  }
  HalFile& operator=(const HalFile&) = delete;
  HalFile& operator=(HalFile&& other) noexcept {
    if (this != &other) {
      close();
      path_ = std::move(other.path_);
      stream_ = std::move(other.stream_);
      counted_ = other.counted_;
      other.counted_ = false;
    }
    return *this;
  }
  ~HalFile() { close(); }
  bool isOpen() const { return stream_ && stream_->is_open(); }
  uint64_t fileSize64() const {
    std::error_code error;
    return std::filesystem::file_size(path_, error);
  }
  void getModifyDateTime(uint16_t*, uint16_t*) const {}
  bool seek64(const uint64_t offset) {
    if (!isOpen()) return false;
    stream_->clear();
    stream_->seekg(static_cast<std::streamoff>(offset));
    return stream_->good();
  }
  int read(uint8_t* buffer, const unsigned long count) {
    if (!isOpen() || !buffer) return 0;
    stream_->read(reinterpret_cast<char*>(buffer), static_cast<std::streamsize>(count));
    return static_cast<int>(stream_->gcount());
  }

 private:
  void close() {
    if (counted_) {
      counted_ = false;
      s3_test_storage::closed();
    }
    if (stream_) stream_->close();
  }
  std::string path_;
  std::unique_ptr<std::ifstream> stream_;
  bool counted_ = false;
};

class HalStorage {
 public:
  HalFile open(const char* path) const { return HalFile(path); }
};

extern HalStorage Storage;

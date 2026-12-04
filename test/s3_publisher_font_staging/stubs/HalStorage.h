#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fcntl.h>
#include <map>
#include <memory>
#include <string>
#include <vector>

using String = std::string;

class HalFile {
 public:
  HalFile() = default;
  HalFile(std::shared_ptr<std::vector<uint8_t>> bytes, bool writable)
      : bytes_(std::move(bytes)), writable_(writable), open_(static_cast<bool>(bytes_)) {}
  HalFile(HalFile&&) = default;
  HalFile& operator=(HalFile&&) = default;
  HalFile(const HalFile&) = delete;
  HalFile& operator=(const HalFile&) = delete;
  bool isOpen() const { return open_; }
  uint64_t fileSize64() const { return bytes_ ? bytes_->size() : 0; }
  bool getModifyDateTime(uint16_t* date, uint16_t* time) const {
    if (date) *date = 0;
    if (time) *time = 0;
    return true;
  }
  bool seek64(uint64_t offset) {
    if (!open_ || !bytes_ || offset > bytes_->size()) return false;
    position_ = static_cast<size_t>(offset);
    return true;
  }
  int read(void* output, size_t count) {
    if (!open_ || !bytes_ || !output || position_ > bytes_->size()) return -1;
    const size_t size = std::min(count, bytes_->size() - position_);
    std::copy_n(bytes_->data() + position_, size, static_cast<uint8_t*>(output));
    position_ += size;
    return static_cast<int>(size);
  }
  size_t write(const void* input, size_t count) {
    if (!open_ || !writable_ || !bytes_ || !input) return 0;
    if (position_ + count > bytes_->size()) bytes_->resize(position_ + count);
    std::copy_n(static_cast<const uint8_t*>(input), count, bytes_->data() + position_);
    position_ += count;
    return count;
  }
  void flush() {}
  bool close() {
    open_ = false;
    return true;
  }

 private:
  std::shared_ptr<std::vector<uint8_t>> bytes_;
  size_t position_ = 0;
  bool writable_ = false;
  bool open_ = false;
};

class HalStorage {
 public:
  static HalStorage& getInstance() {
    static HalStorage storage;
    return storage;
  }
  HalFile open(const char* rawPath, int flags = O_RDONLY) {
    if (!rawPath) return {};
    const std::string path(rawPath);
    auto it = files_.find(path);
    if (it == files_.end()) {
      if (!(flags & O_CREAT)) return {};
      it = files_.emplace(path, std::make_shared<std::vector<uint8_t>>()).first;
    }
    if (flags & O_TRUNC) it->second->clear();
    return HalFile(it->second, (flags & O_ACCMODE) != O_RDONLY);
  }
  bool ensureDirectoryExists(const char*) { return true; }
  bool exists(const char* path) const { return path && files_.count(path) != 0; }
  bool remove(const char* path) { return path && files_.erase(path) != 0; }
  bool rename(const char* oldPath, const char* newPath) {
    if (!oldPath || !newPath || files_.count(newPath)) return false;
    auto it = files_.find(oldPath);
    if (it == files_.end()) return false;
    files_.emplace(newPath, std::move(it->second));
    files_.erase(it);
    return true;
  }
  std::vector<String> listFiles(const char* directory, int maxFiles) const {
    std::vector<String> result;
    if (!directory || maxFiles <= 0) return result;
    std::string prefix(directory);
    if (!prefix.empty() && prefix.back() != '/') prefix.push_back('/');
    for (const auto& [path, unused] : files_) {
      (void)unused;
      if (path.compare(0, prefix.size(), prefix) != 0) continue;
      const auto rest = path.substr(prefix.size());
      if (rest.empty() || rest.find('/') != std::string::npos) continue;
      result.push_back(rest);
      if (result.size() >= static_cast<size_t>(maxFiles)) break;
    }
    return result;
  }
  void reset() { files_.clear(); }
  void inject(const std::string& path, std::vector<uint8_t> bytes) {
    files_[path] = std::make_shared<std::vector<uint8_t>>(std::move(bytes));
  }

 private:
  std::map<std::string, std::shared_ptr<std::vector<uint8_t>>> files_;
};

extern HalStorage Storage;

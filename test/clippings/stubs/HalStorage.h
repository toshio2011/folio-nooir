#pragma once

#include <Arduino.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>

constexpr int O_WRITE = 1;
constexpr int O_CREAT = 2;
constexpr int O_APPEND = 4;

class HalFile {
 public:
  void bindRead(const std::string* value) { data_ = value; writeData_ = nullptr; offset_ = 0; }
  void bindWrite(std::string* value, const bool append) {
    data_ = nullptr;
    writeData_ = value;
    offset_ = append ? value->size() : 0;
    if (!append) value->clear();
  }
  explicit operator bool() const { return data_ != nullptr || writeData_ != nullptr; }
  int read(void* target, const size_t requested) {
    if (!data_ || !target || offset_ >= data_->size()) return 0;
    const size_t amount = std::min(requested, data_->size() - offset_);
    std::memcpy(target, data_->data() + offset_, amount);
    offset_ += amount;
    return static_cast<int>(amount);
  }
  size_t write(const void* source, const size_t amount) {
    if (!writeData_ || !source) return 0;
    if (offset_ > writeData_->size()) offset_ = writeData_->size();
    if (offset_ == writeData_->size()) {
      writeData_->append(static_cast<const char*>(source), amount);
    } else {
      writeData_->replace(offset_, amount, static_cast<const char*>(source), amount);
    }
    offset_ += amount;
    return amount;
  }
  size_t write(const uint8_t byte) { return write(&byte, 1); }
  void flush() {}

 private:
  const std::string* data_ = nullptr;
  std::string* writeData_ = nullptr;
  size_t offset_ = 0;
};

class TestStorage {
 public:
  bool exists(const char* path) const { return files.find(path ? path : "") != files.end(); }
  bool mkdir(const char*) { return true; }
  bool remove(const char* path) { return files.erase(path ? path : "") != 0; }
  HalFile open(const char* path, const int mode = 0) {
    HalFile file;
    const std::string key = path ? path : "";
    if ((mode & O_WRITE) != 0) {
      auto it = files.find(key);
      if (it == files.end() && (mode & O_CREAT) == 0) return file;
      std::string& destination = files[key];
      file.bindWrite(&destination, (mode & O_APPEND) != 0);
    } else {
      const auto it = files.find(key);
      if (it != files.end()) file.bindRead(&it->second);
    }
    return file;
  }
  String readFile(const char* path) const {
    const auto it = files.find(path ? path : "");
    return it == files.end() ? String() : String(it->second);
  }
  String readFile(const std::string& path) const { return readFile(path.c_str()); }
  bool writeFile(const char* path, const String& text) {
    files[path ? path : ""] = text.c_str();
    return true;
  }
  void reset() { files.clear(); }

  std::unordered_map<std::string, std::string> files;
};

inline TestStorage Storage;

#pragma once

#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <string>

class HalFile {
 public:
  HalFile() = default;
  ~HalFile() { close(); }
  bool open(const char* path, const char* mode) {
    close();
    path_ = path ? path : "";
    file_ = std::fopen(path_.c_str(), mode);
    return file_ != nullptr;
  }
  bool sync() { return file_ && std::fflush(file_) == 0; }
  bool close() {
    if (!file_) return true;
    const bool ok = std::fclose(file_) == 0;
    file_ = nullptr;
    return ok;
  }
  size_t write(const uint8_t* bytes, const size_t size) {
    return file_ ? std::fwrite(bytes, 1, size, file_) : 0;
  }
  int read(uint8_t* bytes, const size_t size) {
    return file_ ? static_cast<int>(std::fread(bytes, 1, size, file_)) : 0;
  }
  uint64_t fileSize64() const {
    std::error_code error;
    return std::filesystem::file_size(path_, error);
  }
  size_t getName(char*, size_t) { return 0; }
  bool isDirectory() const { return false; }
  HalFile openNextFile() { return {}; }
  explicit operator bool() const { return file_ != nullptr; }

 private:
  FILE* file_ = nullptr;
  std::string path_;
};

class HalStorage {
 public:
  static HalStorage& getInstance() {
    static HalStorage storage;
    return storage;
  }
  bool ready() const { return true; }
  bool ensureDirectoryExists(const char* path) {
    if (!path || !*path) return false;
    std::error_code error;
    std::filesystem::create_directories(path, error);
    return !error || std::filesystem::is_directory(path);
  }
  bool exists(const char* path) const { return path && std::filesystem::exists(path); }
  bool openFileForWrite(const char*, const char* path, HalFile& file) {
    if (!path || !ensureDirectoryExists(std::filesystem::path(path).parent_path().c_str())) return false;
    return file.open(path, "wb");
  }
  bool openFileForRead(const char*, const char* path, HalFile& file) {
    return path && file.open(path, "rb");
  }
  bool remove(const char* path) { return path && std::remove(path) == 0; }
  HalFile open(const char* path) {
    HalFile file;
    file.open(path, "rb");
    return file;
  }
};

inline HalStorage Storage;

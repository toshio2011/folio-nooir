#pragma once

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

class HalFile {
 public:
  HalFile() = default;
  explicit HalFile(std::filesystem::path path, const bool write = false) : path_(std::move(path)) {
    if (std::filesystem::is_directory(path_)) {
      directory_ = true;
      for (const auto& item : std::filesystem::directory_iterator(path_)) children_.push_back(item.path());
    } else {
      stream_.open(path_, write ? (std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc)
                                : (std::ios::binary | std::ios::in));
    }
  }
  HalFile(HalFile&&) noexcept = default;
  HalFile& operator=(HalFile&&) noexcept = default;
  HalFile(const HalFile&) = delete;
  HalFile& operator=(const HalFile&) = delete;

  explicit operator bool() const { return directory_ || stream_.is_open(); }
  bool isDirectory() const { return directory_; }
  uint64_t fileSize64() {
    if (directory_) return 0;
    std::error_code error;
    const auto size = std::filesystem::file_size(path_, error);
    return error ? 0 : size;
  }
  bool seek64(const uint64_t offset) {
    stream_.clear();
    stream_.seekg(static_cast<std::streamoff>(offset));
    return stream_.good();
  }
  bool seekSet(const size_t offset) { return seek64(offset); }
  int read(void* output, const size_t length) {
    stream_.read(static_cast<char*>(output), static_cast<std::streamsize>(length));
    return static_cast<int>(stream_.gcount());
  }
  size_t write(const void* input, const size_t length) {
    stream_.write(static_cast<const char*>(input), static_cast<std::streamsize>(length));
    return stream_.good() ? length : 0;
  }
  bool sync() {
    stream_.flush();
    return stream_.good();
  }
  size_t getName(char* output, const size_t length) {
    const std::string name = path_.filename().string();
    if (!output || length <= name.size()) return 0;
    std::memcpy(output, name.c_str(), name.size() + 1);
    return name.size();
  }
  HalFile openNextFile() {
    if (!directory_ || child_ >= children_.size()) return {};
    return HalFile(children_[child_++]);
  }
  bool close() {
    if (stream_.is_open()) stream_.close();
    directory_ = false;
    return true;
  }

 private:
  std::filesystem::path path_;
  std::fstream stream_;
  std::vector<std::filesystem::path> children_;
  size_t child_ = 0;
  bool directory_ = false;
};

class HalStorage {
 public:
  static void setTestRoot(std::filesystem::path root) { root_ = std::move(root); }
  HalFile open(const char* path) { return HalFile(resolve(path)); }
  bool exists(const char* path) { return std::filesystem::exists(resolve(path)); }
  bool mkdir(const char* path, bool recursive = true) {
    std::error_code error;
    if (recursive)
      std::filesystem::create_directories(resolve(path), error);
    else
      std::filesystem::create_directory(resolve(path), error);
    return !error;
  }
  bool remove(const char* path) {
    std::error_code error;
    const bool removed = std::filesystem::remove(resolve(path), error);
    return !error && removed;
  }
  bool rename(const char* from, const char* to) {
    std::error_code error;
    std::filesystem::rename(resolve(from), resolve(to), error);
    return !error;
  }
  bool rmdir(const char* path) {
    std::error_code error;
    const bool removed = std::filesystem::remove(resolve(path), error);
    return !error && removed;
  }
  bool openFileForRead(const char*, const char* path, HalFile& file) {
    file = HalFile(resolve(path));
    return static_cast<bool>(file);
  }
  bool openFileForWrite(const char*, const char* path, HalFile& file) {
    file = HalFile(resolve(path), true);
    return static_cast<bool>(file);
  }

 private:
  static std::filesystem::path resolve(const char* path) {
    std::string relative = path ? path : "";
    while (!relative.empty() && relative.front() == '/') relative.erase(relative.begin());
    return root_ / relative;
  }
  inline static std::filesystem::path root_ = ".";
};

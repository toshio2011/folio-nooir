#pragma once

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>

class HalFile {
 public:
  explicit operator bool() const { return false; }
  bool isDirectory() const { return false; }
  size_t getName(char*, size_t) const { return 0; }
  HalFile openNextFile() { return {}; }
  bool close() { return true; }
};

class HalStorage {
 public:
  bool mkdir(const char* path) {
    if (path) directories_.insert(path);
    return true;
  }
  bool exists(const char* path) const {
    if (!path) return false;
    return files_.count(path) != 0 || directories_.count(path) != 0;
  }
  bool remove(const char* path) { return path && files_.erase(path) != 0; }
  HalFile open(const char*) { return {}; }
  bool readFile(const char* path, std::string& value) const {
    if (!path) return false;
    const auto it = files_.find(path);
    if (it == files_.end()) return false;
    value = it->second;
    return true;
  }
  bool writeFile(const char* path, const std::string& value) {
    if (!path) return false;
    files_[path] = value;
    return true;
  }
  void inject(const std::string& path, const std::string& value) { files_[path] = value; }
  void reset() {
    files_.clear();
    directories_.clear();
  }

 private:
  std::unordered_map<std::string, std::string> files_;
  std::unordered_set<std::string> directories_;
};

inline HalStorage Storage;

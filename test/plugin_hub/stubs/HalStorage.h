#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

class HalStorage;

class HalFile {
 public:
  HalFile() = default;
  HalFile(HalStorage* storage, std::string path, bool directory);
  HalFile(HalFile&&) noexcept = default;
  HalFile& operator=(HalFile&&) noexcept = default;
  explicit operator bool() const { return storage_ != nullptr; }
  bool isDirectory() const { return directory_; }
  uint64_t fileSize64() const;
  int read(void* destination, size_t requested);
  size_t getName(char* destination, size_t capacity) const;
  HalFile openNextFile();

 private:
  HalStorage* storage_ = nullptr;
  std::string path_;
  bool directory_ = false;
  size_t position_ = 0;
  size_t child_ = 0;
};

class HalStorage {
 public:
  struct Node {
    bool directory = false;
    std::string contents;
    std::vector<std::string> children;
  };

  bool ready() const { return available_; }
  void setReady(bool value) { available_ = value; }

  void addDirectory(const std::string& path) {
    nodes_[path].directory = true;
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos && slash != 0) {
      const std::string parent = path.substr(0, slash);
      auto& siblings = nodes_[parent].children;
      if (std::find(siblings.begin(), siblings.end(), path) == siblings.end()) siblings.push_back(path);
      nodes_[parent].directory = true;
    }
  }

  void addFile(const std::string& path, std::string contents = {}) {
    nodes_[path].directory = false;
    nodes_[path].contents = std::move(contents);
    const size_t slash = path.find_last_of('/');
    if (slash != std::string::npos) {
      const std::string parent = slash == 0 ? "/" : path.substr(0, slash);
      auto& siblings = nodes_[parent].children;
      if (std::find(siblings.begin(), siblings.end(), path) == siblings.end()) siblings.push_back(path);
      nodes_[parent].directory = true;
    }
  }

  bool exists(const char* path) const { return nodes_.find(path) != nodes_.end(); }
  HalFile open(const char* path) {
    const auto found = nodes_.find(path);
    if (found == nodes_.end()) return {};
    return HalFile(this, path, found->second.directory);
  }

  const Node* node(const std::string& path) const {
    const auto found = nodes_.find(path);
    return found == nodes_.end() ? nullptr : &found->second;
  }

 private:
  friend class HalFile;
  std::map<std::string, Node> nodes_{{"/", Node{true, {}, {}}}};
  bool available_ = true;
};

inline HalFile::HalFile(HalStorage* storage, std::string path, const bool directory)
    : storage_(storage), path_(std::move(path)), directory_(directory) {}

inline uint64_t HalFile::fileSize64() const {
  const auto* entry = storage_ ? storage_->node(path_) : nullptr;
  return entry ? entry->contents.size() : 0;
}

inline int HalFile::read(void* destination, const size_t requested) {
  const auto* entry = storage_ ? storage_->node(path_) : nullptr;
  if (!entry || entry->directory || position_ >= entry->contents.size()) return 0;
  const size_t count = std::min(requested, entry->contents.size() - position_);
  std::memcpy(destination, entry->contents.data() + position_, count);
  position_ += count;
  return static_cast<int>(count);
}

inline size_t HalFile::getName(char* destination, const size_t capacity) const {
  if (!storage_ || !destination || capacity == 0) return 0;
  const size_t slash = path_.find_last_of('/');
  const char* name = path_.c_str() + (slash == std::string::npos ? 0 : slash + 1);
  const size_t length = std::strlen(name);
  if (length >= capacity) return 0;
  std::memcpy(destination, name, length + 1);
  return length;
}

inline HalFile HalFile::openNextFile() {
  const auto* entry = storage_ ? storage_->node(path_) : nullptr;
  if (!entry || !entry->directory || child_ >= entry->children.size()) return {};
  const std::string child = entry->children[child_++];
  const auto* childEntry = storage_->node(child);
  return childEntry ? HalFile(storage_, child, childEntry->directory) : HalFile{};
}

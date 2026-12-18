#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

using String = std::string;
enum class HalStorageReadStatus : uint8_t { Success, NotFound, ParentMissing, Unavailable, IoError, TooLarge };

class HalStorage;

class HalFile {
 public:
  HalFile() = default;
  HalFile(HalStorage* storage, std::string path, bool directory);
  HalFile(HalFile&&) noexcept = default;
  HalFile& operator=(HalFile&&) noexcept = default;
  explicit operator bool() const { return storage_ != nullptr; }
  bool isDirectory() const { return directory_; }
  bool hasError() const;
  uint64_t fileSize64() const;
  int read(void* destination, size_t requested);
  size_t getName(char* destination, size_t capacity) const;
  HalFile openNextFile();
  size_t write(const void* source, size_t count);
  bool sync();
  bool close();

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

  bool failRead = false;
  bool failIteration = false;
  bool failSync = false;
  bool failClose = false;
  bool failWrite = false;
  bool failRename = false;
  bool failInspect = false;
  bool failRemove = false;

  bool mkdir(const char* path, bool = true) {
    if (!available_ || failInspect || !path) return false;
    if (const auto* existing = node(path)) return existing->directory;
    addDirectory(path);
    return true;
  }
  bool ensureDirectoryExists(const char* path) {
    if (!available_ || failInspect || !path) return false;
    if (const auto* existing = node(path)) return existing->directory;
    addDirectory(path);
    return true;
  }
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
    if (!available_ || failInspect || found == nodes_.end()) return {};
    return HalFile(this, path, found->second.directory);
  }

  HalStorageReadStatus readFileChecked(const char* path, String& result, size_t maxBytes) {
    result.clear();
    if (!available_ || failInspect) return HalStorageReadStatus::IoError;
    const auto* entry = node(path);
    if (!entry) {
      const std::string p(path);
      const auto parent = p.substr(0, p.find_last_of('/'));
      return node(parent.empty() ? "/" : parent) ? HalStorageReadStatus::NotFound : HalStorageReadStatus::ParentMissing;
    }
    if (entry->directory) return HalStorageReadStatus::IoError;
    if (entry->contents.size() > maxBytes) return HalStorageReadStatus::TooLarge;
    result = entry->contents;
    return HalStorageReadStatus::Success;
  }
  bool openFileForRead(const char*, const char* path, HalFile& file) {
    file = open(path);
    return static_cast<bool>(file);
  }
  bool openFileForWrite(const char*, const char* path, HalFile& file) {
    if (!available_ || failInspect || (node(path) && node(path)->directory)) return false;
    addFile(path);
    file = open(path);
    return static_cast<bool>(file);
  }
  bool remove(const char* path) {
    const auto* entry = node(path);
    return !failRemove && entry && !entry->directory && eraseNode(path);
  }
  bool rmdir(const char* path) {
    const auto* entry = node(path);
    return !failRemove && entry && entry->directory && entry->children.empty() && eraseNode(path);
  }
  bool rename(const char* from, const char* to) {
    if (failRename || !node(from) || node(to)) return false;
    const std::string old(from), dest(to);
    std::map<std::string, Node> moved;
    for (const auto& [key, entry] : nodes_) {
      if (key == old || key.starts_with(old + "/")) {
        auto copy = entry;
        for (auto& child : copy.children) child = dest + child.substr(old.size());
        moved.emplace(dest + key.substr(old.size()), std::move(copy));
      }
    }
    for (auto it = nodes_.begin(); it != nodes_.end();) {
      if (it->first == old || it->first.starts_with(old + "/"))
        it = nodes_.erase(it);
      else
        ++it;
    }
    auto& oldSiblings = nodes_[old.substr(0, old.find_last_of('/'))].children;
    oldSiblings.erase(std::remove(oldSiblings.begin(), oldSiblings.end(), old), oldSiblings.end());
    nodes_[dest.substr(0, dest.find_last_of('/'))].children.push_back(dest);
    nodes_.insert(moved.begin(), moved.end());
    return true;
  }
  const Node* node(const std::string& path) const {
    const auto found = nodes_.find(path);
    return found == nodes_.end() ? nullptr : &found->second;
  }

 private:
  bool eraseNode(const std::string& path) {
    auto& siblings = nodes_[path.substr(0, path.find_last_of('/'))].children;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), path), siblings.end());
    return nodes_.erase(path) == 1;
  }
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
  if (storage_ && storage_->failRead) return -1;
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

inline size_t HalFile::write(const void* source, const size_t count) {
  if (!storage_ || directory_ || storage_->failWrite) return 0;
  storage_->nodes_[path_].contents.append(static_cast<const char*>(source), count);
  return count;
}

inline bool HalFile::sync() { return storage_ && !storage_->failSync; }

inline bool HalFile::close() {
  const bool ok = storage_ && !storage_->failClose;
  storage_ = nullptr;
  return ok;
}

inline bool HalFile::hasError() const {
  return !storage_ || (directory_ ? storage_->failIteration : storage_->failRead);
}

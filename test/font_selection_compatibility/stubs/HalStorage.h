#pragma once

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct FontRegistryTestNode {
  std::string name;
  std::string path;
  bool directory = true;
  std::vector<FontRegistryTestNode*> children;
  size_t nextChild = 0;
};

class HalFile {
 public:
  HalFile() = default;
  explicit HalFile(FontRegistryTestNode* node) : node_(node) {}
  explicit operator bool() const { return node_ != nullptr; }
  bool isDirectory() const { return node_ && node_->directory; }
  size_t fileSize() const { return node_ ? node_->name.size() : 0; }
  uint64_t fileSize64() const { return fileSize(); }
  int available() const { return 0; }
  int read(void*, size_t) { return 0; }
  size_t write(const void*, size_t) { return 0; }
  bool sync() { return true; }
  HalFile openNextFile() {
    if (!isDirectory() || node_->nextChild >= node_->children.size()) return {};
    return HalFile(node_->children[node_->nextChild++]);
  }
  void getName(char* output, size_t capacity) const {
    if (!output || capacity == 0) return;
    const size_t count = std::min(capacity - 1, node_ ? node_->name.size() : 0u);
    if (count) std::memcpy(output, node_->name.data(), count);
    output[count] = '\0';
  }
  void close() { node_ = nullptr; }

 private:
  FontRegistryTestNode* node_ = nullptr;
};

class HalStorage {
 public:
  HalStorage();
  HalFile open(const char* path) const;
  bool exists(const char* path) const;
  bool remove(const char*) { return false; }
  bool rename(const char*, const char*) { return false; }
  bool openFileForRead(const char*, const char*, HalFile&) { return false; }
  bool openFileForWrite(const char*, const char*, HalFile&) { return false; }
  void reset();
  void addFile(const std::string& path);

 private:
  FontRegistryTestNode* ensure(const std::string& path, bool directory);
  std::unordered_map<std::string, std::unique_ptr<FontRegistryTestNode>> nodes_;
};

extern HalStorage Storage;

#include <HalStorage.h>

#include "SdCardFontRegistry.h"

HalStorage Storage;

HalStorage::HalStorage() { reset(); }

void HalStorage::reset() {
  nodes_.clear();
  ensure("/", true);
  ensure("/.fonts", true);
  ensure("/fonts", true);
}

FontRegistryTestNode* HalStorage::ensure(const std::string& path, const bool directory) {
  auto found = nodes_.find(path);
  if (found != nodes_.end()) {
    found->second->directory = found->second->directory || directory;
    return found->second.get();
  }
  auto node = std::make_unique<FontRegistryTestNode>();
  node->path = path;
  node->directory = directory;
  const size_t slash = path.find_last_of('/');
  node->name = slash == std::string::npos ? path : path.substr(slash + 1);
  auto* result = node.get();
  nodes_.emplace(path, std::move(node));
  if (path != "/") {
    const std::string parent = slash == 0 ? "/" : path.substr(0, slash);
    ensure(parent, true)->children.push_back(result);
  }
  return result;
}

void HalStorage::addFile(const std::string& path) { ensure(path, false); }

HalFile HalStorage::open(const char* path) const {
  if (!path) return {};
  const auto found = nodes_.find(path);
  if (found == nodes_.end()) return {};
  found->second->nextChild = 0;
  return HalFile(found->second.get());
}

bool HalStorage::exists(const char* path) const { return path && nodes_.find(path) != nodes_.end(); }

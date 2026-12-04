#pragma once

#include "Print.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

class Epub {
 public:
  std::unordered_map<std::string, std::vector<uint8_t>> items;
  std::vector<std::string> cssFiles;
  bool stylesheetListAvailable = true;
  unsigned stylesheetDiscoveryCalls = 0;

  bool ensureCssFilesDiscovered() {
    ++stylesheetDiscoveryCalls;
    return stylesheetListAvailable;
  }

  const std::vector<std::string>& getCssFiles() const { return cssFiles; }

  bool getItemSize(const std::string& path, size_t* size) const {
    if (!size) return false;
    const auto found = items.find(path);
    if (found == items.end()) return false;
    *size = found->second.size();
    return true;
  }

  uint8_t* readItemContentsToBytes(const std::string& path, size_t* size, bool trailingNullByte = false) const {
    if (!size) return nullptr;
    const auto found = items.find(path);
    if (found == items.end()) return nullptr;
    *size = found->second.size();
    const size_t allocationSize = *size + (trailingNullByte ? 1u : 0u);
    auto* result = static_cast<uint8_t*>(std::malloc(allocationSize == 0 ? 1 : allocationSize));
    if (!result) return nullptr;
    if (*size != 0) std::memcpy(result, found->second.data(), *size);
    if (trailingNullByte) result[*size] = 0;
    return result;
  }

  bool getItemIntegrityInfo(const std::string& path, size_t* size, uint32_t* crc32) const {
    if (!size || !crc32) return false;
    const auto found = items.find(path);
    if (found == items.end()) return false;
    *size = found->second.size();
    uint32_t value = 0xffffffffu;
    for (uint8_t byte : found->second) {
      value ^= byte;
      for (unsigned bit = 0; bit < 8; ++bit) value = (value >> 1) ^ (0xedb88320u & (0u - (value & 1u)));
    }
    *crc32 = ~value;
    return true;
  }

  bool readItemContentsToStream(const std::string& path, Print& output, size_t chunkSize,
                                bool /*allowEarlyStop*/ = false) const {
    const auto found = items.find(path);
    if (found == items.end() || chunkSize == 0) return false;
    const auto& bytes = found->second;
    for (size_t offset = 0; offset < bytes.size();) {
      const size_t count = std::min(chunkSize, bytes.size() - offset);
      if (output.write(bytes.data() + offset, count) != count) return false;
      offset += count;
    }
    return true;
  }
};

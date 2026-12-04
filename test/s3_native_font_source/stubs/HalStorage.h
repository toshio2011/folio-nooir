#pragma once

#include <cstdint>

class HalFile {
 public:
  HalFile() = default;
  HalFile(const HalFile&) = default;
  HalFile(HalFile&&) = default;
  HalFile& operator=(const HalFile&) = default;
  HalFile& operator=(HalFile&&) = default;
  bool isOpen() const { return false; }
  uint64_t fileSize64() const { return 0; }
  void getModifyDateTime(uint16_t*, uint16_t*) const {}
  bool seek64(uint64_t) { return false; }
  int read(uint8_t*, unsigned long) { return 0; }
};

class HalStorage {
 public:
  HalFile open(const char*) const { return {}; }
};

extern HalStorage Storage;

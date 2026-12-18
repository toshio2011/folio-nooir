#pragma once

#include <cstddef>
#include <cstdint>

class HalFile {
 public:
  bool sync() { return false; }
  bool close() { return true; }
  size_t write(const uint8_t*, size_t) { return 0; }
  int read(uint8_t*, size_t) { return 0; }
  uint64_t fileSize64() const { return 0; }
  size_t getName(char*, size_t) { return 0; }
  bool isDirectory() const { return false; }
  HalFile openNextFile() { return {}; }
  explicit operator bool() const { return false; }
};

class HalStorage {
 public:
  bool ready() const { return false; }
  bool ensureDirectoryExists(const char*) { return false; }
  bool exists(const char*) { return false; }
  bool openFileForWrite(const char*, const char*, HalFile&) { return false; }
  bool openFileForRead(const char*, const char*, HalFile&) { return false; }
  bool remove(const char*) { return false; }
  HalFile open(const char*) { return {}; }
};
inline HalStorage Storage;

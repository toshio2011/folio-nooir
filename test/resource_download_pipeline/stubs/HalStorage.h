#pragma once
#include <cstddef>
#include <cstdint>
class HalFile {
 public:
  bool sync();
  bool close();
  size_t write(const uint8_t*, size_t);
  size_t getName(char*, size_t);
  bool isDirectory() const;
  HalFile openNextFile();
  explicit operator bool() const;
};
class HalStorage {
 public:
  bool ready() const;
  bool ensureDirectoryExists(const char*);
  bool exists(const char*);
  bool openFileForWrite(const char*, const char*, HalFile&);
  bool remove(const char*);
  HalFile open(const char*);
};

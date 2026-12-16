#include <HttpDownloader.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "ResourceDownloadAdapters.h"

bool HalFile::sync() { return false; }
bool HalFile::close() { return false; }
size_t HalFile::write(const uint8_t*, size_t) { return 0; }
size_t HalFile::getName(char*, size_t) { return 0; }
bool HalFile::isDirectory() const { return false; }
HalFile HalFile::openNextFile() { return {}; }
HalFile::operator bool() const { return false; }

bool HalStorage::ready() const { return false; }
bool HalStorage::ensureDirectoryExists(const char*) { return false; }
bool HalStorage::exists(const char*) { return false; }
bool HalStorage::openFileForWrite(const char*, const char*, HalFile&) { return false; }
bool HalStorage::remove(const char*) { return false; }
HalFile HalStorage::open(const char*) { return {}; }

bool HttpDownloader::fetchVerifiedHttps(const std::string&, const DataCallback&, const char* const*, size_t, bool*) {
  return false;
}

int main() {
  ResourceDownload::PlatformSha256 sha;
  char output[65]{};
  constexpr char expected[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
  const uint8_t input[] = {'a', 'b', 'c'};
  if (!sha.begin() || !sha.update(input, sizeof(input)) || !sha.finish(output) || std::strcmp(output, expected)) {
    std::fprintf(stderr, "Platform SHA-256 adapter failed known-answer test: %s\n", output);
    return 1;
  }
  std::puts("PASS: platform SHA-256 matches the abc known-answer vector");
  return 0;
}

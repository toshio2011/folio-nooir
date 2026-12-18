#include <HttpDownloader.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "ResourceDownloadAdapters.h"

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

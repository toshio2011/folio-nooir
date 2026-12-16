#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
class HttpDownloader {
 public:
  using DataCallback = std::function<bool(const uint8_t*, size_t)>;
  static bool fetchVerifiedHttps(const std::string&, const DataCallback&, const char* const*, size_t, bool*);
};

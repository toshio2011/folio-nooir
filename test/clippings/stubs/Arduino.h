#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

class String {
 public:
  String() = default;
  String(const char* value) : value_(value ? value : "") {}
  String(const std::string& value) : value_(value) {}
  String operator+(const char* suffix) const { return String(value_ + (suffix ? suffix : "")); }
  bool concat(const char* suffix) {
    if (!suffix) return false;
    value_ += suffix;
    return true;
  }
  const char* c_str() const { return value_.c_str(); }
  size_t length() const { return value_.size(); }

 private:
  std::string value_;
};

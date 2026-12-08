#pragma once

#include <EpdFontFamily.h>

#include <cstdint>
#include <map>
#include <set>

class GfxRenderer {
 public:
  const std::map<int, EpdFontFamily>& getFontMap() const { return fonts_; }

  bool registerRuntimeFontFamily(const int fontId, const EpdFontFamily& family, const uint8_t pointSize) {
    if (fontId <= 0 || pointSize == 0 || fonts_.count(fontId) != 0) return false;
    fonts_.emplace(fontId, family);
    runtimeIds_.insert(fontId);
    return true;
  }

  bool unregisterRuntimeFontFamily(const int fontId) {
    if (runtimeIds_.erase(fontId) == 0) return false;
    fonts_.erase(fontId);
    return true;
  }

  void setFallbackFont(int fontId, int fallbackId) { fallbackMap_[fontId] = fallbackId; }
  void removeFallbackFont(int fontId) { fallbackMap_.erase(fontId); }

 private:
  std::map<int, EpdFontFamily> fonts_;
  std::set<int> runtimeIds_;
  std::map<int, int> fallbackMap_;
};

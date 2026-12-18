#pragma once

#include <cstdio>
#include <cstring>

#include "SdCardFontSystem.h"

class FontInstaller {
 public:
  explicit FontInstaller(SdCardFontRegistry&) {}
  bool ensureFamilyDir(const char*) { return true; }
  bool validateCpfontFile(const char*) { return true; }
  void refreshRegistry() {}
  static void buildFontPath(const char* family, const char* filename, char* output, size_t capacity) {
    std::snprintf(output, capacity, "/.fonts/%s/%s", family, filename);
  }
};

#pragma once

#include <HalStorage.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "SdCardFontSystem.h"

class FontInstaller {
 public:
  explicit FontInstaller(SdCardFontRegistry&) {}
  bool ensureFamilyDir(const char* family) {
    if (!family) return false;
    const std::string path = std::string(SdCardFontRegistry::defaultWriteRoot()) + "/" + family;
    return Storage.ensureDirectoryExists(path.c_str());
  }
  bool validateCpfontFile(const char* path) {
    HalFile file;
    return path && Storage.openFileForRead("FONT", path, file) && file.fileSize64() > 100 && file.close();
  }
  void refreshRegistry() {}
  static void buildFontPath(const char* family, const char* filename, char* output, const size_t capacity) {
    std::snprintf(output, capacity, "%s/%s/%s", SdCardFontRegistry::defaultWriteRoot(), family, filename);
  }
};

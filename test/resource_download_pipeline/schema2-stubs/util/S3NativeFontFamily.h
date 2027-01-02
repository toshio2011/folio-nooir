#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>

#include "FixtureInstallCounters.h"

class S3NativeFontFamily {
 public:
  bool loadStyleSet(const std::array<std::string, 4>& paths, uint8_t, bool) {
    size_t index = 0;
    for (const auto& path : paths) {
      FILE* file = std::fopen(path.c_str(), "rb");
      if (!file) return false;
      unsigned char header[4]{};
      const size_t count = std::fread(header, 1, sizeof(header), file);
      std::fclose(file);
      const bool ttf = count == 4 && header[0] == 0 && header[1] == 1 && header[2] == 0 && header[3] == 0;
      const bool otf = count == 4 && header[0] == 'O' && header[1] == 'T' && header[2] == 'T' && header[3] == 'O';
      if (!ttf && !otf) return false;
      if (index++ == 0 && schema2_fixture::cancelDuringNativeValidation)
        *schema2_fixture::cancelDuringNativeValidation = true;
    }
    return true;
  }
};

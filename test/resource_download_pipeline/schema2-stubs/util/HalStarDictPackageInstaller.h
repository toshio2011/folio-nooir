#pragma once

#include <HalStorage.h>

#include <cstdio>

#include "FixtureInstallCounters.h"

namespace StarDictZipPackage {
enum class Result : unsigned char { Installed, InvalidPackage, Canceled };
using Progress = bool (*)(void*, uint64_t, uint64_t);
inline Result installFromSd(HalStorage&, const char* path, const char*, Progress progress, void* context) {
  if (!path) return Result::InvalidPackage;
  HalFile file;
  uint8_t prefix[2]{};
  if (!Storage.openFileForRead("DICT", path, file) || file.read(prefix, sizeof(prefix)) != 2 || prefix[0] != 'P' ||
      prefix[1] != 'K' || !file.close())
    return Result::InvalidPackage;
  if (progress && !progress(context, 1, 1)) return Result::Canceled;
  ++schema2_fixture::dictionaryInstalls;
  return Result::Installed;
}
}  // namespace StarDictZipPackage

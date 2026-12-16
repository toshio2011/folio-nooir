#pragma once

#include "StarDictZipPackage.h"

class HalStorage;

namespace StarDictZipPackage {

// Imports an already-present SD archive to /.dictionaries/<id>. This is a
// user-initiated/offline path; the archive's provenance or publisher is not
// inferred from local integrity checks. Existing dictionary folders are never
// overwritten. The caller verifies any online catalog signature/hash before
// invoking the same package importer for downloaded bytes.
Result installFromSd(HalStorage& storage, const char* archivePath, const char* id, ProgressFn progress = nullptr,
                     void* progressContext = nullptr);

}  // namespace StarDictZipPackage

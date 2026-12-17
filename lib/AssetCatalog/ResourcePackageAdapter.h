#pragma once

#include "AssetCatalog.h"
#include "ResourcePackageBridge.h"

namespace AssetCatalog {

// Converts an authenticated schema-2 entry into the already shared bounded
// package plan. This function does not fetch or install the package.
ResourcePackageBridge::Result makeResourcePackagePlan(const Metadata& catalog, const Entry& entry, const char* deviceId,
                                                      const char* firmware, ResourcePackageBridge::Plan& output);

// Select an exact set of compatible bitmap font sizes from an authenticated catalog.
// Returned pointers refer to the catalog and remain valid while it is retained.
ResourcePackageBridge::Result selectBitmapFamilyEntries(const Catalog& catalog, const char* familyId,
                                                        const char* version, const uint8_t* selectedPointSizes,
                                                        size_t selectedCount, const char* deviceId,
                                                        const char* firmware, const Entry** outputEntries,
                                                        size_t outputCapacity, size_t& outputCount);

}  // namespace AssetCatalog

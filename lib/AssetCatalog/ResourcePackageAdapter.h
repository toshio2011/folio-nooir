#pragma once

#include "AssetCatalog.h"
#include "ResourcePackageBridge.h"

namespace AssetCatalog {

// Converts an authenticated schema-2 entry into the already shared bounded
// package plan. This function does not fetch or install the package.
ResourcePackageBridge::Result makeResourcePackagePlan(const Metadata& catalog, const Entry& entry, const char* deviceId,
                                                      const char* firmware, ResourcePackageBridge::Plan& output);

}  // namespace AssetCatalog

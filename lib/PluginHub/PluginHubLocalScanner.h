#pragma once

#include <HalStorage.h>
#include <stddef.h>
#include <stdint.h>

#include "PluginHubManifestReader.h"

namespace PluginHubOffline {

constexpr size_t kMaxLocalDirectoryEntries = 256;
constexpr size_t kMaxLocalPluginFolders = 128;
constexpr size_t kLocalManifestReadChunkSize = 128;

struct LocalScanReport {
  uint16_t directoryEntriesVisited = 0;
  uint16_t pluginFoldersVisited = 0;
  uint16_t invalidManifests = 0;
  uint8_t entriesAdded = 0;
  bool storageUnavailable = false;
  bool truncated = false;
};

// Scans only direct-child plugin folders in upstream root-precedence order.
// Rows are unverified display metadata; no package content is written or run.
// Keep `reader` and `catalog` in activity-owned or static storage.
LocalScanReport scanLocalManifests(HalStorage& storage, ManifestReader& reader, Catalog& catalog);

}  // namespace PluginHubOffline

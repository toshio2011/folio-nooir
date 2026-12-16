#include "PluginHubLocalScanner.h"

#include <stdio.h>
#include <string.h>

namespace PluginHubOffline {
namespace {

constexpr const char* kPluginRoots[] = {"/.crosspoint/plugins", "/plugins", "/.plugins"};

bool isSafeFolderName(const char* value) {
  if (!value || value[0] == '\0') return false;
  for (size_t i = 0; value[i] != '\0'; ++i) {
    if (i + 1 >= kIdCapacity) return false;
    const char c = value[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

bool formatPath(char* destination, const size_t capacity, const char* root, const char* folder, const char* suffix) {
  const int length = snprintf(destination, capacity, "%s/%s/%s", root, folder, suffix);
  return length > 0 && static_cast<size_t>(length) < capacity;
}

}  // namespace

LocalScanReport scanLocalManifests(HalStorage& storage, ManifestReader& reader, Catalog& catalog) {
  LocalScanReport report;
  catalog.clear();
  if (!storage.ready()) {
    report.storageUnavailable = true;
    return report;
  }

  // Reuse the same bounded scratch area for paths and SD read chunks to keep
  // stack use below 192 bytes, excluding small HalFile handles and counters.
  union Scratch {
    char path[96];
    char chunk[kLocalManifestReadChunkSize];
  } scratch{};
  char folderName[kIdCapacity + 1] = {};

  for (const char* rootPath : kPluginRoots) {
    HalFile root = storage.open(rootPath);
    if (!root || !root.isDirectory()) continue;

    for (HalFile entry = root.openNextFile(); entry; entry = root.openNextFile()) {
      if (report.directoryEntriesVisited >= kMaxLocalDirectoryEntries) {
        report.truncated = true;
        return report;
      }
      ++report.directoryEntriesVisited;
      if (!entry.isDirectory()) continue;
      if (report.pluginFoldersVisited >= kMaxLocalPluginFolders) {
        report.truncated = true;
        return report;
      }
      ++report.pluginFoldersVisited;

      folderName[0] = '\0';
      const size_t nameLength = entry.getName(folderName, sizeof(folderName));
      if (nameLength == 0 || nameLength >= sizeof(folderName) || !isSafeFolderName(folderName) ||
          catalog.find(folderName)) {
        continue;
      }

      if (!formatPath(scratch.path, sizeof(scratch.path), rootPath, folderName, ".installing")) {
        ++report.invalidManifests;
        continue;
      }
      if (storage.exists(scratch.path)) {
        continue;
      }

      const bool hasDeviceManifest =
          formatPath(scratch.path, sizeof(scratch.path), rootPath, folderName, "device.json") &&
          storage.exists(scratch.path);
      const bool hasWebScript = formatPath(scratch.path, sizeof(scratch.path), rootPath, folderName, "plugin.js") &&
                                storage.exists(scratch.path);
      const bool hasDisplayManifest =
          formatPath(scratch.path, sizeof(scratch.path), rootPath, folderName, "manifest.json") &&
          storage.exists(scratch.path);
      if (!hasDeviceManifest && !hasWebScript && !hasDisplayManifest) continue;
      const char* metadataFile = hasDeviceManifest ? "device.json" : "manifest.json";
      const ManifestReader::SourceKind source = hasDeviceManifest ? ManifestReader::SourceKind::DeviceManifest
                                                                   : ManifestReader::SourceKind::DisplayManifest;
      const uint8_t surfaces = static_cast<uint8_t>((hasWebScript ? BrowserPlugin : 0) |
                                                    (hasDeviceManifest ? DeviceManifest : 0) |
                                                    (hasDisplayManifest ? DisplayManifest : 0));
      if (!hasDeviceManifest && !hasDisplayManifest) {
        if (catalog.add({folderName, folderName, "0.0.0", 0, surfaces}) == Result::Ok) {
          ++report.entriesAdded;
        } else {
          ++report.invalidManifests;
        }
        continue;
      }
      const auto parseFile = [&](const char* fileName, const ManifestReader::SourceKind fileKind) {
        if (!formatPath(scratch.path, sizeof(scratch.path), rootPath, folderName, fileName))
          return Result::InvalidDescriptor;
        HalFile manifest = storage.open(scratch.path);
        if (!manifest || manifest.isDirectory()) return Result::InvalidDescriptor;
        const uint64_t fileSize = manifest.fileSize64();
        if (fileSize == 0 || fileSize > ManifestReader::kMaxManifestBytes || !reader.reset(folderName))
          return Result::InvalidDescriptor;

        uint64_t remaining = fileSize;
        while (remaining > 0) {
          const size_t request =
              remaining < sizeof(scratch.chunk) ? static_cast<size_t>(remaining) : sizeof(scratch.chunk);
          const int bytesRead = manifest.read(scratch.chunk, request);
          if (bytesRead <= 0 || static_cast<size_t>(bytesRead) > request ||
              reader.feed(scratch.chunk, static_cast<size_t>(bytesRead)) != ManifestReader::Status::Ready)
            return Result::InvalidDescriptor;
          remaining -= static_cast<size_t>(bytesRead);
        }
        return reader.finish(catalog, fileKind, surfaces);
      };

      Result result = parseFile(metadataFile, source);
      if (result == Result::InvalidDescriptor && hasDeviceManifest && hasDisplayManifest)
        result = parseFile("manifest.json", ManifestReader::SourceKind::DisplayManifest);
      if (result == Result::InvalidDescriptor && hasWebScript && !hasDisplayManifest) {
        result = catalog.add({folderName, folderName, "0.0.0", 0, surfaces});
      }
      if (result == Result::Ok) {
        ++report.entriesAdded;
      } else if (result == Result::CatalogFull) {
        report.truncated = true;
        return report;
      } else if (result != Result::DuplicateId) {
        ++report.invalidManifests;
      }
    }
  }
  return report;
}

}  // namespace PluginHubOffline

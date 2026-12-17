#include "ResourcePackageAdapter.h"

#include <cstdio>
#include <cstring>

namespace AssetCatalog {
namespace {
const char* categoryName(const Kind kind) {
  switch (kind) {
    case Kind::Hyphenation:
      return "hyphenation";
    case Kind::Translation:
      return "language";
    case Kind::BitmapFont:
      return "bitmap-font";
    case Kind::NativeFont:
      return "native-font";
    case Kind::Dictionary:
      return "dictionary";
  }
  return nullptr;
}

struct Device {
  uint8_t mask;
  const char* id;
};

constexpr Device kDevices[] = {{DEVICE_X3, "x3"},
                               {DEVICE_ORIGINAL_X4, "x4"},
                               {DEVICE_X4_PRO, "x4-pro"},
                               {DEVICE_X4_CLASSIC, "x4-classic"},
                               {DEVICE_PICCO, "picco"}};
}  // namespace

ResourcePackageBridge::Result makeResourcePackagePlan(const Metadata& catalog, const Entry& entry, const char* deviceId,
                                                      const char* firmware, ResourcePackageBridge::Plan& output) {
  const char* category = categoryName(catalog.kind);
  if (catalog.schema != 2 || !category || !catalog.firmware[0] || !firmware ||
      (catalog.channel != Channel::Stable && catalog.channel != Channel::Rc) ||
      std::strcmp(catalog.firmware, firmware) != 0 || !deviceId ||
      !compatible(catalog, entry, firmware, [&]() -> uint8_t {
        for (const auto& device : kDevices) {
          if (std::strcmp(device.id, deviceId) == 0) return device.mask;
        }
        return 0;
      }()))
    return ResourcePackageBridge::Result::INCOMPATIBLE_TARGET;

  for (size_t i = 0; i < 40; ++i) {
    const char c = catalog.revision[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return ResourcePackageBridge::Result::INVALID_METADATA;
  }
  if (catalog.revision[40] != '\0') return ResourcePackageBridge::Result::INVALID_METADATA;

  char releaseTag[64]{};
  const char* channel = catalog.channel == Channel::Stable ? "stable" : "rc";
  const int releaseTagSize =
      std::snprintf(releaseTag, sizeof(releaseTag), "resources-%s-%s", channel, catalog.revision);
  if (releaseTagSize < 0 || static_cast<size_t>(releaseTagSize) >= sizeof(releaseTag))
    return ResourcePackageBridge::Result::INVALID_METADATA;

  char assetPath[ResourcePackageBridge::MAX_PATH_BYTES + 1]{};
  if (!immutableAssetPath(catalog, entry, assetPath, sizeof(assetPath)))
    return ResourcePackageBridge::Result::INVALID_PATH;
  const char* extension = std::strrchr(assetPath, '.');
  if (!extension) return ResourcePackageBridge::Result::INVALID_PATH;
  char releaseAssetName[80]{};
  const int releaseAssetSize =
      std::snprintf(releaseAssetName, sizeof(releaseAssetName), "%s%s", entry.sha256, extension);
  if (releaseAssetSize < 0 || static_cast<size_t>(releaseAssetSize) >= sizeof(releaseAssetName))
    return ResourcePackageBridge::Result::INVALID_METADATA;

  const char* compatibleIds[sizeof(kDevices) / sizeof(kDevices[0])]{};
  size_t compatibleCount = 0;
  for (const auto& device : kDevices) {
    if ((entry.devices & device.mask) != 0) compatibleIds[compatibleCount++] = device.id;
  }
  const char* compatibleFirmware[] = {catalog.firmware};

  ResourcePackageBridge::WebsiteEntryView view{};
  view.category = category;
  view.id = entry.code;
  view.version = entry.version;
  view.assetPath = assetPath;
  view.sha256 = entry.sha256;
  view.format = entry.assetFormat;
  view.license = entry.license;
  view.releaseTag = releaseTag;
  view.releaseAssetName = releaseAssetName;
  view.bytes = entry.bytes;
  view.pointSize = entry.pointSize;
  view.minPointSize = entry.minPointSize;
  view.maxPointSize = entry.maxPointSize;
  view.styleMask = entry.styleMask;
  view.compatibleDeviceIds = compatibleIds;
  view.compatibleDeviceCount = compatibleCount;
  view.compatibleFirmware = compatibleFirmware;
  view.compatibleFirmwareCount = 1;

  return ResourcePackageBridge::makePlan(view, {deviceId, firmware}, output);
}

ResourcePackageBridge::Result selectBitmapFamilyEntries(const Catalog& catalog, const char* familyId,
                                                        const char* version, const uint8_t* selectedPointSizes,
                                                        const size_t selectedCount, const char* deviceId,
                                                        const char* firmware, const Entry** outputEntries,
                                                        const size_t outputCapacity, size_t& outputCount) {
  outputCount = 0;
  if (outputEntries) {
    const size_t clearCount = outputCapacity < 16 ? outputCapacity : 16;
    for (size_t i = 0; i < clearCount; ++i) outputEntries[i] = nullptr;
  }
  if (!familyId || !*familyId || !version || !*version || !selectedPointSizes || !selectedCount || selectedCount > 16 ||
      !outputEntries || outputCapacity < selectedCount || !deviceId || !firmware || catalog.schema != 2 ||
      catalog.kind != Kind::BitmapFont || !catalog.count || catalog.count > MAX_ENTRIES)
    return ResourcePackageBridge::Result::INVALID_METADATA;

  for (size_t selected = 0; selected < selectedCount; ++selected) {
    const uint8_t pointSize = selectedPointSizes[selected];
    if (pointSize < 8 || pointSize > 22) return ResourcePackageBridge::Result::INVALID_METADATA;
    for (size_t prior = 0; prior < selected; ++prior)
      if (selectedPointSizes[prior] == pointSize) return ResourcePackageBridge::Result::INVALID_METADATA;

    const Entry* match = nullptr;
    for (size_t i = 0; i < catalog.count; ++i) {
      const Entry& entry = catalog.entries[i];
      if (std::strcmp(entry.code, familyId) != 0) continue;
      if (std::strcmp(entry.version, version) != 0) return ResourcePackageBridge::Result::INVALID_METADATA;
      if (!match)
        match = &entry;
      else if (std::strcmp(match->assetFormat, entry.assetFormat) != 0 ||
               std::strcmp(match->license, entry.license) != 0 || match->devices != entry.devices ||
               match->styleMask != entry.styleMask)
        return ResourcePackageBridge::Result::INVALID_METADATA;
      if (entry.pointSize == pointSize) {
        if (outputEntries[selected]) return ResourcePackageBridge::Result::INVALID_METADATA;
        outputEntries[selected] = &entry;
      }
    }
    if (!outputEntries[selected]) return ResourcePackageBridge::Result::INVALID_METADATA;
    ResourcePackageBridge::Plan plan{};
    const auto result = makeResourcePackagePlan(catalog, *outputEntries[selected], deviceId, firmware, plan);
    if (result != ResourcePackageBridge::Result::OK) {
      for (size_t i = 0; i <= selected; ++i) outputEntries[i] = nullptr;
      return result;
    }
  }
  outputCount = selectedCount;
  return ResourcePackageBridge::Result::OK;
}

}  // namespace AssetCatalog

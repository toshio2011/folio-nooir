#pragma once

#include <AssetCatalog.h>
#include <ReleaseAssetPolicy.h>

namespace VerifiedResourceInstall {
struct ResourceCatalogDevice {
  const char* id = nullptr;
  uint8_t mask = 0;

  constexpr bool permits(AssetCatalog::Kind kind, bool s3Pilot) const {
    if (!mask) return false;
    if (mask == AssetCatalog::DEVICE_X3 || mask == AssetCatalog::DEVICE_ORIGINAL_X4)
      return kind != AssetCatalog::Kind::NativeFont;
    return s3Pilot && (kind == AssetCatalog::Kind::Translation || kind == AssetCatalog::Kind::Hyphenation ||
                       kind == AssetCatalog::Kind::NativeFont);
  }
};

constexpr ResourceCatalogDevice resourceCatalogDevice(release_asset_policy::Target target) {
  using Target = release_asset_policy::Target;
  switch (target) {
    case Target::X3:
      return {"x3", AssetCatalog::DEVICE_X3};
    case Target::OriginalX4:
      return {"x4", AssetCatalog::DEVICE_ORIGINAL_X4};
    case Target::X4Pro:
      return {"x4-pro", AssetCatalog::DEVICE_X4_PRO};
    case Target::X4Classic:
      return {"x4-classic", AssetCatalog::DEVICE_X4_CLASSIC};
    case Target::Picco:
      return {"picco", AssetCatalog::DEVICE_PICCO};
    case Target::Unknown:
      return {};
  }
  return {};
}
}  // namespace VerifiedResourceInstall

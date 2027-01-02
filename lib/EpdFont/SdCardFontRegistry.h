#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

namespace SdCardFontSizeSelection {

inline uint8_t nearestAvailablePointSize(const std::vector<uint8_t>& availableSizes, uint8_t requestedSize) {
  if (availableSizes.empty()) return 0;
  const auto distance = [requestedSize](const uint8_t size) {
    return size > requestedSize ? size - requestedSize : requestedSize - size;
  };
  return *std::min_element(availableSizes.begin(), availableSizes.end(),
                           [&distance](const uint8_t left, const uint8_t right) {
                             const int leftDistance = distance(left);
                             const int rightDistance = distance(right);
                             return leftDistance == rightDistance ? left < right : leftDistance < rightDistance;
                           });
}

}  // namespace SdCardFontSizeSelection

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
namespace sd_card_font_registry {

// Shared by SD discovery and the S3 native face validator. Keep style-file
// interpretation header-only so host font-engine tests can use the exact same
// classifier without linking the HalStorage-backed registry implementation.
inline int nativeStyleIndex(const std::string& family, const char* filename) {
  if (!filename) return -1;
  std::string stem(filename);
  constexpr char kStageSuffix[] = ".part";
  if (stem.size() > sizeof(kStageSuffix) - 1 &&
      stem.compare(stem.size() - (sizeof(kStageSuffix) - 1), sizeof(kStageSuffix) - 1, kStageSuffix) == 0)
    stem.resize(stem.size() - (sizeof(kStageSuffix) - 1));
  const size_t dot = stem.find_last_of('.');
  if (dot == std::string::npos) return -1;
  stem.resize(dot);
  std::string familyLower(family);
  std::transform(familyLower.begin(), familyLower.end(), familyLower.begin(),
                 [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  std::transform(stem.begin(), stem.end(), stem.begin(),
                 [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (stem.size() <= familyLower.size() || stem.compare(0, familyLower.size(), familyLower) != 0 ||
      (stem[familyLower.size()] != '-' && stem[familyLower.size()] != '_'))
    return -1;
  const std::string suffix = stem.substr(familyLower.size() + 1);
  if (suffix == "regular") return 0;
  if (suffix == "bold") return 1;
  if (suffix == "italic") return 2;
  if (suffix == "bolditalic" || suffix == "bold-italic" || suffix == "bold_italic") return 3;
  return -1;
}

}  // namespace sd_card_font_registry
#endif

struct SdCardFontFileInfo {
  std::string path;   // v4 on-disk naming: "/<root>/<Family>/<Family>_<size>.cpfont"
                      // where <root> is "/.fonts" (preferred, hidden) or "/fonts" (visible).
                      // e.g. "/.fonts/NotoSansCJK/NotoSansCJK_14.cpfont"
  uint8_t pointSize;  // parsed from filename: 14
  uint8_t style;      // always 0 in v4 (all 4 styles bundled in one file);
                      // kept for potential future formats
};

struct SdCardFontFamilyInfo {
  std::string name;  // directory name, e.g. "NotoSansCJK"
  std::vector<SdCardFontFileInfo> files;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  // S3-only scalable SD source. A complete native face set may coexist with
  // CPFONT files for bitmap fallback; the S3 manager validates and prefers
  // the native set at supported physical point sizes.
  std::string nativeFontPath;
  std::array<std::string, 4> nativeStylePaths{};
  bool hasNativeStyleSet() const {
    for (const auto& path : nativeStylePaths)
      if (path.empty()) return false;
    return true;
  }
  bool hasNativeStyleSetAtPointSize(uint8_t pointSize) const {
    return hasNativeStyleSet() && pointSize >= 8 && pointSize <= 22;
  }
#endif

  const SdCardFontFileInfo* findFile(uint8_t size, uint8_t style = 0) const;
  const SdCardFontFileInfo* findClosestReaderSize(uint8_t requestedPointSize, uint8_t style = 0) const;
  bool hasSize(uint8_t size) const;
  // Interface-font families must provide the three built-in UI sizes so every
  // UI font ID can be mapped without scaling or changing screen geometry.
  bool hasInterfaceSizes() const { return hasSize(8) && hasSize(10) && hasSize(12); }
  std::vector<uint8_t> availableSizes() const;
};

class SdCardFontRegistry {
 public:
  static constexpr int MAX_SD_FAMILIES = 128;
  // Two top-level roots are scanned at discovery time. Hidden is preferred
  // when creating new installs; both are read from if present.
  static constexpr const char* FONTS_DIR_HIDDEN = "/.fonts";
  static constexpr const char* FONTS_DIR_VISIBLE = "/fonts";

  // Returns the existing root for `familyName` (the one that contains
  // /<root>/<familyName>/), or nullptr if the family is not installed in
  // either root. Used by writers to keep re-installs in their existing dir.
  static const char* findFamilyRoot(const char* familyName);

  // Returns the root path that should be used when creating a brand-new
  // family on disk (no prior install): the existing root if exactly one of
  // the two roots exists, otherwise the hidden root.
  static const char* defaultWriteRoot();

  // Scan SD card, populate families_. Returns true if any families found.
  bool discover();

  const std::vector<SdCardFontFamilyInfo>& getFamilies() const { return families_; }
  const SdCardFontFamilyInfo* findFamily(const std::string& name) const;
  int getFamilyIndex(const std::string& name) const;
  int getFamilyCount() const { return static_cast<int>(families_.size()); }

 private:
  std::vector<SdCardFontFamilyInfo> families_;  // sorted alphabetically

  static bool parseFilename(const char* filename, uint8_t& size, uint8_t& style);
  static bool scanDirectory(const char* dirPath, SdCardFontFamilyInfo& family);
  // Scan one root (e.g. "/.fonts"), append families to `out`, dedup by name.
  static void scanRoot(const char* rootPath, std::vector<SdCardFontFamilyInfo>& out);
};

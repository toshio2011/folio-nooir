#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace SdCardFontSizeSelection {

inline uint8_t nearestAvailablePointSize(const std::vector<uint8_t>& availableSizes, uint8_t requestedSize) {
  if (availableSizes.empty()) return 0;
  return *std::min_element(
      availableSizes.begin(), availableSizes.end(), [requestedSize](const uint8_t left, const uint8_t right) {
        const int leftDistance = left > requestedSize
                                     ? left - requestedSize
                                     : requestedSize - left;
        const int rightDistance = right > requestedSize
                                      ? right - requestedSize
                                      : requestedSize - right;
        return leftDistance == rightDistance
                   ? left < right
                   : leftDistance < rightDistance;
      });
}

}  // namespace SdCardFontSizeSelection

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
  static void scanDirectory(const char* dirPath, SdCardFontFamilyInfo& family);
  // Scan one root (e.g. "/.fonts"), append families to `out`, dedup by name.
  static void scanRoot(const char* rootPath, std::vector<SdCardFontFamilyInfo>& out);
};

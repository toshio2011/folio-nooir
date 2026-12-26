#pragma once

#include <cstdio>
#include <cstring>

#include "ReaderFontPreference.h"

// S3 native-font entries reuse schema-2 NativeFont rows. One signed row names
// each immutable face as <stable-family-id>-<style>; it is not a new catalog
// format. The four rows are staged and published as one existing font-family
// transaction. C3 continues to install CPFONT rows through its bitmap path.
namespace native_font_catalog_policy {
struct Family {
  const char* id;
  const char* directory;
  const char* displayName;
};

inline constexpr Family kFamilies[] = {{reader_font_preference::kLexendDeca, "LexendDeca", "Lexend Deca"},
                                       {reader_font_preference::kBitter, "Bitter", "Bitter"},
                                       {reader_font_preference::kNotoSerif, "NotoSerif", "Noto Serif"}};
inline constexpr const char* kStyleSuffixes[] = {"regular", "bold", "italic", "bold-italic"};

inline const Family* familyById(const char* id) {
  if (!id) return nullptr;
  for (const auto& family : kFamilies)
    if (std::strcmp(id, family.id) == 0) return &family;
  return nullptr;
}

inline bool makeFaceCode(const char* familyId, const uint8_t style, char* output, const size_t capacity) {
  const Family* family = familyById(familyId);
  if (!family || style >= sizeof(kStyleSuffixes) / sizeof(kStyleSuffixes[0]) || !output || !capacity) return false;
  const int length = std::snprintf(output, capacity, "%s-%s", family->id, kStyleSuffixes[style]);
  return length > 0 && static_cast<size_t>(length) < capacity;
}

inline bool parseFaceCode(const char* code, const Family*& family, uint8_t& style) {
  family = nullptr;
  if (!code) return false;
  for (const auto& candidate : kFamilies) {
    for (uint8_t candidateStyle = 0; candidateStyle < sizeof(kStyleSuffixes) / sizeof(kStyleSuffixes[0]);
         ++candidateStyle) {
      char expected[48]{};
      if (!makeFaceCode(candidate.id, candidateStyle, expected, sizeof(expected))) return false;
      if (std::strcmp(code, expected) == 0) {
        family = &candidate;
        style = candidateStyle;
        return true;
      }
    }
  }
  return false;
}

inline uint8_t styleMask(const uint8_t style) { return style < 4 ? static_cast<uint8_t>(1u << style) : 0; }

inline bool makeFilename(const Family& family, const uint8_t style, const char* extension, char* output,
                         const size_t capacity) {
  if (style >= 4 || !extension || (std::strcmp(extension, "ttf") != 0 && std::strcmp(extension, "otf") != 0) ||
      !output || !capacity)
    return false;
  const int length = std::snprintf(output, capacity, "%s-%s.%s", family.directory, kStyleSuffixes[style], extension);
  return length > 0 && static_cast<size_t>(length) < capacity;
}
}  // namespace native_font_catalog_policy

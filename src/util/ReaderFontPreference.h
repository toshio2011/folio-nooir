#pragma once

#include <cstdint>
#include <cstring>

// Persistent font preference compatibility shared by C3, S3 and Picco.
// Legacy enum values are never reassigned: 0=Noto Serif, 1=Noto Sans,
// 2=OpenDyslexic migration, and 0..3 size indices are 12/14/16/18 pt.
namespace reader_font_preference {
constexpr uint8_t kMinPointSize = 8;
constexpr uint8_t kMaxPointSize = 22;
constexpr uint8_t kDefaultPointSize = 14;
constexpr uint8_t kLegacySizeCount = 4;
constexpr size_t kFamilyIdCapacity = 24;

inline constexpr const char kLexendDeca[] = "lexend-deca";
inline constexpr const char kBitter[] = "bitter";
inline constexpr const char kNotoSerif[] = "noto-serif";
constexpr const char kNotoSans[] = "noto-sans";
constexpr const char kOpenDyslexic[] = "opendyslexic";

inline bool isPointSizeSupported(const uint8_t points) { return points >= kMinPointSize && points <= kMaxPointSize; }

inline uint8_t pointSizeFromLegacyIndex(const uint8_t index) {
  constexpr uint8_t points[kLegacySizeCount] = {12, 14, 16, 18};
  return index < kLegacySizeCount ? points[index] : kDefaultPointSize;
}

inline uint8_t pointSizeForFontResolver(const uint8_t pointSize, const uint8_t legacyIndex) {
  return isPointSizeSupported(pointSize) ? pointSize : pointSizeFromLegacyIndex(legacyIndex);
}

inline uint8_t legacyIndexFromPointSize(const uint8_t points) {
  // Choose the nearest legacy preset. Ties choose the smaller size.
  constexpr uint8_t legacy[kLegacySizeCount] = {12, 14, 16, 18};
  uint8_t best = 0;
  uint8_t distance = points > legacy[0] ? points - legacy[0] : legacy[0] - points;
  for (uint8_t i = 1; i < kLegacySizeCount; ++i) {
    const uint8_t next = points > legacy[i] ? points - legacy[i] : legacy[i] - points;
    if (next < distance) {
      best = i;
      distance = next;
    }
  }
  return best;
}

inline bool isKnownFamilyId(const char* id) {
  return id &&
         (std::strcmp(id, kLexendDeca) == 0 || std::strcmp(id, kBitter) == 0 || std::strcmp(id, kNotoSerif) == 0 ||
          std::strcmp(id, kNotoSans) == 0 || std::strcmp(id, kOpenDyslexic) == 0);
}

inline const char* familyIdFromLegacy(const uint8_t family, const char* sdFamilyName) {
  if (sdFamilyName && std::strcmp(sdFamilyName, "OpenDyslexic") == 0) return kOpenDyslexic;
  if (family == 2 && (!sdFamilyName || sdFamilyName[0] == '\0')) return kOpenDyslexic;
  if (family == 1) return kNotoSans;
  return kNotoSerif;
}

inline const char* safeFamilyId(const char* requested, const uint8_t legacyFamily, const char* sdFamilyName) {
  return isKnownFamilyId(requested) ? requested : familyIdFromLegacy(legacyFamily, sdFamilyName);
}

// Canonical CPFONT directory names. The stable preference remains separate
// from the SD directory name so an absent or corrupt pack never rewrites the
// user's choice. Legacy/manual selections still take precedence at the call
// site that passes sdFamilyName.
inline const char* bitmapPackNameForFamilyId(const char* id) {
  if (!id) return nullptr;
  if (std::strcmp(id, kLexendDeca) == 0) return "LexendDeca";
  if (std::strcmp(id, kBitter) == 0) return "Bitter";
  if (std::strcmp(id, kNotoSerif) == 0) return "NotoSerif";
  if (std::strcmp(id, kNotoSans) == 0) return "NotoSans";
  if (std::strcmp(id, kOpenDyslexic) == 0) return "OpenDyslexic";
  return nullptr;
}

inline const char* familyIdForBitmapPackName(const char* name) {
  if (!name) return nullptr;
  if (std::strcmp(name, "LexendDeca") == 0) return kLexendDeca;
  if (std::strcmp(name, "Bitter") == 0) return kBitter;
  if (std::strcmp(name, "NotoSerif") == 0) return kNotoSerif;
  if (std::strcmp(name, "NotoSans") == 0) return kNotoSans;
  if (std::strcmp(name, "OpenDyslexic") == 0) return kOpenDyslexic;
  return nullptr;
}

inline const char* selectedBitmapPackName(const char* familyId, const char* sdFamilyName) {
  if (sdFamilyName && sdFamilyName[0] != '\0') return sdFamilyName;
  return bitmapPackNameForFamilyId(familyId);
}

// Legacy firmware cannot read string IDs. Keep every stored family value safe:
// modern scalable faces fall back to Noto Serif; OpenDyslexic remains ID 2.
inline uint8_t legacyFamilyForStableId(const char* id, const uint8_t fallback) {
  if (std::strcmp(id ? id : "", kNotoSans) == 0) return 1;
  if (std::strcmp(id ? id : "", kOpenDyslexic) == 0) return 2;
  if (std::strcmp(id ? id : "", kLexendDeca) == 0 || std::strcmp(id ? id : "", kBitter) == 0 ||
      std::strcmp(id ? id : "", kNotoSerif) == 0)
    return 0;
  return fallback;
}
}  // namespace reader_font_preference

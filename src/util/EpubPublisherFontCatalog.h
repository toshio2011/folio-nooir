#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace epub_publisher_font_catalog {

// A single EPUB can advertise many faces. Keep the shared catalog bounded so
// adapters can inspect it without allocating per face on memory-limited C3.
inline constexpr size_t kMaxFamilies = 12;
inline constexpr size_t kMaxFaces = 24;
inline constexpr size_t kDisplayNameBytes = 40;
inline constexpr size_t kResourcePathBytes = 256;
inline constexpr size_t kResourcePathStorageBytes = 2048;
inline constexpr uint8_t kNormalStyle = 1u << 0;
inline constexpr uint8_t kItalicStyle = 1u << 1;
inline constexpr uint8_t kObliqueStyle = 1u << 2;
inline constexpr uint16_t kVariableWeightBit = 1u << 9;

inline bool catalogStyleFromCss(const uint8_t cssStyle, uint8_t& catalogStyle) {
  switch (cssStyle) {
    case 0:
      catalogStyle = kNormalStyle;
      return true;
    case 1:
      catalogStyle = kItalicStyle;
      return true;
    case 2:
      catalogStyle = kObliqueStyle;
      return true;
    default:
      return false;
  }
}

using FamilyId = uint64_t;
using FaceId = uint64_t;
inline constexpr uint8_t kFamilyIdAlgorithmVersion = 1;

enum class FontFormat : uint8_t { TrueType, OpenType };

struct Family {
  FamilyId id = 0;
  char displayName[kDisplayNameBytes] = {};
  // Weight 100..900 maps to bits 0..8; bit 9 is reserved for variable faces.
  uint16_t weightMask = 0;
  uint8_t styleMask = 0;
  bool ambiguousId = false;
};

struct Face {
  FaceId id = 0;
  FamilyId familyId = 0;
  uint16_t weightMin = 0;
  uint16_t weightMax = 0;
  uint16_t pathOffset = 0;
  uint16_t pathLength = 0;
  uint8_t style = 0;
  FontFormat format = FontFormat::TrueType;
  bool variableWeight = false;
  bool ambiguousId = false;
};

inline bool isFamilySpace(const char ch) { return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n'; }

inline unsigned char foldAsciiCase(const unsigned char ch) {
  return ch >= 'A' && ch <= 'Z' ? static_cast<unsigned char>(ch + ('a' - 'A')) : ch;
}

inline bool sameFamilyName(std::string_view left, std::string_view right) {
  size_t leftIndex = 0;
  size_t rightIndex = 0;
  while (leftIndex < left.size() && isFamilySpace(left[leftIndex])) ++leftIndex;
  while (rightIndex < right.size() && isFamilySpace(right[rightIndex])) ++rightIndex;
  while (leftIndex < left.size() && rightIndex < right.size()) {
    const bool leftSpace = isFamilySpace(left[leftIndex]);
    const bool rightSpace = isFamilySpace(right[rightIndex]);
    if (leftSpace || rightSpace) {
      if (!leftSpace || !rightSpace) return false;
      while (leftIndex < left.size() && isFamilySpace(left[leftIndex])) ++leftIndex;
      while (rightIndex < right.size() && isFamilySpace(right[rightIndex])) ++rightIndex;
      continue;
    }
    if (foldAsciiCase(static_cast<unsigned char>(left[leftIndex])) !=
        foldAsciiCase(static_cast<unsigned char>(right[rightIndex]))) return false;
    ++leftIndex;
    ++rightIndex;
  }
  while (leftIndex < left.size() && isFamilySpace(left[leftIndex])) ++leftIndex;
  while (rightIndex < right.size() && isFamilySpace(right[rightIndex])) ++rightIndex;
  return leftIndex == left.size() && rightIndex == right.size();
}

struct Catalog {
  std::array<Family, kMaxFamilies> families{};
  std::array<Face, kMaxFaces> faces{};
  std::array<char, kResourcePathStorageBytes> resourcePaths{};
  uint8_t count = 0;
  uint8_t faceCount = 0;
  uint16_t resourcePathBytes = 0;
  bool truncated = false;

  const Family* find(FamilyId id) const {
    if (id == 0) return nullptr;
    for (uint8_t index = 0; index < count; ++index) {
      if (families[index].id == id) return families[index].ambiguousId ? nullptr : &families[index];
    }
    return nullptr;
  }

  const Face* findFace(FaceId id) const {
    if (id == 0) return nullptr;
    for (uint8_t index = 0; index < faceCount; ++index) {
      if (faces[index].id == id) {
        if (faces[index].ambiguousId || !find(faces[index].familyId)) return nullptr;
        return &faces[index];
      }
    }
    return nullptr;
  }

  std::string_view resourcePath(const Face& face) const {
    if (face.pathLength == 0 || face.pathOffset > resourcePathBytes ||
        face.pathLength > resourcePathBytes - face.pathOffset) return {};
    return {resourcePaths.data() + face.pathOffset, face.pathLength};
  }

  bool addFace(FamilyId id, std::string_view displayName, uint16_t weight, uint8_t style) {
    if (id == 0 || displayName.empty() || displayName.size() >= kDisplayNameBytes || weight < 100 || weight > 900 ||
        (style != kNormalStyle && style != kItalicStyle && style != kObliqueStyle)) return false;
    Family* family = ensureFamily(id, displayName);
    if (!family) return false;
    const uint8_t weightIndex = static_cast<uint8_t>((weight + 50) / 100 - 1);
    family->weightMask |= static_cast<uint16_t>(1u << weightIndex);
    family->styleMask |= style;
    return true;
  }

  bool addResourceFace(FamilyId id, std::string_view displayName, uint16_t weightMin, uint16_t weightMax,
                       uint8_t style, std::string_view path, FontFormat format) {
    if (id == 0 || displayName.empty() || displayName.size() >= kDisplayNameBytes || weightMin < 1 ||
        weightMax > 1000 || weightMin > weightMax || (style != kNormalStyle && style != kItalicStyle &&
        style != kObliqueStyle) || path.empty() || path.size() >= kResourcePathBytes ||
        !isCanonicalResourcePath(path) || !fontPathMatchesFormat(path, format)) return false;

    const FaceId faceId = stableFaceId(id, path, weightMin, weightMax, style, format);
    for (uint8_t index = 0; index < faceCount; ++index) {
      Face& existing = faces[index];
      if (existing.id != faceId) continue;
      if (!ensureFamily(id, displayName)) return false;
      const auto existingPath = resourcePath(existing);
      if (existing.familyId != id || existing.weightMin != weightMin || existing.weightMax != weightMax ||
          existing.style != style || existing.format != format || existingPath != path) {
        existing.ambiguousId = true;
        return false;
      }
      return !existing.ambiguousId;
    }

    if (faceCount >= faces.size() || path.size() > resourcePaths.size() - resourcePathBytes) {
      truncated = true;
      return false;
    }
    Family* family = ensureFamily(id, displayName);
    if (!family) return false;
    family->styleMask |= style;
    bool hasStandardWeight = false;
    for (uint16_t weight = 100; weight <= 900; weight += 100) {
      if (weight < weightMin || weight > weightMax) continue;
      family->weightMask |= static_cast<uint16_t>(1u << (weight / 100 - 1));
      hasStandardWeight = true;
    }
    if (!hasStandardWeight) {
      const uint16_t representative = static_cast<uint16_t>(std::min<uint16_t>(900, std::max<uint16_t>(100,
          static_cast<uint16_t>(((weightMin + weightMax) / 2 + 50) / 100 * 100))));
      family->weightMask |= static_cast<uint16_t>(1u << (representative / 100 - 1));
    }
    if (weightMin != weightMax) family->weightMask |= kVariableWeightBit;

    Face& face = faces[faceCount++];
    face.id = faceId;
    face.familyId = id;
    face.weightMin = weightMin;
    face.weightMax = weightMax;
    face.pathOffset = resourcePathBytes;
    face.pathLength = static_cast<uint16_t>(path.size());
    face.style = style;
    face.format = format;
    face.variableWeight = weightMin != weightMax;
    std::memcpy(resourcePaths.data() + resourcePathBytes, path.data(), path.size());
    resourcePathBytes = static_cast<uint16_t>(resourcePathBytes + path.size());
    return true;
  }

  const Face* selectFace(FamilyId familyId, uint16_t requestedWeight, uint8_t requestedStyle) const {
    if (!find(familyId) || requestedWeight < 1 || requestedWeight > 1000 ||
        (requestedStyle != kNormalStyle && requestedStyle != kItalicStyle && requestedStyle != kObliqueStyle))
      return nullptr;
    const Face* selected = nullptr;
    unsigned selectedStyleRank = UINT32_MAX;
    unsigned selectedWeightRank = UINT32_MAX;
    for (uint8_t index = 0; index < faceCount; ++index) {
      const Face& face = faces[index];
      if (face.familyId != familyId || face.ambiguousId) continue;
      const unsigned styleRank = styleMatchRank(requestedStyle, face.style);
      const unsigned weightRank = weightMatchRank(requestedWeight, face.weightMin, face.weightMax);
      if (!selected || styleRank < selectedStyleRank ||
          (styleRank == selectedStyleRank && weightRank < selectedWeightRank)) {
        selected = &face;
        selectedStyleRank = styleRank;
        selectedWeightRank = weightRank;
      }
    }
    return selected;
  }

 private:
  static unsigned styleMatchRank(uint8_t requested, uint8_t available) {
    if (requested == available) return 0;
    if (requested == kItalicStyle) return available == kObliqueStyle ? 1 : 2;
    if (requested == kObliqueStyle) return available == kItalicStyle ? 1 : 2;
    return available == kObliqueStyle ? 1 : 2;
  }

  static unsigned weightMatchRank(uint16_t requested, uint16_t minimum, uint16_t maximum) {
    if (requested >= minimum && requested <= maximum) return 0;
    if (requested <= 500) {
      if (minimum > requested && minimum <= 500) return minimum - requested;
      if (maximum < requested) return 1000 + requested - maximum;
      return 2000 + minimum - requested;
    }
    if (minimum > requested) return minimum - requested;
    return 1000 + requested - maximum;
  }

  Family* ensureFamily(FamilyId id, std::string_view displayName) {
    Family* family = nullptr;
    for (uint8_t index = 0; index < count; ++index) {
      if (families[index].id == id) {
        family = &families[index];
        break;
      }
    }
    if (family && !sameFamilyName(family->displayName, displayName)) {
      // A hash collision must never cause two different publisher families to
      // share a selection. Keep the catalog fail-closed for this ID.
      family->ambiguousId = true;
      return nullptr;
    }
    if (family && family->ambiguousId) return nullptr;
    if (!family) {
      if (count >= families.size()) {
        truncated = true;
        return nullptr;
      }
      family = &families[count++];
      family->id = id;
      std::memcpy(family->displayName, displayName.data(), displayName.size());
      family->displayName[displayName.size()] = '\0';
    }
    return family;
  }

  static bool isCanonicalResourcePath(std::string_view path) {
    if (path.front() == '/' || path.find('\\') != std::string_view::npos ||
        path.find('\0') != std::string_view::npos) return false;
    size_t componentStart = 0;
    for (size_t index = 0; index <= path.size(); ++index) {
      if (index != path.size() && path[index] != '/') continue;
      const std::string_view component = path.substr(componentStart, index - componentStart);
      if (component.empty() || component == "." || component == "..") return false;
      for (char character : component)
        if (static_cast<unsigned char>(character) < 0x20 || character == 0x7f) return false;
      componentStart = index + 1;
    }
    return true;
  }

  static bool fontPathMatchesFormat(std::string_view path, FontFormat format) {
    const size_t dot = path.find_last_of('.');
    if (dot == std::string_view::npos) return false;
    const std::string_view extension = path.substr(dot);
    if (format == FontFormat::TrueType) return sameAscii(extension, ".ttf");
    return sameAscii(extension, ".otf");
  }

  static bool sameAscii(std::string_view left, std::string_view right) {
    if (left.size() != right.size()) return false;
    for (size_t index = 0; index < left.size(); ++index)
      if (foldAsciiCase(static_cast<unsigned char>(left[index])) !=
          foldAsciiCase(static_cast<unsigned char>(right[index]))) return false;
    return true;
  }

  static FaceId stableFaceId(FamilyId family, std::string_view path, uint16_t minimum, uint16_t maximum,
                             uint8_t style, FontFormat format) {
    uint64_t hash = UINT64_C(14695981039346656037);
    const auto mix = [&hash](uint8_t value) {
      hash ^= value;
      hash *= UINT64_C(1099511628211);
    };
    for (unsigned shift = 0; shift < 64; shift += 8) mix(static_cast<uint8_t>(family >> shift));
    mix(static_cast<uint8_t>(minimum));
    mix(static_cast<uint8_t>(maximum));
    mix(style);
    mix(static_cast<uint8_t>(format));
    // ZIP entry names are case-sensitive, so face identity preserves path case.
    for (unsigned char character : path) mix(character);
    return hash == 0 ? UINT64_C(1) : hash;
  }
};

struct Capabilities {
  bool publisherFonts = false;
};

inline bool canSelect(const Capabilities capabilities, const Catalog& catalog, const FamilyId id) {
  return id == 0 || (capabilities.publisherFonts && catalog.find(id) != nullptr);
}

// Pass a decoded CSS family name (quotes removed). CSS family names are
// compared case-insensitively for ASCII; ASCII whitespace is collapsed and
// non-ASCII UTF-8 bytes remain intact. The resulting ID is stable for that
// normalized label across publications; it is not a global font identity or
// proof that two EPUB resources contain the same font. Persist it per book.
inline FamilyId stableFamilyId(std::string_view decodedFamilyName) {
  size_t first = 0;
  size_t last = decodedFamilyName.size();
  while (first < last && isFamilySpace(decodedFamilyName[first])) ++first;
  while (last > first && isFamilySpace(decodedFamilyName[last - 1])) --last;
  if (first == last) return 0;

  uint64_t hash = UINT64_C(14695981039346656037);
  bool priorSpace = false;
  for (size_t index = first; index < last; ++index) {
    unsigned char ch = static_cast<unsigned char>(decodedFamilyName[index]);
    if (isFamilySpace(static_cast<char>(ch))) {
      if (priorSpace) continue;
      ch = ' ';
      priorSpace = true;
    } else {
      priorSpace = false;
      ch = foldAsciiCase(ch);
    }
    hash ^= ch;
    hash *= UINT64_C(1099511628211);
  }
  return hash == 0 ? UINT64_C(1) : hash;
}

}  // namespace epub_publisher_font_catalog

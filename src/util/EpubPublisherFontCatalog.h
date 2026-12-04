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
inline constexpr size_t kDisplayNameBytes = 40;
inline constexpr uint8_t kNormalStyle = 1u << 0;
inline constexpr uint8_t kItalicStyle = 1u << 1;
inline constexpr uint8_t kObliqueStyle = 1u << 2;

using FamilyId = uint64_t;

struct Family {
  FamilyId id = 0;
  char displayName[kDisplayNameBytes] = {};
  // Weight 100..900 maps to bits 0..8; bit 9 is reserved for variable faces.
  uint16_t weightMask = 0;
  uint8_t styleMask = 0;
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
  uint8_t count = 0;
  bool truncated = false;

  const Family* find(FamilyId id) const {
    if (id == 0) return nullptr;
    for (uint8_t index = 0; index < count; ++index) {
      if (families[index].id == id) return families[index].ambiguousId ? nullptr : &families[index];
    }
    return nullptr;
  }

  bool addFace(FamilyId id, std::string_view displayName, uint16_t weight, uint8_t style) {
    if (id == 0 || displayName.empty() || displayName.size() >= kDisplayNameBytes || weight < 100 || weight > 900 ||
        (style != kNormalStyle && style != kItalicStyle && style != kObliqueStyle)) return false;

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
      return false;
    }
    if (family && family->ambiguousId) return false;
    if (!family) {
      if (count >= families.size()) {
        truncated = true;
        return false;
      }
      family = &families[count++];
      family->id = id;
      std::memcpy(family->displayName, displayName.data(), displayName.size());
      family->displayName[displayName.size()] = '\0';
    }

    const uint8_t weightIndex = static_cast<uint8_t>(weight / 100 - 1);
    family->weightMask |= static_cast<uint16_t>(1u << weightIndex);
    family->styleMask |= style;
    return true;
  }
};

struct Capabilities {
  bool publisherFonts = false;
};

inline bool canSelect(const Capabilities capabilities, const Catalog& catalog, const FamilyId id) {
  return id == 0 || (capabilities.publisherFonts && catalog.find(id) != nullptr);
}

// Pass a decoded CSS family name (quotes removed). CSS family names are
// compared case-insensitively for ASCII; non-ASCII UTF-8 bytes remain intact.
// The ID is publication-local because each book has its own preference record.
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

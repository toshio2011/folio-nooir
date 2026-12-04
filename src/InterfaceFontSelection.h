#pragma once

#include <SdCardFontRegistry.h>
#include <SdCardFontStyleMask.h>

#include <cstddef>

namespace InterfaceFontSelection {

// Keep saved selections and the staged loader intact, but use built-in UI
// fonts for the 1.6.6 validation release. Re-enabling this gate restores the
// existing Mini Pack path without changing persisted settings.
constexpr bool kCustomUiFontsEnabledForCurrentRelease = false;

constexpr bool mayApplyCustomUiFont(const bool featureEnabled, const bool familySelected) {
  return featureEnabled && familySelected;
}

// Interface-font faces are deliberately narrower than reader font faces. The
// 8 pt role is used for compact labels; 10 pt and 12 pt also need bold titles.
// The cpfont style bits match EpdFontFamily's REGULAR/BOLD/ITALIC/BOLD_ITALIC
// ordering, while keeping this header usable by settings and host tests.
constexpr uint8_t kRegularStyleMask = 1u << 0;
constexpr uint8_t kBoldStyleMask = 1u << 1;
constexpr uint8_t kItalicStyleMask = 1u << 2;
constexpr uint8_t kBoldItalicStyleMask = 1u << 3;
constexpr uint8_t kAllStyleMask = SdCardFontStyleMask::kAll;

constexpr uint8_t styleMaskForPointSize(const uint8_t pointSize) {
  switch (pointSize) {
    case 8:
      return kRegularStyleMask;
    case 10:
    case 12:
      return kRegularStyleMask | kBoldStyleMask;
    default:
      return 0;
  }
}

// Keep custom UI font assets out of activities that own the heap for heavier
// work. The ActivityManager calls the loader again after those activities
// leave, so the user's saved choice can be restored lazily on a light screen.
constexpr bool mayLoadUiFontsNow(const bool readerActive, const bool webExclusive,
                                 const bool sdIndependentScreen, const bool bluetoothOwnsHeap) {
  return !readerActive && !webExclusive && !sdIndependentScreen && !bluetoothOwnsHeap;
}

// A saved choice stays usable only while the family is still installed,
// provides every size-matched UI face, and fits the persisted family field.
// The caller can safely fall back to built-in UI when this predicate fails.
inline bool isCompatibleFamily(const SdCardFontFamilyInfo* family, const size_t selectionCapacity) {
  if (family == nullptr || family->name.empty() || family->name.size() >= selectionCapacity) return false;
  if (family->hasInterfaceSizes()) return true;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  // S3 can render one streamed native face at all UI point sizes. The legacy
  // C3/stock .cpfont compatibility rule remains an exact 8/10/12 pt pack.
  return !family->nativeFontPath.empty();
#else
  return false;
#endif
}

}  // namespace InterfaceFontSelection

#pragma once

#include <cstdint>

// Resolve a missing glyph through one configured fallback font. The renderer
// owns the maps and font lifetimes; this helper adds no state or allocations.
// A single hop is intentional: fallback chains can otherwise cycle and make
// glyph routing dependent on registration order.
template <typename FontMap, typename FallbackMap, typename Style>
int resolveMappedGlyphFallback(const FontMap& fonts, const FallbackMap& fallbackFontMap, const int fallbackKeyFontId,
                               const int currentFontId, const uint32_t codepoint, const Style style) {
  const auto current = fonts.find(currentFontId);
  if (current != fonts.end() && current->second.hasCodepoint(codepoint, style)) return currentFontId;

  const auto mapping = fallbackFontMap.find(fallbackKeyFontId);
  if (mapping == fallbackFontMap.end() || mapping->second == currentFontId) return currentFontId;
  const auto fallback = fonts.find(mapping->second);
  if (fallback == fonts.end() || !fallback->second.hasCodepoint(codepoint, style)) return currentFontId;
  return mapping->second;
}

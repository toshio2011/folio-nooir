#pragma once
#include <cstdint>

namespace epub_publisher_font_catalog {
struct CssRunTextContext;
}

// The resolved text-rendering configuration a reader hands to the layout
// engine. Section-cache validation keys on every field: a section file built
// with a different spec is discarded and rebuilt.
//
// Build one via CrossPointSettings::readerRenderSpec(width, height), which
// fills every field: the settings-derived ones from the store, the viewport
// from the caller. Taking the viewport as arguments is what keeps a spec from
// existing in a half-filled state — the 0 defaults below are a last-resort
// backstop (a 0x0 viewport lays out nothing), not an invitation to omit it.
struct ReaderRenderSpec {
  int fontId = 0;
  float lineCompression = 1.0f;
  bool extraParagraphSpacing = false;
  uint8_t paragraphAlignment = 0;
  uint16_t viewportWidth = 0;
  uint16_t viewportHeight = 0;
  bool hyphenationEnabled = false;
  bool embeddedStyle = true;
  uint8_t imageRendering = 0;
  bool focusReadingEnabled = false;
  bool forceParagraphIndents = false;
  uint8_t wordSpacing = 4;
  int8_t characterSpacing = 0;
  // Stable per-book publisher font preference used only by a profile whose
  // device adapter is explicitly capability-enabled. Runtime FaceIds never
  // enter the section cache identity.
  uint64_t publisherFamilyId = 0;
  bool publisherCssRunsEnabled = false;
  // Runtime-only adapter context. Never serialized; capability-disabled C3
  // leaves this null and continues to use the bitmap renderer.
  const epub_publisher_font_catalog::CssRunTextContext* publisherCssRenderContext = nullptr;
};

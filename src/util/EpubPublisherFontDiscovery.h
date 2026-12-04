#pragma once

#include "EpubPublisherFontCatalog.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace epub_publisher_font_catalog {

inline constexpr size_t kMaxStylesheetBytes = 128u * 1024u;
inline constexpr size_t kMaxFontFaceBlockBytes = 1024;
inline constexpr size_t kMaxPublisherFontStylesheets = 64;

struct DiscoveryReport {
  size_t acceptedFaces = 0;
  size_t rejectedFaces = 0;
  size_t unsupportedSources = 0;
  size_t stylesheetsScanned = 0;
  size_t unreadableStylesheets = 0;
  bool stylesheetTooLarge = false;
  bool stylesheetListUnavailable = false;
  bool stylesheetLimitReached = false;
  bool catalogTruncated = false;
  bool staleGeneration = false;
};

// Resolves a CSS url() against its stylesheet's publication path. The result
// is a canonical archive-relative path; network, data, traversal, malformed
// percent escapes, and paths outside the EPUB root are rejected.
bool resolvePublicationFontPath(std::string_view stylesheetPath, std::string_view url, char* output,
                               size_t outputCapacity);

// Bounded @font-face metadata discovery. This does not decode or render a font
// and is safe to share with devices whose renderer cannot select publisher
// fonts. Callers own the Catalog lifetime and can invalidate it on publication
// or storage-generation changes.
DiscoveryReport discoverStylesheetFonts(std::string_view stylesheetPath, std::string_view css, Catalog& catalog);

}  // namespace epub_publisher_font_catalog

#pragma once

#include <cstdint>
#include <memory>

#include "EpubPublisherFontCatalog.h"

class Epub;

namespace epub_publisher_font_catalog {

struct CssRunTextContext;

// The shared Reader owns discovery, persistence, menu navigation, and page
// reflow. A device adapter only reports rendering capability and applies the
// confirmed stable family ID to its existing renderer.
using FamilySelectionCallback = void (*)(void* context, const std::shared_ptr<Epub>& publication,
                                         const Catalog& catalog, FamilyId familyId);
using ReaderExitCallback = void (*)(void* context);
using PagePassCallback = void (*)(void* context);
using ProviderGenerationCallback = uint64_t (*)(void* context);

struct DeviceAdapterCallbacks {
  void* context = nullptr;
  Capabilities capabilities{};
  FamilySelectionCallback onFamilySelected = nullptr;
  ReaderExitCallback onReaderExit = nullptr;
  PagePassCallback beginPagePass = nullptr;
  PagePassCallback endPagePass = nullptr;
  ProviderGenerationCallback providerGeneration = nullptr;
  // Set only by a device adapter that owns a validated text renderer and
  // page-plan lifetime. C3 leaves this null and remains bitmap-only.
  const CssRunTextContext* cssTextContext = nullptr;

  bool available() const { return capabilities.publisherFonts && onFamilySelected != nullptr; }

  // Called synchronously after per-book persistence succeeds. Catalog and
  // publication are borrowed for this call; the reader retains their storage
  // for the current EPUB session. Adapters may store the ID and perform their
  // existing streamed face selection during the ensuing page reflow.
  bool applyFamilySelection(const std::shared_ptr<Epub>& publication, const Catalog& catalog,
                            const FamilyId familyId) const {
    if (!available() || !publication || (familyId != 0 && !catalog.find(familyId))) return false;
    onFamilySelected(context, publication, catalog, familyId);
    return true;
  }

  // Resolve a computed CSS request on demand. The returned face ID is a
  // runtime key only: adapters may stream that face through the bounded
  // resource provider, but must persist only familyId in the per-book reader
  // settings. Passing the requested weight/style through keeps one family
  // preference compatible with every weight and italic/oblique run in a book.
  FaceId selectFace(const Catalog& catalog, const FamilyId familyId, const uint16_t requestedWeight,
                    const uint8_t requestedStyle) const {
    if (!available() || familyId == 0 || !catalog.find(familyId)) return 0;
    const Face* face = catalog.selectFace(familyId, requestedWeight, requestedStyle);
    return face ? face->id : 0;
  }

  // CSS font-style values are Normal=0, Italic=1, Oblique=2. Translate them
  // explicitly to the catalog's independent bit values before face matching.
  // Unknown CSS values fail closed instead of being treated as another style.
  FaceId selectCssFace(const Catalog& catalog, const FamilyId familyId, const uint16_t requestedWeight,
                       const uint8_t cssStyle) const {
    uint8_t catalogStyle = 0;
    if (!catalogStyleFromCss(cssStyle, catalogStyle)) return 0;
    return selectFace(catalog, familyId, requestedWeight, catalogStyle);
  }
};

}  // namespace epub_publisher_font_catalog

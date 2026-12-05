#pragma once

#include "util/EpubPublisherFontCatalog.h"

#include <memory>

class Epub;

namespace epub_publisher_font_catalog {

// The shared Reader owns discovery, persistence, menu navigation, and page
// reflow. A device adapter only reports rendering capability and applies the
// confirmed stable family ID to its existing renderer.
using FamilySelectionCallback = void (*)(void* context, const std::shared_ptr<Epub>& publication,
                                         const Catalog& catalog, FamilyId familyId);

struct DeviceAdapterCallbacks {
  void* context = nullptr;
  Capabilities capabilities{};
  FamilySelectionCallback onFamilySelected = nullptr;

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
};

}  // namespace epub_publisher_font_catalog

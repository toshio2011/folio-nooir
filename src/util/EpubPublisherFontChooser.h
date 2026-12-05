#pragma once

#include "EpubPublisherFontCatalog.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace epub_publisher_font_catalog {

enum class ChooserOptionKind : uint8_t { ReaderDefault, PublisherFamily, UnavailableSavedFamily };

struct ChooserOption {
  ChooserOptionKind kind = ChooserOptionKind::ReaderDefault;
  FamilyId familyId = 0;
  std::string_view label{};
  bool selected = false;
  bool enabled = false;
};

enum class ChooserCommitResult : uint8_t {
  Applied,
  Unchanged,
  CapabilityDisabled,
  UnknownFamily,
  PersistenceFailed
};

// A chooser selection is committed only after the user confirms it. Device
// UI code owns persistence and Reader reflow; returning false keeps the old
// choice active and leaves the chooser model unchanged.
using ChooserSelectionCallback = bool (*)(void* context, FamilyId familyId);

// Bounded, renderer-neutral options for the EPUB Reader font chooser. The
// borrowed Catalog must outlive this model. Family IDs are persisted per book,
// never as list indices or face IDs.
class Chooser {
 public:
  Chooser(const Catalog& catalog, Capabilities capabilities, FamilyId savedFamilyId)
      : catalog_(catalog), capabilities_(capabilities), selectedFamilyId_(savedFamilyId) {}

  bool visible() const {
    return capabilities_.publisherFonts &&
           (availableFamilyCount() != 0 || selectedFamilyId_ != 0);
  }

  size_t optionCount() const {
    if (!visible()) return 0;
    return 1 + availableFamilyCount() + (selectedFamilyId_ != 0 && !catalog_.find(selectedFamilyId_) ? 1 : 0);
  }

  FamilyId selectedFamilyId() const { return selectedFamilyId_; }

  bool optionAt(size_t optionIndex, ChooserOption& option) const {
    option = {};
    if (!visible() || optionIndex >= optionCount()) return false;

    if (optionIndex == 0) {
      option.kind = ChooserOptionKind::ReaderDefault;
      option.familyId = 0;
      option.label = "Reader default";
      option.selected = selectedFamilyId_ == 0;
      option.enabled = true;
      return true;
    }

    size_t visibleIndex = 1;
    for (uint8_t index = 0; index < catalog_.count; ++index) {
      const Family& family = catalog_.families[index];
      if (!catalog_.find(family.id)) continue;
      if (visibleIndex++ != optionIndex) continue;
      option.kind = ChooserOptionKind::PublisherFamily;
      option.familyId = family.id;
      option.label = family.displayName;
      option.selected = selectedFamilyId_ == family.id;
      option.enabled = true;
      return true;
    }

    option.kind = ChooserOptionKind::UnavailableSavedFamily;
    option.familyId = selectedFamilyId_;
    option.label = "Saved publisher font unavailable";
    option.selected = true;
    option.enabled = false;
    return true;
  }

  ChooserCommitResult commit(FamilyId familyId, ChooserSelectionCallback callback, void* context) {
    if (!capabilities_.publisherFonts || !visible()) return ChooserCommitResult::CapabilityDisabled;
    if (familyId != 0 && !catalog_.find(familyId)) return ChooserCommitResult::UnknownFamily;
    if (familyId == selectedFamilyId_) return ChooserCommitResult::Unchanged;
    if (!callback || !callback(context, familyId)) return ChooserCommitResult::PersistenceFailed;
    selectedFamilyId_ = familyId;
    return ChooserCommitResult::Applied;
  }

 private:
  size_t availableFamilyCount() const {
    size_t count = 0;
    for (uint8_t index = 0; index < catalog_.count; ++index)
      if (catalog_.find(catalog_.families[index].id)) ++count;
    return count;
  }

  const Catalog& catalog_;
  Capabilities capabilities_;
  FamilyId selectedFamilyId_;
};

}  // namespace epub_publisher_font_catalog

#include "util/EpubPublisherFontChooser.h"
#include "util/EpubPublisherFontDeviceAdapter.h"

#include <gtest/gtest.h>

using namespace epub_publisher_font_catalog;

namespace {

struct CallbackState {
  size_t calls = 0;
  FamilyId lastFamilyId = 0;
  bool succeeds = true;
};

bool onSelection(void* context, FamilyId familyId) {
  auto& state = *static_cast<CallbackState*>(context);
  ++state.calls;
  state.lastFamilyId = familyId;
  return state.succeeds;
}

bool addFont(Catalog& catalog, const char* familyName) {
  const FamilyId familyId = stableFamilyId(familyName);
  return catalog.addResourceFace(familyId, familyName, 400, 400, kNormalStyle,
                                 "EPUB/fonts/regular.ttf", FontFormat::TrueType);
}

}  // namespace

TEST(EpubPublisherFontChooser, HiddenWhenRendererCapabilityIsDisabled) {
  Catalog catalog{};
  ASSERT_TRUE(addFont(catalog, "Book Serif"));
  Chooser chooser(catalog, Capabilities{false}, 0);

  EXPECT_FALSE(chooser.visible());
  EXPECT_EQ(chooser.optionCount(), 0u);
  CallbackState callback{};
  EXPECT_EQ(chooser.commit(stableFamilyId("Book Serif"), onSelection, &callback),
            ChooserCommitResult::CapabilityDisabled);
  EXPECT_EQ(callback.calls, 0u);
}

TEST(EpubPublisherFontChooser, ListsDefaultAndStableFamilyIdAndCommitsOnce) {
  Catalog catalog{};
  ASSERT_TRUE(addFont(catalog, "Book Serif"));
  const FamilyId familyId = stableFamilyId(" book   serif ");
  Chooser chooser(catalog, Capabilities{true}, familyId);

  ASSERT_TRUE(chooser.visible());
  ASSERT_EQ(chooser.optionCount(), 2u);
  ChooserOption option{};
  ASSERT_TRUE(chooser.optionAt(0, option));
  EXPECT_EQ(option.kind, ChooserOptionKind::ReaderDefault);
  EXPECT_FALSE(option.selected);
  EXPECT_TRUE(option.enabled);
  ASSERT_TRUE(chooser.optionAt(1, option));
  EXPECT_EQ(option.kind, ChooserOptionKind::PublisherFamily);
  EXPECT_EQ(option.familyId, familyId);
  EXPECT_EQ(option.label, "Book Serif");
  EXPECT_TRUE(option.selected);

  CallbackState callback{};
  EXPECT_EQ(chooser.commit(familyId, onSelection, &callback), ChooserCommitResult::Unchanged);
  EXPECT_EQ(callback.calls, 0u);
  EXPECT_EQ(chooser.commit(0, onSelection, &callback), ChooserCommitResult::Applied);
  EXPECT_EQ(callback.calls, 1u);
  EXPECT_EQ(callback.lastFamilyId, 0u);
  EXPECT_EQ(chooser.selectedFamilyId(), 0u);
}

TEST(EpubPublisherFontChooser, RetainsUnavailablePerBookPreferenceUntilUserChangesIt) {
  Catalog catalog{};
  ASSERT_TRUE(addFont(catalog, "Available Serif"));
  const FamilyId savedId = stableFamilyId("Removed Publisher Font");
  Chooser chooser(catalog, Capabilities{true}, savedId);

  ASSERT_EQ(chooser.optionCount(), 3u);
  ChooserOption option{};
  ASSERT_TRUE(chooser.optionAt(2, option));
  EXPECT_EQ(option.kind, ChooserOptionKind::UnavailableSavedFamily);
  EXPECT_EQ(option.familyId, savedId);
  EXPECT_TRUE(option.selected);
  EXPECT_FALSE(option.enabled);

  CallbackState callback{};
  EXPECT_EQ(chooser.commit(savedId, onSelection, &callback), ChooserCommitResult::UnknownFamily);
  EXPECT_EQ(callback.calls, 0u);
  EXPECT_EQ(chooser.selectedFamilyId(), savedId);
  EXPECT_EQ(chooser.commit(0, onSelection, &callback), ChooserCommitResult::Applied);
  EXPECT_EQ(chooser.selectedFamilyId(), 0u);
}

TEST(EpubPublisherFontChooser, PersistenceFailureDoesNotPublishTheChoice) {
  Catalog catalog{};
  ASSERT_TRUE(addFont(catalog, "Book Serif"));
  const FamilyId familyId = stableFamilyId("Book Serif");
  Chooser chooser(catalog, Capabilities{true}, 0);
  CallbackState callback{};
  callback.succeeds = false;

  EXPECT_EQ(chooser.commit(familyId, onSelection, &callback), ChooserCommitResult::PersistenceFailed);
  EXPECT_EQ(callback.calls, 1u);
  EXPECT_EQ(chooser.selectedFamilyId(), 0u);
}

TEST(EpubPublisherFontChooser, InvalidFamilyIsNeverSentToPersistenceCallback) {
  Catalog catalog{};
  ASSERT_TRUE(addFont(catalog, "Book Serif"));
  Chooser chooser(catalog, Capabilities{true}, 0);
  CallbackState callback{};

  EXPECT_EQ(chooser.commit(stableFamilyId("Not in this publication"), onSelection, &callback),
            ChooserCommitResult::UnknownFamily);
  EXPECT_EQ(callback.calls, 0u);
}


namespace {
struct DeviceCallbackState {
  size_t calls = 0;
  FamilyId familyId = 0;
};
void onDeviceFamilySelected(void* context, const std::shared_ptr<Epub>&, const Catalog&, const FamilyId familyId) {
  auto& state = *static_cast<DeviceCallbackState*>(context);
  ++state.calls;
  state.familyId = familyId;
}
}  // namespace

TEST(EpubPublisherFontChooser, DeviceAdapterCallbackIsCapabilityAndCatalogGated) {
  Catalog catalog{};
  ASSERT_TRUE(addFont(catalog, "Book Serif"));
  const FamilyId familyId = stableFamilyId("Book Serif");
  auto publication = std::shared_ptr<Epub>(
      reinterpret_cast<Epub*>(static_cast<std::uintptr_t>(1)), [](Epub*) {});
  DeviceCallbackState state{};
  DeviceAdapterCallbacks adapter{};
  adapter.context = &state;
  adapter.onFamilySelected = onDeviceFamilySelected;

  EXPECT_FALSE(adapter.available());
  EXPECT_FALSE(adapter.applyFamilySelection(publication, catalog, familyId));
  EXPECT_EQ(state.calls, 0u);

  adapter.capabilities.publisherFonts = true;
  EXPECT_TRUE(adapter.available());
  EXPECT_FALSE(adapter.applyFamilySelection(publication, catalog, stableFamilyId("Unknown")));
  EXPECT_EQ(state.calls, 0u);
  EXPECT_TRUE(adapter.applyFamilySelection(publication, catalog, familyId));
  EXPECT_EQ(state.calls, 1u);
  EXPECT_EQ(state.familyId, familyId);
  EXPECT_TRUE(adapter.applyFamilySelection(publication, catalog, 0));
  EXPECT_EQ(state.calls, 2u);
  EXPECT_EQ(state.familyId, 0u);
}

TEST(EpubPublisherFontChooser, DeviceAdapterResolvesTransientWeightAndStyleToStableFaceIds) {
  Catalog catalog{};
  const FamilyId familyId = stableFamilyId("Book Serif");
  ASSERT_TRUE(catalog.addResourceFace(familyId, "Book Serif", 400, 400, kNormalStyle,
                                      "EPUB/fonts/regular.ttf", FontFormat::TrueType));
  ASSERT_TRUE(catalog.addResourceFace(familyId, "Book Serif", 700, 700, kNormalStyle,
                                      "EPUB/fonts/bold.ttf", FontFormat::TrueType));
  ASSERT_TRUE(catalog.addResourceFace(familyId, "Book Serif", 400, 400, kItalicStyle,
                                      "EPUB/fonts/italic.ttf", FontFormat::TrueType));
  ASSERT_TRUE(catalog.addResourceFace(familyId, "Book Serif", 400, 400, kObliqueStyle,
                                      "EPUB/fonts/oblique.ttf", FontFormat::TrueType));
  DeviceAdapterCallbacks adapter{};
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 400, kNormalStyle), 0u);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 400, 0), 0u);
  adapter.capabilities.publisherFonts = true;
  adapter.onFamilySelected = onDeviceFamilySelected;

  const Face* bold = catalog.selectFace(familyId, 700, kNormalStyle);
  const Face* italic = catalog.selectFace(familyId, 400, kItalicStyle);
  const Face* oblique = catalog.selectFace(familyId, 400, kObliqueStyle);
  ASSERT_NE(bold, nullptr);
  ASSERT_NE(italic, nullptr);
  ASSERT_NE(oblique, nullptr);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 700, kNormalStyle), bold->id);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 400, kItalicStyle), italic->id);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 700, kItalicStyle), italic->id);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 700, 0), bold->id);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 400, 1), italic->id);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 400, 2), oblique->id);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 400, 3), 0u);
  EXPECT_EQ(adapter.selectFace(catalog, stableFamilyId("Unknown"), 400, kNormalStyle), 0u);
  const Face* regular = catalog.selectFace(familyId, 400, kNormalStyle);
  ASSERT_NE(regular, nullptr);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 1, kNormalStyle), regular->id);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 50, kNormalStyle), regular->id);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 1000, kNormalStyle), bold->id);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 1, 0), regular->id);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 50, 0), regular->id);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 1000, 0), bold->id);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 0, kNormalStyle), 0u);
  EXPECT_EQ(adapter.selectFace(catalog, familyId, 1001, kNormalStyle), 0u);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 0, 0), 0u);
  EXPECT_EQ(adapter.selectCssFace(catalog, familyId, 1001, 0), 0u);
}

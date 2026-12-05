#include "util/EpubPublisherFontChooser.h"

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

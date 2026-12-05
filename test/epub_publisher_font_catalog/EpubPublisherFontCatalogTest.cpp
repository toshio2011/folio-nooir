#include "util/EpubPublisherFontCatalog.h"

#include <gtest/gtest.h>

#include <string>

using namespace epub_publisher_font_catalog;

TEST(EpubPublisherFontCatalog, StableFamilyIdsNormalizeAsciiCaseAndWhitespace) {
  EXPECT_EQ(kFamilyIdAlgorithmVersion, static_cast<uint8_t>(1));
  EXPECT_EQ(stableFamilyId("  Reader   Serif\t"), stableFamilyId("reader serif"));
  EXPECT_EQ(stableFamilyId("Book Serif"), UINT64_C(0xfa00f702261106bd));
  EXPECT_NE(stableFamilyId("Reader Serif"), stableFamilyId("Reader Sans"));
  EXPECT_EQ(stableFamilyId("   "), 0u);
}

TEST(EpubPublisherFontCatalog, MergesFacesByFamilyAndRetainsStyleMetadata) {
  Catalog catalog{};
  const FamilyId id = stableFamilyId("Book Serif");
  ASSERT_TRUE(catalog.addFace(id, "Book Serif", 400, kNormalStyle));
  ASSERT_TRUE(catalog.addFace(id, "Book Serif", 700, kItalicStyle));
  ASSERT_EQ(catalog.count, 1);
  const Family* family = catalog.find(id);
  ASSERT_NE(family, nullptr);
  EXPECT_STREQ(family->displayName, "Book Serif");
  EXPECT_NE(family->weightMask & (1u << 3), 0);  // 400
  EXPECT_NE(family->weightMask & (1u << 6), 0);  // 700
  EXPECT_EQ(family->styleMask, kNormalStyle | kItalicStyle);
}

TEST(EpubPublisherFontCatalog, RejectsInvalidFacesWithoutGrowingCatalog) {
  Catalog catalog{};
  EXPECT_FALSE(catalog.addFace(0, "Invalid", 400, kNormalStyle));
  EXPECT_FALSE(catalog.addFace(1, "", 400, kNormalStyle));
  EXPECT_FALSE(catalog.addFace(1, "Invalid", 99, kNormalStyle));
  EXPECT_FALSE(catalog.addFace(1, "Invalid", 400, 0));
  EXPECT_FALSE(catalog.addFace(2, std::string(kDisplayNameBytes, 'x'), 400, kNormalStyle));
  EXPECT_EQ(catalog.count, 0);
}

TEST(EpubPublisherFontCatalog, AmbiguousIdsFailClosed) {
  Catalog catalog{};
  ASSERT_TRUE(catalog.addFace(17, "Publisher Serif", 400, kNormalStyle));
  EXPECT_FALSE(catalog.addFace(17, "Different Family", 400, kNormalStyle));
  EXPECT_EQ(catalog.find(17), nullptr);
  EXPECT_FALSE(catalog.addFace(17, "Publisher Serif", 700, kItalicStyle));
}

TEST(EpubPublisherFontCatalog, CapacityIsBoundedAndOverflowIsReported) {
  Catalog catalog{};
  for (FamilyId id = 1; id <= kMaxFamilies; ++id) {
    ASSERT_TRUE(catalog.addFace(id, "Publisher", 400, kNormalStyle));
  }
  EXPECT_EQ(catalog.count, kMaxFamilies);
  EXPECT_FALSE(catalog.addFace(kMaxFamilies + 1, "Overflow", 400, kNormalStyle));
  EXPECT_TRUE(catalog.truncated);
}

TEST(EpubPublisherFontCatalog, SelectionRequiresAdapterCapabilityAndKnownFamily) {
  Catalog catalog{};
  const FamilyId id = stableFamilyId("Publisher Serif");
  ASSERT_TRUE(catalog.addFace(id, "Publisher Serif", 400, kNormalStyle));
  EXPECT_TRUE(canSelect({}, catalog, 0));
  EXPECT_FALSE(canSelect({}, catalog, id));
  EXPECT_TRUE(canSelect({true}, catalog, id));
  EXPECT_FALSE(canSelect({true}, catalog, id + 1));
}

TEST(EpubPublisherFontCatalog, ResourceFaceIdentityPreservesPathCaseAndClosesFamilyHashCollisions) {
  Catalog catalog{};
  ASSERT_TRUE(catalog.addResourceFace(stableFamilyId("Publisher"), "Publisher", 400, 400, kNormalStyle,
                                      "OPS/Fonts/Regular.ttf", FontFormat::TrueType));
  ASSERT_TRUE(catalog.addResourceFace(stableFamilyId("Publisher"), "Publisher", 400, 400, kNormalStyle,
                                      "OPS/Fonts/regular.ttf", FontFormat::TrueType));
  EXPECT_NE(catalog.faces[0].id, catalog.faces[1].id);

  Catalog collision{};
  ASSERT_TRUE(collision.addResourceFace(17, "First", 400, 400, kNormalStyle, "OPS/Fonts/face.ttf",
                                        FontFormat::TrueType));
  EXPECT_FALSE(collision.addResourceFace(17, "Second", 400, 400, kNormalStyle, "OPS/Fonts/face.ttf",
                                         FontFormat::TrueType));
  EXPECT_EQ(collision.find(17), nullptr);
  EXPECT_EQ(collision.findFace(collision.faces[0].id), nullptr);
}

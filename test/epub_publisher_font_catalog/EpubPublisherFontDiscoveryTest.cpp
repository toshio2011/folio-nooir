#include "util/EpubPublisherFontDiscovery.h"

#include <gtest/gtest.h>

#include <cstring>
#include <string>

using namespace epub_publisher_font_catalog;

TEST(EpubPublisherFontDiscovery, ParsesFamiliesFacesAndPublicationRelativeSources) {
  Catalog catalog{};
  constexpr std::string_view css = R"CSS(
    /* font-family: "ignored" */
    @font-face {
      /* descriptor comments are ignored */ font-family: "Book Serif";
      src: local("Book Serif"), URL("../Fonts/book%20regular.ttf") format("truetype");
      font-weight: 400;
      font-style: normal;
    }
    @font-face {
      font-family: Book Serif;
      src: url(../Fonts/book-bold.otf) format('opentype');
      font-weight: bold;
      font-style: italic;
    }
  )CSS";

  const DiscoveryReport report = discoverStylesheetFonts("OPS/styles/book.css", css, catalog);
  ASSERT_EQ(report.acceptedFaces, 2u);
  EXPECT_EQ(report.rejectedFaces, 0u);
  const FamilyId familyId = stableFamilyId("book serif");
  const Family* family = catalog.find(familyId);
  ASSERT_NE(family, nullptr);
  EXPECT_STREQ(family->displayName, "Book Serif");
  ASSERT_EQ(catalog.faceCount, 2);

  const Face* regular = catalog.selectFace(familyId, 400, kNormalStyle);
  ASSERT_NE(regular, nullptr);
  EXPECT_EQ(regular->weightMin, 400);
  EXPECT_EQ(catalog.resourcePath(*regular), "OPS/Fonts/book regular.ttf");
  EXPECT_EQ(regular->format, FontFormat::TrueType);

  const Face* boldItalic = catalog.selectFace(familyId, 700, kItalicStyle);
  ASSERT_NE(boldItalic, nullptr);
  EXPECT_EQ(boldItalic->weightMin, 700);
  EXPECT_EQ(catalog.resourcePath(*boldItalic), "OPS/Fonts/book-bold.otf");
  EXPECT_EQ(boldItalic->format, FontFormat::OpenType);
}

TEST(EpubPublisherFontDiscovery, SupportsVariableWeightRangesAndObliqueStyle) {
  Catalog catalog{};
  const auto report = discoverStylesheetFonts(
      "Text/theme.css",
      "@font-face{font-family:'Variable Book';src:url(../Fonts/variable.ttf);font-weight:350 725;font-style:oblique -10deg}",
      catalog);
  ASSERT_EQ(report.acceptedFaces, 1u);
  const FamilyId id = stableFamilyId("Variable Book");
  const Face* face = catalog.selectFace(id, 600, kObliqueStyle);
  ASSERT_NE(face, nullptr);
  EXPECT_EQ(face->weightMin, 350);
  EXPECT_EQ(face->weightMax, 725);
  EXPECT_TRUE(face->variableWeight);
  EXPECT_NE(catalog.find(id)->weightMask & kVariableWeightBit, 0);
}

TEST(EpubPublisherFontDiscovery, RejectsUnsupportedSourcesAndRecoversAfterMalformedRules) {
  Catalog catalog{};
  constexpr std::string_view css = R"CSS(
    @font-face { font-family: "Bad"; src: url(https://example.test/font.ttf); }
    @font-face { font-family: "Bad Woff"; src: url(../Fonts/font.woff2) format("woff2"); }
    @font-face { font-family: "Malformed"; src url(../Fonts/no-colon.ttf); }
    @font-face { font-family: "Good"; src: url(../Fonts/good.ttf); }
  )CSS";
  const DiscoveryReport report = discoverStylesheetFonts("OPS/styles/theme.css", css, catalog);
  EXPECT_EQ(report.acceptedFaces, 1u);
  EXPECT_EQ(report.rejectedFaces, 3u);
  EXPECT_EQ(catalog.find(stableFamilyId("Good")) != nullptr, true);
  EXPECT_EQ(catalog.faceCount, 1);
}

TEST(EpubPublisherFontDiscovery, ResolvesPathsAndRejectsEscapesAndExternalUrls) {
  char output[kResourcePathBytes]{};
  ASSERT_TRUE(resolvePublicationFontPath("OPS/css/theme.css", "../Fonts/a%20b.ttf?x=1#subset", output, sizeof(output)));
  EXPECT_STREQ(output, "OPS/Fonts/a b.ttf");
  ASSERT_TRUE(resolvePublicationFontPath("OPS/css/theme.css", "/Fonts/root.ttf", output, sizeof(output)));
  EXPECT_STREQ(output, "Fonts/root.ttf");
  ASSERT_TRUE(resolvePublicationFontPath("OPS/css/theme.css", "./local.ttf", output, sizeof(output)));
  EXPECT_STREQ(output, "OPS/css/local.ttf");

  const std::string_view rejected[] = {"../../../outside.ttf", "https://example.test/font.ttf", "//host/font.ttf",
                                       "data:font/ttf;base64,AAAA", "../Fonts/%2e%2e/%2e%2e/%2e%2e/out.ttf",
                                       "../Fonts/bad%Q1.ttf", "..\\outside.ttf"};
  for (const auto url : rejected) {
    EXPECT_FALSE(resolvePublicationFontPath("OPS/css/theme.css", url, output, sizeof(output))) << url;
    EXPECT_STREQ(output, "");
  }
  EXPECT_FALSE(resolvePublicationFontPath("OPS/../theme.css", "font.ttf", output, sizeof(output)));
}

TEST(EpubPublisherFontDiscovery, EnforcesStylesheetAndFaceBounds) {
  Catalog catalog{};
  std::string tooLarge(kMaxStylesheetBytes + 1, ' ');
  const auto largeReport = discoverStylesheetFonts("OPS/theme.css", tooLarge, catalog);
  EXPECT_TRUE(largeReport.stylesheetTooLarge);
  EXPECT_EQ(largeReport.acceptedFaces, 0u);

  std::string oversizedRule = "@font-face{font-family:'Too Large';src:url(a.ttf);x:'";
  oversizedRule.append(kMaxFontFaceBlockBytes, 'x');
  oversizedRule += "'}; @font-face{font-family:'Fine';src:url(Fine.ttf)}";
  const auto ruleReport = discoverStylesheetFonts("OPS/theme.css", oversizedRule, catalog);
  EXPECT_EQ(ruleReport.acceptedFaces, 1u);
  EXPECT_EQ(ruleReport.rejectedFaces, 1u);
  EXPECT_NE(catalog.find(stableFamilyId("Fine")), nullptr);
}

TEST(EpubPublisherFontDiscovery, FaceIdentitiesAreStableAndWeightStyleSelectionIsDeterministic) {
  Catalog first{};
  Catalog second{};
  constexpr std::string_view css =
      "@font-face{font-family:'Book';src:url(../Fonts/regular.ttf);font-weight:400;font-style:normal}"
      "@font-face{font-family:'Book';src:url(../Fonts/bold.ttf);font-weight:700;font-style:normal}"
      "@font-face{font-family:'Book';src:url(../Fonts/italic.ttf);font-weight:400;font-style:italic}";
  ASSERT_EQ(discoverStylesheetFonts("OPS/theme.css", css, first).acceptedFaces, 3u);
  ASSERT_EQ(discoverStylesheetFonts("OPS/theme.css", css, second).acceptedFaces, 3u);
  for (uint8_t index = 0; index < first.faceCount; ++index) EXPECT_EQ(first.faces[index].id, second.faces[index].id);
  const auto selected = first.selectFace(stableFamilyId("Book"), 700, kItalicStyle);
  ASSERT_NE(selected, nullptr);
  EXPECT_EQ(selected->style, kItalicStyle);
  EXPECT_EQ(selected->weightMin, 400);
}

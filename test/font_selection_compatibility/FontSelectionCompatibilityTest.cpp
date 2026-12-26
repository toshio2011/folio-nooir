#include <HalStorage.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <vector>

#include "EpdFontFamily.h"
#include "FontSelectionCompatibility.h"
#include "GlyphFallbackResolver.h"
#include "InterfaceFontSelection.h"
#include "SdCardFontRegistry.h"
#include "activities/settings/FontCatalogSizeSelection.h"
#include "util/NativeFontCatalogPolicy.h"
#include "util/ReaderFontPreference.h"

namespace {

TEST(NativeFontCatalogPolicy, MapsFourSignedFaceRowsToStableReaderFamilies) {
  for (const auto& family : native_font_catalog_policy::kFamilies) {
    for (uint8_t style = 0; style < 4; ++style) {
      char code[48]{};
      ASSERT_TRUE(native_font_catalog_policy::makeFaceCode(family.id, style, code, sizeof(code)));
      const native_font_catalog_policy::Family* parsedFamily = nullptr;
      uint8_t parsedStyle = 0xFF;
      ASSERT_TRUE(native_font_catalog_policy::parseFaceCode(code, parsedFamily, parsedStyle));
      EXPECT_EQ(parsedFamily, &family);
      EXPECT_EQ(parsedStyle, style);
      EXPECT_EQ(native_font_catalog_policy::styleMask(style), static_cast<uint8_t>(1u << style));
      char filename[64]{};
      ASSERT_TRUE(native_font_catalog_policy::makeFilename(family, style, "ttf", filename, sizeof(filename)));
      EXPECT_EQ(sd_card_font_registry::nativeStyleIndex(family.directory, filename), style);
      const std::string stagedFilename = std::string(filename) + ".part";
      EXPECT_EQ(sd_card_font_registry::nativeStyleIndex(family.directory, stagedFilename.c_str()), style);
    }
  }
  const native_font_catalog_policy::Family* family = nullptr;
  uint8_t style = 0;
  EXPECT_FALSE(native_font_catalog_policy::parseFaceCode("noto-serif-unsupported", family, style));
  EXPECT_EQ(family, nullptr);
}

TEST(ReaderFontPreference, StableFamilyIdsResolveToCanonicalBitmapPackNames) {
  EXPECT_STREQ(reader_font_preference::bitmapPackNameForFamilyId(reader_font_preference::kLexendDeca), "LexendDeca");
  EXPECT_STREQ(reader_font_preference::bitmapPackNameForFamilyId(reader_font_preference::kBitter), "Bitter");
  EXPECT_STREQ(reader_font_preference::bitmapPackNameForFamilyId(reader_font_preference::kNotoSerif), "NotoSerif");
  EXPECT_STREQ(reader_font_preference::bitmapPackNameForFamilyId(reader_font_preference::kNotoSans), "NotoSans");
  EXPECT_STREQ(reader_font_preference::bitmapPackNameForFamilyId(reader_font_preference::kOpenDyslexic),
               "OpenDyslexic");
  EXPECT_EQ(reader_font_preference::bitmapPackNameForFamilyId("unknown"), nullptr);
  EXPECT_STREQ(reader_font_preference::familyIdForBitmapPackName("LexendDeca"), reader_font_preference::kLexendDeca);
  EXPECT_STREQ(reader_font_preference::familyIdForBitmapPackName("Bitter"), reader_font_preference::kBitter);
  EXPECT_STREQ(reader_font_preference::familyIdForBitmapPackName("NotoSerif"), reader_font_preference::kNotoSerif);
  EXPECT_EQ(reader_font_preference::familyIdForBitmapPackName("not-a-family"), nullptr);
}

TEST(ReaderFontPreference, ManualFamilyNameKeepsPriorityAndStableIdRemainsFallback) {
  EXPECT_STREQ(reader_font_preference::selectedBitmapPackName(reader_font_preference::kBitter, "Publisher Serif"),
               "Publisher Serif");
  EXPECT_STREQ(reader_font_preference::selectedBitmapPackName(reader_font_preference::kBitter, ""), "Bitter");
  EXPECT_EQ(reader_font_preference::selectedBitmapPackName("unknown", ""), nullptr);
}

TEST(FontCatalogSizeSelection, UsesOnlySupportedPointSizesPresentInCatalog) {
  EXPECT_EQ(font_catalog_size_selection::pointSizeFromFilename("LexendDeca_8.cpfont"), 8);
  EXPECT_EQ(font_catalog_size_selection::pointSizeFromFilename("LexendDeca_22.cpfont"), 22);
  EXPECT_EQ(font_catalog_size_selection::pointSizeFromFilename("LexendDeca_23.cpfont"), 0);
  EXPECT_EQ(font_catalog_size_selection::pointSizeFromFilename("LexendDeca_6.cpfont"), 0);
  EXPECT_EQ(font_catalog_size_selection::pointSizeFromFilename("../22.cpfont"), 0);
  std::vector<uint8_t> sizes;
  font_catalog_size_selection::appendAvailablePointSize(sizes, 16);
  font_catalog_size_selection::appendAvailablePointSize(sizes, 10);
  font_catalog_size_selection::appendAvailablePointSize(sizes, 16);
  font_catalog_size_selection::appendAvailablePointSize(sizes, 23);
  ASSERT_EQ(sizes, (std::vector<uint8_t>{10, 16}));
  EXPECT_EQ(font_catalog_size_selection::nearestAvailablePointSize(sizes, 13), 10);
}

struct TestGlyphFont {
  std::array<uint32_t, 4> codepoints{};
  uint8_t styleMask = 0;

  bool hasCodepoint(const uint32_t codepoint, const uint8_t style) const {
    if ((styleMask & style) == 0) return false;
    return std::find(codepoints.begin(), codepoints.end(), codepoint) != codepoints.end();
  }
};

TEST(FontSelectionCompatibility, GenericGlyphFallbackUsesOnlyCoveredCodepointsAndRequestedStyle) {
  constexpr uint8_t kRegular = 1;
  constexpr uint8_t kBold = 2;
  std::map<int, TestGlyphFont> fonts{
      {10, {{{'A', 'B', 0, 0}}, kRegular | kBold}},
      {20, {{{0x03A9, 0x0416, 0, 0}}, kRegular}},
  };
  std::map<int, int> fallback{{10, 20}};

  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 'A', kRegular), 10);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x03A9, kRegular), 20);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x0416, kRegular), 20);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x03A9, kBold), 10);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x2603, kRegular), 10);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 99, 10, 0x03A9, kRegular), 10);
}

TEST(FontSelectionCompatibility, MixedScriptsKeepArabicOnTheBoundBitmapFallbackRoute) {
  constexpr uint8_t kRegular = 1;
  constexpr uint8_t kBold = 2;
  std::map<int, TestGlyphFont> fonts{
      {10, {{{'A', 0x03A9, 0, 0}}, kRegular | kBold}},
      {20, {{{0x0627, 0x0644, 0, 0}}, kRegular}},
  };
  std::map<int, int> fallback{{10, 20}};

  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 'A', kRegular), 10);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x03A9, kRegular), 10);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x0627, kRegular), 20);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x0644, kRegular), 20);
  EXPECT_EQ(resolveMappedGlyphFallback(fonts, fallback, 10, 10, 0x0627, kBold), 10);
}

TEST(FontSelectionCompatibility, LegacyReaderValueUsesSerifWithoutChangingRawValue) {
  constexpr uint8_t rawLegacy = FontSelectionCompatibility::kReaderLegacyNotoSans;

  EXPECT_EQ(rawLegacy, 1);
  EXPECT_EQ(FontSelectionCompatibility::readerFamilyForRendering(rawLegacy),
            FontSelectionCompatibility::kReaderNotoSerif);
  EXPECT_EQ(FontSelectionCompatibility::readerVisibleIndex(rawLegacy), 0);
}

TEST(FontSelectionCompatibility, ReaderVisibleOptionsPutSerifBeforeSdFamilies) {
  EXPECT_EQ(FontSelectionCompatibility::kVisibleBuiltinFontCount, 1);
  EXPECT_EQ(FontSelectionCompatibility::kVisibleBuiltinFontCount + 0, 1);
  EXPECT_EQ(FontSelectionCompatibility::kVisibleBuiltinFontCount + 1, 2);
}

TEST(FontSelectionCompatibility, LegacyDictionaryValueUsesSerifWithoutChangingRawValue) {
  constexpr uint8_t rawLegacy = FontSelectionCompatibility::kDictionaryLegacyNotoSans;

  EXPECT_EQ(rawLegacy, 2);
  EXPECT_EQ(FontSelectionCompatibility::dictionaryFamilyForRendering(rawLegacy),
            FontSelectionCompatibility::kDictionaryNotoSerif);
  EXPECT_EQ(FontSelectionCompatibility::dictionaryFamilyForUi(rawLegacy),
            FontSelectionCompatibility::kDictionaryNotoSerif);
}

TEST(FontSelectionCompatibility, DictionaryVisibleValuesRemainStable) {
  EXPECT_EQ(FontSelectionCompatibility::dictionaryFamilyForUi(
                FontSelectionCompatibility::kDictionaryUseReader),
            0);
  EXPECT_EQ(FontSelectionCompatibility::dictionaryFamilyForUi(
                FontSelectionCompatibility::kDictionaryNotoSerif),
            1);
  EXPECT_EQ(FontSelectionCompatibility::kVisibleDictionaryFontCount, 2);
}

TEST(FontSelectionCompatibility, InvalidBuiltInValuesDoNotBecomeSdIndexes) {
  EXPECT_EQ(FontSelectionCompatibility::readerVisibleIndex(255), 0);
  EXPECT_EQ(FontSelectionCompatibility::dictionaryFamilyForUi(255),
            FontSelectionCompatibility::kDictionaryUseReader);
}

TEST(FontSelectionCompatibility, InterfaceFamiliesRequireEveryExactUiSize) {
  SdCardFontFamilyInfo family;
  family.files = {{"/fonts/Test/Test_8.cpfont", 8, 0},
                  {"/fonts/Test/Test_10.cpfont", 10, 0},
                  {"/fonts/Test/Test_12.cpfont", 12, 0},
                  {"/fonts/Test/Test_14.cpfont", 14, 0}};
  EXPECT_TRUE(family.hasInterfaceSizes());

  const uint8_t missingSizes[] = {8, 10, 12};
  for (const uint8_t missingSize : missingSizes) {
    auto incomplete = family;
    incomplete.files.erase(std::remove_if(incomplete.files.begin(), incomplete.files.end(),
                                          [missingSize](const SdCardFontFileInfo& file) {
                                            return file.pointSize == missingSize;
                                          }),
                           incomplete.files.end());
    EXPECT_FALSE(incomplete.hasInterfaceSizes()) << "missing " << static_cast<int>(missingSize) << " pt";
  }
}

TEST(SdCardFontRegistry, ExactReaderPointSizesUseNearestAvailableFace) {
  const std::vector<uint8_t> availableSizes = {8, 12, 18, 22};

  EXPECT_EQ(SdCardFontSizeSelection::nearestAvailablePointSize(availableSizes, 8), 8);
  EXPECT_EQ(SdCardFontSizeSelection::nearestAvailablePointSize(availableSizes, 20), 18);
  EXPECT_EQ(SdCardFontSizeSelection::nearestAvailablePointSize(availableSizes, 22), 22);
  // When equally close, choose the smaller face to avoid unexpectedly
  // increasing the requested line height.
  EXPECT_EQ(SdCardFontSizeSelection::nearestAvailablePointSize(availableSizes, 15), 12);
  EXPECT_EQ(SdCardFontSizeSelection::nearestAvailablePointSize({}, 15), 0);
}

TEST(FontSelectionCompatibility, SdResolverReceivesPhysicalPointSizeWithLegacyFallback) {
  EXPECT_EQ(reader_font_preference::pointSizeForFontResolver(8, 0), 8);
  EXPECT_EQ(reader_font_preference::pointSizeForFontResolver(22, 3), 22);
  EXPECT_EQ(reader_font_preference::pointSizeForFontResolver(0, 2), 16);
}

TEST(SdCardFontRegistry, DiscoversAuthenticStaticStyleSetAndKeepsCpfFontMetadata) {
  Storage.reset();
  Storage.addFile("/.fonts/NotoSerif/NotoSerif-Regular.ttf");
  Storage.addFile("/.fonts/NotoSerif/NotoSerif-Bold.ttf");
  Storage.addFile("/.fonts/NotoSerif/NotoSerif-Italic.ttf");
  Storage.addFile("/.fonts/NotoSerif/NotoSerif-BoldItalic.ttf");
  Storage.addFile("/.fonts/NotoSerif/NotoSerif_14.cpfont");

  SdCardFontRegistry registry;
  ASSERT_TRUE(registry.discover());
  const auto* family = registry.findFamily("NotoSerif");
  ASSERT_NE(nullptr, family);
  ASSERT_TRUE(family->hasNativeStyleSet());
  EXPECT_EQ("/.fonts/NotoSerif/NotoSerif-Regular.ttf", family->nativeStylePaths[0]);
  EXPECT_EQ("/.fonts/NotoSerif/NotoSerif-Bold.ttf", family->nativeStylePaths[1]);
  EXPECT_EQ("/.fonts/NotoSerif/NotoSerif-Italic.ttf", family->nativeStylePaths[2]);
  EXPECT_EQ("/.fonts/NotoSerif/NotoSerif-BoldItalic.ttf", family->nativeStylePaths[3]);
  EXPECT_EQ(family->nativeStylePaths[0], family->nativeFontPath);
  ASSERT_EQ(1u, family->files.size());
  EXPECT_EQ(14, family->files[0].pointSize);
}

TEST(SdCardFontRegistry, IdentifiesNativeItalicAndBoldItalicFilenamesForFaceValidation) {
  EXPECT_EQ(2, sd_card_font_registry::nativeStyleIndex("OpenDyslexic", "OpenDyslexic-Italic.otf"));
  EXPECT_EQ(3, sd_card_font_registry::nativeStyleIndex("OpenDyslexic", "OpenDyslexic-BoldItalic.otf"));
  EXPECT_EQ(-1, sd_card_font_registry::nativeStyleIndex("OpenDyslexic", "OtherFamily-Italic.otf"));
}

TEST(SdCardFontRegistry, DiscoversSharedNativeCandidateNamesWithoutChangingBitmapDiscovery) {
  // These are the exact four-face filename shapes in the shared resource
  // review inventory. The inventory remains review-only; this verifies only
  // that an owner-approved manual SD install will resolve through the
  // existing S3 registry, without a second catalog or installer model.
  struct Candidate {
    const char* family;
    const char* regular;
    const char* bold;
    const char* italic;
    const char* boldItalic;
  };
  constexpr Candidate candidates[] = {
      {"Bitter", "bitter_regular.ttf", "bitter_bold.ttf", "bitter_italic.ttf", "bitter_bolditalic.ttf"},
      {"LexendDeca", "lexenddeca_regular.ttf", "lexenddeca_bold.ttf", "lexenddeca_italic.ttf",
       "lexenddeca_bolditalic.ttf"},
      {"NotoSerif", "NotoSerif-Regular.ttf", "NotoSerif-Bold.ttf", "NotoSerif-Italic.ttf", "NotoSerif-BoldItalic.ttf"},
  };

  Storage.reset();
  for (const auto& candidate : candidates) {
    const std::string directory = std::string("/.fonts/") + candidate.family;
    Storage.addFile(directory + "/" + candidate.regular);
    Storage.addFile(directory + "/" + candidate.bold);
    Storage.addFile(directory + "/" + candidate.italic);
    Storage.addFile(directory + "/" + candidate.boldItalic);
  }
  // A native style set may coexist with legacy CPFONT files in the same
  // directory. Keep those entries available to existing bitmap consumers.
  Storage.addFile("/.fonts/Bitter/Bitter_14.cpfont");

  SdCardFontRegistry registry;
  ASSERT_TRUE(registry.discover());
  for (const auto& candidate : candidates) {
    const auto* family = registry.findFamily(candidate.family);
    ASSERT_NE(nullptr, family) << candidate.family;
    ASSERT_TRUE(family->hasNativeStyleSet()) << candidate.family;
    EXPECT_TRUE(family->hasNativeStyleSetAtPointSize(8));
    EXPECT_TRUE(family->hasNativeStyleSetAtPointSize(22));
    EXPECT_FALSE(family->hasNativeStyleSetAtPointSize(7));
    EXPECT_FALSE(family->hasNativeStyleSetAtPointSize(23));
    EXPECT_EQ(std::string("/.fonts/") + candidate.family + "/" + candidate.regular, family->nativeStylePaths[0]);
    EXPECT_EQ(std::string("/.fonts/") + candidate.family + "/" + candidate.bold, family->nativeStylePaths[1]);
    EXPECT_EQ(std::string("/.fonts/") + candidate.family + "/" + candidate.italic, family->nativeStylePaths[2]);
    EXPECT_EQ(std::string("/.fonts/") + candidate.family + "/" + candidate.boldItalic, family->nativeStylePaths[3]);
  }
  const auto* bitter = registry.findFamily("Bitter");
  ASSERT_NE(nullptr, bitter);
  ASSERT_EQ(1u, bitter->files.size());
  EXPECT_EQ(14, bitter->files.front().pointSize);
}

TEST(SdCardFontRegistry, IncompleteStyleSetDoesNotClaimAuthenticBoldItalicSet) {
  Storage.reset();
  Storage.addFile("/fonts/Book/Book-Regular.otf");
  Storage.addFile("/fonts/Book/Book-Bold.otf");
  Storage.addFile("/fonts/Book/Book-Italic.otf");
  SdCardFontRegistry registry;
  ASSERT_TRUE(registry.discover());
  const auto* family = registry.findFamily("Book");
  ASSERT_NE(nullptr, family);
  EXPECT_FALSE(family->hasNativeStyleSet());
  EXPECT_FALSE(family->nativeFontPath.empty());
}

TEST(FontSelectionCompatibility, InterfaceFontsStayUnloadedDuringHeavyModes) {
  EXPECT_TRUE(InterfaceFontSelection::mayLoadUiFontsNow(false, false, false, false));
  EXPECT_FALSE(InterfaceFontSelection::mayLoadUiFontsNow(true, false, false, false));
  EXPECT_FALSE(InterfaceFontSelection::mayLoadUiFontsNow(false, true, false, false));
  EXPECT_FALSE(InterfaceFontSelection::mayLoadUiFontsNow(false, false, true, false));
  EXPECT_FALSE(InterfaceFontSelection::mayLoadUiFontsNow(false, false, false, true));
}

TEST(FontSelectionCompatibility, CurrentReleaseStaysOnBuiltinUiFontsAndKeepsSelectionGateClosed) {
  constexpr bool familySelected = true;
  EXPECT_FALSE(InterfaceFontSelection::kCustomUiFontsEnabledForCurrentRelease);
  EXPECT_FALSE(InterfaceFontSelection::mayApplyCustomUiFont(
      InterfaceFontSelection::kCustomUiFontsEnabledForCurrentRelease, false));
  EXPECT_FALSE(InterfaceFontSelection::mayApplyCustomUiFont(
      InterfaceFontSelection::kCustomUiFontsEnabledForCurrentRelease, familySelected));
}

TEST(FontSelectionCompatibility, InterfaceMiniPackLoadsOnlyRequiredRoles) {
  EXPECT_EQ(InterfaceFontSelection::styleMaskForPointSize(8), InterfaceFontSelection::kRegularStyleMask);
  EXPECT_EQ(InterfaceFontSelection::styleMaskForPointSize(10),
            InterfaceFontSelection::kRegularStyleMask | InterfaceFontSelection::kBoldStyleMask);
  EXPECT_EQ(InterfaceFontSelection::styleMaskForPointSize(12),
            InterfaceFontSelection::kRegularStyleMask | InterfaceFontSelection::kBoldStyleMask);
  EXPECT_EQ(InterfaceFontSelection::styleMaskForPointSize(14), 0);

  const uint8_t ui8 = InterfaceFontSelection::styleMaskForPointSize(8);
  const uint8_t ui10 = InterfaceFontSelection::styleMaskForPointSize(10);
  const uint8_t ui12 = InterfaceFontSelection::styleMaskForPointSize(12);
  uint8_t miniPackRoleCount = 0;
  uint8_t fullReaderRoleCount = 0;
  const uint8_t roleMasks[] = {ui8, ui10, ui12};
  for (const uint8_t mask : roleMasks) {
    for (uint8_t style = 0; style < 4; ++style) {
      if (SdCardFontStyleMask::includes(mask, style)) ++miniPackRoleCount;
      if (SdCardFontStyleMask::includes(SdCardFontStyleMask::kAll, style)) ++fullReaderRoleCount;
    }
  }
  EXPECT_EQ(miniPackRoleCount, 5);
  EXPECT_EQ(fullReaderRoleCount, 12);

  // These masks are the exact gate used by SdCardFont::load() before it reads
  // or registers a style's interval table.
  EXPECT_TRUE(SdCardFontStyleMask::includes(ui8, EpdFontFamily::REGULAR));
  EXPECT_FALSE(SdCardFontStyleMask::includes(ui8, EpdFontFamily::BOLD));
  EXPECT_FALSE(SdCardFontStyleMask::includes(ui8, EpdFontFamily::ITALIC));
  EXPECT_FALSE(SdCardFontStyleMask::includes(ui8, EpdFontFamily::BOLD_ITALIC));
  EXPECT_TRUE(SdCardFontStyleMask::includes(ui10, EpdFontFamily::REGULAR));
  EXPECT_TRUE(SdCardFontStyleMask::includes(ui10, EpdFontFamily::BOLD));
  EXPECT_FALSE(SdCardFontStyleMask::includes(ui10, EpdFontFamily::ITALIC));
  EXPECT_FALSE(SdCardFontStyleMask::includes(ui10, EpdFontFamily::BOLD_ITALIC));

  // The Reader loader keeps the full-style default.
  for (uint8_t style = 0; style < 4; ++style) {
    EXPECT_TRUE(SdCardFontStyleMask::includes(SdCardFontStyleMask::kAll, style));
  }
}

TEST(FontSelectionCompatibility, InterfaceMiniPackFallsBackPerStyle) {
  EpdFontData customRegularData{};
  EpdFontData customBoldData{};
  EpdFontData builtinRegularData{};
  EpdFontData builtinBoldData{};
  EpdFontData builtinItalicData{};
  EpdFontData builtinBoldItalicData{};
  EpdFont customRegular(&customRegularData);
  EpdFont customBold(&customBoldData);
  EpdFont builtinRegular(&builtinRegularData);
  EpdFont builtinBold(&builtinBoldData);
  EpdFont builtinItalic(&builtinItalicData);
  EpdFont builtinBoldItalic(&builtinBoldItalicData);

  const EpdFontFamily custom8(&customRegular);
  const EpdFontFamily builtin8(&builtinRegular, &builtinBold, &builtinItalic, &builtinBoldItalic);
  const EpdFontFamily mini8 = EpdFontFamily::withStyleFallbacks(
      custom8, builtin8, InterfaceFontSelection::styleMaskForPointSize(8));
  EXPECT_EQ(mini8.getData(EpdFontFamily::REGULAR), &customRegularData);
  EXPECT_EQ(mini8.getData(EpdFontFamily::BOLD), &builtinBoldData);
  EXPECT_EQ(mini8.getData(EpdFontFamily::ITALIC), &builtinItalicData);
  EXPECT_EQ(mini8.getData(EpdFontFamily::BOLD_ITALIC), &builtinBoldItalicData);

  // A missing custom 10/12 pt Bold face uses built-in Bold instead of
  // silently resolving to the custom Regular face.
  const EpdFontFamily custom10(&customRegular);
  const EpdFontFamily mini10 = EpdFontFamily::withStyleFallbacks(
      custom10, builtin8, InterfaceFontSelection::styleMaskForPointSize(10));
  EXPECT_EQ(mini10.getData(EpdFontFamily::REGULAR), &customRegularData);
  EXPECT_EQ(mini10.getData(EpdFontFamily::BOLD), &builtinBoldData);

  const EpdFontFamily custom10Bold(&customRegular, &customBold);
  const EpdFontFamily mini10Bold = EpdFontFamily::withStyleFallbacks(
      custom10Bold, builtin8, InterfaceFontSelection::styleMaskForPointSize(10));
  EXPECT_EQ(mini10Bold.getData(EpdFontFamily::REGULAR), &customRegularData);
  EXPECT_EQ(mini10Bold.getData(EpdFontFamily::BOLD), &customBoldData);
}

TEST(FontSelectionCompatibility, MissingOrUnpersistableInterfaceFamilyFallsBack) {
  EXPECT_FALSE(InterfaceFontSelection::isCompatibleFamily(nullptr, 32));

  SdCardFontFamilyInfo family;
  family.name = "Installed";
  family.files = {{"/fonts/Installed/Installed_8.cpfont", 8, 0},
                  {"/fonts/Installed/Installed_10.cpfont", 10, 0},
                  {"/fonts/Installed/Installed_12.cpfont", 12, 0}};
  EXPECT_TRUE(InterfaceFontSelection::isCompatibleFamily(&family, 32));
  EXPECT_FALSE(InterfaceFontSelection::isCompatibleFamily(&family, family.name.size()));

  family.name.clear();
  EXPECT_FALSE(InterfaceFontSelection::isCompatibleFamily(&family, 32));
}

}  // namespace

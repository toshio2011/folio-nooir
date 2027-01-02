#include <EpdFontFamily.h>
#include <FtFont.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "MockS3FontRuntime.h"
#include "S3NativeFontFamily.h"

namespace {
constexpr uint32_t kReplacementGlyph = 0xFFFD;

struct SourceStats {
  size_t calls = 0;
  size_t bytesRead = 0;
  size_t largestRequest = 0;
  size_t largestResult = 0;
  bool destroyed = false;
};

class MemoryFontSource final : public S3NativeFontSource {
 public:
  MemoryFontSource(std::vector<uint8_t> bytes, const uint32_t identity, std::shared_ptr<SourceStats> stats,
                   const size_t maxRead = static_cast<size_t>(-1))
      : bytes_(std::move(bytes)), identity_(identity), stats_(std::move(stats)), maxRead_(maxRead) {}
  ~MemoryFontSource() override { stats_->destroyed = true; }

  uint64_t size() const override { return bytes_.size(); }
  uint32_t stableIdentity() const override { return identity_; }
  unsigned long readAt(const unsigned long offset, unsigned char* output, const unsigned long count) override {
    ++stats_->calls;
    stats_->largestRequest = std::max(stats_->largestRequest, static_cast<size_t>(count));
    if (!output || offset >= bytes_.size()) return 0;
    const size_t remaining = bytes_.size() - static_cast<size_t>(offset);
    const size_t readBytes = std::min({static_cast<size_t>(count), remaining, maxRead_});
    std::copy_n(bytes_.data() + offset, readBytes, output);
    stats_->bytesRead += readBytes;
    stats_->largestResult = std::max(stats_->largestResult, readBytes);
    return static_cast<unsigned long>(readBytes);
  }

 private:
  std::vector<uint8_t> bytes_;
  uint32_t identity_;
  std::shared_ptr<SourceStats> stats_;
  size_t maxRead_;
};

struct RuntimeHooks {
  EpdGlyph glyph{};
  uint8_t bitmap[2]{0xAA, 0x55};
  size_t metricCalls = 0;
  size_t bitmapCalls = 0;
  size_t kerningCalls = 0;
  size_t ligatureCalls = 0;
  bool rejectMetrics = false;
};

const EpdGlyph* runtimeMetrics(void* context, const uint32_t codepoint) {
  auto& hooks = *static_cast<RuntimeHooks*>(context);
  ++hooks.metricCalls;
  if (hooks.rejectMetrics || codepoint != 'B') return nullptr;
  return &hooks.glyph;
}

const uint8_t* runtimeBitmap(void* context, const EpdGlyph*) {
  auto& hooks = *static_cast<RuntimeHooks*>(context);
  ++hooks.bitmapCalls;
  return hooks.bitmap;
}

int8_t runtimeKerning(void* context, uint32_t, uint32_t) {
  ++static_cast<RuntimeHooks*>(context)->kerningCalls;
  return -3;
}

uint32_t runtimeLigature(void* context, const uint32_t left, const uint32_t right) {
  auto& hooks = *static_cast<RuntimeHooks*>(context);
  ++hooks.ligatureCalls;
  return left == 'f' && right == 'i' ? 0xFB01 : 0;
}

std::vector<uint8_t> readFixture() {
  std::ifstream file(S3_NATIVE_FONT_TTF_FIXTURE, std::ios::binary);
  if (!file) return {};
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void warmFreeType(const std::vector<uint8_t>& bytes) {
  freeink::font::FtFont::FaceInfo info{};
  ASSERT_EQ(freeink::font::FtFont::InspectResult::Ok,
            freeink::font::FtFont::inspectMemory(bytes.data(), static_cast<uint32_t>(bytes.size()), info));
}

class S3NativeFontSourceTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(s3_native_font_test::configureAllocator());
    fontBytes = readFixture();
    ASSERT_GT(fontBytes.size(), 512u);
    warmFreeType(fontBytes);
    baseline = s3_native_font_test::allocationSnapshot();
  }

  std::vector<uint8_t> fontBytes;
  s3_native_font_test::AllocationSnapshot baseline{};
};

TEST_F(S3NativeFontSourceTest, LoadsInjectedResourceRendersGlyphAndReleasesOwnedResources) {
  auto stats = std::make_shared<SourceStats>();
  const auto start = std::chrono::steady_clock::now();
  {
    S3NativeFontFamily family;
    ASSERT_TRUE(family.load(std::make_unique<MemoryFontSource>(fontBytes, 0x12345678u, stats), 16, true));
    EXPECT_TRUE(family.ready());
    EXPECT_EQ(16, family.pointSize());
    EXPECT_GT(family.pixelSize(), 0);

    const EpdFontFamily epd = family.epdFamily();
    EXPECT_TRUE(epd.hasCodepoint('A'));
    EXPECT_FALSE(epd.hasCodepoint(0x10FFFF));
    const EpdGlyph* glyph = epd.getGlyph('A');
    ASSERT_NE(nullptr, glyph);
    EXPECT_GT(glyph->width, 0);
    EXPECT_GT(glyph->height, 0);
    EXPECT_TRUE(epd.hasCodepoint(0x03A9));
    EXPECT_TRUE(epd.hasCodepoint(0x0627));
    EXPECT_NE(nullptr, epd.getGlyph(0x0627));
    EXPECT_FALSE(stats->destroyed);

    const auto allocations = s3_native_font_test::allocationSnapshot();
    EXPECT_EQ(S3NativeFontFamily::kGlyphWorkspaceBytes, allocations.workspaceLive);
    EXPECT_EQ(S3NativeGlyphCache::kArenaBytes, allocations.cacheLive);
    EXPECT_GT(allocations.fontHeapPeak, baseline.fontHeapLive);
    EXPECT_GT(stats->calls, 0u);
    EXPECT_GT(stats->bytesRead, 0u);
    EXPECT_LT(stats->largestResult, fontBytes.size());
    ::testing::Test::RecordProperty("font_read_calls", static_cast<int>(stats->calls));
    ::testing::Test::RecordProperty("font_read_bytes", static_cast<int>(stats->bytesRead));
    ::testing::Test::RecordProperty("font_source_peak_heap_bytes", static_cast<int>(allocations.fontHeapPeak));
    ::testing::Test::RecordProperty("mock_psram_cache_bytes", static_cast<int>(allocations.cacheLive));
  }
  const auto elapsedUs =
      std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
  const auto after = s3_native_font_test::allocationSnapshot();
  EXPECT_TRUE(stats->destroyed);
  EXPECT_EQ(baseline.fontHeapLive, after.fontHeapLive);
  EXPECT_EQ(0u, after.workspaceLive);
  EXPECT_EQ(0u, after.cacheLive);
  EXPECT_EQ(after.cacheAllocations, after.cacheFrees);
  EXPECT_GT(elapsedUs, 0);
  ::testing::Test::RecordProperty("font_load_and_render_latency_us", static_cast<int>(elapsedUs));
}

TEST(EpdFontRuntimeHooks, DispatchRuntimeCallbacksAndKeepStaticFallbackWhenHooksAreNull) {
  RuntimeHooks hooks{};
  hooks.glyph = {4, 5, 64, 0, 4, 0, 0};
  const EpdGlyph staticGlyph{2, 3, 48, 0, 3, 0, 0};
  const EpdGlyph replacementGlyph{1, 1, 16, 0, 1, 0, 0};
  const EpdGlyph glyphs[]{staticGlyph, replacementGlyph};
  const EpdUnicodeInterval intervals[]{{'A', 'A', 0}, {kReplacementGlyph, kReplacementGlyph, 1}};
  const uint8_t staticBitmap[]{0x11, 0x22};
  EpdFontData data{};
  data.bitmap = staticBitmap;
  data.glyph = glyphs;
  data.intervals = intervals;
  data.intervalCount = 2;
  data.glyphMissCtx = &hooks;
  data.glyphMetricsHandler = runtimeMetrics;
  data.glyphBitmapHandler = runtimeBitmap;
  data.kerningHandler = runtimeKerning;
  data.ligatureHandler = runtimeLigature;
  EpdFont font(&data);

  EXPECT_EQ(font.getGlyphMetrics('A'), &glyphs[0]);  // resident static metrics stay first
  EXPECT_EQ(font.getGlyphMetrics('B'), &hooks.glyph);
  EXPECT_EQ(font.getGlyphMetrics('C'), &glyphs[1]);  // null hook falls back to replacement metrics
  EXPECT_EQ(hooks.metricCalls, 2u);
  EXPECT_EQ(font.getKerning('A', 'V'), -3);
  EXPECT_EQ(font.getLigature('f', 'i'), 0xFB01u);
  EXPECT_EQ(hooks.kerningCalls, 1u);
  EXPECT_EQ(hooks.ligatureCalls, 1u);

  EXPECT_EQ(data.glyphBitmapHandler(data.glyphMissCtx, &hooks.glyph), hooks.bitmap);
  EXPECT_EQ(hooks.bitmapCalls, 1u);
  EXPECT_EQ(&data.bitmap[staticGlyph.dataOffset], staticBitmap);  // null callback keeps the legacy static path

  data.glyphMetricsHandler = nullptr;
  data.glyphBitmapHandler = nullptr;
  data.kerningHandler = nullptr;
  data.ligatureHandler = nullptr;
  EXPECT_EQ(font.getGlyphMetrics('A'), &glyphs[0]);
  EXPECT_EQ(font.getGlyphMetrics('B'), &glyphs[1]);
  EXPECT_EQ(font.getKerning('A', 'V'), 0);
  EXPECT_EQ(font.getLigature('f', 'i'), 0u);
}

TEST(EpdFontRuntimeHooks, NullMetricsUseReplacementAndInactiveLigaturesPreserveInput) {
  RuntimeHooks hooks{};
  hooks.rejectMetrics = true;
  const EpdGlyph replacementGlyph{1, 1, 16, 0, 1, 0, 0};
  const EpdGlyph glyphs[]{replacementGlyph};
  const EpdUnicodeInterval intervals[]{{kReplacementGlyph, kReplacementGlyph, 0}};
  EpdFontData data{};
  data.glyph = glyphs;
  data.intervals = intervals;
  data.intervalCount = 1;
  data.glyphMissCtx = &hooks;
  data.glyphMetricsHandler = runtimeMetrics;
  data.kerningHandler = runtimeKerning;
  data.ligatureHandler = runtimeLigature;
  EpdFont font(&data);

  EXPECT_EQ(font.getGlyphMetrics('Z'), &glyphs[0]);
  EXPECT_EQ(hooks.metricCalls, 1u);  // requested glyph misses the hook; replacement is resident
  const char* untouched = "x";
  EXPECT_EQ(font.applyLigatures('x', untouched), static_cast<uint32_t>('x'));
  EXPECT_EQ(untouched, "x");
  EXPECT_EQ(hooks.ligatureCalls, 1u);            // callback is queried once and a nonmatch preserves the input
  EXPECT_EQ(font.getLigature(0xFEFB, 'x'), 0u);  // shaped Arabic presentation forms bypass callbacks
  EXPECT_EQ(hooks.ligatureCalls, 1u);
  EXPECT_EQ(font.getKerning(0x3000, 'x'), 0);  // CJK break spacing bypasses callbacks
  EXPECT_EQ(hooks.kerningCalls, 0u);
}

TEST_F(S3NativeFontSourceTest, StaticNotoFacesRenderAllStylesAndSizesWithOneStreamedFaceResident) {
  const std::array<std::string, 4> paths{
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-Regular.ttf",
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-Bold.ttf",
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-Italic.ttf",
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-BoldItalic.ttf",
  };
  const std::array<EpdFontFamily::Style, 4> styles{EpdFontFamily::REGULAR, EpdFontFamily::BOLD, EpdFontFamily::ITALIC,
                                                   EpdFontFamily::BOLD_ITALIC};
  for (uint8_t pointSize = 8; pointSize <= 22; ++pointSize) {
    s3_test_storage::resetStats();
    {
      S3NativeFontFamily family;
      ASSERT_TRUE(family.loadStyleSet(paths, pointSize, false)) << "point size " << static_cast<int>(pointSize);
      EXPECT_EQ(pointSize, family.pointSize());
      const EpdFontFamily epd = family.epdFamily();
      for (const auto style : styles) {
        ASSERT_TRUE(epd.hasCodepoint('M', style));
        const EpdGlyph* glyph = epd.getGlyph('M', style);
        ASSERT_NE(nullptr, glyph);
        EXPECT_GT(glyph->width, 0);
        EXPECT_GT(glyph->height, 0);
        EXPECT_EQ(1u, s3_test_storage::activeFiles());
      }
      EXPECT_EQ(1u, s3_test_storage::peakFiles());
      EXPECT_EQ(S3NativeFontFamily::kGlyphWorkspaceBytes, s3_native_font_test::allocationSnapshot().workspaceLive);
      EXPECT_EQ(0u, s3_native_font_test::allocationSnapshot().cacheLive);
    }
    EXPECT_EQ(0u, s3_test_storage::activeFiles());
    EXPECT_EQ(0u, s3_native_font_test::allocationSnapshot().workspaceLive);
    EXPECT_EQ(baseline.fontHeapLive, s3_native_font_test::allocationSnapshot().fontHeapLive);
  }
}

void expectReviewedStaticFamily(const std::array<std::string, 4>& paths, const size_t baselineFontHeapLive) {
  const std::array<EpdFontFamily::Style, 4> styles{EpdFontFamily::REGULAR, EpdFontFamily::BOLD, EpdFontFamily::ITALIC,
                                                   EpdFontFamily::BOLD_ITALIC};
  for (uint8_t pointSize = 8; pointSize <= 22; ++pointSize) {
    s3_test_storage::resetStats();
    {
      S3NativeFontFamily family;
      ASSERT_TRUE(family.loadStyleSet(paths, pointSize, false)) << "point size " << static_cast<int>(pointSize);
      const EpdFontFamily epd = family.epdFamily();
      for (const auto style : styles) {
        ASSERT_TRUE(epd.hasCodepoint('M', style));
        const EpdGlyph* glyph = epd.getGlyph('M', style);
        ASSERT_NE(nullptr, glyph);
        EXPECT_GT(glyph->width, 0);
        EXPECT_GT(glyph->height, 0);
        EXPECT_FALSE(epd.hasCodepoint(0x0627, style));  // Arabic remains on the dedicated fallback chain.
        EXPECT_EQ(1u, s3_test_storage::activeFiles());
      }
      EXPECT_EQ(1u, s3_test_storage::peakFiles());
      EXPECT_EQ(S3NativeFontFamily::kGlyphWorkspaceBytes, s3_native_font_test::allocationSnapshot().workspaceLive);
      EXPECT_EQ(0u, s3_native_font_test::allocationSnapshot().cacheLive);
    }
    EXPECT_EQ(0u, s3_test_storage::activeFiles());
    EXPECT_EQ(0u, s3_native_font_test::allocationSnapshot().workspaceLive);
    EXPECT_EQ(baselineFontHeapLive, s3_native_font_test::allocationSnapshot().fontHeapLive);
  }
}

TEST_F(S3NativeFontSourceTest, ReviewedLexendDecaFacesRenderAllStylesAcrossTheScalableRange) {
  expectReviewedStaticFamily({std::string(S3_NATIVE_FONT_LEXEND_DECA_DIR) + "/lexenddeca_regular.ttf",
                              std::string(S3_NATIVE_FONT_LEXEND_DECA_DIR) + "/lexenddeca_bold.ttf",
                              std::string(S3_NATIVE_FONT_LEXEND_DECA_DIR) + "/lexenddeca_italic.ttf",
                              std::string(S3_NATIVE_FONT_LEXEND_DECA_DIR) + "/lexenddeca_bolditalic.ttf"},
                             baseline.fontHeapLive);
}

TEST_F(S3NativeFontSourceTest, ReviewedBitterFacesRenderAllStylesAcrossTheScalableRange) {
  expectReviewedStaticFamily({std::string(S3_NATIVE_FONT_BITTER_DIR) + "/bitter_regular.ttf",
                              std::string(S3_NATIVE_FONT_BITTER_DIR) + "/bitter_bold.ttf",
                              std::string(S3_NATIVE_FONT_BITTER_DIR) + "/bitter_italic.ttf",
                              std::string(S3_NATIVE_FONT_BITTER_DIR) + "/bitter_bolditalic.ttf"},
                             baseline.fontHeapLive);
}

TEST_F(S3NativeFontSourceTest, ReviewedExternalNotoSerifFacesRenderAllStylesAcrossTheScalableRange) {
  expectReviewedStaticFamily({std::string(S3_NATIVE_FONT_EXTERNAL_NOTO_SERIF_DIR) + "/NotoSerif-Regular.ttf",
                              std::string(S3_NATIVE_FONT_EXTERNAL_NOTO_SERIF_DIR) + "/NotoSerif-Bold.ttf",
                              std::string(S3_NATIVE_FONT_EXTERNAL_NOTO_SERIF_DIR) + "/NotoSerif-Italic.ttf",
                              std::string(S3_NATIVE_FONT_EXTERNAL_NOTO_SERIF_DIR) + "/NotoSerif-BoldItalic.ttf"},
                             baseline.fontHeapLive);
}

TEST_F(S3NativeFontSourceTest, StaticOpenDyslexicCffFacesRenderAllStylesAndSizesWithOneStreamedFaceResident) {
  const std::array<std::string, 4> paths{
      std::string(S3_NATIVE_FONT_OPENDYSLEXIC_DIR) + "/OpenDyslexic-Regular.otf",
      std::string(S3_NATIVE_FONT_OPENDYSLEXIC_DIR) + "/OpenDyslexic-Bold.otf",
      std::string(S3_NATIVE_FONT_OPENDYSLEXIC_DIR) + "/OpenDyslexic-Italic.otf",
      std::string(S3_NATIVE_FONT_OPENDYSLEXIC_DIR) + "/OpenDyslexic-BoldItalic.otf",
  };
  const std::array<EpdFontFamily::Style, 4> styles{EpdFontFamily::REGULAR, EpdFontFamily::BOLD, EpdFontFamily::ITALIC,
                                                   EpdFontFamily::BOLD_ITALIC};
  for (uint8_t pointSize = 8; pointSize <= 22; ++pointSize) {
    s3_test_storage::resetStats();
    {
      S3NativeFontFamily family;
      ASSERT_TRUE(family.loadStyleSet(paths, pointSize, false)) << "point size " << static_cast<int>(pointSize);
      EXPECT_EQ(pointSize, family.pointSize());
      const EpdFontFamily epd = family.epdFamily();
      for (const auto style : styles) {
        ASSERT_TRUE(epd.hasCodepoint('M', style));
        const EpdGlyph* glyph = epd.getGlyph('M', style);
        ASSERT_NE(nullptr, glyph);
        EXPECT_GT(glyph->width, 0);
        EXPECT_GT(glyph->height, 0);
        EXPECT_EQ(1u, s3_test_storage::activeFiles());
      }
      EXPECT_EQ(1u, s3_test_storage::peakFiles());
      EXPECT_EQ(S3NativeFontFamily::kGlyphWorkspaceBytes, s3_native_font_test::allocationSnapshot().workspaceLive);
      EXPECT_EQ(0u, s3_native_font_test::allocationSnapshot().cacheLive);
    }
    EXPECT_EQ(0u, s3_test_storage::activeFiles());
    EXPECT_EQ(0u, s3_native_font_test::allocationSnapshot().workspaceLive);
    EXPECT_EQ(baseline.fontHeapLive, s3_native_font_test::allocationSnapshot().fontHeapLive);
  }
}

TEST_F(S3NativeFontSourceTest, StaticStyleMetadataMismatchRejectsFamilyAndReleasesResources) {
  const std::array<std::string, 4> paths{
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-Regular.ttf",
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-Regular.ttf",
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-Italic.ttf",
      std::string(S3_NATIVE_FONT_NOTO_SERIF_DIR) + "/NotoSerif-BoldItalic.ttf",
  };
  {
    S3NativeFontFamily family;
    EXPECT_FALSE(family.loadStyleSet(paths, 14, true));
    EXPECT_FALSE(family.ready());
  }
  const auto after = s3_native_font_test::allocationSnapshot();
  EXPECT_EQ(baseline.fontHeapLive, after.fontHeapLive);
  EXPECT_EQ(0u, after.workspaceLive);
  EXPECT_EQ(0u, after.cacheLive);
  EXPECT_EQ(0u, s3_test_storage::activeFiles());
}

TEST_F(S3NativeFontSourceTest, RejectsMalformedAndShortReadsAndStillDestroysProviders) {
  auto malformedStats = std::make_shared<SourceStats>();
  {
    std::vector<uint8_t> malformed(128, 0xA5);
    S3NativeFontFamily family;
    EXPECT_FALSE(family.load(std::make_unique<MemoryFontSource>(std::move(malformed), 1u, malformedStats), 16, true));
    EXPECT_FALSE(family.ready());
    EXPECT_FALSE(malformedStats->destroyed);
  }
  EXPECT_TRUE(malformedStats->destroyed);

  auto shortReadStats = std::make_shared<SourceStats>();
  {
    S3NativeFontFamily family;
    EXPECT_FALSE(family.load(std::make_unique<MemoryFontSource>(fontBytes, 2u, shortReadStats, 7), 16, true));
    EXPECT_FALSE(family.ready());
    EXPECT_GT(shortReadStats->calls, 0u);
  }
  EXPECT_TRUE(shortReadStats->destroyed);
  const auto after = s3_native_font_test::allocationSnapshot();
  EXPECT_EQ(baseline.fontHeapLive, after.fontHeapLive);
  EXPECT_EQ(0u, after.workspaceLive);
  EXPECT_EQ(0u, after.cacheLive);
}

TEST_F(S3NativeFontSourceTest, ChangedResourceIdentityAndContentInvalidateFingerprint) {
  uint32_t originalFingerprint = 0;
  {
    auto stats = std::make_shared<SourceStats>();
    S3NativeFontFamily family;
    ASSERT_TRUE(family.load(std::make_unique<MemoryFontSource>(fontBytes, 0xCAFEu, stats), 16, false));
    originalFingerprint = family.contentFingerprint();
  }

  {
    auto stats = std::make_shared<SourceStats>();
    S3NativeFontFamily family;
    ASSERT_TRUE(family.load(std::make_unique<MemoryFontSource>(fontBytes, 0xCAFFu, stats), 16, false));
    EXPECT_NE(originalFingerprint, family.contentFingerprint());
  }

  std::vector<uint8_t> replacedBytes = fontBytes;
  replacedBytes.push_back(0);
  {
    auto stats = std::make_shared<SourceStats>();
    S3NativeFontFamily family;
    ASSERT_TRUE(family.load(std::make_unique<MemoryFontSource>(std::move(replacedBytes), 0xCAFEu, stats), 16, false));
    EXPECT_NE(originalFingerprint, family.contentFingerprint());
  }
  const auto after = s3_native_font_test::allocationSnapshot();
  EXPECT_EQ(baseline.fontHeapLive, after.fontHeapLive);
  EXPECT_EQ(0u, after.workspaceLive);
  EXPECT_EQ(0u, after.cacheLive);
}

TEST_F(S3NativeFontSourceTest, RepeatedFamilySwitchingKeepsCacheBoundedAndReclaimsEveryFace) {
  constexpr size_t kSwitches = 24;
  size_t peakFontHeap = baseline.fontHeapLive;
  size_t peakCache = 0;
  int64_t totalUs = 0;
  std::vector<uint32_t> fingerprints;
  fingerprints.reserve(kSwitches);

  for (size_t i = 0; i < kSwitches; ++i) {
    auto stats = std::make_shared<SourceStats>();
    const auto start = std::chrono::steady_clock::now();
    {
      S3NativeFontFamily family;
      ASSERT_TRUE(family.load(std::make_unique<MemoryFontSource>(fontBytes, 0x4000u + i, stats),
                              static_cast<uint8_t>(12 + (i % 8)), true));
      const EpdFontFamily epd = family.epdFamily();
      ASSERT_NE(nullptr, epd.getGlyph(static_cast<uint32_t>('A' + (i % 26))));
      fingerprints.push_back(family.contentFingerprint());
      const auto active = s3_native_font_test::allocationSnapshot();
      EXPECT_EQ(S3NativeFontFamily::kGlyphWorkspaceBytes, active.workspaceLive);
      EXPECT_EQ(S3NativeGlyphCache::kArenaBytes, active.cacheLive);
      peakFontHeap = std::max(peakFontHeap, active.fontHeapPeak);
      peakCache = std::max(peakCache, active.cacheLive);
    }
    totalUs += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    EXPECT_TRUE(stats->destroyed);
    const auto afterSwitch = s3_native_font_test::allocationSnapshot();
    EXPECT_EQ(baseline.fontHeapLive, afterSwitch.fontHeapLive);
    EXPECT_EQ(0u, afterSwitch.workspaceLive);
    EXPECT_EQ(0u, afterSwitch.cacheLive);
  }

  for (size_t i = 1; i < fingerprints.size(); ++i) EXPECT_NE(fingerprints[i - 1], fingerprints[i]);
  const auto final = s3_native_font_test::allocationSnapshot();
  EXPECT_EQ(final.cacheAllocations, final.cacheFrees);
  ::testing::Test::RecordProperty("repeated_font_switch_count", static_cast<int>(kSwitches));
  ::testing::Test::RecordProperty("repeated_font_switch_total_us", static_cast<int>(totalUs));
  ::testing::Test::RecordProperty("repeated_font_switch_peak_heap_bytes", static_cast<int>(peakFontHeap));
  ::testing::Test::RecordProperty("repeated_font_switch_peak_mock_psram_bytes", static_cast<int>(peakCache));
}

TEST_F(S3NativeFontSourceTest, RejectsOversizedResourceBeforeReadingAndReleasesIt) {
  class OversizedSource final : public S3NativeFontSource {
   public:
    explicit OversizedSource(std::shared_ptr<SourceStats> stats) : stats_(std::move(stats)) {}
    ~OversizedSource() override { stats_->destroyed = true; }
    uint64_t size() const override { return S3NativeFontFamily::kMaximumFontFileBytes + 1; }
    uint32_t stableIdentity() const override { return 99; }
    unsigned long readAt(unsigned long, unsigned char*, unsigned long) override {
      ++stats_->calls;
      return 0;
    }

   private:
    std::shared_ptr<SourceStats> stats_;
  };

  auto stats = std::make_shared<SourceStats>();
  {
    S3NativeFontFamily family;
    EXPECT_FALSE(family.load(std::make_unique<OversizedSource>(stats), 16, true));
    EXPECT_FALSE(family.ready());
    EXPECT_EQ(0u, stats->calls);
  }
  EXPECT_TRUE(stats->destroyed);
  const auto after = s3_native_font_test::allocationSnapshot();
  EXPECT_EQ(baseline.fontHeapLive, after.fontHeapLive);
  EXPECT_EQ(0u, after.workspaceLive);
  EXPECT_EQ(0u, after.cacheLive);
}

TEST_F(S3NativeFontSourceTest, WorkspaceAllocationFailureReleasesFontAndSource) {
  auto stats = std::make_shared<SourceStats>();
  s3_native_font_test::failNextWorkspaceAllocation();
  {
    S3NativeFontFamily family;
    EXPECT_FALSE(family.load(std::make_unique<MemoryFontSource>(fontBytes, 0x5151u, stats), 16, true));
    EXPECT_FALSE(family.ready());
  }
  EXPECT_TRUE(stats->destroyed);
  const auto after = s3_native_font_test::allocationSnapshot();
  EXPECT_EQ(baseline.fontHeapLive, after.fontHeapLive);
  EXPECT_EQ(0u, after.workspaceLive);
  EXPECT_EQ(0u, after.cacheLive);
}

TEST_F(S3NativeFontSourceTest, CacheAllocationFailureKeepsRenderingAvailableWithoutCache) {
  auto stats = std::make_shared<SourceStats>();
  s3_native_font_test::failNextGlyphCacheAllocation();
  {
    S3NativeFontFamily family;
    ASSERT_TRUE(family.load(std::make_unique<MemoryFontSource>(fontBytes, 0x6161u, stats), 16, true));
    const EpdFontFamily epd = family.epdFamily();
    EXPECT_NE(nullptr, epd.getGlyph('A'));
    const auto active = s3_native_font_test::allocationSnapshot();
    EXPECT_EQ(0u, active.cacheLive);
    EXPECT_EQ(S3NativeFontFamily::kGlyphWorkspaceBytes, active.workspaceLive);
  }
  const auto after = s3_native_font_test::allocationSnapshot();
  EXPECT_TRUE(stats->destroyed);
  EXPECT_EQ(baseline.fontHeapLive, after.fontHeapLive);
  EXPECT_EQ(0u, after.workspaceLive);
  EXPECT_EQ(0u, after.cacheLive);
}
}  // namespace

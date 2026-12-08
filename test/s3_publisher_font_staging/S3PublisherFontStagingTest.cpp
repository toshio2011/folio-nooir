#include <FtFont.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "MockS3FontRuntime.h"
#include "S3BuiltinFontSource.h"
#include "S3NativeFontFamily.h"
#include "S3PublisherFontStaging.h"

namespace {
using namespace epub_publisher_font_catalog;
constexpr char kStageDir[] = "/.crosspoint/publisher-font-stage";
constexpr uint64_t kFamilyId = UINT64_C(0x0102030405060708);
constexpr uint64_t kGeneration = UINT64_C(0x1122334455667788);

uint32_t crc32(const std::vector<uint8_t>& bytes) {
  uint32_t crc = 0xffffffffu;
  for (uint8_t byte : bytes) {
    crc ^= byte;
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

struct EpubResource {
  Catalog catalog;
  std::vector<uint8_t> bytes;
  uint64_t generation = kGeneration;
  bool mutateAfterStat = false;
  bool stopAfterFirstChunk = false;
  bool valid = false;
  FaceId faceId = 0;

  EpubResource() {
    bytes = {0, 1, 0, 0};
    for (size_t i = 0; i < 12 * 1024 + 17; ++i) bytes.push_back(static_cast<uint8_t>((i * 37u) & 0xffu));
    valid = catalog.addResourceFace(kFamilyId, "Publisher Serif", 400, 400, kNormalStyle,
                                    "Fonts/publisher.ttf", FontFormat::TrueType) && catalog.faceCount == 1;
    if (valid) faceId = catalog.faces[0].id;
  }

  static bool stat(const void* context, std::string_view path, ResourceInfo& info) {
    const auto& self = *static_cast<const EpubResource*>(context);
    if (path != "Fonts/publisher.ttf") return false;
    info = {static_cast<uint32_t>(self.bytes.size()), crc32(self.bytes), self.generation};
    return true;
  }
  static bool stream(const void* context, std::string_view path, ResourceChunkConsumer consume, void* consumeContext) {
    auto& self = *const_cast<EpubResource*>(static_cast<const EpubResource*>(context));
    if (path != "Fonts/publisher.ttf" || !consume) return false;
    size_t offset = 0;
    size_t chunkIndex = 0;
    while (offset < self.bytes.size()) {
      const size_t length = std::min(kMaxFontResourceChunkBytes, self.bytes.size() - offset);
      if (self.stopAfterFirstChunk && chunkIndex == 1) return false;
      if (self.mutateAfterStat && offset == 0) self.bytes.back() ^= 0x80;
      if (!consume(consumeContext, self.bytes.data() + offset, length)) return false;
      offset += length;
      ++chunkIndex;
    }
    return true;
  }
  static uint64_t getGeneration(const void* context) {
    return static_cast<const EpubResource*>(context)->generation;
  }

  ReadOnlyFontResourceProvider provider() const {
    return ReadOnlyFontResourceProvider(catalog, {this, stat, stream, getGeneration});
  }
};

std::vector<String> stagedFiles() { return Storage.listFiles(kStageDir, 100); }

class MemoryFontSource final : public S3NativeFontSource {
 public:
  explicit MemoryFontSource(const std::vector<uint8_t>& bytes) : bytes_(bytes) {}

  uint64_t size() const override { return bytes_.size(); }
  uint32_t stableIdentity() const override { return 0x4c455845u; }
  unsigned long readAt(const unsigned long offset, unsigned char* buffer, const unsigned long count) override {
    if (!buffer || offset >= bytes_.size()) return 0;
    const auto remaining = bytes_.size() - offset;
    const size_t length = std::min<size_t>(count, remaining);
    std::memcpy(buffer, bytes_.data() + offset, length);
    return static_cast<unsigned long>(length);
  }

 private:
  const std::vector<uint8_t>& bytes_;
};

class S3PublisherFontStagingTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    ASSERT_TRUE(s3_native_font_test::configureAllocator());
  }
};

TEST_F(S3PublisherFontStagingTest, StreamsVerifiedResourceIntoOwningRandomAccessSource) {
  EpubResource epub;
  ASSERT_TRUE(epub.valid);
  std::unique_ptr<S3NativeFontSource> source;
  ResourceInfo info{};
  const auto status = S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 16, source, &info);

  ASSERT_EQ(status, ResourceStatus::Ok);
  ASSERT_TRUE(source);
  EXPECT_EQ(source->size(), epub.bytes.size());
  EXPECT_EQ(info.size, epub.bytes.size());
  EXPECT_EQ(info.crc32, crc32(epub.bytes));
  EXPECT_NE(source->stableIdentity(), 0u);
  EXPECT_EQ(stagedFiles().size(), 1u);

  std::vector<uint8_t> readback(epub.bytes.size());
  EXPECT_EQ(source->readAt(0, readback.data(), readback.size()), readback.size());
  std::array<uint8_t, 31> randomAccess{};
  EXPECT_EQ(source->readAt(7000, randomAccess.data(), randomAccess.size()), randomAccess.size());
  EXPECT_TRUE(std::equal(randomAccess.begin(), randomAccess.end(), epub.bytes.begin() + 7000));
  EXPECT_EQ(readback, epub.bytes);
  EXPECT_EQ(source->readAt(static_cast<unsigned long>(source->size()), readback.data(), 10), 0u);

  source.reset();
  EXPECT_TRUE(stagedFiles().empty());
}

TEST_F(S3PublisherFontStagingTest, StagedEpubFaceLoadsAndRendersThroughNativeRandomAccessAdapter) {
  std::ifstream fixture(S3_NATIVE_FONT_TTF_FIXTURE, std::ios::binary);
  ASSERT_TRUE(fixture.good());
  EpubResource epub;
  epub.bytes = {std::istreambuf_iterator<char>(fixture), std::istreambuf_iterator<char>()};
  ASSERT_GT(epub.bytes.size(), 512u);
  epub.valid = epub.catalog.addResourceFace(kFamilyId, "Publisher Serif", 400, 400, kNormalStyle,
                                             "Fonts/publisher.ttf", FontFormat::TrueType);
  ASSERT_TRUE(epub.valid);
  epub.faceId = epub.catalog.faces[0].id;

  std::unique_ptr<S3NativeFontSource> source;
  ASSERT_EQ(ResourceStatus::Ok,
            S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 16, source));
  ASSERT_TRUE(source);
  const uint32_t identity = source->stableIdentity();
  ASSERT_NE(identity, 0u);
  ASSERT_EQ(1u, stagedFiles().size());
  {
    S3NativeFontFamily family;
    ASSERT_TRUE(family.load(std::move(source), 16, true));
    const EpdFontFamily rendered = family.epdFamily();
    EXPECT_TRUE(rendered.hasCodepoint('A'));
    EXPECT_NE(nullptr, rendered.getGlyph('A'));
    EXPECT_FALSE(rendered.hasCodepoint(0x10ffff));
    EXPECT_NE(0u, family.contentFingerprint());
  }
  EXPECT_TRUE(stagedFiles().empty());
  const auto allocations = s3_native_font_test::allocationSnapshot();
  EXPECT_EQ(0u, allocations.workspaceLive);
  EXPECT_EQ(0u, allocations.cacheLive);
  EXPECT_EQ(allocations.cacheAllocations, allocations.cacheFrees);
}

TEST_F(S3PublisherFontStagingTest, NativeAdapterScalesReaderRangeAndReleasesAllFourStyleRoles) {
  std::ifstream fixture(S3_NATIVE_FONT_TTF_FIXTURE, std::ios::binary);
  ASSERT_TRUE(fixture.good());
  const std::vector<uint8_t> fontBytes{std::istreambuf_iterator<char>(fixture), std::istreambuf_iterator<char>()};
  ASSERT_GT(fontBytes.size(), 512u);

  constexpr EpdFontFamily::Style styles[] = {EpdFontFamily::REGULAR, EpdFontFamily::BOLD, EpdFontFamily::ITALIC,
                                             EpdFontFamily::BOLD_ITALIC};
  for (uint8_t pointSize = 8; pointSize <= 22; ++pointSize) {
    {
      S3NativeFontFamily family;
      auto source = std::make_unique<MemoryFontSource>(fontBytes);
      ASSERT_TRUE(family.load(std::move(source), pointSize, true)) << "point size " << unsigned(pointSize);
      EXPECT_EQ(family.pointSize(), pointSize);
      EXPECT_GT(family.pixelSize(), 0u);

      const EpdFontFamily rendered = family.epdFamily();
      for (const auto style : styles) {
        const EpdGlyph* glyph = rendered.getGlyph('A', style);
        ASSERT_NE(glyph, nullptr) << "point size " << unsigned(pointSize) << " style " << unsigned(style);
        EXPECT_GT(glyph->width, 0u);
        EXPECT_GT(glyph->height, 0u);
      }
    }
    const auto allocations = s3_native_font_test::allocationSnapshot();
    EXPECT_EQ(0u, allocations.workspaceLive) << "point size " << unsigned(pointSize);
    EXPECT_EQ(0u, allocations.cacheLive) << "point size " << unsigned(pointSize);
    EXPECT_EQ(allocations.cacheAllocations, allocations.cacheFrees) << "point size " << unsigned(pointSize);
  }
}

TEST_F(S3PublisherFontStagingTest, BuiltinLexendAndBitterRenderAllSizesAndStyleRoles) {
  struct BuiltinTypefaceCase {
    S3BuiltinTypeface typeface;
    const char* name;
  };
  constexpr BuiltinTypefaceCase fonts[] = {{S3BuiltinTypeface::LexendDeca, "Lexend Deca"},
                                           {S3BuiltinTypeface::Bitter, "Bitter"}};
  constexpr EpdFontFamily::Style styles[] = {EpdFontFamily::REGULAR, EpdFontFamily::BOLD, EpdFontFamily::ITALIC,
                                             EpdFontFamily::BOLD_ITALIC};

  for (const auto& fontCase : fonts) {
    for (uint8_t pointSize = 8; pointSize <= 22; ++pointSize) {
      {
        auto source = openS3BuiltinTypeface(fontCase.typeface);
        ASSERT_NE(source, nullptr) << fontCase.name;
        S3NativeFontFamily family;
        ASSERT_TRUE(family.load(std::move(source), pointSize, true))
            << fontCase.name << " point size " << unsigned(pointSize);
        EXPECT_EQ(family.pointSize(), pointSize);

        const EpdFontFamily rendered = family.epdFamily();
        for (const auto style : styles) {
          const EpdGlyph* glyph = rendered.getGlyph('A', style);
          ASSERT_NE(glyph, nullptr) << fontCase.name << " point size " << unsigned(pointSize) << " style "
                                    << unsigned(style);
          EXPECT_GT(glyph->width, 0u);
          EXPECT_GT(glyph->height, 0u);
          const EpdFontData* data = rendered.getData(style);
          ASSERT_NE(data->glyphBitmapHandler, nullptr);
          EXPECT_NE(data->glyphBitmapHandler(data->glyphMissCtx, glyph), nullptr);
        }
      }
      const auto allocations = s3_native_font_test::allocationSnapshot();
      EXPECT_EQ(0u, allocations.workspaceLive) << fontCase.name << " point size " << unsigned(pointSize);
      EXPECT_EQ(0u, allocations.cacheLive) << fontCase.name << " point size " << unsigned(pointSize);
      EXPECT_EQ(allocations.cacheAllocations, allocations.cacheFrees)
          << fontCase.name << " point size " << unsigned(pointSize);
    }
  }
}

TEST_F(S3PublisherFontStagingTest, ProviderIntegrityFailureAbortsAndPublishesNoSource) {
  EpubResource epub;
  ASSERT_TRUE(epub.valid);
  epub.mutateAfterStat = true;
  std::unique_ptr<S3NativeFontSource> source;
  EXPECT_EQ(S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 16, source),
            ResourceStatus::IntegrityError);
  EXPECT_FALSE(source);
  EXPECT_TRUE(stagedFiles().empty());
}

TEST_F(S3PublisherFontStagingTest, InterruptedStreamAbortsTemporaryFile) {
  EpubResource epub;
  ASSERT_TRUE(epub.valid);
  epub.stopAfterFirstChunk = true;
  std::unique_ptr<S3NativeFontSource> source;
  EXPECT_EQ(S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 16, source),
            ResourceStatus::IoError);
  EXPECT_FALSE(source);
  EXPECT_TRUE(stagedFiles().empty());
}

TEST_F(S3PublisherFontStagingTest, GenerationAndFaceIdentityInvalidateCacheKeys) {
  EpubResource epub;
  ASSERT_TRUE(epub.valid);
  std::unique_ptr<S3NativeFontSource> first;
  ASSERT_EQ(S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 16, first),
            ResourceStatus::Ok);
  const uint32_t firstIdentity = first->stableIdentity();

  epub.generation++;
  std::unique_ptr<S3NativeFontSource> second;
  ASSERT_EQ(S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 16, second),
            ResourceStatus::Ok);
  EXPECT_NE(firstIdentity, second->stableIdentity());
  EXPECT_EQ(stagedFiles().size(), 2u);
  first.reset();
  second.reset();
  EXPECT_TRUE(stagedFiles().empty());
}

TEST_F(S3PublisherFontStagingTest, ColdRestartCleanupRemovesOnlyPrivateOrphansAndAllowsRestaging) {
  Storage.inject("/.crosspoint/publisher-font-stage/orphan.tmp", {1, 2, 3});
  Storage.inject("/.fonts/UserFace/UserFace.ttf", {0, 1, 0, 0, 9});
  ASSERT_TRUE(S3PublisherFontStaging::cleanupOrphanedFiles());
  EXPECT_TRUE(stagedFiles().empty());
  EXPECT_TRUE(Storage.exists("/.fonts/UserFace/UserFace.ttf"));

  EpubResource epub;
  ASSERT_TRUE(epub.valid);
  std::unique_ptr<S3NativeFontSource> restored;
  ASSERT_EQ(S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 16, restored),
            ResourceStatus::Ok);
  std::array<uint8_t, 4> signature{};
  EXPECT_EQ(restored->readAt(0, signature.data(), signature.size()), signature.size());
  EXPECT_EQ(signature, (std::array<uint8_t, 4>{0, 1, 0, 0}));
  restored.reset();
}

TEST_F(S3PublisherFontStagingTest, RejectsInvalidPointSizeBeforeStaging) {
  EpubResource epub;
  ASSERT_TRUE(epub.valid);
  std::unique_ptr<S3NativeFontSource> source;
  EXPECT_EQ(S3PublisherFontStaging::stage(epub.provider(), epub.faceId, epub.generation, 0, source),
            ResourceStatus::Unsupported);
  EXPECT_TRUE(stagedFiles().empty());
}
}  // namespace

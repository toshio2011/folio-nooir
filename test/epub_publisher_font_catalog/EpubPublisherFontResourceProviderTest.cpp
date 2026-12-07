#include "util/EpubPublisherFontResourceProvider.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using namespace epub_publisher_font_catalog;

namespace {
uint32_t crc32(const std::vector<uint8_t>& bytes) {
  uint32_t crc = 0xffffffffu;
  for (uint8_t value : bytes) {
    crc ^= value;
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

struct FakeArchive {
  std::vector<uint8_t> bytes;
  uint64_t generation = 7;
  size_t chunkBytes = 1;
  bool missing = false;
  bool mutateDuringStream = false;
  bool stopped = false;
  uint32_t reportedCrc = 0;
  uint32_t reportedSize = 0;
};

uint64_t currentGeneration(const void* context) { return static_cast<const FakeArchive*>(context)->generation; }

bool statResource(const void* context, std::string_view path, ResourceInfo& info) {
  const auto& archive = *static_cast<const FakeArchive*>(context);
  if (archive.missing || path != "OPS/Fonts/book.ttf") return false;
  info.size = archive.reportedSize ? archive.reportedSize : static_cast<uint32_t>(archive.bytes.size());
  info.crc32 = archive.reportedCrc ? archive.reportedCrc : crc32(archive.bytes);
  info.generation = archive.generation;
  return true;
}

bool streamResource(const void* context, std::string_view path, ResourceChunkConsumer consume, void* consumeContext) {
  auto& archive = *const_cast<FakeArchive*>(static_cast<const FakeArchive*>(context));
  if (path != "OPS/Fonts/book.ttf") return false;
  for (size_t offset = 0; offset < archive.bytes.size();) {
    const size_t count = std::min(archive.chunkBytes, archive.bytes.size() - offset);
    if (!consume(consumeContext, archive.bytes.data() + offset, count)) return false;
    offset += count;
    if (archive.mutateDuringStream && offset >= archive.chunkBytes) ++archive.generation;
  }
  return true;
}

struct FakeSink {
  std::vector<uint8_t> staged;
  FaceId selectedFaceId = 0;
  bool committed = false;
  bool aborted = false;
  bool rejectWrites = false;
  bool rejectCommit = false;
};

bool beginStaging(void* context, const Face& face, const ResourceInfo&) {
  static_cast<FakeSink*>(context)->selectedFaceId = face.id;
  return true;
}
bool writeStaged(void* context, const uint8_t* bytes, size_t size) {
  auto& sink = *static_cast<FakeSink*>(context);
  if (sink.rejectWrites) return false;
  sink.staged.insert(sink.staged.end(), bytes, bytes + size);
  return true;
}
bool commitStaging(void* context) {
  auto& sink = *static_cast<FakeSink*>(context);
  if (sink.rejectCommit) return false;
  sink.committed = true;
  return true;
}
void abortStaging(void* context) {
  auto& sink = *static_cast<FakeSink*>(context);
  sink.staged.clear();
  sink.aborted = true;
}

std::vector<uint8_t> validFont() {
  return {0x00, 0x01, 0x00, 0x00, 0, 1, 0, 0, 0, 0, 0, 0, 0xAA, 0xBB, 0xCC};
}

Catalog oneFaceCatalog() {
  Catalog catalog{};
  EXPECT_TRUE(catalog.addResourceFace(stableFamilyId("Book"), "Book", 400, 400, kNormalStyle,
                                      "OPS/Fonts/book.ttf", FontFormat::TrueType));
  return catalog;
}

Catalog weightedCatalog() {
  Catalog catalog{};
  const FamilyId familyId = stableFamilyId("Book");
  const bool regularAdded = catalog.addResourceFace(familyId, "Book", 400, 400, kNormalStyle,
                                                    "OPS/Fonts/book.ttf", FontFormat::TrueType);
  const bool boldAdded = catalog.addResourceFace(familyId, "Book", 700, 700, kNormalStyle,
                                                 "OPS/Fonts/book.ttf", FontFormat::TrueType);
  EXPECT_TRUE(regularAdded);
  EXPECT_TRUE(boldAdded);
  return catalog;
}

ResourceBackend backendFor(FakeArchive& archive) {
  return {&archive, statResource, streamResource, currentGeneration};
}

StagedResourceSink sinkFor(FakeSink& sink) {
  return {&sink, beginStaging, writeStaged, commitStaging, abortStaging};
}

ResourceStatus fetch(FakeArchive& archive, Catalog& catalog, FakeSink& sink, size_t maximumBytes = 1024) {
  ReadOnlyFontResourceProvider provider(catalog, backendFor(archive));
  const FaceId faceId = catalog.faces[0].id;
  return provider.stream(faceId, archive.generation, maximumBytes, sinkFor(sink));
}
}  // namespace

TEST(EpubPublisherFontResourceProvider, StreamsSplitSignatureInOrderAndCommitsOnlyAfterValidation) {
  FakeArchive archive;
  archive.bytes = validFont();
  archive.chunkBytes = 1;
  Catalog catalog = oneFaceCatalog();
  FakeSink sink;

  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::Ok);
  EXPECT_TRUE(sink.committed);
  EXPECT_FALSE(sink.aborted);
  EXPECT_EQ(sink.staged, archive.bytes);
}

TEST(EpubPublisherFontResourceProvider, MissingMalformedAndOversizedResourcesAreRejected) {
  FakeArchive archive;
  archive.bytes = validFont();
  Catalog catalog = oneFaceCatalog();
  FakeSink sink;
  archive.missing = true;
  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::Missing);
  EXPECT_FALSE(sink.committed);

  archive.missing = false;
  archive.bytes[0] = 'N';
  sink = {};
  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::InvalidFont);
  EXPECT_TRUE(sink.aborted);
  EXPECT_TRUE(sink.staged.empty());

  archive.bytes = validFont();
  archive.reportedSize = static_cast<uint32_t>(kMaxFontResourceBytes + 1);
  sink = {};
  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::TooLarge);
  EXPECT_FALSE(sink.committed);
}

TEST(EpubPublisherFontResourceProvider, CRCFailureAbortsStagedBytes) {
  FakeArchive archive;
  archive.bytes = validFont();
  archive.reportedCrc = crc32(archive.bytes) ^ 1u;
  Catalog catalog = oneFaceCatalog();
  FakeSink sink;

  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::IntegrityError);
  EXPECT_FALSE(sink.committed);
  EXPECT_TRUE(sink.aborted);
  EXPECT_TRUE(sink.staged.empty());
}

TEST(EpubPublisherFontResourceProvider, RejectsBackendChunksAboveTheBound) {
  FakeArchive archive;
  archive.bytes = validFont();
  archive.bytes.resize(kMaxFontResourceChunkBytes + 16, 0);
  archive.chunkBytes = kMaxFontResourceChunkBytes + 1;
  Catalog catalog = oneFaceCatalog();
  FakeSink sink;

  EXPECT_EQ(fetch(archive, catalog, sink, kMaxFontResourceChunkBytes * 2), ResourceStatus::InvalidChunk);
  EXPECT_TRUE(sink.aborted);
  EXPECT_FALSE(sink.committed);
}

TEST(EpubPublisherFontResourceProvider, RejectsStaleAndChangedPublicationGenerations) {
  FakeArchive archive;
  archive.bytes = validFont();
  Catalog catalog = oneFaceCatalog();
  FakeSink sink;
  ReadOnlyFontResourceProvider provider(catalog, backendFor(archive));
  const uint64_t cachedGeneration = provider.generation();
  ++archive.generation;  // Publication remount/reload invalidates a cached face key.
  EXPECT_EQ(provider.stream(catalog.faces[0].id, cachedGeneration, 1024, sinkFor(sink)), ResourceStatus::StaleGeneration);

  archive.mutateDuringStream = true;
  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::StaleGeneration);
  EXPECT_FALSE(sink.committed);
  EXPECT_TRUE(sink.aborted);
  EXPECT_TRUE(sink.staged.empty());
}

TEST(EpubPublisherFontResourceProvider, ConsumerFailureAndCommitFailureDiscardTheStagingArea) {
  FakeArchive archive;
  archive.bytes = validFont();
  Catalog catalog = oneFaceCatalog();
  FakeSink sink;
  sink.rejectWrites = true;
  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::ConsumerStopped);
  EXPECT_TRUE(sink.aborted);
  EXPECT_TRUE(sink.staged.empty());

  sink = {};
  sink.rejectCommit = true;
  EXPECT_EQ(fetch(archive, catalog, sink), ResourceStatus::ConsumerStopped);
  EXPECT_TRUE(sink.aborted);
  EXPECT_FALSE(sink.committed);
  EXPECT_TRUE(sink.staged.empty());
}

TEST(EpubPublisherFontResourceProvider, RejectsInvalidLimitsAndUnknownFaceIds) {
  FakeArchive archive;
  archive.bytes = validFont();
  Catalog catalog = oneFaceCatalog();
  FakeSink sink;
  ReadOnlyFontResourceProvider provider(catalog, backendFor(archive));
  EXPECT_EQ(provider.stream(catalog.faces[0].id, archive.generation, 0, sinkFor(sink)), ResourceStatus::Unsupported);
  EXPECT_EQ(provider.stream(catalog.faces[0].id, archive.generation, kMaxFontResourceBytes + 1, sinkFor(sink)),
            ResourceStatus::Unsupported);
  EXPECT_EQ(provider.stream(UINT64_C(123), archive.generation, 1024, sinkFor(sink)), ResourceStatus::InvalidFace);
}

TEST(EpubPublisherFontResourceProvider, ResolvesAndStreamsTransientCssFacesWithinWeightBounds) {
  FakeArchive archive;
  archive.bytes = validFont();
  Catalog catalog = weightedCatalog();
  FakeSink sink;
  ReadOnlyFontResourceProvider provider(catalog, backendFor(archive));
  const Face* regular = catalog.selectFace(stableFamilyId("Book"), 400, kNormalStyle);
  const Face* bold = catalog.selectFace(stableFamilyId("Book"), 700, kNormalStyle);
  ASSERT_NE(regular, nullptr);
  ASSERT_NE(bold, nullptr);

  for (const uint16_t weight : {1, 50, 400}) {
    sink = {};
    EXPECT_EQ(provider.streamCssFace(stableFamilyId("Book"), weight, 0, archive.generation, 1024, sinkFor(sink)),
              ResourceStatus::Ok);
    EXPECT_EQ(sink.selectedFaceId, regular->id);
    EXPECT_TRUE(sink.committed);
  }
  sink = {};
  EXPECT_EQ(provider.streamCssFace(stableFamilyId("Book"), 1000, 0, archive.generation, 1024, sinkFor(sink)),
            ResourceStatus::Ok);
  EXPECT_EQ(sink.selectedFaceId, bold->id);
  EXPECT_TRUE(sink.committed);

  for (const uint16_t weight : {0, 1001}) {
    sink = {};
    EXPECT_EQ(provider.streamCssFace(stableFamilyId("Book"), weight, 0, archive.generation, 1024, sinkFor(sink)),
              ResourceStatus::InvalidFace);
    EXPECT_FALSE(sink.committed);
  }
  EXPECT_EQ(provider.streamCssFace(stableFamilyId("Book"), 400, 3, archive.generation, 1024, sinkFor(sink)),
            ResourceStatus::InvalidFace);
}

TEST(EpubPublisherFontResourceProvider, RevalidatesPathsBeforeCallingThePublicationBackend) {
  FakeArchive archive;
  archive.bytes = validFont();
  Catalog catalog = oneFaceCatalog();
  std::memcpy(catalog.resourcePaths.data(), "../Fonts/book.ttf", sizeof("../Fonts/book.ttf") - 1);
  catalog.faces[0].pathLength = sizeof("../Fonts/book.ttf") - 1;
  FakeSink sink;
  ReadOnlyFontResourceProvider provider(catalog, backendFor(archive));

  EXPECT_EQ(provider.stream(catalog.faces[0].id, archive.generation, 1024, sinkFor(sink)), ResourceStatus::InvalidFace);
  EXPECT_FALSE(sink.committed);
}

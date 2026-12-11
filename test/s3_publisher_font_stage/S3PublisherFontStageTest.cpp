#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

#include "src/util/S3PublisherFontStage.h"

namespace {

struct FakeFiles {
  std::map<std::string, std::vector<uint8_t>> files;
  std::string writing;
  bool failRename = false;

  static bool open(void* context, const char* path) {
    auto& self = *static_cast<FakeFiles*>(context);
    self.writing = path;
    self.files[self.writing].clear();
    return true;
  }
  static size_t write(void* context, const uint8_t* bytes, const size_t size) {
    auto& self = *static_cast<FakeFiles*>(context);
    auto& file = self.files[self.writing];
    file.insert(file.end(), bytes, bytes + size);
    return size;
  }
  static bool finish(void* context, bool) {
    static_cast<FakeFiles*>(context)->writing.clear();
    return true;
  }
  static uint64_t size(void* context, const char* path) {
    auto& self = *static_cast<FakeFiles*>(context);
    const auto found = self.files.find(path);
    return found == self.files.end() ? UINT64_MAX : found->second.size();
  }
  static bool exists(void* context, const char* path) {
    return static_cast<FakeFiles*>(context)->files.count(path) != 0;
  }
  static bool remove(void* context, const char* path) {
    return static_cast<FakeFiles*>(context)->files.erase(path) == 1;
  }
  static bool rename(void* context, const char* from, const char* to) {
    auto& self = *static_cast<FakeFiles*>(context);
    if (self.failRename) return false;
    auto found = self.files.find(from);
    if (found == self.files.end() || self.files.count(to)) return false;
    self.files[to] = std::move(found->second);
    self.files.erase(found);
    return true;
  }
};

S3PublisherFontStage makeStage(FakeFiles& files) {
  return {"font.part",
          "font.bin",
          {&files, FakeFiles::open, FakeFiles::write, FakeFiles::finish, FakeFiles::size, FakeFiles::exists,
           FakeFiles::remove, FakeFiles::rename}};
}

epub_publisher_font_catalog::Face face() {
  epub_publisher_font_catalog::Face result;
  result.id = 7;
  return result;
}

epub_publisher_font_catalog::ResourceInfo info(size_t size, uint32_t crc, uint64_t generation) {
  return {static_cast<uint32_t>(size), crc, generation};
}

bool writeAll(const epub_publisher_font_catalog::StagedResourceSink& sink, const uint8_t* bytes, size_t size) {
  return sink.begin(sink.context, face(), info(size, 0x12345678, 9)) && sink.write(sink.context, bytes, size) &&
         sink.commit(sink.context);
}

TEST(S3PublisherFontStage, PromotesOnlyCompleteBytesAndKeysThemByFaceAndGeneration) {
  FakeFiles files;
  auto stage = makeStage(files);
  const auto sink = stage.sink();
  const uint8_t bytes[] = {0, 1, 2, 3, 4};

  ASSERT_TRUE(writeAll(sink, bytes, sizeof(bytes)));
  EXPECT_FALSE(stage.active());
  EXPECT_TRUE(stage.committedMatches(7, info(sizeof(bytes), 0x12345678, 9)));
  EXPECT_FALSE(stage.committedMatches(8, info(sizeof(bytes), 0x12345678, 9)));
  EXPECT_FALSE(stage.committedMatches(7, info(sizeof(bytes), 0x12345678, 10)));
  EXPECT_EQ(files.files["font.bin"], (std::vector<uint8_t>{0, 1, 2, 3, 4}));
  EXPECT_EQ(files.files.count("font.part"), 0u);
}

TEST(S3PublisherFontStage, AbortPreservesPreviouslyCommittedCacheAndRemovesPartialFile) {
  FakeFiles files;
  auto stage = makeStage(files);
  const auto sink = stage.sink();
  const uint8_t original[] = {1, 2, 3};
  ASSERT_TRUE(writeAll(sink, original, sizeof(original)));

  ASSERT_TRUE(sink.begin(sink.context, face(), info(5, 1, 10)));
  const uint8_t partial[] = {9, 8};
  ASSERT_TRUE(sink.write(sink.context, partial, sizeof(partial)));
  sink.abort(sink.context);

  EXPECT_FALSE(stage.active());
  EXPECT_TRUE(stage.committedMatches(7, info(sizeof(original), 0x12345678, 9)));
  EXPECT_EQ(files.files["font.bin"], (std::vector<uint8_t>{1, 2, 3}));
  EXPECT_EQ(files.files.count("font.part"), 0u);
}

TEST(S3PublisherFontStage, RejectsShortTransferAndFailedPromotion) {
  FakeFiles files;
  auto stage = makeStage(files);
  auto sink = stage.sink();
  const uint8_t shortData[] = {1, 2};
  ASSERT_TRUE(sink.begin(sink.context, face(), info(3, 0, 1)));
  ASSERT_TRUE(sink.write(sink.context, shortData, sizeof(shortData)));
  EXPECT_FALSE(sink.commit(sink.context));
  EXPECT_FALSE(stage.hasCommittedResource());
  EXPECT_EQ(files.files.count("font.part"), 0u);

  files.failRename = true;
  const uint8_t bytes[] = {1, 2, 3};
  EXPECT_FALSE(writeAll(sink, bytes, sizeof(bytes)));
  EXPECT_FALSE(stage.hasCommittedResource());
  EXPECT_EQ(files.files.count("font.part"), 0u);
}

}  // namespace

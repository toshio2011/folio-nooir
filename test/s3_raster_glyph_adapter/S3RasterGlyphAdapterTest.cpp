#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include "src/util/S3RasterGlyphAdapter.h"

TEST(S3RasterGlyphAdapter, PacksCoverageIntoExistingRendererBitOrder) {
  constexpr std::array<uint8_t, 5> coverage = {0, 85, 170, 255, 255};
  std::array<uint8_t, 2> packed{};
  size_t written = 0;
  ASSERT_TRUE(s3_font::packCoverageToEpd2Bit(coverage.data(), coverage.size(), 1, packed.data(), packed.size(),
                                             &written));
  EXPECT_EQ(2u, written);
  EXPECT_EQ(0x1Bu, packed[0]);
  EXPECT_EQ(0xC0u, packed[1]);
}

TEST(S3RasterGlyphAdapter, RejectsUnrepresentableOrShortBuffersWithoutWriting) {
  constexpr std::array<uint8_t, 4> coverage = {0, 85, 170, 255};
  std::array<uint8_t, 2> packed = {0xAA, 0x55};
  size_t written = 99;
  EXPECT_FALSE(s3_font::packCoverageToEpd2Bit(coverage.data(), 256, 1, packed.data(), packed.size(), &written));
  EXPECT_EQ(0u, written);
  EXPECT_EQ(0xAAu, packed[0]);
  EXPECT_EQ(0x55u, packed[1]);
  EXPECT_FALSE(s3_font::packCoverageToEpd2Bit(coverage.data(), 2, 2, packed.data(), 0, &written));
  EXPECT_EQ(0u, written);
  EXPECT_EQ(0xAAu, packed[0]);
}

TEST(S3RasterGlyphAdapter, AllowsEmptyGlyphsWithoutBuffers) {
  size_t written = 99;
  EXPECT_TRUE(s3_font::packCoverageToEpd2Bit(nullptr, 0, 12, nullptr, 0, &written));
  EXPECT_EQ(0u, written);
  EXPECT_EQ(0u, s3_font::packed2BitBytes(0, 12));
}

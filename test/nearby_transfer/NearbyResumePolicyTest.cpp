#include "NearbyResumePolicy.h"

#include <gtest/gtest.h>

#include <array>

namespace resume = NearbyResumePolicy;

TEST(NearbyResumePolicy, RoundTripsBoundedCheckpointAndRejectsCorruption) {
  resume::Checkpoint checkpoint;
  checkpoint.totalBytes = 10'000;
  checkpoint.committedBytes = 2'048;
  checkpoint.fullCrc = 0x12345678;
  checkpoint.prefixCrc = 0xAABBCCDD;
  checkpoint.chunkBytes = 1'024;
  checkpoint.fileName = "novel.epub";

  std::array<uint8_t, resume::MAX_CHECKPOINT_BYTES> encoded{};
  size_t encodedLength = 0;
  ASSERT_TRUE(resume::encodeCheckpoint(checkpoint, encoded.data(), encoded.size(), encodedLength));
  resume::Checkpoint decoded;
  ASSERT_TRUE(resume::decodeCheckpoint(encoded.data(), encodedLength, decoded));
  EXPECT_EQ(decoded.totalBytes, checkpoint.totalBytes);
  EXPECT_EQ(decoded.committedBytes, checkpoint.committedBytes);
  EXPECT_EQ(decoded.fullCrc, checkpoint.fullCrc);
  EXPECT_EQ(decoded.prefixCrc, checkpoint.prefixCrc);
  EXPECT_EQ(decoded.chunkBytes, checkpoint.chunkBytes);
  EXPECT_EQ(decoded.fileName, checkpoint.fileName);

  encoded[16] ^= 0x40;
  EXPECT_FALSE(resume::decodeCheckpoint(encoded.data(), encodedLength, decoded));
  EXPECT_FALSE(resume::decodeCheckpoint(encoded.data(), encodedLength + 1, decoded));
}

TEST(NearbyResumePolicy, RequiresExactIdentityAndCommittedFileLength) {
  const resume::Checkpoint checkpoint{10'000, 2'048, 0x12345678, 0xAABBCCDD, 1'024, "novel.epub"};
  EXPECT_TRUE(resume::canResume(checkpoint, "novel.epub", 10'000, 0x12345678, 1'024, 2'048));
  EXPECT_FALSE(resume::canResume(checkpoint, "renamed.epub", 10'000, 0x12345678, 1'024, 2'048));
  EXPECT_FALSE(resume::canResume(checkpoint, "novel.epub", 10'000, 0x12345679, 1'024, 2'048));
  EXPECT_FALSE(resume::canResume(checkpoint, "novel.epub", 10'000, 0x12345678, 1'024, 3'000));
}

TEST(NearbyResumePolicy, OnlyAcceptsChunkAlignedOrCompleteOffsets) {
  EXPECT_TRUE(resume::validOffset(5'000, 2'048, 1'024));
  EXPECT_TRUE(resume::validOffset(5'000, 5'000, 1'024));
  EXPECT_FALSE(resume::validOffset(5'000, 2'000, 1'024));
  EXPECT_FALSE(resume::validOffset(5'000, 5'001, 1'024));
  EXPECT_FALSE(resume::validOffset(5'000, 2'048, 1'023));
  EXPECT_FALSE(resume::validOffset(0, 0, 1'024));
}

TEST(NearbyResumePolicy, EncodesAndValidatesResumeAcknowledgement) {
  std::array<uint8_t, resume::ACCEPT_BYTES> encoded{};
  resume::encodeAccept(encoded.data(), 1'024, 4'096, 0x89ABCDEF);
  uint16_t chunk = 0;
  uint64_t offset = 0;
  uint32_t prefixCrc = 0;
  ASSERT_TRUE(resume::decodeAccept(encoded.data(), encoded.size(), chunk, offset, prefixCrc));
  EXPECT_EQ(chunk, 1'024);
  EXPECT_EQ(offset, 4'096u);
  EXPECT_EQ(prefixCrc, 0x89ABCDEFu);
  EXPECT_FALSE(resume::decodeAccept(encoded.data(), encoded.size() - 1, chunk, offset, prefixCrc));
  resume::encodeAccept(encoded.data(), 1'023, 4'096, 0);
  EXPECT_FALSE(resume::decodeAccept(encoded.data(), encoded.size(), chunk, offset, prefixCrc));
}

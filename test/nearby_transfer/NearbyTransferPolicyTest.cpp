#include <NearbyTransfer.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "NearbyTransferPolicy.h"

namespace nearby = freeink::nearby;
namespace policy = NearbyTransferPolicy;

namespace {
std::vector<uint8_t> offer(const std::string& peer, const std::string& file, const uint64_t size,
                           const uint16_t chunkBytes) {
  std::vector<uint8_t> payload(12 + peer.size() + file.size());
  nearby::writeU64(payload.data(), size);
  nearby::writeU16(payload.data() + 8, chunkBytes);
  payload[10] = static_cast<uint8_t>(peer.size());
  payload[11] = static_cast<uint8_t>(file.size());
  std::copy(peer.begin(), peer.end(), payload.begin() + 12);
  std::copy(file.begin(), file.end(), payload.begin() + 12 + peer.size());
  return payload;
}
}  // namespace

TEST(NearbyTransferPolicy, AllowsOnlyTheFiveSupportedReadingFormats) {
  for (const char* name : {"book.epub", "book.TXT", "book.xtc", "book.xtch", "book.cbz"})
    EXPECT_TRUE(policy::safeFileName(name)) << name;
  for (const char* name : {"book.mobi", "book.pdf", "book.zip", "../book.epub", ".hidden.epub",
                           "book.epub/other", "book.epub.", "book.epub "})
    EXPECT_FALSE(policy::safeFileName(name)) << name;
}

TEST(NearbyTransferPolicy, BuildsBoundedPathsAndKeepBothNames) {
  std::string path = "stale";
  ASSERT_TRUE(policy::buildDestinationPath("/Books/Series", "volume 1.epub", path));
  EXPECT_EQ(path, "/Books/Series/volume 1.epub");
  std::string copy;
  ASSERT_TRUE(policy::buildKeepBothPath(path, 2, copy));
  EXPECT_EQ(copy, "/Books/Series/volume 1 (2).epub");
  EXPECT_FALSE(policy::buildDestinationPath("/Books/../System", "book.epub", copy));
  EXPECT_FALSE(policy::buildDestinationPath("/Books//Series", "book.epub", copy));
  EXPECT_FALSE(policy::buildDestinationPath("/Books", "../book.epub", copy));
  EXPECT_FALSE(policy::buildKeepBothPath(path, 1, copy));
  ASSERT_TRUE(policy::buildTemporaryPath(path, copy));
  EXPECT_EQ(copy, "/Books/Series/volume 1.epub.nearby.tmp");
  ASSERT_TRUE(policy::buildResumePath(path, copy));
  EXPECT_EQ(copy, "/Books/Series/volume 1.epub.nearby.resume");
}

TEST(NearbyTransferPolicy, ParsesOneBoundedOfferAndClampsChunkNegotiation) {
  const auto payload = offer("Reader A", "A Tale.epub", 123456, 4096);
  policy::Offer decoded;
  EXPECT_EQ(policy::decodeOffer(payload.data(), payload.size(), decoded), policy::Result::OK);
  EXPECT_EQ(decoded.totalBytes, 123456u);
  EXPECT_EQ(decoded.chunkBytes, nearby::V2_CHUNK_BYTES);
  EXPECT_STREQ(decoded.deviceName, "Reader A");
  EXPECT_EQ(decoded.fileName, "A Tale.epub");

  const auto oldPeer = offer("X4", "story.cbz", 100, 224);
  EXPECT_EQ(policy::decodeOffer(oldPeer.data(), oldPeer.size(), decoded), policy::Result::OK);
  EXPECT_EQ(decoded.chunkBytes, nearby::COMPAT_CHUNK_BYTES);
  const auto resumable = offer("X4", "resume.epub", 100, static_cast<uint16_t>(nearby::V2_CHUNK_BYTES | 0x8000u));
  ASSERT_EQ(policy::decodeOffer(resumable.data(), resumable.size(), decoded), policy::Result::OK);
  EXPECT_EQ(decoded.chunkBytes, nearby::V2_CHUNK_BYTES);
  EXPECT_TRUE(decoded.resumeCapable);
}

TEST(NearbyTransferPolicy, RejectsUnsafeOrUnboundedOffersWithoutChangingOutput) {
  policy::Offer decoded;
  decoded.fileName = "previous.epub";
  auto payload = offer("Reader", "book.mobi", 100, 1024);
  EXPECT_EQ(policy::decodeOffer(payload.data(), payload.size(), decoded), policy::Result::INVALID_FILE_NAME);
  EXPECT_EQ(decoded.fileName, "previous.epub");

  payload = offer("Reader", "book.epub", 0x100000000ULL, 1024);
  EXPECT_EQ(policy::decodeOffer(payload.data(), payload.size(), decoded), policy::Result::INVALID_SIZE);
  payload = offer("Reader", "book.epub", 100, 0);
  EXPECT_EQ(policy::decodeOffer(payload.data(), payload.size(), decoded), policy::Result::INVALID_PAYLOAD);
  payload = offer("bad\nname", "book.epub", 100, 1024);
  EXPECT_EQ(policy::decodeOffer(payload.data(), payload.size(), decoded), policy::Result::INVALID_DEVICE_NAME);
  payload.push_back(0);
  EXPECT_EQ(policy::decodeOffer(payload.data(), payload.size(), decoded), policy::Result::INVALID_PAYLOAD);
}

TEST(NearbyTransferPolicy, SDKPacketsAndReliableSessionsRejectDuplicatesAndGaps) {
  std::array<uint8_t, nearby::MAX_PACKET_BYTES> packet{};
  size_t packetLength = 0;
  const uint8_t body[] = {1, 2, 3};
  ASSERT_TRUE(nearby::encodePacket(packet.data(), packet.size(), nearby::PacketType::Data, 7, 4, body, sizeof(body),
                                   packetLength));
  nearby::PacketView view;
  ASSERT_TRUE(nearby::decodePacket(packet.data(), packetLength, view));
  EXPECT_EQ(view.sessionId, 7u);
  EXPECT_EQ(view.sequence, 4u);
  EXPECT_EQ(view.payloadLength, sizeof(body));
  EXPECT_FALSE(nearby::decodePacket(packet.data(), packetLength - 1, view));

  nearby::ReliableTransferSession receiver;
  receiver.begin(nearby::ReliableTransferSession::Role::Receiver, 7, 500, nearby::V2_CHUNK_BYTES);
  EXPECT_TRUE(receiver.acceptReceivedChunk(0, 224));
  EXPECT_FALSE(receiver.acceptReceivedChunk(0, 224));
  EXPECT_FALSE(receiver.acceptReceivedChunk(2, 224));
  EXPECT_TRUE(receiver.acceptReceivedChunk(1, 276));
  EXPECT_EQ(receiver.transferredBytes(), 500u);

  nearby::ReliableTransferSession sender;
  sender.begin(nearby::ReliableTransferSession::Role::Sender, 8, 500, nearby::COMPAT_CHUNK_BYTES);
  nearby::ReliableTransferSession receiverForCrc;
  receiverForCrc.begin(nearby::ReliableTransferSession::Role::Receiver, 8, 500, nearby::COMPAT_CHUNK_BYTES);
  std::array<uint8_t, 500> content{};
  for (size_t i = 0; i < content.size(); ++i) content[i] = static_cast<uint8_t>(i * 17u);
  size_t offset = 0;
  for (uint32_t sequence = 0; offset < content.size(); ++sequence) {
    const size_t count = std::min<size_t>(nearby::COMPAT_CHUNK_BYTES, content.size() - offset);
    sender.includeBytes(content.data() + offset, count);
    ASSERT_TRUE(receiverForCrc.acceptReceivedChunk(sequence, count));
    receiverForCrc.includeBytes(content.data() + offset, count);
    EXPECT_FALSE(sender.acceptAcknowledgement(sequence + 2));
    ASSERT_TRUE(sender.acceptAcknowledgement(sequence + 1));
    sender.advanceSentBytes(count);
    offset += count;
  }
  EXPECT_EQ(sender.transferredBytes(), content.size());
  EXPECT_EQ(sender.crc32(), receiverForCrc.crc32());
}

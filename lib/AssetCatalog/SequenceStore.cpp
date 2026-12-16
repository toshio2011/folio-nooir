#include "SequenceStore.h"

#include <cstring>

namespace AssetCatalog {
namespace {
constexpr uint8_t kMagic[4] = {'N', 'C', 'Q', 1};
constexpr size_t kDigestOffset = 20;
constexpr size_t kCrcOffset = 52;

uint32_t crc32(const uint8_t* bytes, const size_t size) {
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < size; ++i) {
    crc ^= bytes[i];
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

uint32_t read32(const uint8_t* bytes) {
  return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
         (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

uint64_t read64(const uint8_t* bytes) {
  uint64_t result = 0;
  for (uint8_t i = 0; i < 8; ++i) result |= static_cast<uint64_t>(bytes[i]) << (i * 8);
  return result;
}

void write32(uint8_t* bytes, const uint32_t value) {
  for (uint8_t i = 0; i < 4; ++i) bytes[i] = static_cast<uint8_t>(value >> (i * 8));
}

void write64(uint8_t* bytes, const uint64_t value) {
  for (uint8_t i = 0; i < 8; ++i) bytes[i] = static_cast<uint8_t>(value >> (i * 8));
}

uint8_t channelByte(const Channel channel) { return channel == Channel::Stable ? 0 : 1; }
}  // namespace

bool SequenceStore::decode(const Channel channel, const uint8_t slot, const uint8_t bytes[SEQUENCE_RECORD_BYTES],
                           Record& record) {
  if (!bytes || slot > 1 || std::memcmp(bytes, kMagic, sizeof(kMagic)) != 0 || bytes[16] != channelByte(channel) ||
      bytes[17] || bytes[18] || bytes[19] || read32(bytes + kCrcOffset) != crc32(bytes, kCrcOffset))
    return false;
  record.sequence = read64(bytes + 4);
  record.generation = read32(bytes + 12);
  record.slot = slot;
  std::memcpy(record.signedDigest, bytes + kDigestOffset, SEQUENCE_DIGEST_BYTES);
  return record.sequence != 0 && record.generation != 0;
}

void SequenceStore::encode(const Channel channel, const uint64_t sequence, const uint32_t generation,
                           const uint8_t signedDigest[SEQUENCE_DIGEST_BYTES],
                           uint8_t bytes[SEQUENCE_RECORD_BYTES]) {
  std::memset(bytes, 0, SEQUENCE_RECORD_BYTES);
  std::memcpy(bytes, kMagic, sizeof(kMagic));
  write64(bytes + 4, sequence);
  write32(bytes + 12, generation);
  bytes[16] = channelByte(channel);
  std::memcpy(bytes + kDigestOffset, signedDigest, SEQUENCE_DIGEST_BYTES);
  write32(bytes + kCrcOffset, crc32(bytes, kCrcOffset));
}

SequenceStatus SequenceStore::load(const Channel channel, SequenceSnapshot& snapshot) const {
  Record records[2]{};
  bool found[2] = {false, false};
  for (uint8_t slot = 0; slot < 2; ++slot) {
    uint8_t bytes[SEQUENCE_RECORD_BYTES]{};
    const SequenceRead result = backend_.read(channel, slot, bytes);
    if (result == SequenceRead::Error) return SequenceStatus::IoError;
    if (result == SequenceRead::Missing) continue;
    if (!decode(channel, slot, bytes, records[slot])) return SequenceStatus::Corrupt;
    found[slot] = true;
  }
  if (!found[0] && !found[1]) {
    snapshot = {};
    return SequenceStatus::Empty;
  }
  if (found[0] && found[1] && records[0].generation == records[1].generation) {
    if (records[0].sequence != records[1].sequence ||
        std::memcmp(records[0].signedDigest, records[1].signedDigest, SEQUENCE_DIGEST_BYTES) != 0)
      return SequenceStatus::Corrupt;
    snapshot.sequence = records[0].sequence;
    std::memcpy(snapshot.signedDigest, records[0].signedDigest, SEQUENCE_DIGEST_BYTES);
    return SequenceStatus::Ok;
  }
  const Record& current = !found[0] ? records[1] : !found[1] ? records[0]
                                                              : records[records[0].generation > records[1].generation ? 0 : 1];
  snapshot.sequence = current.sequence;
  std::memcpy(snapshot.signedDigest, current.signedDigest, SEQUENCE_DIGEST_BYTES);
  return SequenceStatus::Ok;
}

SequenceStatus SequenceStore::load(const Channel channel, uint64_t& sequence) const {
  SequenceSnapshot snapshot{};
  const SequenceStatus result = load(channel, snapshot);
  sequence = snapshot.sequence;
  return result;
}

SequenceStatus SequenceStore::commit(const Channel channel, const uint64_t sequence,
                                     const uint8_t signedDigest[SEQUENCE_DIGEST_BYTES]) {
  if (!signedDigest) return SequenceStatus::IoError;
  SequenceSnapshot currentSnapshot{};
  const SequenceStatus currentStatus = load(channel, currentSnapshot);
  if (currentStatus != SequenceStatus::Empty && currentStatus != SequenceStatus::Ok) return currentStatus;
  if (!sequence || sequence < currentSnapshot.sequence) return SequenceStatus::Rollback;
  if (sequence == currentSnapshot.sequence) {
    return currentStatus == SequenceStatus::Ok &&
                   std::memcmp(signedDigest, currentSnapshot.signedDigest, SEQUENCE_DIGEST_BYTES) == 0
               ? SequenceStatus::Ok
               : SequenceStatus::Rollback;
  }

  uint32_t currentGeneration = 0;
  uint8_t currentSlot = 1;
  if (currentStatus == SequenceStatus::Ok) {
    uint8_t raw[2][SEQUENCE_RECORD_BYTES]{};
    Record records[2]{};
    bool found[2] = {false, false};
    for (uint8_t slot = 0; slot < 2; ++slot) {
      const auto readResult = backend_.read(channel, slot, raw[slot]);
      if (readResult == SequenceRead::Error) return SequenceStatus::IoError;
      if (readResult == SequenceRead::Found) {
        if (!decode(channel, slot, raw[slot], records[slot])) return SequenceStatus::Corrupt;
        found[slot] = true;
      }
    }
    if (found[0] && found[1] && records[0].generation == records[1].generation &&
        (records[0].sequence != records[1].sequence ||
         std::memcmp(records[0].signedDigest, records[1].signedDigest, SEQUENCE_DIGEST_BYTES) != 0))
      return SequenceStatus::Corrupt;
    const uint8_t active = !found[0] ? 1 : !found[1] ? 0 :
                            records[0].generation > records[1].generation ? 0 : 1;
    currentGeneration = records[active].generation;
    currentSlot = active;
  }
  if (currentGeneration == UINT32_MAX) return SequenceStatus::IoError;
  const uint32_t nextGeneration = currentGeneration + 1;
  const uint8_t targetSlot = currentStatus == SequenceStatus::Empty ? 0 : static_cast<uint8_t>(currentSlot ^ 1u);
  uint8_t bytes[SEQUENCE_RECORD_BYTES];
  encode(channel, sequence, nextGeneration, signedDigest, bytes);
  if (!backend_.write(channel, targetSlot, bytes)) return SequenceStatus::IoError;

  uint8_t check[SEQUENCE_RECORD_BYTES]{};
  Record verified{};
  if (backend_.read(channel, targetSlot, check) != SequenceRead::Found ||
      !decode(channel, targetSlot, check, verified) || verified.sequence != sequence ||
      verified.generation != nextGeneration ||
      std::memcmp(verified.signedDigest, signedDigest, SEQUENCE_DIGEST_BYTES) != 0)
    return SequenceStatus::IoError;
  return SequenceStatus::Ok;
}

}  // namespace AssetCatalog

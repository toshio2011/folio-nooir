#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>

#include "SequenceStore.h"

namespace {
using namespace AssetCatalog;

class MemorySequenceBackend final : public SequenceBackend {
 public:
  SequenceRead read(Channel channel, uint8_t slot, uint8_t output[SEQUENCE_RECORD_BYTES]) override {
    auto& record = records[index(channel)][slot];
    if (!record.present) return SequenceRead::Missing;
    std::copy(record.bytes.begin(), record.bytes.end(), output);
    return SequenceRead::Found;
  }

  bool write(Channel channel, uint8_t slot, const uint8_t input[SEQUENCE_RECORD_BYTES]) override {
    if (failWrites) return false;
    auto& record = records[index(channel)][slot];
    std::copy(input, input + SEQUENCE_RECORD_BYTES, record.bytes.begin());
    record.present = true;
    return true;
  }

  void corrupt(Channel channel, uint8_t slot) { records[index(channel)][slot].bytes[5] ^= 0x40; }
  bool failWrites = false;

 private:
  struct Cell {
    std::array<uint8_t, SEQUENCE_RECORD_BYTES> bytes{};
    bool present = false;
  };
  static size_t index(Channel channel) { return channel == Channel::Stable ? 0 : 1; }
  std::array<std::array<Cell, 2>, 2> records{};
};
std::array<uint8_t, SEQUENCE_DIGEST_BYTES> testDigest(const uint8_t value) {
  std::array<uint8_t, SEQUENCE_DIGEST_BYTES> digest{};
  digest.fill(value);
  return digest;
}

TEST(AssetCatalogSequenceStore, PersistsMonotonicSequencesAcrossStoreInstancesAndChannels) {
  MemorySequenceBackend backend;
  SequenceStore first(backend);
  const auto catalogA = testDigest(0x11);
  const auto catalogB = testDigest(0x22);
  uint64_t sequence = 99;
  EXPECT_EQ(first.load(Channel::Stable, sequence), SequenceStatus::Empty);
  EXPECT_EQ(sequence, 0u);
  EXPECT_EQ(first.commit(Channel::Stable, 12, catalogA.data()), SequenceStatus::Ok);
  EXPECT_EQ(first.commit(Channel::Stable, 12, catalogA.data()), SequenceStatus::Ok);
  EXPECT_EQ(first.commit(Channel::Stable, 12, catalogB.data()), SequenceStatus::Rollback);
  EXPECT_EQ(first.commit(Channel::Stable, 11, catalogA.data()), SequenceStatus::Rollback);
  EXPECT_EQ(first.commit(Channel::Rc, 4, catalogB.data()), SequenceStatus::Ok);

  SequenceStore afterRestart(backend);
  EXPECT_EQ(afterRestart.load(Channel::Stable, sequence), SequenceStatus::Ok);
  EXPECT_EQ(sequence, 12u);
  EXPECT_EQ(afterRestart.load(Channel::Rc, sequence), SequenceStatus::Ok);
  EXPECT_EQ(sequence, 4u);
  EXPECT_EQ(afterRestart.commit(Channel::Stable, 13, catalogB.data()), SequenceStatus::Ok);
  EXPECT_EQ(afterRestart.load(Channel::Stable, sequence), SequenceStatus::Ok);
  EXPECT_EQ(sequence, 13u);
}

TEST(AssetCatalogSequenceStore, FailedWriteKeepsPreviousDurableValueAndCorruptionFailsClosed) {
  MemorySequenceBackend backend;
  SequenceStore store(backend);
  const auto catalogA = testDigest(0x11);
  const auto catalogB = testDigest(0x22);
  ASSERT_EQ(store.commit(Channel::Stable, 7, catalogA.data()), SequenceStatus::Ok);
  backend.failWrites = true;
  EXPECT_EQ(store.commit(Channel::Stable, 8, catalogB.data()), SequenceStatus::IoError);
  uint64_t sequence = 0;
  EXPECT_EQ(store.load(Channel::Stable, sequence), SequenceStatus::Ok);
  EXPECT_EQ(sequence, 7u);

  backend.failWrites = false;
  ASSERT_EQ(store.commit(Channel::Stable, 8, catalogB.data()), SequenceStatus::Ok);
  backend.corrupt(Channel::Stable, 1);
  EXPECT_EQ(store.load(Channel::Stable, sequence), SequenceStatus::Corrupt);
}
}  // namespace

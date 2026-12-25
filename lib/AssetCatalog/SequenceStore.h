#pragma once

#include <cstddef>
#include <cstdint>

#include "AssetCatalog.h"

namespace AssetCatalog {

constexpr size_t SEQUENCE_DIGEST_BYTES = 32;
constexpr size_t SEQUENCE_RECORD_BYTES = 56;

enum class SequenceRead : uint8_t { Found, Missing, Error };

// Backend operations must be atomic for one fixed-size record. The ESP32
// implementation uses one NVS blob write per slot; tests use a fault-injected
// memory backend.
class SequenceBackend {
 public:
  virtual ~SequenceBackend() = default;
  virtual SequenceRead read(Channel channel, uint8_t slot, uint8_t output[SEQUENCE_RECORD_BYTES]) = 0;
  virtual bool write(Channel channel, uint8_t slot, const uint8_t input[SEQUENCE_RECORD_BYTES]) = 0;
};

enum class SequenceStatus : uint8_t { Empty, Ok, Corrupt, IoError, Rollback, InstallFailed };
struct SequenceSnapshot {
  uint64_t sequence = 0;
  uint8_t signedDigest[SEQUENCE_DIGEST_BYTES]{};
};

// Two-slot, CRC checked monotonic ledger. Call commit() only after the
// category-specific resource transaction has durably published and validated.
class SequenceStore {
 public:
  explicit SequenceStore(SequenceBackend& backend) : backend_(backend) {}

  SequenceStatus load(Channel channel, SequenceSnapshot& snapshot) const;
  SequenceStatus load(Channel channel, uint64_t& sequence) const;
  SequenceStatus commit(Channel channel, uint64_t sequence, const uint8_t signedDigest[SEQUENCE_DIGEST_BYTES]);

 private:
  struct Record {
    uint64_t sequence = 0;
    uint32_t generation = 0;
    uint8_t slot = 0;
    uint8_t signedDigest[SEQUENCE_DIGEST_BYTES]{};
  };

  SequenceBackend& backend_;
  static bool decode(Channel channel, uint8_t slot, const uint8_t bytes[SEQUENCE_RECORD_BYTES], Record& record);
  static void encode(Channel channel, uint64_t sequence, uint32_t generation,
                     const uint8_t signedDigest[SEQUENCE_DIGEST_BYTES], uint8_t bytes[SEQUENCE_RECORD_BYTES]);
};

// Firmware backend. On non-ESP32 simulator/host builds it fails closed; host
// tests inject an in-memory backend instead.
class PreferencesSequenceBackend final : public SequenceBackend {
 public:
  enum class Scope : uint8_t { Resources, Plugins, Languages, Hyphenation, BitmapFonts, NativeFonts, Dictionaries };
  explicit PreferencesSequenceBackend(Scope scope = Scope::Resources) : scope_(scope) {}
  SequenceRead read(Channel channel, uint8_t slot, uint8_t output[SEQUENCE_RECORD_BYTES]) override;
  bool write(Channel channel, uint8_t slot, const uint8_t input[SEQUENCE_RECORD_BYTES]) override;

 private:
  [[maybe_unused]] Scope scope_;
};

}  // namespace AssetCatalog

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace NearbyResumePolicy {
constexpr size_t MAX_FILE_NAME_BYTES = 180;
constexpr size_t MAX_CHECKPOINT_BYTES = 4 + 1 + 8 + 8 + 4 + 4 + 2 + 1 + MAX_FILE_NAME_BYTES + 4;
constexpr size_t ACCEPT_BYTES = 14;

struct Checkpoint {
  uint64_t totalBytes = 0;
  uint64_t committedBytes = 0;
  uint32_t fullCrc = 0;
  uint32_t prefixCrc = 0;
  uint16_t chunkBytes = 0;
  std::string fileName;
};

bool encodeCheckpoint(const Checkpoint& checkpoint, uint8_t* output, size_t capacity, size_t& outputLength);
bool decodeCheckpoint(const uint8_t* input, size_t inputLength, Checkpoint& output);
bool canResume(const Checkpoint& checkpoint, std::string_view fileName, uint64_t totalBytes, uint32_t fullCrc,
               uint16_t chunkBytes, uint64_t temporaryFileBytes);
bool validOffset(uint64_t totalBytes, uint64_t offsetBytes, uint16_t chunkBytes);

void encodeAccept(uint8_t* output, uint16_t chunkBytes, uint64_t offsetBytes, uint32_t prefixCrc);
bool decodeAccept(const uint8_t* input, size_t inputLength, uint16_t& chunkBytes, uint64_t& offsetBytes,
                  uint32_t& prefixCrc);
}  // namespace NearbyResumePolicy

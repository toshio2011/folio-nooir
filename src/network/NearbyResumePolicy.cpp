#include "NearbyResumePolicy.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace NearbyResumePolicy {
namespace {
constexpr uint8_t MAGIC[] = {'N', 'R', 'S', 'M'};
constexpr uint8_t VERSION = 1;
constexpr uint16_t MIN_CHUNK_BYTES = 224;
constexpr uint16_t MAX_CHUNK_BYTES = 1024;
constexpr size_t FIXED_BYTES = 4 + 1 + 8 + 8 + 4 + 4 + 2 + 1 + 4;

void writeU16(uint8_t* output, const uint16_t value) {
  output[0] = static_cast<uint8_t>(value);
  output[1] = static_cast<uint8_t>(value >> 8);
}

void writeU32(uint8_t* output, const uint32_t value) {
  for (uint8_t i = 0; i < 4; ++i) output[i] = static_cast<uint8_t>(value >> (i * 8));
}

void writeU64(uint8_t* output, const uint64_t value) {
  for (uint8_t i = 0; i < 8; ++i) output[i] = static_cast<uint8_t>(value >> (i * 8));
}

uint16_t readU16(const uint8_t* input) { return static_cast<uint16_t>(input[0]) | (static_cast<uint16_t>(input[1]) << 8); }

uint32_t readU32(const uint8_t* input) {
  return static_cast<uint32_t>(input[0]) | (static_cast<uint32_t>(input[1]) << 8) |
         (static_cast<uint32_t>(input[2]) << 16) | (static_cast<uint32_t>(input[3]) << 24);
}

uint64_t readU64(const uint8_t* input) {
  uint64_t value = 0;
  for (uint8_t i = 0; i < 8; ++i) value |= static_cast<uint64_t>(input[i]) << (i * 8);
  return value;
}

uint32_t crc32(const uint8_t* data, const size_t length) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return crc ^ 0xFFFFFFFFu;
}
}  // namespace

bool validOffset(const uint64_t totalBytes, const uint64_t offsetBytes, const uint16_t chunkBytes) {
  if (!totalBytes || totalBytes > UINT32_MAX || offsetBytes > totalBytes || chunkBytes < MIN_CHUNK_BYTES ||
      chunkBytes > MAX_CHUNK_BYTES)
    return false;
  return offsetBytes == totalBytes || offsetBytes % chunkBytes == 0;
}

bool encodeCheckpoint(const Checkpoint& checkpoint, uint8_t* output, const size_t capacity, size_t& outputLength) {
  outputLength = 0;
  if (!output || checkpoint.fileName.empty() || checkpoint.fileName.size() > MAX_FILE_NAME_BYTES ||
      !validOffset(checkpoint.totalBytes, checkpoint.committedBytes, checkpoint.chunkBytes) ||
      (checkpoint.committedBytes == 0 && checkpoint.prefixCrc != 0))
    return false;
  const size_t length = FIXED_BYTES + checkpoint.fileName.size();
  if (capacity < length) return false;
  memcpy(output, MAGIC, sizeof(MAGIC));
  output[4] = VERSION;
  writeU64(output + 5, checkpoint.totalBytes);
  writeU64(output + 13, checkpoint.committedBytes);
  writeU32(output + 21, checkpoint.fullCrc);
  writeU32(output + 25, checkpoint.prefixCrc);
  writeU16(output + 29, checkpoint.chunkBytes);
  output[31] = static_cast<uint8_t>(checkpoint.fileName.size());
  memcpy(output + 32, checkpoint.fileName.data(), checkpoint.fileName.size());
  writeU32(output + length - 4, crc32(output, length - 4));
  outputLength = length;
  return true;
}

bool decodeCheckpoint(const uint8_t* input, const size_t inputLength, Checkpoint& output) {
  if (!input || inputLength < FIXED_BYTES || inputLength > MAX_CHECKPOINT_BYTES ||
      memcmp(input, MAGIC, sizeof(MAGIC)) != 0 || input[4] != VERSION)
    return false;
  const size_t nameLength = input[31];
  if (!nameLength || nameLength > MAX_FILE_NAME_BYTES || inputLength != FIXED_BYTES + nameLength ||
      readU32(input + inputLength - 4) != crc32(input, inputLength - 4))
    return false;
  Checkpoint decoded;
  decoded.totalBytes = readU64(input + 5);
  decoded.committedBytes = readU64(input + 13);
  decoded.fullCrc = readU32(input + 21);
  decoded.prefixCrc = readU32(input + 25);
  decoded.chunkBytes = readU16(input + 29);
  decoded.fileName.assign(reinterpret_cast<const char*>(input + 32), nameLength);
  if (!validOffset(decoded.totalBytes, decoded.committedBytes, decoded.chunkBytes) ||
      (decoded.committedBytes == 0 && decoded.prefixCrc != 0))
    return false;
  output = std::move(decoded);
  return true;
}

bool canResume(const Checkpoint& checkpoint, const std::string_view fileName, const uint64_t totalBytes,
               const uint32_t fullCrc, const uint16_t chunkBytes, const uint64_t temporaryFileBytes) {
  return checkpoint.fileName == fileName && checkpoint.totalBytes == totalBytes && checkpoint.fullCrc == fullCrc &&
         checkpoint.chunkBytes == chunkBytes && checkpoint.committedBytes == temporaryFileBytes &&
         validOffset(totalBytes, checkpoint.committedBytes, chunkBytes);
}

void encodeAccept(uint8_t* output, const uint16_t chunkBytes, const uint64_t offsetBytes, const uint32_t prefixCrc) {
  writeU16(output, chunkBytes);
  writeU64(output + 2, offsetBytes);
  writeU32(output + 10, prefixCrc);
}

bool decodeAccept(const uint8_t* input, const size_t inputLength, uint16_t& chunkBytes, uint64_t& offsetBytes,
                  uint32_t& prefixCrc) {
  if (!input || inputLength != ACCEPT_BYTES) return false;
  const uint16_t parsedChunk = readU16(input);
  const uint64_t parsedOffset = readU64(input + 2);
  const uint32_t parsedCrc = readU32(input + 10);
  if (parsedChunk < MIN_CHUNK_BYTES || parsedChunk > MAX_CHUNK_BYTES) return false;
  chunkBytes = parsedChunk;
  offsetBytes = parsedOffset;
  prefixCrc = parsedCrc;
  return true;
}
}  // namespace NearbyResumePolicy

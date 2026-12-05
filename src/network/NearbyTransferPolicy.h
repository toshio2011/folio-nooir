#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace NearbyTransferPolicy {
constexpr size_t MAX_DEVICE_NAME_BYTES = 64;
constexpr size_t MAX_FILE_NAME_BYTES = 180;
constexpr size_t MAX_PATH_BYTES = 255;
constexpr uint64_t MAX_TRANSFER_BYTES = UINT32_MAX;

struct Offer {
  uint64_t totalBytes = 0;
  uint16_t chunkBytes = 0;
  bool resumeCapable = false;
  char deviceName[MAX_DEVICE_NAME_BYTES + 1]{};
  std::string fileName;
};

enum class Result : uint8_t { OK, INVALID_PAYLOAD, INVALID_DEVICE_NAME, INVALID_FILE_NAME, INVALID_SIZE };

bool supportedBookName(std::string_view name);
bool safeFileName(std::string_view name);
bool safeFolderPath(std::string_view path);
bool buildDestinationPath(std::string_view folder, std::string_view name, std::string& output);
bool buildKeepBothPath(std::string_view path, uint16_t copyNumber, std::string& output);
bool buildTemporaryPath(std::string_view path, std::string& output);
bool buildResumePath(std::string_view path, std::string& output);
Result decodeOffer(const uint8_t* payload, size_t payloadLength, Offer& output);
}  // namespace NearbyTransferPolicy

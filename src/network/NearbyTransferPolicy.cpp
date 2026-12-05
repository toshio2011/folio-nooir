#include "NearbyTransferPolicy.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <utility>

namespace NearbyTransferPolicy {
namespace {
bool hasControlByte(const std::string_view value) {
  for (const unsigned char ch : value)
    if (ch < 0x20 || ch == 0x7f) return true;
  return false;
}

bool hasFatForbiddenByte(const std::string_view value) {
  return value.find_first_of("\\:*?\"<>|") != std::string_view::npos;
}

std::string_view extensionOf(const std::string_view name) {
  const size_t dot = name.find_last_of('.');
  if (dot == std::string_view::npos || dot == 0) return {};
  return name.substr(dot);
}

bool validPathComponents(const std::string_view path) {
  if (path.empty() || path.front() != '/' || path.size() > MAX_PATH_BYTES || hasControlByte(path) ||
      hasFatForbiddenByte(path))
    return false;
  if (path == "/") return true;
  size_t start = 1;
  while (start < path.size()) {
    const size_t end = path.find('/', start);
    const size_t length = (end == std::string_view::npos ? path.size() : end) - start;
    if (length == 0 || path.substr(start, length) == "." || path.substr(start, length) == "..") return false;
    if (end == std::string_view::npos) break;
    start = end + 1;
  }
  return path.back() != '/';
}
}  // namespace

bool supportedBookName(const std::string_view name) {
  std::string_view extension = extensionOf(name);
  if (extension.empty()) return false;
  char lower[6]{};
  if (extension.size() >= sizeof(lower)) return false;
  for (size_t i = 0; i < extension.size(); ++i)
    lower[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(extension[i])));
  const std::string_view normalized(lower, extension.size());
  return normalized == ".epub" || normalized == ".txt" || normalized == ".xtc" || normalized == ".xtch" ||
         normalized == ".cbz";
}

bool safeFileName(const std::string_view name) {
  if (name.empty() || name.size() > MAX_FILE_NAME_BYTES || name == "." || name == ".." || name.front() == '.' ||
      name.back() == '.' || name.back() == ' ' || hasControlByte(name) || name.find('/') != std::string_view::npos ||
      hasFatForbiddenByte(name))
    return false;
  return supportedBookName(name);
}

bool safeFolderPath(const std::string_view path) {
  if (path == "/") return true;
  return validPathComponents(path);
}

bool buildDestinationPath(const std::string_view folder, const std::string_view name, std::string& output) {
  if (!safeFolderPath(folder) || !safeFileName(name)) return false;
  const size_t separator = folder == "/" ? 0 : 1;
  if (folder.size() + separator + name.size() > MAX_PATH_BYTES) return false;
  std::string candidate(folder);
  if (folder != "/") candidate.push_back('/');
  candidate.append(name.data(), name.size());
  output.swap(candidate);
  return true;
}

bool buildKeepBothPath(const std::string_view path, const uint16_t copyNumber, std::string& output) {
  if (copyNumber < 2 || !validPathComponents(path)) return false;
  const size_t slash = path.find_last_of('/');
  const size_t nameStart = slash == std::string_view::npos ? 0 : slash + 1;
  const std::string_view name = path.substr(nameStart);
  if (!safeFileName(name)) return false;
  const std::string_view extension = extensionOf(name);
  const std::string_view stem = name.substr(0, name.size() - extension.size());
  char suffix[10];
  const int suffixLength = snprintf(suffix, sizeof(suffix), " (%u)", static_cast<unsigned>(copyNumber));
  if (suffixLength <= 0 || static_cast<size_t>(suffixLength) >= sizeof(suffix) ||
      path.size() + static_cast<size_t>(suffixLength) > MAX_PATH_BYTES)
    return false;
  std::string candidate(path.substr(0, nameStart));
  candidate.append(stem.data(), stem.size());
  candidate.append(suffix, static_cast<size_t>(suffixLength));
  candidate.append(extension.data(), extension.size());
  output.swap(candidate);
  return true;
}

bool buildTemporaryPath(const std::string_view path, std::string& output) {
  constexpr std::string_view suffix = ".nearby.tmp";
  if (!validPathComponents(path) || !safeFileName(path.substr(path.find_last_of('/') + 1)) ||
      path.size() + suffix.size() > MAX_PATH_BYTES)
    return false;
  std::string candidate(path);
  candidate.append(suffix.data(), suffix.size());
  output.swap(candidate);
  return true;
}

bool buildResumePath(const std::string_view path, std::string& output) {
  constexpr std::string_view suffix = ".nearby.resume";
  if (!validPathComponents(path) || !safeFileName(path.substr(path.find_last_of('/') + 1)) ||
      path.size() + suffix.size() > MAX_PATH_BYTES)
    return false;
  std::string candidate(path);
  candidate.append(suffix.data(), suffix.size());
  output.swap(candidate);
  return true;
}

Result decodeOffer(const uint8_t* payload, const size_t payloadLength, Offer& output) {
  constexpr size_t HEADER_BYTES = 12;
  constexpr uint16_t MIN_CHUNK_BYTES = 224;
  constexpr uint16_t MAX_CHUNK_BYTES = 1024;
  if (!payload || payloadLength < HEADER_BYTES + 2) return Result::INVALID_PAYLOAD;
  const uint8_t senderLength = payload[10];
  const uint8_t nameLength = payload[11];
  if (!senderLength || senderLength > MAX_DEVICE_NAME_BYTES || !nameLength || nameLength > MAX_FILE_NAME_BYTES ||
      payloadLength != HEADER_BYTES + senderLength + nameLength)
    return Result::INVALID_PAYLOAD;

  const std::string_view sender(reinterpret_cast<const char*>(payload + HEADER_BYTES), senderLength);
  if (hasControlByte(sender)) return Result::INVALID_DEVICE_NAME;
  const std::string_view name(reinterpret_cast<const char*>(payload + HEADER_BYTES + senderLength), nameLength);
  if (!safeFileName(name)) return Result::INVALID_FILE_NAME;

  const uint64_t totalBytes = static_cast<uint64_t>(payload[0]) | (static_cast<uint64_t>(payload[1]) << 8) |
                              (static_cast<uint64_t>(payload[2]) << 16) | (static_cast<uint64_t>(payload[3]) << 24) |
                              (static_cast<uint64_t>(payload[4]) << 32) | (static_cast<uint64_t>(payload[5]) << 40) |
                              (static_cast<uint64_t>(payload[6]) << 48) | (static_cast<uint64_t>(payload[7]) << 56);
  if (!totalBytes || totalBytes > MAX_TRANSFER_BYTES) return Result::INVALID_SIZE;
  const uint16_t requestedRaw = static_cast<uint16_t>(payload[8]) | (static_cast<uint16_t>(payload[9]) << 8);
  const bool resumeCapable = (requestedRaw & 0x8000u) != 0;
  const uint16_t requestedChunk = requestedRaw & 0x7FFFu;
  if (!requestedChunk) return Result::INVALID_PAYLOAD;

  Offer parsed;
  parsed.totalBytes = totalBytes;
  parsed.chunkBytes = std::clamp<uint16_t>(requestedChunk, MIN_CHUNK_BYTES, MAX_CHUNK_BYTES);
  parsed.resumeCapable = resumeCapable;
  memcpy(parsed.deviceName, sender.data(), sender.size());
  parsed.deviceName[sender.size()] = '\0';
  parsed.fileName.assign(name.data(), name.size());
  output = std::move(parsed);
  return Result::OK;
}
}  // namespace NearbyTransferPolicy

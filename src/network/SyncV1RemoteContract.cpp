#include "SyncV1RemoteContract.h"

#include <ArduinoJson.h>

#include <cstring>

namespace SyncV1RemoteContract {
namespace {
bool exactKeys(JsonObjectConst object, const char* const* expected, const size_t count) {
  if (object.size() != count) return false;
  for (size_t i = 0; i < count; ++i)
    if (object[expected[i]].isUnbound()) return false;
  return true;
}

bool token(const char* value, const size_t minimum, const size_t maximum, const char* extra) {
  if (!value) return false;
  const std::string_view text(value);
  if (text.size() < minimum || text.size() > maximum) return false;
  for (const char c : text) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (extra && std::strchr(extra, c)))
      continue;
    return false;
  }
  return true;
}

bool copyBounded(char* output, const size_t capacity, const char* value, const size_t minimum, const size_t maximum) {
  if (!value) return false;
  const size_t length = std::strlen(value);
  if (length < minimum || length > maximum || length >= capacity) return false;
  std::memcpy(output, value, length + 1);
  return true;
}

bool digest(const char* value) {
  if (!value || std::strlen(value) != 64) return false;
  for (size_t i = 0; i < 64; ++i)
    if (!((value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f'))) return false;
  return true;
}

bool parseGrant(JsonObjectConst object, const uint64_t nowMs, const std::string_view expectedDeviceId,
                const bool mayReadFiles, const bool mayWriteFiles, FileGrant& output) {
  constexpr const char* keys[] = {"grantId",  "deviceId",  "fileId",    "operation", "path",
                                  "filename", "overwrite", "expiresAt", "bytes",     "sha256"};
  if (!exactKeys(object, keys, sizeof(keys) / sizeof(keys[0]))) return false;

  FileGrant candidate{};
  const char* operation = object["operation"].as<const char*>();
  const char* folder = object["path"].as<const char*>();
  const char* fileName = object["filename"].as<const char*>();
  const char* sha256 = object["sha256"].as<const char*>();
  const char* bytesText = object["bytes"].as<const char*>();
  const char* grantId = object["grantId"].as<const char*>();
  const char* deviceId = object["deviceId"].as<const char*>();
  if (!grantId || !validGrantId(grantId) ||
      !copyBounded(candidate.grantId, sizeof(candidate.grantId), grantId, 32, 32) || !deviceId ||
      !token(deviceId, 1, 32, "._:-") || std::string_view(deviceId) != expectedDeviceId ||
      !copyBounded(candidate.deviceId, sizeof(candidate.deviceId), deviceId, 1, 32) ||
      !token(object["fileId"].as<const char*>(), 1, 64, "_-") ||
      !copyBounded(candidate.fileId, sizeof(candidate.fileId), object["fileId"].as<const char*>(), 1, 64) || !folder ||
      !NearbyTransferPolicy::safeFolderPath(folder) ||
      !copyBounded(candidate.folder, sizeof(candidate.folder), folder, 1, NearbyTransferPolicy::MAX_PATH_BYTES) ||
      !fileName || !NearbyTransferPolicy::supportedBookName(fileName) ||
      !copyBounded(candidate.fileName, sizeof(candidate.fileName), fileName, 1,
                   NearbyTransferPolicy::MAX_FILE_NAME_BYTES) ||
      !object["overwrite"].is<bool>() || !object["expiresAt"].is<uint64_t>() || !bytesText)
    return false;

  if (std::strcmp(operation ? operation : "", "download_to_device") == 0) {
    if (!mayReadFiles) return false;
    candidate.operation = FileOperation::DownloadToDevice;
  } else if (std::strcmp(operation ? operation : "", "upload_from_device") == 0) {
    if (!mayWriteFiles) return false;
    candidate.operation = FileOperation::UploadFromDevice;
  } else {
    return false;
  }

  if (bytesText[0] == '\0' || (bytesText[0] == '0' && bytesText[1] != '\0')) return false;
  uint64_t bytes = 0;
  for (const char c : std::string_view(bytesText)) {
    if (c < '0' || c > '9') return false;
    const uint8_t digitValue = static_cast<uint8_t>(c - '0');
    if (bytes > (UINT64_MAX - digitValue) / 10) return false;
    bytes = bytes * 10 + digitValue;
  }
  const uint64_t expiresAt = object["expiresAt"].as<uint64_t>();
  if (!nowMs || expiresAt <= nowMs || expiresAt - nowMs > kMaxGrantLifetimeMs) return false;
  if (bytes > NearbyTransferPolicy::MAX_TRANSFER_BYTES) return false;
  candidate.overwrite = object["overwrite"].as<bool>();
  candidate.expiresAtMs = expiresAt;
  candidate.bytes = bytes;
  if (sha256 && *sha256) {
    if (!digest(sha256)) return false;
    std::memcpy(candidate.sha256, sha256, sizeof(candidate.sha256));
    candidate.hasDigest = true;
  }
  if (candidate.operation == FileOperation::DownloadToDevice && (!candidate.bytes || !candidate.hasDigest))
    return false;
  if (candidate.operation == FileOperation::UploadFromDevice && (candidate.hasDigest || candidate.bytes != 0))
    return false;
  output = candidate;
  return true;
}
}  // namespace

bool validGrantId(const std::string_view value) {
  if (value.size() != 32) return false;
  for (const char c : value)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

bool validFileGrantResult(const std::string_view value) { return value == "completed" || value == "rejected"; }

bool validGrantAcknowledgement(const std::string_view json, const std::string_view grantId) {
  if (json.empty() || json.size() > 1024 || !validGrantId(grantId)) return false;
  JsonDocument document;
  if (deserializeJson(document, json.data(), json.size(), DeserializationOption::NestingLimit(2))) return false;
  const auto root = document.as<JsonObjectConst>();
  constexpr const char* keys[] = {"schema", "grantId", "state"};
  return root && exactKeys(root, keys, sizeof(keys) / sizeof(keys[0])) && root["schema"] == "nooir.file-grant-ack.v1" &&
         root["grantId"] == grantId && root["state"] == "acknowledged";
}

bool parseFileGrantQueue(const std::string_view json, const uint64_t nowMs, const std::string_view deviceId,
                         const bool mayReadFiles, const bool mayWriteFiles,
                         std::array<FileGrant, kMaxPendingFileGrants>& grants, size_t& count) {
  count = 0;
  grants = {};
  if (json.empty() || json.size() > 8192 || deviceId.empty() || deviceId.size() > 32 ||
      (!mayReadFiles && !mayWriteFiles))
    return false;
  JsonDocument document;
  if (deserializeJson(document, json.data(), json.size(), DeserializationOption::NestingLimit(4))) return false;
  const auto root = document.as<JsonObjectConst>();
  constexpr const char* keys[] = {"schema", "grants"};
  if (!root || !exactKeys(root, keys, sizeof(keys) / sizeof(keys[0])) || root["schema"] != "nooir.file-grants.v1")
    return false;
  const auto items = root["grants"].as<JsonArrayConst>();
  if (items.isNull() || items.size() > grants.size()) return false;
  for (const auto item : items) {
    FileGrant candidate{};
    if (!item.is<JsonObjectConst>() ||
        !parseGrant(item.as<JsonObjectConst>(), nowMs, deviceId, mayReadFiles, mayWriteFiles, candidate)) {
      count = 0;
      grants = {};
      return false;
    }
    for (size_t i = 0; i < count; ++i) {
      if (std::strcmp(grants[i].grantId, candidate.grantId) == 0 ||
          std::strcmp(grants[i].fileId, candidate.fileId) == 0) {
        count = 0;
        grants = {};
        return false;
      }
    }
    grants[count++] = candidate;
  }
  return true;
}
}  // namespace SyncV1RemoteContract

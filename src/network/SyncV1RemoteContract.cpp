#include "SyncV1RemoteContract.h"

#include <ArduinoJson.h>
#include <PluginHubOffline.h>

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

bool parsePluginAction(JsonObjectConst object, const uint64_t nowMs, const std::string_view expectedDeviceId,
                       PluginAction& output) {
  constexpr const char* keys[] = {"actionId",      "requestId", "deviceId", "pluginId", "version",
                                  "catalogSha256", "action",    "state",    "expiresAt"};
  if (!exactKeys(object, keys, sizeof(keys) / sizeof(keys[0]))) return false;
  PluginAction candidate{};
  const char* actionId = object["actionId"].as<const char*>();
  const char* requestId = object["requestId"].as<const char*>();
  const char* deviceId = object["deviceId"].as<const char*>();
  const char* pluginId = object["pluginId"].as<const char*>();
  const char* version = object["version"].as<const char*>();
  const char* catalogSha256 = object["catalogSha256"].as<const char*>();
  const char* action = object["action"].as<const char*>();
  const auto expiresAt = object["expiresAt"].as<uint64_t>();
  if (!validGrantId(actionId ? actionId : "") || !validGrantId(requestId ? requestId : "") || !deviceId ||
      !token(deviceId, 1, 32, "._:-") || std::string_view(deviceId) != expectedDeviceId ||
      !copyBounded(candidate.actionId, sizeof(candidate.actionId), actionId, 32, 32) ||
      !copyBounded(candidate.requestId, sizeof(candidate.requestId), requestId, 32, 32) ||
      !copyBounded(candidate.deviceId, sizeof(candidate.deviceId), deviceId, 1, 32) || !token(pluginId, 1, 24, "_-") ||
      !copyBounded(candidate.pluginId, sizeof(candidate.pluginId), pluginId, 1, 24) || !token(version, 1, 20, "._+-") ||
      !copyBounded(candidate.version, sizeof(candidate.version), version, 1, 20) || !digest(catalogSha256) ||
      !copyBounded(candidate.catalogSha256, sizeof(candidate.catalogSha256), catalogSha256, 64, 64) ||
      !object["expiresAt"].is<uint64_t>() || !nowMs || expiresAt <= nowMs ||
      expiresAt - nowMs > kMaxPluginActionLifetimeMs || object["state"] != "queued")
    return false;

  if (std::strcmp(action ? action : "", "install") == 0)
    candidate.action = PluginActionKind::Install;
  else if (std::strcmp(action ? action : "", "update") == 0)
    candidate.action = PluginActionKind::Update;
  else if (std::strcmp(action ? action : "", "remove") == 0)
    candidate.action = PluginActionKind::Remove;
  else if (std::strcmp(action ? action : "", "enable") == 0)
    candidate.action = PluginActionKind::Enable;
  else if (std::strcmp(action ? action : "", "disable") == 0)
    candidate.action = PluginActionKind::Disable;
  else
    return false;
  candidate.expiresAtMs = expiresAt;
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

bool parsePluginActionQueue(const std::string_view json, const uint64_t nowMs, const std::string_view deviceId,
                            const bool mayManagePlugins, std::array<PluginAction, kMaxPendingPluginActions>& actions,
                            size_t& count) {
  count = 0;
  actions = {};
  if (json.empty() || json.size() > 8192 || deviceId.empty() || deviceId.size() > 32 || !mayManagePlugins) return false;
  JsonDocument document;
  if (deserializeJson(document, json.data(), json.size(), DeserializationOption::NestingLimit(4))) return false;
  const auto root = document.as<JsonObjectConst>();
  constexpr const char* keys[] = {"schema", "actions"};
  if (!root || !exactKeys(root, keys, sizeof(keys) / sizeof(keys[0])) || root["schema"] != "nooir.plugin-actions.v1")
    return false;
  const auto items = root["actions"].as<JsonArrayConst>();
  if (items.isNull() || items.size() > actions.size()) return false;
  for (const auto item : items) {
    PluginAction candidate{};
    if (!item.is<JsonObjectConst>() || !parsePluginAction(item.as<JsonObjectConst>(), nowMs, deviceId, candidate)) {
      count = 0;
      actions = {};
      return false;
    }
    for (size_t i = 0; i < count; ++i) {
      if (std::strcmp(actions[i].actionId, candidate.actionId) == 0 ||
          std::strcmp(actions[i].requestId, candidate.requestId) == 0) {
        count = 0;
        actions = {};
        return false;
      }
    }
    actions[count++] = candidate;
  }
  return true;
}

bool parsePluginPermission(const std::string_view json, const std::string_view deviceId,
                           const std::string_view pluginId, const std::string_view version,
                           const std::string_view catalogSha256, const uint32_t declaredCapabilities,
                           PluginPermission& permission) {
  permission = {};
  if (json.empty() || json.size() > 1024 || deviceId.empty() || deviceId.size() > 32 || pluginId.empty() ||
      pluginId.size() > 24 || version.empty() || version.size() > 20 || catalogSha256.size() != 64 ||
      (declaredCapabilities & ~PluginHubOffline::kKnownCapabilities))
    return false;
  JsonDocument document;
  if (deserializeJson(document, json.data(), json.size(), DeserializationOption::NestingLimit(3))) return false;
  const auto root = document.as<JsonObjectConst>();
  constexpr const char* keys[] = {"schema", "deviceId", "pluginId", "version", "catalogSha256", "capabilities"};
  if (!root || !exactKeys(root, keys, sizeof(keys) / sizeof(keys[0])) || root["schema"] != "nooir.plugin-permission.v1")
    return false;
  const char* receivedDeviceId = root["deviceId"].as<const char*>();
  const char* receivedPluginId = root["pluginId"].as<const char*>();
  const char* receivedVersion = root["version"].as<const char*>();
  const char* receivedCatalogSha256 = root["catalogSha256"].as<const char*>();
  if (!receivedDeviceId || std::string_view(receivedDeviceId) != deviceId || !receivedPluginId ||
      std::string_view(receivedPluginId) != pluginId || !receivedVersion ||
      std::string_view(receivedVersion) != version || !digest(receivedCatalogSha256) ||
      std::string_view(receivedCatalogSha256) != catalogSha256)
    return false;
  const auto capabilities = root["capabilities"].as<JsonArrayConst>();
  if (capabilities.isNull() || capabilities.size() > 2) return false;
  PluginPermission candidate{};
  if (!copyBounded(candidate.deviceId, sizeof(candidate.deviceId), root["deviceId"].as<const char*>(), 1, 32) ||
      !copyBounded(candidate.pluginId, sizeof(candidate.pluginId), root["pluginId"].as<const char*>(), 1, 24) ||
      !copyBounded(candidate.version, sizeof(candidate.version), root["version"].as<const char*>(), 1, 20) ||
      !copyBounded(candidate.catalogSha256, sizeof(candidate.catalogSha256), root["catalogSha256"].as<const char*>(),
                   64, 64))
    return false;
  for (const auto capability : capabilities) {
    if (!capability.is<const char*>()) return false;
    const char* name = capability.as<const char*>();
    uint32_t bit = 0;
    if (std::strcmp(name, "ReaderMetadataRead") == 0)
      bit = PluginHubOffline::ReaderMetadataRead;
    else if (std::strcmp(name, "ReaderProgressEventsV1") == 0)
      bit = PluginHubOffline::ReaderProgressEventsV1;
    else
      return false;
    if ((candidate.grantedCapabilities & bit) || !(declaredCapabilities & bit)) return false;
    candidate.grantedCapabilities |= bit;
  }
  permission = candidate;
  return true;
}

bool validPluginActionAcknowledgement(const std::string_view json, const std::string_view actionId) {
  if (json.empty() || json.size() > 1024 || !validGrantId(actionId)) return false;
  JsonDocument document;
  if (deserializeJson(document, json.data(), json.size(), DeserializationOption::NestingLimit(2))) return false;
  const auto root = document.as<JsonObjectConst>();
  constexpr const char* keys[] = {"schema", "actionId", "state"};
  return root && exactKeys(root, keys, sizeof(keys) / sizeof(keys[0])) &&
         root["schema"] == "nooir.plugin-action-ack.v1" && root["actionId"] == actionId &&
         root["state"] == "acknowledged";
}
}  // namespace SyncV1RemoteContract

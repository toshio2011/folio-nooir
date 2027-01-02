#include "SyncV1Pairing.h"

#include <ArduinoJson.h>
#include <SyncContract.h>

#include <cstring>

namespace SyncV1Pairing {
namespace {
constexpr size_t kMaxResponseBytes = 4096;
constexpr uint64_t kMaxChallengeMs = 5 * 60 * 1000;
constexpr uint64_t kMaxSessionMs = 30 * 60 * 1000;

bool token(const char* value, size_t min, size_t max, std::string_view extras) {
  if (!value) return false;
  const auto text = std::string_view(value);
  if (text.size() < min || text.size() > max) return false;
  for (const char c : text) {
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
        extras.find(c) != std::string_view::npos)
      continue;
    return false;
  }
  return true;
}

bool validKeyId(const char* value) {
  if (!value || std::strlen(value) != 64) return false;
  return std::string_view(value).find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

void identity(JsonObject object, const Device& device) {
  // RFC 8785 key order. The values at this boundary are restricted ASCII.
  object["boardRevision"] = device.boardRevision;
  object["buildId"] = device.buildId;
  object["deviceId"] = device.deviceId;
  object["family"] = "folio-nooir";
  object["firmwareVersion"] = device.firmwareVersion;
  object["model"] = device.model;
}

bool sameIdentity(JsonObjectConst object, const Device& device) {
  return object.size() == 6 && object["boardRevision"] == device.boardRevision && object["buildId"] == device.buildId &&
         object["deviceId"] == device.deviceId && object["family"] == "folio-nooir" &&
         object["firmwareVersion"] == device.firmwareVersion && object["model"] == device.model;
}

bool boundedTime(JsonVariantConst value, uint64_t now, uint64_t window) {
  if (!now || !value.is<uint64_t>()) return false;
  const auto expiry = value.as<uint64_t>();
  return expiry > now && expiry - now <= window;
}

bool parseObject(const std::string& body, JsonDocument& output) {
  return body.size() <= kMaxResponseBytes && !deserializeJson(output, body, DeserializationOption::NestingLimit(8)) &&
         output.is<JsonObject>();
}
}  // namespace

bool pair(const Device& device, const char* origin, const char* host, const char* accountId, const char* keyId,
          const Clock& nowMs, const Sign& sign, const Post& post, SyncV1Https::Session& session) {
  session = {};
  if (!nowMs || !sign || !post || !validKeyId(keyId) || !token(host, 1, 144, ".-") || !origin ||
      std::string_view(origin) != "https://" + std::string(host) || !token(accountId, 1, 64, "._-:") ||
      !token(device.deviceId, 1, FolioNooirSyncV1::kMaxDeviceIdBytes, "._-:") ||
      !token(device.boardRevision, 1, 64, "._-") || !token(device.buildId, 1, 64, "._-+") ||
      !token(device.firmwareVersion, 1, 64, "._-+") || !token(device.model, 1, 64, "._- "))
    return false;
  std::string response, auth;
  if (!post(FolioNooirSyncV1::Route::kPairChallenges, "{}", 200, response, auth) || !auth.empty()) return false;
  JsonDocument challenge;
  if (!parseObject(response, challenge) || challenge.size() != 3 ||
      !boundedTime(challenge["expiresAt"], nowMs(), kMaxChallengeMs))
    return false;
  const char* challengeId = challenge["challengeId"].as<const char*>();
  const char* nonce = challenge["nonce"].as<const char*>();
  if (!token(challengeId, 32, 32, "_-") || !token(nonce, 43, 43, "_-")) return false;

  JsonDocument proof;
  proof["challengeId"] = challengeId;
  identity(proof["identity"].to<JsonObject>(), device);
  proof["keyId"] = keyId;
  proof["nonce"] = nonce;
  proof["origin"] = origin;
  proof["schema"] = "nooir-pairing-proof/1";
  std::string canonical, signature;
  serializeJson(proof, canonical);
  if (!sign(canonical, signature) || !token(signature.c_str(), 8, 108, "_-") ||
      !boundedTime(challenge["expiresAt"], nowMs(), kMaxChallengeMs))
    return false;

  JsonDocument request;
  request["challengeId"] = challengeId;
  request["deviceId"] = device.deviceId;
  identity(request["identity"].to<JsonObject>(), device);
  request["keyId"] = keyId;
  request["origin"] = origin;
  request["signature"] = signature;
  std::string body;
  serializeJson(request, body);
  response.clear();
  if (!post(FolioNooirSyncV1::Route::kPairSessions, body, 201, response, auth) || auth.rfind("Bearer ", 0) != 0 ||
      !token(auth.c_str() + 7, 32, 128, "_-"))
    return false;

  JsonDocument result;
  if (!parseObject(response, result) || result.size() != 6 || result["schema"] != "nooir-device-session/1" ||
      result["apiVersion"] != "1" || result["origin"] != origin ||
      !sameIdentity(result["identity"].as<JsonObjectConst>(), device))
    return false;
  const auto received = result["proof"].as<JsonObjectConst>();
  const auto authorization = result["authorization"].as<JsonObjectConst>();
  if (received.size() != 3 || received["challengeId"] != challengeId || received["keyId"] != keyId ||
      received["signature"] != signature || authorization.size() != 3 ||
      !token(authorization["sessionId"].as<const char*>(), 32, 128, "_-") ||
      !boundedTime(authorization["expiresAt"], nowMs(), kMaxSessionMs))
    return false;
  const auto grants = authorization["capabilities"].as<JsonArrayConst>();
  if (grants.isNull() || grants.size() > 16) return false;
  bool push = false, files = false, pull = false, writeFiles = false, fileGrants = false, plugins = false;
  for (auto grant : grants) {
    if (grant["version"] != 1) continue;
    push |= grant["name"] == "sync.push";
    files |= grant["name"] == "files.read";
    pull |= grant["name"] == "sync.pull";
    writeFiles |= grant["name"] == "files.write";
    fileGrants |= grant["name"] == "files.grants";
    plugins |= grant["name"] == "plugins.actions";
  }
  if (!push && !files && !pull && !writeFiles && !plugins) return false;

  session.baseUrl = origin;
  session.allowedHost = host;
  session.deviceId = device.deviceId;
  session.bearer = auth.substr(7);
  session.accountId = accountId;
  session.mayPush = push;
  session.mayReadFiles = files;
  session.mayPull = pull;
  session.mayWriteFiles = writeFiles;
  session.mayReceiveFileGrants = fileGrants;
  session.mayManagePlugins = plugins;
  session.expiresAtMs = authorization["expiresAt"].as<uint64_t>();
  return true;
}
bool pairHttps(const Device& device, const char* origin, const char* host, const char* accountId, const char* keyId,
               const Clock& nowMs, const Sign& sign, SyncV1Https::Session& session) {
  return pair(
      device, origin, host, accountId, keyId, nowMs, sign,
      [&](std::string_view path, std::string_view body, unsigned status, std::string& response,
          std::string& authorization) {
        return SyncV1Https::postPairing(origin, host, path, body, status, response, authorization);
      },
      session);
}
}  // namespace SyncV1Pairing

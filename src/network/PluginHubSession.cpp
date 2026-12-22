#include "PluginHubSession.h"

#include <HalStorage.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <Preferences.h>
#endif

#include "HttpDownloader.h"
#include "util/UrlUtils.h"

using namespace PluginHubOffline;

namespace {
// A board build may name a reviewed, profile-owned enrollment header. It supplies
// kPluginTrust, kPluginChannel, kCatalogUrl, kEnvelopeUrl, kPackageBaseUrl,
// kAllowedHost, kDeviceId, and kFirmwareId. No SD file or UI input supplies trust.
#if defined(NOOIR_PLUGIN_HUB_PROFILE_HEADER)
#include NOOIR_PLUGIN_HUB_PROFILE_HEADER
#else
constexpr AssetCatalog::TrustAnchor kPluginTrust{};
constexpr AssetCatalog::Channel kPluginChannel = AssetCatalog::Channel::Rc;
constexpr const char* kCatalogUrl = nullptr;
constexpr const char* kEnvelopeUrl = nullptr;
constexpr const char* kPackageBaseUrl = nullptr;
constexpr const char* kAllowedHost = nullptr;
constexpr const char* kDeviceId = nullptr;
constexpr const char* kFirmwareId = nullptr;
#endif

bool validIdentity(const char* value, size_t maximum) {
  if (!value || !*value || std::strlen(value) > maximum) return false;
  for (const auto* cursor = reinterpret_cast<const unsigned char*>(value); *cursor; ++cursor) {
    const unsigned char c = *cursor;
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
          c == ':' || c == '-'))
      return false;
  }
  return true;
}

bool validTrustAnchor() {
  if (!kPluginTrust.keyId || std::strlen(kPluginTrust.keyId) != AssetCatalog::SIGNING_KEY_ID_HEX_BYTES ||
      !kPluginTrust.subjectPublicKeyInfoDer || !kPluginTrust.subjectPublicKeyInfoDerBytes ||
      kPluginTrust.subjectPublicKeyInfoDerBytes > AssetCatalog::SIGNING_MAX_SPKI_DER_BYTES)
    return false;
  for (const auto* cursor = kPluginTrust.keyId; *cursor; ++cursor) {
    if (!((*cursor >= '0' && *cursor <= '9') || (*cursor >= 'a' && *cursor <= 'f'))) return false;
  }
  char actualKeyId[AssetCatalog::SIGNING_KEY_ID_HEX_BYTES + 1]{};
  return AssetCatalog::fingerprint(kPluginTrust.subjectPublicKeyInfoDer, kPluginTrust.subjectPublicKeyInfoDerBytes,
                                   actualKeyId) &&
         std::strcmp(actualKeyId, kPluginTrust.keyId) == 0;
}

bool validEnrolledUrl(const char* url) {
  if (!url || !kAllowedHost || !*kAllowedHost) return false;
  const char* const hosts[] = {kAllowedHost};
  return UrlUtils::isHttpsHostAllowed(url, hosts, 1);
}

bool validEnrollment() {
  return validTrustAnchor() && validIdentity(kDeviceId, 32) && validIdentity(kFirmwareId, 32) &&
         validEnrolledUrl(kCatalogUrl) && validEnrolledUrl(kEnvelopeUrl) && validEnrolledUrl(kPackageBaseUrl);
}

bool fetchPluginAsset(const std::string& url, const PluginHubActions::Chunk& receive, bool* cancel) {
  const char* const hosts[] = {kAllowedHost};
  return kAllowedHost && HttpDownloader::fetchVerifiedHttps(url, receive, hosts, 1, cancel, false);
}

std::unique_ptr<const char[]> readInventoryFile(const char* path, size_t maximum, size_t& size) {
  size = 0;
  auto file = Storage.open(path);
  if (!file || file.isDirectory()) return nullptr;
  const auto length = file.fileSize64();
  if (!length || length > maximum) return nullptr;
  std::unique_ptr<char[]> buffer(new (std::nothrow) char[length]);
  if (!buffer) return nullptr;
  size_t received = 0;
  while (received < length) {
    const int chunk = file.read(buffer.get() + received, std::min<size_t>(1024, length - received));
    if (chunk <= 0) return nullptr;
    received += chunk;
  }
  if (file.hasError() || !file.close()) return nullptr;
  size = received;
  return buffer;
}

class EnableStore final : public PluginEnableStore {
 public:
  bool enabled(const char* id, const uint8_t* digest) override {
    uint32_t capabilities = 0;
    return grantedCapabilities(id, digest, capabilities);
  }

  bool grantedCapabilities(const char* id, const uint8_t* digest, uint32_t& capabilities) override {
    capabilities = 0;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    Preferences preferences;
    if (!preferences.begin("nooir_pluggrant", true)) return false;
    char key[15];
    recordKey(id, key);
    Record record{};
    const bool valid = preferences.getBytes(key, &record, sizeof(record)) == sizeof(record) &&
                       std::strncmp(record.id, id, sizeof(record.id)) == 0 &&
                       std::memcmp(record.digest, digest, sizeof(record.digest)) == 0 && record.enabled == 1;
    if (valid) capabilities = record.capabilities;
    preferences.end();
    return valid;
#else
    (void)id;
    (void)digest;
    return false;
#endif
  }

  bool set(const char* id, const uint8_t* digest, uint32_t capabilities) override {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    Preferences preferences;
    if (!preferences.begin("nooir_pluggrant", false)) return false;
    char key[15];
    recordKey(id, key);
    Record record{};
    std::strcpy(record.id, id);
    if (digest) {
      std::memcpy(record.digest, digest, sizeof(record.digest));
      record.enabled = 1;
      record.capabilities = capabilities;
    }
    const bool saved = preferences.putBytes(key, &record, sizeof(record)) == sizeof(record);
    preferences.end();
    return saved;
#else
    (void)id;
    return digest == nullptr;
#endif
  }

 private:
  struct Record {
    char id[kIdCapacity];
    uint8_t digest[32];
    uint8_t enabled;
    uint32_t capabilities;
  };

  static void recordKey(const char* id, char (&key)[15]) {
    // Preferences keys are limited to 15 characters. The full ID in the
    // record ensures a collision cannot transfer consent to another package.
    uint64_t hash = UINT64_C(14695981039346656037);
    for (; *id; ++id) hash = (hash ^ static_cast<unsigned char>(*id)) * UINT64_C(1099511628211);
    std::snprintf(key, sizeof(key), "%014llx", static_cast<unsigned long long>(hash & UINT64_C(0xffffffffffffff)));
  }
};

EnableStore enabled;
}  // namespace

PluginHubSession::PluginHubSession()
    : inventory_(kPluginTrust, kPluginChannel, sequences_, kCatalogUrl, kPackageBaseUrl),
      actions(Storage, inventory_, enabled, kDeviceId, kFirmwareId) {}

PluginHubSession::~PluginHubSession() = default;

bool PluginHubSession::configured() { return validEnrollment(); }

bool PluginHubSession::ownsDevice(const char* deviceId) const {
  return configured() && deviceId && std::strcmp(deviceId, kDeviceId) == 0;
}

bool PluginHubSession::loadInventory() {
  if (!configured()) return false;
  const auto load = [this](const char* catalog, const char* envelope) {
    size_t size, envelopeSize;
    auto payload = readInventoryFile(catalog, AssetCatalog::MAX_SIGNED_PAYLOAD_BYTES, size);
    const auto signature = readInventoryFile(envelope, 1024, envelopeSize);
    return payload && signature &&
           inventory_.load(std::move(payload), size, {signature.get(), envelopeSize}, kCatalogUrl) ==
               InventoryLookup::Verified;
  };
  return load("/plugins/inventory.json", "/plugins/inventory.envelope.json") ||
         load(PluginHubActions::kCacheCatalog, PluginHubActions::kCacheEnvelope);
}

InventoryLookup PluginHubSession::discover() {
  if (!configured()) return InventoryLookup::Unavailable;
  return actions.discover(kCatalogUrl, kEnvelopeUrl, fetchPluginAsset);
}

const AuthenticatedPluginInventoryView* PluginHubSession::lookup(const char* id) {
  const AuthenticatedPluginInventoryView* view = nullptr;
  return inventory_.resolve(id, kDeviceId, kFirmwareId, view) == InventoryLookup::Verified ? view : nullptr;
}

LocalInstallResult PluginHubSession::installOnline(const char* id, const bool* cancel) {
  if (!configured()) return LocalInstallResult::Unauthorized;
  return actions.installOnline(id, fetchPluginAsset, cancel);
}

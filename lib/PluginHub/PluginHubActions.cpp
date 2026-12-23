#include "PluginHubActions.h"

#include <HalStorage.h>

#include <memory>
#include <new>

namespace PluginHubOffline {
namespace {
struct BundlePaths {
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  bool resolve(const char* id) { return BundleTransaction::pathsFor(id, live, stage, backup, journal); }
};

using Files = VerifiedFileSpec[];
std::unique_ptr<Files> buildSpecs(const AuthenticatedPluginInventoryView& view) {
  auto files = std::unique_ptr<Files>(new (std::nothrow) VerifiedFileSpec[view.fileCount]);
  if (!files) return nullptr;
  for (size_t i = 0; i < view.fileCount; ++i) {
    const auto& file = view.files[i];
    files[i].name = file.name;
    files[i].bytes = file.bytes;
    std::memcpy(files[i].sha256, file.sha256, sizeof(files[i].sha256));
  }
  return files;
}
}  // namespace

PluginHubActions::PluginHubActions(HalStorage& storage, SignedPluginInventory& inventory, PluginEnableStore& enabled,
                                   const char* deviceId, const char* firmwareId)
    : storage_(storage),
      inventory_(inventory),
      enabled_(enabled),
      deviceId_(deviceId),
      firmwareId_(firmwareId),
      authorizer_(inventory, deviceId, firmwareId),
      installer_(storage, authorizer_) {}

const AuthenticatedPluginInventoryView* PluginHubActions::resolve(const char* id) {
  const AuthenticatedPluginInventoryView* view = nullptr;
  if (inventory_.resolve(id, deviceId_, firmwareId_, view) != InventoryLookup::Verified || !view ||
      !validAuthenticatedInventory(*view))
    return nullptr;
  return view;
}

bool PluginHubActions::currentInventoryMatches(const char* id, const char* version, const uint8_t* catalogDigest,
                                               const AuthenticatedPluginInventoryView*& view) {
  view = resolve(id);
  return view && version && catalogDigest && std::strcmp(view->version, version) == 0 &&
         std::memcmp(view->catalogSha256, catalogDigest, 32) == 0;
}

InventoryLookup PluginHubActions::discover(const char* catalogUrl, const char* envelopeUrl, const Fetch& fetch,
                                           bool* cancel) {
  if (!catalogUrl || !envelopeUrl || !fetch) return InventoryLookup::Unavailable;
  constexpr size_t envelopeLimit = 1024;
  constexpr size_t catalogLimit = AssetCatalog::MAX_SIGNED_PAYLOAD_BYTES;
  auto envelope = std::unique_ptr<char[]>(new (std::nothrow) char[envelopeLimit]);
  auto payload = std::unique_ptr<char[]>(new (std::nothrow) char[catalogLimit]);
  if (!envelope || !payload) return InventoryLookup::Unavailable;

  size_t envelopeBytes = 0, payloadBytes = 0;
  const auto receive = [&](const char* url, char* destination, size_t limit, size_t& used) {
    return fetch(
               url,
               [&](const uint8_t* data, size_t bytes) {
                 if ((cancel && *cancel) || bytes > limit - used) return false;
                 std::memcpy(destination + used, data, bytes);
                 used += bytes;
                 return true;
               },
               cancel) &&
           used > 0;
  };
  if (!receive(envelopeUrl, envelope.get(), envelopeLimit, envelopeBytes) ||
      !receive(catalogUrl, payload.get(), catalogLimit, payloadBytes))
    return InventoryLookup::Unavailable;
  const std::string_view signedEnvelope(envelope.get(), envelopeBytes);
  const auto result = inventory_.load(std::move(payload), payloadBytes, signedEnvelope, catalogUrl);
  if (result != InventoryLookup::Verified) return result;
  const auto save = [&](const char* path, std::string_view bytes) {
    HalFile file;
    if (!storage_.openFileForWrite("PLG", path, file)) return false;
    const bool saved =
        file.write(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()) == bytes.size() && file.sync();
    return file.close() && saved;
  };
  // A torn cache pair always fails detached-signature verification on reload.
  if (!storage_.ensureDirectoryExists("/.crosspoint/plugins") || !save(kCacheCatalog, inventory_.signedPayload()) ||
      !save(kCacheEnvelope, signedEnvelope))
    return InventoryLookup::Unavailable;
  return InventoryLookup::Verified;
}

const AuthenticatedPluginInventoryView* PluginHubActions::onlineCandidate(size_t index,
                                                                          char (&id)[kInventoryIdCapacity]) {
  const auto candidate = inventory_.candidateId(index);
  if (candidate.empty() || candidate.size() >= sizeof(id)) {
    id[0] = '\0';
    return nullptr;
  }
  std::memcpy(id, candidate.data(), candidate.size());
  id[candidate.size()] = '\0';
  BundlePaths paths;
  return paths.resolve(id) ? resolve(id) : nullptr;
}

LocalInstallResult PluginHubActions::installOnline(const char* id, const Fetch& fetch, bool* cancel) {
  if (!fetch) return LocalInstallResult::InvalidInput;
  const auto* view = resolve(id);
  if (!view) return LocalInstallResult::Unauthorized;
  const auto files = buildSpecs(*view);
  if (!files) return LocalInstallResult::StorageError;
  char version[kInventoryVersionCapacity];
  std::strcpy(version, view->version);
  const size_t count = view->fileCount;
  const std::string base(view->packageUrl);
  const auto result = installer_.installVerified(
      id, version, files.get(), count,
      [&](const char* stage) {
        // CrossPoint's per-file Plugin Hub transfer loop, with exact signed paths
        // and byte ceilings before each file reaches Nooir's bundle verifier.
        for (size_t i = 0; i < count; ++i) {
          if (cancel && *cancel) return LocalInstallResult::Canceled;
          const auto relative = inventory_.relativeFilePath(i);
          if (relative.empty()) return LocalInstallResult::Unauthorized;
          const std::string url = base + std::string(relative);
          const std::string path = std::string(stage) + "/" + files[i].name;
          HalFile output;
          if (!storage_.openFileForWrite("PLG", path.c_str(), output)) return LocalInstallResult::StorageError;
          size_t remaining = files[i].bytes;
          bool writeError = false;
          const bool downloaded = fetch(
              url,
              [&](const uint8_t* data, size_t bytes) {
                if ((cancel && *cancel) || bytes > remaining) return false;
                if (output.write(data, bytes) != bytes) {
                  writeError = true;
                  return false;
                }
                remaining -= bytes;
                return true;
              },
              cancel);
          const bool synced = downloaded && !remaining && output.sync();
          const bool closed = output.close();
          if (cancel && *cancel) return LocalInstallResult::Canceled;
          if (!closed || writeError || (downloaded && !remaining && !synced)) return LocalInstallResult::StorageError;
          if (!downloaded || remaining) return LocalInstallResult::SourceError;
        }
        // Revoke consent before publishing. Failed transfers keep the old grant.
        return enabled_.set(id, nullptr) ? LocalInstallResult::InstalledOrUpdated : LocalInstallResult::StorageError;
      },
      cancel);
  if (result == LocalInstallResult::InstalledOrUpdated &&
      inventory_.commitPublishedSequence() != AssetCatalog::SequenceStatus::Ok)
    return LocalInstallResult::StorageError;
  return result;
}

bool PluginHubActions::isManaged(const char* id) const {
  BundlePaths paths;
  if (!paths.resolve(id)) return false;
  auto dir = storage_.open(paths.live);
  return dir && dir.isDirectory();
}

bool PluginHubActions::canInstall(const char* id) {
  char source[192];
  return resolve(id) &&
         installer_.resolveSourceDirectory(id, source, sizeof(source), false) == LocalSourceResult::Found;
}

bool PluginHubActions::isEnabled(const char* id) {
  const auto* view = resolve(id);
  uint32_t capabilities = 0;
  if (!view || !enabled_.grantedCapabilities(id, view->catalogSha256, capabilities)) return false;
  PermissionGrantV1 grant{};
  grant.grantedCapabilities = capabilities;
  if (!validPermissionGrant(view->declaredCapabilities, grant)) return false;
  BundlePaths paths;
  const auto files = buildSpecs(*view);
  if (!files || !paths.resolve(id)) return false;
  return PluginPackageVerifier(storage_, id, view->version, files.get(), view->fileCount).verify(paths.live);
}

// Bound the verified script snapshot so the companion never streams mutable
// SD bytes directly into an executable browser response.
constexpr size_t kMaxCompanionScriptBytes = 32 * 1024;

bool PluginHubActions::hasCompanionScript(const char* id) {
  const auto* view = resolve(id);
  uint32_t capabilities = 0;
  if (!view || !enabled_.grantedCapabilities(id, view->catalogSha256, capabilities)) return false;
  PermissionGrantV1 grant{};
  grant.grantedCapabilities = capabilities;
  if (!validPermissionGrant(view->declaredCapabilities, grant)) return false;
  for (size_t i = 0; i < view->fileCount; ++i) {
    const auto& file = view->files[i];
    if (file.bytes && file.bytes <= kMaxCompanionScriptBytes && std::strcmp(file.name, "plugin.js") == 0) return true;
  }
  return false;
}

std::unique_ptr<uint8_t[]> PluginHubActions::readCompanionScript(const char* id, size_t& size) {
  size = 0;
  if (!hasCompanionScript(id) || !isEnabled(id)) return nullptr;
  const auto* view = resolve(id);
  if (!view) return nullptr;
  for (size_t i = 0; i < view->fileCount; ++i) {
    const auto& file = view->files[i];
    if (std::strcmp(file.name, "plugin.js") != 0) continue;
    if (!file.bytes || file.bytes > kMaxCompanionScriptBytes) return nullptr;
    BundlePaths paths;
    if (!paths.resolve(id)) return nullptr;
    auto script = storage_.open((std::string(paths.live) + "/plugin.js").c_str());
    if (!script || script.isDirectory() || script.fileSize64() != file.bytes) return nullptr;
    auto data = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[file.bytes]);
    if (!data) return nullptr;
    size_t received = 0;
    while (received < file.bytes) {
      const auto length = script.read(data.get() + received, file.bytes - received);
      if (length <= 0 || static_cast<size_t>(length) > file.bytes - received) return nullptr;
      received += length;
    }
    const bool complete = !script.hasError() && script.fileSize64() == file.bytes;
    if (!script.close() || !complete) return nullptr;
    VerifiedFileSpec spec{file.name, file.bytes, {}};
    std::memcpy(spec.sha256, file.sha256, sizeof(spec.sha256));
    if (!PluginPackageVerifier::matchesBytes(spec, data.get(), received)) return nullptr;
    size = received;
    return data;
  }
  return nullptr;
}

LocalInstallResult PluginHubActions::install(const char* id) {
  const auto* view = resolve(id);
  if (!view) return LocalInstallResult::Unauthorized;
  char source[192];
  if (installer_.resolveSourceDirectory(id, source, sizeof(source), false) != LocalSourceResult::Found)
    return LocalInstallResult::SourceError;
  const auto files = buildSpecs(*view);
  if (!files) return LocalInstallResult::StorageError;
  // Keep these values independent of the provider view, which authorize() refreshes.
  char version[kInventoryVersionCapacity];
  std::strcpy(version, view->version);
  const size_t count = view->fileCount;
  if (!enabled_.set(id, nullptr)) return LocalInstallResult::StorageError;
  const auto result = installer_.installFromSd(source, id, version, files.get(), count);
  if (result == LocalInstallResult::InstalledOrUpdated &&
      inventory_.commitPublishedSequence() != AssetCatalog::SequenceStatus::Ok)
    return LocalInstallResult::StorageError;
  return result;
}

LocalInstallResult PluginHubActions::remove(const char* id) {
  if (!isManaged(id)) return LocalInstallResult::NotFound;
  if (!enabled_.set(id, nullptr)) return LocalInstallResult::StorageError;
  return installer_.removeManaged(id);
}

LocalInstallResult PluginHubActions::recover(const char* id) {
  const auto* view = resolve(id);
  if (!view) return installer_.recoverInterrupted(id);
  const auto files = buildSpecs(*view);
  if (!files) return LocalInstallResult::StorageError;
  char version[kInventoryVersionCapacity];
  std::strcpy(version, view->version);
  const auto result = installer_.recover(id, version, files.get(), view->fileCount);
  if (result != LocalInstallResult::InstalledOrUpdated) return result;
  return inventory_.commitPublishedSequence() == AssetCatalog::SequenceStatus::Ok ? LocalInstallResult::Recovered
                                                                                  : LocalInstallResult::StorageError;
}

LocalInstallResult PluginHubActions::setEnabled(const char* id, bool enabled, PermissionGrantV1 grant) {
  if (!isManaged(id)) return LocalInstallResult::NotFound;
  if (!enabled) return enabled_.set(id, nullptr) ? LocalInstallResult::Disabled : LocalInstallResult::StorageError;
  const auto* view = resolve(id);
  if (!view) return LocalInstallResult::Unauthorized;
  if (!validPermissionGrant(view->declaredCapabilities, grant)) return LocalInstallResult::Unauthorized;
  if (grant.grantedCapabilities &&
      (!grant.digestBound || std::memcmp(grant.catalogSha256, view->catalogSha256, 32) != 0))
    return LocalInstallResult::Unauthorized;
  BundlePaths paths;
  const auto files = buildSpecs(*view);
  if (!files || !paths.resolve(id)) return LocalInstallResult::StorageError;
  if (!PluginPackageVerifier(storage_, id, view->version, files.get(), view->fileCount).verify(paths.live))
    return LocalInstallResult::VerificationFailed;
  return enabled_.set(id, view->catalogSha256, grant.grantedCapabilities) ? LocalInstallResult::Enabled
                                                                          : LocalInstallResult::StorageError;
}

LocalInstallResult PluginHubActions::applyAuthenticatedAction(const char* deviceId, const char* id, const char* version,
                                                              const uint8_t* catalogDigest,
                                                              AuthenticatedPluginActionV1 action,
                                                              PermissionGrantV1 grant) {
  const AuthenticatedPluginInventoryView* view = nullptr;
  if (!deviceId || !deviceId_ || std::strcmp(deviceId, deviceId_) != 0 ||
      !currentInventoryMatches(id, version, catalogDigest, view))
    return LocalInstallResult::Unauthorized;
  switch (action) {
    case AuthenticatedPluginActionV1::Install:
      if (isManaged(id)) return LocalInstallResult::InvalidInput;
      return install(id);
    case AuthenticatedPluginActionV1::Update:
      if (!isManaged(id)) return LocalInstallResult::NotFound;
      return install(id);
    case AuthenticatedPluginActionV1::Remove:
      return remove(id);
    case AuthenticatedPluginActionV1::Enable:
      if (grant.grantedCapabilities && (!grant.digestBound || std::memcmp(grant.catalogSha256, catalogDigest, 32) != 0))
        return LocalInstallResult::Unauthorized;
      return setEnabled(id, true, grant);
    case AuthenticatedPluginActionV1::Disable:
      return setEnabled(id, false);
  }
  return LocalInstallResult::InvalidInput;
}

bool PluginHubActions::authorizeReaderMetadataRead(const char* id, const char* version, const uint8_t* catalogDigest) {
  const AuthenticatedPluginInventoryView* view = nullptr;
  if (!currentInventoryMatches(id, version, catalogDigest, view)) return false;
  uint32_t capabilities = 0;
  if (!enabled_.grantedCapabilities(id, catalogDigest, capabilities)) return false;
  PermissionGrantV1 grant{};
  grant.grantedCapabilities = capabilities;
  return authorizeReaderMetadata(view->declaredCapabilities, grant) && isEnabled(id);
}

bool PluginHubActions::authorizeReaderProgressEvent(const char* id, const char* version, const uint8_t* catalogDigest,
                                                    const uint8_t* packageDigest, const char* deviceId,
                                                    const ReaderEventV1& event) {
  const AuthenticatedPluginInventoryView* view = nullptr;
  if (!currentInventoryMatches(id, version, catalogDigest, view) || !packageDigest || !deviceId || !deviceId_ ||
      std::strcmp(deviceId, deviceId_) != 0 || !validReaderEvent(event))
    return false;
  const InventoryFileView* script = nullptr;
  for (size_t i = 0; i < view->fileCount; ++i) {
    if (std::strcmp(view->files[i].name, "plugin.js") == 0) {
      script = &view->files[i];
      break;
    }
  }
  if (!script || std::memcmp(script->sha256, packageDigest, 32) != 0) return false;
  uint32_t capabilities = 0;
  if (!enabled_.grantedCapabilities(id, catalogDigest, capabilities)) return false;
  PermissionGrantV1 grant{};
  grant.grantedCapabilities = capabilities;
  return authorizeReaderProgressEvents(view->declaredCapabilities, grant) && isEnabled(id);
}

}  // namespace PluginHubOffline

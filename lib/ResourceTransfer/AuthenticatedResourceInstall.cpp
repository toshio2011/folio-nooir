#include "AuthenticatedResourceInstall.h"

#include <FontFamilyTransactionStorage.h>
#include <FontInstaller.h>
#include <HalStorage.h>
#include <ResourcePackageAdapter.h>
#include <ResourcePackageBridge.h>
#include <SdCardFontSystem.h>

#include <cstdio>
#include <cstring>

namespace VerifiedResourceInstall {
namespace {
constexpr const char* kAllowedHost = "github.com";

class SelectedEntryAuthorizer final : public ResourceDownload::Authorizer {
 public:
  SelectedEntryAuthorizer() = default;

  void bind(const ResourcePackageBridge::Plan& plan, const char* url) {
    plan_ = &plan;
    url_ = url;
  }

  bool authorize(const ResourceDownload::Request& request) override {
    return plan_ && url_ && request.kind == plan_->kind && request.id && std::strcmp(request.id, plan_->id) == 0 &&
           request.version && std::strcmp(request.version, plan_->version) == 0 && request.url &&
           std::strcmp(request.url, url_) == 0 && request.sha256 && std::strcmp(request.sha256, plan_->sha256) == 0 &&
           request.bytes == plan_->bytes && request.pointSize == plan_->pointSize && request.allowedHosts &&
           request.allowedHostCount == 1 && std::strcmp(request.allowedHosts[0], kAllowedHost) == 0;
  }

 private:
  const ResourcePackageBridge::Plan* plan_ = nullptr;
  const char* url_ = nullptr;
};

bool copyStagedFile(const char* sourcePath, const char* destinationPath, const uint32_t expectedBytes, bool* cancel) {
  if (!sourcePath || !destinationPath || !expectedBytes || Storage.exists(destinationPath)) return false;
  HalFile source, destination;
  if (!Storage.openFileForRead("RSC", sourcePath, source)) {
    source.close();
    return false;
  }
  if (source.fileSize64() != expectedBytes || !Storage.openFileForWrite("FONT", destinationPath, destination)) {
    source.close();
    destination.close();
    return false;
  }
  uint8_t buffer[256];
  uint64_t copied = 0;
  bool ok = true;
  while (copied < expectedBytes) {
    if (cancel && *cancel) {
      ok = false;
      break;
    }
    const size_t chunk =
        expectedBytes - copied < sizeof(buffer) ? static_cast<size_t>(expectedBytes - copied) : sizeof(buffer);
    const int received = source.read(buffer, chunk);
    if (received != static_cast<int>(chunk) || destination.write(buffer, chunk) != chunk) {
      ok = false;
      break;
    }
    copied += chunk;
  }
  source.close();
  ok = ok && copied == expectedBytes && destination.sync();
  const bool closed = destination.close();
  if (!ok || !closed) {
    Storage.remove(destinationPath);
    return false;
  }
  return true;
}

void cleanupFontStages(char paths[][272], size_t count) {
  for (size_t i = 0; i < count; ++i)
    if (paths[i][0]) Storage.remove(paths[i]);
}

bool installBitmapFamily(Context& context, const AssetCatalog::Catalog& catalog,
                         const AssetCatalog::Entry* const* entries, const size_t entryCount) {
  if (!entries || !entryCount || entryCount > font_family_transaction::kMaxFiles || !entries[0]) return false;
  const char* version = entries[0]->version;
  for (size_t i = 0; i < entryCount; ++i)
    if (!entries[i] || std::strcmp(entries[i]->version, version) != 0) return false;

  FontInstaller installer(sdFontSystem.registry());
  if (!installer.ensureFamilyDir(context.selectedId)) return false;
  char familyDirectory[160]{};
  const char* familyRoot = SdCardFontRegistry::findFamilyRoot(context.selectedId);
  if (!familyRoot) familyRoot = SdCardFontRegistry::defaultWriteRoot();
  const int directoryLength =
      std::snprintf(familyDirectory, sizeof(familyDirectory), "%s/%s", familyRoot, context.selectedId);
  if (directoryLength <= 0 || static_cast<size_t>(directoryLength) >= sizeof(familyDirectory)) return false;

  font_family_transaction::StorageOps transactionStorage;
  const auto recovery = font_family_transaction::recover(familyDirectory, transactionStorage);
  if (recovery == font_family_transaction::Result::Failed ||
      recovery == font_family_transaction::Result::RecoveryRequired ||
      !transactionStorage.cleanupOrphanBackups(familyDirectory))
    return false;

  // A completed download may have been interrupted before the transaction marker
  // was written. Once recovery confirms no journal is pending, clear only the
  // exact generated stage names selected for this install.
  for (size_t i = 0; i < context.selectedPointSizeCount; ++i) {
    char filename[64]{};
    char destination[256]{};
    char stagePath[272]{};
    const int filenameLength = std::snprintf(filename, sizeof(filename), "%s_%u.cpfont", context.selectedId,
                                             static_cast<unsigned>(context.selectedPointSizes[i]));
    if (filenameLength <= 0 || static_cast<size_t>(filenameLength) >= sizeof(filename)) return false;
    FontInstaller::buildFontPath(context.selectedId, filename, destination, sizeof(destination));
    const int stageLength = std::snprintf(stagePath, sizeof(stagePath), "%s.part", destination);
    if (stageLength <= 0 || static_cast<size_t>(stageLength) >= sizeof(stagePath) ||
        (Storage.exists(stagePath) && !Storage.remove(stagePath)))
      return false;
  }

  font_family_transaction::Journal journal{};
  char stagedFontPaths[font_family_transaction::kMaxFiles][272]{};
  size_t stagedFontCount = 0;
  bool ok = true;
  for (size_t i = 0; i < entryCount; ++i) {
    if ((context.cancel && *context.cancel) || !context.categoryInstallers->shouldContinue()) {
      ok = false;
      break;
    }
    ResourcePackageBridge::Plan plan{};
    if (AssetCatalog::makeResourcePackagePlan(catalog, *entries[i], context.deviceId, context.firmware, plan) !=
        ResourcePackageBridge::Result::OK) {
      ok = false;
      break;
    }
    char url[256]{};
    if (!ResourcePackageBridge::buildReleaseAssetUrl(plan, url, sizeof(url))) {
      ok = false;
      break;
    }
    SelectedEntryAuthorizer authorizer;
    authorizer.bind(plan, url);
    ResourceDownload::Request request{};
    request.kind = plan.kind;
    request.id = plan.id;
    request.version = plan.version;
    request.url = url;
    request.sha256 = plan.sha256;
    request.bytes = plan.bytes;
    request.pointSize = plan.pointSize;
    request.allowedHosts = &kAllowedHost;
    request.allowedHostCount = 1;

    char transferPath[192]{};
    const ResourceDownload::Result stageResult =
        context.pipeline->stageAuthorized(request, authorizer, transferPath, sizeof(transferPath), context.cancel,
                                          context.progress, context.progressContext);
    if (stageResult != ResourceDownload::Result::Staged) {
      ok = false;
      break;
    }
    char filename[64]{};
    const int filenameLength = std::snprintf(filename, sizeof(filename), "%s_%u.cpfont", context.selectedId,
                                             static_cast<unsigned>(plan.pointSize));
    char destination[256]{};
    if (filenameLength <= 0 || static_cast<size_t>(filenameLength) >= sizeof(filename) ||
        !font_family_transaction::validFilename(filename)) {
      context.pipeline->discardStaged(transferPath);
      ok = false;
      break;
    }
    FontInstaller::buildFontPath(context.selectedId, filename, destination, sizeof(destination));
    const int stageLength = std::snprintf(stagedFontPaths[stagedFontCount], sizeof(stagedFontPaths[stagedFontCount]),
                                          "%s.part", destination);
    if (stageLength <= 0 || static_cast<size_t>(stageLength) >= sizeof(stagedFontPaths[stagedFontCount]) ||
        Storage.exists(stagedFontPaths[stagedFontCount])) {
      context.pipeline->discardStaged(transferPath);
      ok = false;
      break;
    }
    if (!copyStagedFile(transferPath, stagedFontPaths[stagedFontCount], plan.bytes, context.cancel) ||
        !context.pipeline->discardStaged(transferPath) ||
        !installer.validateCpfontFile(stagedFontPaths[stagedFontCount])) {
      Storage.remove(stagedFontPaths[stagedFontCount]);
      ok = false;
      break;
    }

    auto& journalEntry = journal.entries[journal.count++];
    std::memcpy(journalEntry.filename, filename, static_cast<size_t>(filenameLength) + 1);
    journalEntry.hadOriginal = Storage.exists(destination);
    ++stagedFontCount;
  }
  if (context.cancel && *context.cancel) ok = false;
  if (!ok || journal.count != entryCount) {
    cleanupFontStages(stagedFontPaths, stagedFontCount);
    return false;
  }

  // Keep transaction publication atomic across every selected size. The
  // existing transaction preserves unselected sizes and recovers after power loss.
  sdFontSystem.releaseReaderCaches();
  sdFontSystem.releaseInterfaceFontCaches();
  sdFontSystem.releaseInterfaceFontGlyphCaches();
  const auto published = font_family_transaction::publish(familyDirectory, journal, transactionStorage);
  if (published != font_family_transaction::Result::Committed &&
      published != font_family_transaction::Result::CommittedCleanupPending) {
    if (published != font_family_transaction::Result::RecoveryRequired)
      cleanupFontStages(stagedFontPaths, stagedFontCount);
    installer.refreshRegistry();
    sdFontSystem.markRegistryDirty();
    return false;
  }
  installer.refreshRegistry();
  sdFontSystem.markRegistryDirty();
  return true;
}

}  // namespace

AssetCatalog::SequenceStatus publishVerifiedSelection(AssetCatalog::VerifiedInstallSession& session, Context& context) {
  context.lastResult = ResourceDownload::Result::InvalidMetadata;
  // Session authentication and the durable sequence commit bracket the exact existing installer callback.
  return session.publishAndCommit(&publishSelectedEntry, &context);
}

AssetCatalog::SequenceStatus publishVerifiedSelection(AssetCatalog::VerifiedInstallSession& session,
                                                       Context& context, const char* selectedId,
                                                       const uint8_t* selectedPointSizes,
                                                       const size_t selectedPointSizeCount) {
  if (!selectedId || !*selectedId) return AssetCatalog::SequenceStatus::InstallFailed;
  const char* const previousId = context.selectedId;
  const uint8_t* const previousSizes = context.selectedPointSizes;
  const size_t previousCount = context.selectedPointSizeCount;
  context.selectedId = selectedId;
  context.selectedPointSizes = selectedPointSizes;
  context.selectedPointSizeCount = selectedPointSizeCount;
  const auto status = publishVerifiedSelection(session, context);
  context.selectedId = previousId;
  context.selectedPointSizes = previousSizes;
  context.selectedPointSizeCount = previousCount;
  return status;
}

AssetCatalog::SequenceStatus publishVerifiedSelection(Context& context, const char* selectedId,
                                                       const uint8_t* selectedPointSizes,
                                                       const size_t selectedPointSizeCount) {
  if (!context.session) return AssetCatalog::SequenceStatus::InstallFailed;
  return publishVerifiedSelection(*context.session, context, selectedId, selectedPointSizes, selectedPointSizeCount);
}

bool publishSelectedEntry(const AssetCatalog::Catalog& catalog, void* opaque) {
  auto* context = static_cast<Context*>(opaque);
  if (!context || !context->pipeline || !context->categoryInstallers || !context->selectedId || !context->deviceId ||
      !context->firmware || !context->pipeline->usesInstallerDispatcher(*context->categoryInstallers) ||
      catalog.schema != 2 || catalog.count == 0 || catalog.count > AssetCatalog::MAX_ENTRIES)
    return false;

  if (catalog.kind == AssetCatalog::Kind::BitmapFont) return publishSelectedBitmapFamily(catalog, opaque);

  const AssetCatalog::Entry* selected = nullptr;
  for (size_t i = 0; i < catalog.count; ++i) {
    if (std::strcmp(catalog.entries[i].code, context->selectedId) != 0) continue;
    if (selected) return false;
    selected = &catalog.entries[i];
  }
  if (!selected) return false;

  ResourcePackageBridge::Plan plan{};
  if (AssetCatalog::makeResourcePackagePlan(catalog, *selected, context->deviceId, context->firmware, plan) !=
      ResourcePackageBridge::Result::OK)
    return false;

  // C3 remains bitmap-only. The signed native-font catalog can be inspected,
  // but this capability-disabled target cannot install or activate native faces.
  // Native-font rendering is capability-disabled on C3.
  if (plan.kind == ResourcePackageBridge::Kind::NativeFont || plan.kind == ResourcePackageBridge::Kind::BitmapFont)
    return false;

  char url[256]{};
  if (!ResourcePackageBridge::buildReleaseAssetUrl(plan, url, sizeof(url))) return false;
  SelectedEntryAuthorizer authorizer;
  authorizer.bind(plan, url);
  ResourceDownload::Request request{};
  request.kind = plan.kind;
  request.id = plan.id;
  request.version = plan.version;
  request.url = url;
  request.sha256 = plan.sha256;
  request.bytes = plan.bytes;
  request.allowedHosts = &kAllowedHost;
  request.allowedHostCount = 1;
  context->categoryInstallers->bind(catalog, *selected, context->cancel);
  const auto result = context->pipeline->installAuthorized(request, authorizer, context->cancel, context->progress,
                                                           context->progressContext);
  context->categoryInstallers->clearBinding();
  context->lastResult = result;
  return result == ResourceDownload::Result::Installed;
}

bool publishSelectedBitmapFamily(const AssetCatalog::Catalog& catalog, void* opaque) {
  auto* context = static_cast<Context*>(opaque);
  if (!context || !context->pipeline || !context->categoryInstallers || !context->selectedId || !context->deviceId ||
      !context->firmware || !context->pipeline->usesInstallerDispatcher(*context->categoryInstallers) ||
      catalog.schema != 2 || catalog.kind != AssetCatalog::Kind::BitmapFont || !catalog.count ||
      catalog.count > AssetCatalog::MAX_ENTRIES || !context->selectedPointSizes || !context->selectedPointSizeCount ||
      context->selectedPointSizeCount > font_family_transaction::kMaxFiles)
    return false;

  const char* version = nullptr;
  for (size_t i = 0; i < catalog.count; ++i) {
    const auto& entry = catalog.entries[i];
    if (std::strcmp(entry.code, context->selectedId) != 0) continue;
    if (!version)
      version = entry.version;
    else if (std::strcmp(version, entry.version) != 0)
      return false;
  }
  if (!version) return false;

  const AssetCatalog::Entry* entries[font_family_transaction::kMaxFiles]{};
  size_t entryCount = 0;
  if (AssetCatalog::selectBitmapFamilyEntries(catalog, context->selectedId, version, context->selectedPointSizes,
                                              context->selectedPointSizeCount, context->deviceId, context->firmware,
                                              entries, font_family_transaction::kMaxFiles,
                                              entryCount) != ResourcePackageBridge::Result::OK ||
      entryCount != context->selectedPointSizeCount)
    return false;

  context->categoryInstallers->bind(catalog, *entries[0], context->cancel);
  const bool installed = installBitmapFamily(*context, catalog, entries, entryCount);
  context->categoryInstallers->clearBinding();
  context->lastResult = installed ? ResourceDownload::Result::Installed : ResourceDownload::Result::InstallerRejected;
  return installed;
}

}  // namespace VerifiedResourceInstall

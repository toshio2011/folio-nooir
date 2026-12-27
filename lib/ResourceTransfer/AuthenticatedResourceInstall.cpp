#include "AuthenticatedResourceInstall.h"

#include <FontFamilyTransactionStorage.h>
#include <FontInstaller.h>
#include <HalStorage.h>
#include <ResourcePackageAdapter.h>
#include <ResourcePackageBridge.h>
#include <SdCardFontSystem.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include "util/NativeFontCatalogPolicy.h"
#include "util/S3NativeFontFamily.h"
#endif

namespace VerifiedResourceInstall {
namespace {
constexpr const char* kAllowedHosts[] = {"github.com", "release-assets.githubusercontent.com"};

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
           request.allowedHostCount == 2 && std::strcmp(request.allowedHosts[0], kAllowedHosts[0]) == 0 &&
           std::strcmp(request.allowedHosts[1], kAllowedHosts[1]) == 0;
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
    request.allowedHosts = kAllowedHosts;
    request.allowedHostCount = 2;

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

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
bool installNativeFamily(Context& context, const AssetCatalog::Catalog& catalog,
                         const native_font_catalog_policy::Family& family,
                         const AssetCatalog::Entry* const entries[4]) {
  context.lastResult = ResourceDownload::Result::InstallerRejected;
  if (!entries || !entries[0] || !context.categoryInstallers || !context.pipeline) return false;
  const char* version = entries[0]->version;
  const char* license = entries[0]->license;
  const char* displayName = entries[0]->name;
  uint8_t deviceMask = entries[0]->devices;
  for (size_t style = 0; style < 4; ++style) {
    if (!entries[style] || std::strcmp(entries[style]->version, version) ||
        std::strcmp(entries[style]->license, license) || std::strcmp(entries[style]->name, displayName) ||
        std::strcmp(displayName, family.displayName) || entries[style]->devices != deviceMask ||
        entries[style]->styleMask != native_font_catalog_policy::styleMask(static_cast<uint8_t>(style)) ||
        entries[style]->minPointSize != 8 || entries[style]->maxPointSize != 22 ||
        (std::strcmp(entries[style]->assetFormat, "ttf") && std::strcmp(entries[style]->assetFormat, "otf")))
      return false;
  }

  FontInstaller installer(sdFontSystem.registry());
  if (!installer.ensureFamilyDir(family.directory)) return false;
  char familyDirectory[160]{};
  const char* familyRoot = SdCardFontRegistry::findFamilyRoot(family.directory);
  if (!familyRoot) familyRoot = SdCardFontRegistry::defaultWriteRoot();
  const int directoryLength =
      std::snprintf(familyDirectory, sizeof(familyDirectory), "%s/%s", familyRoot, family.directory);
  if (directoryLength <= 0 || static_cast<size_t>(directoryLength) >= sizeof(familyDirectory)) return false;

  font_family_transaction::StorageOps transactionStorage;
  const auto recovery = font_family_transaction::recover(familyDirectory, transactionStorage);
  if (recovery == font_family_transaction::Result::Failed ||
      recovery == font_family_transaction::Result::RecoveryRequired ||
      !transactionStorage.cleanupOrphanBackups(familyDirectory))
    return false;

  font_family_transaction::Journal journal{};
  char stagedFontPaths[4][272]{};
  std::array<std::string, 4> stagedStylePaths{};
  bool ok = true;
  size_t stagedCount = 0;
  sdFontSystem.releaseReaderCaches();
  sdFontSystem.releaseInterfaceFontCaches();
  sdFontSystem.releaseInterfaceFontGlyphCaches();

  for (uint8_t style = 0; style < 4 && ok; ++style) {
    if ((context.cancel && *context.cancel) || !context.categoryInstallers->shouldContinue()) {
      context.lastResult = ResourceDownload::Result::Canceled;
      ok = false;
      break;
    }
    const auto& entry = *entries[style];
    ResourcePackageBridge::Plan plan{};
    if (AssetCatalog::makeResourcePackagePlan(catalog, entry, context.deviceId, context.firmware, plan) !=
            ResourcePackageBridge::Result::OK ||
        plan.kind != ResourcePackageBridge::Kind::NativeFont) {
      context.lastResult = ResourceDownload::Result::InvalidMetadata;
      ok = false;
      break;
    }
    char url[256]{};
    char filename[64]{};
    char destination[256]{};
    if (!ResourcePackageBridge::buildReleaseAssetUrl(plan, url, sizeof(url)) ||
        !native_font_catalog_policy::makeFilename(family, style, entry.assetFormat, filename, sizeof(filename))) {
      context.lastResult = ResourceDownload::Result::InvalidMetadata;
      ok = false;
      break;
    }
    FontInstaller::buildFontPath(family.directory, filename, destination, sizeof(destination));
    const int stageLength =
        std::snprintf(stagedFontPaths[style], sizeof(stagedFontPaths[style]), "%s.part", destination);
    if (stageLength <= 0 || static_cast<size_t>(stageLength) >= sizeof(stagedFontPaths[style]) ||
        (Storage.exists(stagedFontPaths[style]) && !Storage.remove(stagedFontPaths[style]))) {
      context.lastResult = ResourceDownload::Result::StorageError;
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
    request.allowedHosts = kAllowedHosts;
    request.allowedHostCount = sizeof(kAllowedHosts) / sizeof(kAllowedHosts[0]);
    char transferPath[192]{};
    const auto staged = context.pipeline->stageAuthorized(request, authorizer, transferPath, sizeof(transferPath),
                                                          context.cancel, context.progress, context.progressContext);
    if (staged != ResourceDownload::Result::Staged) {
      context.lastResult = staged;
      ok = false;
      break;
    }
    const bool copied = copyStagedFile(transferPath, stagedFontPaths[style], plan.bytes, context.cancel);
    const bool discarded = context.pipeline->discardStaged(transferPath);
    if (!copied || !discarded) {
      if (copied) Storage.remove(stagedFontPaths[style]);
      context.lastResult = !copied ? ResourceDownload::Result::StorageError : ResourceDownload::Result::CleanupError;
      ok = false;
      break;
    }
    ++stagedCount;
    stagedStylePaths[style] = stagedFontPaths[style];
    auto& journalEntry = journal.entries[journal.count++];
    std::memcpy(journalEntry.filename, filename, std::strlen(filename) + 1);
    journalEntry.hadOriginal = Storage.exists(destination);
  }

  if (ok && !(context.cancel && *context.cancel)) {
    // Validate all four streamed faces and their actual FreeType weight/italic
    // metadata before any old face is moved. A malformed face aborts the set.
    std::unique_ptr<S3NativeFontFamily> validator(new (std::nothrow) S3NativeFontFamily());
    ok = validator && validator->loadStyleSet(stagedStylePaths, 14, false);
    validator.reset();
  } else {
    ok = false;
  }
  // The streamed FreeType validation above may take long enough for the
  // user to cancel. Recheck before recording alternate-extension removals or
  // allowing the transaction to move any installed face.
  if (ok && context.cancel && *context.cancel) {
    context.lastResult = ResourceDownload::Result::Canceled;
    ok = false;
  }
  if (!ok || journal.count != 4) {
    cleanupFontStages(stagedFontPaths, stagedCount);
    return false;
  }

  // A family has one authoritative face per style. When an installation
  // changes container format, preserve the old alternate during rollback,
  // then remove it as part of the same committed generation.
  for (uint8_t style = 0; style < 4; ++style) {
    char alternateFilename[64]{};
    char alternateDestination[256]{};
    const char* alternateFormat = std::strcmp(entries[style]->assetFormat, "ttf") == 0 ? "otf" : "ttf";
    if (!native_font_catalog_policy::makeFilename(family, style, alternateFormat, alternateFilename,
                                                  sizeof(alternateFilename))) {
      cleanupFontStages(stagedFontPaths, stagedCount);
      return false;
    }
    FontInstaller::buildFontPath(family.directory, alternateFilename, alternateDestination,
                                 sizeof(alternateDestination));
    if (!Storage.exists(alternateDestination)) continue;
    bool alreadyJournaled = false;
    for (size_t i = 0; i < journal.count; ++i) {
      if (std::strcmp(journal.entries[i].filename, alternateFilename) == 0) alreadyJournaled = true;
    }
    if (alreadyJournaled || journal.count >= font_family_transaction::kMaxFiles ||
        std::strlen(alternateFilename) > font_family_transaction::kMaxFilenameBytes) {
      cleanupFontStages(stagedFontPaths, stagedCount);
      return false;
    }
    auto& removal = journal.entries[journal.count++];
    std::memcpy(removal.filename, alternateFilename, std::strlen(alternateFilename) + 1);
    removal.hadOriginal = true;
    removal.removeOnly = true;
  }
  if (context.cancel && *context.cancel) {
    cleanupFontStages(stagedFontPaths, stagedCount);
    context.lastResult = ResourceDownload::Result::Canceled;
    return false;
  }

  const auto published = font_family_transaction::publish(familyDirectory, journal, transactionStorage);
  if (published != font_family_transaction::Result::Committed &&
      published != font_family_transaction::Result::CommittedCleanupPending) {
    if (published != font_family_transaction::Result::RecoveryRequired) cleanupFontStages(stagedFontPaths, stagedCount);
    installer.refreshRegistry();
    sdFontSystem.markRegistryDirty();
    context.lastResult = ResourceDownload::Result::InstallerRejected;
    return false;
  }
  installer.refreshRegistry();
  sdFontSystem.markRegistryDirty();
  context.lastResult = ResourceDownload::Result::Installed;
  return true;
}
#endif

}  // namespace

AssetCatalog::SequenceStatus publishVerifiedSelection(AssetCatalog::VerifiedInstallSession& session, Context& context) {
  context.lastResult = ResourceDownload::Result::InvalidMetadata;
  context.installedLanguageGeneration = 0;
  // Session authentication and the durable sequence commit bracket the exact existing installer callback.
  return session.publishAndCommit(&publishSelectedEntry, &context);
}

bool publishSelectedEntry(const AssetCatalog::Catalog& catalog, void* opaque) {
  auto* context = static_cast<Context*>(opaque);
  if (!context || !context->pipeline || !context->categoryInstallers || !context->selectedId || !context->deviceId ||
      !context->firmware || !context->pipeline->usesInstallerDispatcher(*context->categoryInstallers) ||
      catalog.schema != 2 || catalog.count == 0 || catalog.count > AssetCatalog::MAX_ENTRIES)
    return false;

  if (catalog.kind == AssetCatalog::Kind::BitmapFont) return publishSelectedBitmapFamily(catalog, opaque);
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  if (catalog.kind == AssetCatalog::Kind::NativeFont) return publishSelectedNativeFamily(catalog, opaque);
#endif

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
  request.allowedHosts = kAllowedHosts;
  request.allowedHostCount = 2;
  context->categoryInstallers->bind(catalog, *selected, context->cancel);
  const auto result = context->pipeline->installAuthorized(request, authorizer, context->cancel, context->progress,
                                                           context->progressContext);
  if (result == ResourceDownload::Result::Installed && plan.kind == ResourceDownload::Kind::Language)
    context->installedLanguageGeneration = context->categoryInstallers->installedLanguageGeneration();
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

bool publishSelectedNativeFamily(const AssetCatalog::Catalog& catalog, void* opaque) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  auto* context = static_cast<Context*>(opaque);
  if (!context || !context->pipeline || !context->categoryInstallers || !context->selectedId || !context->deviceId ||
      !context->firmware || !context->pipeline->usesInstallerDispatcher(*context->categoryInstallers) ||
      catalog.schema != 2 || catalog.kind != AssetCatalog::Kind::NativeFont || !catalog.count ||
      catalog.count > AssetCatalog::MAX_ENTRIES || context->selectedPointSizeCount != 0)
    return false;
  const auto* family = native_font_catalog_policy::familyById(context->selectedId);
  if (!family) return false;

  const AssetCatalog::Entry* faces[4]{};
  for (size_t i = 0; i < catalog.count; ++i) {
    const auto& entry = catalog.entries[i];
    const native_font_catalog_policy::Family* entryFamily = nullptr;
    uint8_t style = 0xFF;
    if (!native_font_catalog_policy::parseFaceCode(entry.code, entryFamily, style) || entryFamily != family) continue;
    if (faces[style]) return false;
    faces[style] = &entry;
  }
  for (const auto* face : faces)
    if (!face) return false;

  context->categoryInstallers->bind(catalog, *faces[0], context->cancel);
  const bool installed = installNativeFamily(*context, catalog, *family, faces);
  context->categoryInstallers->clearBinding();
  return installed;
#else
  (void)catalog;
  (void)opaque;
  return false;
#endif
}

}  // namespace VerifiedResourceInstall

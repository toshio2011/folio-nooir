#include "FontDownloadActivity.h"

#include <ArduinoJson.h>
#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <WiFi.h>
#include <esp_rom_crc.h>

#include <algorithm>
#include <array>
#include <cstring>

#include "AuthenticatedResourceInstall.h"
#include "FontFamilyTransactionStorage.h"
#include "MappedInputManager.h"
#include "ResourceDownloadAdapters.h"
#include "SdCardFontSystem.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/HttpDownloader.h"
#include "util/NativeFontCatalogPolicy.h"

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
void FontDownloadActivity::diagnosticReset() {
  diagnosticMinFree_ = 0xFFFFFFFFu;
  diagnosticMinMaxAlloc_ = 0xFFFFFFFFu;
}

void FontDownloadActivity::diagnosticRecord(const char* stage, const size_t requestedBytes, const int result,
                                            const size_t itemCount) {
  const uint32_t freeHeap = ESP.getFreeHeap();
  const uint32_t minFreeHeap = ESP.getMinFreeHeap();
  const uint32_t maxAllocHeap = ESP.getMaxAllocHeap();
  if (freeHeap < diagnosticMinFree_) diagnosticMinFree_ = freeHeap;
  if (maxAllocHeap < diagnosticMinMaxAlloc_) diagnosticMinMaxAlloc_ = maxAllocHeap;
  LOG_INF("FNDIAG", "stage=%s free=%u min=%u max=%u omin=%u omax=%u req=%u n=%u r=%d", stage, freeHeap,
          minFreeHeap, maxAllocHeap, diagnosticMinFree_, diagnosticMinMaxAlloc_,
          static_cast<unsigned>(requestedBytes), static_cast<unsigned>(itemCount), result);
}
#endif

FontDownloadActivity::FontDownloadActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           VerifiedResourceInstall::Context* installContext)
    : Activity("FontDownload", renderer, mappedInput),
      fontInstaller_(sdFontSystem.registry()),
      installContext_(installContext) {}

// --- Lifecycle ---

void FontDownloadActivity::onEnter() {
  Activity::onEnter();
  if (installContext_) {
    if (!loadVerifiedFontCatalog()) {
      state_ = ERROR;
      errorMessage_ = "Authenticated font catalog unavailable";
      requestUpdate();
      return;
    }
    state_ = FAMILY_LIST;
    selectedIndex_ = 0;
    requestUpdate();
    return;
  }
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticReset();
  diagnosticRecord("enter");
  diagnosticRecord("wifi_before");
#endif
  WiFi.mode(WIFI_STA);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("wifi_after");
#endif
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void FontDownloadActivity::onExit() {
  Activity::onExit();

  if (installContext_) return;  // The authenticated caller owns its transport.
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void FontDownloadActivity::onWifiSelectionComplete(const bool success) {
  if (!success) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("wifi_cancel", 0, -1);
#endif
    finish();
    return;
  }

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticReset();
  diagnosticRecord("wifi_ready");
#endif

  {
    RenderLock lock(*this);
    state_ = LOADING_MANIFEST;
  }
  requestUpdateAndWait();

  if (!fetchAndParseManifest()) {
    {
      RenderLock lock(*this);
      state_ = ERROR;
    }
    return;
  }

  {
    RenderLock lock(*this);
    state_ = FAMILY_LIST;
    selectedIndex_ = 0;
  }
}

bool FontDownloadActivity::loadVerifiedFontCatalog() {
  families_.clear();
  if (!installContext_->session) return false;
  const AssetCatalog::Catalog* catalog = installContext_->session->catalog();
  if (!catalog || catalog->schema != 2 || !catalog->count || catalog->count > AssetCatalog::MAX_ENTRIES ||
      (catalog->kind != AssetCatalog::Kind::BitmapFont && catalog->kind != AssetCatalog::Kind::NativeFont))
    return false;

  if (catalog->kind == AssetCatalog::Kind::NativeFont) {
    for (size_t i = 0; i < catalog->count; ++i) {
      const auto& entry = catalog->entries[i];
      const native_font_catalog_policy::Family* faceFamily = nullptr;
      uint8_t style = 0xFF;
      if (!native_font_catalog_policy::parseFaceCode(entry.code, faceFamily, style) ||
          entry.styleMask != native_font_catalog_policy::styleMask(style) || entry.minPointSize != 8 ||
          entry.maxPointSize != 22 || std::strcmp(entry.name, faceFamily->displayName) != 0 ||
          (std::strcmp(entry.assetFormat, "ttf") != 0 && std::strcmp(entry.assetFormat, "otf") != 0))
        return false;

      auto family = std::find_if(families_.begin(), families_.end(), [faceFamily](const ManifestFamily& candidate) {
        return candidate.catalogFamilyId == faceFamily->id;
      });
      if (family == families_.end()) {
        ManifestFamily value{};
        value.name = faceFamily->directory;
        value.description = faceFamily->displayName;
        value.catalogFamilyId = faceFamily->id;
        value.native = true;
        families_.push_back(std::move(value));
        family = families_.end() - 1;
      }
      if (std::any_of(family->files.begin(), family->files.end(),
                      [style](const ManifestFile& file) { return file.pointSize == style; }))
        return false;
      ManifestFile file{};
      char filename[64]{};
      if (!native_font_catalog_policy::makeFilename(*faceFamily, style, entry.assetFormat, filename, sizeof(filename)))
        return false;
      file.name = filename;
      file.sha256 = entry.sha256;
      file.assetFormat = entry.assetFormat;
      file.size = entry.bytes;
      file.pointSize = style;
      family->totalSize += entry.bytes;
      family->files.push_back(std::move(file));
    }
    for (auto& family : families_) {
      if (!family.native || family.files.size() != 4) return false;
      refreshFamilyStatus(family);
    }
    return !families_.empty();
  }

  for (size_t i = 0; i < catalog->count; ++i) {
    const auto& entry = catalog->entries[i];
    auto family = std::find_if(families_.begin(), families_.end(),
                               [&entry](const ManifestFamily& candidate) { return candidate.name == entry.code; });
    if (family == families_.end()) {
      ManifestFamily value{};
      value.name = entry.code;
      value.description = entry.name;
      value.catalogFamilyId = entry.code;
      families_.push_back(std::move(value));
      family = families_.end() - 1;
    }
    if (std::find(family->availablePointSizes.begin(), family->availablePointSizes.end(), entry.pointSize) !=
        family->availablePointSizes.end())
      return false;
    family->availablePointSizes.push_back(entry.pointSize);
    family->totalSize += entry.bytes;
    ManifestFile file{};
    file.name = entry.code + std::string("_") + std::to_string(entry.pointSize) + ".cpfont";
    file.sha256 = entry.sha256;
    file.assetFormat = entry.assetFormat;
    file.size = entry.bytes;
    file.pointSize = entry.pointSize;
    family->files.push_back(std::move(file));
  }
  for (auto& family : families_) {
    std::sort(family.availablePointSizes.begin(), family.availablePointSizes.end());
    refreshFamilyStatus(family);
  }
  return !families_.empty();
}

void FontDownloadActivity::verifiedDownloadProgress(void* context, const uint32_t receivedBytes,
                                                    const uint32_t totalBytes) {
  auto* self = static_cast<FontDownloadActivity*>(context);
  if (!self) return;
  self->fileProgress_ = receivedBytes;
  self->fileTotal_ = totalBytes;
  if (self->mappedInput.isPressed(MappedInputManager::Button::Back)) self->cancelRequested_ = true;
  const unsigned long now = millis();
  if (now - self->lastProgressRenderMs_ >= 300 || receivedBytes >= totalBytes) {
    self->lastProgressRenderMs_ = now;
    self->requestUpdateAndWait();
  }
}

// --- Manifest fetching ---

bool FontDownloadActivity::fetchAndParseManifest() {
  // Download manifest to a temp file on SD card to avoid holding both
  // TLS buffers and the full JSON string in RAM simultaneously.
  static constexpr const char* MANIFEST_TMP = "/fonts_manifest.tmp";

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("manifest_begin");
#endif

  if (std::string(FONT_MANIFEST_URL).rfind("https://", 0) != 0) {
    LOG_ERR("FONT", "Manifest URL must use HTTPS");
    errorMessage_ = "Invalid font manifest URL";
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("manifest_url", 0, -1);
#endif
    return false;
  }

  if (auto* fcm = renderer.getFontCacheManager()) {
    fcm->releaseSdFontCaches();
  }
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("manifest_caches");
#endif
  const bool manifestLowFree = ESP.getFreeHeap() < HttpDownloader::MIN_TLS_FREE_HEAP;
  const bool manifestLowBlock = ESP.getMaxAllocHeap() < HttpDownloader::MIN_TLS_MAX_ALLOC;
  if (manifestLowFree || manifestLowBlock) {
    LOG_ERR("FONT", "Low heap for manifest (%u free, %u max block)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    errorMessage_ = tr(STR_MEMORY_ERROR);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord(manifestLowFree ? (manifestLowBlock ? "manifest_gate_both" : "manifest_gate_free")
                                     : "manifest_gate_block",
                     manifestLowFree ? HttpDownloader::MIN_TLS_FREE_HEAP : HttpDownloader::MIN_TLS_MAX_ALLOC, -1);
#endif
    return false;
  }

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("manifest_http");
#endif
  auto result = HttpDownloader::downloadToFile(FONT_MANIFEST_URL, MANIFEST_TMP, nullptr);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("manifest_done", 0, result);
#endif
  if (result != HttpDownloader::OK) {
    LOG_ERR("FONT", "Failed to fetch manifest from %s", FONT_MANIFEST_URL);
    errorMessage_ = "Failed to fetch font list";
    Storage.remove(MANIFEST_TMP);
    return false;
  }

  // HTTP client is now closed — TLS buffers freed. Parse JSON from file.
  HalFile manifestFile;
  if (!Storage.openFileForRead("FONT", MANIFEST_TMP, manifestFile)) {
    LOG_ERR("FONT", "Failed to open temp manifest");
    Storage.remove(MANIFEST_TMP);
    errorMessage_ = "Failed to read font list";
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("manifest_open", 0, -1);
#endif
    return false;
  }

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("manifest_parse");
#endif
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, manifestFile);
  manifestFile.close();
  Storage.remove(MANIFEST_TMP);

  if (err) {
    LOG_ERR("FONT", "Manifest parse error: %s", err.c_str());
    errorMessage_ = "Invalid font manifest";
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("manifest_json", 0, -1);
#endif
    return false;
  }

  int version = doc["version"] | 0;
  if (version != FONTS_MANIFEST_VERSION) {
    LOG_ERR("FONT", "Unsupported manifest version: %d", version);
    errorMessage_ = "Unsupported manifest version";
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("manifest_version", 0, -1);
#endif
    return false;
  }

  baseUrl_ = doc["baseUrl"] | "";
  if (baseUrl_.rfind("https://", 0) != 0) {
    LOG_ERR("FONT", "Manifest asset base URL must use HTTPS");
    errorMessage_ = "Invalid font manifest";
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("manifest_base", 0, -1);
#endif
    return false;
  }
  families_.clear();
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("manifest_model");
#endif
  // A retry rebuilds the catalog from scratch. Release capacities from a
  // failed/previous model before the new JSON tree and strings are created.
  std::vector<ManifestFamily>().swap(families_);
  fontInstaller_.refreshRegistry();

  JsonArray familiesArr = doc["families"].as<JsonArray>();
  families_.reserve(familiesArr.size());

  for (JsonObject fObj : familiesArr) {
    ManifestFamily family;
    family.name = fObj["name"] | "";
    family.description = fObj["description"] | "";
    if (!FontInstaller::isValidFamilyName(family.name.c_str())) {
      errorMessage_ = "Invalid font manifest";
      return false;
    }

    // The file count is known from the parsed manifest; reserve it once so
    // repeated vector growth does not leave stale allocation holes behind.
    const JsonArray filesArr = fObj["files"].as<JsonArray>();
    if (filesArr.size() == 0 || filesArr.size() > font_family_transaction::kMaxFiles) {
      errorMessage_ = "Font manifest family is too large";
      return false;
    }
    family.files.reserve(filesArr.size());

    family.totalSize = 0;
    for (JsonObject fileObj : filesArr) {
      ManifestFile file;
      file.name = fileObj["name"] | "";
      file.size = fileObj["size"] | 0;
      if (!FontInstaller::isValidCpfontFilename(file.name.c_str()) ||
          !font_family_transaction::validFilename(file.name.c_str()) || file.size == 0) {
        errorMessage_ = "Invalid font manifest";
        return false;
      }
      for (const auto& prior : family.files) {
        if (prior.name == file.name) {
          errorMessage_ = "Invalid font manifest";
          return false;
        }
      }
      file.pointSize = font_catalog_size_selection::pointSizeFromFilename(file.name);
      if (file.pointSize == 0) {
        errorMessage_ = "Unsupported font size in manifest";
        return false;
      }
      font_catalog_size_selection::appendAvailablePointSize(family.availablePointSizes, file.pointSize);

      if (!fileObj["crc32"].is<uint32_t>()) {
        LOG_ERR("FONT", "Malformed manifest file entry: missing or invalid crc32 for %s", file.name.c_str());
        errorMessage_ = "Invalid font manifest";
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
        diagnosticRecord("manifest_crc", 0, -1);
#endif
        return false;
      }
      file.crc32 = fileObj["crc32"].as<uint32_t>();

      family.totalSize += file.size;
      family.files.push_back(std::move(file));
    }

    refreshFamilyStatus(family);

    families_.push_back(std::move(family));
  }

  LOG_DBG("FONT", "Manifest loaded: %zu families", families_.size());
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("manifest_ready", 0, 0, families_.size());
#endif
  return true;
}

// --- Download ---

void FontDownloadActivity::downloadAll() {
  cancelRequested_ = false;
  for (size_t i = 0; i < families_.size(); i++) {
    if (families_[i].installed) continue;
    downloadFamily(families_[i]);
    if (state_ == ERROR || cancelRequested_) return;
  }

  {
    RenderLock lock(*this);
    state_ = COMPLETE;
  }
}

void FontDownloadActivity::updateAll() {
  cancelRequested_ = false;
  for (size_t i = 0; i < families_.size(); i++) {
    if (!families_[i].hasUpdate) continue;
    downloadFamily(families_[i]);
    if (state_ == ERROR || cancelRequested_) return;
  }

  {
    RenderLock lock(*this);
    state_ = COMPLETE;
  }
}

bool FontDownloadActivity::showDownloadAllRow() const {
  for (const auto& f : families_) {
    if (!f.installed) return true;
  }
  return false;
}

bool FontDownloadActivity::showUpdateAllRow() const {
  for (const auto& f : families_) {
    if (f.hasUpdate) return true;
  }
  return false;
}

int FontDownloadActivity::specialRowCount() const {
  return (showDownloadAllRow() ? 1 : 0) + (showUpdateAllRow() ? 1 : 0);
}

bool FontDownloadActivity::isDownloadAllRow(int index) const { return showDownloadAllRow() && index == 0; }

bool FontDownloadActivity::isUpdateAllRow(int index) const {
  return showUpdateAllRow() && index == (showDownloadAllRow() ? 1 : 0);
}

int FontDownloadActivity::listItemCount() const {
  return families_.empty() ? 0 : static_cast<int>(families_.size()) + specialRowCount();
}

size_t FontDownloadActivity::totalDownloadSize() const {
  size_t total = 0;
  for (const auto& f : families_) {
    if (!f.installed) total += f.totalSize;
  }
  return total;
}

size_t FontDownloadActivity::totalUpdateSize() const {
  size_t total = 0;
  for (const auto& f : families_) {
    if (f.hasUpdate) total += f.totalSize;
  }
  return total;
}

// Standard CRC32 matching zlib/Python zlib.crc32().
bool FontDownloadActivity::computeFileCrc32(const char* path, uint32_t& outCrc) {
  HalFile f;
  if (!Storage.openFileForRead("FONT", path, f)) {
    return false;
  }
  constexpr size_t BUF_SIZE = 128;
  uint8_t buf[BUF_SIZE];
  uint32_t crc = 0;
  while (f.available()) {
    const int n = f.read(buf, BUF_SIZE);
    if (n <= 0) break;
    crc = esp_rom_crc32_le(crc, buf, static_cast<uint32_t>(n));
  }
  outCrc = crc;
  f.close();
  return true;
}

bool FontDownloadActivity::computeFileSha256(const char* path, char outputHex[65]) {
  if (!path || !outputHex) return false;
  HalFile file;
  if (!Storage.openFileForRead("FONT", path, file)) return false;
  ResourceDownload::PlatformSha256 digest;
  if (!digest.begin()) {
    file.close();
    return false;
  }
  uint8_t buffer[512];
  const uint64_t expected = file.fileSize64();
  uint64_t consumed = 0;
  bool ok = expected != 0;
  while (ok && consumed < expected) {
    const size_t request =
        expected - consumed < sizeof(buffer) ? static_cast<size_t>(expected - consumed) : sizeof(buffer);
    const int received = file.read(buffer, request);
    ok = received == static_cast<int>(request) && digest.update(buffer, request);
    consumed += ok ? request : 0;
  }
  file.close();
  return ok && consumed == expected && digest.finish(outputHex);
}

void FontDownloadActivity::refreshFamilyStatus(ManifestFamily& family) {
  family.installed = fontInstaller_.isFamilyInstalled(family.name.c_str());
  family.hasUpdate = false;
  if (!family.installed) return;
  for (const auto& file : family.files) {
    char path[128];
    FontInstaller::buildFontPath(family.name.c_str(), file.name.c_str(), path, sizeof(path));
    HalFile installed;
    if (!Storage.openFileForRead("FONT", path, installed)) {
      family.hasUpdate = true;
      return;
    }
    const size_t actualSize = installed.fileSize();
    installed.close();
    uint32_t actualCrc = 0;
    char actualSha256[65]{};
    const bool matches = family.native
                             ? computeFileSha256(path, actualSha256) && actualSha256[0] && file.sha256 == actualSha256
                             : computeFileCrc32(path, actualCrc) && actualCrc == file.crc32;
    if (actualSize != file.size || !matches) {
      family.hasUpdate = true;
      return;
    }
  }
}

void FontDownloadActivity::downloadFamily(ManifestFamily& family, const uint8_t pointSize) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticReset();
  diagnosticRecord("family_begin", 0, 0, family.files.size());
#endif
  {
    RenderLock lock(*this);
    state_ = DOWNLOADING;
    downloadingFamilyIndex_ = static_cast<int>(&family - families_.data());
    downloadingPointSize_ = pointSize;
    fileProgress_ = 0;
    fileTotal_ = 0;
    currentFileTotal_ = 0;
    for (const auto& file : family.files) {
      if (pointSize == 0 || file.pointSize == pointSize) ++currentFileTotal_;
    }
    cancelRequested_ = false;
  }
  requestUpdateAndWait();

  if (installContext_) {
    if (installContext_->session && installContext_->session->catalog() &&
        installContext_->session->catalog()->kind == AssetCatalog::Kind::NativeFont) {
      const auto previousCancel = installContext_->cancel;
      const auto previousProgress = installContext_->progress;
      void* const previousProgressContext = installContext_->progressContext;
      const char* const previousSelectedId = installContext_->selectedId;
      const uint8_t* const previousSelectedPointSizes = installContext_->selectedPointSizes;
      const size_t previousSelectedPointSizeCount = installContext_->selectedPointSizeCount;
      installContext_->cancel = &cancelRequested_;
      installContext_->progress = &FontDownloadActivity::verifiedDownloadProgress;
      installContext_->progressContext = this;
      installContext_->selectedId = family.catalogFamilyId.c_str();
      installContext_->selectedPointSizes = nullptr;
      installContext_->selectedPointSizeCount = 0;
      const auto result =
          VerifiedResourceInstall::publishVerifiedSelection(*installContext_->session, *installContext_);
      installContext_->selectedId = previousSelectedId;
      installContext_->selectedPointSizes = previousSelectedPointSizes;
      installContext_->selectedPointSizeCount = previousSelectedPointSizeCount;
      installContext_->cancel = previousCancel;
      installContext_->progress = previousProgress;
      installContext_->progressContext = previousProgressContext;
      if (result == AssetCatalog::SequenceStatus::Ok) {
        fontInstaller_.refreshRegistry();
        sdFontSystem.markRegistryDirty();
        refreshFamilyStatus(family);
        state_ = COMPLETE;
      } else {
        state_ = ERROR;
        errorMessage_ = cancelRequested_ ? tr(STR_CANCEL) : tr(STR_UPDATE_FAILED);
      }
      requestUpdate();
      return;
    }
    size_t selectedCount = 0;
    for (const uint8_t available : family.availablePointSizes) {
      if (pointSize == 0 || pointSize == available) {
        if (selectedCount >= 16) {
          state_ = ERROR;
          errorMessage_ = "Too many font sizes selected";
          requestUpdate();
          return;
        }
        selectedVerifiedPointSizes_[selectedCount++] = available;
      }
    }
    if (!selectedCount || !installContext_->session) {
      state_ = ERROR;
      errorMessage_ = "Authenticated font selection unavailable";
      requestUpdate();
      return;
    }
    const auto previousCancel = installContext_->cancel;
    const auto previousProgress = installContext_->progress;
    void* const previousProgressContext = installContext_->progressContext;
    installContext_->cancel = &cancelRequested_;
    installContext_->progress = &FontDownloadActivity::verifiedDownloadProgress;
    installContext_->progressContext = this;
    const char* const previousSelectedId = installContext_->selectedId;
    const uint8_t* const previousSelectedPointSizes = installContext_->selectedPointSizes;
    const size_t previousSelectedPointSizeCount = installContext_->selectedPointSizeCount;
    installContext_->selectedId = family.name.c_str();
    installContext_->selectedPointSizes = selectedVerifiedPointSizes_;
    installContext_->selectedPointSizeCount = selectedCount;
    const auto result = VerifiedResourceInstall::publishVerifiedSelection(*installContext_->session, *installContext_);
    installContext_->selectedId = previousSelectedId;
    installContext_->selectedPointSizes = previousSelectedPointSizes;
    installContext_->selectedPointSizeCount = previousSelectedPointSizeCount;
    installContext_->cancel = previousCancel;
    installContext_->progress = previousProgress;
    installContext_->progressContext = previousProgressContext;
    if (result == AssetCatalog::SequenceStatus::Ok) {
      fontInstaller_.refreshRegistry();
      sdFontSystem.markRegistryDirty();
      refreshFamilyStatus(family);
      state_ = COMPLETE;
    } else {
      state_ = ERROR;
      errorMessage_ = cancelRequested_ ? tr(STR_CANCEL) : tr(STR_UPDATE_FAILED);
    }
    requestUpdate();
    return;
  }

  // Rebuildable SD-font glyph caches can hold enough heap to starve the next
  // wolfSSL session. They are repopulated on demand after the download.
  if (auto* fcm = renderer.getFontCacheManager()) {
    fcm->releaseSdFontCaches();
  }
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("family_caches", 0, 0, family.files.size());
#endif
  const bool familyLowFree = ESP.getFreeHeap() < HttpDownloader::MIN_TLS_FREE_HEAP;
  const bool familyLowBlock = ESP.getMaxAllocHeap() < HttpDownloader::MIN_TLS_MAX_ALLOC;
  if (familyLowFree || familyLowBlock) {
    LOG_ERR("FONT", "Low heap for download (%u free, %u max block)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    RenderLock lock(*this);
    state_ = ERROR;
    errorMessage_ = tr(STR_MEMORY_ERROR);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord(familyLowFree ? (familyLowBlock ? "family_gate_both" : "family_gate_free") : "family_gate_block",
                     familyLowFree ? HttpDownloader::MIN_TLS_FREE_HEAP : HttpDownloader::MIN_TLS_MAX_ALLOC, -1,
                     family.files.size());
#endif
    return;
  }

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("family_dir");
#endif
  if (!fontInstaller_.ensureFamilyDir(family.name.c_str())) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("family_dir_fail", 0, -1);
#endif
    RenderLock lock(*this);
    state_ = ERROR;
    errorMessage_ = "Failed to create font directory";
    return;
  }

  font_family_transaction::StorageOps transactionStorage;
  auto selected = [pointSize](const ManifestFile& file) { return pointSize == 0 || file.pointSize == pointSize; };
  auto makePaths = [&family](const ManifestFile& file, char* destPath, char* stagedPath) {
    FontInstaller::buildFontPath(family.name.c_str(), file.name.c_str(), destPath, 256);
    snprintf(stagedPath, 272, "%s.part", destPath);
  };
  auto cleanupStages = [&]() {
    for (const auto& file : family.files) {
      if (!selected(file)) continue;
      char destPath[256], stagedPath[272];
      makePaths(file, destPath, stagedPath);
      Storage.remove(stagedPath);
    }
  };
  char familyDirectory[160];
  const char* familyRoot = SdCardFontRegistry::findFamilyRoot(family.name.c_str());
  if (!familyRoot) familyRoot = SdCardFontRegistry::defaultWriteRoot();
  const int directoryLength =
      snprintf(familyDirectory, sizeof(familyDirectory), "%s/%s", familyRoot, family.name.c_str());
  if (directoryLength <= 0 || static_cast<size_t>(directoryLength) >= sizeof(familyDirectory)) {
    RenderLock lock(*this);
    state_ = ERROR;
    errorMessage_ = "Invalid font directory";
    return;
  }
  const auto previousTransaction = font_family_transaction::recover(familyDirectory, transactionStorage);
  if (previousTransaction == font_family_transaction::Result::Failed ||
      previousTransaction == font_family_transaction::Result::RecoveryRequired ||
      !transactionStorage.cleanupOrphanBackups(familyDirectory)) {
    fontInstaller_.refreshRegistry();
    RenderLock lock(*this);
    state_ = ERROR;
    errorMessage_ = "Could not recover installed font family";
    return;
  }

  std::array<bool, font_family_transaction::kMaxFiles> hadOriginal{};
  // Download and validate the complete requested selection before changing
  // any installed face, so a failed transfer leaves the previous font intact.
  for (size_t i = 0; i < family.files.size(); i++) {
    const auto& file = family.files[i];
    if (!selected(file)) continue;

    {
      RenderLock lock(*this);
      fileProgress_ = 0;
      fileTotal_ = file.size;
    }
    requestUpdateAndWait();

    char destPath[256], stagedPath[272];
    makePaths(file, destPath, stagedPath);
    HalFile existing;
    hadOriginal[i] = Storage.openFileForRead("FONT", destPath, existing);
    if (hadOriginal[i]) existing.close();

    std::string url = baseUrl_ + file.name;
    Storage.remove(stagedPath);

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("asset_begin", file.size, 0, i);
    diagnosticRecord("asset_http");
#endif
    auto result = HttpDownloader::downloadToFile(
        url, stagedPath,
        [this](size_t downloaded, size_t total) {
          fileProgress_ = downloaded;
          fileTotal_ = total;
          mappedInput.update();
          if (mappedInput.isPressed(MappedInputManager::Button::Back) ||
              mappedInput.wasPressed(MappedInputManager::Button::Back)) {
            cancelRequested_ = true;
          }
          requestUpdate(true);
        },
        &cancelRequested_, "", "", /*downgradeRedirectsToHttp=*/false);

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("asset_done", file.size, result, i);
#endif

    if (result == HttpDownloader::ABORTED) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
      diagnosticRecord("asset_abort", file.size, -1, i);
#endif
      cleanupStages();
      fontInstaller_.refreshRegistry();
      sdFontSystem.markRegistryDirty();
      refreshFamilyStatus(family);
      {
        RenderLock lock(*this);
        state_ = FAMILY_LIST;
      }
      return;
    }

    if (result != HttpDownloader::OK) {
      LOG_ERR("FONT", "Download failed: %s (%d)", file.name.c_str(), result);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
      diagnosticRecord("asset_fail", file.size, result, i);
#endif
      cleanupStages();
      fontInstaller_.refreshRegistry();
      sdFontSystem.markRegistryDirty();
      refreshFamilyStatus(family);
      RenderLock lock(*this);
      state_ = ERROR;
      errorMessage_ = "Download failed: " + file.name;
      return;
    }

    HalFile stagedFile;
    if (!Storage.openFileForRead("FONT", stagedPath, stagedFile) || stagedFile.fileSize() != file.size) {
      stagedFile.close();
      cleanupStages();
      fontInstaller_.refreshRegistry();
      sdFontSystem.markRegistryDirty();
      refreshFamilyStatus(family);
      RenderLock lock(*this);
      state_ = ERROR;
      errorMessage_ = "Font size mismatch: " + file.name;
      return;
    }
    stagedFile.close();

    uint32_t actualCrc = 0;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("asset_crc", file.size);
#endif
    if (!computeFileCrc32(stagedPath, actualCrc)) {
      LOG_ERR("FONT", "Failed to open staged file for CRC check: %s", stagedPath);
      cleanupStages();
      fontInstaller_.refreshRegistry();
      sdFontSystem.markRegistryDirty();
      refreshFamilyStatus(family);
      RenderLock lock(*this);
      state_ = ERROR;
      errorMessage_ = "Failed to compute checksum: " + file.name;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
      diagnosticRecord("crc_fail", file.size, -1, i);
#endif
      return;
    }
    if (actualCrc != file.crc32) {
      LOG_ERR("FONT", "CRC32 mismatch for %s: got %08x expected %08x", file.name.c_str(), actualCrc, file.crc32);
      cleanupStages();
      fontInstaller_.refreshRegistry();
      sdFontSystem.markRegistryDirty();
      refreshFamilyStatus(family);
      RenderLock lock(*this);
      state_ = ERROR;
      errorMessage_ = "Checksum mismatch: " + file.name;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
      diagnosticRecord("crc_mismatch", file.size, -1, i);
#endif
      return;
    }
    LOG_DBG("FONT", "Downloaded %s (size=%zu crc32=%08x)", file.name.c_str(), file.size, actualCrc);

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    diagnosticRecord("asset_cpfont", file.size, 0, i);
#endif
    if (!fontInstaller_.validateCpfontFile(stagedPath)) {
      LOG_ERR("FONT", "Invalid .cpfont: %s", stagedPath);
      cleanupStages();
      fontInstaller_.refreshRegistry();
      sdFontSystem.markRegistryDirty();
      refreshFamilyStatus(family);
      RenderLock lock(*this);
      state_ = ERROR;
      errorMessage_ = "Invalid font file: " + file.name;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
      diagnosticRecord("cpfont_fail", file.size, -1, i);
#endif
      return;
    }
    currentFileIndex_++;
  }

  if (cancelRequested_) {
    cleanupStages();
    refreshFamilyStatus(family);
    RenderLock lock(*this);
    state_ = FAMILY_LIST;
    return;
  }

  font_family_transaction::Journal journal;
  for (size_t i = 0; i < family.files.size(); ++i) {
    const auto& file = family.files[i];
    if (!selected(file)) continue;
    auto& entry = journal.entries[journal.count++];
    std::memcpy(entry.filename, file.name.c_str(), file.name.size() + 1);
    entry.hadOriginal = hadOriginal[i];
  }
  const auto publication = font_family_transaction::publish(familyDirectory, journal, transactionStorage);
  if (publication != font_family_transaction::Result::Committed &&
      publication != font_family_transaction::Result::CommittedCleanupPending) {
    cleanupStages();
    fontInstaller_.refreshRegistry();
    sdFontSystem.markRegistryDirty();
    refreshFamilyStatus(family);
    RenderLock lock(*this);
    state_ = ERROR;
    errorMessage_ = publication == font_family_transaction::Result::RecoveryRequired
                        ? "Font recovery required; installed family hidden until restart"
                        : "Could not publish font family";
    return;
  }

  fontInstaller_.refreshRegistry();
  // The UI font may have been replaced in place. Force the system-owned
  // registry refresh and staged UI reload after this exclusive download view.
  sdFontSystem.markRegistryDirty();
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("font_refresh", 0, 0, family.files.size());
#endif
  refreshFamilyStatus(family);

  {
    RenderLock lock(*this);
    state_ = COMPLETE;
  }
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticRecord("family_done", 0, 0, family.files.size());
#endif
}

void FontDownloadActivity::promptDeleteSelectedFamily() {
  const int pendingDeleteFamilyIndex = familyIndexFromList(selectedIndex_);
  if (pendingDeleteFamilyIndex < 0 || pendingDeleteFamilyIndex >= static_cast<int>(families_.size())) {
    return;
  }

  std::string heading = tr(STR_DELETE);
  const auto& family = families_[pendingDeleteFamilyIndex];
  std::string body = family.name;
  startActivityForResult(std::make_unique<ConfirmationActivity>(renderer, mappedInput, heading, body),
                         [this](const ActivityResult& result) { onDeleteConfirmationResult(result); });
}

void FontDownloadActivity::onDeleteConfirmationResult(const ActivityResult& result) {
  if (result.isCancelled) {
    requestUpdate();
    return;
  }

  auto& family = families_[familyIndexFromList(selectedIndex_)];

  if (fontInstaller_.deleteFamily(family.name.c_str()) != FontInstaller::Error::OK) {
    RenderLock lock(*this);
    state_ = ERROR;
    errorMessage_ = "Failed to delete font";
  } else {
    fontInstaller_.refreshRegistry();
    sdFontSystem.markRegistryDirty();
    family.installed = false;
    family.hasUpdate = false;
  }

  requestUpdate();
}

bool FontDownloadActivity::isSelectedFamilyDeletable() const {
  if (isDownloadAllRow(selectedIndex_) || isUpdateAllRow(selectedIndex_)) return false;
  if (selectedIndex_ < specialRowCount() || selectedIndex_ >= listItemCount()) return false;
  const auto& family = families_[familyIndexFromList(selectedIndex_)];
  return family.installed && !family.hasUpdate;
}

// --- Input handling ---

void FontDownloadActivity::loop() {
  if (state_ == FAMILY_LIST) {
    auto activateSelected = [this] {
      if (families_.empty()) return;
      if (isDownloadAllRow(selectedIndex_)) {
        currentFileIndex_ = 0;
        currentFileTotal_ = 0;
        for (const auto& f : families_) {
          if (!f.installed) currentFileTotal_ += f.files.size();
        }
        downloadAll();
      } else if (isUpdateAllRow(selectedIndex_)) {
        currentFileIndex_ = 0;
        currentFileTotal_ = 0;
        for (const auto& f : families_) {
          if (f.hasUpdate) currentFileTotal_ += f.files.size();
        }
        updateAll();
      } else {
        auto& family = families_[familyIndexFromList(selectedIndex_)];
        if (!family.installed || family.hasUpdate) {
          if (family.native) {
            downloadFamily(family);
            return;
          }
          selectedFamilyForSize_ = familyIndexFromList(selectedIndex_);
          selectedIndex_ = 0;
          state_ = SIZE_SELECT;
          requestUpdate();
          return;
        } else {
          promptDeleteSelectedFamily();
          return;
        }
      }
      requestUpdateAndWait();
    };

    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
      return;
    }

    const int listSize = listItemCount();
    const int pageItems = UITheme::getNumberOfItemsPerPage(renderer, true, false, true, false);

    if (!families_.empty()) {
      const auto& metrics = UITheme::getInstance().getMetrics();
      const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
      const int contentHeight =
          renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
      switch (handleListTouch(selectedIndex_, listSize, contentTop, contentHeight, true)) {
        case ListTouchResult::Activated:
          activateSelected();
          return;
        case ListTouchResult::Consumed:
          return;
        case ListTouchResult::None:
          break;
      }

      const auto swipe = mappedInput.wasSwipe();
      if (swipe == MappedInputManager::SwipeDir::Up) {
        selectedIndex_ = ButtonNavigator::nextPageIndex(selectedIndex_, listSize, pageItems);
        requestUpdate();
        return;
      }
      if (swipe == MappedInputManager::SwipeDir::Down) {
        selectedIndex_ = ButtonNavigator::previousPageIndex(selectedIndex_, listSize, pageItems);
        requestUpdate();
        return;
      }
    }

    buttonNavigator_.onNextRelease([this, listSize] {
      selectedIndex_ = ButtonNavigator::nextIndex(selectedIndex_, listSize);
      requestUpdate();
    });

    buttonNavigator_.onPreviousRelease([this, listSize] {
      selectedIndex_ = ButtonNavigator::previousIndex(selectedIndex_, listSize);
      requestUpdate();
    });

    buttonNavigator_.onNextContinuous([this, listSize, pageItems] {
      selectedIndex_ = ButtonNavigator::nextPageIndex(selectedIndex_, listSize, pageItems);
      requestUpdate();
    });

    buttonNavigator_.onPreviousContinuous([this, listSize, pageItems] {
      selectedIndex_ = ButtonNavigator::previousPageIndex(selectedIndex_, listSize, pageItems);
      requestUpdate();
    });

    if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
      activateSelected();
      return;
    }
  } else if (state_ == SIZE_SELECT) {
    if (selectedFamilyForSize_ < 0 || selectedFamilyForSize_ >= static_cast<int>(families_.size())) {
      state_ = FAMILY_LIST;
      requestUpdate();
      return;
    }
    auto& family = families_[selectedFamilyForSize_];
    const int optionCount = static_cast<int>(family.availablePointSizes.size()) + 1;
    const int pageItems = UITheme::getNumberOfItemsPerPage(renderer, true, false, true, false);
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      state_ = FAMILY_LIST;
      selectedIndex_ = specialRowCount() + selectedFamilyForSize_;
      selectedFamilyForSize_ = -1;
      requestUpdate();
      return;
    }
    const auto& metrics = UITheme::getInstance().getMetrics();
    const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    const int contentHeight =
        renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
    auto activateSize = [this, &family] {
      const uint8_t pointSize = selectedIndex_ == 0 ? 0 : family.availablePointSizes[selectedIndex_ - 1];
      currentFileIndex_ = 0;
      downloadFamily(family, pointSize);
      requestUpdateAndWait();
    };
    switch (handleListTouch(selectedIndex_, optionCount, contentTop, contentHeight, true)) {
      case ListTouchResult::Activated:
        activateSize();
        return;
      case ListTouchResult::Consumed:
        return;
      case ListTouchResult::None:
        break;
    }
    buttonNavigator_.onNextRelease([this, optionCount] {
      selectedIndex_ = ButtonNavigator::nextIndex(selectedIndex_, optionCount);
      requestUpdate();
    });
    buttonNavigator_.onPreviousRelease([this, optionCount] {
      selectedIndex_ = ButtonNavigator::previousIndex(selectedIndex_, optionCount);
      requestUpdate();
    });
    buttonNavigator_.onNextContinuous([this, optionCount, pageItems] {
      selectedIndex_ = ButtonNavigator::nextPageIndex(selectedIndex_, optionCount, pageItems);
      requestUpdate();
    });
    buttonNavigator_.onPreviousContinuous([this, optionCount, pageItems] {
      selectedIndex_ = ButtonNavigator::previousPageIndex(selectedIndex_, optionCount, pageItems);
      requestUpdate();
    });
    if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
      activateSize();
      return;
    }
  } else if (state_ == COMPLETE) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back) ||
        mappedInput.wasPressed(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
      {
        RenderLock lock(*this);
        state_ = FAMILY_LIST;
        if (selectedFamilyForSize_ >= 0) {
          selectedIndex_ = specialRowCount() + selectedFamilyForSize_;
          selectedFamilyForSize_ = -1;
        }
      }
      requestUpdate();
    }
  } else if (state_ == ERROR) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      {
        RenderLock lock(*this);
        state_ = FAMILY_LIST;
        selectedIndex_ = specialRowCount() + downloadingFamilyIndex_;
        selectedFamilyForSize_ = -1;
      }
      requestUpdate();
    } else if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
      if (downloadingFamilyIndex_ >= 0 && downloadingFamilyIndex_ < static_cast<int>(families_.size())) {
        downloadFamily(families_[downloadingFamilyIndex_], downloadingPointSize_);
        requestUpdateAndWait();
        return;
      } else {
        {
          RenderLock lock(*this);
          state_ = FAMILY_LIST;
        }
        requestUpdate();
      }
    } else {
      int x = 0;
      int y = 0;
      if (mappedInput.wasScreenTapped(x, y)) {
        if (downloadingFamilyIndex_ >= 0 && downloadingFamilyIndex_ < static_cast<int>(families_.size())) {
          downloadFamily(families_[downloadingFamilyIndex_], downloadingPointSize_);
          requestUpdateAndWait();
          return;
        }
        {
          RenderLock lock(*this);
          state_ = FAMILY_LIST;
        }
        requestUpdate();
      }
    }
  }
}

// --- Rendering ---

std::string FontDownloadActivity::formatSize(size_t bytes) {
  char buf[32];
  if (bytes >= 1024 * 1024) {
    snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
  } else if (bytes >= 1024) {
    snprintf(buf, sizeof(buf), "%.0f KB", static_cast<double>(bytes) / 1024.0);
  } else {
    snprintf(buf, sizeof(buf), "%zu B", bytes);
  }
  return buf;
}

void FontDownloadActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_FONT_BROWSER));

  const auto lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const auto contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const auto centerY = (pageHeight - lineHeight) / 2;

  if (state_ == LOADING_MANIFEST) {
    renderer.drawCenteredText(UI_10_FONT_ID, centerY, tr(STR_LOADING_FONT_LIST));
  } else if (state_ == FAMILY_LIST) {
    if (families_.empty()) {
      renderer.drawCenteredText(UI_10_FONT_ID, centerY, tr(STR_NO_FONTS_AVAILABLE));
      const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    } else {
      GUI.drawList(
          renderer,
          Rect{0, contentTop, pageWidth, pageHeight - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing},
          listItemCount(), selectedIndex_,
          [this](int index) -> std::string {
            if (isDownloadAllRow(index)) {
              return std::string(tr(STR_DOWNLOAD_ALL)) + " (" + formatSize(totalDownloadSize()) + ")";
            }
            if (isUpdateAllRow(index)) {
              return std::string(tr(STR_UPDATE_ALL)) + " (" + formatSize(totalUpdateSize()) + ")";
            }
            return families_[familyIndexFromList(index)].name;
          },
          [this](int index) -> std::string {
            if (isDownloadAllRow(index) || isUpdateAllRow(index)) return "";
            return families_[familyIndexFromList(index)].description;
          },
          nullptr,
          [this](int index) -> std::string {
            if (isDownloadAllRow(index) || isUpdateAllRow(index)) return "";
            const auto& f = families_[familyIndexFromList(index)];
            if (f.hasUpdate) return tr(STR_UPDATE_AVAILABLE);
            if (f.installed) return tr(STR_INSTALLED);
            return "";
          },
          true,
          [this](int index) -> bool {
            if (isDownloadAllRow(index) || isUpdateAllRow(index)) return false;
            const auto& f = families_[familyIndexFromList(index)];
            return f.installed && !f.hasUpdate;
          });

      const auto labels = mappedInput.mapLabels(tr(STR_BACK),
                                                isSelectedFamilyDeletable()      ? tr(STR_DELETE)
                                                : isUpdateAllRow(selectedIndex_) ? tr(STR_UPDATE)
                                                                                 : tr(STR_DOWNLOAD),
                                                tr(STR_DIR_UP), tr(STR_DIR_DOWN));
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    }
  } else if (state_ == SIZE_SELECT) {
    const auto& family = families_[selectedFamilyForSize_];
    GUI.drawList(
        renderer,
        Rect{0, contentTop, pageWidth, pageHeight - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing},
        static_cast<int>(family.availablePointSizes.size()) + 1, selectedIndex_,
        [this, &family](int index) -> std::string {
          if (index == 0) return "All available sizes (" + formatSize(family.totalSize) + ")";
          return std::to_string(family.availablePointSizes[index - 1]) + " pt";
        },
        [](int) -> std::string { return {}; }, nullptr, [](int) -> std::string { return {}; }, true);
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_DOWNLOAD), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state_ == DOWNLOADING) {
    const auto& family = families_[downloadingFamilyIndex_];

    std::string statusText = std::string(tr(STR_DOWNLOADING)) + " " + family.name + " (" +
                             std::to_string(currentFileIndex_ + 1) + "/" + std::to_string(currentFileTotal_) + ")";
    renderer.drawCenteredText(UI_10_FONT_ID, centerY - lineHeight, statusText.c_str());

    float progress = 0;
    if (fileTotal_ > 0) {
      progress = static_cast<float>(fileProgress_) / static_cast<float>(fileTotal_);
    }

    int barY = centerY + metrics.verticalSpacing;
    GUI.drawProgressBar(
        renderer,
        Rect{metrics.contentSidePadding, barY, pageWidth - metrics.contentSidePadding * 2, metrics.progressBarHeight},
        static_cast<int>(progress * 100), 100);

    const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state_ == COMPLETE) {
    renderer.drawCenteredText(UI_10_FONT_ID, centerY, tr(STR_FONT_INSTALLED), true, EpdFontFamily::BOLD);
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state_ == ERROR) {
    renderer.drawCenteredText(UI_10_FONT_ID, centerY - lineHeight, tr(STR_FONT_INSTALL_FAILED), true,
                              EpdFontFamily::BOLD);
    if (!errorMessage_.empty()) {
      renderer.drawCenteredText(UI_10_FONT_ID, centerY + metrics.verticalSpacing, errorMessage_.c_str());
    }
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_RETRY), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }

  renderer.displayBuffer();
}

#include "KOReaderSyncActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <WiFi.h>
#include <esp_wifi.h>

#include <algorithm>
#include <cassert>
#include <cmath>

#include "Epub/Section.h"
#include "EpubReaderUtils.h"
#include "KOReaderCredentialStore.h"
#include "KOReaderDocumentId.h"
#include "MappedInputManager.h"
#include "ReaderUtils.h"
#include "SilentRestart.h"
#include "sync/SyncIds.h"
#include "sync/SyncPending.h"
#include "sync/SyncParked.h"
#include "sync/SyncProgressFeed.h"
#include "sync/SyncSessions.h"
#include "sync/SyncStatistics.h"
#include "activities/ActivityManager.h"
#include "activities/network/WifiSelectionActivity.h"
#include "ProgressFile.h"
#include "components/UITheme.h"
#include "fontIds.h"

#ifndef NOOIR_KOSYNC_FONT_DIAGNOSTICS
#define NOOIR_KOSYNC_FONT_DIAGNOSTICS 0
#endif

namespace {
std::string calculateDocumentHashForMethod(const std::string& path, const DocumentMatchMethod method) {
  return method == DocumentMatchMethod::FILENAME ? KOReaderDocumentId::calculateFromFilename(path)
                                                 : KOReaderDocumentId::calculate(path);
}

DocumentMatchMethod alternateMatchMethod(const DocumentMatchMethod method) {
  return method == DocumentMatchMethod::FILENAME ? DocumentMatchMethod::BINARY : DocumentMatchMethod::FILENAME;
}

const char* matchMethodName(const DocumentMatchMethod method) {
  return method == DocumentMatchMethod::FILENAME ? "filename" : "binary";
}

void removeParkedPositions(const std::string& path, const std::string& primaryHash, const bool pageBased,
                           const DocumentMatchMethod primaryMethod) {
  SyncParked::remove(primaryHash);
  if (pageBased) return;
  const std::string alternateHash = calculateDocumentHashForMethod(path, alternateMatchMethod(primaryMethod));
  if (!alternateHash.empty() && alternateHash != primaryHash) SyncParked::remove(alternateHash);
}

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
void syncActivityDiagnostic(const char* stage, const int result, const KOReaderProgress& progress) {
  LOG_INF("KSDIAG", "stage=%s result=%d free=%u min=%u max=%u plen=%u pct=%.3f", stage, result, ESP.getFreeHeap(),
          ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), static_cast<unsigned>(progress.progress.size()),
          progress.percentage);
}

void syncDocumentDiagnostic(const char* stage, const DocumentMatchMethod method, const std::string& path,
                            const std::string& document) {
  const auto slash = path.rfind('/');
  std::string basename = slash == std::string::npos ? path : path.substr(slash + 1);
  const size_t originalBytes = basename.size();
  if (basename.empty()) basename = "-";
  if (basename.size() > 80) basename.resize(80);
  LOG_INF("KSDIAG", "stage=%s method=%s raw=%u name=%s nbytes=%u doc=%s", stage, matchMethodName(method),
          static_cast<unsigned>(method), basename.c_str(), static_cast<unsigned>(originalBytes), document.c_str());
}
#endif

}  // namespace

void KOReaderSyncActivity::ensureEpubLoaded() {
  if (!epub) {
    LOG_DBG("KOSync", "Loading epub for progress mapping (heap: %u)", (unsigned)ESP.getFreeHeap());
    epub = std::make_shared<Epub>(documentPath, "/.crosspoint");
    epub->setupCacheDir();
    // Load metadata only (no CSS needed for progress mapping, don't rebuild if cache is missing).
    if (!epub->load(false, true)) {
      LOG_ERR("KOSync", "Failed to load epub for progress mapping");
      epub.reset();
      return;
    }
    LOG_DBG("KOSync", "Epub loaded (heap: %u)", (unsigned)ESP.getFreeHeap());
  }
}

void KOReaderSyncActivity::saveProgressAndReturn(int spineIndex, int page) {
  if (pageBasedDocument) {
    if (page < 0 || page >= totalPagesInSpine || progressCachePath.empty()) {
      {
        RenderLock lock(*this);
        state = SYNC_FAILED;
        statusMessage = tr(STR_SAVE_PROGRESS_FAILED);
      }
      requestUpdate(true);
      return;
    }
    const uint32_t page0 = static_cast<uint32_t>(page);
    const uint8_t data[4] = {static_cast<uint8_t>(page0 & 0xFF), static_cast<uint8_t>((page0 >> 8) & 0xFF),
                             static_cast<uint8_t>((page0 >> 16) & 0xFF), static_cast<uint8_t>((page0 >> 24) & 0xFF)};
    if (!ProgressFile::writeAtomic(progressCachePath, data, sizeof(data))) {
      {
        RenderLock lock(*this);
        state = SYNC_FAILED;
        statusMessage = tr(STR_SAVE_PROGRESS_FAILED);
      }
      requestUpdate(true);
      return;
    }
    if (KOREADER_STORE.usesCrossPointSyncServer()) SyncIds::recordHex(documentPath, documentHash);
    SyncPending::clear(documentPath, SyncPending::PROGRESS_BIT);
    if (KOREADER_STORE.usesCrossPointSyncServer())
      removeParkedPositions(documentPath, documentHash, pageBasedDocument, KOREADER_STORE.getMatchMethod());
    returnToReader();
    return;
  }

  // epub is guaranteed non-null here: ensureEpubLoaded() was called in performSync() before
  // SHOWING_RESULT state is entered, and this method is only called from that state.
  assert(epub);
  if (!EpubReaderUtils::saveProgress(*epub, spineIndex, page, 0)) {
    {
      RenderLock lock(*this);
      state = SYNC_FAILED;
      statusMessage = tr(STR_SAVE_PROGRESS_FAILED);
    }
    requestUpdate(true);
    return;
  }
  if (KOREADER_STORE.usesCrossPointSyncServer()) SyncIds::recordHex(documentPath, documentHash);
  SyncPending::clear(documentPath, SyncPending::PROGRESS_BIT);
  if (KOREADER_STORE.usesCrossPointSyncServer())
    removeParkedPositions(documentPath, documentHash, pageBasedDocument, KOREADER_STORE.getMatchMethod());
  returnToReader();
}

void KOReaderSyncActivity::returnToReader() { activityManager.goToReader(documentPath); }

bool KOReaderSyncActivity::smartSyncEnabled() const {
  return KOREADER_STORE.getSyncBehavior() == KOReaderSyncBehavior::SMART;
}

void KOReaderSyncActivity::markAutoReturn() { autoReturnAt = millis() + AUTO_RETURN_DELAY_MS; }

void KOReaderSyncActivity::completeAlreadySynced() {
  if (KOREADER_STORE.usesCrossPointSyncServer()) SyncIds::recordHex(documentPath, documentHash);
  SyncPending::clear(documentPath, SyncPending::PROGRESS_BIT);
  if (KOREADER_STORE.usesCrossPointSyncServer())
    removeParkedPositions(documentPath, documentHash, pageBasedDocument, KOREADER_STORE.getMatchMethod());
  {
    RenderLock lock(*this);
    state = SYNC_COMPLETE;
  }
  markAutoReturn();
  requestUpdate(true);
}

std::string KOReaderSyncActivity::calculateDocumentId() const {
  if (pageBasedDocument) return KOReaderDocumentId::calculate(documentPath);
  return calculateDocumentHashForMethod(documentPath, KOREADER_STORE.getMatchMethod());
}

void KOReaderSyncActivity::onWifiSelectionComplete(const bool success) {
  if (!success) {
    LOG_DBG("KOSync", "WiFi connection failed, exiting");
    returnToReader();
    return;
  }

  LOG_DBG("KOSync", "WiFi connected, starting sync");

  {
    RenderLock lock(*this);
    state = SYNCING;
    statusMessage = tr(STR_SYNCING_TIME);
  }
  requestUpdate(true);

  {
    RenderLock lock(*this);
    statusMessage = tr(STR_CALC_HASH);
  }
  requestUpdate(true);

  performSync();
}

void KOReaderSyncActivity::performSync() {
  // Keep XTC/XTCH page documents isolated from filename-only IDs, which could
  // collide between unrelated volumes with the same name.
  const DocumentMatchMethod primaryMethod = pageBasedDocument ? DocumentMatchMethod::BINARY
                                                              : KOREADER_STORE.getMatchMethod();
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  diagnosticDocumentMethod = static_cast<uint8_t>(primaryMethod);
#endif
  documentHash = calculateDocumentId();
  if (documentHash.empty()) {
    {
      RenderLock lock(*this);
      state = SYNC_FAILED;
      statusMessage = tr(STR_HASH_FAILED);
    }
    requestUpdate(true);
    return;
  }
  const std::string primaryHash = documentHash;

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDocumentDiagnostic("primary_id", primaryMethod, documentPath, documentHash);
#endif

  LOG_DBG("KOSync", "Document hash (%s): %s", matchMethodName(primaryMethod), documentHash.c_str());

  if (KOREADER_STORE.getSyncStats()) {
    const auto statsResult = SyncStatistics::uploadGlobalSnapshot();
    if (statsResult != KOReaderSyncClient::OK)
      LOG_ERR("KOSync", "Global stats upload failed: %s", KOReaderSyncClient::errorString(statsResult));
    const auto sessionsResult = SyncSessions::uploadPending();
    if (sessionsResult != KOReaderSyncClient::OK)
      LOG_ERR("KOSync", "Reading-session upload failed: %s", KOReaderSyncClient::errorString(sessionsResult));
  }

  if (KOREADER_STORE.usesCrossPointSyncServer()) {
    SyncProgressFeed::PageResult pulled;
    const auto feedResult = SyncProgressFeed::pullNextPage(pulled);
    LOG_DBG("KOSync", "CrossPoint feed result=%u cursor=%u count=%u more=%u", static_cast<unsigned>(feedResult),
            static_cast<unsigned>(pulled.cursor), static_cast<unsigned>(pulled.received), pulled.more ? 1u : 0u);
    // The per-book route remains the fallback for servers without the feed and
    // for transient feed failures. Any successfully parked changes are still
    // available to this decision and to the next manual sync.
  }

  {
    RenderLock lock(*this);
    statusMessage = tr(STR_FETCH_PROGRESS);
  }
  requestUpdateAndWait();

  // Fetch remote progress. In smart mode, also probe the alternate document-id
  // method and use the furthest remote state we can find. This avoids a stale
  // local upload when another KOReader device synced the same book with a
  // different document matching method.
  auto getProgressWithParked = [](const std::string& document, KOReaderProgress& progress) {
    auto result = KOReaderSyncClient::getProgress(document, progress);
    if (KOREADER_STORE.usesCrossPointSyncServer()) {
      SyncParked::Entry parked;
      if (SyncParked::find(document, parked)) {
        KOReaderProgress parkedProgress = parked.toProgress(document);
        if (result != KOReaderSyncClient::OK || parkedProgress.timestamp > progress.timestamp) {
          progress = std::move(parkedProgress);
          result = KOReaderSyncClient::OK;
        }
      }
    }
    return result;
  };

  auto result = getProgressWithParked(documentHash, remoteProgress);
  LOG_DBG("KOSync", "Primary remote (%s): result=%d http=%d doc=%s local=%.6f remote=%.6f xpath=%s",
          matchMethodName(primaryMethod), result, KOReaderSyncClient::lastHttpCode, documentHash.c_str(),
          localProgress.percentage, remoteProgress.percentage, remoteProgress.progress.c_str());

  if (smartSyncEnabled() && !pageBasedDocument) {
    const DocumentMatchMethod altMethod = alternateMatchMethod(primaryMethod);
    const std::string altHash = calculateDocumentHashForMethod(documentPath, altMethod);
    if (!altHash.empty() && altHash != documentHash) {
      KOReaderProgress altProgress;
      const auto altResult = getProgressWithParked(altHash, altProgress);
      LOG_DBG("KOSync", "Alternate remote (%s): result=%d http=%d doc=%s local=%.6f remote=%.6f xpath=%s",
              matchMethodName(altMethod), altResult, KOReaderSyncClient::lastHttpCode, altHash.c_str(),
              localProgress.percentage, altProgress.percentage, altProgress.progress.c_str());

      if (altResult == KOReaderSyncClient::OK &&
          (result == KOReaderSyncClient::NOT_FOUND || altProgress.percentage > remoteProgress.percentage)) {
        documentHash = altHash;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
        diagnosticDocumentMethod = static_cast<uint8_t>(altMethod);
        syncDocumentDiagnostic("selected_id", altMethod, documentPath, documentHash);
#endif
        remoteProgress = std::move(altProgress);
        result = KOReaderSyncClient::OK;
      }
    }
  }

  if (result == KOReaderSyncClient::NOT_FOUND) {
    if (smartSyncEnabled() && !pageBasedDocument) {
      LOG_DBG("KOSync", "Smart sync: no remote progress found for known document hashes; uploading local %.6f",
              localProgress.percentage);
      performUpload();
      return;
    }

    // No remote progress - offer to upload
    {
      RenderLock lock(*this);
      state = NO_REMOTE_PROGRESS;
      hasRemoteProgress = false;
    }
    requestUpdate(true);
    return;
  }

  if (result != KOReaderSyncClient::OK) {
    {
      RenderLock lock(*this);
      state = SYNC_FAILED;
      statusMessage = KOReaderSyncClient::errorString(result);
    }
    requestUpdate(true);
    return;
  }

  if (pageBasedDocument) {
    const auto remotePage0 = pageFromProgress(remoteProgress.progress, static_cast<uint32_t>(totalPagesInSpine));
    if (!remotePage0.has_value()) {
      {
        RenderLock lock(*this);
        state = SYNC_FAILED;
        statusMessage = tr(STR_SYNC_FAILED_MSG);
      }
      requestUpdate(true);
      return;
    }
    remotePosition.spineIndex = 0;
    remotePosition.pageNumber = static_cast<int>(*remotePage0);
    remotePosition.totalPages = totalPagesInSpine;
    remoteProgress.percentage = static_cast<float>(*remotePage0 + 1) / static_cast<float>(totalPagesInSpine);
    hasRemoteProgress = true;
  } else {
    // Epub was released before sync to free RAM for the TLS handshake — reload it now.
    hasRemoteProgress = true;
    ensureEpubLoaded();
    if (!epub) {
      {
        RenderLock lock(*this);
        state = SYNC_FAILED;
        statusMessage = "";
      }
      requestUpdate(true);
      return;
    }

    // KOReader's XPath/percentage is portable across readers and render
    // settings, so it is authoritative. CrossPoint's rich page/paragraph data
    // is used only when the standard mapping cannot resolve a content anchor.
    SavedProgressPosition koPos = {remoteProgress.progress, remoteProgress.percentage};
    remotePosition = ProgressMapper::toCrossPoint(epub, koPos, renderer, currentSpineIndex, totalPagesInSpine);
    if (!remotePosition.hasVisibleTextOffset && remoteProgress.position.has_value()) {
      const bool sameXPath = remoteProgress.position->xpath == remoteProgress.progress;
      const auto richMapped = ProgressMapper::fromRichPosition(epub, *remoteProgress.position, renderer, sameXPath);
      if (richMapped.has_value()) {
        remotePosition = *richMapped;
      }
    }
  }

  if (smartSyncEnabled() && !pageBasedDocument) {
    static constexpr float SAME_PROGRESS_EPSILON = 0.001f;  // 0.1 percentage points
    const float delta = localProgress.percentage - remoteProgress.percentage;
    LOG_DBG("KOSync", "Smart decision: doc=%s local=%.6f remote=%.6f delta=%.6f remoteXpath=%s mapped=%d/%d",
            documentHash.c_str(), localProgress.percentage, remoteProgress.percentage, delta,
            remoteProgress.progress.c_str(), remotePosition.spineIndex, remotePosition.pageNumber);
    if (std::fabs(delta) <= SAME_PROGRESS_EPSILON) {
      completeAlreadySynced();
      return;
    }

    if (delta > 0) {
      // Alternate hashes are only probes for newer remote state. Keep uploads
      // on the user's configured matching method so its primary record heals.
      documentHash = primaryHash;
      performUpload();
      return;
    }

    saveProgressAndReturn(remotePosition.spineIndex, remotePosition.pageNumber);
    return;
  }

  // localProgress was pre-computed in EpubReaderActivity before the Epub was released.
  {
    RenderLock lock(*this);
    state = SHOWING_RESULT;

    // Default to the option that corresponds to the furthest progress
    if (localProgress.percentage > remoteProgress.percentage) {
      selectedOption = 1;  // Upload local progress
    } else {
      selectedOption = 0;  // Apply remote progress
    }
  }
  requestUpdate(true);
}

void KOReaderSyncActivity::performUpload() {
  {
    RenderLock lock(*this);
    state = UPLOADING;
    statusMessage = tr(STR_UPLOAD_PROGRESS);
  }
  requestUpdateAndWait();

  // localProgress was pre-computed in EpubReaderActivity before the Epub was released.
  KOReaderProgress progress;
  progress.document = documentHash;
  progress.progress = localProgress.xpath;
  progress.percentage = localProgress.percentage;

  // Rich CrossPoint position for crosspoint-sync servers. Generic KOReader
  // servers receive the standard fields only, keeping their payload strictly
  // protocol-compatible.
  if (!pageBasedDocument && KOREADER_STORE.usesCrossPointSyncServer()) {
    KOReaderRichPosition pos;
    const float pct = localProgress.percentage < 0.0f   ? 0.0f
                      : localProgress.percentage > 1.0f ? 1.0f
                                                        : localProgress.percentage;
    pos.pctQ = static_cast<uint32_t>(pct * 1000000.0f + 0.5f);
    pos.spineIndex = static_cast<uint16_t>(currentSpineIndex);
    pos.pageNumber = static_cast<uint16_t>(currentPage);
    pos.totalPages = static_cast<uint16_t>(totalPagesInSpine > 0 ? totalPagesInSpine : 1);
    pos.paragraphIndex = currentParagraphIndex;
    pos.xpath = localProgress.xpath;
    progress.position = std::move(pos);
  }

  // Optionally include document metadata (KOReader PR #15306)
  if (!pageBasedDocument && KOREADER_STORE.getSendMetadata()) {
    // The Epub is released before the sync network calls and is only reloaded on the
    // remote-progress path (performSync). When uploading from NO_REMOTE_PROGRESS the
    // Epub is still null, so reload it here and guard the title/author reads to avoid
    // dereferencing a null Epub. Filename is derived from the path and is always safe.
    ensureEpubLoaded();
    KOReaderMetadata meta;
    const auto lastSlash = documentPath.rfind('/');
    meta.filename = (lastSlash != std::string::npos) ? documentPath.substr(lastSlash + 1) : documentPath;
    if (epub) {
      meta.title = epub->getTitle();
      meta.authors = epub->getAuthor();
    } else {
      LOG_ERR("KOSync", "Epub unavailable for metadata; sending filename only");
    }
    progress.metadata = std::move(meta);
  }

  // Release the Epub before the network call so the TLS handshake has enough free heap
  // (consistent with the release-before-sync pattern in performSync); nothing below needs it.
  epub.reset();

  const auto result = KOReaderSyncClient::updateProgress(progress);

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  if (result == KOReaderSyncClient::OK) {
    syncDocumentDiagnostic("put_id", static_cast<DocumentMatchMethod>(diagnosticDocumentMethod), documentPath,
                           progress.document);
    KOReaderProgress roundTrip;
    syncDocumentDiagnostic("roundtrip_id", static_cast<DocumentMatchMethod>(diagnosticDocumentMethod), documentPath,
                           documentHash);
    const auto verifyResult = KOReaderSyncClient::getProgress(documentHash, roundTrip);
    syncActivityDiagnostic("roundtrip", verifyResult, verifyResult == KOReaderSyncClient::OK ? roundTrip : progress);
  }
#endif

  // Drop the radio while user reads the result; full teardown happens at silent reboot.
  esp_wifi_stop();

  if (result != KOReaderSyncClient::OK) {
    {
      RenderLock lock(*this);
      state = SYNC_FAILED;
      statusMessage = KOReaderSyncClient::errorString(result);
    }
    requestUpdate();
    return;
  }

  if (KOREADER_STORE.usesCrossPointSyncServer()) SyncIds::recordHex(documentPath, documentHash);
  SyncPending::clear(documentPath, SyncPending::PROGRESS_BIT);
  if (KOREADER_STORE.usesCrossPointSyncServer())
    removeParkedPositions(documentPath, documentHash, pageBasedDocument, KOREADER_STORE.getMatchMethod());

  {
    RenderLock lock(*this);
    state = UPLOAD_COMPLETE;
  }
  markAutoReturn();
  requestUpdate(true);
}

void KOReaderSyncActivity::onEnter() {
  Activity::onEnter();
  ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);

  if (pageBasedDocument && (totalPagesInSpine <= 0 || progressCachePath.empty())) {
    state = SYNC_FAILED;
    statusMessage = tr(STR_SYNC_FAILED_MSG);
    requestUpdate();
    return;
  }

  // Check for credentials first
  if (!KOREADER_STORE.hasCredentials()) {
    state = NO_CREDENTIALS;
    requestUpdate();
    return;
  }

  // Past this point every path uses WiFi.
  wifiActivated = true;

  // Check if already connected (e.g. from settings page auth)
  if (WiFi.status() == WL_CONNECTED) {
    LOG_DBG("KOSync", "Already connected to WiFi");
    onWifiSelectionComplete(true);
    return;
  }

  // Launch WiFi selection subactivity
  LOG_DBG("KOSync", "Launching WifiSelectionActivity...");
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void KOReaderSyncActivity::onExit() {
  Activity::onExit();

  if (wifiActivated) {
    WiFi.disconnect(false);
    delay(30);
    silentRestartToReader();
  }
}

void KOReaderSyncActivity::render(RenderLock&&) {
  renderer.clearScreen();

  auto metrics = UITheme::getInstance().getMetrics();
  Rect screen = UITheme::getInstance().getScreenSafeArea(renderer, true, false);

  GUI.drawHeader(renderer, Rect{screen.x, screen.y + metrics.topPadding, screen.width, metrics.headerHeight},
                 tr(STR_KOREADER_SYNC));

  int top = screen.y + screen.height / 2 - 40;
  if (state == NO_CREDENTIALS) {
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top, tr(STR_NO_CREDENTIALS_MSG), true,
                              EpdFontFamily::BOLD);
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top + 40, tr(STR_KOREADER_SETUP_HINT), true,
                              EpdFontFamily::BOLD);

    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == SYNCING || state == UPLOADING) {
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top, statusMessage.c_str(), true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    return;
  }

  if (state == SHOWING_RESULT) {
    // Show comparison
    top = screen.y + metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_PROGRESS_FOUND), true, EpdFontFamily::BOLD);

    if (pageBasedDocument) {
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 40, tr(STR_REMOTE_LABEL), true);
      char remotePageStr[64];
      snprintf(remotePageStr, sizeof(remotePageStr), tr(STR_PAGE_TOTAL_OVERALL_FORMAT),
               remotePosition.pageNumber + 1, totalPagesInSpine, remoteProgress.percentage * 100);
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 65, remotePageStr);
      if (!remoteProgress.device.empty()) {
        char deviceStr[64];
        snprintf(deviceStr, sizeof(deviceStr), tr(STR_DEVICE_FROM_FORMAT), remoteProgress.device.c_str());
        renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 90, deviceStr);
      }

      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 130, tr(STR_LOCAL_LABEL), true);
      char localPageStr[64];
      snprintf(localPageStr, sizeof(localPageStr), tr(STR_PAGE_TOTAL_OVERALL_FORMAT), currentPage + 1,
               totalPagesInSpine, localProgress.percentage * 100);
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 155, localPageStr);
    } else {
      // Remote chapter name requires Epub (loaded lazily in performSync before this state).
      const int remoteTocIndex = epub->getTocIndexForSpineIndex(remotePosition.spineIndex);
      const std::string remoteChapter =
          (remoteTocIndex >= 0) ? epub->getTocItem(remoteTocIndex).title
                                : (std::string(tr(STR_SECTION_PREFIX)) + std::to_string(remotePosition.spineIndex + 1));
      // Local chapter name was pre-computed before Epub was released.
      const std::string localChapter =
          !localChapterName.empty() ? localChapterName
                                    : (std::string(tr(STR_SECTION_PREFIX)) + std::to_string(currentSpineIndex + 1));

      // Remote progress - chapter and page
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 40, tr(STR_REMOTE_LABEL), true);
      char remoteChapterStr[128];
      snprintf(remoteChapterStr, sizeof(remoteChapterStr), "  %s", remoteChapter.c_str());
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 65, remoteChapterStr);
      char remotePageStr[64];
      snprintf(remotePageStr, sizeof(remotePageStr), tr(STR_PAGE_OVERALL_FORMAT), remotePosition.pageNumber + 1,
               remoteProgress.percentage * 100);
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 90, remotePageStr);

      if (!remoteProgress.device.empty()) {
        char deviceStr[64];
        snprintf(deviceStr, sizeof(deviceStr), tr(STR_DEVICE_FROM_FORMAT), remoteProgress.device.c_str());
        renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 115, deviceStr);
      }

      // Local progress - chapter and page
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 150, tr(STR_LOCAL_LABEL), true);
      char localChapterStr[128];
      snprintf(localChapterStr, sizeof(localChapterStr), "  %s", localChapter.c_str());
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 175, localChapterStr);
      char localPageStr[64];
      snprintf(localPageStr, sizeof(localPageStr), tr(STR_PAGE_TOTAL_OVERALL_FORMAT), currentPage + 1,
               totalPagesInSpine, localProgress.percentage * 100);
      renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, top + 200, localPageStr);
    }

    const int optionY = top + 230;
    const int optionHeight = 30;

    // Apply option
    if (selectedOption == 0) {
      renderer.fillRect(screen.x, optionY - 2, screen.width - 1, optionHeight);
    }
    renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, optionY, tr(STR_APPLY_REMOTE),
                      selectedOption != 0);

    // Upload option
    if (selectedOption == 1) {
      renderer.fillRect(screen.x, optionY + optionHeight - 2, screen.width - 1, optionHeight);
    }
    renderer.drawText(UI_10_FONT_ID, screen.x + metrics.contentSidePadding, optionY + optionHeight,
                      tr(STR_UPLOAD_LOCAL), selectedOption != 1);

    // Bottom button hints
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == NO_REMOTE_PROGRESS) {
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top, tr(STR_NO_REMOTE_MSG), true, EpdFontFamily::BOLD);
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top + 40, tr(STR_UPLOAD_PROMPT));

    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_UPLOAD), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == UPLOAD_COMPLETE || state == SYNC_COMPLETE) {
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top,
                              state == UPLOAD_COMPLETE ? tr(STR_UPLOAD_SUCCESS) : tr(STR_ALREADY_SYNCED), true,
                              EpdFontFamily::BOLD);

    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_DONE), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }

  if (state == SYNC_FAILED) {
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top, tr(STR_SYNC_FAILED_MSG), true, EpdFontFamily::BOLD);
    UITheme::drawCenteredText(renderer, screen, UI_10_FONT_ID, top + 40, statusMessage.c_str());

    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }
}

void KOReaderSyncActivity::loop() {
  if (state == NO_CREDENTIALS || state == SYNC_FAILED || state == UPLOAD_COMPLETE || state == SYNC_COMPLETE) {
    if (autoReturnAt != 0 && millis() >= autoReturnAt) {
      returnToReader();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
        mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      returnToReader();
    }
    return;
  }

  if (state == SHOWING_RESULT) {
    auto chooseSelected = [this] {
      if (selectedOption == 0) {
        saveProgressAndReturn(remotePosition.spineIndex, remotePosition.pageNumber);
      } else if (selectedOption == 1) {
        performUpload();
      }
    };

    {
      const auto& metrics = UITheme::getInstance().getMetrics();
      const Rect screen = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
      const int top = screen.y + metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
      constexpr int optionHeight = 30;
      int touchedOption = -1;
      const auto touch = mappedInput.rowTouch(touchedOption, top + 230 - 2, optionHeight, 2);
      if (touch == MappedInputManager::RowTouch::Down) {
        if (selectedOption != touchedOption) {
          selectedOption = touchedOption;
          requestUpdate();
        }
        return;
      }
      if (touch == MappedInputManager::RowTouch::Tap) {
        selectedOption = touchedOption;
        chooseSelected();
        return;
      }
    }

    // Navigate options
    if (mappedInput.wasReleased(MappedInputManager::Button::Up) ||
        mappedInput.wasReleased(MappedInputManager::Button::Left)) {
      selectedOption = (selectedOption + 1) % 2;  // Wrap around among 2 options
      requestUpdate();
    } else if (mappedInput.wasReleased(MappedInputManager::Button::Down) ||
               mappedInput.wasReleased(MappedInputManager::Button::Right)) {
      selectedOption = (selectedOption + 1) % 2;  // Wrap around among 2 options
      requestUpdate();
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      chooseSelected();
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      returnToReader();
    }
    return;
  }

  if (state == NO_REMOTE_PROGRESS) {
    int tx = 0;
    int ty = 0;
    if (mappedInput.wasScreenTapped(tx, ty) && ty > renderer.getScreenHeight() / 3 &&
        ty < renderer.getScreenHeight() * 2 / 3) {
      if (documentHash.empty()) {
        documentHash = calculateDocumentId();
      }
      performUpload();
      return;
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      // Calculate hash if not done yet
      if (documentHash.empty()) {
        documentHash = calculateDocumentId();
      }
      performUpload();
    }

    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      returnToReader();
    }
    return;
  }
}

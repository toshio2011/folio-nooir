#pragma once
#include <Epub.h>
#include <Epub/FootnoteEntry.h>
#include <Epub/Section.h>

#include <atomic>
#include <memory>
#include <optional>
#include <span>

#include "BookmarkEntry.h"
#include "ClippingEntry.h"
#include "EndOfBookOptions.h"
#include "EpubPageTurnQueue.h"
#include "EpubReaderMenuActivity.h"
#include "ProgressMapper.h"
#include "ReaderSettingsDrawerModel.h"
#include "StablePageCache.h"
#include "activities/Activity.h"
#include "components/LongOperationIndicator.h"
#include "util/EpubPublisherFontDeviceAdapter.h"
#include "util/EpubPublisherFontEpubAdapter.h"
#include "util/EpubPublisherFontRenderCache.h"
#include "util/ReaderRenderBudget.h"
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include "util/S3PublisherFontSession.h"
#endif

struct ReaderHighlightWord;

class EpubReaderActivity final : public Activity {
  std::shared_ptr<Epub> epub;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  S3PublisherFontSession publisherFontSession;
#endif
  // Device rendering is injected at the Reader boundary. C3 keeps the default
  // bitmap-only capability and therefore allocates no publisher-font catalog.
  epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter{};
  std::unique_ptr<epub_publisher_font_catalog::Catalog> publisherFontCatalog;
  std::unique_ptr<epub_publisher_font_catalog::EpubPublicationFontAdapter> publisherFontPublication;
  epub_publisher_font_catalog::CssRunTextContext publisherCssRenderContext{};
  epub_publisher_font_catalog::ReaderFontCacheIdentity publisherFontCacheIdentity{};
  bool publisherFontCatalogDiscovered = false;
  // Optional position supplied by the home bookmark list.  It is consumed on
  // entry after the normal progress cache is loaded, so ordinary reader opens
  // remain unchanged.
  std::optional<ProgressChangeResult> initialBookmark;
  std::unique_ptr<Section> section = nullptr;
  // Manual turns observed while the render task owns RenderLock. This stays
  // independent of EPUB page/cache state and is cleared by non-page reader
  // navigation such as menus, jumps, and exit.
  EpubPageTurnQueue pendingPageTurns;
  // Set by an intermediate render so a reversal that cancels the last queued
  // turn still gets one normal-quality repaint of the current page.
  std::atomic<bool> qualityRecoveryPending{false};
  // Optional font-independent page map. It is built only when the user selects
  // Stable Pages; Current Pages never touches this cache or changes behavior.
  StablePageCache::Index stablePageIndex;
  bool stablePagesReady = false;
  int currentSpineIndex = 0;
  int nextPageNumber = 0;
  std::optional<uint16_t> pendingPageJump;
  // Set when navigating to a footnote href with a fragment (e.g. #note1).
  // Cleared on the next render after the new section loads and resolves it to a page.
  std::string pendingAnchor;
  int pagesUntilFullRefresh = 0;
  int cachedSpineIndex = 0;
  int cachedChapterTotalPageCount = 0;
  unsigned long lastPageTurnTime = 0UL;
  unsigned long pageTurnDuration = 0UL;
  unsigned long readingSessionStartedMs = 0UL;
  uint32_t sessionPagesTurned = 0;
  // Signals that the next render should reposition within the newly loaded section
  // based on a cross-book percentage jump.
  bool pendingPercentJump = false;
  // Normalized 0.0-1.0 progress within the target spine item, computed from book percentage.
  float pendingSpineProgress = 0.0f;
  bool pendingScreenshot = false;
  bool pendingSyncSaveError = false;
  // Exit feedback: render one modal popup before the relatively expensive
  // statistics/cache cleanup, then ignore repeated exit presses until the
  // activity transition is queued.
  bool exitHomePending = false;
  uint32_t exitHomeRequestedAtMs = 0;
  bool exitPopupShown = false;
  HomeMenuItem exitHomeItem = HomeMenuItem::NONE;
  // Consecutive page-load failures. Each failure drops the section and rebuilds on the next render,
  // which recovers a transiently corrupt cache; capped so a persistently bad page can't spin forever.
  uint8_t pageLoadRetryCount = 0;
  static constexpr uint8_t MAX_PAGE_LOAD_RETRIES = 1;
  bool skipNextButtonCheck = false;  // Skip button processing for one frame after subactivity exit
  // Keep the button release that closes Reader Options from being interpreted
  // as a Back/Home action by the restored reader.
  bool readerOptionsReturnGuard = false;
  bool readerSettingsDrawerOpen = false;
  bool readerSettingsDrawerOnlyRedraw = false;
  bool readerSettingsDrawerRestoreAutoPageTurn = false;
  int readerSettingsDrawerSelected = 0;
  uint8_t readerSettingsDrawerCategory = 0;
  reader_settings_drawer::DebouncedAction readerSettingsRelayoutDebounce{
      reader_settings_drawer::SETTINGS_RELAYOUT_DEBOUNCE_MS};
  reader_settings_drawer::DebouncedAction readerSettingsSaveDebounce{
      reader_settings_drawer::SETTINGS_SAVE_DEBOUNCE_MS};
  bool automaticPageTurnActive = false;
  bool showBookmarkMessage = false;
  // "No dictionary set" popup, shown when a lookup is triggered without a configured dictionary.
  bool showDictionaryMessage = false;
  unsigned long dictionaryMessageTime = 0UL;
  bool ignoreNextConfirmRelease = false;
  bool darkShortcutFired = false;
  bool longPowerShortcutFired = false;
  bool currentPageBookmarked = false;
  // Idle-time glyph prewarm: after a page settles, scan the LIKELY next page
  // (scan mode draws nothing) and load its missing glyphs from SD during idle,
  // so the next turn's in-render prewarm is a cache hit instead of ~100 ms of
  // SD reads on the page-turn critical path. One attempt per position.
  int idlePrewarmSpine = -1;
  int idlePrewarmPage = -1;
  unsigned long lastRenderCompleteMs = 0;
  // Published by the render task only after a complete reader frame has been
  // rendered/displayed. Section construction alone is not a safe BLE restart
  // boundary because the render task may still be doing font/image work.
  std::atomic<bool> firstStableRenderComplete{false};
  bool bookmarkRemoved = false;  // true when last toggle removed (controls popup text)
  std::vector<BookmarkEntry> cachedBookmarks;
  std::vector<ClippingEntry> cachedClippings;
  // A font/line-spacing change can move a clipping to another page. Keep the
  // resolved word spans for the current page so the BW and grayscale passes
  // never repeat the text search. The vector is bounded by ClipFile's per-book
  // clipping limit and is reserved when annotations are loaded.
  struct SavedHighlightMatch {
    uint16_t firstWord = 0;
    uint16_t lastWord = 0;
    uint8_t savedStyleMask = 0;
    bool savedBold = false;
  };
  std::vector<SavedHighlightMatch> highlightMatches;
  const Page* highlightMatchPageObject = nullptr;
  int highlightMatchSpine = -1;
  int highlightMatchPage = -1;
  bool highlightLookupDone = false;
  // Enabled on entry and after typography changes. It allows content matching
  // to recover annotations whose old page number is no longer valid.
  bool allowClippingRelocation = true;
  // Tracks whether this book is currently removed from Recent Books by the
  // removeReadBooksFromRecents feature (set at End-of-Book, cleared if paged back in).
  bool recentsEntryRemoved = false;
  unsigned long bookmarkMessageTime = 0UL;
  enum class SectionFailureKind : uint8_t { None, Index, PageLoad };
  SectionFailureKind sectionFailureKind = SectionFailureKind::None;
  int failedSectionSpineIndex = -1;
  // Set when the reader is left at end-of-book and SETTINGS.moveFinishedToReadFolder is on.
  // Consumed in onExit() to relocate the finished book into /Read/.
  bool pendingReadFolderMove = false;
  // Next-book suggestion menu for the End-of-Book screen
  EndOfBookOptions endOfBookOptions;
  LongOperationIndicator longOperationIndicator;

  // Footnote support
  std::vector<FootnoteEntry> currentPageFootnotes;
  struct SavedPosition {
    int spineIndex;
    int pageNumber;
  };
  static constexpr int MAX_FOOTNOTE_DEPTH = 3;
  SavedPosition savedPositions[MAX_FOOTNOTE_DEPTH] = {};
  int footnoteDepth = 0;

  // Viewport of the last render(), captured so loop()'s lazy partial-extension start
  // builds with IDENTICAL layout parameters to the pages already rendered (a mismatch
  // would paginate differently than the partial being extended). 0 = no render yet.
  uint16_t buildViewportWidth = 0;
  uint16_t buildViewportHeight = 0;
  // Set when the lazy extension start failed, so loop() doesn't retry (and log) every
  // tick; the blocking extension in render() remains the fallback past the watermark.
  bool partialRebuildStartFailed = false;
  reader_memory::PressureTier readerMemoryPressureTier = reader_memory::PressureTier::Normal;
  bool readerCacheBudgetInitialized = false;
  uint8_t healthyReaderRenderCount = 0;
  size_t readerRenderMinFreeBytes = 0;
  size_t readerRecentMinFreeBytes = 0;
  size_t readerLargestRenderRequestBytes = 0;
  bool readerLastRenderAllocationFailed = false;
  bool readerRenderWindowPressure = false;
  bool readerRenderImageOrGrayWork = false;
  void sampleReaderFreeHeap();
  void updateReaderMemoryPressure(bool successfulRender);
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_BLE_READER_COEXISTENCE
  // A render request received while the host is being reclaimed is replayed
  // only after the centralized lifecycle reports NimBLE fully stopped.
  bool readerRenderWaitingForBleStop = false;
  bool readerRenderWaitingForBleStart = false;
  std::atomic<bool> readerSurvivalStopRequested{false};
  std::atomic<bool> readerSurvivalReturnHeld{false};
  std::atomic<uint32_t> readerSurvivalBackoffStartedMs{0};
  std::atomic<uint32_t> readerSurvivalBackoffDurationMs{0};
  uint32_t readerSurvivalLastStopMs = 0;
  uint8_t readerSurvivalRecentStopCount = 0;
  uint8_t readerSurvivalSafeRenderCount = 0;
  std::atomic<uint8_t> readerSurvivalBookStopCount{0};
  std::atomic<bool> readerSurvivalBookAdmissionBlocked{false};
  std::atomic<bool> readerSurvivalBackoffRetryBlocked{false};
  size_t cachedRenderObservedPeakBytes = 0;
  size_t cachedRenderLargestRequestThisRender = 0;
  std::atomic<size_t> cachedRenderRecentPeakBytes{0};
  std::atomic<size_t> cachedRenderRecentLargestRequestBytes{0};
  std::atomic<int> cachedRenderRecentSpine{-1};
  std::atomic<int> cachedRenderRecentPage{-1};
  std::atomic<bool> cachedRenderRecentValid{false};
  std::atomic<uint8_t> readerBlePageAwareSafeRenderCount{0};
  std::atomic<uint32_t> readerBlePageAwareLastAdmissionSignalMs{0};
  size_t cachedRenderHighlightBytes = 0;
  size_t cachedRenderStartFree = 0;
  size_t cachedRenderLowestFree = 0;
  bool cachedRenderTracking = false;
  reader_memory::RenderBudget cachedRenderBudget(size_t highlightBytes, bool pageLoaded = false) const;
  bool canUseRecentCachedPageDemand() const;
  bool hasExactRecentCachedPageDemand() const;
  bool hasKnownNextCachedPage() const;
  bool cachedRenderPreflight(size_t highlightBytes, bool pageLoaded = false);
  bool cachedRenderFinalPassPreflight(bool hasHighlights);
  static bool admitReaderFontPrewarm(void* context, size_t requiredFreeBytes, size_t requiredLargestBlock);
  void requestReaderSurvivalStop(const char* reason, bool replayRender);
  void sampleCachedRenderHeap();
  void checkReaderSurvival();
  // One cache-release attempt per explicit return generation, consumed only
  // from the idle main-loop boundary, never reset by a cached render.
  bool readerIdleFontCachesReleased = false;
  // BLE-return cleanup is one-shot for the current BLE return event. A
  // fragmented heap must not cause a cache purge before every cached page or
  // Section; a failed attempt remains deferred until BLE lifecycle changes.
  bool readerBleReturnCleanupAttempted = false;
  uint32_t readerBleReturnCleanupGeneration = 0;
  // Armed only by a cold/incomplete-section build, an image/scratch miss, or
  // the matching replay of an explicit Reader survival stop.
  // It permits one deep shared-font rescue after normal return cleanup fails,
  // never as a general cached-page purge.
  bool readerDeepCacheRescueEligible = false;
  // Diagnostic reason for the current one-shot deep-rescue arm. The value is
  // always a string literal owned by the firmware.
  const char* readerDeepCacheRescueReason = "none";
  void runBleReturnCleanupIfNeeded();
#endif
  // Cold/uncached page requests use a short event-loop phase to show the
  // loading line on the already-presented page before synchronous work starts.
  bool loadingUiPending = false;
  bool loadingUiRenderArmed = false;

  // Last position persisted by render()'s saveProgress, used to skip redundant
  // writeAtomic calls on no-op re-renders (menu/bookmark/screenshot).
  int lastSavedSpineIndex = -1;
  int lastSavedPage = -1;
  int lastSavedPageCount = -1;

  bool renderContents(std::unique_ptr<Page> page, int orientedMarginTop, int orientedMarginRight,
                      int orientedMarginBottom, int orientedMarginLeft,
                      const epub_publisher_font_catalog::CssRunTextContext* cssContext);
  bool bindPublisherFontCatalog();
  void bindPublisherFontContext(ReaderRenderSpec& spec);
  void requestPageRender(bool immediate = false);
  void renderSavedHighlights(const Page& page, int fontId, std::span<const ReaderHighlightWord> words);
  void renderStatusBar() const;
  // Pages laid out per incremental-build pump: on the render path (catching up to the page
  // being shown) and per loop() tick (background build of a large chapter). Kept small so a
  // background build chunk never noticeably delays input or a pending render.
  static constexpr int BUILD_PAGES_PER_CHUNK = 8;
  static constexpr int BACKGROUND_BUILD_PAGES_PER_TICK = 2;

  // MEMFIX-PORT: background-build heap floor; portable
  // Suspend a build episode below this free-heap floor. The parse path grows
  // word vectors of heap strings — throwing allocations that abort() on OOM under
  // -fno-exceptions (field crash: bad_alloc in ParsedText::addWord during a
  // background tick under heap pressure). Persist/release at the gate, then
  // resume on new reader demand, not on idle ticks. Synchronous builds use the
  // same gate so a requested page cannot bypass this protection.
  static constexpr size_t BACKGROUND_BUILD_MIN_FREE_HEAP = 32 * 1024;
  // Fragmentation floor for the same gate: a tick passed the free-heap floor at
  // 34.7 KB free but the largest block was ~11 KB, and a parse allocation inside the
  // tick aborted anyway. Free heap says how much memory exists; maxAlloc says whether
  // any single allocation can actually have it. The historical 16 KB parse
  // floor stays unchanged; advance-table work now uses a smaller bounded batch.
  static constexpr size_t BACKGROUND_BUILD_MIN_MAX_ALLOC = 16 * 1024;
  // Gate for a background build tick: true when the heap can take parse allocations.
  // Updates buildHeapPaused as a side effect.
  bool buildTickHeapGate();
  bool recoverBuildHeapGate();
  void suspendBuildAtHeapGate();
  void suspendBuildAtReaderWindow();
  void suspendBuildAtReaderBoundary(const char* reason, bool releaseSharedReaderCaches);
  // A suspended partial serves its saved pages. Only a new page/navigation
  // demand can start its extension again; idle loop passes cannot retry it.
  bool buildSuspendedAwaitingDemand = false;
  bool buildSuspendedAtReaderWindow = false;
  std::atomic<bool> restartHeapSuspendedEmptyBuild{false};
  int buildSuspendedReaderPage = -1;
  bool buildHeapFontReclaimAttempted = false;
  // True after a failed heap gate. The build context is released once and the
  // loop returns to normal power behavior until explicit demand starts a build.
  bool buildHeapPaused = false;
  uint8_t buildWaitReason = 0;
  int buildWaitSpine = -1;
  int buildWaitReaderPage = -1;
  int buildWaitPageCount = -1;
  // Heap floor for optional render-adjacent work (idle prewarm). Page
  // deserialization (TextBlock word vectors/strings) and glyph caching allocate
  // through throwing paths that abort() on OOM; skip deferrable work below it.
  static constexpr size_t RENDER_MIN_FREE_HEAP = 24 * 1024;
  // How many pages to keep laid out ahead of the reader for a still-building section. A page
  // turn is ~1s on e-ink and a page builds in ~30ms, so the reader can't out-click the builder
  // -- a tiny buffer is enough. The background build stops once the watermark is this far
  // ahead and resumes as the reader advances; building unbounded instead locked up input by
  // monopolizing the RenderLock. A giant single-spine book therefore never finalizes its .bin
  // in one sitting -- instant reopen comes from Section::suspendBuild() persisting the pages
  // already laid out as a partial file on exit/sleep.
  static constexpr int BUILD_WINDOW_AHEAD = 5;
  // Reopening a partial does NOT immediately restart its extension build (a whole-chapter
  // re-layout from page 0 -- minutes of background CPU + SD writes on a giant spine, wasted
  // when the reader never crosses the watermark that session). Instead loop() starts it once
  // the reader is within this many pages of the watermark: at ~30s per page read and ~100-300ms
  // per page rebuilt, this margin gives the rebuild ample runway to catch up (and finalize)
  // before the reader arrives.
  static constexpr int PARTIAL_REBUILD_START_MARGIN = 15;
  // Show the indexing popup when an initial build must lay out more than this many pages up front
  // (a deep resume/jump into a not-yet-built section), so it isn't a silent wait. Kept independent
  // of the small look-ahead window so ordinary landings stay popup-free.
  static constexpr int BUILD_POPUP_PAGE_THRESHOLD = 20;
  // Also show the popup when first building a spine larger than this (uncompressed bytes): its
  // whole HTML must be inflated before page 1 can lay out (the giant single-spine case), which is
  // a multi-second wait. Normal chapters are well under this and stay popup-free.
  static constexpr size_t BUILD_POPUP_BYTE_THRESHOLD = 96 * 1024;
  // Deadline backstop for the predictive gates above: if the blocking build-to-target still
  // hasn't produced the landing page this long after the build started, surface the popup
  // mid-build. Builds that finish under the deadline stay popup-free.
  static constexpr unsigned long BUILD_POPUP_DEADLINE_MS = 1000;
  // True only during onEnter's blocking build-to-target phase, until the popup has been
  // drawn. Gates showBuildPopup() so the parser's popup callback (which persists into
  // background buildSomeMore chunks) can never draw over a displayed page.
  bool buildPopupPending = false;
  // Draw the indexing popup mid-build (parser image-probe callback and deadline backstop).
  void showBuildPopup();
  // Remap the cached relative reading position once the section's real page count is known
  // (used after a settings change re-paginates a chapter). Returns true if currentPage moved.
  // No-op while the section is still building or when the pagination is unchanged (plain resume).
  bool applyDeferredReposition();
  bool saveProgress(int spineIndex, int currentPage, int pageCount);
  // Jump to a percentage of the book (0-100), mapping it to spine and page.
  void jumpToPercent(int percent);
  void onReaderMenuConfirm(EpubReaderMenuActivity::MenuAction action);
  // Opens the reader menu for the current position (short-press Confirm)
  void openReaderMenu();
  void openReaderOptions();
  void openFullReaderSettings();
  bool handleReaderSettingsDrawerInput();
  bool adjustReaderSettingsDrawerValue(int direction);
  void requestReaderSettingsDrawerUpdate();
  void persistReaderSettings();
  void flushReaderSettingsSave();
  void flushReaderSettingsRelayout();
  void applyReaderSettingsRelayout();
  void serviceReaderSettingsDebounces();
  void renderReaderSettingsDrawer() const;
  void openReaderPresets();
  void refreshAfterReaderSettings();
  int readerFontId() const;
  void updatePublisherFont();
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  static void onPublisherFontFamilySelected(void* context, const std::shared_ptr<Epub>& publication,
                                            const epub_publisher_font_catalog::Catalog& catalog,
                                            epub_publisher_font_catalog::FamilyId familyId);
  static void onPublisherFontReaderExit(void* context);
  static void onPublisherFontBeginPagePass(void* context);
  static void onPublisherFontEndPagePass(void* context);
  static uint64_t publisherFontProviderGeneration(void* context);
#endif
  void openDictionaryWordSelect();
  void requestExitToHome(HomeMenuItem item = HomeMenuItem::NONE);
  void executeQuickAction(int action);
  bool handleBleMappedAction(uint8_t action) override;
  // Returns true if sync acted (launched, or surfaced a save error); false if it was a no-op
  // because no KOReader credentials are stored.
  bool launchKOReaderSync();
  void applyOrientation(uint8_t orientation);
  void toggleAutoPageTurn(uint8_t selectedPageTurnOption);
  void pageTurn(bool isForwardTurn);
  bool processPendingPageTurn();
  void loadCachedBookmarks();
  void loadCachedClippings();
  void addBookmark();
  void openClipSelection();
  void updateBookmarkFlag();
  void prepareStablePages();
  void failSectionEpisode(SectionFailureKind kind, const char* reason);
  void reportReaderQuiescent(const char* reason);

  // Footnote navigation
  void navigateToHref(const std::string& href, bool savePosition = false);
  void restoreSavedPosition();

 public:
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  // Profile factory callback passed through ActivityManager before begin().
  // EpubReaderActivity binds the callback context to its own session in onEnter.
  static epub_publisher_font_catalog::DeviceAdapterCallbacks nativePublisherFontCallbacks() {
    epub_publisher_font_catalog::DeviceAdapterCallbacks callbacks{};
    callbacks.capabilities.publisherFonts = true;
    callbacks.onFamilySelected = &EpubReaderActivity::onPublisherFontFamilySelected;
    callbacks.onReaderExit = &EpubReaderActivity::onPublisherFontReaderExit;
    callbacks.beginPagePass = &EpubReaderActivity::onPublisherFontBeginPagePass;
    callbacks.endPagePass = &EpubReaderActivity::onPublisherFontEndPagePass;
    callbacks.providerGeneration = &EpubReaderActivity::publisherFontProviderGeneration;
    return callbacks;
  }
#endif
  explicit EpubReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Epub> epub)
      : Activity("EpubReader", renderer, mappedInput), epub(std::move(epub)), longOperationIndicator(renderer) {}
  EpubReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Epub> epub,
                     std::optional<ProgressChangeResult> initialBookmark,
                     epub_publisher_font_catalog::DeviceAdapterCallbacks fontDeviceAdapter = {})
      : Activity("EpubReader", renderer, mappedInput),
        epub(std::move(epub)),
        publisherFontDeviceAdapter(fontDeviceAdapter),
        initialBookmark(std::move(initialBookmark)),
        longOperationIndicator(renderer) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&& lock) override;
  // Full CPU speed + fast loop ticks while a section build runs: at the low-power
  // frequency a giant chapter's background rebuild stretches from ~40s to many
  // minutes, so the reader exits before it can finalize and the next open restarts
  // it from page 0. Reverts to normal power behavior the moment the build finishes,
  // and while the build is heap-paused (no work is happening, so spinning at full
  // speed would only burn battery; the suspended episode does not retry idle).
  bool skipLoopDelay() override { return section && section->isBuilding() && !buildHeapPaused; }
  bool isReaderActivity() const override { return true; }
  bool hasModalOverlay() const override {
    const bool endOfBookMenuActive = epub && currentSpineIndex > 0 && currentSpineIndex >= epub->getSpineItemsCount() &&
                                     endOfBookOptions.menuActive();
    return readerSettingsDrawerOpen || endOfBookMenuActive;
  }
  bool bluetoothResourceSensitive() const override {
    const bool terminalFailure = sectionFailureKind != SectionFailureKind::None &&
                                 failedSectionSpineIndex == currentSpineIndex && !section;
    if (!terminalFailure &&
        (!firstStableRenderComplete.load(std::memory_order_acquire) || !section || section->isBuilding()))
      return true;
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_BLE_READER_COEXISTENCE
    if (readerSurvivalStopRequested.load(std::memory_order_acquire)) return true;
    if (readerSurvivalBookAdmissionBlocked.load(std::memory_order_acquire)) return true;
    if (readerRenderWaitingForBleStop) return true;
    if (section && section->isPartial() && !partialRebuildStartFailed &&
        section->currentPage + PARTIAL_REBUILD_START_MARGIN >= static_cast<int>(section->pageCount)) return true;
#endif
    if (exitHomePending || pendingPageTurns.hasPending() || qualityRecoveryPending.load(std::memory_order_acquire) ||
        loadingUiPending || loadingUiRenderArmed) {
      return true;
    }
    return false;
  }
  ScreenshotInfo getScreenshotInfo() const override;
  CrossPointPosition getCurrentPosition() const;
};

#pragma once
#include <I18n.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/Activity.h"
#include "components/themes/folio_nooir/CarouselTheme.h"
#include "util/ButtonNavigator.h"
#include "util/CoverStackGeometry.h"
#include "util/HomeSnapshotPolicy.h"
#include "util/SpineShelfPlanner.h"
#include "util/ThumbnailMissMemo.h"
#include "components/OptionPopup.h"

struct FolioShelfLayout;

struct ThreeRowShelfRenderProfile {
  uint32_t furnitureUs = 0;
  uint32_t resolveUs = 0;
  uint32_t sourceOpenUs = 0;
  uint32_t headerParseUs = 0;
  uint32_t bitmapDrawUs = 0;
  uint32_t slotUs = 0;
  uint16_t slots = 0;
  uint16_t sourceCacheHits = 0;
};

class RecentBooksActivity final : public Activity {
 private:
  static constexpr int BOOKS_PER_PAGE = 8;
  static constexpr int BOOKSHELF_COVER_HEIGHT = 220;
  static constexpr int CAROUSEL_HQ_COVER_HEIGHT = 360;

  ButtonNavigator buttonNavigator;
  OptionPopup menuPopup;
  OptionPopup bookActionsPopup;

  size_t selectorIndex = 0;
  uint8_t activeTab = 1;  // 1 Recent/ongoing, 2 Finished; Library opens the browser
  // The filtered Recent list can now be larger than the shelf. Keep only its
  // count here and resolve the selected/page entries on demand so history size
  // does not create a second index vector in RAM.
  size_t visibleBookCount = 0;

  // Recent tab state
  // RecentBooksStore already owns the canonical metadata vector. Retain a
  // locked read view while this activity is active instead of deep-copying all
  // strings into a second heap-heavy vector on every Home visit.
  RecentBooksStore::RecentBooksReadView recentBooks;
  size_t nextCoverToGenerate = 0;
  bool coverGenerationActive = false;
  bool coverGenerationRequested = false;
  bool manualSingleRefresh = false;
  bool retrievingBookCache = false;
  uint8_t retrievingBookCacheProgress = 0;
  size_t retrievingBookCacheIndex = SIZE_MAX;
  volatile bool retrievingBookCachePopupRendered = false;
  // Navigation must never cache bitmap pixels, but it can remember that a
  // prepared 360px cover was unavailable during this activity session. This
  // avoids reopening the same missing HQ file on every Carousel redraw.
  struct CarouselHqProbe {
    bool valid = false;
    uint64_t identity = 0;
    bool unavailable = false;
    bool normalUnavailable = false;
  };
  std::array<CarouselHqProbe, 10> carouselHqProbes{};
  ThumbnailMissMemo normalThumbnailMisses;
  CarouselLayout liteCarouselLayoutCache;
  bool liteCarouselLayoutCacheValid = false;
  int liteCarouselLayoutCacheWidth = -1;
  int liteCarouselLayoutCacheHeight = -1;
  int liteCarouselLayoutCacheStatsTop = -1;
  int liteCarouselLayoutCacheLineHeight = -1;
  static constexpr size_t CAROUSEL_SOURCE_CACHE_SIZE = 6;
  struct CarouselSourceCacheEntry {
    bool valid = false;
    uint32_t lastUsed = 0;
    std::string path;
    HalFile file;
    std::unique_ptr<Bitmap> bitmap;
  };
  struct CarouselSourceTiming {
    bool reused = false;
    uint32_t openUs = 0;
    uint32_t headerUs = 0;
  };
  ThreeRowShelfRenderProfile* activeThreeRowShelfProfile = nullptr;
  static constexpr size_t CAROUSEL_FRAME_SLOT_COUNT = 5;
  static constexpr size_t CAROUSEL_FRAME_MAX_PROTECTED_PATHS = 6;
  struct CarouselSourceFrame {
    struct Slot {
      bool valid = false;
      bool hqAttempted = false;
      bool resolvedHq = false;
      bool resolvedFromCache = false;
      std::string primaryPath;
      std::string fallbackPath;
      std::string resolvedPath;
    };
    std::array<Slot, CAROUSEL_FRAME_SLOT_COUNT> slots{};
    std::array<std::string, CAROUSEL_FRAME_MAX_PROTECTED_PATHS> protectedPaths{};
    size_t protectedCount = 0;

    void protectPath(const std::string& path) {
      if (path.empty()) return;
      for (size_t i = 0; i < protectedCount; ++i) {
        if (protectedPaths[i] == path) return;
      }
      if (protectedCount < protectedPaths.size()) protectedPaths[protectedCount++] = path;
    }

    bool protects(const std::string& path) const {
      for (size_t i = 0; i < protectedCount; ++i) {
        if (protectedPaths[i] == path) return true;
      }
      return false;
    }

    void retainResolvedPaths() {
      protectedPaths = {};
      protectedCount = 0;
      for (const auto& slot : slots) protectPath(slot.resolvedPath);
    }
  };
  std::array<CarouselSourceCacheEntry, CAROUSEL_SOURCE_CACHE_SIZE> carouselSourceCache{};
  uint32_t carouselSourceCacheClock = 0;
  // Optional high-quality Carousel covers are prepared only by the explicit
  // Home-menu action. Missing HQ files never block normal shelf navigation.
  // Explicit Carousel HQ preparation walks Recent lazily. Keep only a scan
  // cursor and one current item instead of materializing one queue entry per
  // persisted Recent book.
  size_t carouselHqScanIndex = 0;
  size_t carouselHqCurrentIndex = SIZE_MAX;
  size_t carouselHqPreparedCount = 0;
  bool carouselHqPreparationActive = false;
  volatile bool carouselHqPopupRendered = false;
  bool carouselHqCompletionPopupPending = false;
  // Refresh Book Cache regenerates 360px only when that exact file existed
  // before the refresh; ordinary refreshes must not create HQ files.
  std::string refreshCarouselHqPath;
  bool snapshotRestored = false;
  // Ignore the input that launched the preceding activity until it returns to
  // neutral; otherwise a held Settings button can leak into the new shelf.
  // The gate clears only after the previous activity's input is released.
  bool ignoreEntryInputUntilNeutral = false;
  const char* renderDiagnosticReason = "queued";
  const char* snapshotRestoreFailureReason = "not_attempted";
  uint64_t snapshotPresentationKeyValue = 0;
  uint64_t snapshotStructuralKeyValue = 0;
  uint64_t snapshotDynamicKeyValue = 0;
  std::array<uint64_t, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> snapshotBookPathKeys{};
  std::array<uint64_t, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> snapshotBookVisualKeys{};
  std::array<HomeSnapshotPolicy::SnapshotRect, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> snapshotBookRects{};
  bool snapshotBookGeometryAvailable = false;
  bool snapshotCarouselSlotMetadataAvailable = false;
  bool snapshotDynamicNeedsPatch = false;
  bool snapshotRewriteAfterRestore = false;
  size_t snapshotPageStart = SIZE_MAX;
  size_t snapshotPageItems = 0;
  size_t snapshotSelectorIndex = SIZE_MAX;
  struct SpinePageWindow {
    std::array<SpineShelfPlanner::Book, SpineShelfPlanner::MAX_BOOKS> books{};
    std::array<size_t, SpineShelfPlanner::MAX_BOOKS> recentIndexes{};
    SpineShelfPlanner::Page page{};
    mutable std::array<bool, SpineShelfPlanner::MAX_BOOKS> thumbnailUnavailable{};
    size_t pageNumber = 0;
    size_t pageCount = 0;
    size_t previousPageStart = 0;
    size_t nextPageStart = 0;
    SpineShelfPlanner::Rect bounds{};
    uint32_t visualSeed = 0;
    uint8_t decorationStyle = 0;
    uint8_t spineFinish = CrossPointSettings::SPINE_FINISH_CLASSIC;
    uint8_t appearanceMode = CrossPointSettings::SPINE_APPEARANCE_ALL_SPINES;
    bool valid = false;
  };
  struct TwoRowSpinePageWindow {
    std::array<SpineShelfPlanner::Book, SpineShelfPlanner::TWO_ROW_SLOT_CAPACITY> books{};
    std::array<size_t, SpineShelfPlanner::TWO_ROW_SLOT_CAPACITY> recentIndexes{};
    SpineShelfPlanner::TwoRowPage page{};
    mutable std::array<bool, SpineShelfPlanner::TWO_ROW_SLOT_CAPACITY> thumbnailUnavailable{};
    size_t pageNumber = 0;
    size_t pageCount = 0;
    size_t previousPageStart = 0;
    size_t nextPageStart = 0;
    SpineShelfPlanner::Rect bounds{};
    uint32_t visualSeed = 0;
    uint8_t decorationStyle = 0;
    uint8_t spineFinish = CrossPointSettings::SPINE_FINISH_CLASSIC;
    uint8_t appearanceMode = CrossPointSettings::SPINE_APPEARANCE_ALL_SPINES;
    bool valid = false;
  };
  struct ThreeRowSpinePageWindow {
    std::array<SpineShelfPlanner::Book, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> books{};
    std::array<size_t, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> recentIndexes{};
    SpineShelfPlanner::ThreeRowPage page{};
    mutable std::array<bool, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> thumbnailUnavailable{};
    size_t pageNumber = 0;
    size_t pageCount = 0;
    size_t previousPageStart = 0;
    size_t nextPageStart = 0;
    SpineShelfPlanner::Rect bounds{};
    uint32_t visualSeed = 0;
    uint8_t decorationStyle = 0;
    uint8_t spineFinish = CrossPointSettings::SPINE_FINISH_CLASSIC;
    uint8_t appearanceMode = CrossPointSettings::SPINE_APPEARANCE_ALL_SPINES;
    bool valid = false;
  };
  using SpinePageWindowStorage =
      std::variant<std::monostate, SpinePageWindow, TwoRowSpinePageWindow, ThreeRowSpinePageWindow>;
  static_assert(sizeof(SpinePageWindowStorage) + 2048 <
                sizeof(SpinePageWindow) + sizeof(TwoRowSpinePageWindow) + sizeof(ThreeRowSpinePageWindow));
  // Only the active layout's page geometry is retained. The three window
  // types share one inline slot because their results are mutually exclusive.
  SpinePageWindowStorage spinePageWindow{};
  // Stable across Home reconstruction so the same book keeps its geometry,
  // tone, decoration, and mixed-mode face-out choice when a framebuffer
  // snapshot is restored.
  uint32_t spineSessionSeed = 0x51A1E5EDu;
  // When the persisted frame is still valid (for example after leaving
  // Settings), one panel refresh is enough. The first render can reuse the
  // frame instead of rebuilding all cover/text geometry.
  bool snapshotFastPathUsed = false;
  size_t lastRenderedSelectorIndex = SIZE_MAX;
  size_t lastRenderedPageStart = SIZE_MAX;
  uint8_t lastRenderedTab = 0;
  uint8_t lastRenderedLiteLayout = 0xFF;
  uint8_t lastRenderedLiteSpineLayout = 0xFF;
  size_t lastRenderedLiteSpinePageStart = SIZE_MAX;
  bool spineShelfVisualsDirty = true;
  bool liteSelectedDetailsDirty = true;
  SpineShelfPlanner::RenderedFocusGeometry renderedSpineFocus{};
  // The selector can point to a different book after Recent reorders entries
  // when a reader closes. Track the actual featured book instead of relying on
  // its numeric position in the shelf snapshot.
  std::string lastFeaturedPath;
  std::string lastFeaturedCoverPath;
  bool lastFeaturedCoverVisible = true;
  struct FeaturedTextLayout {
    bool valid = false;
    bool titleOnly = false;
    uint64_t pathHash = 0;
    uint64_t titleHash = 0;
    uint64_t authorHash = 0;
    uint64_t synopsisHash = 0;
    uint32_t readingMinutes = 0;
    uint32_t startedDate = 0;
    uint32_t finishedDate = 0;
    uint16_t sessions = 0;
    uint16_t status = 0;
    uint8_t progress = 0;
    uint8_t rating = 0;
    bool favorite = false;
    uint16_t fields = 0;
    uint8_t language = 0;
    int width = 0;
    int height = 0;
    bool fileTypeResolved = false;
    const char* fileTypeLabel = nullptr;
    int fileTypeBadgeWidth = 0;
    std::string authorLine;
    std::string dateLine;
    std::vector<std::string> titleLines;
    std::vector<std::string> synopsisLines;
    std::string compactMetadataLine;
  } featuredTextLayout;
  bool overlayFrameShown = false;
  bool snapshotWritePending = false;
  unsigned long snapshotWriteRequestedMs = 0;
  bool initialRenderPending = true;
  bool statsTransientStateReleased = false;
  bool statsReturnAwaitingFirstRender = false;
  bool swallowMenuBackRelease = false;
  bool longPressActionShown = false;
  // True only when the Lite framebuffer still contains an OptionPopup over a
  // complete shelf, allowing another popup frame to reuse that background.
  bool litePopupFrameRetainsShelf = false;
  bool swallowBookConfirmRelease = false;
  bool swallowBookBackRelease = false;

  // Data loading
  void loadRecentBooks(bool renderLockHeld = false);
  void logRecentViewState(const char* stage) const;
  void markStatsReturnFrameReady();
  void invalidateCarouselHqProbes();
  void invalidateCarouselHqProbesLocked();
  Bitmap* getSpineThumbnail(const char* sourcePath);
  static Bitmap* spineThumbnailResolver(void* context, const char* sourcePath);
  void invalidateCarouselSourceCache();
  void invalidateCarouselSourceCacheLocked();
  void invalidateCarouselSource(const std::string& path);
  void invalidateCarouselSourceLocked(const std::string& path);
  CarouselSourceCacheEntry* getCarouselSource(const std::string& path, CarouselSourceTiming& timing,
                                              CarouselSourceFrame* frame = nullptr);
  void prepareCarouselSourceFrame(const std::array<CoverStackSlot, CAROUSEL_FRAME_SLOT_COUNT>& stackSlots,
                                  CarouselSourceFrame& frame, int onlySlot = -1);
  uint64_t carouselCoverIdentity(const RecentBook& book) const;
  CarouselHqProbe& carouselHqProbe(const RecentBook& book);
  void rebuildVisibleBooks();
  bool isVisibleRecentBook(const RecentBook& book) const;
  size_t recentIndexForVisibleIndex(size_t visibleIndex) const;
  const SpinePageWindow& spinePageForSelection(const SpineShelfPlanner::Rect& bounds);
  void invalidateSpinePageWindow() {
    spinePageWindow.emplace<std::monostate>();
  }
  const TwoRowSpinePageWindow& twoRowSpinePageForSelection(const SpineShelfPlanner::Rect& bounds);
  void invalidateTwoRowSpinePageWindow() {
    if (auto* window = std::get_if<TwoRowSpinePageWindow>(&spinePageWindow)) window->valid = false;
  }
  const ThreeRowSpinePageWindow& threeRowSpinePageForSelection(const SpineShelfPlanner::Rect& bounds);
  void invalidateThreeRowSpinePageWindow() {
    if (auto* window = std::get_if<ThreeRowSpinePageWindow>(&spinePageWindow)) window->valid = false;
  }
  size_t selectedRecentIndex() const;
  void generateNextCover();
  void startCarouselHqPreparation();
  void prepareNextCarouselCover();
  bool generateCarouselHqThumbnail(const RecentBook& book, bool force);
  void showMenu();
  void showBookActions();
  uint64_t snapshotKey(bool exactThemeKey = false, bool includeSpineDynamic = true) const;
  uint64_t snapshotStructuralKey() const;
  HomeSnapshotPolicy::VisualSettingsSignature visualSettingsSignature() const;
  uint64_t snapshotPresentationKey() const;
  uint64_t bookDynamicKey(const RecentBook& book) const;
  uint64_t bookCoverVisualKey(const RecentBook& book) const;
  uint64_t snapshotDynamicKey();
  uint64_t featuredVisualKey() const;
  void captureSnapshotVisualState(size_t pageStart, size_t pageItems);
  bool captureSnapshotRects(size_t pageStart, size_t pageItems,
                            std::array<HomeSnapshotPolicy::SnapshotRect,
                                       SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY>& rects);
  void drawSnapshotSelectionOutline(const FolioShelfLayout& layout, size_t index, bool selected);
  bool currentSnapshotPageInfo(size_t& pageStart, size_t& pageItems);
  bool restoreSnapshot();
  bool restoreSnapshotAfterOverlayDismissal();
  void writeSnapshot();
  void writeSnapshotNavigationState();
  uint8_t activeBookLayout() const;
  bool usesPersistentHomeSnapshot() const;
  bool usesCarouselLayout() const;
  bool usesSpineLayout() const;
  bool usesThreeCoverGrid() const;
  bool usesFourByTwoGrid() const;
  bool usesTwoRowSpineLayout() const;
  bool usesThreeRowSpineLayout() const;
  int activePageItems() const;
  size_t moveSpinePage(const FolioShelfLayout& layout, bool next);
  size_t moveTwoRowSpinePage(const FolioShelfLayout& layout, bool next);
  size_t moveThreeRowSpinePage(const FolioShelfLayout& layout, bool next);
  bool renderCarousel(bool threeCover);
  void renderFolioCarouselShelf(int shelfTop, int shelfHeight, bool threeCover, bool centerOnly = false);

  // Show an OK/Cancel prompt to remove the given book from the Recent Books list.
  void promptRemoveBook(const std::string& path, const std::string& title);

 public:
  explicit RecentBooksActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, uint8_t initialTab = 1)
      : Activity("RecentBooks", renderer, mappedInput), activeTab(initialTab == 2 ? 2 : 1) {}
  // Called while RenderLock is held immediately before ReadingStats is pushed.
  // Only rebuildable shelf state is released; the persisted shelf data and
  // navigation state remain available for the parent resume.
  void releaseTransientStateForReadingStats();
  // Called once after the ReadingStats child is destroyed and the parent is
  // resumed. Reacquires the canonical RecentBooksStore view before the
  // normal cached shelf render continues.
  void restoreTransientStateAfterReadingStats();
  // ActivityManager brackets any child push/pop with these methods so the
  // store lock is never held by a suspended parent while a child reads or
  // mutates RecentBooksStore.
  void releaseRecentBooksViewForChild();
  void restoreRecentBooksViewAfterChild(bool renderLockHeld = false);
  bool bluetoothResourceSensitive() const override {
    return statsTransientStateReleased || statsReturnAwaitingFirstRender;
  }
  bool hasModalOverlay() const override { return menuPopup.isActive() || bookActionsPopup.isActive(); }
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
};

#pragma once

#include <Txt.h>

#include <vector>

#include "CrossPointSettings.h"
#include "activities/Activity.h"
#include "TxtReaderSettingsDrawerModel.h"

class TxtReaderActivity final : public Activity {
  std::unique_ptr<Txt> txt;

  int currentPage = 0;
  int totalPages = 1;
  int pagesUntilFullRefresh = 0;
  unsigned long readingSessionStartedMs = 0UL;
  uint32_t nextAutoTurnMs = 0;
  uint32_t sessionPagesTurned = 0;
  bool darkShortcutFired = false;
  bool longPowerShortcutFired = false;
  bool skipNextButtonCheck = false;
  bool readerSettingsDrawerOpen = false;
  bool readerSettingsDrawerOnlyRedraw = false;
  int readerSettingsDrawerSelected = 0;
  uint8_t readerSettingsDrawerCategory = 0;
  reader_settings_drawer::DebouncedAction readerSettingsRelayoutDebounce{
      reader_settings_drawer::SETTINGS_RELAYOUT_DEBOUNCE_MS};
  reader_settings_drawer::DebouncedAction readerSettingsSaveDebounce{
      reader_settings_drawer::SETTINGS_SAVE_DEBOUNCE_MS};

  // Streaming text reader - stores file offsets for each page
  std::vector<size_t> pageOffsets;  // File offset for start of each page
  std::vector<std::string> currentPageLines;
  int linesPerPage = 0;
  int viewportWidth = 0;
  bool initialized = false;

  // Cached settings for cache validation (different fonts/margins require re-indexing)
  int cachedFontId = 0;
  uint8_t cachedScreenMargin = 0;
  uint8_t cachedLineSpacingPercent = CrossPointSettings::LINE_SPACING_DEFAULT_PERCENT;
  uint8_t cachedParagraphAlignment = CrossPointSettings::LEFT_ALIGN;
  uint8_t cachedCharacterSpacing = 5;
  uint8_t cachedWordSpacing = 4;
  int8_t cachedWordSpacingExtra = 0;
  int cachedOrientedMarginTop = 0;
  int cachedOrientedMarginRight = 0;
  int cachedOrientedMarginBottom = 0;
  int cachedOrientedMarginLeft = 0;

  void renderPage();
  void renderStatusBar() const;
  void openReaderSettingsDrawer();
  void openFullReaderSettings();
  void openReaderPresets();
  void openPageNoteEditor();
  void openAnnotations();
  bool handleReaderSettingsDrawerInput();
  bool adjustReaderSettingsDrawerValue(int direction);
  void renderReaderSettingsDrawer() const;
  void invalidateTextLayout();
  void persistReaderSettings();
  void flushReaderSettingsSave();
  void flushReaderSettingsRelayout();
  void applyReaderSettingsRelayout();
  void serviceReaderSettingsDebounces();
  void scheduleAutoPageTurn();
  void setAutoPageTurn(uint8_t option, bool persist);

  void initializeReader();
  bool loadPageAtOffset(size_t offset, std::vector<std::string>& outLines, size_t& nextOffset);
  void buildPageIndex();
  bool loadPageIndexCache();
  void savePageIndexCache() const;
  void saveProgress() const;
  void loadProgress();

 public:
  explicit TxtReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::unique_ptr<Txt> txt)
      : Activity("TxtReader", renderer, mappedInput), txt(std::move(txt)) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool isReaderActivity() const override { return true; }
  bool hasModalOverlay() const override { return readerSettingsDrawerOpen; }
  ScreenshotInfo getScreenshotInfo() const override;
};

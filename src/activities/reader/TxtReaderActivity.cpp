#include "TxtReaderActivity.h"

#include <BidiUtils.h>
#include <Epub/WordSpacing.h>
#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Serialization.h>
#include <Utf8.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "BleInput.h"
#include "BookStateStore.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "MappedInputManager.h"
#include "ProgressFile.h"
#include "ReaderAutoPageTurn.h"
#include "ReaderPersonalizationStore.h"
#include "ReaderPresetsActivity.h"
#include "ReaderSettingsDrawerView.h"
#include "ReaderUtils.h"
#include "ReadingStatsStore.h"
#include "RecentBooksStore.h"
#include "SdCardFontSystem.h"
#include "activities/home/ReadingStatsActivity.h"
#include "activities/reader/EpubReaderClippingListActivity.h"
#include "activities/settings/TextSettingsActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/ClipFile.h"
#include "util/ReaderFontPreference.h"
#include "util/ScreenshotUtil.h"

namespace {
constexpr size_t CHUNK_SIZE = 8 * 1024;  // 8KB chunk for reading
// Cache file magic and version
constexpr uint32_t CACHE_MAGIC = 0x54585449;  // "TXTI"
constexpr uint8_t CACHE_VERSION = 6;  // Increment when cache format changes
using txt_reader_settings_drawer::Row;
constexpr StrId READER_DRAWER_ROW_LABELS[] = {
    StrId::STR_FONT_FAMILY, StrId::STR_FONT_SIZE, StrId::STR_LINE_SPACING, StrId::STR_SCREEN_MARGIN,
    StrId::STR_WORD_SPACING, StrId::STR_CHARACTER_SPACING, StrId::STR_TEXT_DARKNESS, StrId::STR_DARK,
    StrId::STR_TOP_STATUS_BAR, StrId::STR_BOTTOM_STATUS_BAR, StrId::STR_PAGE_TURN, StrId::STR_ADD_NOTE,
    StrId::STR_CLIPPINGS, StrId::STR_READER_PRESETS, StrId::STR_SETTINGS_TITLE};
constexpr StrId READER_DRAWER_FONT_SIZE_IDS[] = {StrId::STR_FONT_12_PT, StrId::STR_FONT_14_PT,
                                                 StrId::STR_FONT_16_PT, StrId::STR_FONT_18_PT};
constexpr StrId READER_DRAWER_WORD_SPACING_IDS[] = {
    StrId::STR_WORD_SPACING_TIGHT_4, StrId::STR_WORD_SPACING_TIGHT_3, StrId::STR_WORD_SPACING_TIGHT_2,
    StrId::STR_WORD_SPACING_TIGHT_1, StrId::STR_WORD_SPACING_NORMAL, StrId::STR_WORD_SPACING_WIDE_1,
    StrId::STR_WORD_SPACING_WIDE_2, StrId::STR_WORD_SPACING_WIDE_3, StrId::STR_WORD_SPACING_WIDE_4};
constexpr StrId READER_DRAWER_CHARACTER_SPACING_IDS[] = {
    StrId::STR_CHARACTER_SPACING_MINUS_2_5, StrId::STR_CHARACTER_SPACING_MINUS_2,
    StrId::STR_CHARACTER_SPACING_MINUS_1_5, StrId::STR_CHARACTER_SPACING_MINUS_1,
    StrId::STR_CHARACTER_SPACING_MINUS_0_5, StrId::STR_CHARACTER_SPACING_NORMAL,
    StrId::STR_CHARACTER_SPACING_PLUS_0_5, StrId::STR_CHARACTER_SPACING_PLUS_1,
    StrId::STR_CHARACTER_SPACING_PLUS_1_5, StrId::STR_CHARACTER_SPACING_PLUS_2,
    StrId::STR_CHARACTER_SPACING_PLUS_2_5};
constexpr StrId READER_DRAWER_DARKNESS_IDS[] = {StrId::STR_TEXT_DARKNESS_NORMAL, StrId::STR_TEXT_DARKNESS_DARK,
                                               StrId::STR_TEXT_DARKNESS_DARKER};
}  // namespace

void TxtReaderActivity::onEnter() {
  Activity::onEnter();
  mappedInput.setReaderMappingMode(true);
  readingSessionStartedMs = millis();

  if (!txt) {
    return;
  }

  if (!ReaderPersonalizationStore::enterBook(txt->getPath())) {
    LOG_ERR("TXTR", "Could not load per-book reader settings; using safe global settings");
  }
  scheduleAutoPageTurn();

  ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);

  txt->setupCacheDir();

  // Save current txt as last opened file and add to recent books
  auto filePath = txt->getPath();
  auto fileName = filePath.substr(filePath.rfind('/') + 1);
  APP_STATE.openEpubPath = filePath;
  APP_STATE.saveToFile();
  RECENT_BOOKS.addBook(filePath, fileName, "", "");

  // Trigger first update
  requestUpdate();
}

void TxtReaderActivity::onExit() {
  flushReaderSettingsSave();
  Activity::onExit();
  mappedInput.setReaderMappingMode(false);
  renderer.setDarkMode(false);

  if (txt) {
    const ScreenshotInfo info = getScreenshotInfo();
    const uint32_t elapsedSeconds = (millis() - readingSessionStartedMs) / 1000UL;
    RECENT_BOOKS.recordReading(txt->getPath(), static_cast<uint8_t>(info.progressPercent), elapsedSeconds,
                               sessionPagesTurned);
    BOOK_STATES.recordReading(txt->getPath(), static_cast<uint8_t>(info.progressPercent), elapsedSeconds,
                              sessionPagesTurned);
    READING_STATS.recordSession(halClock.getDateKey(), elapsedSeconds, sessionPagesTurned);
  }

  ReaderUtils::clearGhostingOnExit(renderer);

  // Reset orientation back to portrait for the rest of the UI
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  pageOffsets.clear();
  currentPageLines.clear();
  if (APP_STATE.readerActivityLoadCount != 0) {
    APP_STATE.readerActivityLoadCount = 0;
    APP_STATE.saveToFile();
  }
  txt.reset();
  ReaderPersonalizationStore::leaveBook();
}

void TxtReaderActivity::loop() {
  if (skipNextButtonCheck) {
    skipNextButtonCheck = false;
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Power) && longPowerShortcutFired) {
    longPowerShortcutFired = false;
    if (!readerSettingsDrawerOpen) return;
  }
  if (SETTINGS.longPwrBtn != CrossPointSettings::LP_PWR_SLEEP &&
      SETTINGS.longPwrBtn != CrossPointSettings::LP_PWR_IGNORE && gpio.isPressed(HalGPIO::BTN_POWER) &&
      gpio.getPowerButtonHeldTime() >= ReaderUtils::GO_HOME_MS && !longPowerShortcutFired) {
    longPowerShortcutFired = true;
    if (SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_READER_OPTIONS) {
      openReaderSettingsDrawer();
    } else if (SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_READING_STATS) {
      startActivityForResult(std::make_unique<ReadingStatsActivity>(renderer, mappedInput, txt->getPath()),
                             [this](const ActivityResult&) {
                               scheduleAutoPageTurn();
                               requestUpdate();
                             });
    } else if (SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_SCREENSHOT) {
      RenderLock lock(*this);
      ScreenshotUtil::takeScreenshot(renderer);
    } else if (SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_DARK_MODE) {
      SETTINGS.readerDarkMode = SETTINGS.readerDarkMode ? 0 : 1;
      ReaderPersonalizationStore::saveCurrent();
      pagesUntilFullRefresh = 1;
      darkShortcutFired = true;
      requestUpdate();
    } else if (SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_TOGGLE_BLUETOOTH) {
      // The shared main-loop handler performs this action exactly once.
    }
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (darkShortcutFired) {
      darkShortcutFired = false;
      if (!readerSettingsDrawerOpen) return;
    }
  }
  if (handleReaderSettingsDrawerInput()) return;
  serviceReaderSettingsDebounces();
  const auto touchGesture = mappedInput.takeReaderTouchGesture(false);
  if (touchGesture == ReaderTouchGesturePolicy::Action::FrontlightPanel) {
    openFrontlightPanel();
    return;
  }
  if (touchGesture == ReaderTouchGesturePolicy::Action::ReaderMenu) {
    openReaderSettingsDrawer();
    return;
  }
  if (SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_READER_OPTIONS &&
      mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= ReaderUtils::BOOKMARK_HOLD_MS && !darkShortcutFired) {
    darkShortcutFired = true;
    openReaderSettingsDrawer();
    return;
  }
  if (SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_DARK_MODE &&
      mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= ReaderUtils::BOOKMARK_HOLD_MS && !darkShortcutFired) {
    SETTINGS.readerDarkMode = SETTINGS.readerDarkMode ? 0 : 1;
    ReaderPersonalizationStore::saveCurrent();
    pagesUntilFullRefresh = 1;
    darkShortcutFired = true;
    requestUpdate();
    return;
  }
  if ((SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_SLEEP ||
       SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_READING_STATS ||
       SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_SCREENSHOT ||
       SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_TOGGLE_BLUETOOTH) &&
      mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
      mappedInput.getHeldTime() >= ReaderUtils::BOOKMARK_HOLD_MS && !darkShortcutFired) {
    darkShortcutFired = true;
    if (SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_SLEEP) {
      activityManager.requestSleep();
    } else if (SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_READING_STATS) {
      startActivityForResult(std::make_unique<ReadingStatsActivity>(renderer, mappedInput, txt->getPath()),
                             [this](const ActivityResult&) {
                               darkShortcutFired = false;
                               skipNextButtonCheck = true;
                               scheduleAutoPageTurn();
                               requestUpdate();
                             });
    } else if (SETTINGS.longPressMenuFunction == CrossPointSettings::LP_MENU_SCREENSHOT) {
      RenderLock lock(*this);
      ScreenshotUtil::takeScreenshot(renderer);
    } else {
      bleinput::toggleBluetooth();
    }
    return;
  }
  if (ReaderUtils::handleBackNavigation(mappedInput, activityManager, txt ? txt->getPath().c_str() : "",
                                        {this, [](void* ctx) { static_cast<TxtReaderActivity*>(ctx)->onGoHome(); }})) {
    return;
  }

  if (reader_auto_page_turn::deadlineReached(millis(), nextAutoTurnMs)) {
    // Give explicit input priority when it arrives on the auto-turn deadline.
    if (mappedInput.wasAnyPressed() || mappedInput.wasAnyReleased()) {
      scheduleAutoPageTurn();
    } else if (totalPages > 0 && currentPage < totalPages - 1) {
      ++currentPage;
      if (sessionPagesTurned < UINT32_MAX) ++sessionPagesTurned;
      scheduleAutoPageTurn();
      requestUpdate();
      return;
    } else {
      nextAutoTurnMs = 0;
    }
  }

  const auto touch = ReaderUtils::detectTouchPageTurn(renderer, mappedInput);
  auto [prevTriggered, nextTriggered, fromTilt, fromSide] = ReaderUtils::detectPageTurn(mappedInput);
  ReaderUtils::coalesceTouchPageTurn(prevTriggered, nextTriggered, touch);
  if (!prevTriggered && !nextTriggered) {
    return;
  }
  const unsigned long heldMs = (touch.prev || touch.next) ? touch.heldMs : mappedInput.getHeldTime();
  if (!fromTilt && fromSide && heldMs > ReaderUtils::SKIP_HOLD_MS &&
      SETTINGS.sideLongPressAction == CrossPointSettings::SIDE_LONG_TOGGLE_BLUETOOTH) {
    bleinput::toggleBluetooth();
    return;
  }
  const auto longPressBehavior = fromSide
                                     ? (SETTINGS.sideLongPressAction == CrossPointSettings::SIDE_LONG_CHAPTER_SKIP
                                            ? CrossPointSettings::CHAPTER_SKIP
                                        : SETTINGS.sideLongPressAction == CrossPointSettings::SIDE_LONG_ORIENTATION
                                            ? CrossPointSettings::ORIENTATION_CHANGE
                                            : CrossPointSettings::OFF)
                                     : SETTINGS.longPressButtonBehavior;
  if (!fromTilt && heldMs > ReaderUtils::SKIP_HOLD_MS && longPressBehavior == CrossPointSettings::CHAPTER_SKIP) {
    if (totalPages <= 0) return;
    const int oldPage = currentPage;
    currentPage = nextTriggered ? std::min(totalPages - 1, currentPage + 10) : std::max(0, currentPage - 10);
    if (currentPage != oldPage && sessionPagesTurned < UINT32_MAX) ++sessionPagesTurned;
    if (currentPage != oldPage) scheduleAutoPageTurn();
    requestUpdate();
    return;
  }
  if (!fromTilt && heldMs > ReaderUtils::SKIP_HOLD_MS &&
      longPressBehavior == CrossPointSettings::ORIENTATION_CHANGE) {
    SETTINGS.orientation = nextTriggered
                               ? static_cast<uint8_t>((SETTINGS.orientation - 1 + CrossPointSettings::ORIENTATION_COUNT) %
                                                      CrossPointSettings::ORIENTATION_COUNT)
                               : static_cast<uint8_t>((SETTINGS.orientation + 1) % CrossPointSettings::ORIENTATION_COUNT);
    ReaderPersonalizationStore::saveCurrent();
    ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
    initialized = false;
    pageOffsets.clear();
    currentPageLines.clear();
    requestUpdate();
    return;
  }
  if (!fromTilt && fromSide && heldMs > ReaderUtils::SKIP_HOLD_MS &&
      SETTINGS.sideLongPressAction == CrossPointSettings::SIDE_LONG_FONT_SIZE) {
    SETTINGS.fontSize = static_cast<uint8_t>((SETTINGS.fontSize + 1) % CrossPointSettings::FONT_SIZE_COUNT);
    SETTINGS.fontSizePt = reader_font_preference::pointSizeFromLegacyIndex(SETTINGS.fontSize);
    ReaderPersonalizationStore::saveCurrent();
    initialized = false;
    pageOffsets.clear();
    currentPageLines.clear();
    requestUpdate();
    return;
  }

  if (!fromTilt && !fromSide && heldMs > ReaderUtils::SKIP_HOLD_MS &&
      SETTINGS.longPressButtonBehavior == CrossPointSettings::CHANGE_FONT_SIZE) {
    SETTINGS.fontSize = static_cast<uint8_t>((SETTINGS.fontSize + 1) % CrossPointSettings::FONT_SIZE_COUNT);
    SETTINGS.fontSizePt = reader_font_preference::pointSizeFromLegacyIndex(SETTINGS.fontSize);
    ReaderPersonalizationStore::saveCurrent();
    initialized = false;
    pageOffsets.clear();
    currentPageLines.clear();
    requestUpdate();
    return;
  }

  const int oldPage = currentPage;
  if (prevTriggered && currentPage > 0) {
    currentPage--;
    requestUpdate();
  } else if (nextTriggered) {
    if (currentPage < totalPages - 1) {
      currentPage++;
      requestUpdate();
    } else {
      onGoHome();
    }
  }
  if (currentPage != oldPage && sessionPagesTurned < UINT32_MAX) ++sessionPagesTurned;
  if (currentPage != oldPage) scheduleAutoPageTurn();
}

void TxtReaderActivity::openReaderSettingsDrawer() {
  if (readerSettingsDrawerOpen) return;
  readerSettingsDrawerOpen = true;
  nextAutoTurnMs = 0;
  readerSettingsDrawerOnlyRedraw = false;
  readerSettingsDrawerSelected = 0;
  readerSettingsDrawerCategory = static_cast<uint8_t>(reader_settings_drawer::Category::Reader);
  requestUpdate();
}

void TxtReaderActivity::scheduleAutoPageTurn() {
  nextAutoTurnMs = reader_auto_page_turn::nextDeadline(static_cast<uint32_t>(millis()),
                                                        SETTINGS.autoPageTurnOption);
}

void TxtReaderActivity::setAutoPageTurn(const uint8_t option, const bool persist) {
  SETTINGS.autoPageTurnOption = reader_auto_page_turn::clampOption(option);
  if (persist) {
    if (ReaderPersonalizationStore::isActive()) ReaderPersonalizationStore::saveCurrent();
    else ReaderPersonalizationStore::saveGlobalSettings();
  }
  scheduleAutoPageTurn();
}

void TxtReaderActivity::persistReaderSettings() {
  if (ReaderPersonalizationStore::isActive()) {
    ReaderPersonalizationStore::saveCurrent();
  } else {
    ReaderPersonalizationStore::saveGlobalSettings();
  }
}

void TxtReaderActivity::flushReaderSettingsSave() {
  if (readerSettingsSaveDebounce.takePending()) persistReaderSettings();
}

void TxtReaderActivity::applyReaderSettingsRelayout() {
  readerSettingsDrawerOnlyRedraw = false;
  invalidateTextLayout();
}

void TxtReaderActivity::flushReaderSettingsRelayout() {
  if (readerSettingsRelayoutDebounce.takePending()) applyReaderSettingsRelayout();
}

void TxtReaderActivity::serviceReaderSettingsDebounces() {
  const uint32_t now = millis();
  if (readerSettingsSaveDebounce.takeIfDue(now)) persistReaderSettings();
  if (readerSettingsRelayoutDebounce.takeIfDue(now)) applyReaderSettingsRelayout();
}

void TxtReaderActivity::invalidateTextLayout() {
  saveProgress();
  nextAutoTurnMs = 0;
  initialized = false;
  pageOffsets.clear();
  currentPageLines.clear();
  pagesUntilFullRefresh = 1;
  requestUpdate();
}

void TxtReaderActivity::openFullReaderSettings() {
  readerSettingsRelayoutDebounce.takePending();
  readerSettingsDrawerOnlyRedraw = false;
  flushReaderSettingsSave();
  readerSettingsDrawerOpen = false;
  nextAutoTurnMs = 0;
  startActivityForResult(
      std::make_unique<TextSettingsActivity>(renderer, mappedInput, &sdFontSystem.registry(),
                                             TextSettingsActivity::Tab::Size),
      [this](const ActivityResult&) {
        ReaderPersonalizationStore::saveCurrent();
        initialized = false;
        pageOffsets.clear();
        currentPageLines.clear();
        darkShortcutFired = false;
        longPowerShortcutFired = false;
        skipNextButtonCheck = true;
        scheduleAutoPageTurn();
        requestUpdate();
      });
}


void TxtReaderActivity::openReaderPresets() {
  flushReaderSettingsSave();
  nextAutoTurnMs = 0;
  startActivityForResult(std::make_unique<ReaderPresetsActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           const auto* settings = std::get_if<ReaderSettingsResult>(&result.data);
                           if (settings && settings->changed) {
                             readerSettingsRelayoutDebounce.takePending();
                             initialized = false;
                             pageOffsets.clear();
                             currentPageLines.clear();
                           } else {
                             flushReaderSettingsRelayout();
                           }
                           skipNextButtonCheck = true;
                           scheduleAutoPageTurn();
                           requestUpdate();
                         });
}

void TxtReaderActivity::openPageNoteEditor() {
  if (!txt) return;
  flushReaderSettingsRelayout();
  flushReaderSettingsSave();
  const uint16_t page = static_cast<uint16_t>(std::clamp(currentPage, 0, static_cast<int>(UINT16_MAX)));
  std::vector<ClippingEntry> saved;
  std::vector<std::string> notes;
  ClipFile::load(txt->getPath(), saved, notes);
  std::string initial;
  for (size_t index = 0; index < saved.size(); ++index) {
    if (saved[index].isPageAnnotation && saved[index].page == page) {
      if (index < notes.size()) initial = notes[index];
      break;
    }
  }
  readerSettingsDrawerOpen = false;
  readerSettingsDrawerOnlyRedraw = false;
  nextAutoTurnMs = 0;
  skipNextButtonCheck = true;
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput,
                                               initial.empty() ? tr(STR_ADD_NOTE) : tr(STR_EDIT_NOTE),
                                               std::move(initial), ClipFile::MAX_NOTE_BYTES),
      [this, page](const ActivityResult& result) {
        const auto* keyboard = std::get_if<KeyboardResult>(&result.data);
        if (!result.isCancelled && keyboard && txt) {
          const float progress = static_cast<float>(std::clamp(getScreenshotInfo().progressPercent, 0, 100)) / 100.0f;
          if (!ClipFile::savePageAnnotation(txt->getPath(), page, 0, progress, keyboard->text)) {
            LOG_ERR("CLP", "Could not save TXT page note");
          }
        }
        skipNextButtonCheck = true;
        scheduleAutoPageTurn();
        pagesUntilFullRefresh = 1;
        requestUpdate();
      });
}

void TxtReaderActivity::openAnnotations() {
  if (!txt) return;
  flushReaderSettingsRelayout();
  flushReaderSettingsSave();
  const std::string path = txt->getPath();
  const size_t slash = path.find_last_of('/');
  const std::string title = slash == std::string::npos ? path : path.substr(slash + 1);
  readerSettingsDrawerOpen = false;
  readerSettingsDrawerOnlyRedraw = false;
  nextAutoTurnMs = 0;
  skipNextButtonCheck = true;
  startActivityForResult(
      std::make_unique<EpubReaderClippingListActivity>(renderer, mappedInput, path, title),
      [this](const ActivityResult&) {
        scheduleAutoPageTurn();
        skipNextButtonCheck = true;
        pagesUntilFullRefresh = 1;
        requestUpdate();
      });
}

bool TxtReaderActivity::adjustReaderSettingsDrawerValue(const int direction) {
  if (direction == 0) return false;
  const Row row = static_cast<Row>(txt_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected));
  bool changed = false;
  bool relayout = false;
  switch (row) {
    case Row::FontFamily: {
      const auto& families = sdFontSystem.registry().getFamilies();
      const uint8_t optionCount = static_cast<uint8_t>(std::min<size_t>(
          CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT + families.size(), UINT8_MAX));
      if (optionCount <= 1) return false;
      uint8_t current = 0;
      if (SETTINGS.sdFontFamilyName[0] != '\0') {
        for (size_t i = 0; i < families.size(); ++i) {
          if (families[i].name == SETTINGS.sdFontFamilyName) {
            current = static_cast<uint8_t>(CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT + i);
            break;
          }
        }
      }
      const uint8_t next = reader_settings_drawer::stepEnum(current, direction, optionCount);
      if (next < CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT) {
        SETTINGS.fontFamily = CrossPointSettings::NOTOSERIF;
        SETTINGS.sdFontFamilyName[0] = '\0';
      } else {
        const size_t familyIndex = next - CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT;
        if (familyIndex >= families.size()) return false;
        const auto& familyName = families[familyIndex].name;
        std::strncpy(SETTINGS.sdFontFamilyName, familyName.c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
        SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
      }
      changed = relayout = true;
      break;
    }
    case Row::FontSize: {
      const uint8_t next = reader_settings_drawer::stepEnum(SETTINGS.fontSize, direction,
                                                             CrossPointSettings::FONT_SIZE_COUNT);
      if (next == SETTINGS.fontSize) return false;
      SETTINGS.fontSize = next;
      SETTINGS.fontSizePt = reader_font_preference::pointSizeFromLegacyIndex(next);
      changed = relayout = true;
      break;
    }
    case Row::LineSpacing: {
      const uint8_t next = reader_settings_drawer::stepRange(
          SETTINGS.lineSpacingPercent, direction, CrossPointSettings::LINE_SPACING_MIN_PERCENT,
          CrossPointSettings::LINE_SPACING_MAX_PERCENT, 5);
      changed = relayout = next != SETTINGS.lineSpacingPercent;
      SETTINGS.lineSpacingPercent = next;
      break;
    }
    case Row::ScreenMargin: {
      const uint8_t next = reader_settings_drawer::stepRange(
          SETTINGS.screenMargin, direction, CrossPointSettings::SCREEN_MARGIN_MIN,
          CrossPointSettings::SCREEN_MARGIN_MAX, CrossPointSettings::SCREEN_MARGIN_STEP);
      changed = relayout = next != SETTINGS.screenMargin;
      SETTINGS.screenMargin = next;
      break;
    }
    case Row::WordSpacing: {
      const uint8_t next = reader_settings_drawer::stepEnum(
          SETTINGS.wordSpacing, direction, static_cast<uint8_t>(std::size(READER_DRAWER_WORD_SPACING_IDS)));
      changed = relayout = next != SETTINGS.wordSpacing;
      SETTINGS.wordSpacing = next;
      break;
    }
    case Row::CharacterSpacing: {
      const uint8_t next = reader_settings_drawer::stepEnum(
          SETTINGS.characterSpacing, direction, static_cast<uint8_t>(std::size(READER_DRAWER_CHARACTER_SPACING_IDS)));
      changed = relayout = next != SETTINGS.characterSpacing;
      SETTINGS.characterSpacing = next;
      break;
    }
    case Row::TextDarkness: {
      const uint8_t next = reader_settings_drawer::stepEnum(
          SETTINGS.textDarkness, direction, static_cast<uint8_t>(std::size(READER_DRAWER_DARKNESS_IDS)));
      changed = next != SETTINGS.textDarkness;
      SETTINGS.textDarkness = next;
      break;
    }
    case Row::DarkMode:
      SETTINGS.readerDarkMode = SETTINGS.readerDarkMode ? 0 : 1;
      changed = true;
      break;
    case Row::StatusBarTop:
      SETTINGS.readerStatusBarTop = SETTINGS.readerStatusBarTop ? 0 : 1;
      changed = relayout = true;
      break;
    case Row::StatusBarBottom:
      SETTINGS.readerStatusBarBottom = SETTINGS.readerStatusBarBottom ? 0 : 1;
      changed = relayout = true;
      break;
    case Row::AutoPageTurn: {
      const uint8_t next = reader_settings_drawer::stepEnum(
          SETTINGS.autoPageTurnOption, direction, reader_auto_page_turn::OPTION_COUNT);
      changed = next != SETTINGS.autoPageTurnOption;
      setAutoPageTurn(next, false);
      break;
    }
    case Row::PageNote:
    case Row::Annotations:
    case Row::Presets:
    case Row::MoreSettings:
    case Row::Count:
      return false;
  }
  if (!changed) return false;
  readerSettingsSaveDebounce.schedule(millis());
  if (relayout) {
    readerSettingsRelayoutDebounce.schedule(millis());
    readerSettingsDrawerOnlyRedraw = true;
    requestUpdate();
  } else {
    pagesUntilFullRefresh = 1;
    requestUpdate();
  }
  return true;
}

bool TxtReaderActivity::handleReaderSettingsDrawerInput() {
  if (!readerSettingsDrawerOpen) return false;
  const bool touch = mappedInput.hasTouch();
  const auto category = static_cast<reader_settings_drawer::Category>(
      std::min<uint8_t>(readerSettingsDrawerCategory, reader_settings_drawer::CATEGORY_COUNT - 1));
  auto rowList = touch ? txt_reader_settings_drawer::rowsForCategory(category) : txt_reader_settings_drawer::allRows();
  int selectedLocal = reader_settings_drawer::localRowFor(
      rowList, txt_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected));
  if (selectedLocal < 0) {
    selectedLocal = 0;
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, selectedLocal);
  }
  const auto geometry = reader_settings_drawer::geometryFor(
      renderer.getScreenHeight(), renderer.getLineHeight(UI_10_FONT_ID), renderer.getLineHeight(SMALL_FONT_ID), touch,
      rowList.count, renderer.getScreenWidth());
  const auto close = [this] {
    flushReaderSettingsRelayout();
    flushReaderSettingsSave();
    readerSettingsDrawerOpen = false;
    readerSettingsDrawerOnlyRedraw = false;
    scheduleAutoPageTurn();
    skipNextButtonCheck = true;
    requestUpdate();
  };
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    close();
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    const Row row = static_cast<Row>(txt_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected));
    if (row == Row::PageNote) {
      openPageNoteEditor();
    } else if (row == Row::Annotations) {
      openAnnotations();
    } else if (row == Row::MoreSettings) {
      openFullReaderSettings();
    } else if (row == Row::Presets) {
      openReaderPresets();
    } else if (row == Row::DarkMode || row == Row::StatusBarTop || row == Row::StatusBarBottom) {
      adjustReaderSettingsDrawerValue(1);
    } else {
      close();
    }
    return true;
  }
  int touchX = 0;
  int touchY = 0;
  if (mappedInput.wasScreenTapped(touchX, touchY)) {
    if (touchY < geometry.top) {
      close();
      return true;
    }
    if (touch && touchY >= geometry.top + geometry.handleHeight &&
        touchY < geometry.top + geometry.handleHeight + geometry.tabHeight) {
      const auto nextCategory = reader_settings_drawer::categoryTabAt(touchX, renderer.getScreenWidth());
      if (nextCategory != readerSettingsDrawerCategory) {
        readerSettingsDrawerCategory = static_cast<uint8_t>(nextCategory);
        rowList =
            txt_reader_settings_drawer::rowsForCategory(static_cast<reader_settings_drawer::Category>(nextCategory));
        readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, 0);
        readerSettingsDrawerOnlyRedraw = true;
        requestUpdate();
      }
      return true;
    }
    const int visibleRow = geometry.visibleRowAt(touchY);
    if (visibleRow < 0) return true;
    selectedLocal =
        reader_settings_drawer::firstVisibleRow(selectedLocal, rowList.count, geometry.visibleRows) + visibleRow;
    selectedLocal = std::clamp(selectedLocal, 0, static_cast<int>(rowList.count) - 1);
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, selectedLocal);
    if (readerSettingsDrawerSelected == static_cast<int>(Row::PageNote)) {
      openPageNoteEditor();
    } else if (readerSettingsDrawerSelected == static_cast<int>(Row::Annotations)) {
      openAnnotations();
    } else if (readerSettingsDrawerSelected == static_cast<int>(Row::MoreSettings)) {
      openFullReaderSettings();
    } else if (readerSettingsDrawerSelected == static_cast<int>(Row::Presets)) {
      openReaderPresets();
    } else if (touchX < renderer.getScreenWidth() * 2 / 3) {
      readerSettingsDrawerOnlyRedraw = true;
      requestUpdate();
    } else {
      adjustReaderSettingsDrawerValue(touchX < renderer.getScreenWidth() * 5 / 6 ? -1 : 1);
    }
    return true;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (touch && (swipe == MappedInputManager::SwipeDir::Left || swipe == MappedInputManager::SwipeDir::Right)) {
    const int next =
        (static_cast<int>(readerSettingsDrawerCategory) + (swipe == MappedInputManager::SwipeDir::Right ? 1 : 2)) %
        reader_settings_drawer::CATEGORY_COUNT;
    readerSettingsDrawerCategory = static_cast<uint8_t>(next);
    rowList = txt_reader_settings_drawer::rowsForCategory(static_cast<reader_settings_drawer::Category>(next));
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, 0);
    readerSettingsDrawerOnlyRedraw = true;
    requestUpdate();
    return true;
  }
  if (swipe == MappedInputManager::SwipeDir::Up || swipe == MappedInputManager::SwipeDir::Down) {
    const int direction = swipe == MappedInputManager::SwipeDir::Up ? 1 : -1;
    selectedLocal = std::clamp(selectedLocal + direction, 0, static_cast<int>(rowList.count) - 1);
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, selectedLocal);
    readerSettingsDrawerOnlyRedraw = true;
    requestUpdate();
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Up)) {
    selectedLocal = std::max(0, selectedLocal - 1);
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, selectedLocal);
    readerSettingsDrawerOnlyRedraw = true;
    requestUpdate();
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Down)) {
    selectedLocal = std::min(static_cast<int>(rowList.count) - 1, selectedLocal + 1);
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, selectedLocal);
    readerSettingsDrawerOnlyRedraw = true;
    requestUpdate();
    return true;
  }
  if (mappedInput.wasScreenTouchDown(touchX, touchY) || mappedInput.isScreenTouchHeld(touchX, touchY)) return true;
  const int direction = (mappedInput.wasPressed(MappedInputManager::Button::Right) ||
                         mappedInput.wasPressed(MappedInputManager::Button::PageForward))
                            ? 1
                        : (mappedInput.wasPressed(MappedInputManager::Button::Left) ||
                           mappedInput.wasPressed(MappedInputManager::Button::PageBack))
                            ? -1
                            : 0;
  if (direction != 0) {
    const Row row = static_cast<Row>(txt_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected));
    if (row == Row::PageNote) {
      openPageNoteEditor();
    } else if (row == Row::Annotations) {
      openAnnotations();
    } else if (row == Row::MoreSettings) {
      openFullReaderSettings();
    } else if (row == Row::Presets) {
      openReaderPresets();
    } else if (!adjustReaderSettingsDrawerValue(direction)) {
      readerSettingsDrawerOnlyRedraw = true;
      requestUpdate();
    }
    return true;
  }
  return mappedInput.wasAnyPressed() || mappedInput.wasAnyReleased();
}

void TxtReaderActivity::renderReaderSettingsDrawer() const {
  if (!readerSettingsDrawerOpen) return;
  renderer.setUiScaleTextEnabled(true);
  const int uiLineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int hintLineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const bool touch = mappedInput.hasTouch();
  const auto category = static_cast<reader_settings_drawer::Category>(
      std::min<uint8_t>(readerSettingsDrawerCategory, reader_settings_drawer::CATEGORY_COUNT - 1));
  const auto rowList =
      touch ? txt_reader_settings_drawer::rowsForCategory(category) : txt_reader_settings_drawer::allRows();
  const auto geometry = reader_settings_drawer::geometryFor(renderer.getScreenHeight(), uiLineHeight, hintLineHeight,
                                                            touch, rowList.count, renderer.getScreenWidth());
  const int selected =
      std::max(0, reader_settings_drawer::localRowFor(
                      rowList, txt_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected)));
  const int firstRow = reader_settings_drawer::firstVisibleRow(selected, rowList.count, geometry.visibleRows);
  const bool dark = SETTINGS.readerDarkMode != 0 && renderer.getRenderMode() == GfxRenderer::BW;
  const auto& families = sdFontSystem.registry().getFamilies();
  char valueBuffer[64] = {};
  std::string valueStorage;
  auto resolveRow = [&](const int localIndex) {
    const int rowIndex = reader_settings_drawer::globalRowAt(rowList, localIndex);
    const Row row = static_cast<Row>(rowIndex);
    const char* value = "";
    bool toggle = false;
    bool checked = false;
    bool navigate = false;
    switch (row) {
      case Row::FontFamily:
        value = I18N.get(StrId::STR_NOTO_SERIF);
        if (SETTINGS.sdFontFamilyName[0] != '\0') {
          for (const auto& family : families) {
            if (family.name == SETTINGS.sdFontFamilyName) {
              value = family.name.c_str();
              break;
            }
          }
        }
        break;
      case Row::FontSize:
        if (SETTINGS.fontSizePt == 12 || SETTINGS.fontSizePt == 14 || SETTINGS.fontSizePt == 16 ||
            SETTINGS.fontSizePt == 18) {
          const uint8_t legacyIndex = reader_font_preference::legacyIndexFromPointSize(SETTINGS.fontSizePt);
          value = I18N.get(READER_DRAWER_FONT_SIZE_IDS[legacyIndex]);
        } else {
          std::snprintf(valueBuffer, sizeof(valueBuffer), "%u pt", static_cast<unsigned>(SETTINGS.fontSizePt));
          value = valueBuffer;
        }
        break;
      case Row::LineSpacing:
        std::snprintf(valueBuffer, sizeof(valueBuffer), "%u%%", static_cast<unsigned>(SETTINGS.lineSpacingPercent));
        value = valueBuffer;
        break;
      case Row::ScreenMargin:
        std::snprintf(valueBuffer, sizeof(valueBuffer), "%u px", static_cast<unsigned>(SETTINGS.screenMargin));
        value = valueBuffer;
        break;
      case Row::WordSpacing:
        value = I18N.get(READER_DRAWER_WORD_SPACING_IDS[
            std::min<size_t>(SETTINGS.wordSpacing, std::size(READER_DRAWER_WORD_SPACING_IDS) - 1)]);
        break;
      case Row::CharacterSpacing:
        value = I18N.get(READER_DRAWER_CHARACTER_SPACING_IDS[
            std::min<size_t>(SETTINGS.characterSpacing, std::size(READER_DRAWER_CHARACTER_SPACING_IDS) - 1)]);
        break;
      case Row::TextDarkness:
        value = I18N.get(READER_DRAWER_DARKNESS_IDS[
            std::min<size_t>(SETTINGS.textDarkness, std::size(READER_DRAWER_DARKNESS_IDS) - 1)]);
        break;
      case Row::DarkMode:
        toggle = true;
        checked = SETTINGS.readerDarkMode != 0;
        break;
      case Row::StatusBarTop:
        toggle = true;
        checked = SETTINGS.readerStatusBarTop != 0;
        break;
      case Row::StatusBarBottom:
        toggle = true;
        checked = SETTINGS.readerStatusBarBottom != 0;
        break;
      case Row::AutoPageTurn: {
        const uint8_t rate = reader_auto_page_turn::pagesPerMinute(SETTINGS.autoPageTurnOption);
        if (rate == 0)
          value = I18N.get(StrId::STR_STATE_OFF);
        else {
          std::snprintf(valueBuffer, sizeof(valueBuffer), "%u/min", static_cast<unsigned>(rate));
          value = valueBuffer;
        }
        break;
      }
      case Row::Presets:
        value = I18N.get(StrId::STR_SELECT);
        navigate = true;
        break;
      case Row::PageNote:
        value = I18N.get(StrId::STR_SELECT);
        navigate = true;
        break;
      case Row::Annotations:
        value = I18N.get(StrId::STR_SELECT);
        navigate = true;
        break;
      case Row::MoreSettings:
        value = I18N.get(StrId::STR_SELECT);
        navigate = true;
        break;
      case Row::Count:
        break;
    }
    valueStorage = renderer.truncatedText(UI_10_FONT_ID, value, std::max(1, renderer.getScreenWidth() / 2 - 26));
    return reader_settings_drawer::view::Row{I18N.get(READER_DRAWER_ROW_LABELS[rowIndex]),
                                             toggle ? nullptr : valueStorage.c_str(),
                                             true,
                                             toggle,
                                             checked,
                                             navigate};
  };
  const auto* categories = reader_settings_drawer::view::defaultCategories();
  const auto displayedCategory =
      touch ? category : txt_reader_settings_drawer::categoryForRow(readerSettingsDrawerSelected);
  const char* categoryTitle = categories[static_cast<uint8_t>(displayedCategory)].label;
  reader_settings_drawer::view::render(
      renderer, geometry, UI_10_FONT_ID, SMALL_FONT_ID, I18N.get(StrId::STR_READER_OPTIONS), categoryTitle, categories,
      static_cast<int>(displayedCategory), rowList.count, selected, firstRow, touch, dark,
      touch ? "Tap row to select · tap value to change" : "Up/Down select · Left/Right change",
      touch ? "Swipe to scroll · tap outside to close" : "OK open · Back close", resolveRow);
}

void TxtReaderActivity::initializeReader() {
  if (initialized) {
    return;
  }

  // Load a selected SD font only when a coalesced relayout is actually rendered.
  sdFontSystem.ensureLoaded(renderer);

  // Store current settings for cache validation
  cachedFontId = SETTINGS.getReaderFontId();
  cachedScreenMargin = SETTINGS.screenMargin;
  cachedLineSpacingPercent = std::clamp<uint8_t>(SETTINGS.lineSpacingPercent,
                                                  CrossPointSettings::LINE_SPACING_MIN_PERCENT,
                                                  CrossPointSettings::LINE_SPACING_MAX_PERCENT);
  cachedParagraphAlignment = SETTINGS.paragraphAlignment;
  cachedCharacterSpacing = std::min<uint8_t>(SETTINGS.characterSpacing, 10);
  cachedWordSpacing = std::min<uint8_t>(SETTINGS.wordSpacing, WordSpacing::MAX_VALUE);
  cachedWordSpacingExtra = cachedWordSpacing == WordSpacing::NORMAL
                               ? 0
                               : static_cast<int8_t>(WordSpacing::extra(renderer.getSpaceWidth(cachedFontId),
                                                                        cachedWordSpacing));

  // Calculate viewport dimensions
  renderer.getOrientedViewableTRBL(&cachedOrientedMarginTop, &cachedOrientedMarginRight, &cachedOrientedMarginBottom,
                                   &cachedOrientedMarginLeft);
  cachedOrientedMarginTop += cachedScreenMargin + UITheme::getTopStatusBarHeight();
  cachedOrientedMarginLeft += cachedScreenMargin;
  cachedOrientedMarginRight += cachedScreenMargin;
  cachedOrientedMarginBottom += std::max(cachedScreenMargin, static_cast<uint8_t>(UITheme::getBottomStatusBarHeight()));

  viewportWidth = renderer.getScreenWidth() - cachedOrientedMarginLeft - cachedOrientedMarginRight;
  const int viewportHeight = renderer.getScreenHeight() - cachedOrientedMarginTop - cachedOrientedMarginBottom;
  const int lineHeight = reader_settings_drawer::scaledLineHeight(renderer.getLineHeight(cachedFontId),
                                                                   cachedLineSpacingPercent);

  linesPerPage = viewportHeight / lineHeight;
  if (linesPerPage < 1) linesPerPage = 1;

  LOG_DBG("TRS", "Viewport: %dx%d, lines per page: %d", viewportWidth, viewportHeight, linesPerPage);

  // Try to load cached page index first
  if (!loadPageIndexCache()) {
    // Cache not found, build page index
    buildPageIndex();
    // Save to cache for next time
    savePageIndexCache();
  }

  // Load saved progress
  loadProgress();

  initialized = true;
  scheduleAutoPageTurn();
}

void TxtReaderActivity::buildPageIndex() {
  pageOffsets.clear();
  pageOffsets.push_back(0);  // First page starts at offset 0

  size_t offset = 0;
  const size_t fileSize = txt->getFileSize();

  LOG_DBG("TRS", "Building page index for %zu bytes...", fileSize);

  GUI.drawPopup(renderer, tr(STR_INDEXING));

  while (offset < fileSize) {
    std::vector<std::string> tempLines;
    size_t nextOffset = offset;

    if (!loadPageAtOffset(offset, tempLines, nextOffset)) {
      break;
    }

    if (nextOffset <= offset) {
      // No progress made, avoid infinite loop
      break;
    }

    offset = nextOffset;
    if (offset < fileSize) {
      pageOffsets.push_back(offset);
    }

    // Yield to other tasks periodically
    if (pageOffsets.size() % 20 == 0) {
      vTaskDelay(1);
    }
  }

  totalPages = pageOffsets.size();
  LOG_DBG("TRS", "Built page index: %d pages", totalPages);
}

bool TxtReaderActivity::loadPageAtOffset(size_t offset, std::vector<std::string>& outLines, size_t& nextOffset) {
  outLines.clear();
  const size_t fileSize = txt->getFileSize();

  if (offset >= fileSize) {
    return false;
  }

  // Read a chunk from file
  size_t chunkSize = std::min(CHUNK_SIZE, fileSize - offset);
  auto* buffer = static_cast<uint8_t*>(malloc(chunkSize + 1));
  if (!buffer) {
    LOG_ERR("TRS", "Failed to allocate %zu bytes", chunkSize);
    return false;
  }

  if (!txt->readContent(buffer, offset, chunkSize)) {
    free(buffer);
    return false;
  }
  buffer[chunkSize] = '\0';

  // Prime the SD card font's advance table with this chunk's codepoints.
  // Without this, every getTextAdvanceX() call in the wrap loop below triggers
  // on-demand glyph loads through the 8-slot overflow ring buffer, which
  // thrashes for any text with more than 8 unique chars (i.e. all English),
  // floods the heap with short-lived bitmap allocations, and eventually
  // corrupts FreeRTOS state. The advance table persists across calls per
  // font, so the cost amortizes to ~ASCII-size after the first chunk.
  if (renderer.isSdCardFont(cachedFontId)) {
    renderer.ensureSdCardFontReady(cachedFontId, reinterpret_cast<const char*>(buffer), /*styleMask=*/0x01);
  }

  // Parse lines from buffer
  size_t pos = 0;

  while (pos < chunkSize && static_cast<int>(outLines.size()) < linesPerPage) {
    // Find end of line
    size_t lineEnd = pos;
    while (lineEnd < chunkSize && buffer[lineEnd] != '\n') {
      lineEnd++;
    }

    // Check if we have a complete line
    bool lineComplete = (lineEnd < chunkSize) || (offset + lineEnd >= fileSize);

    if (!lineComplete && static_cast<int>(outLines.size()) > 0) {
      // Incomplete line and we already have some lines, stop here
      break;
    }

    // Calculate the actual length of line content in the buffer (excluding newline)
    size_t lineContentLen = lineEnd - pos;

    // Check for carriage return
    bool hasCR = (lineContentLen > 0 && buffer[pos + lineContentLen - 1] == '\r');
    size_t displayLen = hasCR ? lineContentLen - 1 : lineContentLen;

    // Extract line content for display (without CR/LF)
    std::string line(reinterpret_cast<char*>(buffer + pos), displayLen);

    // Track position within this source line (in bytes from pos)
    size_t lineBytePos = 0;

    // Emit at least one visual line for each source line (including blank lines),
    // then continue with wrapping when needed.
    do {
      if (line.empty()) {
        outLines.emplace_back();
        break;
      }

      int lineWidth = renderer.getTextAdvanceX(cachedFontId, line.c_str(), EpdFontFamily::REGULAR,
                                                    CrossPointSettings::characterSpacingLevel(cachedCharacterSpacing),
                                                    cachedWordSpacingExtra);

      if (lineWidth <= viewportWidth) {
        outLines.push_back(line);
        lineBytePos = displayLen;  // Consumed entire display content
        line.clear();
        break;
      }

      // Find break point
      size_t breakPos = line.length();
      while (breakPos > 0 && renderer.getTextAdvanceX(cachedFontId, line.substr(0, breakPos).c_str(),
                                                      EpdFontFamily::REGULAR,
                                                      CrossPointSettings::characterSpacingLevel(cachedCharacterSpacing),
                                                      cachedWordSpacingExtra) > viewportWidth) {
        // Try to break at space
        size_t spacePos = line.rfind(' ', breakPos - 1);
        if (spacePos != std::string::npos && spacePos > 0) {
          breakPos = spacePos;
        } else {
          // Break at character boundary for UTF-8
          breakPos--;
          // Make sure we don't break in the middle of a UTF-8 sequence
          while (breakPos > 0 && (line[breakPos] & 0xC0) == 0x80) {
            breakPos--;
          }
        }
      }

      if (breakPos == 0) {
        breakPos = 1;
      }

      outLines.push_back(line.substr(0, breakPos));

      // Skip space at break point
      size_t skipChars = breakPos;
      if (breakPos < line.length() && line[breakPos] == ' ') {
        skipChars++;
      }
      lineBytePos += skipChars;
      line = line.substr(skipChars);
    } while (!line.empty() && static_cast<int>(outLines.size()) < linesPerPage);

    // Determine how much of the source buffer we consumed
    if (line.empty()) {
      // Fully consumed this source line, move past the newline
      pos = lineEnd + 1;
    } else {
      // Partially consumed - page is full mid-line
      // Move pos to where we stopped in the line (NOT past the line)
      pos = pos + lineBytePos;
      break;
    }
  }

  // Ensure we make progress even if calculations go wrong
  if (pos == 0 && !outLines.empty()) {
    // Fallback: at minimum, consume something to avoid infinite loop
    pos = 1;
  }

  nextOffset = offset + pos;

  // Make sure we don't go past the file
  if (nextOffset > fileSize) {
    nextOffset = fileSize;
  }

  free(buffer);

  return !outLines.empty();
}

void TxtReaderActivity::render(RenderLock&&) {
  renderer.setUiScaleTextEnabled(true);
  if (!txt) {
    return;
  }

  renderer.setDarkMode(SETTINGS.readerDarkMode != 0);
  renderer.setRenderMode(GfxRenderer::BW);

  // Initialize reader if not done
  if (!initialized) {
    initializeReader();
  }

  if (readerSettingsDrawerOnlyRedraw && readerSettingsDrawerOpen && !pageOffsets.empty()) {
    readerSettingsDrawerOnlyRedraw = false;
    renderReaderSettingsDrawer();
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  if (pageOffsets.empty()) {
    renderer.clearScreen();
    renderer.drawCenteredText(UI_12_FONT_ID, 300, tr(STR_EMPTY_FILE), true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    return;
  }

  // Bounds check
  if (currentPage < 0) currentPage = 0;
  if (currentPage >= totalPages) currentPage = totalPages - 1;

  // Load current page content
  size_t offset = pageOffsets[currentPage];
  size_t nextOffset;
  currentPageLines.clear();
  loadPageAtOffset(offset, currentPageLines, nextOffset);

  renderer.clearScreen();
  renderPage();

  // Save progress
  saveProgress();
}

void TxtReaderActivity::renderPage() {
  const GfxRenderer::TextDarknessScope textDarkness(renderer, SETTINGS.textDarkness);
  const int lineHeight = reader_settings_drawer::scaledLineHeight(renderer.getLineHeight(cachedFontId),
                                                                   cachedLineSpacingPercent);
  const int contentWidth = viewportWidth;

  // Render text lines with alignment
  auto renderLines = [&]() {
    int y = cachedOrientedMarginTop;
    for (const auto& line : currentPageLines) {
      if (!line.empty()) {
        int x = cachedOrientedMarginLeft;
        const bool lineIsRtl = BidiUtils::startsWithRtl(line.c_str(), BidiUtils::RTL_PARAGRAPH_PROBE_DEPTH);
        uint8_t effectiveAlignment = cachedParagraphAlignment;
        if (lineIsRtl && (effectiveAlignment == CrossPointSettings::LEFT_ALIGN ||
                          effectiveAlignment == CrossPointSettings::JUSTIFIED)) {
          effectiveAlignment = CrossPointSettings::RIGHT_ALIGN;
        }
        const int textWidth = renderer.getTextAdvanceX(cachedFontId, line.c_str(), EpdFontFamily::REGULAR,
                                                            CrossPointSettings::characterSpacingLevel(cachedCharacterSpacing),
                                                            cachedWordSpacingExtra);

        // Apply text alignment
        switch (effectiveAlignment) {
          case CrossPointSettings::LEFT_ALIGN:
          default:
            // x already set to left margin
            break;
          case CrossPointSettings::CENTER_ALIGN: {
            x = cachedOrientedMarginLeft + (contentWidth - textWidth) / 2;
            break;
          }
          case CrossPointSettings::RIGHT_ALIGN: {
            x = cachedOrientedMarginLeft + contentWidth - textWidth;
            break;
          }
          case CrossPointSettings::JUSTIFIED:
            // For plain text, justified is treated as left-aligned
            // (true justification would require word spacing adjustments)
            break;
        }

        renderer.drawText(cachedFontId, x, y, line.c_str(), true, EpdFontFamily::REGULAR,
                          BidiUtils::BidiBaseDir::AUTO,
                          CrossPointSettings::characterSpacingLevel(cachedCharacterSpacing), cachedWordSpacingExtra);
      }
      y += lineHeight;
    }
  };

  // Font prewarm: scan pass accumulates text, then prewarm, then real render
  auto* fcm = renderer.getFontCacheManager();
  auto scope = fcm->createPrewarmScope();
  renderLines();  // scan pass — text accumulated, no drawing
  scope.endScanAndPrewarm();

  // BW rendering
  renderLines();
  renderStatusBar();

  ReaderUtils::displayWithRefreshCycle(renderer, pagesUntilFullRefresh);

  if (SETTINGS.textAntiAliasing) {
    ReaderUtils::renderAntiAliased(renderer, [&renderLines]() { renderLines(); });
  }
  if (readerSettingsDrawerOpen) {
    renderReaderSettingsDrawer();
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
  }
  // scope destructor clears font cache via FontCacheManager
}

void TxtReaderActivity::renderStatusBar() const {
  const float progress = totalPages > 0 ? (currentPage + 1) * 100.0f / totalPages : 0;
  std::string title;
  const auto sb = SETTINGS.statusBarSpec();
  if (SETTINGS.statusBarSpecForEdge(true).showsTitle() || SETTINGS.statusBarSpecForEdge(false).showsTitle()) {
    title = txt->getTitle();
  }
  if (sb.showTop) GUI.drawStatusBar(renderer, progress, currentPage + 1, totalPages, title, 0, 0, true, false, false, false, true);
  if (sb.showBottom) GUI.drawStatusBar(renderer, progress, currentPage + 1, totalPages, title);
}

void TxtReaderActivity::saveProgress() const {
  uint8_t data[4];
  data[0] = currentPage & 0xFF;
  data[1] = (currentPage >> 8) & 0xFF;
  data[2] = 0;
  data[3] = 0;
  if (!ProgressFile::writeAtomic(txt->getCachePath(), data, sizeof(data))) {
    LOG_ERR("TRS", "Failed to save progress: page %d", currentPage);
  }
}

void TxtReaderActivity::loadProgress() {
  HalFile f;
  if (ProgressFile::openForRead("TRS", txt->getCachePath(), f)) {
    uint8_t data[4];
    if (f.read(data, 4) == 4) {
      currentPage = data[0] + (data[1] << 8);
      if (currentPage >= totalPages) {
        currentPage = totalPages - 1;
      }
      if (currentPage < 0) {
        currentPage = 0;
      }
      LOG_DBG("TRS", "Loaded progress: page %d/%d", currentPage, totalPages);
    }
  }
}

bool TxtReaderActivity::loadPageIndexCache() {
  // Cache file format (using serialization module):
  // - uint32_t: magic "TXTI"
  // - uint8_t: cache version
  // - uint32_t: file size (to validate cache)
  // - int32_t: viewport width
  // - int32_t: lines per page
  // - int32_t: font ID (to invalidate cache on font change)
  // - int32_t: screen margin (to invalidate cache on margin change)
  // - uint8_t: paragraph alignment (to invalidate cache on alignment change)
  // - uint8_t: line spacing percentage (to invalidate cached pagination)
  // - uint8_t: character and word spacing indexes (to invalidate wrapping changes)
  // - uint32_t: total pages count
  // - N * uint32_t: page offsets

  std::string cachePath = txt->getCachePath() + "/index.bin";
  HalFile f;
  if (!Storage.openFileForRead("TRS", cachePath, f)) {
    LOG_DBG("TRS", "No page index cache found");
    return false;
  }

  // Read and validate header using serialization module
  uint32_t magic;
  serialization::readPod(f, magic);
  if (magic != CACHE_MAGIC) {
    LOG_DBG("TRS", "Cache magic mismatch, rebuilding");
    return false;
  }

  uint8_t version;
  serialization::readPod(f, version);
  if (version != CACHE_VERSION) {
    LOG_DBG("TRS", "Cache version mismatch (%d != %d), rebuilding", version, CACHE_VERSION);
    return false;
  }

  uint32_t fileSize;
  serialization::readPod(f, fileSize);
  if (fileSize != txt->getFileSize()) {
    LOG_DBG("TRS", "Cache file size mismatch, rebuilding");
    return false;
  }

  int32_t cachedWidth;
  serialization::readPod(f, cachedWidth);
  if (cachedWidth != viewportWidth) {
    LOG_DBG("TRS", "Cache viewport width mismatch, rebuilding");
    return false;
  }

  int32_t cachedLines;
  serialization::readPod(f, cachedLines);
  if (cachedLines != linesPerPage) {
    LOG_DBG("TRS", "Cache lines per page mismatch, rebuilding");
    return false;
  }

  int32_t fontId;
  serialization::readPod(f, fontId);
  if (fontId != cachedFontId) {
    LOG_DBG("TRS", "Cache font ID mismatch (%d != %d), rebuilding", fontId, cachedFontId);
    return false;
  }

  int32_t margin;
  serialization::readPod(f, margin);
  if (margin != cachedScreenMargin) {
    LOG_DBG("TRS", "Cache screen margin mismatch, rebuilding");
    return false;
  }

  uint8_t alignment;
  serialization::readPod(f, alignment);
  if (alignment != cachedParagraphAlignment) {
    LOG_DBG("TRS", "Cache paragraph alignment mismatch, rebuilding");
    return false;
  }

  uint8_t lineSpacingPercent;
  serialization::readPod(f, lineSpacingPercent);
  if (lineSpacingPercent != cachedLineSpacingPercent) {
    LOG_DBG("TRS", "Cache line spacing mismatch, rebuilding");
    return false;
  }

  uint8_t characterSpacing;
  serialization::readPod(f, characterSpacing);
  if (characterSpacing != cachedCharacterSpacing) {
    LOG_DBG("TRS", "Cache character spacing mismatch, rebuilding");
    return false;
  }

  uint8_t wordSpacing;
  serialization::readPod(f, wordSpacing);
  if (wordSpacing != cachedWordSpacing) {
    LOG_DBG("TRS", "Cache word spacing mismatch, rebuilding");
    return false;
  }

  uint32_t numPages;
  serialization::readPod(f, numPages);

  // Read page offsets
  pageOffsets.clear();
  pageOffsets.reserve(numPages);

  for (uint32_t i = 0; i < numPages; i++) {
    uint32_t offset;
    serialization::readPod(f, offset);
    pageOffsets.push_back(offset);
  }

  totalPages = pageOffsets.size();
  LOG_DBG("TRS", "Loaded page index cache: %d pages", totalPages);
  return true;
}

void TxtReaderActivity::savePageIndexCache() const {
  std::string cachePath = txt->getCachePath() + "/index.bin";
  HalFile f;
  if (!Storage.openFileForWrite("TRS", cachePath, f)) {
    LOG_ERR("TRS", "Failed to save page index cache");
    return;
  }

  // Write header using serialization module
  serialization::writePod(f, CACHE_MAGIC);
  serialization::writePod(f, CACHE_VERSION);
  serialization::writePod(f, static_cast<uint32_t>(txt->getFileSize()));
  serialization::writePod(f, static_cast<int32_t>(viewportWidth));
  serialization::writePod(f, static_cast<int32_t>(linesPerPage));
  serialization::writePod(f, static_cast<int32_t>(cachedFontId));
  serialization::writePod(f, static_cast<int32_t>(cachedScreenMargin));
  serialization::writePod(f, cachedParagraphAlignment);
  serialization::writePod(f, cachedLineSpacingPercent);
  serialization::writePod(f, cachedCharacterSpacing);
  serialization::writePod(f, cachedWordSpacing);
  serialization::writePod(f, static_cast<uint32_t>(pageOffsets.size()));

  // Write page offsets
  for (size_t offset : pageOffsets) {
    serialization::writePod(f, static_cast<uint32_t>(offset));
  }

  LOG_DBG("TRS", "Saved page index cache: %d pages", totalPages);
}

ScreenshotInfo TxtReaderActivity::getScreenshotInfo() const {
  ScreenshotInfo info;
  info.readerType = ScreenshotInfo::ReaderType::Txt;
  if (txt) {
    const std::string t = txt->getTitle();
    snprintf(info.title, sizeof(info.title), "%s", t.c_str());
  }
  info.currentPage = currentPage + 1;
  info.totalPages = totalPages;
  info.progressPercent = totalPages > 0 ? static_cast<int>((currentPage + 1) * 100.0f / totalPages + 0.5f) : 0;
  if (info.progressPercent > 100) info.progressPercent = 100;
  return info;
}

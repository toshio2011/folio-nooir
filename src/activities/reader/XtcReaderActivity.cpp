/**
 * XtcReaderActivity.cpp
 *
 * XTC ebook reader activity implementation
 * Displays pre-rendered XTC pages on e-ink display
 */

#include "XtcReaderActivity.h"

#include <Arduino.h>
#include <Epub/blocks/ImageBlock.h>
#include <FontCacheManager.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <I18n.h>
#include <XtcFrameGeometry.h>

#include <algorithm>
#include <climits>
#include <cstdio>
#include <iterator>

#include "BleInput.h"
#include "BookStateStore.h"
#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "EpubReaderClippingListActivity.h"
#include "EpubReaderPercentSelectionActivity.h"
#include "KOReaderCredentialStore.h"
#include "KOReaderSyncActivity.h"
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
#include "XtcReaderBookmarksActivity.h"
#include "XtcReaderChapterSelectionActivity.h"
#include "activities/home/ReadingStatsActivity.h"
#include "activities/reader/XtcRenderMemoryPolicy.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/BookmarkFile.h"
#include "util/ClipFile.h"
#include "util/HeapLifetimeDiagnostics.h"
#include "util/QuickActions.h"
#include "util/ReaderMemoryDiagnostics.h"
#include "util/ScreenshotUtil.h"

namespace {
enum class XtchRenderPass { Base, Lsb, Msb };
using XtcDrawerRow = xtc_reader_settings_drawer::Row;
constexpr StrId XTC_DRAWER_ROW_LABELS[] = {
    StrId::STR_DARK,          StrId::STR_PAGE_FIT,          StrId::STR_XTC_STATUS_BAR,
    StrId::STR_AUTO_TURN_PAGES_PER_MIN, StrId::STR_ORIENTATION, StrId::STR_READING_DIRECTION,
    StrId::STR_ADD_NOTE, StrId::STR_CLIPPINGS, StrId::STR_READER_PRESETS, StrId::STR_SETTINGS_TITLE};
constexpr StrId XTC_DRAWER_ORIENTATION_IDS[] = {StrId::STR_PORTRAIT, StrId::STR_LANDSCAPE_CW,
                                                StrId::STR_INVERTED, StrId::STR_LANDSCAPE_CCW};
constexpr StrId XTC_DRAWER_DIRECTION_IDS[] = {StrId::STR_DIR_LEFT, StrId::STR_DIR_RIGHT};

// XTCH stores two 2-bit planes in column-major order. Keep the page itself out
// of heap memory, but use a larger SD chunk and preserve the B/W framebuffer in
// GfxRenderer's non-contiguous 8 KB chunks so the base plane is not reread.
bool mappedPixelRect(const xtc_frame::Mapping& mapping, const uint16_t sourceX, const uint16_t sourceY,
                     xtc_frame::Rect& destination) {
  const auto& source = mapping.source;
  if (!mapping.valid || sourceX < source.x || sourceY < source.y ||
      static_cast<uint32_t>(sourceX) >= static_cast<uint32_t>(source.x) + source.width ||
      static_cast<uint32_t>(sourceY) >= static_cast<uint32_t>(source.y) + source.height) {
    return false;
  }
  if (source.x == 0 && source.y == 0 && mapping.destination.width == source.width &&
      mapping.destination.height == source.height) {
    destination = {static_cast<uint16_t>(mapping.destination.x + sourceX),
                   static_cast<uint16_t>(mapping.destination.y + sourceY), 1, 1};
    return true;
  }
  const uint32_t relativeX = sourceX - source.x;
  const uint32_t relativeY = sourceY - source.y;
  const uint32_t left = mapping.destination.x + relativeX * mapping.destination.width / source.width;
  const uint32_t right = mapping.destination.x + (relativeX + 1) * mapping.destination.width / source.width;
  const uint32_t top = mapping.destination.y + relativeY * mapping.destination.height / source.height;
  const uint32_t bottom = mapping.destination.y + (relativeY + 1) * mapping.destination.height / source.height;
  if (right <= left || bottom <= top || right > UINT16_MAX || bottom > UINT16_MAX) return false;
  destination = {static_cast<uint16_t>(left), static_cast<uint16_t>(top), static_cast<uint16_t>(right - left),
                 static_cast<uint16_t>(bottom - top)};
  return true;
}

void fillMappedCell(GfxRenderer& renderer, const xtc_frame::Rect& destination, const bool state) {
  // Most source pixels remain 1:1 even when a narrow crop or small fit margin
  // makes the overall mapping non-identity. Keep those writes on drawPixel's
  // hot path instead of paying fillRect's clipping/setup cost per source pixel.
  if (destination.width == 1 && destination.height == 1) {
    renderer.drawPixel(destination.x, destination.y, state);
  } else {
    renderer.fillRect(destination.x, destination.y, destination.width, destination.height, state);
  }
}

bool streamXtchRenderPass(const Xtc& xtc, const uint32_t pageIndex, const uint16_t pageWidth,
                          const uint16_t pageHeight, const xtc_frame::Mapping& mapping, GfxRenderer& renderer,
                          const XtchRenderPass pass, const bool darkMode) {
  const size_t planeSize = (static_cast<size_t>(pageWidth) * pageHeight + 7) / 8;
  const size_t colBytes = (pageHeight + 7) / 8;
  const xtc::XtcError error = xtc.loadPageStreaming(
      pageIndex,
      [&](const uint8_t* data, const size_t size, const size_t offset) {
        for (size_t i = 0; i < size; ++i) {
          const size_t absoluteOffset = offset + i;
          const bool secondPlane = absoluteOffset >= planeSize;
          const size_t planeOffset = secondPlane ? absoluteOffset - planeSize : absoluteOffset;
          const size_t column = planeOffset / colBytes;
          if (column >= pageWidth) continue;

          const uint16_t x = static_cast<uint16_t>(pageWidth - 1 - column);
          const uint16_t yBase = static_cast<uint16_t>((planeOffset % colBytes) * 8);
          for (uint8_t bit = 0; bit < 8 && yBase + bit < pageHeight; ++bit) {
            const uint16_t y = static_cast<uint16_t>(yBase + bit);
            const bool rawBitSet = ((data[i] >> (7 - bit)) & 1U) != 0;
            const bool bitSet = darkMode ? !rawBitSet : rawBitSet;
            xtc_frame::Rect destination;
            if (!mappedPixelRect(mapping, x, y, destination)) continue;
            switch (pass) {
              case XtchRenderPass::Base:
                if (darkMode) {
                  if (!secondPlane && !rawBitSet) {
                    fillMappedCell(renderer, destination, true);
                  } else if (secondPlane && rawBitSet) {
                    fillMappedCell(renderer, destination, false);
                  }
                } else if (rawBitSet) {
                  fillMappedCell(renderer, destination, true);
                }
                break;
              case XtchRenderPass::Lsb:
                if (!secondPlane) {
                  if (!bitSet) fillMappedCell(renderer, destination, false);
                } else if (!bitSet) {
                  fillMappedCell(renderer, destination, true);
                }
                break;
              case XtchRenderPass::Msb:
                if (!secondPlane && bitSet) {
                  fillMappedCell(renderer, destination, false);
                } else if (secondPlane && bitSet) {
                  for (uint16_t dy = destination.y; dy < destination.y + destination.height; ++dy) {
                    for (uint16_t dx = destination.x; dx < destination.x + destination.width; ++dx) {
                      renderer.drawPixel(dx, dy, !renderer.isPixelBlack(dx, dy));
                    }
                  }
                }
                break;
            }
          }
        }
      },
      8192);
  if (error == xtc::XtcError::OK) return true;
  LOG_ERR("XTR", "Failed to stream XTCH page %lu: %s", pageIndex, xtc::errorToString(error));
  return false;
}
}  // namespace

void XtcReaderActivity::requestExitToHome() {
  if (exitHomePending) return;
  exitHomePending = true;
  exitPopupShown = false;
  requestUpdate(true);
}

void XtcReaderActivity::openReaderSettingsDrawer() {
  if (readerSettingsDrawerOpen || !xtc || currentPage >= xtc->getPageCount()) return;
  readerSettingsDrawerOpen = true;
  readerSettingsDrawerOnlyRedraw = false;
  readerSettingsDrawerSelected = 0;
  readerSettingsDrawerCategory = static_cast<uint8_t>(reader_settings_drawer::Category::Reader);
  // A modal overlay must not let an unattended raster page turn behind it.
  nextAutoTurnMs = 0;
  requestUpdate();
}

void XtcReaderActivity::closeReaderSettingsDrawer() {
  if (!readerSettingsDrawerOpen) return;
  readerSettingsDrawerOpen = false;
  readerSettingsDrawerOnlyRedraw = false;
  updateAutoPageTurn(autoTurnOption);  // Start a fresh interval; do not catch up a paused turn.
  skipNextButtonCheck = true;
  requestUpdate();
}

void XtcReaderActivity::openReaderPresets() {
  startActivityForResult(std::make_unique<ReaderPresetsActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           const auto* settings = std::get_if<ReaderSettingsResult>(&result.data);
                           if (settings && settings->changed) {
                             ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
                             updateAutoPageTurn(SETTINGS.autoPageTurnOption);
                           }
                           pagesUntilFullRefresh = 1;
                           readerSettingsDrawerOnlyRedraw = false;
                           skipNextButtonCheck = true;
                           requestUpdate();
                         });
}

void XtcReaderActivity::openPageNoteEditor() {
  if (!xtc || currentPage > UINT16_MAX) return;
  const uint16_t page = static_cast<uint16_t>(currentPage);
  std::vector<ClippingEntry> saved;
  std::vector<std::string> notes;
  ClipFile::load(xtc->getPath(), saved, notes);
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
        if (!result.isCancelled && keyboard && xtc) {
          const uint32_t pageCount = xtc->getPageCount();
          const float progress = pageCount > 1
                                    ? static_cast<float>(currentPage) / static_cast<float>(pageCount - 1)
                                    : 0.0f;
          if (!ClipFile::savePageAnnotation(xtc->getPath(), page, 0, progress, keyboard->text)) {
            LOG_ERR("CLP", "Could not save raster page note");
          }
        }
        updateAutoPageTurn(autoTurnOption);
        pagesUntilFullRefresh = 1;
        skipNextButtonCheck = true;
        requestUpdate();
      });
}

void XtcReaderActivity::openAnnotations() {
  if (!xtc) return;
  const std::string path = xtc->getPath();
  const std::string title = xtc->getTitle();
  readerSettingsDrawerOpen = false;
  readerSettingsDrawerOnlyRedraw = false;
  nextAutoTurnMs = 0;
  skipNextButtonCheck = true;
  startActivityForResult(
      std::make_unique<EpubReaderClippingListActivity>(renderer, mappedInput, path, title),
      [this](const ActivityResult&) {
        updateAutoPageTurn(autoTurnOption);
        pagesUntilFullRefresh = 1;
        skipNextButtonCheck = true;
        requestUpdate();
      });
}

bool XtcReaderActivity::adjustReaderSettingsDrawerValue(const int direction) {
  if (direction == 0) return false;
  const auto row = static_cast<XtcDrawerRow>(
      xtc_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected));
  bool changed = false;
  switch (row) {
    case XtcDrawerRow::DarkMode:
      SETTINGS.readerDarkMode = SETTINGS.readerDarkMode ? 0 : 1;
      changed = true;
      break;
    case XtcDrawerRow::PageFit:
      SETTINGS.xtcPageFitMode = xtc_reader_settings_drawer::stepEnum(
          SETTINGS.xtcPageFitMode, direction, CrossPointSettings::XTC_PAGE_FIT_MODE_COUNT);
      changed = true;
      break;
    case XtcDrawerRow::StatusBar:
      SETTINGS.xtcStatusBarMode = xtc_reader_settings_drawer::stepEnum(
          SETTINGS.xtcStatusBarMode, direction, CrossPointSettings::XTC_STATUS_BAR_MODE_COUNT);
      changed = true;
      break;
    case XtcDrawerRow::AutoPageTurn:
      updateAutoPageTurn(xtc_reader_settings_drawer::stepEnum(autoTurnOption, direction, 5));
      readerSettingsDrawerOnlyRedraw = true;
      requestUpdate();
      return true;
    case XtcDrawerRow::Orientation:
      SETTINGS.orientation = xtc_reader_settings_drawer::stepEnum(
          SETTINGS.orientation, direction, CrossPointSettings::ORIENTATION_COUNT);
      ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
      changed = true;
      break;
    case XtcDrawerRow::ReadingDirection:
      SETTINGS.xtcReadingDirection = xtc_reader_settings_drawer::stepEnum(
          SETTINGS.xtcReadingDirection, direction, CrossPointSettings::XTC_READING_DIRECTION_COUNT);
      changed = true;
      break;
    case XtcDrawerRow::PageNote:
    case XtcDrawerRow::Annotations:
    case XtcDrawerRow::Presets:
    case XtcDrawerRow::MoreSettings:
    case XtcDrawerRow::Count:
      return false;
  }
  if (!changed) return false;
  ReaderPersonalizationStore::saveCurrent();
  pagesUntilFullRefresh = 1;
  readerSettingsDrawerOnlyRedraw = false;
  requestUpdate();
  return true;
}

bool XtcReaderActivity::handleReaderSettingsDrawerInput() {
  if (!readerSettingsDrawerOpen) return false;
  const bool touch = mappedInput.hasTouch();
  const auto category = static_cast<reader_settings_drawer::Category>(
      std::min<uint8_t>(readerSettingsDrawerCategory, reader_settings_drawer::CATEGORY_COUNT - 1));
  auto rowList = touch ? xtc_reader_settings_drawer::rowsForCategory(category) : xtc_reader_settings_drawer::allRows();
  int selectedLocal = reader_settings_drawer::localRowFor(
      rowList, xtc_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected));
  if (selectedLocal < 0) {
    selectedLocal = 0;
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, selectedLocal);
  }
  const auto geometry = reader_settings_drawer::geometryFor(
      renderer.getScreenHeight(), renderer.getLineHeight(UI_10_FONT_ID), renderer.getLineHeight(SMALL_FONT_ID), touch,
      rowList.count, renderer.getScreenWidth());
  const auto rowForSelection = [this] {
    return static_cast<XtcDrawerRow>(xtc_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected));
  };
  const auto openSelectedAction = [this, &rowForSelection] {
    switch (rowForSelection()) {
      case XtcDrawerRow::PageNote:
        openPageNoteEditor();
        return true;
      case XtcDrawerRow::Annotations:
        openAnnotations();
        return true;
      case XtcDrawerRow::Presets:
        openReaderPresets();
        return true;
      case XtcDrawerRow::MoreSettings:
        readerSettingsDrawerOpen = false;
        readerSettingsDrawerOnlyRedraw = false;
        updateAutoPageTurn(autoTurnOption);
        openReaderMenu();
        return true;
      default:
        return false;
    }
  };
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    closeReaderSettingsDrawer();
    return true;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    if (!openSelectedAction()) {
      if (rowForSelection() == XtcDrawerRow::DarkMode)
        adjustReaderSettingsDrawerValue(1);
      else
        closeReaderSettingsDrawer();
    }
    return true;
  }
  int touchX = 0;
  int touchY = 0;
  if (mappedInput.wasScreenTapped(touchX, touchY)) {
    if (touchY < geometry.top) {
      closeReaderSettingsDrawer();
      return true;
    }
    if (touch && touchY >= geometry.top + geometry.handleHeight &&
        touchY < geometry.top + geometry.handleHeight + geometry.tabHeight) {
      const auto nextCategory = reader_settings_drawer::categoryTabAt(touchX, renderer.getScreenWidth());
      if (nextCategory != readerSettingsDrawerCategory) {
        readerSettingsDrawerCategory = static_cast<uint8_t>(nextCategory);
        rowList =
            xtc_reader_settings_drawer::rowsForCategory(static_cast<reader_settings_drawer::Category>(nextCategory));
        readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, 0);
        readerSettingsDrawerOnlyRedraw = true;
        requestUpdate();
      }
      return true;
    }
    const int visible = geometry.visibleRowAt(touchY);
    if (visible < 0) return true;
    selectedLocal =
        reader_settings_drawer::firstVisibleRow(selectedLocal, rowList.count, geometry.visibleRows) + visible;
    selectedLocal = std::clamp(selectedLocal, 0, static_cast<int>(rowList.count) - 1);
    readerSettingsDrawerSelected = reader_settings_drawer::globalRowAt(rowList, selectedLocal);
    const auto selectedRow = rowForSelection();
    if (selectedRow == XtcDrawerRow::Presets || selectedRow == XtcDrawerRow::MoreSettings) {
      openSelectedAction();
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
    rowList = xtc_reader_settings_drawer::rowsForCategory(static_cast<reader_settings_drawer::Category>(next));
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
    if (!openSelectedAction() && !adjustReaderSettingsDrawerValue(direction)) {
      readerSettingsDrawerOnlyRedraw = true;
      requestUpdate();
    }
    return true;
  }
  return mappedInput.wasAnyPressed() || mappedInput.wasAnyReleased();
}

void XtcReaderActivity::renderReaderSettingsDrawer() const {
  if (!readerSettingsDrawerOpen) return;
  renderer.setUiScaleTextEnabled(true);
  const int uiLineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int hintLineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const bool touch = mappedInput.hasTouch();
  const auto category = static_cast<reader_settings_drawer::Category>(
      std::min<uint8_t>(readerSettingsDrawerCategory, reader_settings_drawer::CATEGORY_COUNT - 1));
  const auto rowList =
      touch ? xtc_reader_settings_drawer::rowsForCategory(category) : xtc_reader_settings_drawer::allRows();
  const auto geometry = reader_settings_drawer::geometryFor(renderer.getScreenHeight(), uiLineHeight, hintLineHeight,
                                                            touch, rowList.count, renderer.getScreenWidth());
  const int selected =
      std::max(0, reader_settings_drawer::localRowFor(
                      rowList, xtc_reader_settings_drawer::clampSelection(readerSettingsDrawerSelected)));
  const int firstRow = reader_settings_drawer::firstVisibleRow(selected, rowList.count, geometry.visibleRows);
  const bool dark = SETTINGS.readerDarkMode != 0 && renderer.getRenderMode() == GfxRenderer::BW;
  char valueBuffer[24] = {};
  std::string valueStorage;
  auto resolveRow = [&](const int localIndex) {
    const int rowIndex = reader_settings_drawer::globalRowAt(rowList, localIndex);
    const auto row = static_cast<XtcDrawerRow>(rowIndex);
    const char* value = "";
    bool toggle = false;
    bool checked = false;
    bool navigate = false;
    switch (row) {
      case XtcDrawerRow::DarkMode:
        toggle = true;
        checked = SETTINGS.readerDarkMode != 0;
        break;
      case XtcDrawerRow::PageFit:
        value = I18N.get(SETTINGS.xtcPageFitMode == CrossPointSettings::XTC_CROP_FILL ? StrId::STR_CROP
                                                                                       : StrId::STR_FIT);
        break;
      case XtcDrawerRow::StatusBar: {
        constexpr StrId statusLabels[] = {StrId::STR_HIDE, StrId::STR_BOTTOM, StrId::STR_TOP, StrId::STR_BOTH};
        const auto index = std::min<size_t>(SETTINGS.xtcStatusBarMode, std::size(statusLabels) - 1);
        value = I18N.get(statusLabels[index]);
        break;
      }
      case XtcDrawerRow::AutoPageTurn:
        if (autoTurnOption == 0) {
          value = I18N.get(StrId::STR_STATE_OFF);
        } else {
          constexpr uint8_t rates[] = {0, 1, 3, 6, 12};
          std::snprintf(valueBuffer, sizeof(valueBuffer), "%u/min", static_cast<unsigned>(rates[autoTurnOption]));
          value = valueBuffer;
        }
        break;
      case XtcDrawerRow::Orientation:
        value = I18N.get(XTC_DRAWER_ORIENTATION_IDS[
            std::min<size_t>(SETTINGS.orientation, std::size(XTC_DRAWER_ORIENTATION_IDS) - 1)]);
        break;
      case XtcDrawerRow::ReadingDirection:
        value = I18N.get(XTC_DRAWER_DIRECTION_IDS[
            std::min<size_t>(SETTINGS.xtcReadingDirection, std::size(XTC_DRAWER_DIRECTION_IDS) - 1)]);
        break;
      case XtcDrawerRow::PageNote:
      case XtcDrawerRow::Annotations:
      case XtcDrawerRow::Presets:
      case XtcDrawerRow::MoreSettings:
        value = I18N.get(StrId::STR_SELECT);
        navigate = true;
        break;
      case XtcDrawerRow::Count:
        break;
    }
    valueStorage = renderer.truncatedText(UI_10_FONT_ID, value, std::max(1, renderer.getScreenWidth() / 2 - 26));
    return reader_settings_drawer::view::Row{I18N.get(XTC_DRAWER_ROW_LABELS[rowIndex]),
                                             toggle ? nullptr : valueStorage.c_str(),
                                             true,
                                             toggle,
                                             checked,
                                             navigate};
  };
  const auto* categories = reader_settings_drawer::view::defaultCategories();
  const auto displayedCategory =
      touch ? category : xtc_reader_settings_drawer::categoryForRow(readerSettingsDrawerSelected);
  const char* categoryTitle = categories[static_cast<uint8_t>(displayedCategory)].label;
  reader_settings_drawer::view::render(
      renderer, geometry, UI_10_FONT_ID, SMALL_FONT_ID, I18N.get(StrId::STR_READER_OPTIONS), categoryTitle, categories,
      static_cast<int>(displayedCategory), rowList.count, selected, firstRow, touch, dark,
      touch ? "Tap row to select · tap value to change" : "Up/Down select · Left/Right change",
      touch ? "Swipe to scroll · tap outside to close" : "OK open · Back close", resolveRow);
}

void XtcReaderActivity::onEnter() {
#if NOOIR_HEAP_LIFETIME_TRACE
  heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::XtcReader);
  heap_lifetime_trace::checkpoint("xtc_reader_enter_begin");
#endif
  Activity::onEnter();
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_reader_enter_begin", "XtcReaderActivity state");
  mappedInput.setReaderMappingMode(true);
  readingSessionStartedMs = millis();
  exitHomePending = false;
  exitPopupShown = false;

  if (!xtc) {
    return;
  }

  if (!ReaderPersonalizationStore::enterBook(xtc->getPath())) {
    LOG_ERR("XTR", "Could not load per-book reader settings; using safe global settings");
  }
  updateAutoPageTurn(SETTINGS.autoPageTurnOption);

  xtc->setupCacheDir();
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_cache_dir_ready", "Xtc cache paths and directory");

  // Load saved progress
  loadProgress();
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_progress_loaded", "progress and bookmark state");
  if (initialBookmarkPage && xtc->getPageCount() > 0) {
    setCurrentPage(*initialBookmarkPage < xtc->getPageCount() ? *initialBookmarkPage : xtc->getPageCount() - 1);
  }
  initialBookmarkPage.reset();

  // Save current XTC as last opened book and add to recent books
  APP_STATE.openEpubPath = xtc->getPath();
  APP_STATE.saveToFile();
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_app_state_saved", "current-book state persistence");
  // Reuse a checked Recent metadata result before touching the optional XTC
  // trailer. Otherwise resolve it once from the already-open parser and let
  // Recent persist the result for Home/Spine and the next reader visit.
  std::string xtcSynopsis;
  std::string xtcSeries;
  bool xtcMetadataChecked = false;
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_recent_lookup_begin", "temporary RecentBooks snapshot");
  {
    const auto recentBooks = RECENT_BOOKS.getBooks();
    const auto cached = std::find_if(recentBooks.begin(), recentBooks.end(), [this](const RecentBook& book) {
      return book.path == xtc->getPath();
    });
    if (cached != recentBooks.end() && cached->xtcMetadataChecked) {
      xtcSynopsis = cached->synopsis;
      xtcSeries = cached->series;
      xtcMetadataChecked = true;
    }
  }
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_recent_lookup_released", "temporary RecentBooks snapshot released");
  if (!xtcMetadataChecked) {
    NOOIR_READER_MEMORY_CHECKPOINT("xtc_extended_metadata_begin", "Xtc optional trailer metadata");
    xtcSynopsis = xtc->getDescription();
    xtcSeries = xtc->getSeries();
    xtcMetadataChecked = xtc->hasLoadedExtendedMetadata();
    NOOIR_READER_MEMORY_CHECKPOINT("xtc_extended_metadata_end", "Xtc optional trailer metadata");
  }
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_recent_add_begin", "RecentBooksStore update");
  RECENT_BOOKS.addBook(xtc->getPath(), xtc->getTitle(), xtc->getAuthor(), xtc->getThumbBmpPath(), xtcSynopsis,
                       xtcSeries, xtcMetadataChecked);
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_recent_add_end", "RecentBooksStore update complete");

  // Trigger first update
  requestUpdate();
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_reader_enter_ready", "XtcReaderActivity resident state");
}

void XtcReaderActivity::onExit() {
#if NOOIR_HEAP_LIFETIME_TRACE
  heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::XtcReaderExit);
  heap_lifetime_trace::checkpoint("xtc_reader_exit_begin");
#endif
  Activity::onExit();
  mappedInput.setReaderMappingMode(false);
  renderer.setDarkMode(false);

  if (xtc) {
    const ScreenshotInfo info = getScreenshotInfo();
    const uint32_t elapsedSeconds = (millis() - readingSessionStartedMs) / 1000UL;
    if (!progressLoadUncertain || progressPositionChangedSinceLoad) {
      RECENT_BOOKS.recordReading(xtc->getPath(), static_cast<uint8_t>(info.progressPercent), elapsedSeconds,
                                 sessionPagesTurned);
      BOOK_STATES.recordReading(xtc->getPath(), static_cast<uint8_t>(info.progressPercent), elapsedSeconds,
                                sessionPagesTurned);
    } else {
      LOG_ERR("XTR", "Skipping progress-derived Recent/BookState update after uncertain progress load");
    }
    READING_STATS.recordSession(halClock.getDateKey(), elapsedSeconds, sessionPagesTurned);
  }

  ReaderUtils::clearGhostingOnExit(renderer);

  if (APP_STATE.readerActivityLoadCount != 0) {
    APP_STATE.readerActivityLoadCount = 0;
    APP_STATE.saveToFile();
  }
  // Flush only if the visible position changed since the last progress write.
  saveProgress();
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_exit_before_reset", "XTC parser and cache");
  xtc.reset();
  NOOIR_READER_MEMORY_CHECKPOINT("xtc_exit_after_reset", "XTC parser and cache");
#if NOOIR_HEAP_LIFETIME_TRACE
  heap_lifetime_trace::checkpoint("xtc_parser_destroyed");
#endif

  // These rebuildable cache releases were added to help Home BLE readmission.
  // Keep them out of the explicitly BLE-off path so a BLE-disabled reading
  // session retains warm caches and pays no BLE-only reclamation cost.
  if (bleinput::bluetoothEnabled()) {
    auto* fontCache = renderer.getFontCacheManager();
    if (fontCache) fontCache->releaseSdFontCaches();
    NOOIR_READER_MEMORY_CHECKPOINT("xtc_exit_disposable_font", "SD-font disposable cache");

    ImageBlock::releaseRenderCache();
    renderer.releaseGrayscaleStripScratch();
    NOOIR_READER_MEMORY_CHECKPOINT("xtc_exit_render_cache", "renderer shared caches");

    sdFontSystem.releaseReaderCaches();
    sdFontSystem.releaseReaderFontOwner(renderer);
    NOOIR_READER_MEMORY_CHECKPOINT("xtc_exit_sd_font_state", "reader SD-font state");

    if (fontCache) fontCache->releaseReaderPressureState();
    NOOIR_READER_MEMORY_CHECKPOINT("xtc_exit_pressure_state", "reader pressure workspace");
  }
#if NOOIR_HEAP_LIFETIME_TRACE
  heap_lifetime_trace::checkpoint("xtc_reader_exit_cleanup_complete");
#endif
  ReaderPersonalizationStore::leaveBook();
}

void XtcReaderActivity::openReaderMenu() {
  if (!xtc) return;
  std::vector<BookmarkEntry> bookmarks;
  BookmarkFile::load(xtc->getPath(), bookmarks);
  size_t clippingCount = 0;
  const bool hasClippings = ClipFile::count(xtc->getPath(), clippingCount) && clippingCount != 0;
  const uint32_t pageCount = xtc->getPageCount();
  const int menuPageCount = static_cast<int>(std::min<uint32_t>(pageCount, static_cast<uint32_t>(INT_MAX)));
  const int menuCurrentPage = pageCount == 0
                                  ? 0
                                  : static_cast<int>(std::min<uint64_t>(
                                        static_cast<uint64_t>(currentPage) + 1, menuPageCount));
  const uint8_t currentProgress = pageCount > 1
                                      ? static_cast<uint8_t>(std::min<uint64_t>(100, static_cast<uint64_t>(currentPage) * 100 / (pageCount - 1)))
                                      : 0;
  const auto quickActionContext = QuickActions::Context{false, false, KOREADER_STORE.hasCredentials(), true, false,
                                                        FREEINK_CAP_BLE_HID_HOST != 0};
  startActivityForResult(
      std::make_unique<EpubReaderMenuActivity>(renderer, mappedInput, xtc->getTitle(),
                                               menuCurrentPage, menuPageCount, currentProgress, SETTINGS.orientation,
                                               false, !bookmarks.empty(), hasClippings, quickActionContext, true,
                                               xtc->hasChapters() && !xtc->getChapters().empty(),
                                               SETTINGS.xtcReadingDirection, SETTINGS.xtcPageFitMode, autoTurnOption,
                                               KOREADER_STORE.hasCredentials()),
      [this](const ActivityResult& result) {
        if (!xtc || !std::holds_alternative<MenuResult>(result.data)) return;
        const auto& menu = std::get<MenuResult>(result.data);
        const uint8_t orientation = menu.orientation % CrossPointSettings::ORIENTATION_COUNT;
        const uint8_t readingDirection = menu.xtcReadingDirection <= 1 ? menu.xtcReadingDirection : 0;
        const uint8_t pageFitMode = menu.xtcPageFitMode <= 1 ? menu.xtcPageFitMode : 0;
        const bool displaySettingsChanged = SETTINGS.orientation != orientation ||
                                            SETTINGS.xtcReadingDirection != readingDirection ||
                                            SETTINGS.xtcPageFitMode != pageFitMode;
        SETTINGS.orientation = orientation;
        SETTINGS.xtcReadingDirection = readingDirection;
        SETTINGS.xtcPageFitMode = pageFitMode;
        if (displaySettingsChanged) ReaderPersonalizationStore::saveCurrent();
        if (displaySettingsChanged) pagesUntilFullRefresh = 1;
        ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
        updateAutoPageTurn(menu.pageTurnOption);
        if (!result.isCancelled) {
          if (menu.action == static_cast<int>(EpubReaderMenuActivity::MenuAction::QUICK_ACTIONS)) {
            executeQuickAction(menu.quickAction);
          } else {
            onReaderMenuConfirm(static_cast<EpubReaderMenuActivity::MenuAction>(menu.action), menu.quickAction);
          }
        }
        requestUpdate();
      });
}

void XtcReaderActivity::updateAutoPageTurn(const uint8_t pageTurnOption) {
  autoTurnOption = reader_auto_page_turn::clampOption(pageTurnOption);
  SETTINGS.autoPageTurnOption = autoTurnOption;
  ReaderPersonalizationStore::saveCurrent();
  nextAutoTurnMs = reader_auto_page_turn::nextDeadline(static_cast<uint32_t>(millis()), autoTurnOption);
}

void XtcReaderActivity::toggleCurrentBookmark() {
  if (!xtc || xtc->getPageCount() == 0) return;
  const uint32_t page = std::min(currentPage, xtc->getPageCount() - 1);
  std::vector<BookmarkEntry> bookmarks;
  BookmarkFile::load(xtc->getPath(), bookmarks);
  const std::string position = "xtc-page:" + std::to_string(page);
  const auto found = std::find_if(bookmarks.begin(), bookmarks.end(), [&position](const BookmarkEntry& bookmark) {
    return bookmark.xpath == position;
  });
  if (found != bookmarks.end()) {
    bookmarks.erase(found);
  } else {
    BookmarkEntry bookmark;
    bookmark.xpath = position;
    bookmark.summary = std::string(tr(STR_PAGE)) + " " + std::to_string(page + 1);
    bookmark.percentage = xtc->getPageCount() > 1
                              ? static_cast<float>(page) / static_cast<float>(xtc->getPageCount() - 1)
                              : 0.0f;
    bookmarks.push_back(std::move(bookmark));
  }
  if (!BookmarkFile::save(xtc->getPath(), bookmarks)) {
    LOG_ERR("XTR", "Failed to save XTC bookmark for page %lu", page + 1);
  }
  requestUpdate();
}

void XtcReaderActivity::onReaderMenuConfirm(const EpubReaderMenuActivity::MenuAction action, const int quickAction) {
  switch (action) {
    case EpubReaderMenuActivity::MenuAction::SELECT_CHAPTER:
      if (xtc && xtc->hasChapters() && !xtc->getChapters().empty()) {
        startActivityForResult(
            std::make_unique<XtcReaderChapterSelectionActivity>(renderer, mappedInput, xtc, currentPage),
            [this](const ActivityResult& result) {
              if (!result.isCancelled) setCurrentPage(std::get<PageResult>(result.data).page);
              requestUpdate();
            });
      }
      break;
    case EpubReaderMenuActivity::MenuAction::READING_DIRECTION:
    case EpubReaderMenuActivity::MenuAction::PAGE_FIT:
      break;  // Values were committed when the menu returned.
    case EpubReaderMenuActivity::MenuAction::GO_TO_PAGE:
      if (xtc && xtc->getPageCount() > 0) {
        const int maximum = static_cast<int>(std::min<uint32_t>(xtc->getPageCount() - 1, INT_MAX));
        startActivityForResult(
            std::make_unique<EpubReaderPercentSelectionActivity>(renderer, mappedInput,
                                                                 static_cast<int>(std::min<uint32_t>(currentPage, maximum)),
                                                                 maximum, true),
            [this](const ActivityResult& result) {
              if (!result.isCancelled) setCurrentPage(std::get<PageResult>(result.data).page);
              requestUpdate();
            });
      }
      break;
    case EpubReaderMenuActivity::MenuAction::GO_TO_PERCENT:
      if (xtc && xtc->getPageCount() > 0) {
        const int initialPercent = xtc->getPageCount() > 1
                                      ? static_cast<int>(std::min<uint64_t>(100, static_cast<uint64_t>(currentPage) * 100 / (xtc->getPageCount() - 1)))
                                      : 0;
        startActivityForResult(
            std::make_unique<EpubReaderPercentSelectionActivity>(renderer, mappedInput, initialPercent),
            [this](const ActivityResult& result) {
              if (!result.isCancelled && xtc && xtc->getPageCount() > 0) {
                const int percent = std::clamp(std::get<PercentResult>(result.data).percent, 0, 100);
                setCurrentPage(static_cast<uint32_t>(
                    (static_cast<uint64_t>(xtc->getPageCount() - 1) * percent + 50) / 100));
              }
              requestUpdate();
            });
      }
      break;
    case EpubReaderMenuActivity::MenuAction::BOOKMARKS:
      if (xtc) {
        startActivityForResult(
            std::make_unique<XtcReaderBookmarksActivity>(renderer, mappedInput, xtc->getPath()),
            [this](const ActivityResult& result) {
              if (!result.isCancelled && xtc && xtc->getPageCount() > 0) {
                setCurrentPage(std::min(std::get<PageResult>(result.data).page, xtc->getPageCount() - 1));
              }
              requestUpdate();
            });
      }
      break;
    case EpubReaderMenuActivity::MenuAction::TOGGLE_BOOKMARK:
      toggleCurrentBookmark();
      break;
    case EpubReaderMenuActivity::MenuAction::AUTO_PAGE_TURN:
      break;  // The selected option is committed when the menu returns.
    case EpubReaderMenuActivity::MenuAction::SCREENSHOT: {
      RenderLock lock(*this);
      ScreenshotUtil::takeScreenshot(renderer);
      break;
    }
    case EpubReaderMenuActivity::MenuAction::GO_HOME:
      requestExitToHome();
      break;
    case EpubReaderMenuActivity::MenuAction::DELETE_CACHE:
      if (xtc && !xtc->clearCoverCache()) LOG_ERR("XTR", "Failed to clear XTC cover cache");
      break;
    case EpubReaderMenuActivity::MenuAction::SYNC:
      launchKOReaderSync();
      break;
    case EpubReaderMenuActivity::MenuAction::QUICK_ACTIONS:
      executeQuickAction(quickAction);
      break;
    case EpubReaderMenuActivity::MenuAction::BLUETOOTH:
      bleinput::toggleBluetooth();
      break;
    case EpubReaderMenuActivity::MenuAction::READER_PRESETS:
      startActivityForResult(std::make_unique<ReaderPresetsActivity>(renderer, mappedInput),
                             [this](const ActivityResult& result) {
                               const auto* settings = std::get_if<ReaderSettingsResult>(&result.data);
                               if (settings && settings->changed) {
                                 ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
                                 pagesUntilFullRefresh = 1;
                               }
                               requestUpdate();
                             });
      break;
    case EpubReaderMenuActivity::MenuAction::READER_OPTIONS:
      openReaderSettingsDrawer();
      break;
    case EpubReaderMenuActivity::MenuAction::FOOTNOTES:
    case EpubReaderMenuActivity::MenuAction::DISPLAY_QR:
    case EpubReaderMenuActivity::MenuAction::DICTIONARY:
    case EpubReaderMenuActivity::MenuAction::CLIP_TEXT:
    case EpubReaderMenuActivity::MenuAction::CLIPPINGS:
      if (xtc) {
        startActivityForResult(
            std::make_unique<EpubReaderClippingListActivity>(renderer, mappedInput, xtc->getPath(), xtc->getTitle()),
            nullptr);
      }
      break;
    case EpubReaderMenuActivity::MenuAction::ROTATE_SCREEN:
      break;
  }
}

void XtcReaderActivity::executeQuickAction(const int actionValue) {
  const auto action = static_cast<QuickActions::ActionId>(actionValue);
  const QuickActions::Context context{false, false, KOREADER_STORE.hasCredentials(), true, false,
                                      FREEINK_CAP_BLE_HID_HOST != 0};
  if (!QuickActions::isAvailable(action, context)) return;

  switch (action) {
    case QuickActions::ActionId::RefreshScreen:
      pagesUntilFullRefresh = 1;
      requestUpdate();
      break;
    case QuickActions::ActionId::ToggleDarkMode:
      SETTINGS.readerDarkMode = SETTINGS.readerDarkMode ? 0 : 1;
      ReaderPersonalizationStore::saveCurrent();
      pagesUntilFullRefresh = 1;
      requestUpdate();
      break;
    case QuickActions::ActionId::ToggleBookmark:
      toggleCurrentBookmark();
      break;
    case QuickActions::ActionId::ReaderOptions:
      openReaderSettingsDrawer();
      break;
    case QuickActions::ActionId::Orientation:
      SETTINGS.orientation = static_cast<uint8_t>((SETTINGS.orientation + 1) % CrossPointSettings::ORIENTATION_COUNT);
      ReaderPersonalizationStore::saveCurrent();
      ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
      requestUpdate();
      break;
    case QuickActions::ActionId::Screenshot: {
      RenderLock lock(*this);
      ScreenshotUtil::takeScreenshot(renderer);
      break;
    }
    case QuickActions::ActionId::Home:
      requestExitToHome();
      break;
    case QuickActions::ActionId::Sleep:
      activityManager.requestSleep();
      break;
    case QuickActions::ActionId::ToggleBluetooth:
      bleinput::toggleBluetooth();
      break;
    case QuickActions::ActionId::Lookup:
      break;
    case QuickActions::ActionId::ReadingStats:
      startActivityForResult(std::make_unique<ReadingStatsActivity>(renderer, mappedInput, xtc->getPath()),
                             [this](const ActivityResult&) { requestUpdate(); });
      break;
    case QuickActions::ActionId::Sync:
      launchKOReaderSync();
      break;
    case QuickActions::ActionId::None:
      break;
  }
}

bool XtcReaderActivity::handleBleMappedAction(const uint8_t action) {
  if (action < bleinput::mapping::kReaderQuickActionCount) {
    executeQuickAction(action);
    return true;
  }
  if (!xtc || (action != bleinput::mapping::kReaderExtraActionNextChapter &&
               action != bleinput::mapping::kReaderExtraActionPreviousChapter) ||
      !xtc->hasChapters())
    return false;

  const auto& chapters = xtc->getChapters();
  if (chapters.empty()) return false;
  size_t chapterIndex = chapters.size();
  for (size_t index = 0; index < chapters.size(); ++index) {
    if (currentPage >= chapters[index].startPage && currentPage <= chapters[index].endPage) {
      chapterIndex = index;
      break;
    }
  }
  if (chapterIndex == chapters.size()) return false;
  if (action == bleinput::mapping::kReaderExtraActionNextChapter) {
    if (chapterIndex + 1 >= chapters.size()) return false;
    setCurrentPage(chapters[chapterIndex + 1].startPage);
  } else {
    if (chapterIndex == 0) return false;
    setCurrentPage(chapters[chapterIndex - 1].startPage);
  }
  requestUpdate();
  return true;
}

void XtcReaderActivity::launchKOReaderSync() {
  if (!xtc || !KOREADER_STORE.hasCredentials()) return;
  if (!saveProgress()) {
    LOG_ERR("KOSync", "Aborting XTC sync because current progress could not be saved");
    requestUpdate();
    return;
  }

  const std::string documentPath = xtc->getPath();
  const std::string cachePath = xtc->getCachePath();
  const uint32_t pageCount = xtc->getPageCount();
  const uint32_t page = pageCount > 0 ? std::min(currentPage, pageCount - 1) : 0;
  activityManager.replaceActivity(std::make_unique<KOReaderSyncActivity>(renderer, mappedInput, documentPath,
                                                                         cachePath, page, pageCount));
}

void XtcReaderActivity::loop() {
  // Match EPUB's exit sequence: let the render task show the saving message before
  // the activity transition runs onExit() and persists the reading session.
  if (exitHomePending) {
    if (exitPopupShown) activityManager.goHome();
    return;
  }

  if (skipNextButtonCheck) {
    skipNextButtonCheck = false;
    return;
  }

  if (!xtc) {
    return;
  }

  bool shortcutReleased = false;
  if (mappedInput.wasReleased(MappedInputManager::Button::Power) && longPowerShortcutFired) {
    longPowerShortcutFired = false;
    shortcutReleased = true;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) && darkShortcutFired) {
    darkShortcutFired = false;
    shortcutReleased = true;
  }
  if (shortcutReleased && !readerSettingsDrawerOpen) return;

  if (readerSettingsDrawerOpen && handleReaderSettingsDrawerInput()) return;

  const uint8_t turnRate = reader_auto_page_turn::pagesPerMinute(autoTurnOption);
  if (turnRate > 0 && currentPage < xtc->getPageCount() &&
      reader_auto_page_turn::deadlineReached(millis(), nextAutoTurnMs)) {
    if (mappedInput.wasAnyPressed() || mappedInput.wasAnyReleased()) {
      nextAutoTurnMs = reader_auto_page_turn::nextDeadline(static_cast<uint32_t>(millis()), autoTurnOption);
    } else {
      setCurrentPage(currentPage + 1);
      if (sessionPagesTurned < UINT32_MAX) ++sessionPagesTurned;
      nextAutoTurnMs = reader_auto_page_turn::nextDeadline(static_cast<uint32_t>(millis()), autoTurnOption);
      requestUpdate();
      return;
    }
  }

  if (SETTINGS.longPwrBtn != CrossPointSettings::LP_PWR_SLEEP &&
      SETTINGS.longPwrBtn != CrossPointSettings::LP_PWR_IGNORE && gpio.isPressed(HalGPIO::BTN_POWER) &&
      gpio.getPowerButtonHeldTime() >= ReaderUtils::GO_HOME_MS && !longPowerShortcutFired) {
    longPowerShortcutFired = true;
    if (SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_READER_OPTIONS) {
      openReaderSettingsDrawer();
    } else if (SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_READING_STATS) {
      startActivityForResult(std::make_unique<ReadingStatsActivity>(renderer, mappedInput, xtc->getPath()),
                             [this](const ActivityResult&) { requestUpdate(); });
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
      startActivityForResult(std::make_unique<ReadingStatsActivity>(renderer, mappedInput, xtc->getPath()),
                             [this](const ActivityResult&) {
                               darkShortcutFired = false;
                               skipNextButtonCheck = true;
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

  const auto touch = ReaderUtils::detectTouchPageTurn(renderer, mappedInput);

  const bool atEndOfBook = currentPage >= xtc->getPageCount();

  // While the end screen suggestion menu is showing it owns Confirm/Back/navigation
  // input. Anything it doesn't handle (e.g. long-press Back to the file browser) falls
  // through to the regular handlers below; page turns are absorbed by the end-of-book
  // block.
  const bool endOfBookMenuOwnsInput = atEndOfBook && endOfBookOptions.menuActive();
  if (endOfBookMenuOwnsInput) {
    std::string openPath;
    switch (endOfBookOptions.handleMenuInput(mappedInput, &openPath)) {
      case EndOfBookOptions::Action::OpenBook:
        activityManager.goToReader(openPath);
        return;
      case EndOfBookOptions::Action::GoHome:
        requestExitToHome();
        return;
      case EndOfBookOptions::Action::LastPage:
        setCurrentPage(xtc->getPageCount() > 0 ? xtc->getPageCount() - 1 : 0);
        requestUpdate();
        return;
      case EndOfBookOptions::Action::Redraw:
        requestUpdate();
        return;
      case EndOfBookOptions::Action::None:
        break;
    }
  }

  const auto touchGesture = mappedInput.takeReaderTouchGesture(true, endOfBookMenuOwnsInput);
  if (touchGesture == ReaderTouchGesturePolicy::Action::FrontlightPanel) {
    openFrontlightPanel();
    return;
  }
  if (touchGesture == ReaderTouchGesturePolicy::Action::ReaderMenu) {
    openReaderMenu();
    return;
  }

  // Enter chapter selection activity
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) ||
      (!endOfBookMenuOwnsInput && ReaderUtils::isTouchMenuGesture(mappedInput))) {
    openReaderMenu();
    return;
  }

  if (ReaderUtils::handleBackNavigation(mappedInput, activityManager, xtc ? xtc->getPath().c_str() : "",
                                        {this, [](void* ctx) { static_cast<XtcReaderActivity*>(ctx)->requestExitToHome(); }})) {
    return;
  }

  auto [prevTriggered, nextTriggered, fromTilt, fromSide] = ReaderUtils::detectPageTurn(mappedInput);
#if NOOIR_BLE_DIAGNOSTICS
  bool fromBlePrev = ReaderUtils::blePageTurnInput(mappedInput, false);
  bool fromBleNext = ReaderUtils::blePageTurnInput(mappedInput, true);
#endif
  ReaderUtils::coalesceTouchPageTurn(prevTriggered, nextTriggered, touch);
  if (SETTINGS.xtcReadingDirection == 1) {
    std::swap(prevTriggered, nextTriggered);
#if NOOIR_BLE_DIAGNOSTICS
    std::swap(fromBlePrev, fromBleNext);
#endif
  }
  if (!prevTriggered && !nextTriggered) {
    return;
  }

  // At end of the book with no suggestion menu, forward button goes home and back
  // button returns to last page
  if (currentPage >= xtc->getPageCount()) {
    if (endOfBookOptions.menuActive()) {
      // Selection movement was handled above; absorb leftover page-turn triggers so
      // e.g. "previous" at the top of the list doesn't jump back into the book
      return;
    }
    if (nextTriggered) {
      requestExitToHome();
    } else {
      setCurrentPage(xtc->getPageCount() - 1);
      requestUpdate();
    }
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
  const bool skipPages =
      !fromTilt && longPressBehavior == SETTINGS.CHAPTER_SKIP && heldMs > ReaderUtils::SKIP_HOLD_MS;
  if (!fromTilt && longPressBehavior == CrossPointSettings::ORIENTATION_CHANGE &&
      heldMs > ReaderUtils::SKIP_HOLD_MS) {
    SETTINGS.orientation = nextTriggered
                               ? static_cast<uint8_t>((SETTINGS.orientation - 1 + CrossPointSettings::ORIENTATION_COUNT) %
                                                      CrossPointSettings::ORIENTATION_COUNT)
                               : static_cast<uint8_t>((SETTINGS.orientation + 1) % CrossPointSettings::ORIENTATION_COUNT);
    ReaderPersonalizationStore::saveCurrent();
    ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
    requestUpdate();
    return;
  }
  if (!fromTilt && !fromSide && longPressBehavior == CrossPointSettings::CHANGE_FONT_SIZE &&
      heldMs > ReaderUtils::SKIP_HOLD_MS) {
    SETTINGS.fontSize = static_cast<uint8_t>((SETTINGS.fontSize + 1) % CrossPointSettings::FONT_SIZE_COUNT);
    ReaderPersonalizationStore::saveCurrent();
    requestUpdate();
    return;
  }
  const int skipAmount = skipPages ? 10 : 1;
  const uint32_t oldPage = currentPage;

  if (prevTriggered) {
#if NOOIR_BLE_DIAGNOSTICS
    if (fromBlePrev) {
      bleinput::recordDiagnosticEvent("consumer=XTC action=page_back page=%lu",
                                      static_cast<unsigned long>(currentPage));
    }
#endif
    if (currentPage >= static_cast<uint32_t>(skipAmount)) {
      setCurrentPage(currentPage - static_cast<uint32_t>(skipAmount));
    } else {
      setCurrentPage(0);
    }
    requestUpdate();
  } else if (nextTriggered) {
#if NOOIR_BLE_DIAGNOSTICS
    if (fromBleNext) {
      bleinput::recordDiagnosticEvent("consumer=XTC action=page_forward page=%lu",
                                      static_cast<unsigned long>(currentPage));
    }
#endif
    const uint64_t nextPage = static_cast<uint64_t>(currentPage) + static_cast<uint32_t>(skipAmount);
    setCurrentPage(static_cast<uint32_t>(std::min<uint64_t>(nextPage, xtc->getPageCount())));
    requestUpdate();
  }
  if (currentPage != oldPage && sessionPagesTurned < UINT32_MAX) ++sessionPagesTurned;
}

void XtcReaderActivity::render(RenderLock&&) {
  renderer.setUiScaleTextEnabled(true);
  if (!xtc) {
    return;
  }

  renderer.setDarkMode(SETTINGS.readerDarkMode != 0);
  renderer.setRenderMode(GfxRenderer::BW);

  // Keep the current page visible while onExit() persists Recent, per-book,
  // and daily reading data, matching the EPUB reader's exit feedback.
  if (exitHomePending) {
    if (!exitPopupShown) {
      GUI.drawPopup(renderer, tr(STR_SAVING_READING_DATA), true);
      exitPopupShown = true;
    }
    return;
  }

  // Bounds check
  if (currentPage >= xtc->getPageCount()) {
    // Show end of book screen. Sole load site: runs on the render task (serialized by
    // RenderLock); the main task only reads the suggestions once the flag is published.
    endOfBookOptions.loadOnce(xtc->getPath());
    renderer.clearScreen();
    endOfBookOptions.render(renderer, mappedInput);
    renderer.displayBuffer();
    return;
  }

  if (readerSettingsDrawerOpen && readerSettingsDrawerOnlyRedraw) {
    readerSettingsDrawerOnlyRedraw = false;
    renderReaderSettingsDrawer();
    renderer.displayBuffer(HalDisplay::FAST_REFRESH);
    return;
  }

  renderPage();
  saveProgress();
}

XtcReaderActivity::StatusBarInfo XtcReaderActivity::getStatusBarInfo(const bool topPosition) const {
  const auto sb = SETTINGS.statusBarSpecForEdge(topPosition);
  const int bookPageCount = static_cast<int>(xtc->getPageCount());
  const int bookPage = static_cast<int>(currentPage) + 1;
  std::string title = sb.titleMode == CrossPointSettings::STATUS_BAR_TITLE::BOOK_TITLE ? xtc->getTitle() : "";

  if (!xtc->hasChapters()) {
    return StatusBarInfo{bookPage, bookPageCount, std::move(title)};
  }

  const auto& chapters = xtc->getChapters();
  const auto chapterIt = std::find_if(chapters.begin(), chapters.end(), [this](const xtc::ChapterInfo& chapter) {
    return currentPage >= chapter.startPage && currentPage <= chapter.endPage;
  });

  if (chapterIt == chapters.end() || chapterIt->endPage < chapterIt->startPage) {
    return StatusBarInfo{bookPage, bookPageCount, std::move(title)};
  }

  if (sb.titleMode == CrossPointSettings::STATUS_BAR_TITLE::CHAPTER_TITLE) {
    title = chapterIt->name.empty() ? tr(STR_UNNAMED) : chapterIt->name;
  }

  return StatusBarInfo{static_cast<int>(currentPage - chapterIt->startPage) + 1,
                       static_cast<int>(chapterIt->endPage - chapterIt->startPage) + 1, std::move(title)};
}

void XtcReaderActivity::renderStatusBarOverlay(const StatusBarOverlayPosition position) const {
  const auto sb = SETTINGS.statusBarSpec();
  const bool drawBottom = (sb.xtcMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_BOTTOM ||
                           sb.xtcMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_BOTH) &&
                          position == StatusBarOverlayPosition::Bottom;
  const bool drawTop = (sb.xtcMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_TOP ||
                        sb.xtcMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_BOTH) &&
                       position == StatusBarOverlayPosition::Top;
  if (!drawBottom && !drawTop) {
    return;
  }

  const int statusBarHeight = UITheme::getStatusBarHeightForEdge(position == StatusBarOverlayPosition::Top);
  if (statusBarHeight <= 0) {
    return;
  }

  int orientedMarginTop, orientedMarginRight, orientedMarginBottom, orientedMarginLeft;
  renderer.getOrientedViewableTRBL(&orientedMarginTop, &orientedMarginRight, &orientedMarginBottom,
                                   &orientedMarginLeft);

  int clearY;
  int paddingBottom = 0;
  if (position == StatusBarOverlayPosition::Bottom) {
    clearY = renderer.getScreenHeight() - orientedMarginBottom - statusBarHeight - 4;
    if (clearY < 0) {
      clearY = 0;
    }
  } else {
    clearY = orientedMarginTop;
    paddingBottom = renderer.getScreenHeight() - statusBarHeight - orientedMarginBottom - orientedMarginTop - 4;
  }
  const int clearHeight = position == StatusBarOverlayPosition::Bottom
                              ? renderer.getScreenHeight() - orientedMarginBottom - clearY
                              : statusBarHeight + 4;
  if (clearHeight > 0) {
    renderer.fillRect(0, clearY, renderer.getScreenWidth(), clearHeight, false);
  }

  const int pageCount = static_cast<int>(xtc->getPageCount());
  const int displayPage = static_cast<int>(currentPage) + 1;
  const float progress = pageCount > 0 ? (static_cast<float>(displayPage) * 100.0f) / pageCount : 0.0f;
  const bool topPosition = position == StatusBarOverlayPosition::Top;
  const auto pageInfo = getStatusBarInfo(topPosition);
  GUI.drawStatusBar(renderer, progress, pageInfo.currentPage, pageInfo.pageCount, pageInfo.title, paddingBottom, 0,
                    true, false, false, false, topPosition);
}

void XtcReaderActivity::renderPage() {
  const uint16_t pageWidth = xtc->getPageWidth();
  const uint16_t pageHeight = xtc->getPageHeight();
  const uint8_t bitDepth = xtc->getBitDepth();
  const bool darkMode = renderer.isDarkMode();

  xtc_frame::Mapping mapping;
  const auto fitMode = SETTINGS.xtcPageFitMode == CrossPointSettings::XTC_CROP_FILL
                           ? xtc_frame::Mode::CropFill
                           : xtc_frame::Mode::FitContain;
  if (!xtc_frame::calculateMapping(pageWidth, pageHeight, 0, 0,
                                   static_cast<uint16_t>(renderer.getScreenWidth()),
                                   static_cast<uint16_t>(renderer.getScreenHeight()), fitMode, mapping)) {
    LOG_ERR("XTR", "Invalid page mapping for %ux%u source", pageWidth, pageHeight);
    renderer.clearScreen();
    renderer.drawCenteredText(UI_12_FONT_ID, 300, tr(STR_PAGE_LOAD_ERROR), true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
    return;
  }

  auto showStreamError = [&]() {
    renderer.clearScreen();
    const char* message = xtc->getLastError() == xtc::XtcError::MEMORY_ERROR
                              ? tr(STR_MEMORY_ERROR)
                              : tr(STR_PAGE_LOAD_ERROR);
    renderer.drawCenteredText(UI_12_FONT_ID, 300, message, true, EpdFontFamily::BOLD);
    renderer.displayBuffer();
  };

  if (bitDepth == 2) {
    // XTCH stays out of page-sized heap buffers. The parser supplies bounded chunks
    // while each grayscale plane is reconstructed directly into renderer storage.
    renderer.setRenderMode(GfxRenderer::BW);
    renderer.clearScreen();
    if (!streamXtchRenderPass(*xtc, currentPage, pageWidth, pageHeight, mapping, renderer,
                              XtchRenderPass::Base, darkMode)) {
      showStreamError();
      return;
    }

    if (pagesUntilFullRefresh <= 1) {
      renderer.displayBuffer(HalDisplay::HALF_REFRESH);
      renderer.preconditionGrayscale();
      pagesUntilFullRefresh = ReaderUtils::refreshCadence(renderer);
    } else {
      renderer.displayGrayscaleBase(HalDisplay::FAST_REFRESH);
      pagesUntilFullRefresh--;
    }

    // Preserve the B/W frame in non-contiguous chunks when heap shape permits.
    // Low-heap devices can reconstruct that base with one additional SD pass.
    const size_t freeBeforeSnapshot = static_cast<size_t>(ESP.getFreeHeap());
    const size_t largestBeforeSnapshot = static_cast<size_t>(ESP.getMaxAllocHeap());
    const size_t bwBufferSize = renderer.getBufferSize();
    const bool hasBwSnapshotHeadroom = xtc_memory::canPreserveBwFrame(
        freeBeforeSnapshot, largestBeforeSnapshot, bwBufferSize);
    const bool storedBw = hasBwSnapshotHeadroom && renderer.storeBwBuffer();
#if defined(FREEINK_BLE_HID_LIFECYCLE_DIAGNOSTICS) && FREEINK_BLE_HID_LIFECYCLE_DIAGNOSTICS
    const size_t freeAfterSnapshot = static_cast<size_t>(ESP.getFreeHeap());
    const size_t largestAfterSnapshot = static_cast<size_t>(ESP.getMaxAllocHeap());
    LOG_INF("XTR", "XTCH bw_snapshot phase=store page=%lu owner=xtch_bw_snapshot bytes=%u result=%s free=%u->%u "
                    "largest=%u->%u",
            static_cast<unsigned long>(currentPage + 1), static_cast<unsigned>(bwBufferSize),
            storedBw ? "stored" : hasBwSnapshotHeadroom ? "alloc_failed" : "headroom_skip",
            static_cast<unsigned>(freeBeforeSnapshot), static_cast<unsigned>(freeAfterSnapshot),
            static_cast<unsigned>(largestBeforeSnapshot), static_cast<unsigned>(largestAfterSnapshot));
#endif
    const auto restoreBwSnapshot = [&](const char* stage) {
      if (!storedBw) return;
#if defined(FREEINK_BLE_HID_LIFECYCLE_DIAGNOSTICS) && FREEINK_BLE_HID_LIFECYCLE_DIAGNOSTICS
      const size_t freeBeforeRestore = static_cast<size_t>(ESP.getFreeHeap());
      const size_t largestBeforeRestore = static_cast<size_t>(ESP.getMaxAllocHeap());
#endif
      renderer.restoreBwBuffer();
#if defined(FREEINK_BLE_HID_LIFECYCLE_DIAGNOSTICS) && FREEINK_BLE_HID_LIFECYCLE_DIAGNOSTICS
      LOG_INF("XTR", "XTCH bw_snapshot phase=release page=%lu owner=xtch_bw_snapshot stage=%s bytes=%u "
                      "free=%u->%u largest=%u->%u",
              static_cast<unsigned long>(currentPage + 1), stage ? stage : "?", static_cast<unsigned>(bwBufferSize),
              static_cast<unsigned>(freeBeforeRestore), static_cast<unsigned>(ESP.getFreeHeap()),
              static_cast<unsigned>(largestBeforeRestore), static_cast<unsigned>(ESP.getMaxAllocHeap()));
#else
      (void)stage;
#endif
    };
    if (!storedBw) {
      LOG_DBG("XTR", "XTCH bw_snapshot=unavailable reason=%s free=%u largest=%u bytes=%u fallback=stream",
              hasBwSnapshotHeadroom ? "allocation_failed" : "heap_floor", static_cast<unsigned>(freeBeforeSnapshot),
              static_cast<unsigned>(largestBeforeSnapshot), static_cast<unsigned>(bwBufferSize));
    }

    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
    if (!streamXtchRenderPass(*xtc, currentPage, pageWidth, pageHeight, mapping, renderer,
                              XtchRenderPass::Lsb, darkMode)) {
      restoreBwSnapshot("lsb_stream_error");
      showStreamError();
      return;
    }
    renderer.copyGrayscaleLsbBuffers();

    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
    if (!streamXtchRenderPass(*xtc, currentPage, pageWidth, pageHeight, mapping, renderer,
                              XtchRenderPass::Msb, darkMode)) {
      restoreBwSnapshot("msb_stream_error");
      showStreamError();
      return;
    }
    renderer.copyGrayscaleMsbBuffers();
    renderer.displayGrayBuffer();
    renderer.setRenderMode(GfxRenderer::BW);

    if (storedBw) {
      restoreBwSnapshot("render_complete");
    } else {
      renderer.setRenderMode(GfxRenderer::BW);
      renderer.clearScreen();
      const bool restoredFromStream = streamXtchRenderPass(*xtc, currentPage, pageWidth, pageHeight, mapping, renderer,
                                                           XtchRenderPass::Base, darkMode);
      if (restoredFromStream) {
        renderer.cleanupGrayscaleWithFrameBuffer();
      } else {
        LOG_ERR("XTR", "XTCH bw_snapshot_fallback=failed page=%lu error=%s",
                currentPage + 1, xtc::errorToString(xtc->getLastError()));
      }
    }
    return;
  }

  // XTG is row-major and uses the same bounded streaming path. One byte supplies
  // up to eight horizontal pixels, so no full-page allocation is needed on X3.
  renderer.clearScreen();
  const size_t sourceRowBytes = (static_cast<size_t>(pageWidth) + 7) / 8;
  const bool identityMapping = mapping.source.x == 0 && mapping.source.y == 0 &&
                               mapping.source.width == pageWidth && mapping.source.height == pageHeight &&
                               mapping.destination.width == pageWidth && mapping.destination.height == pageHeight;
  const auto streamError = xtc->loadPageStreaming(
      currentPage,
      [&](const uint8_t* data, const size_t size, const size_t offset) {
        for (size_t i = 0; i < size; ++i) {
          const size_t absoluteOffset = offset + i;
          const size_t sourceY = absoluteOffset / sourceRowBytes;
          if (sourceY >= pageHeight) continue;
          const size_t byteInRow = absoluteOffset % sourceRowBytes;
          const size_t sourceXBase = byteInRow * 8;
          for (uint8_t bit = 0; bit < 8 && sourceXBase + bit < pageWidth; ++bit) {
            const bool sourceBlack = ((data[i] >> (7 - bit)) & 1U) == 0;
            const bool shouldPaint = darkMode ? !sourceBlack : sourceBlack;
            if (!shouldPaint) continue;
            xtc_frame::Rect destination;
            if (!mappedPixelRect(mapping, static_cast<uint16_t>(sourceXBase + bit),
                                 static_cast<uint16_t>(sourceY), destination)) {
              continue;
            }
            // Keep the common 1:1 path as cheap as the old renderer. Scaled
            // cells use explicit fill colors, while drawPixel preserves the
            // renderer's established dark-mode polarity.
            if (identityMapping) {
              renderer.drawPixel(destination.x, destination.y, true);
            } else {
              fillMappedCell(renderer, destination, true);
            }
          }
        }
      },
      8192);
  if (streamError != xtc::XtcError::OK) {
    LOG_ERR("XTR", "Failed to stream page %lu: %s", currentPage, xtc::errorToString(streamError));
    showStreamError();
    return;
  }

  const auto statusMode = SETTINGS.statusBarSpec().xtcMode;
  if (statusMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_TOP ||
      statusMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_BOTH) {
    renderStatusBarOverlay(StatusBarOverlayPosition::Top);
  }
  if (statusMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_BOTTOM ||
      statusMode == CrossPointSettings::XTC_STATUS_BAR_MODE::XTC_STATUS_BAR_BOTH) {
    renderStatusBarOverlay(StatusBarOverlayPosition::Bottom);
  }
  renderReaderSettingsDrawer();
  ReaderUtils::displayWithRefreshCycle(renderer, pagesUntilFullRefresh);
  LOG_DBG("XTR", "Rendered page %lu/%lu (%u-bit)", currentPage + 1, xtc->getPageCount(), bitDepth);
}
bool XtcReaderActivity::saveProgress() {
  if (!xtc) return false;
  if (progressLoadUncertain && !progressPositionChangedSinceLoad) {
    LOG_ERR("XTR", "Skipping progress save because saved progress could not be read safely");
    return false;
  }
  const uint32_t pageCount = xtc->getPageCount();
  const uint32_t pageToPersist = pageCount > 0 && currentPage >= pageCount ? pageCount - 1 : currentPage;
  if (hasPersistedProgressPage && lastPersistedPage == pageToPersist) return true;
  uint8_t data[4];
  data[0] = pageToPersist & 0xFF;
  data[1] = (pageToPersist >> 8) & 0xFF;
  data[2] = (pageToPersist >> 16) & 0xFF;
  data[3] = (pageToPersist >> 24) & 0xFF;
  if (!ProgressFile::writeAtomic(xtc->getCachePath(), data, sizeof(data))) {
    LOG_ERR("XTR", "Failed to save progress: page %lu", pageToPersist);
    return false;
  }
  lastPersistedPage = pageToPersist;
  hasPersistedProgressPage = true;
  progressLoadUncertain = false;
  progressPositionChangedSinceLoad = false;
  return true;
}

void XtcReaderActivity::loadProgress() {
  hasPersistedProgressPage = false;
  progressLoadUncertain = false;
  progressPositionChangedSinceLoad = false;
  uint8_t data[4]{};
  const ProgressFile::ExactReadResult result = ProgressFile::readExact(xtc->getCachePath(), data, sizeof(data));
  if (result == ProgressFile::ExactReadResult::Success || result == ProgressFile::ExactReadResult::Recovered) {
    const uint32_t savedPage = static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
                               (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
    if (savedPage < xtc->getPageCount()) {
      currentPage = savedPage;
      if (result == ProgressFile::ExactReadResult::Success) {
        lastPersistedPage = currentPage;
        hasPersistedProgressPage = true;
        LOG_DBG("XTR", "Loaded progress: page %lu", currentPage);
      } else {
        progressLoadUncertain = true;
        LOG_ERR("XTR", "Loaded recovery progress page %lu; source is not authoritative, preserving candidates",
                currentPage);
      }
      return;
    }
    progressLoadUncertain = true;
    LOG_ERR("XTR", "Saved progress page %lu is outside the book; preserving the saved file", savedPage);
    return;
  }

  if (result == ProgressFile::ExactReadResult::Missing) {
    currentPage = 0;
    LOG_DBG("XTR", "No saved progress; starting at page 0");
    return;
  }

  progressLoadUncertain = true;
  currentPage = 0;
  LOG_ERR("XTR", "Progress load uncertain result=%u; will not save page 0 unless position changes",
          static_cast<unsigned>(result));
}

void XtcReaderActivity::setCurrentPage(const uint32_t page) {
  if (currentPage == page) return;
  currentPage = page;
  progressPositionChangedSinceLoad = true;
}

ScreenshotInfo XtcReaderActivity::getScreenshotInfo() const {
  ScreenshotInfo info;
  info.readerType = ScreenshotInfo::ReaderType::Xtc;
  if (xtc) {
    const std::string t = xtc->getTitle();
    snprintf(info.title, sizeof(info.title), "%s", t.c_str());
    const uint32_t pageCount = xtc->getPageCount();
    info.totalPages = pageCount;
    // Clamp to last valid page to avoid sentinel value (currentPage == pageCount)
    uint32_t clampedPage = (pageCount > 0 && currentPage >= pageCount) ? pageCount - 1 : currentPage;
    info.progressPercent = pageCount > 0 ? xtc->calculateProgress(clampedPage) : 0;
    info.currentPage = static_cast<int>(clampedPage) + 1;
  } else {
    info.currentPage = currentPage + 1;
  }
  return info;
}

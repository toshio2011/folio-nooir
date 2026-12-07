#include "EpubReaderMenuActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include "BleInput.h"
#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "ReaderOverlayGeometry.h"
#include "components/UITheme.h"
#include "fontIds.h"

EpubReaderMenuActivity::EpubReaderMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                               const std::string& title, const int currentPage, const int totalPages,
                                               const int bookProgressPercent, const uint8_t currentOrientation,
                                               const bool hasFootnotes, const bool hasBookmarks, const bool hasClippings,
                                               QuickActions::Context quickActionContext, const bool xtcMode,
                                               const bool hasChapters, const uint8_t xtcReadingDirection,
                                               const uint8_t xtcPageFitMode, const uint8_t pageTurnOption,
                                               const bool hasKoReaderCredentials, const bool hasPublisherFontFamily)
    : Activity("EpubReaderMenu", renderer, mappedInput),
      menuItems(buildMenuItems(hasFootnotes, hasBookmarks, hasClippings, xtcMode, hasChapters,
                               hasKoReaderCredentials, hasPublisherFontFamily)),
      title(title),
      pendingOrientation(currentOrientation),
      selectedPageTurnOption(std::min<uint8_t>(pageTurnOption, 4)),
      quickActionContext(quickActionContext),
      xtcMode(xtcMode),
      pendingXtcReadingDirection(xtcReadingDirection <= 1 ? xtcReadingDirection : 0),
      pendingXtcPageFitMode(xtcPageFitMode <= 1 ? xtcPageFitMode : 0),
      currentPage(currentPage),
      totalPages(totalPages),
      bookProgressPercent(bookProgressPercent) {}

std::vector<EpubReaderMenuActivity::MenuItem> EpubReaderMenuActivity::buildMenuItems(bool hasFootnotes,
                                                                                     bool hasBookmarks,
                                                                                     bool hasClippings,
                                                                                     bool xtcMode,
                                                                                     bool hasChapters,
                                                                                     bool hasKoReaderCredentials,
                                                                                     bool hasPublisherFontFamily) {
  std::vector<MenuItem> items;
  if (xtcMode) {
    items.reserve(16);
    if (hasChapters) items.push_back({MenuAction::SELECT_CHAPTER, StrId::STR_SELECT_CHAPTER});
    items.push_back({MenuAction::READING_DIRECTION, StrId::STR_READING_DIRECTION});
    items.push_back({MenuAction::PAGE_FIT, StrId::STR_PAGE_FIT});
    if (hasBookmarks) items.push_back({MenuAction::BOOKMARKS, StrId::STR_BOOKMARKS});
    if (hasClippings) items.push_back({MenuAction::CLIPPINGS, StrId::STR_CLIPPINGS});
    items.push_back({MenuAction::TOGGLE_BOOKMARK, StrId::STR_TOGGLE_BOOKMARK});
    items.push_back({MenuAction::AUTO_PAGE_TURN, StrId::STR_AUTO_TURN_PAGES_PER_MIN});
    items.push_back({MenuAction::GO_TO_PAGE, StrId::STR_GO_TO_PAGE});
    items.push_back({MenuAction::GO_TO_PERCENT, StrId::STR_GO_TO_PERCENT});
    items.push_back({MenuAction::SCREENSHOT, StrId::STR_SCREENSHOT_BUTTON});
    items.push_back({MenuAction::GO_HOME, StrId::STR_GO_HOME_BUTTON});
    items.push_back({MenuAction::DELETE_CACHE, StrId::STR_CLEAR_COVER_CACHE});
    if (hasKoReaderCredentials) items.push_back({MenuAction::SYNC, StrId::STR_SYNC_PROGRESS});
    items.push_back({MenuAction::QUICK_ACTIONS, StrId::STR_QUICK_ACTIONS});
    items.push_back({MenuAction::READER_PRESETS, StrId::STR_READER_PRESETS});
#if FREEINK_CAP_BLE_HID_HOST
    items.push_back({MenuAction::BLUETOOTH, StrId::STR_BLUETOOTH});
#endif
    return items;
  }

  items.reserve(21);
  items.push_back({MenuAction::SELECT_CHAPTER, StrId::STR_SELECT_CHAPTER});
  items.push_back({MenuAction::READER_OPTIONS, StrId::STR_READER_OPTIONS});
  if (hasPublisherFontFamily)
    items.push_back({MenuAction::PUBLISHER_FONT_FAMILY, StrId::STR_FONT_FAMILY});
  if (hasFootnotes) {
    items.push_back({MenuAction::FOOTNOTES, StrId::STR_FOOTNOTES});
  }
  if (hasBookmarks) {
    items.push_back({MenuAction::BOOKMARKS, StrId::STR_BOOKMARKS});
  }
  if (hasClippings) {
    items.push_back({MenuAction::CLIPPINGS, StrId::STR_CLIPPINGS});
  }
  items.push_back({MenuAction::TOGGLE_BOOKMARK, StrId::STR_TOGGLE_BOOKMARK});
  items.push_back({MenuAction::DICTIONARY, StrId::STR_LOOKUP});
  items.push_back({MenuAction::CLIP_TEXT, StrId::STR_CLIP_TEXT});
  items.push_back({MenuAction::ROTATE_SCREEN, StrId::STR_ORIENTATION});
  items.push_back({MenuAction::AUTO_PAGE_TURN, StrId::STR_AUTO_TURN_PAGES_PER_MIN});
  items.push_back({MenuAction::GO_TO_PERCENT, StrId::STR_GO_TO_PERCENT});
  items.push_back({MenuAction::SCREENSHOT, StrId::STR_SCREENSHOT_BUTTON});
  items.push_back({MenuAction::DISPLAY_QR, StrId::STR_DISPLAY_QR});
  items.push_back({MenuAction::GO_HOME, StrId::STR_GO_HOME_BUTTON});
  items.push_back({MenuAction::SYNC, StrId::STR_SYNC_PROGRESS});
  items.push_back({MenuAction::NEARBY_POSITION_SYNC, StrId::STR_NEARBY_POSITION_SYNC});
  items.push_back({MenuAction::DELETE_CACHE, StrId::STR_DELETE_CACHE});
  items.push_back({MenuAction::QUICK_ACTIONS, StrId::STR_QUICK_ACTIONS});
  items.push_back({MenuAction::READER_PRESETS, StrId::STR_READER_PRESETS});
#if FREEINK_CAP_BLE_HID_HOST
  items.push_back({MenuAction::BLUETOOTH, StrId::STR_BLUETOOTH});
#endif
  return items;
}

void EpubReaderMenuActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void EpubReaderMenuActivity::onExit() { Activity::onExit(); }

void EpubReaderMenuActivity::closeCancelled() {
  ActivityResult result;
  result.isCancelled = true;
  result.data = MenuResult{-1, pendingOrientation, selectedPageTurnOption, -1, pendingXtcReadingDirection,
                           pendingXtcPageFitMode};
  setResult(std::move(result));
  finish();
}

bool EpubReaderMenuActivity::handleHomeGesture() {
  closeCancelled();
  return true;
}

void EpubReaderMenuActivity::loop() {
  // OptionPopup measures its rows on the main task. Keep UI text scaling
  // active here as well as during render so Reader Menu/Reader Options use
  // the configured size consistently.
  renderer.setUiScaleTextEnabled(true);
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) {
    if (!optionPopup.isActive()) quickActionPopup = false;
    // The popup acts on button press; if that input closed it, the trailing
    // release must be swallowed below (Back would close the menu, Confirm
    // would re-activate the selected item).
    popupClosing = !optionPopup.isActive();
    return;
  }
  if (popupClosing) {
    if (mappedInput.isPressed(MappedInputManager::Button::Back) ||
        mappedInput.isPressed(MappedInputManager::Button::Confirm)) {
      return;  // closing press still held
    }
    popupClosing = false;
    if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
        mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      return;  // swallow the release that closed the popup
    }
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    closeCancelled();
    return;
  }

  auto activateSelected = [this] {
    const auto selectedAction = menuItems[selectedIndex].action;
    if (selectedAction == MenuAction::ROTATE_SCREEN) {
      optionPopup.show(StrId::STR_ORIENTATION, orientationLabels.data(), static_cast<int>(orientationLabels.size()),
                       pendingOrientation, [this](int idx) {
                         pendingOrientation = idx;
                         requestUpdate();
                       });
      requestUpdate();
      return;
    }

    if (selectedAction == MenuAction::AUTO_PAGE_TURN) {
      optionPopup.show(I18N.get(StrId::STR_AUTO_TURN_PAGES_PER_MIN), pageTurnLabels.data(),
                       static_cast<int>(pageTurnLabels.size()), selectedPageTurnOption, [this](int idx) {
                         selectedPageTurnOption = idx;
                         requestUpdate();
                       });
      requestUpdate();
      return;
    }

    if (selectedAction == MenuAction::READING_DIRECTION) {
      const std::array<const char*, 2> labels = {I18N.get(readingDirectionLabels[0]), I18N.get(readingDirectionLabels[1])};
      optionPopup.show(I18N.get(StrId::STR_READING_DIRECTION), labels.data(), static_cast<int>(labels.size()),
                       pendingXtcReadingDirection, [this](int idx) {
                         pendingXtcReadingDirection = static_cast<uint8_t>(idx);
                         requestUpdate();
                       });
      requestUpdate();
      return;
    }

    if (selectedAction == MenuAction::PAGE_FIT) {
      const std::array<const char*, 2> labels = {I18N.get(pageFitLabels[0]), I18N.get(pageFitLabels[1])};
      optionPopup.show(I18N.get(StrId::STR_PAGE_FIT), labels.data(), static_cast<int>(labels.size()),
                       pendingXtcPageFitMode, [this](int idx) {
                         pendingXtcPageFitMode = static_cast<uint8_t>(idx);
                         requestUpdate();
                       });
      requestUpdate();
      return;
    }

    if (selectedAction == MenuAction::QUICK_ACTIONS) {
      const auto count = QuickActions::collectAvailable(quickActionContext, quickActionIds);
      if (count == 0) {
        requestUpdate();
        return;
      }
      const std::array<const char*, QuickActions::SLOT_COUNT> labels = {
          QuickActions::label(quickActionIds[0]), QuickActions::label(quickActionIds[1]),
          QuickActions::label(quickActionIds[2]), QuickActions::label(quickActionIds[3])};
      quickActionPopup = true;
      optionPopup.show(tr(STR_QUICK_ACTIONS), labels.data(), static_cast<int>(count), 0, [this](const int index) {
        quickActionPopup = false;
        if (index < 0 || index >= static_cast<int>(QuickActions::SLOT_COUNT)) return;
        setResult(MenuResult{static_cast<int>(MenuAction::QUICK_ACTIONS), pendingOrientation,
                             selectedPageTurnOption, static_cast<int>(quickActionIds[index]),
                             pendingXtcReadingDirection, pendingXtcPageFitMode});
        finish();
      });
      requestUpdate();
      return;
    }

    setResult(MenuResult{static_cast<int>(selectedAction), pendingOrientation, selectedPageTurnOption, -1,
                         pendingXtcReadingDirection, pendingXtcPageFitMode});
    finish();
  };

  auto metrics = UITheme::getInstance().getMetrics();
  Rect screen = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const auto orientation = renderer.getOrientation();
  const bool landscape = orientation == GfxRenderer::Orientation::LandscapeClockwise ||
                         orientation == GfxRenderer::Orientation::LandscapeCounterClockwise;
  // Keep a configured bottom Reader status bar outside the action sheet and
  // its navigation footer. The page and status bar remain visible below it.
  if (!landscape && SETTINGS.statusBarSpecForEdge(false).showBottom) {
    screen.height = std::max(0, screen.height - UITheme::getStatusBarHeightForEdge(false));
  }
  const auto geometry =
      reader_overlay::geometryFor(screen.y, screen.height, metrics.topPadding, metrics.headerHeight,
                                  metrics.tabBarHeight, metrics.verticalSpacing, metrics.buttonHintsHeight, landscape);
  const int contentTop = geometry.contentTop;
  const int contentHeight = geometry.contentHeight;
  switch (handleListTouch(selectedIndex, static_cast<int>(menuItems.size()), contentTop, contentHeight, false)) {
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
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, static_cast<int>(menuItems.size()));
    requestUpdate();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, static_cast<int>(menuItems.size()));
    requestUpdate();
    return;
  }

  // Handle navigation
  buttonNavigator.onNext([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, static_cast<int>(menuItems.size()));
    requestUpdate();
  });

  buttonNavigator.onPrevious([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, static_cast<int>(menuItems.size()));
    requestUpdate();
  });

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateSelected();
    return;
  }
}

void EpubReaderMenuActivity::render(RenderLock&&) {
  renderer.setUiScaleTextEnabled(true);
  // The action menu is a child activity over a preserved Reader framebuffer.
  // Keep it on the per-book Reader palette even if the activity stack has not
  // yet propagated the Reader context to this child render.
  const bool darkReader = SETTINGS.readerDarkMode != 0 && renderer.getRenderMode() == GfxRenderer::BW;
  renderer.setDarkMode(darkReader);
  if (optionPopup.processRender(renderer, mappedInput)) return;

  auto metrics = UITheme::getInstance().getMetrics();
  Rect screen = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const auto orientation = renderer.getOrientation();
  const bool landscape = orientation == GfxRenderer::Orientation::LandscapeClockwise ||
                         orientation == GfxRenderer::Orientation::LandscapeCounterClockwise;
  // Keep a configured bottom Reader status lane visible below the sheet.
  if (!landscape && SETTINGS.statusBarSpecForEdge(false).showBottom) {
    screen.height = std::max(0, screen.height - UITheme::getStatusBarHeightForEdge(false));
  }
  const auto geometry =
      reader_overlay::geometryFor(screen.y, screen.height, metrics.topPadding, metrics.headerHeight,
                                  metrics.tabBarHeight, metrics.verticalSpacing, metrics.buttonHintsHeight, landscape);

  // Only replace the sheet area. The framebuffer still contains the Reader
  // page above it, matching the quick settings drawer and avoiding an
  // unnecessary page redraw while the menu is open.
  const int displayWidth = renderer.getScreenWidth();
  // Solid fills bypass the renderer's BW dark-mode pixel inversion.
  renderer.fillRect(0, geometry.top, displayWidth, geometry.height, darkReader);
  renderer.drawLine(0, geometry.top, displayWidth - 1, geometry.top);

  GUI.drawHeader(renderer, Rect{screen.x, geometry.top + metrics.topPadding, screen.width, metrics.headerHeight},
                 title.c_str());

  // Progress summary
  std::string progressLine;
  if (totalPages > 0) {
    const char* positionLabel = xtcMode ? tr(STR_PAGE) : tr(STR_CHAPTER_PREFIX);
    progressLine = std::string(positionLabel) + (xtcMode ? " " : "") + std::to_string(currentPage) + "/" +
                   std::to_string(totalPages) + std::string(tr(STR_PAGES_SEPARATOR));
  }
  progressLine += std::string(tr(STR_BOOK_PREFIX)) + std::to_string(bookProgressPercent) + "%";
  GUI.drawSubHeader(
      renderer,
      Rect{screen.x, geometry.top + metrics.topPadding + metrics.headerHeight, screen.width, metrics.tabBarHeight},
      progressLine.c_str());

  const int contentTop = geometry.contentTop;
  const int contentHeight = geometry.contentHeight;

  GUI.drawList(
      renderer, Rect{screen.x, contentTop, screen.width, contentHeight}, menuItems.size(), selectedIndex,
      [this](int index) { return I18N.get(menuItems[index].labelId); }, nullptr, nullptr,
      [this](int index) {
        const auto value = menuItems[index].action;
        if (value == MenuAction::ROTATE_SCREEN) {
          // Render current orientation value on the right edge of the content area.
          return I18N.get(orientationLabels[pendingOrientation]);
        } else if (value == MenuAction::AUTO_PAGE_TURN) {
          // Render current page turn value on the right edge of the content area.
          return pageTurnLabels[selectedPageTurnOption];
        } else if (xtcMode && value == MenuAction::READING_DIRECTION) {
          return I18N.get(readingDirectionLabels[pendingXtcReadingDirection]);
        } else if (xtcMode && value == MenuAction::PAGE_FIT) {
          return I18N.get(pageFitLabels[pendingXtcPageFitMode]);
        } else if (value == MenuAction::BLUETOOTH) {
          // Sampled only when this existing menu is drawn; no Reader overlay,
          // notification refresh, background poll, or page-turn redraw is added.
          return bleinput::userFacingStatusText();
        } else {
          return "";
        }
      },
      true, nullptr, nullptr,
      [this](const int index) {
        const auto action = menuItems[index].action;
        return action == MenuAction::ROTATE_SCREEN || action == MenuAction::AUTO_PAGE_TURN ||
               action == MenuAction::BLUETOOTH ||
               (xtcMode && (action == MenuAction::READING_DIRECTION || action == MenuAction::PAGE_FIT));
      });

  // Footer / Hints
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  if (!mappedInput.hasTouch()) {
    // Keep button hints inside the partial sheet instead of using the theme's
    // screen-anchored footer, which can collide with the Reader status lane.
    const int hintTop = screen.y + screen.height - metrics.buttonHintsHeight;
    renderer.drawLine(0, hintTop, displayWidth - 1, hintTop);
    const char* hintLabels[] = {labels.btn1, labels.btn2, labels.btn3, labels.btn4};
    const int segmentWidth = screen.width / 4;
    for (int i = 0; i < 4; ++i) {
      if (hintLabels[i] == nullptr || hintLabels[i][0] == '\0') continue;
      const int textWidth = renderer.getTextWidth(UI_10_FONT_ID, hintLabels[i]);
      const int x = screen.x + i * segmentWidth + (segmentWidth - textWidth) / 2;
      renderer.drawText(UI_10_FONT_ID, x, hintTop + 7, hintLabels[i]);
    }
  } else {
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }

  renderer.displayBuffer();
}

#pragma once
#include <Epub.h>
#include <I18n.h>

#include <array>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"
#include "util/QuickActions.h"

class EpubReaderMenuActivity final : public Activity {
 public:
  // Menu actions available from the reader menu.
  enum class MenuAction {
    SELECT_CHAPTER,
    READER_OPTIONS,
    READING_DIRECTION,
    PAGE_FIT,
    FOOTNOTES,
    GO_TO_PAGE,
    GO_TO_PERCENT,
    AUTO_PAGE_TURN,
    ROTATE_SCREEN,
    BOOKMARKS,
    TOGGLE_BOOKMARK,
    SCREENSHOT,
    DISPLAY_QR,
    GO_HOME,
    SYNC,
    DELETE_CACHE,
    DICTIONARY,
    CLIP_TEXT,
    CLIPPINGS,
    QUICK_ACTIONS,
    BLUETOOTH,
    READER_PRESETS,
    NEARBY_POSITION_SYNC,
    PUBLISHER_FONT_FAMILY
  };

  explicit EpubReaderMenuActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const std::string& title,
                                  const int currentPage, const int totalPages, const int bookProgressPercent,
                                  const uint8_t currentOrientation, const bool hasFootnotes, bool hasBookmarks,
                                  bool hasClippings, QuickActions::Context quickActionContext, bool xtcMode = false,
                                  bool hasChapters = true, uint8_t xtcReadingDirection = 0,
                                  uint8_t xtcPageFitMode = 0, uint8_t pageTurnOption = 0,
                                  bool hasKoReaderCredentials = false,
                                  bool hasPublisherFontFamily = false);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  // Reader menu navigation is bounded UI-only work; Reader's own state gate
  // still blocks it while a Section/render is resource-sensitive.
  bool bluetoothRenderSafe() const override { return true; }
  bool handleHomeGesture() override;
  bool hasModalOverlay() const override { return optionPopup.isActive() || quickActionPopup; }

 private:
  struct MenuItem {
    MenuAction action;
    StrId labelId;
  };

  static std::vector<MenuItem> buildMenuItems(bool hasFootnotes, bool hasBookmarks, bool hasClippings, bool xtcMode,
                                               bool hasChapters, bool hasKoReaderCredentials,
                                               bool hasPublisherFontFamily);
  void closeCancelled();

  // Fixed menu layout
  const std::vector<MenuItem> menuItems;

  int selectedIndex = 0;

  ButtonNavigator buttonNavigator;
  OptionPopup optionPopup;
  // True while the button press that closed the popup is still held; its release
  // must not fall through to the menu's own Back/Confirm handlers.
  bool popupClosing = false;
  std::string title = "Reader Menu";
  uint8_t pendingOrientation = 0;
  uint8_t selectedPageTurnOption = 0;
  QuickActions::Context quickActionContext;
  std::array<QuickActions::ActionId, QuickActions::SLOT_COUNT> quickActionIds{};
  bool quickActionPopup = false;
  bool xtcMode = false;
  uint8_t pendingXtcReadingDirection = 0;
  uint8_t pendingXtcPageFitMode = 0;
  const std::vector<StrId> orientationLabels = {StrId::STR_PORTRAIT, StrId::STR_LANDSCAPE_CW, StrId::STR_INVERTED,
                                                StrId::STR_LANDSCAPE_CCW};
  const std::array<StrId, 2> readingDirectionLabels = {StrId::STR_DIR_LEFT, StrId::STR_DIR_RIGHT};
  const std::array<StrId, 2> pageFitLabels = {StrId::STR_FIT, StrId::STR_CROP};
  const std::vector<const char*> pageTurnLabels = {I18N.get(StrId::STR_STATE_OFF), "1", "3", "6", "12"};
  int currentPage = 0;
  int totalPages = 0;
  int bookProgressPercent = 0;
};

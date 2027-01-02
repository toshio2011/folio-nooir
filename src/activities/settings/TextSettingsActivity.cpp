#include "TextSettingsActivity.h"

#include <Epub/WordSpacing.h>
#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

#include "BleInput.h"
#include "CrossPointSettings.h"
#include "FontSelectionCompatibility.h"
#include "MappedInputManager.h"
#include "ReaderPersonalizationStore.h"
#include "SdCardFontSystem.h"
#include "TextSettingsPreview.h"
#include "activities/ActivityManager.h"
#include "activities/util/IntervalSelectionActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/ReaderFontPreference.h"

namespace {
// Tab labels for Font | Size | Layout | Style | Dict. | Controls (shared by
// render and loop touch hit-testing).
constexpr StrId TAB_NAME_IDS[] = {StrId::STR_FONT, StrId::STR_SIZE, StrId::STR_LAYOUT, StrId::STR_STYLE,
                                  StrId::STR_DICTIONARY, StrId::STR_CAT_CONTROLS};
constexpr size_t DICTIONARY_TAB_INDEX = 4;
constexpr char DICTIONARY_TAB_LABEL[] = "Dict.";

const char* textSettingsTabLabel(const size_t index) {
  return index == DICTIONARY_TAB_INDEX ? DICTIONARY_TAB_LABEL : I18N.get(TAB_NAME_IDS[index]);
}

constexpr StrId CONTROL_ROW_NAME_IDS[] = {StrId::STR_LONG_PRESS_BEHAVIOR, StrId::STR_SIDE_LONG_PRESS_ACTION,
                                          StrId::STR_LONG_PRESS_MENU, StrId::STR_LONG_PWR_BTN};

constexpr StrId FRONT_LONG_PRESS_OPTIONS[] = {
    StrId::STR_LONG_PRESS_BEHAVIOR_OFF, StrId::STR_LONG_PRESS_BEHAVIOR_SKIP,
    StrId::STR_LONG_PRESS_BEHAVIOR_ORIENTATION, StrId::STR_SIDE_LONG_PRESS_FONT_SIZE};
constexpr StrId SIDE_LONG_PRESS_OPTIONS[] = {StrId::STR_SIDE_LONG_PRESS_OFF, StrId::STR_SIDE_LONG_PRESS_CHAPTER,
                                             StrId::STR_SIDE_LONG_PRESS_FONT_SIZE,
                                             StrId::STR_SIDE_LONG_PRESS_ORIENTATION,
                                             StrId::STR_TOGGLE_BLUETOOTH};
constexpr StrId MENU_LONG_PRESS_OPTIONS[] = {
    StrId::STR_KOSYNC, StrId::STR_DISABLED, StrId::STR_BOOKMARK_OPTION, StrId::STR_DICTIONARY, StrId::STR_DARK,
    StrId::STR_LONG_PRESS_MENU_READER_OPTIONS, StrId::STR_LONG_PWR_SLEEP, StrId::STR_LONG_PWR_READING_STATS,
    StrId::STR_LONG_PWR_SCREENSHOT, StrId::STR_TOGGLE_BLUETOOTH};
constexpr StrId POWER_LONG_PRESS_OPTIONS[] = {
    StrId::STR_LONG_PWR_SLEEP, StrId::STR_LONG_PWR_READER_OPTIONS, StrId::STR_LONG_PWR_READING_STATS,
    StrId::STR_LONG_PWR_SCREENSHOT, StrId::STR_LONG_PWR_IGNORE, StrId::STR_BOOKMARK_OPTION, StrId::STR_DICTIONARY,
    StrId::STR_DARK, StrId::STR_KOSYNC, StrId::STR_TOGGLE_BLUETOOTH};
constexpr StrId HIGHLIGHT_COLOR_IDS[] = {StrId::STR_HIGHLIGHT_BLACK, StrId::STR_HIGHLIGHT_DARK_GRAY,
                                         StrId::STR_HIGHLIGHT_LIGHT_GRAY, StrId::STR_HIGHLIGHT_WHITE};
constexpr StrId TEXT_DARKNESS_IDS[] = {StrId::STR_TEXT_DARKNESS_NORMAL, StrId::STR_TEXT_DARKNESS_DARK,
                                       StrId::STR_TEXT_DARKNESS_DARKER};
constexpr StrId WORD_SPACING_IDS[] = {
    StrId::STR_WORD_SPACING_TIGHT_4, StrId::STR_WORD_SPACING_TIGHT_3, StrId::STR_WORD_SPACING_TIGHT_2,
    StrId::STR_WORD_SPACING_TIGHT_1, StrId::STR_WORD_SPACING_NORMAL, StrId::STR_WORD_SPACING_WIDE_1,
    StrId::STR_WORD_SPACING_WIDE_2, StrId::STR_WORD_SPACING_WIDE_3, StrId::STR_WORD_SPACING_WIDE_4};
constexpr StrId CHARACTER_SPACING_IDS[] = {
    StrId::STR_CHARACTER_SPACING_MINUS_2_5, StrId::STR_CHARACTER_SPACING_MINUS_2,
    StrId::STR_CHARACTER_SPACING_MINUS_1_5, StrId::STR_CHARACTER_SPACING_MINUS_1,
    StrId::STR_CHARACTER_SPACING_MINUS_0_5, StrId::STR_CHARACTER_SPACING_NORMAL,
    StrId::STR_CHARACTER_SPACING_PLUS_0_5, StrId::STR_CHARACTER_SPACING_PLUS_1,
    StrId::STR_CHARACTER_SPACING_PLUS_1_5, StrId::STR_CHARACTER_SPACING_PLUS_2,
    StrId::STR_CHARACTER_SPACING_PLUS_2_5};

int findCurrentFontIndex(const SdCardFontRegistry* registry, const char* familyId, const char* sdFontFamilyName,
                         uint8_t fontFamily) {
  const char* selectedFamily = reader_font_preference::selectedBitmapPackName(familyId, sdFontFamilyName);
  if (selectedFamily && registry) {
    const auto& families = registry->getFamilies();
    for (int i = 0; i < static_cast<int>(families.size()); i++) {
      if (families[i].name == selectedFamily) {
        return CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT + i;
      }
    }
  }

  return FontSelectionCompatibility::readerVisibleIndex(fontFamily);
}

constexpr StrId ALIGNMENT_IDS[] = {StrId::STR_JUSTIFY, StrId::STR_ALIGN_LEFT, StrId::STR_CENTER, StrId::STR_ALIGN_RIGHT,
                                   StrId::STR_BOOK_S_STYLE};
constexpr int MARGIN_MIN = CrossPointSettings::SCREEN_MARGIN_MIN;
constexpr int MARGIN_MAX = CrossPointSettings::SCREEN_MARGIN_MAX;
constexpr int MARGIN_STEP = CrossPointSettings::SCREEN_MARGIN_STEP;
}  // namespace

TextSettingsActivity::TextSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const SdCardFontRegistry* registry, Tab initialTab)
    : Activity("TextSettings", renderer, mappedInput), registry_(registry), tab_(initialTab) {}

void TextSettingsActivity::rebuildReaderSizeOptions(const uint8_t preferredPointSize) {
  sizes_.clear();
  sizes_.reserve(reader_font_preference::kMaxPointSize - reader_font_preference::kMinPointSize + 1);
  const char* selectedFamily =
      reader_font_preference::selectedBitmapPackName(SETTINGS.readerFontFamilyId, SETTINGS.sdFontFamilyName);
  const SdCardFontFamilyInfo* family = registry_ && selectedFamily ? registry_->findFamily(selectedFamily) : nullptr;
  if (family != nullptr) {
    for (const uint8_t pointSize : family->availableSizes()) {
      if (pointSize < reader_font_preference::kMinPointSize || pointSize > reader_font_preference::kMaxPointSize) {
        continue;
      }
      sizes_.push_back({std::to_string(pointSize) + " pt", pointSize});
    }
  }

  if (sizes_.empty()) {
    sizes_.push_back({I18N.get(StrId::STR_FONT_12_PT), 12});
    sizes_.push_back({I18N.get(StrId::STR_FONT_14_PT), 14});
    sizes_.push_back({I18N.get(StrId::STR_FONT_16_PT), 16});
    sizes_.push_back({I18N.get(StrId::STR_FONT_18_PT), 18});
  }

  int closestIndex = 0;
  int closestDistance = 1000;
  for (int i = 0; i < static_cast<int>(sizes_.size()); ++i) {
    const uint8_t optionPointSize = sizes_[i].settingIndex;
    const int distance = std::abs(static_cast<int>(optionPointSize) - preferredPointSize);
    if (distance < closestDistance) {
      closestIndex = i;
      closestDistance = distance;
    }
  }
  currentSizeIndex_ = closestIndex;
}

void TextSettingsActivity::rebuildDictionarySizeOptions(const uint8_t preferredPointSize) {
  dictionarySizes_.clear();
  dictionarySizes_.reserve(4);
  dictionarySizes_.push_back({I18N.get(StrId::STR_FONT_12_PT), static_cast<uint8_t>(CrossPointSettings::SMALL)});
  dictionarySizes_.push_back({I18N.get(StrId::STR_FONT_14_PT), static_cast<uint8_t>(CrossPointSettings::MEDIUM)});
  dictionarySizes_.push_back({I18N.get(StrId::STR_FONT_16_PT), static_cast<uint8_t>(CrossPointSettings::LARGE)});
  dictionarySizes_.push_back({I18N.get(StrId::STR_FONT_18_PT), static_cast<uint8_t>(CrossPointSettings::EXTRA_LARGE)});

  currentDictionarySizeIndex_ = 0;
  int bestDistance = 1000;
  for (int i = 0; i < static_cast<int>(dictionarySizes_.size()); ++i) {
    const uint8_t storedSize = dictionarySizes_[i].settingIndex;
    const uint8_t pointSize = reader_font_preference::pointSizeFromLegacyIndex(storedSize);
    const int distance = std::abs(static_cast<int>(pointSize) - preferredPointSize);
    if (distance < bestDistance) {
      currentDictionarySizeIndex_ = i;
      bestDistance = distance;
    }
  }
}

void TextSettingsActivity::onEnter() {
  Activity::onEnter();

  metrics_ = UITheme::getInstance().getMetrics();
  afterHeader = metrics_.topPadding + metrics_.headerHeight + metrics_.verticalSpacing;
  bottomReserved = metrics_.buttonHintsHeight + metrics_.verticalSpacing;
  usableHeight = renderer.getScreenHeight() - afterHeader - bottomReserved;
  previewHeight = usableHeight * metrics_.previewHeightPercent / 100;

  fonts_.clear();
  fonts_.reserve(CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT + (registry_ ? registry_->getFamilyCount() : 0));
  fonts_.push_back({"Lexend Deca", true, static_cast<uint8_t>(CrossPointSettings::NOTOSERIF)});
  if (registry_) {
    const auto& families = registry_->getFamilies();
    for (int i = 0; i < static_cast<int>(families.size()); i++) {
      fonts_.push_back({families[i].name, false,
                        static_cast<uint8_t>(CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT + i)});
    }
  }

  const uint8_t currentReaderPointSize = SETTINGS.fontSizePt;
  rebuildReaderSizeOptions(currentReaderPointSize);

  dictionaryFonts_.clear();
  dictionaryFonts_.push_back({I18N.get(StrId::STR_USE_READER_FONT), false,
                              static_cast<uint8_t>(CrossPointSettings::DICT_USE_READER)});
  dictionaryFonts_.push_back({I18N.get(StrId::STR_NOTO_SERIF), true,
                              static_cast<uint8_t>(CrossPointSettings::DICT_NOTOSERIF)});
  currentFamilyIndex_ =
      findCurrentFontIndex(registry_, SETTINGS.readerFontFamilyId, SETTINGS.sdFontFamilyName, SETTINGS.fontFamily);
  currentSizeIndex_ = std::clamp(currentSizeIndex_, 0, static_cast<int>(sizes_.size()) - 1);
  currentDictionaryFamilyIndex_ = 0;
  const uint8_t visibleDictionaryFamily =
      FontSelectionCompatibility::dictionaryFamilyForUi(SETTINGS.dictionaryFontFamily);
  for (int i = 0; i < static_cast<int>(dictionaryFonts_.size()); ++i) {
    if (dictionaryFonts_[i].settingIndex == visibleDictionaryFamily) {
      currentDictionaryFamilyIndex_ = i;
      break;
    }
  }
  rebuildDictionarySizeOptions(reader_font_preference::pointSizeFromLegacyIndex(SETTINGS.dictionaryFontSize));
  std::fill(std::begin(selectedIndex_), std::end(selectedIndex_), 1);       // default to the first list row
  selectedIndex_[static_cast<int>(Tab::Family)] = currentFamilyIndex_ + 1;  // Family/Size open on current selection
  selectedIndex_[static_cast<int>(Tab::Size)] = currentSizeIndex_ + 1;
  selectedIndex_[static_cast<int>(Tab::Dictionary)] = currentDictionaryFamilyIndex_ + 1;

  requestUpdate();
}

void TextSettingsActivity::onExit() { Activity::onExit(); }

bool TextSettingsActivity::bluetoothResourceSensitive() const {
  // The standalone Text Settings route can enumerate/preview SD fonts and is
  // not the lightweight Reader Settings overlay. In a Reader child, allow BLE
  // only until the user requests an operation that reloads font ownership.
  if (!activityManager.isReaderActivity()) return true;
  return fontOperationChanged_ || pendingFontOperation_ != PendingFontOperation::None ||
         fontRenderPending_.load(std::memory_order_acquire);
}

bool TextSettingsActivity::bluetoothRenderSafe() const {
  return activityManager.isReaderActivity() && !bluetoothResourceSensitive();
}

bool TextSettingsActivity::handleHomeGesture() {
  // Reader Options is a modal child of the reader.  A bottom-edge swipe is
  // treated as Home by ActivityManager before this activity's loop() runs;
  // while editing reader settings it should close the options and resume the
  // book instead of replacing the whole reader with the bookshelf.
  if (!activityManager.isReaderActivity()) return false;
  finish();
  return true;
}

TextSettingsActivity::PaneGeometry TextSettingsActivity::paneGeometry() const {
  const int previewTop = afterHeader;
  const int tabTop = previewTop + previewHeight;
  const int captionH = renderer.getTextHeight(UI_10_FONT_ID) + metrics_.verticalSpacing;
  const int listTop = tabTop + metrics_.tabBarHeight + metrics_.verticalSpacing;
  const int listHeight = usableHeight - previewHeight - metrics_.tabBarHeight - metrics_.verticalSpacing - captionH;
  return {previewTop, tabTop, listTop, listHeight};
}

bool TextSettingsActivity::handleTouch() {
  // Inert on non-touch boards: the events simply never fire.
  int tx = 0;
  int ty = 0;
  const auto geo = paneGeometry();
  const int listCount = currentListSize();

  // TODO: this tab-bar touch pass duplicates SettingsActivity's
  // this will have to be refactored when a handleTabBarTouch() helper exist
  // (similar to handleListTouch)
  auto buildTabs = [this]() {
    std::vector<TabInfo> tabs;
    tabs.reserve(static_cast<int>(Tab::Count));
    for (int t = 0; t < static_cast<int>(Tab::Count); t++) {
      tabs.push_back({textSettingsTabLabel(t), tab_ == static_cast<Tab>(t)});
    }
    return tabs;
  };
  int tabHit = -1;
  if ((mappedInput.wasScreenTouchDown(tx, ty) || mappedInput.wasScreenTapped(tx, ty)) &&
      GUI.tabIndexFromPoint(renderer, Rect{0, geo.tabTop, renderer.getScreenWidth(), metrics_.tabBarHeight},
                            buildTabs(), tx, ty, tabHit)) {
    if (tab_ != static_cast<Tab>(tabHit)) {
      tab_ = static_cast<Tab>(tabHit);
      selectedIndex() = 0;
      requestUpdate();
    }
    return true;
  }

  int row = std::max(0, selectedIndex() - 1);
  switch (handleListTouch(row, listCount, geo.listTop, geo.listHeight, /*hasSubtitle=*/false)) {
    case ListTouchResult::Activated:
      selectedIndex() = row + 1;
      activateRow(row);
      return true;
    case ListTouchResult::Consumed:
      selectedIndex() = row + 1;
      return true;
    case ListTouchResult::None:
      break;
  }

  // Vertical swipe pages the list (Family/Size); short lists just clamp.
  const int pageItems = GUI.getListPageItems(geo.listHeight, false);
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) {
    selectedIndex() =
        selectedIndex() == 0 ? 1 : ButtonNavigator::nextPageIndex(selectedIndex(), listCount + 1, pageItems);
    requestUpdate();
    return true;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    selectedIndex() = ButtonNavigator::previousPageIndex(selectedIndex(), listCount + 1, pageItems);
    requestUpdate();
    return true;
  }

  return false;
}

void TextSettingsActivity::loop() {
  renderer.setUiScaleTextEnabled(true);
  if (pendingFontOperation_ != PendingFontOperation::None) {
    // The activity-level admission manager suspends NimBLE before this point.
    // Keep the operation pending if called from an unexpected path while the
    // host is still resident; never reload an SD font beside NimBLE.
    if (BleHid.isRunning()) return;
    const PendingFontOperation operation = pendingFontOperation_;
    const int index = pendingFontIndex_;
    pendingFontOperation_ = PendingFontOperation::None;
    pendingFontIndex_ = -1;
    fontOperationChanged_ = true;
    fontRenderPending_.store(true, std::memory_order_release);
    if (operation == PendingFontOperation::Family) {
      if (index >= 0 && index < static_cast<int>(fonts_.size())) applyFamily(index);
    } else if (index >= 0 && index < static_cast<int>(sizes_.size())) {
      applySize(index);
    }
    requestUpdate();
    return;
  }
  if (optionPopup_.handleInput(mappedInput, [this] { requestUpdate(); })) return;  // picker owns input while open

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    if (selectedIndex() == 0) {
      switchTab();
      return;
    }

    activateRow(selectedIndex() - 1);
    return;
  }

  if (handleTouch()) return;

  const int ringSize = currentListSize() + 1;  // +1 for the tab bar at position 0

  buttonNavigator_.onNextRelease([this, ringSize] {
    selectedIndex() = ButtonNavigator::nextIndex(selectedIndex(), ringSize);
    requestUpdate();
  });

  buttonNavigator_.onPreviousRelease([this, ringSize] {
    selectedIndex() = ButtonNavigator::previousIndex(selectedIndex(), ringSize);
    requestUpdate();
  });

  buttonNavigator_.onNextContinuous([this] { switchTab(); });
  buttonNavigator_.onPreviousContinuous([this] { switchTab(-1); });
}

void TextSettingsActivity::render(RenderLock&&) {
  renderer.setUiScaleTextEnabled(true);
  if (optionPopup_.processRender(renderer, mappedInput)) return;  // picker draws over everything

  renderer.clearScreen();

  const auto pageWidth = renderer.getScreenWidth();

  GUI.drawHeader(renderer, Rect{0, metrics_.topPadding, pageWidth, metrics_.headerHeight}, tr(STR_TEXT_SETTINGS));

  const auto geo = paneGeometry();
  const char* familyName = (currentFamilyIndex_ >= 0 && currentFamilyIndex_ < static_cast<int>(fonts_.size()))
                               ? fonts_[currentFamilyIndex_].name.c_str()
                               : "";
  const char* sizeName = (currentSizeIndex_ >= 0 && currentSizeIndex_ < static_cast<int>(sizes_.size()))
                             ? sizes_[currentSizeIndex_].name.c_str()
                             : "";
#if FREEINK_CAP_BLE_HID_HOST
  if (activityManager.isReaderActivity() && BleHid.isRunning()) {
    GUI.drawHelpText(renderer, Rect{metrics_.previewPadding, geo.previewTop,
                                   pageWidth - 2 * metrics_.previewPadding, previewHeight},
                     tr(STR_BT_FONT_PREVIEW_PAUSED));
  } else
#endif
  {
    const GfxRenderer::TextDarknessScope textDarkness(renderer, SETTINGS.textDarkness);
    textsettings::renderPreview(renderer, previewLayout_, metrics_.previewPadding, metrics_.verticalSpacing,
                                geo.previewTop, previewHeight, familyName, sizeName);
  }

  const bool onTabBar = selectedIndex() == 0;
  std::vector<TabInfo> tabs;
  tabs.reserve(static_cast<int>(Tab::Count));
  for (int t = 0; t < static_cast<int>(Tab::Count); t++) {
    tabs.push_back({textSettingsTabLabel(t), tab_ == static_cast<Tab>(t)});
  }
  GUI.drawTabBar(renderer, Rect{0, geo.tabTop, pageWidth, metrics_.tabBarHeight}, tabs, onTabBar);

  const Rect listRect{0, geo.listTop, pageWidth, geo.listHeight};
  const int selectedItem = selectedIndex() - 1;
  const char* confirmLabel = tr(STR_SELECT);

  switch (tab_) {
    case Tab::Family:
      GUI.drawList(
          renderer, listRect, static_cast<int>(fonts_.size()), selectedItem,
          [this](int index) { return fonts_[index].name; }, nullptr, nullptr,
          [this](int index) -> std::string { return index == currentFamilyIndex_ ? tr(STR_SELECTED) : ""; }, true);
      if (onTabBar) confirmLabel = tr(STR_SIZE);
      break;

    case Tab::Size:
      GUI.drawList(
          renderer, listRect, static_cast<int>(sizes_.size()), selectedItem,
          [this](int index) { return sizes_[index].name; }, nullptr, nullptr,
          [this](int index) -> std::string { return index == currentSizeIndex_ ? tr(STR_SELECTED) : ""; }, true);
      if (onTabBar) confirmLabel = tr(STR_LAYOUT);
      break;

    case Tab::Layout: {
      constexpr int LAYOUT_ROWS = static_cast<int>(LayoutRow::Count);
      static constexpr StrId ROW_NAME_IDS[LAYOUT_ROWS] = {StrId::STR_LINE_SPACING, StrId::STR_EXTRA_SPACING,
                                                          StrId::STR_FORCE_PARAGRAPH_INDENTS, StrId::STR_ALIGNMENT,
                                                          StrId::STR_SCREEN_MARGIN, StrId::STR_WORD_SPACING,
                                                          StrId::STR_CHARACTER_SPACING};
      GUI.drawList(
          renderer, listRect, LAYOUT_ROWS, selectedItem,
          [](int index) { return std::string(I18N.get(ROW_NAME_IDS[index])); }, nullptr, nullptr,
          [this](int index) { return layoutValueText(index); }, true, nullptr,
          [this](const int index) -> int {
            if (index == static_cast<int>(LayoutRow::ParaSpacing)) return SETTINGS.extraParagraphSpacing ? 1 : 0;
            if (index == static_cast<int>(LayoutRow::ForceIndents)) return SETTINGS.forceParagraphIndents ? 1 : 0;
            return -1;
          },
          [](const int index) {
            return index == static_cast<int>(LayoutRow::LineSpacing) ||
                   index == static_cast<int>(LayoutRow::Alignment) ||
                   index == static_cast<int>(LayoutRow::ScreenMargin) ||
                   index == static_cast<int>(LayoutRow::WordSpacing) ||
                   index == static_cast<int>(LayoutRow::CharacterSpacing);
          });
      if (onTabBar)
        confirmLabel = tr(STR_STYLE);
      else  // Extra Paragraph Spacing toggles; the rest open a picker
        confirmLabel = (selectedItem == static_cast<int>(LayoutRow::ParaSpacing) ||
                        selectedItem == static_cast<int>(LayoutRow::ForceIndents))
                            ? tr(STR_TOGGLE)
                            : tr(STR_SELECT);
      break;
    }

    case Tab::Style: {
      constexpr int STYLE_ROWS = static_cast<int>(StyleRow::Count);
      static constexpr StrId ROW_NAME_IDS[STYLE_ROWS] = {StrId::STR_FOCUS_READING, StrId::STR_GUIDE_DOTS,
                                                         StrId::STR_HYPHENATION, StrId::STR_EMBEDDED_STYLE,
                                                         StrId::STR_TEXT_AA, StrId::STR_TEXT_DARKNESS,
                                                         StrId::STR_HIGHLIGHT_COLOR};
      GUI.drawList(
          renderer, listRect, STYLE_ROWS, selectedItem,
          [](int index) { return std::string(I18N.get(ROW_NAME_IDS[index])); }, nullptr, nullptr,
          [this](int index) { return styleValueText(index); }, true, nullptr,
          [this](const int index) -> int {
            switch (static_cast<StyleRow>(index)) {
              case StyleRow::FocusReading:
                return SETTINGS.focusReadingEnabled ? 1 : 0;
              case StyleRow::GuideDots:
                return SETTINGS.guideDots ? 1 : 0;
              case StyleRow::Hyphenation:
                return SETTINGS.hyphenationEnabled ? 1 : 0;
              case StyleRow::EmbeddedStyle:
                return SETTINGS.embeddedStyle ? 1 : 0;
              case StyleRow::AntiAliasing:
                return SETTINGS.textAntiAliasing ? 1 : 0;
              default:
                return -1;
            }
          },
          [](const int index) { return index == static_cast<int>(StyleRow::HighlightColor); });
      if (onTabBar) {
        confirmLabel = tr(STR_FONT);
      } else {
        confirmLabel = (selectedItem == static_cast<int>(StyleRow::HighlightColor) ||
                        selectedItem == static_cast<int>(StyleRow::TextDarkness))
                           ? tr(STR_SELECT)
                           : tr(STR_TOGGLE);
      }
      break;
    }

    case Tab::Dictionary: {
      constexpr int DICTIONARY_ROWS = 2;
      static constexpr StrId ROW_NAME_IDS[DICTIONARY_ROWS] = {StrId::STR_FONT, StrId::STR_SIZE};
      GUI.drawList(
          renderer, listRect, DICTIONARY_ROWS, selectedItem,
          [](int index) { return std::string(I18N.get(ROW_NAME_IDS[index])); }, nullptr, nullptr,
          [this](int index) {
            return index == 0 ? dictionaryFonts_[currentDictionaryFamilyIndex_].name
                              : dictionarySizes_[currentDictionarySizeIndex_].name;
          },
          true);
      confirmLabel = onTabBar ? tr(STR_FONT) : tr(STR_SELECT);
      break;
    }

    case Tab::Controls: {
      constexpr int CONTROL_ROWS = static_cast<int>(ControlRow::Count);
      GUI.drawList(
          renderer, listRect, CONTROL_ROWS, selectedItem,
          [](int index) { return std::string(I18N.get(CONTROL_ROW_NAME_IDS[index])); }, nullptr, nullptr,
          [this](int index) { return controlValueText(index); }, true, nullptr, nullptr,
          [](const int) { return true; });
      confirmLabel = onTabBar ? tr(STR_FONT) : tr(STR_SELECT);
      break;
    }

    default:
      break;
  }

  if (focusedRowHasNoPreview()) {
    const int capY = geo.listTop + geo.listHeight + metrics_.verticalSpacing;
    renderer.drawText(UI_10_FONT_ID, metrics_.previewPadding, capY, tr(STR_NOT_IN_PREVIEW));
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirmLabel, tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);

  renderer.displayBuffer();
  fontRenderPending_.store(false, std::memory_order_release);
}

// Font switching runs on the main task from loop(), which deliberately holds no
// RenderLock. ensureLoaded() deletes the resident SdCardFont before loading the
// next one, and the render task walks that same object inside the preview's
// prewarmCache() — so without this lock a font switch can free the mini glyph
// arrays out from under prewarmStyle() (crash: null s.miniGlyphs mid-read/sort).
void TextSettingsActivity::applyFamily(int listIndex) {
  RenderLock lock;
  const uint8_t preferredPointSize = SETTINGS.fontSizePt;
  const auto& font = fonts_[listIndex];
  if (font.isBuiltin) {
    SETTINGS.fontFamily = font.settingIndex;
    std::strncpy(SETTINGS.readerFontFamilyId, reader_font_preference::kLexendDeca,
                 sizeof(SETTINGS.readerFontFamilyId) - 1);
    SETTINGS.readerFontFamilyId[sizeof(SETTINGS.readerFontFamilyId) - 1] = '\0';
    SETTINGS.sdFontFamilyName[0] = '\0';
    std::strncpy(SETTINGS.readerFontFamilyId, reader_font_preference::kNotoSerif,
                 sizeof(SETTINGS.readerFontFamilyId) - 1);
    SETTINGS.readerFontFamilyId[sizeof(SETTINGS.readerFontFamilyId) - 1] = '\0';
    currentFamilyIndex_ = listIndex;
  } else if (registry_) {
    const int sdIdx = font.settingIndex - CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT;
    const auto& families = registry_->getFamilies();
    if (sdIdx < static_cast<int>(families.size())) {
      strncpy(SETTINGS.sdFontFamilyName, families[sdIdx].name.c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
      SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
      const char* stableId = reader_font_preference::familyIdForBitmapPackName(families[sdIdx].name.c_str());
      if (stableId) {
        std::strncpy(SETTINGS.readerFontFamilyId, stableId, sizeof(SETTINGS.readerFontFamilyId) - 1);
        SETTINGS.readerFontFamilyId[sizeof(SETTINGS.readerFontFamilyId) - 1] = '\0';
      }
      currentFamilyIndex_ = listIndex;
    }
  }
  rebuildReaderSizeOptions(preferredPointSize);
  SETTINGS.fontSizePt = sizes_[currentSizeIndex_].settingIndex;
  SETTINGS.fontSize = reader_font_preference::legacyIndexFromPointSize(SETTINGS.fontSizePt);
  rebuildDictionarySizeOptions(reader_font_preference::pointSizeFromLegacyIndex(SETTINGS.dictionaryFontSize));
  selectedIndex_[static_cast<int>(Tab::Size)] = currentSizeIndex_ + 1;
  selectedIndex_[static_cast<int>(Tab::Dictionary)] = currentDictionaryFamilyIndex_ + 1;
  sdFontSystem.ensureLoaded(renderer);
  requestUpdate();
}

void TextSettingsActivity::activateRow(int row) {
  switch (tab_) {
    case Tab::Family:
      if (row != currentFamilyIndex_) {
        pendingFontOperation_ = PendingFontOperation::Family;
        pendingFontIndex_ = row;
      }
      break;
    case Tab::Size:
      if (row != currentSizeIndex_) {
        pendingFontOperation_ = PendingFontOperation::Size;
        pendingFontIndex_ = row;
      }
      break;
    case Tab::Layout:
      confirmLayoutRow(row);
      break;
    case Tab::Style:
      confirmStyleRow(row);
      break;
    case Tab::Dictionary:
      if (row == 0) {
        std::vector<std::string> options;
        options.reserve(dictionaryFonts_.size());
        for (const auto& entry : dictionaryFonts_) options.push_back(entry.name);
        optionPopup_.show(StrId::STR_FONT, options, currentDictionaryFamilyIndex_, [this](int index) {
          applyDictionaryFamily(index);
        });
      } else if (row == 1) {
        std::vector<std::string> options;
        options.reserve(dictionarySizes_.size());
        for (const auto& entry : dictionarySizes_) options.push_back(entry.name);
        optionPopup_.show(StrId::STR_SIZE, options, currentDictionarySizeIndex_, [this](int index) {
          applyDictionarySize(index);
        });
      }
      requestUpdate();
      break;
    case Tab::Controls:
      activateControlRow(row);
      break;
    default:
      break;
  }
}

// Same RenderLock rationale as applyFamily(): a size change reloads the SD font
// file, which frees and replaces the SdCardFont the render task may be reading.
void TextSettingsActivity::applySize(int listIndex) {
  RenderLock lock;

  currentSizeIndex_ = listIndex;
  SETTINGS.fontSizePt = sizes_[listIndex].settingIndex;
  SETTINGS.fontSize = reader_font_preference::legacyIndexFromPointSize(SETTINGS.fontSizePt);
  sdFontSystem.ensureLoaded(renderer);
  requestUpdate();
}

void TextSettingsActivity::applyDictionaryFamily(int listIndex) {
  if (listIndex < 0 || listIndex >= static_cast<int>(dictionaryFonts_.size())) return;
  currentDictionaryFamilyIndex_ = listIndex;
  SETTINGS.dictionaryFontFamily = dictionaryFonts_[listIndex].settingIndex;
  rebuildDictionarySizeOptions(reader_font_preference::pointSizeFromLegacyIndex(SETTINGS.dictionaryFontSize));
}

void TextSettingsActivity::applyDictionarySize(int listIndex) {
  if (listIndex < 0 || listIndex >= static_cast<int>(dictionarySizes_.size())) return;
  currentDictionarySizeIndex_ = listIndex;
  SETTINGS.dictionaryFontSize = dictionarySizes_[listIndex].settingIndex;
}

void TextSettingsActivity::confirmLayoutRow(int row) {
  switch (static_cast<LayoutRow>(row)) {
    case LayoutRow::ParaSpacing:
      SETTINGS.extraParagraphSpacing = !SETTINGS.extraParagraphSpacing;
      requestUpdate();
      break;
    case LayoutRow::ForceIndents:
      SETTINGS.forceParagraphIndents = !SETTINGS.forceParagraphIndents;
      requestUpdate();
      break;
    case LayoutRow::LineSpacing:
      startActivityForResult(
          std::make_unique<IntervalSelectionActivity>(
              renderer, mappedInput, "LineSpacingInterval", StrId::STR_LINE_SPACING, SETTINGS.lineSpacingPercent,
              CrossPointSettings::LINE_SPACING_MIN_PERCENT, CrossPointSettings::LINE_SPACING_MAX_PERCENT, 1, 10,
              StrId::STR_PERCENT_VALUE_FORMAT, false, true),
          [this](const ActivityResult& result) {
            if (!result.isCancelled) {
              SETTINGS.lineSpacingPercent = static_cast<uint8_t>(std::get<IntervalResult>(result.data).value);
            }
            requestUpdate();
          });
      requestUpdate();
      break;
    case LayoutRow::Alignment:
      optionPopup_.show(StrId::STR_ALIGNMENT, ALIGNMENT_IDS, static_cast<int>(std::size(ALIGNMENT_IDS)),
                        SETTINGS.paragraphAlignment,
                        [](int idx) { SETTINGS.paragraphAlignment = static_cast<uint8_t>(idx); });
      requestUpdate();
      break;
    case LayoutRow::WordSpacing: {
      std::vector<std::string> options;
      options.reserve(std::size(WORD_SPACING_IDS));
      for (const StrId id : WORD_SPACING_IDS) options.emplace_back(I18N.get(id));
      optionPopup_.show(StrId::STR_WORD_SPACING, options,
                        std::min<int>(SETTINGS.wordSpacing, static_cast<int>(options.size()) - 1),
                        [](const int index) {
                          SETTINGS.wordSpacing = static_cast<uint8_t>(index);
                          if (ReaderPersonalizationStore::isActive()) {
                            ReaderPersonalizationStore::saveCurrent();
                          } else {
                            ReaderPersonalizationStore::saveGlobalSettings();
                          }
                        });
      requestUpdate();
      break;
    }
    case LayoutRow::CharacterSpacing: {
      std::vector<std::string> options;
      options.reserve(std::size(CHARACTER_SPACING_IDS));
      for (const StrId id : CHARACTER_SPACING_IDS) options.emplace_back(I18N.get(id));
      optionPopup_.show(StrId::STR_CHARACTER_SPACING, options,
                        std::min<int>(SETTINGS.characterSpacing, static_cast<int>(options.size()) - 1),
                        [](const int index) {
                          SETTINGS.characterSpacing = static_cast<uint8_t>(index);
                          if (ReaderPersonalizationStore::isActive()) {
                            ReaderPersonalizationStore::saveCurrent();
                          } else {
                            ReaderPersonalizationStore::saveGlobalSettings();
                          }
                        });
      requestUpdate();
      break;
    }
    case LayoutRow::ScreenMargin: {
      std::vector<std::string> options;
      options.reserve((MARGIN_MAX - MARGIN_MIN) / MARGIN_STEP + 1);
      for (int m = MARGIN_MIN; m <= MARGIN_MAX; m += MARGIN_STEP) options.push_back(std::to_string(m));
      const int cur = (std::clamp<int>(SETTINGS.screenMargin, MARGIN_MIN, MARGIN_MAX) - MARGIN_MIN) / MARGIN_STEP;
      optionPopup_.show(StrId::STR_SCREEN_MARGIN, options, cur,
                        [](int idx) { SETTINGS.screenMargin = static_cast<uint8_t>(MARGIN_MIN + idx * MARGIN_STEP); });
      requestUpdate();
      break;
    }

    default:
      break;
  }
}

std::string TextSettingsActivity::layoutValueText(int row) const {
  switch (static_cast<LayoutRow>(row)) {
    case LayoutRow::LineSpacing: {
      return std::to_string(std::clamp<int>(SETTINGS.lineSpacingPercent,
                                             CrossPointSettings::LINE_SPACING_MIN_PERCENT,
                                             CrossPointSettings::LINE_SPACING_MAX_PERCENT)) + "%";
    }
    case LayoutRow::ParaSpacing:
      return SETTINGS.extraParagraphSpacing ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
    case LayoutRow::ForceIndents:
      return SETTINGS.forceParagraphIndents ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
    case LayoutRow::Alignment: {
      const uint8_t v = SETTINGS.paragraphAlignment;
      return v < std::size(ALIGNMENT_IDS) ? I18N.get(ALIGNMENT_IDS[v]) : I18N.get(StrId::STR_JUSTIFY);
    }
    case LayoutRow::ScreenMargin:
      return std::to_string(SETTINGS.screenMargin);
    case LayoutRow::WordSpacing:
      return I18N.get(WORD_SPACING_IDS[std::min<int>(SETTINGS.wordSpacing,
                                                    static_cast<int>(std::size(WORD_SPACING_IDS)) - 1)]);
    case LayoutRow::CharacterSpacing:
      return I18N.get(CHARACTER_SPACING_IDS[std::min<int>(SETTINGS.characterSpacing,
                                                          static_cast<int>(std::size(CHARACTER_SPACING_IDS)) - 1)]);

    default:
      return "";
  }
}

void TextSettingsActivity::confirmStyleRow(int row) {
  switch (static_cast<StyleRow>(row)) {
    case StyleRow::FocusReading:
      SETTINGS.focusReadingEnabled = !SETTINGS.focusReadingEnabled;
      break;
    case StyleRow::GuideDots:
      SETTINGS.guideDots = !SETTINGS.guideDots;
      break;
    case StyleRow::Hyphenation:
      SETTINGS.hyphenationEnabled = !SETTINGS.hyphenationEnabled;
      break;
    case StyleRow::EmbeddedStyle:
      SETTINGS.embeddedStyle = !SETTINGS.embeddedStyle;
      break;
    case StyleRow::AntiAliasing:
      SETTINGS.textAntiAliasing = !SETTINGS.textAntiAliasing;
      break;
    case StyleRow::HighlightColor:
      optionPopup_.show(StrId::STR_HIGHLIGHT_COLOR, HIGHLIGHT_COLOR_IDS, static_cast<int>(std::size(HIGHLIGHT_COLOR_IDS)),
                        std::min<int>(SETTINGS.highlightColor, static_cast<int>(std::size(HIGHLIGHT_COLOR_IDS)) - 1),
                        [](const int index) { SETTINGS.highlightColor = static_cast<uint8_t>(index); });
      break;
    case StyleRow::TextDarkness:
      optionPopup_.show(StrId::STR_TEXT_DARKNESS, TEXT_DARKNESS_IDS, static_cast<int>(std::size(TEXT_DARKNESS_IDS)),
                        std::min<int>(SETTINGS.textDarkness, static_cast<int>(std::size(TEXT_DARKNESS_IDS)) - 1),
                        [](const int index) {
                          SETTINGS.textDarkness = static_cast<uint8_t>(index);
                          if (ReaderPersonalizationStore::isActive()) {
                            ReaderPersonalizationStore::saveCurrent();
                          } else {
                            ReaderPersonalizationStore::saveGlobalSettings();
                          }
                        });
      break;

    default:
      return;
  }
  requestUpdate();
}

std::string TextSettingsActivity::styleValueText(int row) const {
  switch (static_cast<StyleRow>(row)) {
    case StyleRow::FocusReading:
      return SETTINGS.focusReadingEnabled ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
    case StyleRow::GuideDots:
      return SETTINGS.guideDots ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
    case StyleRow::Hyphenation:
      return SETTINGS.hyphenationEnabled ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
    case StyleRow::EmbeddedStyle:
      return SETTINGS.embeddedStyle ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
    case StyleRow::AntiAliasing:
      return SETTINGS.textAntiAliasing ? tr(STR_STATE_ON) : tr(STR_STATE_OFF);
    case StyleRow::TextDarkness:
      return I18N.get(TEXT_DARKNESS_IDS[std::min<int>(SETTINGS.textDarkness,
                                                     static_cast<int>(std::size(TEXT_DARKNESS_IDS)) - 1)]);
    case StyleRow::HighlightColor:
      return I18N.get(HIGHLIGHT_COLOR_IDS[std::min<int>(SETTINGS.highlightColor,
                                                       static_cast<int>(std::size(HIGHLIGHT_COLOR_IDS)) - 1)]);

    default:
      return "";
  }
}

void TextSettingsActivity::activateControlRow(const int row) {
  const auto show = [this](StrId title, const StrId* ids, const size_t count, const uint8_t current,
                           const std::function<void(uint8_t)>& setter) {
    std::vector<std::string> options;
    options.reserve(count);
    for (size_t i = 0; i < count; ++i) options.emplace_back(I18N.get(ids[i]));
    optionPopup_.show(title, options, std::min<int>(current, static_cast<int>(count) - 1),
                      [setter](const int index) {
                        setter(static_cast<uint8_t>(index));
                        ReaderPersonalizationStore::saveGlobalSettings();
                      });
  };

  switch (static_cast<ControlRow>(row)) {
    case ControlRow::FrontLongPress:
      show(StrId::STR_LONG_PRESS_BEHAVIOR, FRONT_LONG_PRESS_OPTIONS, std::size(FRONT_LONG_PRESS_OPTIONS),
           SETTINGS.longPressButtonBehavior, [](const uint8_t value) { SETTINGS.longPressButtonBehavior = value; });
      break;
    case ControlRow::SideLongPress:
      show(StrId::STR_SIDE_LONG_PRESS_ACTION, SIDE_LONG_PRESS_OPTIONS, std::size(SIDE_LONG_PRESS_OPTIONS),
           SETTINGS.sideLongPressAction, [](const uint8_t value) { SETTINGS.sideLongPressAction = value; });
      break;
    case ControlRow::MenuLongPress:
      show(StrId::STR_LONG_PRESS_MENU, MENU_LONG_PRESS_OPTIONS, std::size(MENU_LONG_PRESS_OPTIONS),
           SETTINGS.longPressMenuFunction, [](const uint8_t value) { SETTINGS.longPressMenuFunction = value; });
      break;
    case ControlRow::PowerLongPress:
      show(StrId::STR_LONG_PWR_BTN, POWER_LONG_PRESS_OPTIONS, std::size(POWER_LONG_PRESS_OPTIONS), SETTINGS.longPwrBtn,
           [](const uint8_t value) { SETTINGS.longPwrBtn = value; });
      break;
    default:
      return;
  }
  requestUpdate();
}

std::string TextSettingsActivity::controlValueText(const int row) const {
  const auto value = [row]() -> uint8_t {
    switch (static_cast<ControlRow>(row)) {
      case ControlRow::FrontLongPress:
        return SETTINGS.longPressButtonBehavior;
      case ControlRow::SideLongPress:
        return SETTINGS.sideLongPressAction;
      case ControlRow::MenuLongPress:
        return SETTINGS.longPressMenuFunction;
      case ControlRow::PowerLongPress:
        return SETTINGS.longPwrBtn;
      default:
        return 0;
    }
  }();
  const StrId* options = nullptr;
  size_t count = 0;
  switch (static_cast<ControlRow>(row)) {
    case ControlRow::FrontLongPress:
      options = FRONT_LONG_PRESS_OPTIONS;
      count = std::size(FRONT_LONG_PRESS_OPTIONS);
      break;
    case ControlRow::SideLongPress:
      options = SIDE_LONG_PRESS_OPTIONS;
      count = std::size(SIDE_LONG_PRESS_OPTIONS);
      break;
    case ControlRow::MenuLongPress:
      options = MENU_LONG_PRESS_OPTIONS;
      count = std::size(MENU_LONG_PRESS_OPTIONS);
      break;
    case ControlRow::PowerLongPress:
      options = POWER_LONG_PRESS_OPTIONS;
      count = std::size(POWER_LONG_PRESS_OPTIONS);
      break;
    default:
      return {};
  }
  return value < count ? I18N.get(options[value]) : I18N.get(options[0]);
}

// Only Focus Reading shows in the preview (bold prefixes); the other Style rows
// have no distinct preview.
bool TextSettingsActivity::focusedRowHasNoPreview() const {
  if (selectedIndex() == 0) return false;
  if (tab_ == Tab::Dictionary) return true;
  if (tab_ == Tab::Controls) return true;
  if (tab_ != Tab::Style) return false;
  const StyleRow row = static_cast<StyleRow>(selectedIndex() - 1);
  return row == StyleRow::GuideDots || row == StyleRow::Hyphenation || row == StyleRow::EmbeddedStyle ||
         row == StyleRow::AntiAliasing || row == StyleRow::HighlightColor;
}

void TextSettingsActivity::switchTab(int direction) {
  const bool onTabBar = selectedIndex() == 0;
  constexpr int tabCount = static_cast<int>(Tab::Count);
  tab_ = static_cast<Tab>((static_cast<int>(tab_) + direction + tabCount) % tabCount);
  if (onTabBar) selectedIndex() = 0;
  requestUpdate();
}

int TextSettingsActivity::currentListSize() const {
  switch (tab_) {
    case Tab::Family:
      return static_cast<int>(fonts_.size());
    case Tab::Size:
      return static_cast<int>(sizes_.size());
    case Tab::Layout:
      return static_cast<int>(LayoutRow::Count);
    case Tab::Style:
      return static_cast<int>(StyleRow::Count);
    case Tab::Dictionary:
      return 2;
    case Tab::Controls:
      return static_cast<int>(ControlRow::Count);

    default:
      return 0;
  }
}

int& TextSettingsActivity::selectedIndex() { return selectedIndex_[static_cast<int>(tab_)]; }
int TextSettingsActivity::selectedIndex() const { return selectedIndex_[static_cast<int>(tab_)]; }

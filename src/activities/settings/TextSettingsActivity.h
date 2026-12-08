#pragma once

#include <SdCardFontRegistry.h>

#include <cstdint>
#include <atomic>
#include <string>
#include <vector>

#include "TextSettingsPreview.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/themes/BaseTheme.h"
#include "util/ButtonNavigator.h"

// Reader text settings with a shared live preview pane: tab bar
// (Font | Size | Layout | Style) is position 0 of the Up/Down nav ring, same
// idiom as SettingsActivity. Family/Size rows apply on Confirm; Layout/Style
// rows toggle or open an OptionPopup picker. (Tab::Family/Style are the enum
// names for the Font/Style tabs.)
class TextSettingsActivity final : public Activity {
 public:
  enum class Tab : uint8_t { Family, Size, Layout, Style, Dictionary, Controls, Count };

  TextSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const SdCardFontRegistry* registry,
                       Tab initialTab = Tab::Family);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;
  bool bluetoothResourceSensitive() const override;
  bool bluetoothRenderSafe() const override;

 private:
  // Row indices per tab. enum class (not plain enum) so a LayoutRow can't be
  // silently confused with a StyleRow of equal value.
  enum class LayoutRow { LineSpacing, ParaSpacing, ForceIndents, Alignment, ScreenMargin, WordSpacing, CharacterSpacing, Count };
  enum class StyleRow { FocusReading, GuideDots, Hyphenation, EmbeddedStyle, AntiAliasing, TextDarkness, HighlightColor,
                        Count };
  enum class ControlRow { FrontLongPress, SideLongPress, MenuLongPress, PowerLongPress, Count };
  enum class PendingFontOperation : uint8_t { None, Family, Size };

  void applyFamily(int listIndex);
  void rebuildReaderSizeOptions(uint8_t preferredPointSize);
  void rebuildDictionarySizeOptions(uint8_t preferredPointSize);
  void applySize(int listIndex);
  void applyDictionaryFamily(int listIndex);
  void applyDictionarySize(int listIndex);
  void confirmLayoutRow(int row);
  void confirmStyleRow(int row);
  void activateControlRow(int row);
  // Applies the row at the given list index for the active tab (Confirm and tap share this).
  void activateRow(int row);

  // Handles tab/list/swipe touch input; returns true if an event was consumed (caller returns).
  bool handleTouch();

  // Vertical layout of the preview/tab-bar/list panes.
  // Shared by render() (to draw) and loop() (to hit-test touch) to avoid drift
  struct PaneGeometry {
    int previewTop;
    int tabTop;
    int listTop;
    int listHeight;
  };
  PaneGeometry paneGeometry() const;
  std::string layoutValueText(int row) const;
  std::string styleValueText(int row) const;
  std::string controlValueText(int row) const;
  // True when the focused list row is a setting the preview cannot reflect.
  bool focusedRowHasNoPreview() const;
  void switchTab(int direction = 1);
  int currentListSize() const;
  // Navigation ring position for the active tab: 0 = tab bar, 1..N = list item N-1.
  int& selectedIndex();
  int selectedIndex() const;

  struct FontEntry {
    std::string name;
    bool isBuiltin;
    uint8_t settingIndex;
  };

  struct SizeEntry {
    std::string name;
    uint8_t settingIndex;
  };

  const SdCardFontRegistry* registry_;
  ButtonNavigator buttonNavigator_;
  OptionPopup optionPopup_;
  std::vector<FontEntry> fonts_;
  std::vector<SizeEntry> sizes_;
  std::vector<FontEntry> dictionaryFonts_;
  std::vector<SizeEntry> dictionarySizes_;
  textsettings::PreviewLayout previewLayout_;  // cached preview line layout; relaid only on setting/geometry change

  Tab tab_;
  int selectedIndex_[static_cast<int>(Tab::Count)] =
      {};  // per-Tab nav position (0 = tab bar, 1..N = row); set in onEnter
  int currentFamilyIndex_ = 0;
  int currentSizeIndex_ = 0;
  int currentDictionaryFamilyIndex_ = 0;
  int currentDictionarySizeIndex_ = 0;
  PendingFontOperation pendingFontOperation_ = PendingFontOperation::None;
  int pendingFontIndex_ = -1;
  std::atomic<bool> fontRenderPending_{false};
  bool fontOperationChanged_ = false;

  ThemeMetrics metrics_ = {};
  int afterHeader = 0;
  int bottomReserved = 0;
  int usableHeight = 0;
  int previewHeight = 0;
};

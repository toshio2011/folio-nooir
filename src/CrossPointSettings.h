#pragma once
#include <ArduinoJson.h>
#include <Epub/ReaderRenderSpec.h>
#include <PersistableStore.h>

#include <cstdint>

#include "util/QuickActions.h"
#include "util/BleKeyMapping.h"
#include "util/StatusBarLayoutModel.h"
#include "util/SleepComposer.h"
#include "util/SleepScreenMode.h"

class CrossPointSettings : public PersistableStore<CrossPointSettings> {
 private:
  // Private constructor for singleton
  CrossPointSettings() = default;

  // Set only when boot could not load any existing settings candidate.  It is
  // deliberately not serialized: a failed load must not turn built-in
  // defaults into a new settings file by accident.
  bool settingsRecoveryRequired = false;
  bool settingsRecoveryNoticePending = false;
  bool settingsRecoveryNoticeFailed = false;

  friend class PersistableStore<CrossPointSettings>;

 public:
  enum SLEEP_SCREEN_MODE {
    DARK = SleepScreenModeValue::DARK,
    LIGHT = SleepScreenModeValue::LIGHT,
    CUSTOM = SleepScreenModeValue::CUSTOM,
    COVER = SleepScreenModeValue::COVER,
    // Legacy persisted value; hidden from the sleep-mode selector.
    COVER_CUSTOM = SleepScreenModeValue::COVER_CUSTOM,
    BLANK = SleepScreenModeValue::BLANK,
    QUICK_RESUME = SleepScreenModeValue::QUICK_RESUME,
    // Keep new sleep modes at the end: these values are persisted in settings.
    OVERLAY = SleepScreenModeValue::OVERLAY,
    // Recent/current book cover with a transparent page overlay above it.
    COVER_OVERLAY = SleepScreenModeValue::COVER_OVERLAY,
    READING_STATS_SLEEP = SleepScreenModeValue::READING_STATS_SLEEP,
    MINIMAL_STATS = SleepScreenModeValue::MINIMAL_STATS,
    CLIPPING_COVER = SleepScreenModeValue::CLIPPING_COVER,
    TODO_LIST = SleepScreenModeValue::TODO_LIST,
    // RC2 additions. Keep the RC1 values above stable for persisted settings.
    READING_CALENDAR_SLEEP = SleepScreenModeValue::READING_CALENDAR_SLEEP,
    READING_SUMMARY_SLEEP = SleepScreenModeValue::READING_SUMMARY_SLEEP,
    // Appended modes preserve all existing persisted sleep mode values.
    COVER_PROGRESS = SleepScreenModeValue::COVER_PROGRESS,
    RANDOM = SleepScreenModeValue::RANDOM,
    FLEXIBLE_COMPOSITE = SleepScreenModeValue::FLEXIBLE_COMPOSITE,
    SLEEP_SCREEN_MODE_COUNT
  };
  enum RANDOM_SLEEP_ORDER { RANDOM_SLEEP_ORDER_RANDOM = 0, RANDOM_SLEEP_ORDER_SHUFFLE = 1, RANDOM_SLEEP_ORDER_COUNT };
  enum TODO_SLEEP_MODE {
    TODO_UNCHECKED = 0,
    TODO_COMPLETED = 1,
    TODO_RANDOM = 2,
    TODO_ALL = 3,
    TODO_SLEEP_MODE_COUNT
  };
  enum SLEEP_SCREEN_COVER_MODE { FIT = 0, CROP = 1, SLEEP_SCREEN_COVER_MODE_COUNT };
  enum SLEEP_SCREEN_COVER_FILTER {
    NO_FILTER = 0,
    BLACK_AND_WHITE = 1,
    INVERTED_BLACK_AND_WHITE = 2,
    SLEEP_SCREEN_COVER_FILTER_COUNT
  };

  enum XTC_READING_DIRECTION : uint8_t {
    XTC_LEFT_TO_RIGHT = 0,
    XTC_RIGHT_TO_LEFT = 1,
    XTC_READING_DIRECTION_COUNT = 2
  };
  enum XTC_PAGE_FIT_MODE : uint8_t {
    XTC_FIT_CONTAIN = 0,
    XTC_CROP_FILL = 1,
    XTC_PAGE_FIT_MODE_COUNT = 2
  };

  static constexpr uint8_t normalizeXtcReadingDirection(const int value) {
    return value >= 0 && value < XTC_READING_DIRECTION_COUNT ? static_cast<uint8_t>(value) : XTC_LEFT_TO_RIGHT;
  }
  static constexpr uint8_t normalizeXtcPageFitMode(const int value) {
    return value >= 0 && value < XTC_PAGE_FIT_MODE_COUNT ? static_cast<uint8_t>(value) : XTC_FIT_CONTAIN;
  }
  static constexpr uint8_t missingXtcReadingDirection(const bool preserveCurrent, const uint8_t current) {
    return preserveCurrent ? normalizeXtcReadingDirection(current) : XTC_LEFT_TO_RIGHT;
  }
  static constexpr uint8_t missingXtcPageFitMode(const bool preserveCurrent, const uint8_t current) {
    return preserveCurrent ? normalizeXtcPageFitMode(current) : XTC_FIT_CONTAIN;
  }

  enum STATUS_BAR_PROGRESS_BAR {
    BOOK_PROGRESS = 0,
    CHAPTER_PROGRESS = 1,
    HIDE_PROGRESS = 2,
    STATUS_BAR_PROGRESS_BAR_COUNT
  };
  enum STATUS_BAR_PROGRESS_BAR_THICKNESS {
    PROGRESS_BAR_THIN = 0,
    PROGRESS_BAR_NORMAL = 1,
    PROGRESS_BAR_THICK = 2,
    STATUS_BAR_PROGRESS_BAR_THICKNESS_COUNT
  };
  enum STATUS_BAR_PERCENTAGE_FORMAT {
    PERCENTAGE_WHOLE = 0,
    PERCENTAGE_ONE_DECIMAL = 1,
    PERCENTAGE_TWO_DECIMALS = 2,
    STATUS_BAR_PERCENTAGE_FORMAT_COUNT
  };
  enum STATUS_BAR_TITLE { BOOK_TITLE = 0, CHAPTER_TITLE = 1, HIDE_TITLE = 2, STATUS_BAR_TITLE_COUNT };
  enum XTC_STATUS_BAR_MODE {
    XTC_STATUS_BAR_HIDE = 0,
    XTC_STATUS_BAR_BOTTOM = 1,
    XTC_STATUS_BAR_TOP = 2,
    XTC_STATUS_BAR_BOTH = 3,
    XTC_STATUS_BAR_MODE_COUNT
  };

  enum STATUS_BAR_CLOCK_MODE { STATUS_BAR_CLOCK_HIDE = 0, STATUS_BAR_CLOCK_RIGHT = 1, STATUS_BAR_CLOCK_LEFT = 2 };

  enum ORIENTATION {
    PORTRAIT = 0,       // 480x800 logical coordinates (current default)
    LANDSCAPE_CW = 1,   // 800x480 logical coordinates, rotated 180° (swap top/bottom)
    INVERTED = 2,       // 480x800 logical coordinates, inverted
    LANDSCAPE_CCW = 3,  // 800x480 logical coordinates, native panel orientation
    ORIENTATION_COUNT
  };

  // Front button layout options (legacy)
  // Default: Back, Confirm, Left, Right
  // Swapped: Left, Right, Back, Confirm
  enum FRONT_BUTTON_LAYOUT {
    BACK_CONFIRM_LEFT_RIGHT = 0,
    LEFT_RIGHT_BACK_CONFIRM = 1,
    LEFT_BACK_CONFIRM_RIGHT = 2,
    BACK_CONFIRM_RIGHT_LEFT = 3,
    FRONT_BUTTON_LAYOUT_COUNT
  };

  // Front button hardware identifiers (for remapping)
  enum FRONT_BUTTON_HARDWARE {
    FRONT_HW_BACK = 0,
    FRONT_HW_CONFIRM = 1,
    FRONT_HW_LEFT = 2,
    FRONT_HW_RIGHT = 3,
    FRONT_BUTTON_HARDWARE_COUNT
  };

  // Side button layout options
  // Default: Up = Previous, Down = Next
  enum SIDE_BUTTON_LAYOUT { PREV_NEXT = 0, NEXT_PREV = 1, SIDE_BUTTONS_DISABLED = 2, SIDE_BUTTON_LAYOUT_COUNT };

  // Font family options (built-in fonts only; SD card fonts use sdFontFamilyName).
  // NOTOSANS remains a legacy persisted value and resolves to same-size Serif
  // after the embedded Noto Sans 12-18 resources are removed.
  enum FONT_FAMILY { NOTOSERIF = 0, NOTOSANS = 1, FONT_FAMILY_COUNT };
  static constexpr uint8_t LEGACY_OPENDYSLEXIC = 2;
  static constexpr uint8_t BUILTIN_FONT_COUNT = FONT_FAMILY_COUNT;
  static constexpr uint8_t VISIBLE_BUILTIN_FONT_COUNT = 1;
  // Font size options
  enum FONT_SIZE { SMALL = 0, MEDIUM = 1, LARGE = 2, EXTRA_LARGE = 3, FONT_SIZE_COUNT };
  // Dictionary typography: the family can follow the reader (including an SD
  // font), while the dictionary point size remains independently selectable.
  enum DICTIONARY_FONT_FAMILY {
    DICT_USE_READER = 0,
    DICT_NOTOSERIF = 1,
    DICT_NOTOSANS = 2,
    DICT_FONT_FAMILY_COUNT
  };
  enum LINE_COMPRESSION { TIGHT = 0, NORMAL = 1, WIDE = 2, LINE_COMPRESSION_COUNT };
  // Saved clipping highlight background in light reader mode. Dark mode keeps
  // its existing white highlight automatically for reliable contrast.
  enum HIGHLIGHT_COLOR {
    HIGHLIGHT_BLACK = 0,
    HIGHLIGHT_DARK_GRAY = 1,
    HIGHLIGHT_LIGHT_GRAY = 2,
    HIGHLIGHT_WHITE = 3,
    HIGHLIGHT_COLOR_COUNT
  };
  enum PARAGRAPH_ALIGNMENT {
    JUSTIFIED = 0,
    LEFT_ALIGN = 1,
    CENTER_ALIGN = 2,
    RIGHT_ALIGN = 3,
    BOOK_STYLE = 4,
    PARAGRAPH_ALIGNMENT_COUNT
  };

  // Auto-sleep timeout options (in minutes)
  enum SLEEP_TIMEOUT {
    SLEEP_1_MIN = 0,
    SLEEP_5_MIN = 1,
    SLEEP_10_MIN = 2,
    SLEEP_15_MIN = 3,
    SLEEP_30_MIN = 4,
    SLEEP_TIMEOUT_COUNT
  };

  // E-ink refresh frequency (pages between full refreshes)
  enum REFRESH_FREQUENCY {
    REFRESH_1 = 0,
    REFRESH_5 = 1,
    REFRESH_10 = 2,
    REFRESH_15 = 3,
    REFRESH_30 = 4,
    REFRESH_FREQUENCY_COUNT
  };

  // Short power button press actions
  // Keep new actions appended: these values are persisted in settings.json.
  enum SHORT_PWRBTN {
    IGNORE = 0,
    SLEEP = 1,
    PAGE_TURN = 2,
    FORCE_REFRESH = 3,
    FOOTNOTES = 4,
    BOOKMARK = 5,
    DARK_MODE = 6,
    TOGGLE_BLUETOOTH = 7,
    SHORT_PWRBTN_COUNT
  };

  // Long-press Confirm action while reading an EPUB. The setting cycles through these values.
  // Persisted in settings.json by index: any new function (e.g. dictionary, bookmark) MUST use a
  // value >= 2 and be appended at the END of the enumValues array in SettingsList.h, otherwise the
  // stored indices shift and existing saves are silently misinterpreted.
  enum LONG_PRESS_MENU_FUNCTION {
    LP_MENU_KOSYNC = 0,
    LP_MENU_DISABLED = 1,
    LP_MENU_BOOKMARK = 2,
    LP_MENU_DICTIONARY = 3,
    LP_MENU_DARK_MODE = 4,
    LP_MENU_READER_OPTIONS = 5,
    LP_MENU_SLEEP = 6,
    LP_MENU_READING_STATS = 7,
    LP_MENU_SCREENSHOT = 8,
    LP_MENU_TOGGLE_BLUETOOTH = 9,
    LONG_PRESS_MENU_FUNCTION_COUNT
  };

  // Long-press power actions. Keep values append-only for settings.json compatibility.
  enum LONG_PWRBTN {
    LP_PWR_SLEEP = 0,
    LP_PWR_READER_OPTIONS = 1,
    LP_PWR_READING_STATS = 2,
    LP_PWR_SCREENSHOT = 3,
    LP_PWR_IGNORE = 4,
    LP_PWR_BOOKMARK = 5,
    LP_PWR_DICTIONARY = 6,
    LP_PWR_DARK_MODE = 7,
    LP_PWR_KOSYNC = 8,
    LP_PWR_TOGGLE_BLUETOOTH = 9,
    LONG_PWRBTN_COUNT
  };

  // Hide battery percentage
  enum HIDE_BATTERY_PERCENTAGE { HIDE_NEVER = 0, HIDE_READER = 1, HIDE_ALWAYS = 2, HIDE_BATTERY_PERCENTAGE_COUNT };

  // Page turn button long press behavior
  enum LONG_PRESS_BUTTON_BEHAVIOR {
    OFF = 0,
    CHAPTER_SKIP = 1,
    ORIENTATION_CHANGE = 2,
    CHANGE_FONT_SIZE = 3,
    LONG_PRESS_BUTTON_BEHAVIOR_COUNT
  };

  // Side-button-specific long-press action. The legacy longPressButtonBehavior
  // remains available for compatibility and for front-button holds.
  enum SIDE_LONG_PRESS_ACTION {
    SIDE_LONG_OFF = 0,
    SIDE_LONG_CHAPTER_SKIP = 1,
    SIDE_LONG_FONT_SIZE = 2,
    SIDE_LONG_ORIENTATION = 3,
    SIDE_LONG_TOGGLE_BLUETOOTH = 4,
    SIDE_LONG_PRESS_ACTION_COUNT
  };

  // UI Theme
  enum UI_THEME {
    CLASSIC = 0,
    LYRA = 1,
    LYRA_3_COVERS = 2,
    ROUNDEDRAFF = 3,
    FOLIO_NOOIR = 4,
    // Folio Nooir Lite retains its current persisted ID 5. Older standalone
    // Carousel files using 5 migrate to the appended Carousel ID below.
    FOLIO_NOOIR_LITE = 5,
    // Append the distinct historical Carousel experience without renumbering
    // any persisted 1.6.8 theme IDs.
    CAROUSEL = 6
  };
  static_assert(FOLIO_NOOIR_LITE == 5 && CAROUSEL == 6,
                "Folio Nooir Lite and standalone Carousel must keep stable, distinct IDs");

  // Folio Nooir Recent/Finished presentation. Keep Grid as value 0 so older
  // settings files that do not contain either key naturally retain the
  // established 4x2 default.
  enum FOLIO_BOOK_LAYOUT {
    FOLIO_LAYOUT_GRID = 0,
    FOLIO_LAYOUT_THREE_COVERS = 1,
    FOLIO_LAYOUT_THREE_COVER_CAROUSEL = 2,
    FOLIO_LAYOUT_FIVE_COVER_CAROUSEL = 3,
    FOLIO_LAYOUT_SPINE = 4,
    FOLIO_LAYOUT_TWO_ROW_SPINE = 5,
    FOLIO_BOOK_LAYOUT_COUNT
  };

  // Independent Carousel theme presentation. This is deliberately separate
  // from Folio Nooir's Recent/Finished layout preferences.
  enum CAROUSEL_LAYOUT {
    CAROUSEL_LAYOUT_THREE_COVER = 0,
    CAROUSEL_LAYOUT_FIVE_COVER = 1,
    CAROUSEL_LAYOUT_COUNT
  };

  // Folio Nooir Lite keeps its own Recent/Finished layout choices so changing
  // the Lite shelf never changes the main Folio Nooir presentation.
  enum FOLIO_LITE_BOOK_LAYOUT {
    FOLIO_LITE_LAYOUT_THREE_COVER_CAROUSEL = 0,
    FOLIO_LITE_LAYOUT_FIVE_COVER_CAROUSEL = 1,
    FOLIO_LITE_LAYOUT_SPINE = 2,
    // Value 3 replaces the removed Lite Grid choice with Two-row Spine.
    FOLIO_LITE_LAYOUT_TWO_ROW_SPINE = 3,
    FOLIO_LITE_LAYOUT_THREE_ROW_SPINE = 4,
    FOLIO_LITE_BOOK_LAYOUT_COUNT
  };

  enum COVER_PROGRESS_STYLE {
    COVER_PROGRESS_NONE = 0,
    COVER_PROGRESS_PERCENTAGE = 1,
    COVER_PROGRESS_BOOKMARK = 2,
    COVER_PROGRESS_LIBRARY_LABEL = 3,
    COVER_PROGRESS_READING_STRIP = 4,
    COVER_PROGRESS_CORNER_BADGE = 5,
    COVER_PROGRESS_STYLE_COUNT
  };

  enum SPINE_DECORATION_STYLE {
    SPINE_DECORATION_BALANCED = 0,
    SPINE_DECORATION_SUBTLE = 1,
    SPINE_DECORATION_EXPRESSIVE = 2,
    SPINE_DECORATION_BOOKISH = 3,
    SPINE_DECORATION_REALISTIC = 4,
    SPINE_DECORATION_STYLE_COUNT
  };
  enum SPINE_FINISH_STYLE : uint8_t {
    SPINE_FINISH_WHITE = 0,
    SPINE_FINISH_SHADED = 1,
    SPINE_FINISH_COVER_ART = 2,
    SPINE_FINISH_MIXED = 3,
    SPINE_FINISH_STYLE_COUNT
  };

  enum SPINE_APPEARANCE_MODE {
    SPINE_APPEARANCE_ALL_SPINES = 0,
    SPINE_APPEARANCE_SPINES_AND_COVERS = 1,
    SPINE_APPEARANCE_COVERS_ONLY = 2,
    SPINE_APPEARANCE_MODE_COUNT
  };

  // Image rendering in EPUB reader
  enum IMAGE_RENDERING { IMAGES_DISPLAY = 0, IMAGES_PLACEHOLDER = 1, IMAGES_SUPPRESS = 2, IMAGE_RENDERING_COUNT };

  enum TILT_PAGE_TURN { TILT_OFF = 0, TILT_NORMAL = 1, TILT_NVERTED = 2, TILT_PAGE_TURN_COUNT };

  enum TOUCH_READER_CONTROLS { TOUCH_READER_OFF = 0, TOUCH_READER_ON = 1, TOUCH_READER_CONTROLS_COUNT };

  // Reader page-number display. Current Pages is the existing rendered chapter
  // count. Stable Pages is an opt-in, font-independent text estimate cached per
  // EPUB in stable_pages.bin.
  enum PAGE_NUMBER_MODE { CURRENT_PAGES = 0, STABLE_PAGES = 1, PAGE_NUMBER_MODE_COUNT };

  enum QUICK_RESUME_SLEEP_SCREEN {
    QUICK_RESUME_NEVER = 0,
    QUICK_RESUME_AFTER_TIMEOUT = 1,
    QUICK_RESUME_SLEEP_SCREEN_COUNT
  };

  // Sleep screen settings
  uint8_t sleepScreen = DARK;
  // Three small, persisted selections are resolved only when entering sleep.
  uint8_t sleepBackgroundElement = static_cast<uint8_t>(SleepComposerElement::CurrentBookCover);
  uint8_t sleepOverlayAElement = static_cast<uint8_t>(SleepComposerElement::ReadingCalendar);
  uint8_t sleepOverlayBElement = static_cast<uint8_t>(SleepComposerElement::ClockDate);
  // New installs start with a small two-mode shuffle. Legacy settings files
  // without these keys are migrated to the complete pre-pool Random behavior.
  uint16_t randomSleepModeMask = RandomSleepPool::kNewInstallDefaultMask;
  uint8_t randomSleepOrder = RANDOM_SLEEP_ORDER_SHUFFLE;
  // Sleep screen cover mode settings
  uint8_t sleepScreenCoverMode = FIT;
  // Sleep screen cover filter
  uint8_t sleepScreenCoverFilter = NO_FILTER;
  // New installations show the complete list so checked tasks remain visible.
  // Existing saved values remain untouched and can still select Unchecked,
  // Completed, or Random explicitly.
  uint8_t todoSleepMode = TODO_ALL;
  // Status bar settings
  uint8_t statusBarChapterPageCount = 1;
  uint8_t statusBarBookProgressPercentage = 1;
  // 0 preserves the established whole-percent display; 1/2 add decimal precision.
  uint8_t statusBarPercentageFormat = PERCENTAGE_WHOLE;
  uint8_t statusBarProgressBar = HIDE_PROGRESS;
  uint8_t statusBarProgressBarThickness = PROGRESS_BAR_NORMAL;
  uint8_t statusBarTitle = CHAPTER_TITLE;
  uint8_t statusBarBattery = 1;
  // Text and raster readers can independently reserve the existing compact
  // status lane at either edge. Defaults preserve the established bottom bar.
  uint8_t readerStatusBarTop = 0;
  uint8_t readerStatusBarBottom = 1;
  // Per-edge content overrides: 0=hide, 1=show, 2=inherit shared status-bar defaults.
  uint8_t topStatusBarPageCount = 2;
  uint8_t topStatusBarProgressPercent = 2;
  uint8_t topStatusBarProgressBar = 2;
  uint8_t topStatusBarTitle = 2;
  uint8_t topStatusBarBattery = 2;
  uint8_t topStatusBarClock = 2;
  uint8_t bottomStatusBarPageCount = 2;
  uint8_t bottomStatusBarProgressPercent = 2;
  uint8_t bottomStatusBarProgressBar = 2;
  uint8_t bottomStatusBarTitle = 2;
  uint8_t bottomStatusBarBattery = 2;
  uint8_t bottomStatusBarClock = 2;
  // Optional shared top/bottom left/center/right field assignment. The packed
  // model is independent of device-specific input and display adapters.
  uint8_t statusBarLayoutEnabled = 0;
  uint8_t statusBarLayoutConfigured = 0;
  uint32_t statusBarLayoutSlots[status_bar_layout_model::kSlotCount]{};
  uint8_t xtcStatusBarMode = XTC_STATUS_BAR_HIDE;
  // Manga reader preferences are stored separately from generic UI options
  // so old settings files keep the left-to-right, fit-to-screen defaults.
  uint8_t xtcReadingDirection = XTC_LEFT_TO_RIGHT;
  uint8_t xtcPageFitMode = XTC_FIT_CONTAIN;
  static constexpr uint8_t CBZ_VIEW_MODE_COUNT = 4;  // Persistent modes exclude the diagnostic Source 1:1 view.
  uint8_t cbzViewMode = 0;
  uint8_t cbzZoomLevel = 0;
  uint8_t cbzReadingDirection = 0;
  // Clock display in status bar (X3 only, requires DS3231 RTC)
  uint8_t statusBarClock = STATUS_BAR_CLOCK_HIDE;
  // Clock UTC offset in quarter-hour steps, biased by 48 so it fits in uint8_t.
  // Value 48 = UTC+0, 0 = UTC-12:00, 104 = UTC+14:00.
  // Quarter-hour granularity supports oddball zones like Nepal (+5:45) and Chatham (+12:45).
  uint8_t clockUtcOffsetQ = 48;
  // Clock display format: 0 = 24-hour, 1 = 12-hour
  uint8_t clockFormat = 0;
  // Set once an NTP sync succeeds. Used to skip re-syncing on every WiFi connect.
  // Resetting to 0 (e.g. via the web UI) forces a re-sync on next WiFi connect.
  uint8_t clockHasBeenSynced = 0;
  // Automatic one-shot NTP sync when Wi-Fi is connected. The RTC itself keeps
  // running while this is disabled, so turning this off avoids Wi-Fi work
  // without breaking reading dates/statistics.
  uint8_t clockSyncEnabled = 1;
  // Automatic once-per-day weather refresh when Wi-Fi is connected. Manual
  // Sync Clock & Weather remains available even when this automatic toggle is off.
  uint8_t weatherSyncEnabled = 1;
  // When waking from a normal or quick-resume sleep screen, choose whether to
  // reopen the last reader or show the bookshelf.
  uint8_t resumeReaderOnWake = 1;
  // Text rendering settings
  uint8_t extraParagraphSpacing = 1;
  uint8_t textAntiAliasing = 1;
  // 0=normal, 1=dark edges, 2=darker edges. Scoped to Reader text rendering.
  uint8_t textDarkness = 0;
  // Stored as -4..+4 slider index, with 4 meaning natural word spacing.
  uint8_t wordSpacing = 4;
  // 0..10 maps to -2.5..+2.5 px in half-pixel steps; 5 is Normal.
  uint8_t characterSpacing = 5;
  // Short power button click behaviour
  uint8_t shortPwrBtn = IGNORE;
  // EPUB reading orientation settings
  // 0 = portrait (default), 1 = landscape clockwise, 2 = inverted, 3 = landscape counter-clockwise
  uint8_t orientation = PORTRAIT;
  // Button layouts (front layout retained for migration only)
  uint8_t frontButtonLayout = BACK_CONFIRM_LEFT_RIGHT;
  uint8_t sideButtonLayout = PREV_NEXT;
  uint8_t frontButtonFollowOrientation = 0;
  // Front button remap (logical -> hardware)
  // Used by MappedInputManager to translate logical buttons into physical front buttons.
  uint8_t frontButtonBack = FRONT_HW_BACK;
  uint8_t frontButtonConfirm = FRONT_HW_CONFIRM;
  uint8_t frontButtonLeft = FRONT_HW_LEFT;
  uint8_t frontButtonRight = FRONT_HW_RIGHT;
  // Optional reader-only front-button mapping. Home/settings keep the global
  // mapping above; reader activities select these values while open.
  uint8_t readerFrontButtonBack = FRONT_HW_BACK;
  uint8_t readerFrontButtonConfirm = FRONT_HW_CONFIRM;
  uint8_t readerFrontButtonLeft = FRONT_HW_LEFT;
  uint8_t readerFrontButtonRight = FRONT_HW_RIGHT;
  // --- Bluetooth (BLE HID page-turner) ---
  // Master on/off for the BLE HID host. Persisted; auto-restored on boot/wake.
  // Managed by BluetoothSettingsActivity and the in-reader "Toggle Bluetooth" menu item.
  uint8_t bluetoothEnabled = 0;
  // Connection opportunity before Bluetooth is automatically switched off.
  // Stored as seconds (0=Never; supported values: 30, 60, 90).
  static constexpr uint16_t BLE_NO_DEVICE_TIMEOUT_DEFAULT_SECONDS = 60;
  uint16_t bluetoothNoDeviceTimeoutSeconds = BLE_NO_DEVICE_TIMEOUT_DEFAULT_SECONDS;
  // How the BLE host interprets the connected controller's HID reports. Keep
  // existing users on the generic decoder unless they explicitly select a
  // bounded hardware preset.
  static constexpr uint8_t BLE_CONTROLLER_PRESET_GENERIC = 0;
  static constexpr uint8_t BLE_CONTROLLER_PRESET_YISER_J6_RING = 1;
  uint8_t bleControllerPreset = BLE_CONTROLLER_PRESET_GENERIC;
  // Active saved BLE mapping profile. Zero is the protected migrated Default.
  uint8_t bleMappingProfileId = 0;
  // Remote-button mapping table: each slot binds a compact decoded HID identity
  // to an existing physical logical button or a safe navigation shortcut.
  // Fixed-capacity POD storage keeps lookup allocation-free and bounded.
  static constexpr uint8_t BLE_MAP_CAPACITY = bleinput::mapping::kMapCapacity;
  static constexpr uint8_t BLE_SIGNATURE_MAX_EVENTS = bleinput::mapping::kSignatureMaxEvents;
  using BleKeyMapEntry = bleinput::mapping::KeyMapEntry;
  BleKeyMapEntry bleKeyMap[BLE_MAP_CAPACITY] = {};
  // Reader font settings
  uint8_t fontFamily = NOTOSERIF;
  uint8_t fontSize = MEDIUM;  // Legacy index kept for downgrade.
  char readerFontFamilyId[24] = "lexend-deca";
  uint8_t fontSizePt = 14;
  // Stable normalized EPUB CSS family-name ID supplied by a capable adapter.
  // ReaderPersonalizationStore persists it per book. Zero selects the Reader
  // default; unavailable IDs remain saved while the adapter falls back.
  uint64_t epubPublisherFontFamilyId = 0;
  // Reader-menu auto page-turn rate: 0=off, then 1/3/6/12 pages per minute.
  // Reader personalization snapshots override this per book when requested.
  uint8_t autoPageTurnOption = 0;
  // Legacy three-way value retained for migration from older settings files.
  uint8_t lineSpacing = NORMAL;
  // Global reader line-height multiplier, expressed as a percentage.
  // 100% preserves the current default line height for each font family.
  static constexpr uint8_t LINE_SPACING_MIN_PERCENT = 70;
  static constexpr uint8_t LINE_SPACING_MAX_PERCENT = 200;
  static constexpr uint8_t LINE_SPACING_DEFAULT_PERCENT = 100;
  uint8_t lineSpacingPercent = LINE_SPACING_DEFAULT_PERCENT;
  uint8_t paragraphAlignment = JUSTIFIED;
  uint8_t dictionaryFontFamily = DICT_USE_READER;
  uint8_t dictionaryFontSize = MEDIUM;
  // Auto-sleep timeout setting (default 10 minutes). Legacy sleepTimeout enum values are migration-only.
  uint8_t sleepTimeoutMinutes = 10;
  // E-ink refresh frequency (default 15 pages)
  uint8_t refreshFrequency = REFRESH_15;
  uint8_t hyphenationEnabled = 0;

  // Reader screen margin settings
  static constexpr uint8_t SCREEN_MARGIN_MIN = 5;
  static constexpr uint8_t SCREEN_MARGIN_MAX = 40;
  static constexpr uint8_t SCREEN_MARGIN_STEP = 5;
  uint8_t screenMargin = SCREEN_MARGIN_MIN;
  // OPDS download destination folder ("" = SD root). Global; edited from the
  // OPDS server list. Persisted via a category-less SettingInfo::String in
  // SettingsList.h, so it stays out of the on-device Settings screen.
  char opdsDownloadFolder[64] = "";
  // On-disk filename format for OPDS downloads (0=Author-Title default, 1=Title-Author,
  // 2=Title). See OpdsFilenameFormat. Persisted via a category-less SettingInfo::Enum,
  // edited from the OPDS server list; hidden from the on-device Settings screen.
  uint8_t opdsFilenameFormat = 0;
  // Hide battery percentage
  uint8_t hideBatteryPercentage = HIDE_NEVER;
  // Long-press page turn button behavior
  uint8_t longPressButtonBehavior = OFF;
  uint8_t longPwrBtn = LP_PWR_SLEEP;
  uint8_t sideLongPressAction = SIDE_LONG_OFF;
  // Long-press Confirm function in EPUB reader (cycles through LONG_PRESS_MENU_FUNCTION values).
  // Defaults to Disabled so shortcut-based bookmark toggling remains opt-in.
  uint8_t longPressMenuFunction = LP_MENU_DISABLED;
  // UI Theme
  uint8_t uiTheme = FOLIO_NOOIR;
  // Invert the interactive application UI. Reader pages retain their separate
  // per-book readerDarkMode preference; passive sleep artwork is unaffected.
  uint8_t uiDarkMode = 0;
  // Folio Nooir stores Recent and Finished presentation independently.
  uint8_t recentBookLayout = FOLIO_LAYOUT_GRID;
  uint8_t finishedBookLayout = FOLIO_LAYOUT_GRID;
  // The standalone Carousel theme defaults to its existing 5-cover layout.
  uint8_t carouselLayout = CAROUSEL_LAYOUT_FIVE_COVER;
  uint8_t liteRecentBookLayout = FOLIO_LITE_LAYOUT_FIVE_COVER_CAROUSEL;
  uint8_t liteFinishedBookLayout = FOLIO_LITE_LAYOUT_FIVE_COVER_CAROUSEL;
  // Shared cover marker. Bookmark remains the default used by the 1.6.4
  // Folio shelf; older profiles missing this key keep the same presentation.
  uint8_t coverProgressStyle = COVER_PROGRESS_BOOKMARK;
  uint8_t spineDecorationStyle = SPINE_DECORATION_BALANCED;
  uint8_t spineAppearanceMode = SPINE_APPEARANCE_ALL_SPINES;
  uint8_t spineFinishStyle = SPINE_FINISH_WHITE;
  // Title remains mandatory. These toggles control flexible Featured fields
  // without changing the card's existing Home footprint.
  uint8_t featuredShowCover = 1;
  uint8_t featuredShowFileType = 1;
  uint8_t featuredShowAuthor = 1;
  uint8_t featuredShowSynopsis = 1;
  uint8_t featuredShowStatus = 1;
  uint8_t featuredShowProgress = 1;
  uint8_t featuredShowStartedDate = 0;
  uint8_t featuredShowFinishedDate = 0;
  uint8_t featuredShowReadingTime = 1;
  uint8_t featuredShowSessions = 1;
  // UI text scale. Folio Nooir keeps its shelf text and geometry fixed so the
  // featured book and Recent/Finished/library grid remain stable.
  uint8_t uiScalePercent = 100;
  // Optional interface font family. Empty keeps the built-in UI font. The
  // stable family name is persisted instead of an SD discovery-list index.
  char uiFontFamilyName[32] = "";
  // Four reader-menu Quick Action slots. Missing keys retain these defaults
  // for older settings files.
  uint8_t quickActionSlot1 = static_cast<uint8_t>(QuickActions::ActionId::ToggleBookmark);
  uint8_t quickActionSlot2 = static_cast<uint8_t>(QuickActions::ActionId::Lookup);
  uint8_t quickActionSlot3 = static_cast<uint8_t>(QuickActions::ActionId::ToggleDarkMode);
  uint8_t quickActionSlot4 = static_cast<uint8_t>(QuickActions::ActionId::RefreshScreen);
  // Sunlight fading compensation
  uint8_t fadingFix = 0;
  // Power button return from footnotes (1 = enabled, 0 = disabled)
  uint8_t pwrBtnFootnoteBack = 1;
  // Use book's embedded CSS styles for EPUB rendering (1 = enabled, 0 = disabled)
  uint8_t embeddedStyle = 1;
  // Reader dark mode: invert the page polarity while preserving four-level
  // grayscale relationships (1 = dark page, 0 = normal page).
  uint8_t readerDarkMode = 0;
  uint8_t highlightColor = HIGHLIGHT_BLACK;
  // Focus Reading - emphasizes the first part of words with bold
  uint8_t focusReadingEnabled = 0;
  // Force a modest first-line indent for paragraph-like blocks that do not
  // provide one themselves. This is a layout option and invalidates EPUB
  // section caches when changed.
  uint8_t forceParagraphIndents = 0;
  // Draw small guide dots between words at render time. This intentionally
  // does not change pagination or section-cache size.
  uint8_t guideDots = 0;
  // SD card font family name (empty = use built-in fontFamily)
  char sdFontFamilyName[32] = "";
  // Dictionary folder name under /dictionaries (empty = no dictionary)
  char dictionaryName[32] = "";
  // Show hidden files/directories (starting with '.') in the file browser (0 = hidden, 1 = show)
  uint8_t showHiddenFiles = 0;
  // Remove a book from the Recent Books list when its End-of-Book screen is reached (0 = off, 1 = on)
  uint8_t removeReadBooksFromRecents = 0;
  // Move epub to /Read/ folder on SD card when finished (0 = disabled, 1 = enabled)
  uint8_t moveFinishedToReadFolder = 0;
  // Short press Back goes to file browser instead of home (0 = disabled, 1 = enabled)
  uint8_t backShortToFileBrowser = 0;
  // Image rendering mode in EPUB reader
  uint8_t imageRendering = IMAGES_DISPLAY;
  // Tilt-based page turning (X3 only — requires QMI8658 IMU)
  uint8_t tiltPageTurn = TILT_OFF;
  // Touch screen reader zones/gestures on boards with a touch controller.
  uint8_t touchReaderControls = TOUCH_READER_ON;
  // Reader swipe shortcuts are independently configurable on touch devices.
  // Top-edge menu and bottom-edge Home gestures remain available when enabled.
  uint8_t readerSwipeDownFrontlight = 1;
  uint8_t readerSwipeUpMenu = 1;
#if (defined(NOOIR_S3_SDK_COMPAT) && NOOIR_S3_SDK_COMPAT) || \
    (defined(NOOIR_SIM_FRONTLIGHT) && NOOIR_SIM_FRONTLIGHT)
  uint8_t frontlightOn = 0;
  uint8_t frontlightBrightness = 60;
  uint8_t frontlightWarmth = 50;
#endif
  uint8_t pageNumberMode = CURRENT_PAGES;
  // Locale identity remains a stable code; language is the matching legacy enum for existing UI paths.
  uint8_t language = 0;
  char languageCode[32] = "EN";
  uint64_t languageCacheGeneration = 0;
  // Quick Resume: keep current content visible with moon icon instead of showing a static sleep screen.
  uint8_t quickResumeSleepScreen = QUICK_RESUME_NEVER;

  static constexpr uint8_t MIN_SLEEP_TIMEOUT_MINUTES = 1;
  static constexpr uint8_t SLEEP_TIMEOUT_NEVER_MINUTES = 31;
  static constexpr uint8_t MAX_SLEEP_TIMEOUT_MINUTES = SLEEP_TIMEOUT_NEVER_MINUTES;

  // Callback to resolve SD card font IDs. Set by SdCardFontSystem::begin().
  // Returns font ID or 0 if not found.
  using SdFontIdResolver = int (*)(void* ctx, const char* familyName, uint8_t requestedPointSize);
  SdFontIdResolver sdFontIdResolver = nullptr;
  SdFontIdResolver sdDictionaryFontIdResolver = nullptr;
  void* sdFontResolverCtx = nullptr;

  uint16_t getPowerButtonDuration() const {
    return (shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP) ? 10 : 400;
  }
  int getReaderFontId() const;
  int getDictionaryFontId() const;

  // Resolved status-bar composition. Consumers read the spec; only settings
  // editors read the raw fields.
  //
  // Deliberately NOT built under storeMutex: every field it reads is a single
  // byte, so a concurrent settings write can never produce a corrupt value —
  // only a snapshot mixing pre- and post-change fields. That costs at most one
  // e-ink frame drawn with a mixed status bar, which self-corrects on the next
  // refresh. Locking here would instead put a mutex on the render path and
  // stall it behind the SD write inside saveToFile(). Don't add one back.
  struct StatusBarSpec {
    bool showTop = false;
    bool showBottom = true;
    bool showChapterPageCount = false;
    bool showBookProgressPercent = false;
    uint8_t percentageFormat = PERCENTAGE_WHOLE;  // STATUS_BAR_PERCENTAGE_FORMAT
    uint8_t titleMode = HIDE_TITLE;  // STATUS_BAR_TITLE
    bool showBattery = false;
    bool showBatteryPercent = false;
    uint8_t clockMode = STATUS_BAR_CLOCK_HIDE;  // STATUS_BAR_CLOCK_MODE
    bool clock12h = false;
    uint8_t clockUtcOffsetQ = 48;             // 48 = UTC+0
    uint8_t progressBarMode = HIDE_PROGRESS;  // STATUS_BAR_PROGRESS_BAR
    uint8_t progressBarHeightPx = 0;          // (thickness+1)*2; 0 when the bar is hidden
    uint8_t xtcMode = XTC_STATUS_BAR_HIDE;    // XTC_STATUS_BAR_MODE

    bool showsProgressBar() const { return progressBarMode != HIDE_PROGRESS; }
    bool showsTitle() const { return titleMode != HIDE_TITLE; }
    bool showsClock() const { return clockMode != STATUS_BAR_CLOCK_HIDE; }
    // Visibility of the text lane. Clock hardware presence is the caller's
    // concern: pass halClock.isAvailable(), or true for layout reservation.
    bool textLaneVisible(bool clockAvailable) const {
      return showChapterPageCount || showBookProgressPercent || showsTitle() || showBattery ||
             (showsClock() && clockAvailable);
    }
  };
  StatusBarSpec statusBarSpec() const;
  StatusBarSpec statusBarSpecForEdge(bool topPosition) const;
  status_bar_layout_model::Layout getStatusBarLayout() const;
  void setStatusBarLayout(const status_bar_layout_model::Layout& layout);

  // Resolved text-rendering configuration for the Epub layout engine. The
  // viewport is renderer/orientation-derived, so the caller supplies it —
  // passing it in keeps a spec from ever existing in a half-filled state.
  // Unlocked for the same reason as statusBarSpec(); see the note above.
  ReaderRenderSpec readerRenderSpec(uint16_t viewportWidth, uint16_t viewportHeight) const;
  static int8_t characterSpacingLevel(uint8_t index) {
    return static_cast<int8_t>(static_cast<int>(index > 10 ? 5 : index) - 5);
  }

  static const char* getFilePath() { return "/.crosspoint/settings.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);
  bool fromJsonForProfile(JsonVariantConst doc, bool preserveMissingManualFields);

  // Hide the generic CRTP methods so the settings store can guard normal
  // saves after an unsuccessful boot load while keeping first-boot defaults
  // writable and allowing an explicit valid profile to resolve recovery.
  bool loadFromFile();
  bool saveToFile() const;
  void markSettingsRecoveryRequired();
  void acknowledgeSettingsRecovery();
  bool isSettingsRecoveryRequired() const { return settingsRecoveryRequired; }
  const char* consumeSettingsRecoveryNotice();

  static void validateFrontButtonMapping(CrossPointSettings& settings);
  static uint8_t sleepTimeoutEnumToMinutes(uint8_t legacyValue);

  float getReaderLineCompression() const;
  unsigned long getSleepTimeoutMs() const;
  int getRefreshFrequency() const;
};

// Helper macro to access settings
#define SETTINGS CrossPointSettings::getInstance()

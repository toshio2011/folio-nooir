#pragma once

#include <BoardConfig.h>
#include <HalClock.h>
#include <HalFrontlight.h>
#include <HalTiltSensor.h>
#include <I18n.h>
#include <SdCardFontRegistry.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

#include "CrossPointSettings.h"
#include "FontSelectionCompatibility.h"
#include "InterfaceFontSelection.h"
#include "KOReaderCredentialStore.h"
#include "activities/settings/SettingsActivity.h"
#include "util/DictionaryNameResolver.h"
#include "util/DictionaryRegistry.h"
#include "util/ReaderFontPreference.h"
#include "util/SettingsControlAvailability.h"

// Build the font family setting dynamically. When registry is non-null, SD card fonts
// are appended after the built-in fonts. Otherwise only built-in fonts are listed.
inline SettingInfo buildFontFamilySetting(const SdCardFontRegistry* registry) {
  // Built-in font labels (StrId)
  std::vector<StrId> enumValues = {StrId::STR_NOTO_SERIF};
  // Runtime string labels for SD card fonts
  std::vector<std::string> enumStringValues;

  // Reserve: first CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT entries use
  // built-in labels, rest use runtime strings for SD font families.
  if (registry) {
    const auto& families = registry->getFamilies();
    enumStringValues.reserve(families.size());
    std::transform(families.begin(), families.end(), std::back_inserter(enumStringValues),
                   [](const SdCardFontFamilyInfo& f) { return f.name; });
  }

  // Capture the SD font count for the lambdas
  const int sdFontCount = static_cast<int>(enumStringValues.size());

  // Total option count = built-in + SD card families
  // For the combined enumStringValues: we need all entries as strings (built-in names + SD names)
  // The render code checks enumStringValues first, then enumValues. So we build enumStringValues
  // with all options when SD fonts are present.
  std::vector<std::string> allStringValues;
  if (sdFontCount > 0) {
    allStringValues.push_back(I18N.get(StrId::STR_NOTO_SERIF));
    allStringValues.insert(allStringValues.end(), enumStringValues.begin(), enumStringValues.end());
  }

  SettingInfo s;
  s.nameId = StrId::STR_FONT_FAMILY;
  s.type = SettingType::ENUM;
  s.valuePtr = &CrossPointSettings::fontFamily;
  s.enumValues = std::move(enumValues);
  s.enumStringValues = std::move(allStringValues);
  s.key = "fontFamily";
  s.category = StrId::STR_CAT_READER;
  s.inTextSettings = true;  // matches the static font-family entry it replaces

  // Capture registry families by copy for the lambdas
  std::vector<std::string> sdFamilyNames;
  if (registry) {
    const auto& families = registry->getFamilies();
    sdFamilyNames.reserve(families.size());
    std::transform(families.begin(), families.end(), std::back_inserter(sdFamilyNames),
                   [](const SdCardFontFamilyInfo& f) { return f.name; });
  }

  s.valueGetter = [sdFamilyNames]() -> uint8_t {
    // If an SD card font is selected, find its visible option index. The
    // persisted built-in enum is never used as an SD option offset.
    if (SETTINGS.sdFontFamilyName[0] != '\0') {
      for (int i = 0; i < static_cast<int>(sdFamilyNames.size()); i++) {
        if (sdFamilyNames[i] == SETTINGS.sdFontFamilyName) {
          return static_cast<uint8_t>(CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT + i);
        }
      }
    }
    return FontSelectionCompatibility::readerVisibleIndex(SETTINGS.fontFamily);
  };

  s.valueSetter = [sdFamilyNames](uint8_t v) {
    if (v < CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT) {
      SETTINGS.fontFamily = v;
      SETTINGS.sdFontFamilyName[0] = '\0';
    } else {
      int sdIdx = v - CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT;
      if (sdIdx < static_cast<int>(sdFamilyNames.size())) {
        strncpy(SETTINGS.sdFontFamilyName, sdFamilyNames[sdIdx].c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
        SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
      }
    }
  };

  return s;
}

inline SettingInfo buildReaderFontSizeSetting(const SdCardFontRegistry* registry) {
  std::vector<uint8_t> values;
  std::vector<std::string> labels;
  values.reserve(reader_font_preference::kMaxPointSize - reader_font_preference::kMinPointSize + 1);
  labels.reserve(reader_font_preference::kMaxPointSize - reader_font_preference::kMinPointSize + 1);
  const SdCardFontFamilyInfo* family =
      registry && SETTINGS.sdFontFamilyName[0] != '\0' ? registry->findFamily(SETTINGS.sdFontFamilyName) : nullptr;
  if (family != nullptr) {
    for (const uint8_t pointSize : family->availableSizes()) {
      if (pointSize < reader_font_preference::kMinPointSize || pointSize > reader_font_preference::kMaxPointSize) {
        continue;
      }
      values.push_back(pointSize);
      labels.push_back(std::to_string(pointSize) + " pt");
    }
  }
  if (values.empty()) {
    values = {12, 14, 16, 18};
    labels = {I18N.get(StrId::STR_FONT_12_PT), I18N.get(StrId::STR_FONT_14_PT), I18N.get(StrId::STR_FONT_16_PT),
              I18N.get(StrId::STR_FONT_18_PT)};
  }

  SettingInfo setting;
  setting.nameId = StrId::STR_FONT_SIZE;
  setting.type = SettingType::ENUM;
  setting.valuePtr = &CrossPointSettings::fontSizePt;
  setting.enumStringValues = std::move(labels);
  setting.key = "fontSizePt";
  setting.category = StrId::STR_CAT_READER;
  setting.inTextSettings = true;
  setting.valueGetter = [values]() -> uint8_t {
    const uint8_t selectedPoint = SETTINGS.fontSizePt;
    size_t closestIndex = 0;
    int closestDistance = 1000;
    for (size_t i = 0; i < values.size(); ++i) {
      const uint8_t optionPoint = values[i];
      const int distance = std::abs(static_cast<int>(optionPoint) - selectedPoint);
      if (distance < closestDistance) {
        closestIndex = i;
        closestDistance = distance;
      }
    }
    return static_cast<uint8_t>(closestIndex);
  };
  setting.valueSetter = [values](const uint8_t index) {
    if (index < values.size()) {
      SETTINGS.fontSizePt = values[index];
      SETTINGS.fontSize = reader_font_preference::legacyIndexFromPointSize(values[index]);
    }
  };
  return setting;
}

// Interface fonts are independent of reader typography. Offer only complete
// 8/10/12 pt families so UI geometry and fallback remain size-matched.
inline SettingInfo buildInterfaceFontSetting(const SdCardFontRegistry* registry) {
  std::vector<std::string> familyNames;
  if (registry) {
    for (const auto& family : registry->getFamilies()) {
      if (InterfaceFontSelection::isCompatibleFamily(&family, sizeof(SETTINGS.uiFontFamilyName))) {
        familyNames.push_back(family.name);
      }
    }
  }

  SettingInfo s;
  s.nameId = StrId::STR_INTERFACE_FONT;
  s.type = SettingType::ENUM;
  s.enumStringValues.reserve(familyNames.size() + 1);
  s.enumStringValues.push_back(I18N.get(StrId::STR_DEFAULT_VALUE));
  s.enumStringValues.insert(s.enumStringValues.end(), familyNames.begin(), familyNames.end());
  s.category = StrId::STR_CAT_DISPLAY;

  s.valueGetter = [familyNames]() -> uint8_t {
    if (SETTINGS.uiFontFamilyName[0] == '\0') return 0;
    for (size_t i = 0; i < familyNames.size(); ++i) {
      if (familyNames[i] == SETTINGS.uiFontFamilyName) return static_cast<uint8_t>(i + 1);
    }
    return 0;  // Missing family: show the safe built-in fallback.
  };
  s.valueSetter = [familyNames](const uint8_t value) {
    if (value == 0 || value > familyNames.size()) {
      SETTINGS.uiFontFamilyName[0] = '\0';
      return;
    }
    strncpy(SETTINGS.uiFontFamilyName, familyNames[value - 1].c_str(), sizeof(SETTINGS.uiFontFamilyName) - 1);
    SETTINGS.uiFontFamilyName[sizeof(SETTINGS.uiFontFamilyName) - 1] = '\0';
  };
  return s;
}

// The dictionary keeps the legacy enum value in settings but exposes only the
// current choices. A legacy Noto Sans value is displayed as Noto Serif and is
// replaced only if the user explicitly selects a different option.
inline SettingInfo buildDictionaryFontSetting() {
  SettingInfo s = SettingInfo::Enum(
      StrId::STR_DICTIONARY_FONT, &CrossPointSettings::dictionaryFontFamily,
      {StrId::STR_USE_READER_FONT, StrId::STR_NOTO_SERIF}, "dictionaryFontFamily", StrId::STR_CAT_READER);
  s.inTextSettings = true;
  s.valueGetter = []() -> uint8_t {
    return FontSelectionCompatibility::dictionaryFamilyForUi(SETTINGS.dictionaryFontFamily);
  };
  s.valueSetter = [](const uint8_t value) {
    SETTINGS.dictionaryFontFamily = value < FontSelectionCompatibility::kVisibleDictionaryFontCount
                                        ? value
                                        : FontSelectionCompatibility::kDictionaryUseReader;
  };
  return s;
}

// Build the dictionary selection setting dynamically from the folders discovered
// under /dictionaries. "None" plus one option per dictionary; the selected folder
// name persists in SETTINGS.dictionaryName (saved/loaded manually in
// CrossPointSettings::toJson/fromJson — the generic loop skips dynamic entries).
inline SettingInfo buildDictionarySetting(const std::vector<DictionaryEntry>& dictionaries) {
  std::vector<std::string> folderNames;
  folderNames.reserve(dictionaries.size());
  std::transform(dictionaries.begin(), dictionaries.end(), std::back_inserter(folderNames),
                 [](const DictionaryEntry& d) { return d.name; });

  SettingInfo s;
  s.nameId = StrId::STR_DICTIONARY;
  s.type = SettingType::ENUM;
  s.enumStringValues.reserve(folderNames.size() + 1);
  s.enumStringValues.push_back(I18N.get(StrId::STR_NONE_OPT));
  s.enumStringValues.insert(s.enumStringValues.end(), folderNames.begin(), folderNames.end());
  s.category = StrId::STR_CAT_READER;

  s.valueGetter = [folderNames]() -> uint8_t {
    std::string resolvedName;
    if (!resolveUniqueDictionaryName(folderNames, SETTINGS.dictionaryName, resolvedName)) return 0;
    for (size_t i = 0; i < folderNames.size(); i++) {
      if (folderNames[i] == resolvedName) {
        return static_cast<uint8_t>(i + 1);
      }
    }
    return 0;  // "None", also when the stored folder no longer exists
  };

  s.valueSetter = [folderNames](uint8_t v) {
    if (v == 0 || v > folderNames.size()) {
      SETTINGS.dictionaryName[0] = '\0';
      return;
    }
    strncpy(SETTINGS.dictionaryName, folderNames[v - 1].c_str(), sizeof(SETTINGS.dictionaryName) - 1);
    SETTINGS.dictionaryName[sizeof(SETTINGS.dictionaryName) - 1] = '\0';
  };

  return s;
}

// Shared settings list used by both the device settings UI and the web settings API.
// Each entry has a key (for JSON API) and category (for grouping).
// ACTION-type entries and entries without a key are device-only.
//
// The static list is constructed exactly once (master's optimization, #1086 +
// #1636) so the per-entry SettingInfo cost is paid once. Keep it separate from
// the effective per-caller view so the web API can visit unchanged entries by
// reference instead of deep-copying the entire settings vector.
inline const std::vector<SettingInfo>& getBaseSettingsList() {
  static const std::vector<SettingInfo> baseList = [] {
    std::vector<SettingInfo> v;
    v.reserve(114);
    v.emplace_back(
        // --- Display ---
                SettingInfo::Enum(StrId::STR_SLEEP_SCREEN, &CrossPointSettings::sleepScreen,
                                  {StrId::STR_DARK, StrId::STR_LIGHT, StrId::STR_CUSTOM, StrId::STR_COVER,
                                   StrId::STR_NONE_OPT, StrId::STR_QUICK_RESUME, StrId::STR_PAGE_OVERLAY},
                                  "sleepScreen", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_RANDOM_ORDER, &CrossPointSettings::randomSleepOrder,
                                  {StrId::STR_SLEEP_RANDOM, StrId::STR_SHUFFLE}, "randomSleepOrder", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Action(StrId::STR_SLEEP_RANDOM_POOL, SettingAction::RandomSleepPool, StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_BACKGROUND, &CrossPointSettings::sleepBackgroundElement,
                                  {StrId::STR_SLEEP_ELEMENT_NONE, StrId::STR_SLEEP_ELEMENT_DARK,
                                   StrId::STR_SLEEP_ELEMENT_LIGHT, StrId::STR_SLEEP_ELEMENT_BLANK,
                                   StrId::STR_SLEEP_ELEMENT_NOOIR, StrId::STR_SLEEP_ELEMENT_CUSTOM_IMAGE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_COVER, StrId::STR_SLEEP_ELEMENT_CURRENT_PAGE,
                                   StrId::STR_SLEEP_ELEMENT_TRANSPARENT_PNG, StrId::STR_SLEEP_ELEMENT_BOOK_TITLE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_PROGRESS, StrId::STR_SLEEP_ELEMENT_BOOK_STATS,
                                   StrId::STR_SLEEP_ELEMENT_READING_CALENDAR, StrId::STR_SLEEP_ELEMENT_READING_SUMMARY,
                                   StrId::STR_SLEEP_ELEMENT_TODO, StrId::STR_SLEEP_ELEMENT_CLIPPING,
                                   StrId::STR_SLEEP_ELEMENT_CLOCK_DATE, StrId::STR_SLEEP_ELEMENT_RANDOM},
                                  "sleepBackgroundElement", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_OVERLAY_A, &CrossPointSettings::sleepOverlayAElement,
                                  {StrId::STR_SLEEP_ELEMENT_NONE, StrId::STR_SLEEP_ELEMENT_DARK,
                                   StrId::STR_SLEEP_ELEMENT_LIGHT, StrId::STR_SLEEP_ELEMENT_BLANK,
                                   StrId::STR_SLEEP_ELEMENT_NOOIR, StrId::STR_SLEEP_ELEMENT_CUSTOM_IMAGE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_COVER, StrId::STR_SLEEP_ELEMENT_CURRENT_PAGE,
                                   StrId::STR_SLEEP_ELEMENT_TRANSPARENT_PNG, StrId::STR_SLEEP_ELEMENT_BOOK_TITLE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_PROGRESS, StrId::STR_SLEEP_ELEMENT_BOOK_STATS,
                                   StrId::STR_SLEEP_ELEMENT_READING_CALENDAR, StrId::STR_SLEEP_ELEMENT_READING_SUMMARY,
                                   StrId::STR_SLEEP_ELEMENT_TODO, StrId::STR_SLEEP_ELEMENT_CLIPPING,
                                   StrId::STR_SLEEP_ELEMENT_CLOCK_DATE, StrId::STR_SLEEP_ELEMENT_RANDOM},
                                  "sleepOverlayAElement", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_OVERLAY_B, &CrossPointSettings::sleepOverlayBElement,
                                  {StrId::STR_SLEEP_ELEMENT_NONE, StrId::STR_SLEEP_ELEMENT_DARK,
                                   StrId::STR_SLEEP_ELEMENT_LIGHT, StrId::STR_SLEEP_ELEMENT_BLANK,
                                   StrId::STR_SLEEP_ELEMENT_NOOIR, StrId::STR_SLEEP_ELEMENT_CUSTOM_IMAGE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_COVER, StrId::STR_SLEEP_ELEMENT_CURRENT_PAGE,
                                   StrId::STR_SLEEP_ELEMENT_TRANSPARENT_PNG, StrId::STR_SLEEP_ELEMENT_BOOK_TITLE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_PROGRESS, StrId::STR_SLEEP_ELEMENT_BOOK_STATS,
                                   StrId::STR_SLEEP_ELEMENT_READING_CALENDAR, StrId::STR_SLEEP_ELEMENT_READING_SUMMARY,
                                   StrId::STR_SLEEP_ELEMENT_TODO, StrId::STR_SLEEP_ELEMENT_CLIPPING,
                                   StrId::STR_SLEEP_ELEMENT_CLOCK_DATE, StrId::STR_SLEEP_ELEMENT_RANDOM},
                                  "sleepOverlayBElement", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_COVER_MODE, &CrossPointSettings::sleepScreenCoverMode,
                                  {StrId::STR_FIT, StrId::STR_CROP}, "sleepScreenCoverMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_COVER_FILTER, &CrossPointSettings::sleepScreenCoverFilter,
                                   {StrId::STR_NONE_OPT, StrId::STR_FILTER_CONTRAST, StrId::STR_INVERTED},
                    "sleepScreenCoverFilter", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TODO_SLEEP_MODE, &CrossPointSettings::todoSleepMode,
                                  {StrId::STR_TODO_UNCHECKED, StrId::STR_TODO_COMPLETED, StrId::STR_TODO_RANDOM,
                                   StrId::STR_TODO_ALL},
                                  "todoSleepMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_QUICK_RESUME_TIMEOUT, &CrossPointSettings::quickResumeSleepScreen,
                                  {StrId::STR_STATE_OFF, StrId::STR_STATE_ON}, "quickResumeSleepScreen",
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_HIDE_BATTERY, &CrossPointSettings::hideBatteryPercentage,
                                  {StrId::STR_NEVER, StrId::STR_IN_READER, StrId::STR_ALWAYS}, "hideBatteryPercentage",
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(
                    StrId::STR_REFRESH_FREQ, &CrossPointSettings::refreshFrequency,
                    {StrId::STR_PAGES_1, StrId::STR_PAGES_5, StrId::STR_PAGES_10, StrId::STR_PAGES_15, StrId::STR_PAGES_30},
                    "refreshFrequency", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_UI_THEME, &CrossPointSettings::uiTheme,
                                  {StrId::STR_THEME_CLASSIC, StrId::STR_THEME_LYRA, StrId::STR_THEME_LYRA_EXTENDED,
                                   StrId::STR_THEME_ROUNDEDRAFF, StrId::STR_THEME_FOLIO_NOOIR, StrId::STR_THEME_CAROUSEL},
                                  "uiTheme", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CAROUSEL_LAYOUT, &CrossPointSettings::carouselLayout,
                                  {StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL}, "carouselLayout",
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_RECENT_BOOK_LAYOUT, &CrossPointSettings::recentBookLayout,
                                  {StrId::STR_LAYOUT_GRID_4X2, StrId::STR_LAYOUT_3_COVERS,
                                   StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE},
                                  "recentBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_FINISHED_BOOK_LAYOUT, &CrossPointSettings::finishedBookLayout,
                                  {StrId::STR_LAYOUT_GRID_4X2, StrId::STR_LAYOUT_3_COVERS,
                                   StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE},
                                  "finishedBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_RECENT_BOOK_LAYOUT, &CrossPointSettings::liteRecentBookLayout,
                                  {StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE,
                                   StrId::STR_LAYOUT_THREE_ROW_SPINE},
                                  "liteRecentBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_FINISHED_BOOK_LAYOUT, &CrossPointSettings::liteFinishedBookLayout,
                                  {StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE,
                                   StrId::STR_LAYOUT_THREE_ROW_SPINE},
                                  "liteFinishedBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_COVER_PROGRESS_STYLE, &CrossPointSettings::coverProgressStyle,
                                  {StrId::STR_NONE_OPT, StrId::STR_PLAIN_PERCENTAGE, StrId::STR_BOOKMARK_RIBBON,
                                   StrId::STR_LIBRARY_LABEL, StrId::STR_READING_STRIP, StrId::STR_CORNER_BADGE},
                                  "coverProgressStyle", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_COVER, &CrossPointSettings::featuredShowCover,
                                    "featuredShowCover", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_FILE_TYPE, &CrossPointSettings::featuredShowFileType,
                                    "featuredShowFileType", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_AUTHOR, &CrossPointSettings::featuredShowAuthor,
                                    "featuredShowAuthor", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_SYNOPSIS, &CrossPointSettings::featuredShowSynopsis,
                                    "featuredShowSynopsis", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_STATUS, &CrossPointSettings::featuredShowStatus,
                                    "featuredShowStatus", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_PROGRESS, &CrossPointSettings::featuredShowProgress,
                                    "featuredShowProgress", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_STARTED, &CrossPointSettings::featuredShowStartedDate,
                                    "featuredShowStartedDate", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_FINISHED, &CrossPointSettings::featuredShowFinishedDate,
                                    "featuredShowFinishedDate", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_READING_TIME, &CrossPointSettings::featuredShowReadingTime,
                                    "featuredShowReadingTime", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_SESSIONS, &CrossPointSettings::featuredShowSessions,
                                    "featuredShowSessions", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SPINE_DECORATION, &CrossPointSettings::spineDecorationStyle,
                                  {StrId::STR_SPINE_BALANCED, StrId::STR_SPINE_SUBTLE, StrId::STR_SPINE_EXPRESSIVE,
                                   StrId::STR_SPINE_BOOKISH},
                                  "spineDecorationStyle", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SPINE_APPEARANCE, &CrossPointSettings::spineAppearanceMode,
                                  {StrId::STR_SPINE_ALL_SPINES, StrId::STR_SPINE_SPINES_AND_COVERS,
                                   StrId::STR_SPINE_COVERS_ONLY},
                                  "spineAppearanceMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_UI_SCALE, &CrossPointSettings::uiScalePercent, {80, 120, 10}, "uiScalePercent",
                                   StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_DARK, &CrossPointSettings::uiDarkMode, "uiDarkMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_SUNLIGHT_FADING_FIX, &CrossPointSettings::fadingFix, "fadingFix",
                                    StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        // Replaced per call with the registry-aware interface-font picker.
                SettingInfo::Enum(StrId::STR_INTERFACE_FONT, nullptr, {StrId::STR_DEFAULT_VALUE}, nullptr,
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        // --- Reader ---
                // Built-in font-family entry. Replaced per-call with a registry-aware
                // version when SD fonts are installed.
                SettingInfo::Enum(StrId::STR_FONT_FAMILY, &CrossPointSettings::fontFamily,
                                  {StrId::STR_NOTO_SERIF, StrId::STR_NOTO_SANS}, "fontFamily", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_FONT_SIZE, &CrossPointSettings::fontSize,
                                  {StrId::STR_FONT_12_PT, StrId::STR_FONT_14_PT, StrId::STR_FONT_16_PT,
                                   StrId::STR_FONT_18_PT}, "fontSize",
                                  StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_DICTIONARY_FONT, &CrossPointSettings::dictionaryFontFamily,
                                  {StrId::STR_USE_READER_FONT, StrId::STR_NOTO_SERIF, StrId::STR_NOTO_SANS},
                                  "dictionaryFontFamily", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_DICTIONARY_FONT_SIZE, &CrossPointSettings::dictionaryFontSize,
                                  {StrId::STR_FONT_12_PT, StrId::STR_FONT_14_PT, StrId::STR_FONT_16_PT,
                                   StrId::STR_FONT_18_PT}, "dictionaryFontSize",
                                  StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_LINE_SPACING, &CrossPointSettings::lineSpacingPercent,
                                   {CrossPointSettings::LINE_SPACING_MIN_PERCENT,
                                    CrossPointSettings::LINE_SPACING_MAX_PERCENT, 1},
                                   "lineSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_WORD_SPACING, &CrossPointSettings::wordSpacing,
                                  {StrId::STR_WORD_SPACING_TIGHT_4, StrId::STR_WORD_SPACING_TIGHT_3,
                                   StrId::STR_WORD_SPACING_TIGHT_2, StrId::STR_WORD_SPACING_TIGHT_1,
                                   StrId::STR_WORD_SPACING_NORMAL, StrId::STR_WORD_SPACING_WIDE_1,
                                   StrId::STR_WORD_SPACING_WIDE_2, StrId::STR_WORD_SPACING_WIDE_3,
                                   StrId::STR_WORD_SPACING_WIDE_4},
                                  "wordSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CHARACTER_SPACING, &CrossPointSettings::characterSpacing,
                                  {StrId::STR_CHARACTER_SPACING_MINUS_2_5, StrId::STR_CHARACTER_SPACING_MINUS_2,
                                   StrId::STR_CHARACTER_SPACING_MINUS_1_5, StrId::STR_CHARACTER_SPACING_MINUS_1,
                                   StrId::STR_CHARACTER_SPACING_MINUS_0_5, StrId::STR_CHARACTER_SPACING_NORMAL,
                                   StrId::STR_CHARACTER_SPACING_PLUS_0_5, StrId::STR_CHARACTER_SPACING_PLUS_1,
                                   StrId::STR_CHARACTER_SPACING_PLUS_1_5, StrId::STR_CHARACTER_SPACING_PLUS_2,
                                   StrId::STR_CHARACTER_SPACING_PLUS_2_5},
                                  "characterSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_SCREEN_MARGIN, &CrossPointSettings::screenMargin,
                                   {CrossPointSettings::SCREEN_MARGIN_MIN, CrossPointSettings::SCREEN_MARGIN_MAX,
                                    CrossPointSettings::SCREEN_MARGIN_STEP},
                                   "screenMargin", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PARA_ALIGNMENT, &CrossPointSettings::paragraphAlignment,
                                  {StrId::STR_JUSTIFY, StrId::STR_ALIGN_LEFT, StrId::STR_CENTER, StrId::STR_ALIGN_RIGHT,
                                   StrId::STR_BOOK_S_STYLE},
                                  "paragraphAlignment", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_EMBEDDED_STYLE, &CrossPointSettings::embeddedStyle, "embeddedStyle",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_DARK, &CrossPointSettings::readerDarkMode, "readerDarkMode",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_HIGHLIGHT_COLOR, &CrossPointSettings::highlightColor,
                                  {StrId::STR_HIGHLIGHT_BLACK, StrId::STR_HIGHLIGHT_DARK_GRAY,
                                   StrId::STR_HIGHLIGHT_LIGHT_GRAY, StrId::STR_HIGHLIGHT_WHITE},
                                  "highlightColor", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FOCUS_READING, &CrossPointSettings::focusReadingEnabled, "focusReadingEnabled",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FORCE_PARAGRAPH_INDENTS, &CrossPointSettings::forceParagraphIndents,
                                    "forceParagraphIndents", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_GUIDE_DOTS, &CrossPointSettings::guideDots, "guideDots", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_HYPHENATION, &CrossPointSettings::hyphenationEnabled, "hyphenationEnabled",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(
                    StrId::STR_ORIENTATION, &CrossPointSettings::orientation,
                    {StrId::STR_PORTRAIT, StrId::STR_LANDSCAPE_CW, StrId::STR_ORIENTATION_INVERTED, StrId::STR_LANDSCAPE_CCW},
                    "orientation", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_EXTRA_SPACING, &CrossPointSettings::extraParagraphSpacing,
                                    "extraParagraphSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_TEXT_AA, &CrossPointSettings::textAntiAliasing, "textAntiAliasing",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TEXT_DARKNESS, &CrossPointSettings::textDarkness,
                                  {StrId::STR_TEXT_DARKNESS_NORMAL, StrId::STR_TEXT_DARKNESS_DARK,
                                   StrId::STR_TEXT_DARKNESS_DARKER},
                                  "textDarkness", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_IMAGES, &CrossPointSettings::imageRendering,
                                  {StrId::STR_IMAGES_DISPLAY, StrId::STR_IMAGES_PLACEHOLDER, StrId::STR_IMAGES_SUPPRESS},
                                  "imageRendering", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CBZ_DEFAULT_VIEW, &CrossPointSettings::cbzViewMode,
                                  {StrId::STR_CBZ_FIT_WIDTH, StrId::STR_CBZ_FIT_PAGE, StrId::STR_CBZ_LANDSCAPE,
                                   StrId::STR_CBZ_ZOOM},
                                  "cbzViewMode", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_CBZ_DEFAULT_ZOOM, &CrossPointSettings::cbzZoomLevel, {0, 4, 1},
                                   "cbzZoomLevel", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CBZ_DEFAULT_DIRECTION, &CrossPointSettings::cbzReadingDirection,
                                  {StrId::STR_DIR_LEFT, StrId::STR_DIR_RIGHT}, "cbzReadingDirection",
                                  StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PAGE_NUMBER_MODE, &CrossPointSettings::pageNumberMode,
                                  {StrId::STR_CURRENT_PAGES, StrId::STR_STABLE_PAGES}, "pageNumberMode",
                                  StrId::STR_CAT_READER)
    );
    v.emplace_back(
        // --- Controls ---
                SettingInfo::Enum(StrId::STR_SIDE_BTN_LAYOUT, &CrossPointSettings::sideButtonLayout,
                                  {StrId::STR_PREV_NEXT, StrId::STR_NEXT_PREV, StrId::STR_DISABLED}, "sideButtonLayout",
                                  StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOUCH_READER_CONTROLS, &CrossPointSettings::touchReaderControls,
                                  {StrId::STR_STATE_OFF, StrId::STR_STATE_ON}, "touchReaderControls", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_READER_SWIPE_DOWN_FRONTLIGHT, &CrossPointSettings::readerSwipeDownFrontlight,
                                    "readerSwipeDownFrontlight", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_READER_SWIPE_UP_MENU, &CrossPointSettings::readerSwipeUpMenu,
                                    "readerSwipeUpMenu", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FRONT_BTN_FOLLOW_ORIENTATION, &CrossPointSettings::frontButtonFollowOrientation,
                                    "frontButtonFollowOrientation", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_LONG_PRESS_BEHAVIOR, &CrossPointSettings::longPressButtonBehavior,
                                  {StrId::STR_LONG_PRESS_BEHAVIOR_OFF, StrId::STR_LONG_PRESS_BEHAVIOR_SKIP,
                                   StrId::STR_LONG_PRESS_BEHAVIOR_ORIENTATION, StrId::STR_SIDE_LONG_PRESS_FONT_SIZE},
                                  "longPressButtonBehavior", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SIDE_LONG_PRESS_ACTION, &CrossPointSettings::sideLongPressAction,
                                  {StrId::STR_SIDE_LONG_PRESS_OFF, StrId::STR_SIDE_LONG_PRESS_CHAPTER,
                                   StrId::STR_SIDE_LONG_PRESS_FONT_SIZE, StrId::STR_SIDE_LONG_PRESS_ORIENTATION,
                                   StrId::STR_TOGGLE_BLUETOOTH},
                                  "sideLongPressAction", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_LONG_PRESS_MENU, &CrossPointSettings::longPressMenuFunction,
                                  {StrId::STR_KOSYNC, StrId::STR_DISABLED, StrId::STR_BOOKMARK_OPTION, StrId::STR_DICTIONARY,
                                   StrId::STR_DARK, StrId::STR_LONG_PRESS_MENU_READER_OPTIONS, StrId::STR_LONG_PWR_SLEEP,
                                   StrId::STR_LONG_PWR_READING_STATS, StrId::STR_LONG_PWR_SCREENSHOT,
                                   StrId::STR_TOGGLE_BLUETOOTH},
                                  "longPressMenuFunction", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(
                    StrId::STR_SHORT_PWR_BTN, &CrossPointSettings::shortPwrBtn,
                    {StrId::STR_IGNORE, StrId::STR_SLEEP, StrId::STR_PAGE_TURN, StrId::STR_FORCE_REFRESH, StrId::STR_FOOTNOTES,
                     StrId::STR_BOOKMARK_OPTION, StrId::STR_DARK, StrId::STR_TOGGLE_BLUETOOTH},
                    "shortPwrBtn", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TILT_PAGE_TURN, &CrossPointSettings::tiltPageTurn,
                                  {StrId::STR_STATE_OFF, StrId::STR_NORMAL, StrId::STR_INVERTED}, "tiltPageTurn",
                                  StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_LONG_PWR_BTN, &CrossPointSettings::longPwrBtn,
                                  {StrId::STR_LONG_PWR_SLEEP, StrId::STR_LONG_PWR_READER_OPTIONS,
                                   StrId::STR_LONG_PWR_READING_STATS, StrId::STR_LONG_PWR_SCREENSHOT, StrId::STR_LONG_PWR_IGNORE,
                                   StrId::STR_BOOKMARK_OPTION, StrId::STR_DICTIONARY, StrId::STR_DARK, StrId::STR_KOSYNC,
                                   StrId::STR_TOGGLE_BLUETOOTH},
                                  "longPwrBtn", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_PWR_BTN_FOOTNOTE_BACK, &CrossPointSettings::pwrBtnFootnoteBack,
                                    "pwrBtnFootnoteBack", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BACK_SHORT_TO_FILE_BROWSER, &CrossPointSettings::backShortToFileBrowser,
                                    "backShortToFileBrowser", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        // --- System ---
                SettingInfo::Value(
                    StrId::STR_TIME_TO_SLEEP, &CrossPointSettings::sleepTimeoutMinutes,
                    {CrossPointSettings::MIN_SLEEP_TIMEOUT_MINUTES, CrossPointSettings::MAX_SLEEP_TIMEOUT_MINUTES, 1},
                    "sleepTimeoutMinutes", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_SHOW_HIDDEN_FILES, &CrossPointSettings::showHiddenFiles, "showHiddenFiles",
                                    StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_REMOVE_READ_FROM_RECENTS, &CrossPointSettings::removeReadBooksFromRecents,
                                    "removeReadBooksFromRecents", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_MOVE_FINISHED_TO_READ, &CrossPointSettings::moveFinishedToReadFolder,
                                    "moveFinishedToReadFolder", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_WEATHER_SYNC_ENABLED, &CrossPointSettings::weatherSyncEnabled,
                                    "weatherSyncEnabled", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_RESUME_READER_ON_WAKE, &CrossPointSettings::resumeReaderOnWake,
                                    "resumeReaderOnWake", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        // OPDS download folder: persisted + web-exposed, but category-less so it
                // is hidden from the on-device Settings screen (edited via OPDS UI).
                SettingInfo::String(StrId::STR_OPDS_DOWNLOAD_FOLDER, &SETTINGS.opdsDownloadFolder[0],
                                    sizeof(SETTINGS.opdsDownloadFolder), "opdsDownloadFolder")
    );
    v.emplace_back(
        // OPDS download filename format: persisted + web-exposed, category-less so it
                // is hidden from the on-device Settings screen (cycled from the OPDS UI).
                SettingInfo::Enum(StrId::STR_OPDS_FILENAME_FORMAT, &CrossPointSettings::opdsFilenameFormat,
                                  {StrId::STR_FMT_AUTHOR_TITLE, StrId::STR_FMT_TITLE_AUTHOR, StrId::STR_FMT_TITLE},
                                  "opdsFilenameFormat")
    );
    v.emplace_back(
        // --- KOReader Sync (web-only, uses KOReaderCredentialStore) ---
                SettingInfo::DynamicString(
                    StrId::STR_KOREADER_USERNAME, [] { return KOREADER_STORE.getUsername(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setCredentials(v, KOREADER_STORE.getPassword());
                      KOREADER_STORE.saveToFile();
                    },
                    "koUsername", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicString(
                    StrId::STR_KOREADER_PASSWORD, [] { return KOREADER_STORE.getPassword(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setCredentials(KOREADER_STORE.getUsername(), v);
                      KOREADER_STORE.saveToFile();
                    },
                    "koPassword", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicString(
                    StrId::STR_SYNC_SERVER_URL, [] { return KOREADER_STORE.getServerUrl(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setServerUrl(v);
                      KOREADER_STORE.saveToFile();
                    },
                    "koServerUrl", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicString(
                    StrId::STR_SYNC_DEVICE_NAME, [] { return KOREADER_STORE.getDeviceName(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setDeviceName(v);
                      KOREADER_STORE.saveToFile();
                    },
                    "koDeviceName", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicEnum(
                    StrId::STR_DOCUMENT_MATCHING, {StrId::STR_FILENAME, StrId::STR_BINARY},
                    [] { return static_cast<uint8_t>(KOREADER_STORE.getMatchMethod()); },
                    [](uint8_t v) {
                      KOREADER_STORE.setMatchMethod(static_cast<DocumentMatchMethod>(v));
                      KOREADER_STORE.saveToFile();
                    },
                    "koMatchMethod", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicEnum(
                    StrId::STR_SEND_METADATA, {StrId::STR_STATE_OFF, StrId::STR_STATE_ON},
                    [] { return static_cast<uint8_t>(KOREADER_STORE.getSendMetadata()); },
                    [](uint8_t v) {
                      KOREADER_STORE.setSendMetadata(v != 0);
                      KOREADER_STORE.saveToFile();
                    },
                    "koSendMetadata", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicEnum(
                    StrId::STR_SYNC_BEHAVIOR, {StrId::STR_ASK_EVERY_TIME, StrId::STR_SMART_SYNC},
                    [] { return static_cast<uint8_t>(KOREADER_STORE.getSyncBehavior()); },
                    [](uint8_t v) {
                      KOREADER_STORE.setSyncBehavior(static_cast<KOReaderSyncBehavior>(v));
                      KOREADER_STORE.saveToFile();
                    },
                    "koSyncBehavior", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        // --- Status Bar Settings (web-only, uses StatusBarSettingsActivity) ---
                SettingInfo::Toggle(StrId::STR_CHAPTER_PAGE_COUNT, &CrossPointSettings::statusBarChapterPageCount,
                                    "statusBarChapterPageCount", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BOOK_PROGRESS_PERCENTAGE, &CrossPointSettings::statusBarBookProgressPercentage,
                                    "statusBarBookProgressPercentage", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PERCENTAGE_FORMAT, &CrossPointSettings::statusBarPercentageFormat,
                                  {StrId::STR_PERCENTAGE_WHOLE, StrId::STR_PERCENTAGE_ONE_DECIMAL,
                                   StrId::STR_PERCENTAGE_TWO_DECIMALS},
                                  "statusBarPercentageFormat", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PROGRESS_BAR, &CrossPointSettings::statusBarProgressBar,
                                  {StrId::STR_BOOK, StrId::STR_CHAPTER, StrId::STR_HIDE}, "statusBarProgressBar",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PROGRESS_BAR_THICKNESS, &CrossPointSettings::statusBarProgressBarThickness,
                                  {StrId::STR_PROGRESS_BAR_THIN, StrId::STR_PROGRESS_BAR_MEDIUM, StrId::STR_PROGRESS_BAR_THICK},
                                  "statusBarProgressBarThickness", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TITLE, &CrossPointSettings::statusBarTitle,
                                  {StrId::STR_BOOK, StrId::STR_CHAPTER, StrId::STR_HIDE}, "statusBarTitle",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BATTERY, &CrossPointSettings::statusBarBattery, "statusBarBattery",
                                    StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_TOP_STATUS_BAR, &CrossPointSettings::readerStatusBarTop,
                                    "readerStatusBarTop", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BOTTOM_STATUS_BAR, &CrossPointSettings::readerStatusBarBottom,
                                    "readerStatusBarBottom", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_PAGE_COUNT, &CrossPointSettings::topStatusBarPageCount,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarPageCount",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_PROGRESS_PERCENT, &CrossPointSettings::topStatusBarProgressPercent,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarProgressPercent",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_PROGRESS_BAR, &CrossPointSettings::topStatusBarProgressBar,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarProgressBar",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_TITLE, &CrossPointSettings::topStatusBarTitle,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarTitle",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_BATTERY, &CrossPointSettings::topStatusBarBattery,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarBattery",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_CLOCK, &CrossPointSettings::topStatusBarClock,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarClock",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_PAGE_COUNT, &CrossPointSettings::bottomStatusBarPageCount,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarPageCount",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_PROGRESS_PERCENT, &CrossPointSettings::bottomStatusBarProgressPercent,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarProgressPercent",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_PROGRESS_BAR, &CrossPointSettings::bottomStatusBarProgressBar,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarProgressBar",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_TITLE, &CrossPointSettings::bottomStatusBarTitle,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarTitle",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_BATTERY, &CrossPointSettings::bottomStatusBarBattery,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarBattery",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_CLOCK, &CrossPointSettings::bottomStatusBarClock,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarClock",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_XTC_STATUS_BAR, &CrossPointSettings::xtcStatusBarMode,
                                  {StrId::STR_HIDE, StrId::STR_BOTTOM, StrId::STR_TOP, StrId::STR_BOTH}, "xtcStatusBarMode",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        // Clock entries (web settings only; device UI uses ClockOffsetActivity for the offset).
                // Range 0..104 = quarter-hour steps from UTC-12:00 to UTC+14:00, biased by 48.
                SettingInfo::Enum(StrId::STR_CLOCK, &CrossPointSettings::statusBarClock,
                                  {StrId::STR_HIDE, StrId::STR_DIR_LEFT, StrId::STR_DIR_RIGHT}, "statusBarClock",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_CLOCK_UTC_OFFSET, &CrossPointSettings::clockUtcOffsetQ, {0, 104, 1},
                                   "clockUtcOffsetQ", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CLOCK_FORMAT, &CrossPointSettings::clockFormat,
                                  {StrId::STR_CLOCK_FORMAT_24H, StrId::STR_CLOCK_FORMAT_12H}, "clockFormat",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        // Persistence flag for NTP debounce. Resetting from the web UI forces a re-sync
                // on next WiFi connect, which is useful when crossing time zones.
                SettingInfo::Toggle(StrId::STR_CLOCK_SYNCED, &CrossPointSettings::clockHasBeenSynced, "clockHasBeenSynced",
                                    StrId::STR_CUSTOMISE_STATUS_BAR)
    );
#if NOOIR_FRONTLIGHT_UI_ENABLED
    if (Frontlight.present()) {
      v.insert(v.begin(), {SettingInfo::Toggle(StrId::STR_FRONTLIGHT, &CrossPointSettings::frontlightOn, "frontlightOn",
                                               StrId::STR_CAT_DISPLAY),
                           SettingInfo::Value(StrId::STR_BRIGHTNESS, &CrossPointSettings::frontlightBrightness,
                                              {0, 100, 5}, "frontlightBrightness", StrId::STR_CAT_DISPLAY),
                           SettingInfo::Value(StrId::STR_WARMTH, &CrossPointSettings::frontlightWarmth, {0, 100, 5},
                                              "frontlightWarmth", StrId::STR_CAT_DISPLAY)});
    }
#endif
    return v;
  }();

  return baseList;
}

inline void configureSleepSetting(SettingInfo& sleepSetting) {
  // Keep COVER_CUSTOM as a persisted compatibility value, but hide it from
  // the selectable UI. The getter/setter map keeps all later on-disk values
  // stable while presenting a compact list without that legacy option.
  sleepSetting.valuePtr = nullptr;
  sleepSetting.valueGetter = []() -> uint8_t {
    switch (SETTINGS.sleepScreen) {
      case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM: return 3;
      case CrossPointSettings::SLEEP_SCREEN_MODE::BLANK: return 4;
      case CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME: return 5;
      case CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY: return 6;
      case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY: return 7;
      case CrossPointSettings::SLEEP_SCREEN_MODE::READING_STATS_SLEEP: return 8;
      case CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS: return 9;
      case CrossPointSettings::SLEEP_SCREEN_MODE::CLIPPING_COVER: return 10;
      case CrossPointSettings::SLEEP_SCREEN_MODE::TODO_LIST: return 11;
      case CrossPointSettings::SLEEP_SCREEN_MODE::READING_CALENDAR_SLEEP: return 12;
      case CrossPointSettings::SLEEP_SCREEN_MODE::READING_SUMMARY_SLEEP: return 13;
      case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_PROGRESS: return 14;
      case CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM: return 15;
      default:
        return SETTINGS.sleepScreen <= CrossPointSettings::SLEEP_SCREEN_MODE::COVER ? SETTINGS.sleepScreen : 3;
    }
  };
  sleepSetting.valueSetter = [](const uint8_t index) {
    switch (index) {
      case 0: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::DARK; break;
      case 1: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::LIGHT; break;
      case 2: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM; break;
      case 3: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::COVER; break;
      case 4: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::BLANK; break;
      case 5: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME; break;
      case 6: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY; break;
      case 7: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY; break;
      case 8: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_STATS_SLEEP; break;
      case 9: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS; break;
      case 10: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::CLIPPING_COVER; break;
      case 11: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::TODO_LIST; break;
      case 12: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_CALENDAR_SLEEP; break;
      case 13: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_SUMMARY_SLEEP; break;
      case 14: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::COVER_PROGRESS; break;
      case 15: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM; break;
      default: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_SUMMARY_SLEEP; break;
    }
  };
  sleepSetting.enumStringValues = {
      I18N.get(StrId::STR_DARK), I18N.get(StrId::STR_LIGHT), I18N.get(StrId::STR_CUSTOM),
      I18N.get(StrId::STR_COVER), I18N.get(StrId::STR_NONE_OPT), I18N.get(StrId::STR_QUICK_RESUME),
      I18N.get(StrId::STR_PAGE_OVERLAY), "Cover + Overlay", "Reading Stats", "Minimal Stats", "Clipping + Cover"};
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_TODO_LIST));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_READING_CALENDAR_SLEEP));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_READING_SUMMARY_SLEEP));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_SLEEP_COVER_PROGRESS));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_SLEEP_RANDOM));
}

inline bool isSleepComposerSetting(const SettingInfo& setting) {
  if (!setting.key) return false;
  return strcmp(setting.key, "sleepBackgroundElement") == 0 || strcmp(setting.key, "sleepOverlayAElement") == 0 ||
         strcmp(setting.key, "sleepOverlayBElement") == 0;
}

inline bool isSettingControlAvailableOnDevice(const SettingInfo& setting) {
  using SettingsControlAvailability::Control;
  Control control = Control::Common;
  switch (setting.nameId) {
    case StrId::STR_TOUCH_READER_CONTROLS: control = Control::TouchReaderControls; break;
    case StrId::STR_READER_SWIPE_UP_MENU: control = Control::TouchReaderGestures; break;
    case StrId::STR_READER_SWIPE_DOWN_FRONTLIGHT:
#if NOOIR_FRONTLIGHT_UI_ENABLED
      return BoardConfig::hasTouch() && Frontlight.present();
#else
      return false;
#endif
    case StrId::STR_FRONT_BTN_FOLLOW_ORIENTATION: control = Control::FrontButtonFollowOrientation; break;
    case StrId::STR_SUNLIGHT_FADING_FIX: control = Control::SunlightFadingFix; break;
    case StrId::STR_TILT_PAGE_TURN: control = Control::TiltPageTurn; break;
    default: break;
  }
  return SettingsControlAvailability::isAvailable(control, {BoardConfig::hasTouch(), halTiltSensor.isAvailable()});
}

// The base catalog is the persisted static model schema. Device UI and web
// views may filter this list, but serializers must not use those filtered
// views or capability-specific model fields disappear from settings.json.
inline const std::vector<SettingInfo>& getPersistedSettingsList() { return getBaseSettingsList(); }

template <typename Callback>
inline void forEachEffectiveSetting(const SdCardFontRegistry* registry, const std::vector<DictionaryEntry>* dictionaries,
                                    Callback&& callback, const bool includeInterfaceFontFamilies = true) {
  const auto& baseList = getBaseSettingsList();
  bool dictionaryInserted = false;

  for (const auto& base : baseList) {
    if (!isSettingControlAvailableOnDevice(base)) continue;
    if (dictionaries && !dictionaries->empty() && !dictionaryInserted && base.category == StrId::STR_CAT_CONTROLS) {
      callback(buildDictionarySetting(*dictionaries));
      dictionaryInserted = true;
    }

    if (base.nameId == StrId::STR_SLEEP_SCREEN) {
      SettingInfo effective = base;
      configureSleepSetting(effective);
      callback(effective);
    } else if (base.nameId == StrId::STR_FONT_FAMILY) {
      callback(buildFontFamilySetting(registry));
    } else if (base.nameId == StrId::STR_FONT_SIZE) {
      callback(buildReaderFontSizeSetting(registry));
    } else if (base.nameId == StrId::STR_INTERFACE_FONT) {
      if (includeInterfaceFontFamilies) callback(buildInterfaceFontSetting(registry));
    } else if (base.nameId == StrId::STR_DICTIONARY_FONT) {
      callback(buildDictionaryFontSetting());
    } else {
      callback(base);
    }
  }

  if (dictionaries && !dictionaries->empty() && !dictionaryInserted) {
    callback(buildDictionarySetting(*dictionaries));
  }
}

inline std::vector<SettingInfo> getSettingsList(const SdCardFontRegistry* registry = nullptr,
                                                const std::vector<DictionaryEntry>* dictionaries = nullptr,
                                                const bool includeInterfaceFontFamilies = true) {
  const auto& baseList = getBaseSettingsList();
  std::vector<SettingInfo> v;
  v.reserve(baseList.size() + ((dictionaries && !dictionaries->empty()) ? 1 : 0));
  forEachEffectiveSetting(registry, dictionaries, [&v](const SettingInfo& setting) { v.push_back(setting); },
                          includeInterfaceFontFamilies);
  return v;
}std::vector<SettingInfo> v;
    v.reserve(1);
    v.emplace_back(
        // Built-in font labels (StrId)
        std::vector<StrId> enumValues = {StrId::STR_NOTO_SERIF};
        // Runtime string labels for SD card fonts
        std::vector<std::string> enumStringValues;
        
        // Reserve: first CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT entries use
        // built-in labels, rest use runtime strings for SD font families.
        if (registry) {
        const auto& families = registry->getFamilies();
        enumStringValues.reserve(families.size());
        std::transform(families.begin(), families.end(), std::back_inserter(enumStringValues),
                   [](const SdCardFontFamilyInfo& f) { return f.name; });
        }
        
        // Capture the SD font count for the lambdas
        const int sdFontCount = static_cast<int>(enumStringValues.size());
        
        // Total option count = built-in + SD card families
        // For the combined enumStringValues: we need all entries as strings (built-in names + SD names)
        // The render code checks enumStringValues first, then enumValues. So we build enumStringValues
        // with all options when SD fonts are present.
        std::vector<std::string> allStringValues;
        if (sdFontCount > 0) {
        allStringValues.push_back(I18N.get(StrId::STR_NOTO_SERIF));
        allStringValues.insert(allStringValues.end(), enumStringValues.begin(), enumStringValues.end());
        }
        
        SettingInfo s;
        s.nameId = StrId::STR_FONT_FAMILY;
        s.type = SettingType::ENUM;
        s.valuePtr = &CrossPointSettings::fontFamily;
        s.enumValues = std::move(enumValues);
        s.enumStringValues = std::move(allStringValues);
        s.key = "fontFamily";
        s.category = StrId::STR_CAT_READER;
        s.inTextSettings = true;  // matches the static font-family entry it replaces
        
        // Capture registry families by copy for the lambdas
        std::vector<std::string> sdFamilyNames;
        if (registry) {
        const auto& families = registry->getFamilies();
        sdFamilyNames.reserve(families.size());
        std::transform(families.begin(), families.end(), std::back_inserter(sdFamilyNames),
                   [](const SdCardFontFamilyInfo& f) { return f.name; });
        }
        
        s.valueGetter = [sdFamilyNames]() -> uint8_t {
        // If an SD card font is selected, find its visible option index. The
        // persisted built-in enum is never used as an SD option offset.
        if (SETTINGS.sdFontFamilyName[0] != '\0') {
        for (int i = 0; i < static_cast<int>(sdFamilyNames.size()); i++) {
        if (sdFamilyNames[i] == SETTINGS.sdFontFamilyName) {
          return static_cast<uint8_t>(CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT + i);
        }
        }
        }
        return FontSelectionCompatibility::readerVisibleIndex(SETTINGS.fontFamily);
        };
        
        s.valueSetter = [sdFamilyNames](uint8_t v) {
        if (v < CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT) {
        SETTINGS.fontFamily = v;
        SETTINGS.sdFontFamilyName[0] = '\0';
        } else {
        int sdIdx = v - CrossPointSettings::VISIBLE_BUILTIN_FONT_COUNT;
        if (sdIdx < static_cast<int>(sdFamilyNames.size())) {
        strncpy(SETTINGS.sdFontFamilyName, sdFamilyNames[sdIdx].c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
        SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
        }
        }
        };
        
        return s;
    );
inline SettingInfo buildReaderFontSizeSetting(const SdCardFontRegistry* registry) {
  std::vector<uint8_t> values;
  std::vector<std::string> labels;
  values.reserve(reader_font_preference::kMaxPointSize - reader_font_preference::kMinPointSize + 1);
  labels.reserve(reader_font_preference::kMaxPointSize - reader_font_preference::kMinPointSize + 1);
  const SdCardFontFamilyInfo* family =
      registry && SETTINGS.sdFontFamilyName[0] != '\0' ? registry->findFamily(SETTINGS.sdFontFamilyName) : nullptr;
  if (family != nullptr) {
    for (const uint8_t pointSize : family->availableSizes()) {
      if (pointSize < reader_font_preference::kMinPointSize || pointSize > reader_font_preference::kMaxPointSize) {
        continue;
      }
      values.push_back(pointSize);
      labels.push_back(std::to_string(pointSize) + " pt");
    }
  }
  if (values.empty()) {
    values = {12, 14, 16, 18};
    labels = {I18N.get(StrId::STR_FONT_12_PT), I18N.get(StrId::STR_FONT_14_PT), I18N.get(StrId::STR_FONT_16_PT),
              I18N.get(StrId::STR_FONT_18_PT)};
  }

  SettingInfo setting;
  setting.nameId = StrId::STR_FONT_SIZE;
  setting.type = SettingType::ENUM;
  setting.valuePtr = &CrossPointSettings::fontSizePt;
  setting.enumStringValues = std::move(labels);
  setting.key = "fontSizePt";
  setting.category = StrId::STR_CAT_READER;
  setting.inTextSettings = true;
  setting.valueGetter = [values]() -> uint8_t {
    const uint8_t selectedPoint = SETTINGS.fontSizePt;
    size_t closestIndex = 0;
    int closestDistance = 1000;
    for (size_t i = 0; i < values.size(); ++i) {
      const uint8_t optionPoint = values[i];
      const int distance = std::abs(static_cast<int>(optionPoint) - selectedPoint);
      if (distance < closestDistance) {
        closestIndex = i;
        closestDistance = distance;
      }
    }
    return static_cast<uint8_t>(closestIndex);
  };
  setting.valueSetter = [values](const uint8_t index) {
    if (index < values.size()) {
      SETTINGS.fontSizePt = values[index];
      SETTINGS.fontSize = reader_font_preference::legacyIndexFromPointSize(values[index]);
    }
  };
  return setting;
}

// Interface fonts are independent of reader typography. Offer only complete
// 8/10/12 pt families so UI geometry and fallback remain size-matched.
inline SettingInfo buildInterfaceFontSetting(const SdCardFontRegistry* registry) {
  std::vector<std::string> familyNames;
  if (registry) {
    for (const auto& family : registry->getFamilies()) {
      if (InterfaceFontSelection::isCompatibleFamily(&family, sizeof(SETTINGS.uiFontFamilyName))) {
        familyNames.push_back(family.name);
      }
    }
  }

  SettingInfo s;
  s.nameId = StrId::STR_INTERFACE_FONT;
  s.type = SettingType::ENUM;
  s.enumStringValues.reserve(familyNames.size() + 1);
  s.enumStringValues.push_back(I18N.get(StrId::STR_DEFAULT_VALUE));
  s.enumStringValues.insert(s.enumStringValues.end(), familyNames.begin(), familyNames.end());
  s.category = StrId::STR_CAT_DISPLAY;

  s.valueGetter = [familyNames]() -> uint8_t {
    if (SETTINGS.uiFontFamilyName[0] == '\0') return 0;
    for (size_t i = 0; i < familyNames.size(); ++i) {
      if (familyNames[i] == SETTINGS.uiFontFamilyName) return static_cast<uint8_t>(i + 1);
    }
    return 0;  // Missing family: show the safe built-in fallback.
  };
  s.valueSetter = [familyNames](const uint8_t value) {
    if (value == 0 || value > familyNames.size()) {
      SETTINGS.uiFontFamilyName[0] = '\0';
      return;
    }
    strncpy(SETTINGS.uiFontFamilyName, familyNames[value - 1].c_str(), sizeof(SETTINGS.uiFontFamilyName) - 1);
    SETTINGS.uiFontFamilyName[sizeof(SETTINGS.uiFontFamilyName) - 1] = '\0';
  };
  return s;
}

// The dictionary keeps the legacy enum value in settings but exposes only the
// current choices. A legacy Noto Sans value is displayed as Noto Serif and is
// replaced only if the user explicitly selects a different option.
inline SettingInfo buildDictionaryFontSetting() {
  SettingInfo s = SettingInfo::Enum(
      StrId::STR_DICTIONARY_FONT, &CrossPointSettings::dictionaryFontFamily,
      {StrId::STR_USE_READER_FONT, StrId::STR_NOTO_SERIF}, "dictionaryFontFamily", StrId::STR_CAT_READER);
  s.inTextSettings = true;
  s.valueGetter = []() -> uint8_t {
    return FontSelectionCompatibility::dictionaryFamilyForUi(SETTINGS.dictionaryFontFamily);
  };
  s.valueSetter = [](const uint8_t value) {
    SETTINGS.dictionaryFontFamily = value < FontSelectionCompatibility::kVisibleDictionaryFontCount
                                        ? value
                                        : FontSelectionCompatibility::kDictionaryUseReader;
  };
  return s;
}

// Build the dictionary selection setting dynamically from the folders discovered
// under /dictionaries. "None" plus one option per dictionary; the selected folder
// name persists in SETTINGS.dictionaryName (saved/loaded manually in
// CrossPointSettings::toJson/fromJson — the generic loop skips dynamic entries).
inline SettingInfo buildDictionarySetting(const std::vector<DictionaryEntry>& dictionaries) {
  std::vector<std::string> folderNames;
  folderNames.reserve(dictionaries.size());
  std::transform(dictionaries.begin(), dictionaries.end(), std::back_inserter(folderNames),
                 [](const DictionaryEntry& d) { return d.name; });

  SettingInfo s;
  s.nameId = StrId::STR_DICTIONARY;
  s.type = SettingType::ENUM;
  s.enumStringValues.reserve(folderNames.size() + 1);
  s.enumStringValues.push_back(I18N.get(StrId::STR_NONE_OPT));
  s.enumStringValues.insert(s.enumStringValues.end(), folderNames.begin(), folderNames.end());
  s.category = StrId::STR_CAT_READER;

  s.valueGetter = [folderNames]() -> uint8_t {
    std::string resolvedName;
    if (!resolveUniqueDictionaryName(folderNames, SETTINGS.dictionaryName, resolvedName)) return 0;
    for (size_t i = 0; i < folderNames.size(); i++) {
      if (folderNames[i] == resolvedName) {
        return static_cast<uint8_t>(i + 1);
      }
    }
    return 0;  // "None", also when the stored folder no longer exists
  };

  s.valueSetter = [folderNames](uint8_t v) {
    if (v == 0 || v > folderNames.size()) {
      SETTINGS.dictionaryName[0] = '\0';
      return;
    }
    strncpy(SETTINGS.dictionaryName, folderNames[v - 1].c_str(), sizeof(SETTINGS.dictionaryName) - 1);
    SETTINGS.dictionaryName[sizeof(SETTINGS.dictionaryName) - 1] = '\0';
  };

  return s;
}

// Shared settings list used by both the device settings UI and the web settings API.
// Each entry has a key (for JSON API) and category (for grouping).
// ACTION-type entries and entries without a key are device-only.
//
// The static list is constructed exactly once (master's optimization, #1086 +
// #1636) so the per-entry SettingInfo cost is paid once. Keep it separate from
// the effective per-caller view so the web API can visit unchanged entries by
// reference instead of deep-copying the entire settings vector.
inline const std::vector<SettingInfo>& getBaseSettingsList() {
  static const std::vector<SettingInfo> baseList = [] {
    std::vector<SettingInfo> v;
    v.reserve(114);
    v.emplace_back(
        // --- Display ---
                SettingInfo::Enum(StrId::STR_SLEEP_SCREEN, &CrossPointSettings::sleepScreen,
                                  {StrId::STR_DARK, StrId::STR_LIGHT, StrId::STR_CUSTOM, StrId::STR_COVER,
                                   StrId::STR_NONE_OPT, StrId::STR_QUICK_RESUME, StrId::STR_PAGE_OVERLAY},
                                  "sleepScreen", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_RANDOM_ORDER, &CrossPointSettings::randomSleepOrder,
                                  {StrId::STR_SLEEP_RANDOM, StrId::STR_SHUFFLE}, "randomSleepOrder", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Action(StrId::STR_SLEEP_RANDOM_POOL, SettingAction::RandomSleepPool, StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_BACKGROUND, &CrossPointSettings::sleepBackgroundElement,
                                  {StrId::STR_SLEEP_ELEMENT_NONE, StrId::STR_SLEEP_ELEMENT_DARK,
                                   StrId::STR_SLEEP_ELEMENT_LIGHT, StrId::STR_SLEEP_ELEMENT_BLANK,
                                   StrId::STR_SLEEP_ELEMENT_NOOIR, StrId::STR_SLEEP_ELEMENT_CUSTOM_IMAGE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_COVER, StrId::STR_SLEEP_ELEMENT_CURRENT_PAGE,
                                   StrId::STR_SLEEP_ELEMENT_TRANSPARENT_PNG, StrId::STR_SLEEP_ELEMENT_BOOK_TITLE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_PROGRESS, StrId::STR_SLEEP_ELEMENT_BOOK_STATS,
                                   StrId::STR_SLEEP_ELEMENT_READING_CALENDAR, StrId::STR_SLEEP_ELEMENT_READING_SUMMARY,
                                   StrId::STR_SLEEP_ELEMENT_TODO, StrId::STR_SLEEP_ELEMENT_CLIPPING,
                                   StrId::STR_SLEEP_ELEMENT_CLOCK_DATE, StrId::STR_SLEEP_ELEMENT_RANDOM},
                                  "sleepBackgroundElement", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_OVERLAY_A, &CrossPointSettings::sleepOverlayAElement,
                                  {StrId::STR_SLEEP_ELEMENT_NONE, StrId::STR_SLEEP_ELEMENT_DARK,
                                   StrId::STR_SLEEP_ELEMENT_LIGHT, StrId::STR_SLEEP_ELEMENT_BLANK,
                                   StrId::STR_SLEEP_ELEMENT_NOOIR, StrId::STR_SLEEP_ELEMENT_CUSTOM_IMAGE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_COVER, StrId::STR_SLEEP_ELEMENT_CURRENT_PAGE,
                                   StrId::STR_SLEEP_ELEMENT_TRANSPARENT_PNG, StrId::STR_SLEEP_ELEMENT_BOOK_TITLE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_PROGRESS, StrId::STR_SLEEP_ELEMENT_BOOK_STATS,
                                   StrId::STR_SLEEP_ELEMENT_READING_CALENDAR, StrId::STR_SLEEP_ELEMENT_READING_SUMMARY,
                                   StrId::STR_SLEEP_ELEMENT_TODO, StrId::STR_SLEEP_ELEMENT_CLIPPING,
                                   StrId::STR_SLEEP_ELEMENT_CLOCK_DATE, StrId::STR_SLEEP_ELEMENT_RANDOM},
                                  "sleepOverlayAElement", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_OVERLAY_B, &CrossPointSettings::sleepOverlayBElement,
                                  {StrId::STR_SLEEP_ELEMENT_NONE, StrId::STR_SLEEP_ELEMENT_DARK,
                                   StrId::STR_SLEEP_ELEMENT_LIGHT, StrId::STR_SLEEP_ELEMENT_BLANK,
                                   StrId::STR_SLEEP_ELEMENT_NOOIR, StrId::STR_SLEEP_ELEMENT_CUSTOM_IMAGE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_COVER, StrId::STR_SLEEP_ELEMENT_CURRENT_PAGE,
                                   StrId::STR_SLEEP_ELEMENT_TRANSPARENT_PNG, StrId::STR_SLEEP_ELEMENT_BOOK_TITLE,
                                   StrId::STR_SLEEP_ELEMENT_BOOK_PROGRESS, StrId::STR_SLEEP_ELEMENT_BOOK_STATS,
                                   StrId::STR_SLEEP_ELEMENT_READING_CALENDAR, StrId::STR_SLEEP_ELEMENT_READING_SUMMARY,
                                   StrId::STR_SLEEP_ELEMENT_TODO, StrId::STR_SLEEP_ELEMENT_CLIPPING,
                                   StrId::STR_SLEEP_ELEMENT_CLOCK_DATE, StrId::STR_SLEEP_ELEMENT_RANDOM},
                                  "sleepOverlayBElement", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_COVER_MODE, &CrossPointSettings::sleepScreenCoverMode,
                                  {StrId::STR_FIT, StrId::STR_CROP}, "sleepScreenCoverMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SLEEP_COVER_FILTER, &CrossPointSettings::sleepScreenCoverFilter,
                                   {StrId::STR_NONE_OPT, StrId::STR_FILTER_CONTRAST, StrId::STR_INVERTED},
                    "sleepScreenCoverFilter", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TODO_SLEEP_MODE, &CrossPointSettings::todoSleepMode,
                                  {StrId::STR_TODO_UNCHECKED, StrId::STR_TODO_COMPLETED, StrId::STR_TODO_RANDOM,
                                   StrId::STR_TODO_ALL},
                                  "todoSleepMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_QUICK_RESUME_TIMEOUT, &CrossPointSettings::quickResumeSleepScreen,
                                  {StrId::STR_STATE_OFF, StrId::STR_STATE_ON}, "quickResumeSleepScreen",
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_HIDE_BATTERY, &CrossPointSettings::hideBatteryPercentage,
                                  {StrId::STR_NEVER, StrId::STR_IN_READER, StrId::STR_ALWAYS}, "hideBatteryPercentage",
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(
                    StrId::STR_REFRESH_FREQ, &CrossPointSettings::refreshFrequency,
                    {StrId::STR_PAGES_1, StrId::STR_PAGES_5, StrId::STR_PAGES_10, StrId::STR_PAGES_15, StrId::STR_PAGES_30},
                    "refreshFrequency", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_UI_THEME, &CrossPointSettings::uiTheme,
                                  {StrId::STR_THEME_CLASSIC, StrId::STR_THEME_LYRA, StrId::STR_THEME_LYRA_EXTENDED,
                                   StrId::STR_THEME_ROUNDEDRAFF, StrId::STR_THEME_FOLIO_NOOIR, StrId::STR_THEME_CAROUSEL},
                                  "uiTheme", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CAROUSEL_LAYOUT, &CrossPointSettings::carouselLayout,
                                  {StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL}, "carouselLayout",
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_RECENT_BOOK_LAYOUT, &CrossPointSettings::recentBookLayout,
                                  {StrId::STR_LAYOUT_GRID_4X2, StrId::STR_LAYOUT_3_COVERS,
                                   StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE},
                                  "recentBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_FINISHED_BOOK_LAYOUT, &CrossPointSettings::finishedBookLayout,
                                  {StrId::STR_LAYOUT_GRID_4X2, StrId::STR_LAYOUT_3_COVERS,
                                   StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE},
                                  "finishedBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_RECENT_BOOK_LAYOUT, &CrossPointSettings::liteRecentBookLayout,
                                  {StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE,
                                   StrId::STR_LAYOUT_THREE_ROW_SPINE},
                                  "liteRecentBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_FINISHED_BOOK_LAYOUT, &CrossPointSettings::liteFinishedBookLayout,
                                  {StrId::STR_LAYOUT_3_COVER_CAROUSEL, StrId::STR_LAYOUT_5_COVER_CAROUSEL,
                                   StrId::STR_LAYOUT_SPINE, StrId::STR_LAYOUT_TWO_ROW_SPINE,
                                   StrId::STR_LAYOUT_THREE_ROW_SPINE},
                                  "liteFinishedBookLayout", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_COVER_PROGRESS_STYLE, &CrossPointSettings::coverProgressStyle,
                                  {StrId::STR_NONE_OPT, StrId::STR_PLAIN_PERCENTAGE, StrId::STR_BOOKMARK_RIBBON,
                                   StrId::STR_LIBRARY_LABEL, StrId::STR_READING_STRIP, StrId::STR_CORNER_BADGE},
                                  "coverProgressStyle", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_COVER, &CrossPointSettings::featuredShowCover,
                                    "featuredShowCover", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_FILE_TYPE, &CrossPointSettings::featuredShowFileType,
                                    "featuredShowFileType", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_AUTHOR, &CrossPointSettings::featuredShowAuthor,
                                    "featuredShowAuthor", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_SYNOPSIS, &CrossPointSettings::featuredShowSynopsis,
                                    "featuredShowSynopsis", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_STATUS, &CrossPointSettings::featuredShowStatus,
                                    "featuredShowStatus", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_PROGRESS, &CrossPointSettings::featuredShowProgress,
                                    "featuredShowProgress", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_STARTED, &CrossPointSettings::featuredShowStartedDate,
                                    "featuredShowStartedDate", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_FINISHED, &CrossPointSettings::featuredShowFinishedDate,
                                    "featuredShowFinishedDate", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_READING_TIME, &CrossPointSettings::featuredShowReadingTime,
                                    "featuredShowReadingTime", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FEATURED_SHOW_SESSIONS, &CrossPointSettings::featuredShowSessions,
                                    "featuredShowSessions", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SPINE_DECORATION, &CrossPointSettings::spineDecorationStyle,
                                  {StrId::STR_SPINE_BALANCED, StrId::STR_SPINE_SUBTLE, StrId::STR_SPINE_EXPRESSIVE,
                                   StrId::STR_SPINE_BOOKISH},
                                  "spineDecorationStyle", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SPINE_APPEARANCE, &CrossPointSettings::spineAppearanceMode,
                                  {StrId::STR_SPINE_ALL_SPINES, StrId::STR_SPINE_SPINES_AND_COVERS,
                                   StrId::STR_SPINE_COVERS_ONLY},
                                  "spineAppearanceMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_UI_SCALE, &CrossPointSettings::uiScalePercent, {80, 120, 10}, "uiScalePercent",
                                   StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_DARK, &CrossPointSettings::uiDarkMode, "uiDarkMode", StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_SUNLIGHT_FADING_FIX, &CrossPointSettings::fadingFix, "fadingFix",
                                    StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        // Replaced per call with the registry-aware interface-font picker.
                SettingInfo::Enum(StrId::STR_INTERFACE_FONT, nullptr, {StrId::STR_DEFAULT_VALUE}, nullptr,
                                  StrId::STR_CAT_DISPLAY)
    );
    v.emplace_back(
        // --- Reader ---
                // Built-in font-family entry. Replaced per-call with a registry-aware
                // version when SD fonts are installed.
                SettingInfo::Enum(StrId::STR_FONT_FAMILY, &CrossPointSettings::fontFamily,
                                  {StrId::STR_NOTO_SERIF, StrId::STR_NOTO_SANS}, "fontFamily", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_FONT_SIZE, &CrossPointSettings::fontSize,
                                  {StrId::STR_FONT_12_PT, StrId::STR_FONT_14_PT, StrId::STR_FONT_16_PT,
                                   StrId::STR_FONT_18_PT}, "fontSize",
                                  StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_DICTIONARY_FONT, &CrossPointSettings::dictionaryFontFamily,
                                  {StrId::STR_USE_READER_FONT, StrId::STR_NOTO_SERIF, StrId::STR_NOTO_SANS},
                                  "dictionaryFontFamily", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_DICTIONARY_FONT_SIZE, &CrossPointSettings::dictionaryFontSize,
                                  {StrId::STR_FONT_12_PT, StrId::STR_FONT_14_PT, StrId::STR_FONT_16_PT,
                                   StrId::STR_FONT_18_PT}, "dictionaryFontSize",
                                  StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_LINE_SPACING, &CrossPointSettings::lineSpacingPercent,
                                   {CrossPointSettings::LINE_SPACING_MIN_PERCENT,
                                    CrossPointSettings::LINE_SPACING_MAX_PERCENT, 1},
                                   "lineSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_WORD_SPACING, &CrossPointSettings::wordSpacing,
                                  {StrId::STR_WORD_SPACING_TIGHT_4, StrId::STR_WORD_SPACING_TIGHT_3,
                                   StrId::STR_WORD_SPACING_TIGHT_2, StrId::STR_WORD_SPACING_TIGHT_1,
                                   StrId::STR_WORD_SPACING_NORMAL, StrId::STR_WORD_SPACING_WIDE_1,
                                   StrId::STR_WORD_SPACING_WIDE_2, StrId::STR_WORD_SPACING_WIDE_3,
                                   StrId::STR_WORD_SPACING_WIDE_4},
                                  "wordSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CHARACTER_SPACING, &CrossPointSettings::characterSpacing,
                                  {StrId::STR_CHARACTER_SPACING_MINUS_2_5, StrId::STR_CHARACTER_SPACING_MINUS_2,
                                   StrId::STR_CHARACTER_SPACING_MINUS_1_5, StrId::STR_CHARACTER_SPACING_MINUS_1,
                                   StrId::STR_CHARACTER_SPACING_MINUS_0_5, StrId::STR_CHARACTER_SPACING_NORMAL,
                                   StrId::STR_CHARACTER_SPACING_PLUS_0_5, StrId::STR_CHARACTER_SPACING_PLUS_1,
                                   StrId::STR_CHARACTER_SPACING_PLUS_1_5, StrId::STR_CHARACTER_SPACING_PLUS_2,
                                   StrId::STR_CHARACTER_SPACING_PLUS_2_5},
                                  "characterSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_SCREEN_MARGIN, &CrossPointSettings::screenMargin,
                                   {CrossPointSettings::SCREEN_MARGIN_MIN, CrossPointSettings::SCREEN_MARGIN_MAX,
                                    CrossPointSettings::SCREEN_MARGIN_STEP},
                                   "screenMargin", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PARA_ALIGNMENT, &CrossPointSettings::paragraphAlignment,
                                  {StrId::STR_JUSTIFY, StrId::STR_ALIGN_LEFT, StrId::STR_CENTER, StrId::STR_ALIGN_RIGHT,
                                   StrId::STR_BOOK_S_STYLE},
                                  "paragraphAlignment", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_EMBEDDED_STYLE, &CrossPointSettings::embeddedStyle, "embeddedStyle",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_DARK, &CrossPointSettings::readerDarkMode, "readerDarkMode",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_HIGHLIGHT_COLOR, &CrossPointSettings::highlightColor,
                                  {StrId::STR_HIGHLIGHT_BLACK, StrId::STR_HIGHLIGHT_DARK_GRAY,
                                   StrId::STR_HIGHLIGHT_LIGHT_GRAY, StrId::STR_HIGHLIGHT_WHITE},
                                  "highlightColor", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FOCUS_READING, &CrossPointSettings::focusReadingEnabled, "focusReadingEnabled",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FORCE_PARAGRAPH_INDENTS, &CrossPointSettings::forceParagraphIndents,
                                    "forceParagraphIndents", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_GUIDE_DOTS, &CrossPointSettings::guideDots, "guideDots", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_HYPHENATION, &CrossPointSettings::hyphenationEnabled, "hyphenationEnabled",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(
                    StrId::STR_ORIENTATION, &CrossPointSettings::orientation,
                    {StrId::STR_PORTRAIT, StrId::STR_LANDSCAPE_CW, StrId::STR_ORIENTATION_INVERTED, StrId::STR_LANDSCAPE_CCW},
                    "orientation", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_EXTRA_SPACING, &CrossPointSettings::extraParagraphSpacing,
                                    "extraParagraphSpacing", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_TEXT_AA, &CrossPointSettings::textAntiAliasing, "textAntiAliasing",
                                    StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TEXT_DARKNESS, &CrossPointSettings::textDarkness,
                                  {StrId::STR_TEXT_DARKNESS_NORMAL, StrId::STR_TEXT_DARKNESS_DARK,
                                   StrId::STR_TEXT_DARKNESS_DARKER},
                                  "textDarkness", StrId::STR_CAT_READER)
                    .withTextSettings()
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_IMAGES, &CrossPointSettings::imageRendering,
                                  {StrId::STR_IMAGES_DISPLAY, StrId::STR_IMAGES_PLACEHOLDER, StrId::STR_IMAGES_SUPPRESS},
                                  "imageRendering", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CBZ_DEFAULT_VIEW, &CrossPointSettings::cbzViewMode,
                                  {StrId::STR_CBZ_FIT_WIDTH, StrId::STR_CBZ_FIT_PAGE, StrId::STR_CBZ_LANDSCAPE,
                                   StrId::STR_CBZ_ZOOM},
                                  "cbzViewMode", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_CBZ_DEFAULT_ZOOM, &CrossPointSettings::cbzZoomLevel, {0, 4, 1},
                                   "cbzZoomLevel", StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CBZ_DEFAULT_DIRECTION, &CrossPointSettings::cbzReadingDirection,
                                  {StrId::STR_DIR_LEFT, StrId::STR_DIR_RIGHT}, "cbzReadingDirection",
                                  StrId::STR_CAT_READER)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PAGE_NUMBER_MODE, &CrossPointSettings::pageNumberMode,
                                  {StrId::STR_CURRENT_PAGES, StrId::STR_STABLE_PAGES}, "pageNumberMode",
                                  StrId::STR_CAT_READER)
    );
    v.emplace_back(
        // --- Controls ---
                SettingInfo::Enum(StrId::STR_SIDE_BTN_LAYOUT, &CrossPointSettings::sideButtonLayout,
                                  {StrId::STR_PREV_NEXT, StrId::STR_NEXT_PREV, StrId::STR_DISABLED}, "sideButtonLayout",
                                  StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOUCH_READER_CONTROLS, &CrossPointSettings::touchReaderControls,
                                  {StrId::STR_STATE_OFF, StrId::STR_STATE_ON}, "touchReaderControls", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_READER_SWIPE_DOWN_FRONTLIGHT, &CrossPointSettings::readerSwipeDownFrontlight,
                                    "readerSwipeDownFrontlight", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_READER_SWIPE_UP_MENU, &CrossPointSettings::readerSwipeUpMenu,
                                    "readerSwipeUpMenu", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_FRONT_BTN_FOLLOW_ORIENTATION, &CrossPointSettings::frontButtonFollowOrientation,
                                    "frontButtonFollowOrientation", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_LONG_PRESS_BEHAVIOR, &CrossPointSettings::longPressButtonBehavior,
                                  {StrId::STR_LONG_PRESS_BEHAVIOR_OFF, StrId::STR_LONG_PRESS_BEHAVIOR_SKIP,
                                   StrId::STR_LONG_PRESS_BEHAVIOR_ORIENTATION, StrId::STR_SIDE_LONG_PRESS_FONT_SIZE},
                                  "longPressButtonBehavior", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_SIDE_LONG_PRESS_ACTION, &CrossPointSettings::sideLongPressAction,
                                  {StrId::STR_SIDE_LONG_PRESS_OFF, StrId::STR_SIDE_LONG_PRESS_CHAPTER,
                                   StrId::STR_SIDE_LONG_PRESS_FONT_SIZE, StrId::STR_SIDE_LONG_PRESS_ORIENTATION,
                                   StrId::STR_TOGGLE_BLUETOOTH},
                                  "sideLongPressAction", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_LONG_PRESS_MENU, &CrossPointSettings::longPressMenuFunction,
                                  {StrId::STR_KOSYNC, StrId::STR_DISABLED, StrId::STR_BOOKMARK_OPTION, StrId::STR_DICTIONARY,
                                   StrId::STR_DARK, StrId::STR_LONG_PRESS_MENU_READER_OPTIONS, StrId::STR_LONG_PWR_SLEEP,
                                   StrId::STR_LONG_PWR_READING_STATS, StrId::STR_LONG_PWR_SCREENSHOT,
                                   StrId::STR_TOGGLE_BLUETOOTH},
                                  "longPressMenuFunction", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(
                    StrId::STR_SHORT_PWR_BTN, &CrossPointSettings::shortPwrBtn,
                    {StrId::STR_IGNORE, StrId::STR_SLEEP, StrId::STR_PAGE_TURN, StrId::STR_FORCE_REFRESH, StrId::STR_FOOTNOTES,
                     StrId::STR_BOOKMARK_OPTION, StrId::STR_DARK, StrId::STR_TOGGLE_BLUETOOTH},
                    "shortPwrBtn", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TILT_PAGE_TURN, &CrossPointSettings::tiltPageTurn,
                                  {StrId::STR_STATE_OFF, StrId::STR_NORMAL, StrId::STR_INVERTED}, "tiltPageTurn",
                                  StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_LONG_PWR_BTN, &CrossPointSettings::longPwrBtn,
                                  {StrId::STR_LONG_PWR_SLEEP, StrId::STR_LONG_PWR_READER_OPTIONS,
                                   StrId::STR_LONG_PWR_READING_STATS, StrId::STR_LONG_PWR_SCREENSHOT, StrId::STR_LONG_PWR_IGNORE,
                                   StrId::STR_BOOKMARK_OPTION, StrId::STR_DICTIONARY, StrId::STR_DARK, StrId::STR_KOSYNC,
                                   StrId::STR_TOGGLE_BLUETOOTH},
                                  "longPwrBtn", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_PWR_BTN_FOOTNOTE_BACK, &CrossPointSettings::pwrBtnFootnoteBack,
                                    "pwrBtnFootnoteBack", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BACK_SHORT_TO_FILE_BROWSER, &CrossPointSettings::backShortToFileBrowser,
                                    "backShortToFileBrowser", StrId::STR_CAT_CONTROLS)
    );
    v.emplace_back(
        // --- System ---
                SettingInfo::Value(
                    StrId::STR_TIME_TO_SLEEP, &CrossPointSettings::sleepTimeoutMinutes,
                    {CrossPointSettings::MIN_SLEEP_TIMEOUT_MINUTES, CrossPointSettings::MAX_SLEEP_TIMEOUT_MINUTES, 1},
                    "sleepTimeoutMinutes", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_SHOW_HIDDEN_FILES, &CrossPointSettings::showHiddenFiles, "showHiddenFiles",
                                    StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_REMOVE_READ_FROM_RECENTS, &CrossPointSettings::removeReadBooksFromRecents,
                                    "removeReadBooksFromRecents", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_MOVE_FINISHED_TO_READ, &CrossPointSettings::moveFinishedToReadFolder,
                                    "moveFinishedToReadFolder", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_WEATHER_SYNC_ENABLED, &CrossPointSettings::weatherSyncEnabled,
                                    "weatherSyncEnabled", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_RESUME_READER_ON_WAKE, &CrossPointSettings::resumeReaderOnWake,
                                    "resumeReaderOnWake", StrId::STR_CAT_SYSTEM)
    );
    v.emplace_back(
        // OPDS download folder: persisted + web-exposed, but category-less so it
                // is hidden from the on-device Settings screen (edited via OPDS UI).
                SettingInfo::String(StrId::STR_OPDS_DOWNLOAD_FOLDER, &SETTINGS.opdsDownloadFolder[0],
                                    sizeof(SETTINGS.opdsDownloadFolder), "opdsDownloadFolder")
    );
    v.emplace_back(
        // OPDS download filename format: persisted + web-exposed, category-less so it
                // is hidden from the on-device Settings screen (cycled from the OPDS UI).
                SettingInfo::Enum(StrId::STR_OPDS_FILENAME_FORMAT, &CrossPointSettings::opdsFilenameFormat,
                                  {StrId::STR_FMT_AUTHOR_TITLE, StrId::STR_FMT_TITLE_AUTHOR, StrId::STR_FMT_TITLE},
                                  "opdsFilenameFormat")
    );
    v.emplace_back(
        // --- KOReader Sync (web-only, uses KOReaderCredentialStore) ---
                SettingInfo::DynamicString(
                    StrId::STR_KOREADER_USERNAME, [] { return KOREADER_STORE.getUsername(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setCredentials(v, KOREADER_STORE.getPassword());
                      KOREADER_STORE.saveToFile();
                    },
                    "koUsername", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicString(
                    StrId::STR_KOREADER_PASSWORD, [] { return KOREADER_STORE.getPassword(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setCredentials(KOREADER_STORE.getUsername(), v);
                      KOREADER_STORE.saveToFile();
                    },
                    "koPassword", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicString(
                    StrId::STR_SYNC_SERVER_URL, [] { return KOREADER_STORE.getServerUrl(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setServerUrl(v);
                      KOREADER_STORE.saveToFile();
                    },
                    "koServerUrl", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicString(
                    StrId::STR_SYNC_DEVICE_NAME, [] { return KOREADER_STORE.getDeviceName(); },
                    [](const std::string& v) {
                      KOREADER_STORE.setDeviceName(v);
                      KOREADER_STORE.saveToFile();
                    },
                    "koDeviceName", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicEnum(
                    StrId::STR_DOCUMENT_MATCHING, {StrId::STR_FILENAME, StrId::STR_BINARY},
                    [] { return static_cast<uint8_t>(KOREADER_STORE.getMatchMethod()); },
                    [](uint8_t v) {
                      KOREADER_STORE.setMatchMethod(static_cast<DocumentMatchMethod>(v));
                      KOREADER_STORE.saveToFile();
                    },
                    "koMatchMethod", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicEnum(
                    StrId::STR_SEND_METADATA, {StrId::STR_STATE_OFF, StrId::STR_STATE_ON},
                    [] { return static_cast<uint8_t>(KOREADER_STORE.getSendMetadata()); },
                    [](uint8_t v) {
                      KOREADER_STORE.setSendMetadata(v != 0);
                      KOREADER_STORE.saveToFile();
                    },
                    "koSendMetadata", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        SettingInfo::DynamicEnum(
                    StrId::STR_SYNC_BEHAVIOR, {StrId::STR_ASK_EVERY_TIME, StrId::STR_SMART_SYNC},
                    [] { return static_cast<uint8_t>(KOREADER_STORE.getSyncBehavior()); },
                    [](uint8_t v) {
                      KOREADER_STORE.setSyncBehavior(static_cast<KOReaderSyncBehavior>(v));
                      KOREADER_STORE.saveToFile();
                    },
                    "koSyncBehavior", StrId::STR_KOREADER_SYNC)
    );
    v.emplace_back(
        // --- Status Bar Settings (web-only, uses StatusBarSettingsActivity) ---
                SettingInfo::Toggle(StrId::STR_CHAPTER_PAGE_COUNT, &CrossPointSettings::statusBarChapterPageCount,
                                    "statusBarChapterPageCount", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BOOK_PROGRESS_PERCENTAGE, &CrossPointSettings::statusBarBookProgressPercentage,
                                    "statusBarBookProgressPercentage", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PERCENTAGE_FORMAT, &CrossPointSettings::statusBarPercentageFormat,
                                  {StrId::STR_PERCENTAGE_WHOLE, StrId::STR_PERCENTAGE_ONE_DECIMAL,
                                   StrId::STR_PERCENTAGE_TWO_DECIMALS},
                                  "statusBarPercentageFormat", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PROGRESS_BAR, &CrossPointSettings::statusBarProgressBar,
                                  {StrId::STR_BOOK, StrId::STR_CHAPTER, StrId::STR_HIDE}, "statusBarProgressBar",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_PROGRESS_BAR_THICKNESS, &CrossPointSettings::statusBarProgressBarThickness,
                                  {StrId::STR_PROGRESS_BAR_THIN, StrId::STR_PROGRESS_BAR_MEDIUM, StrId::STR_PROGRESS_BAR_THICK},
                                  "statusBarProgressBarThickness", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TITLE, &CrossPointSettings::statusBarTitle,
                                  {StrId::STR_BOOK, StrId::STR_CHAPTER, StrId::STR_HIDE}, "statusBarTitle",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BATTERY, &CrossPointSettings::statusBarBattery, "statusBarBattery",
                                    StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_TOP_STATUS_BAR, &CrossPointSettings::readerStatusBarTop,
                                    "readerStatusBarTop", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Toggle(StrId::STR_BOTTOM_STATUS_BAR, &CrossPointSettings::readerStatusBarBottom,
                                    "readerStatusBarBottom", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_PAGE_COUNT, &CrossPointSettings::topStatusBarPageCount,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarPageCount",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_PROGRESS_PERCENT, &CrossPointSettings::topStatusBarProgressPercent,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarProgressPercent",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_PROGRESS_BAR, &CrossPointSettings::topStatusBarProgressBar,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarProgressBar",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_TITLE, &CrossPointSettings::topStatusBarTitle,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarTitle",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_BATTERY, &CrossPointSettings::topStatusBarBattery,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarBattery",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_TOP_BAR_CLOCK, &CrossPointSettings::topStatusBarClock,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "topStatusBarClock",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_PAGE_COUNT, &CrossPointSettings::bottomStatusBarPageCount,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarPageCount",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_PROGRESS_PERCENT, &CrossPointSettings::bottomStatusBarProgressPercent,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarProgressPercent",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_PROGRESS_BAR, &CrossPointSettings::bottomStatusBarProgressBar,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarProgressBar",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_TITLE, &CrossPointSettings::bottomStatusBarTitle,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarTitle",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_BATTERY, &CrossPointSettings::bottomStatusBarBattery,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarBattery",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_BOTTOM_BAR_CLOCK, &CrossPointSettings::bottomStatusBarClock,
                                  {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE}, "bottomStatusBarClock",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_XTC_STATUS_BAR, &CrossPointSettings::xtcStatusBarMode,
                                  {StrId::STR_HIDE, StrId::STR_BOTTOM, StrId::STR_TOP, StrId::STR_BOTH}, "xtcStatusBarMode",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        // Clock entries (web settings only; device UI uses ClockOffsetActivity for the offset).
                // Range 0..104 = quarter-hour steps from UTC-12:00 to UTC+14:00, biased by 48.
                SettingInfo::Enum(StrId::STR_CLOCK, &CrossPointSettings::statusBarClock,
                                  {StrId::STR_HIDE, StrId::STR_DIR_LEFT, StrId::STR_DIR_RIGHT}, "statusBarClock",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Value(StrId::STR_CLOCK_UTC_OFFSET, &CrossPointSettings::clockUtcOffsetQ, {0, 104, 1},
                                   "clockUtcOffsetQ", StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        SettingInfo::Enum(StrId::STR_CLOCK_FORMAT, &CrossPointSettings::clockFormat,
                                  {StrId::STR_CLOCK_FORMAT_24H, StrId::STR_CLOCK_FORMAT_12H}, "clockFormat",
                                  StrId::STR_CUSTOMISE_STATUS_BAR)
    );
    v.emplace_back(
        // Persistence flag for NTP debounce. Resetting from the web UI forces a re-sync
                // on next WiFi connect, which is useful when crossing time zones.
                SettingInfo::Toggle(StrId::STR_CLOCK_SYNCED, &CrossPointSettings::clockHasBeenSynced, "clockHasBeenSynced",
                                    StrId::STR_CUSTOMISE_STATUS_BAR)
    );
#if NOOIR_FRONTLIGHT_UI_ENABLED
    if (Frontlight.present()) {
      v.insert(v.begin(), {SettingInfo::Toggle(StrId::STR_FRONTLIGHT, &CrossPointSettings::frontlightOn, "frontlightOn",
                                               StrId::STR_CAT_DISPLAY),
                           SettingInfo::Value(StrId::STR_BRIGHTNESS, &CrossPointSettings::frontlightBrightness,
                                              {0, 100, 5}, "frontlightBrightness", StrId::STR_CAT_DISPLAY),
                           SettingInfo::Value(StrId::STR_WARMTH, &CrossPointSettings::frontlightWarmth, {0, 100, 5},
                                              "frontlightWarmth", StrId::STR_CAT_DISPLAY)});
    }
#endif
    return v;
  }();

  return baseList;
}

inline void configureSleepSetting(SettingInfo& sleepSetting) {
  // Keep COVER_CUSTOM as a persisted compatibility value, but hide it from
  // the selectable UI. The getter/setter map keeps all later on-disk values
  // stable while presenting a compact list without that legacy option.
  sleepSetting.valuePtr = nullptr;
  sleepSetting.valueGetter = []() -> uint8_t {
    switch (SETTINGS.sleepScreen) {
      case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM: return 3;
      case CrossPointSettings::SLEEP_SCREEN_MODE::BLANK: return 4;
      case CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME: return 5;
      case CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY: return 6;
      case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY: return 7;
      case CrossPointSettings::SLEEP_SCREEN_MODE::READING_STATS_SLEEP: return 8;
      case CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS: return 9;
      case CrossPointSettings::SLEEP_SCREEN_MODE::CLIPPING_COVER: return 10;
      case CrossPointSettings::SLEEP_SCREEN_MODE::TODO_LIST: return 11;
      case CrossPointSettings::SLEEP_SCREEN_MODE::READING_CALENDAR_SLEEP: return 12;
      case CrossPointSettings::SLEEP_SCREEN_MODE::READING_SUMMARY_SLEEP: return 13;
      case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_PROGRESS: return 14;
      case CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM: return 15;
      default:
        return SETTINGS.sleepScreen <= CrossPointSettings::SLEEP_SCREEN_MODE::COVER ? SETTINGS.sleepScreen : 3;
    }
  };
  sleepSetting.valueSetter = [](const uint8_t index) {
    switch (index) {
      case 0: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::DARK; break;
      case 1: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::LIGHT; break;
      case 2: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM; break;
      case 3: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::COVER; break;
      case 4: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::BLANK; break;
      case 5: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME; break;
      case 6: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY; break;
      case 7: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY; break;
      case 8: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_STATS_SLEEP; break;
      case 9: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS; break;
      case 10: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::CLIPPING_COVER; break;
      case 11: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::TODO_LIST; break;
      case 12: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_CALENDAR_SLEEP; break;
      case 13: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_SUMMARY_SLEEP; break;
      case 14: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::COVER_PROGRESS; break;
      case 15: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM; break;
      default: SETTINGS.sleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::READING_SUMMARY_SLEEP; break;
    }
  };
  sleepSetting.enumStringValues = {
      I18N.get(StrId::STR_DARK), I18N.get(StrId::STR_LIGHT), I18N.get(StrId::STR_CUSTOM),
      I18N.get(StrId::STR_COVER), I18N.get(StrId::STR_NONE_OPT), I18N.get(StrId::STR_QUICK_RESUME),
      I18N.get(StrId::STR_PAGE_OVERLAY), "Cover + Overlay", "Reading Stats", "Minimal Stats", "Clipping + Cover"};
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_TODO_LIST));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_READING_CALENDAR_SLEEP));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_READING_SUMMARY_SLEEP));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_SLEEP_COVER_PROGRESS));
  sleepSetting.enumStringValues.push_back(I18N.get(StrId::STR_SLEEP_RANDOM));
}

inline bool isSleepComposerSetting(const SettingInfo& setting) {
  if (!setting.key) return false;
  return strcmp(setting.key, "sleepBackgroundElement") == 0 || strcmp(setting.key, "sleepOverlayAElement") == 0 ||
         strcmp(setting.key, "sleepOverlayBElement") == 0;
}

inline bool isSettingControlAvailableOnDevice(const SettingInfo& setting) {
  using SettingsControlAvailability::Control;
  Control control = Control::Common;
  switch (setting.nameId) {
    case StrId::STR_TOUCH_READER_CONTROLS: control = Control::TouchReaderControls; break;
    case StrId::STR_READER_SWIPE_UP_MENU: control = Control::TouchReaderGestures; break;
    case StrId::STR_READER_SWIPE_DOWN_FRONTLIGHT:
#if NOOIR_FRONTLIGHT_UI_ENABLED
      return BoardConfig::hasTouch() && Frontlight.present();
#else
      return false;
#endif
    case StrId::STR_FRONT_BTN_FOLLOW_ORIENTATION: control = Control::FrontButtonFollowOrientation; break;
    case StrId::STR_SUNLIGHT_FADING_FIX: control = Control::SunlightFadingFix; break;
    case StrId::STR_TILT_PAGE_TURN: control = Control::TiltPageTurn; break;
    default: break;
  }
  return SettingsControlAvailability::isAvailable(control, {BoardConfig::hasTouch(), halTiltSensor.isAvailable()});
}

// The base catalog is the persisted static model schema. Device UI and web
// views may filter this list, but serializers must not use those filtered
// views or capability-specific model fields disappear from settings.json.
inline const std::vector<SettingInfo>& getPersistedSettingsList() { return getBaseSettingsList(); }

template <typename Callback>
inline void forEachEffectiveSetting(const SdCardFontRegistry* registry, const std::vector<DictionaryEntry>* dictionaries,
                                    Callback&& callback, const bool includeInterfaceFontFamilies = true) {
  const auto& baseList = getBaseSettingsList();
  bool dictionaryInserted = false;

  for (const auto& base : baseList) {
    if (!isSettingControlAvailableOnDevice(base)) continue;
    if (dictionaries && !dictionaries->empty() && !dictionaryInserted && base.category == StrId::STR_CAT_CONTROLS) {
      callback(buildDictionarySetting(*dictionaries));
      dictionaryInserted = true;
    }

    if (base.nameId == StrId::STR_SLEEP_SCREEN) {
      SettingInfo effective = base;
      configureSleepSetting(effective);
      callback(effective);
    } else if (base.nameId == StrId::STR_FONT_FAMILY) {
      callback(buildFontFamilySetting(registry));
    } else if (base.nameId == StrId::STR_FONT_SIZE) {
      callback(buildReaderFontSizeSetting(registry));
    } else if (base.nameId == StrId::STR_INTERFACE_FONT) {
      if (includeInterfaceFontFamilies) callback(buildInterfaceFontSetting(registry));
    } else if (base.nameId == StrId::STR_DICTIONARY_FONT) {
      callback(buildDictionaryFontSetting());
    } else {
      callback(base);
    }
  }

  if (dictionaries && !dictionaries->empty() && !dictionaryInserted) {
    callback(buildDictionarySetting(*dictionaries));
  }
}

inline std::vector<SettingInfo> getSettingsList(const SdCardFontRegistry* registry = nullptr,
                                                const std::vector<DictionaryEntry>* dictionaries = nullptr,
                                                const bool includeInterfaceFontFamilies = true) {
  const auto& baseList = getBaseSettingsList();
  std::vector<SettingInfo> v;
  v.reserve(baseList.size() + ((dictionaries && !dictionaries->empty()) ? 1 : 0));
  forEachEffectiveSetting(registry, dictionaries, [&v](const SettingInfo& setting) { v.push_back(setting); },
                          includeInterfaceFontFamilies);
  return v;
}

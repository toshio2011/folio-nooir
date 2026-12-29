#include "CrossPointSettings.h"

#include <HalStorage.h>
#include <I18n.h>
#include <LanguageCache.h>
#include <Logging.h>
#include <ObfuscationUtils.h>
#include <PersistableStorePolicy.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <string>

#include "FontSelectionCompatibility.h"
#include "I18nKeys.h"
#include "MappedInputManager.h"
#include "SettingsList.h"
#include "fontIds.h"
#include "util/FolioLiteLayoutPolicy.h"
#include "util/HomeThemePolicy.h"
#include "util/RandomSleepPreferences.h"
#include "util/ReaderFontPreference.h"
#include "util/StatusBarEdgeOverride.h"

static_assert(FolioLiteLayoutPolicy::FOLIO_LAYOUT_GRID == CrossPointSettings::FOLIO_LAYOUT_GRID);
static_assert(FolioLiteLayoutPolicy::FOLIO_LAYOUT_THREE_COVERS == CrossPointSettings::FOLIO_LAYOUT_THREE_COVERS);
static_assert(FolioLiteLayoutPolicy::FOLIO_LAYOUT_THREE_COVER_CAROUSEL ==
              CrossPointSettings::FOLIO_LAYOUT_THREE_COVER_CAROUSEL);
static_assert(FolioLiteLayoutPolicy::FOLIO_LAYOUT_FIVE_COVER_CAROUSEL ==
              CrossPointSettings::FOLIO_LAYOUT_FIVE_COVER_CAROUSEL);
static_assert(FolioLiteLayoutPolicy::FOLIO_LAYOUT_SPINE == CrossPointSettings::FOLIO_LAYOUT_SPINE);
static_assert(FolioLiteLayoutPolicy::FOLIO_LAYOUT_TWO_ROW_SPINE == CrossPointSettings::FOLIO_LAYOUT_TWO_ROW_SPINE);
static_assert(CrossPointSettings::CAROUSEL_LAYOUT_THREE_COVER == 0);
static_assert(CrossPointSettings::CAROUSEL_LAYOUT_FIVE_COVER == 1);
static_assert(CrossPointSettings::FOLIO_LITE_LAYOUT_THREE_COVER_CAROUSEL == 0);
static_assert(CrossPointSettings::FOLIO_LITE_LAYOUT_FIVE_COVER_CAROUSEL == 1);
static_assert(CrossPointSettings::FOLIO_LITE_LAYOUT_SPINE == 2);
static_assert(CrossPointSettings::FOLIO_LITE_LAYOUT_TWO_ROW_SPINE == 3);
static_assert(CrossPointSettings::FOLIO_LITE_LAYOUT_THREE_ROW_SPINE == 4);

namespace {

// Stack buffer for "<key>_obf" key construction — avoids a std::string
// allocation per obfuscated setting on every save and load.
constexpr size_t OBF_KEY_BUF = 64;

// Null-terminated copy into a fixed-size settings field.
void copyToField(char* dest, const char* src, const size_t maxLen) {
  strncpy(dest, src, maxLen - 1);
  dest[maxLen - 1] = '\0';
}

constexpr const char* QUICK_ACTION_KEYS[QuickActions::SLOT_COUNT] = {
    "quickActionSlot1", "quickActionSlot2", "quickActionSlot3", "quickActionSlot4"};

constexpr std::array<uint8_t, QuickActions::SLOT_COUNT> QUICK_ACTION_DEFAULTS = {
    static_cast<uint8_t>(QuickActions::ActionId::ToggleBookmark),
    static_cast<uint8_t>(QuickActions::ActionId::Lookup),
    static_cast<uint8_t>(QuickActions::ActionId::ToggleDarkMode),
    static_cast<uint8_t>(QuickActions::ActionId::RefreshScreen),
};

uint8_t& quickActionField(CrossPointSettings& settings, const size_t slot) {
  switch (slot) {
    case 0:
      return settings.quickActionSlot1;
    case 1:
      return settings.quickActionSlot2;
    case 2:
      return settings.quickActionSlot3;
    default:
      return settings.quickActionSlot4;
  }
}

bool actionAlreadyUsed(const std::array<QuickActions::ActionId, QuickActions::SLOT_COUNT>& actions,
                       const size_t count, const QuickActions::ActionId action) {
  for (size_t i = 0; i < count; ++i) {
    if (actions[i] == action) return true;
  }
  return false;
}

}  // namespace

void CrossPointSettings::validateFrontButtonMapping(CrossPointSettings& settings) {
  const uint8_t mapping[] = {settings.frontButtonBack, settings.frontButtonConfirm, settings.frontButtonLeft,
                             settings.frontButtonRight};
  for (size_t i = 0; i < 4; i++) {
    for (size_t j = i + 1; j < 4; j++) {
      if (mapping[i] == mapping[j]) {
        settings.frontButtonBack = FRONT_HW_BACK;
        settings.frontButtonConfirm = FRONT_HW_CONFIRM;
        settings.frontButtonLeft = FRONT_HW_LEFT;
        settings.frontButtonRight = FRONT_HW_RIGHT;
        return;
      }
    }
  }
}

uint8_t CrossPointSettings::sleepTimeoutEnumToMinutes(const uint8_t legacyValue) {
  switch (legacyValue) {
    case SLEEP_1_MIN:
      return 1;
    case SLEEP_5_MIN:
      return 5;
    case SLEEP_15_MIN:
      return 15;
    case SLEEP_30_MIN:
      return 30;
    case SLEEP_10_MIN:
    default:
      return 10;
  }
}

bool CrossPointSettings::loadFromFile() {
  persistable::SettingsLoadReport report;
  const bool ok = PersistableStore<CrossPointSettings>::loadFromFile(&report);
  if (ok) {
    const bool uncertainCandidate = report.hasReadError() || report.hasIncompatibleCandidate();
    settingsRecoveryRequired = uncertainCandidate;
    if (report.selected > 0 || uncertainCandidate) {
      settingsRecoveryNoticePending = true;
      settingsRecoveryNoticeFailed = uncertainCandidate;
    }
    String recoveryMarker;
    if (Storage.readFileChecked("/.crosspoint/settings.recovery-in-progress", recoveryMarker, 128) ==
        HalStorageReadStatus::Success) {
      Storage.remove("/.crosspoint/settings.recovery-in-progress");
    }
    if (uncertainCandidate) {
      LOG_ERR("CPS", "settings_recovery=guarded source=%u uncertain_candidates=1",
              static_cast<unsigned>(report.selected));
    }
    return true;
  }

  // A missing set of candidates is normal on first boot. I/O failures,
  // unknown valid formats, and an interrupted earlier recovery stay guarded.
  String recoveryMarker;
  const auto markerStatus = Storage.readFileChecked("/.crosspoint/settings.recovery-in-progress", recoveryMarker, 128);
  const bool recoveryMarkerPresent = markerStatus == HalStorageReadStatus::Success;
  const bool recoveryMarkerUncertain = markerStatus == HalStorageReadStatus::Unavailable ||
                                       markerStatus == HalStorageReadStatus::IoError ||
                                       markerStatus == HalStorageReadStatus::TooLarge;
  settingsRecoveryRequired = report.anyExisting || report.hasReadError() || report.hasIncompatibleCandidate() ||
                             recoveryMarkerPresent || recoveryMarkerUncertain;

  if (report.confirmedCorruptionOnly() && (markerStatus == HalStorageReadStatus::NotFound ||
                                           markerStatus == HalStorageReadStatus::ParentMissing)) {
    JsonDocument defaults;
    toJson(defaults);
    if (PersistableStoreBase::recoverMalformedSettings(getFilePath(), defaults, report)) {
      persistable::SettingsLoadReport recoveredReport;
      if (PersistableStore<CrossPointSettings>::loadFromFile(&recoveredReport)) {
        settingsRecoveryRequired = false;
        settingsRecoveryNoticePending = true;
        LOG_INF("CPS", "settings_recovery=complete source=defaults");
        return true;
      }
      LOG_ERR("CPS", "settings_recovery=failed stage=loadback");
    }
  }

  if (settingsRecoveryRequired) {
    LOG_ERR("CPS", "settings_source=defaults save_guard=1 recovery_marker=%d storage_error=%d unknown=%d",
            recoveryMarkerPresent || recoveryMarkerUncertain, report.hasReadError(), report.hasIncompatibleCandidate());
    settingsRecoveryNoticePending = true;
    settingsRecoveryNoticeFailed = true;
  }
  return false;
}

const char* CrossPointSettings::consumeSettingsRecoveryNotice() {
  if (!settingsRecoveryNoticePending) return nullptr;
  settingsRecoveryNoticePending = false;
  if (settingsRecoveryNoticeFailed) return "Settings not repaired; saved data protected";
  return "Settings recovered; review saved options";
}

bool CrossPointSettings::saveToFile() const {
  if (settingsRecoveryRequired) {
    LOG_ERR("CPS", "settings_save=blocked reason=recovery_required");
    return false;
  }
  return PersistableStore<CrossPointSettings>::saveToFile();
}

void CrossPointSettings::markSettingsRecoveryRequired() {
  settingsRecoveryRequired = true;
  LOG_ERR("CPS", "settings_save=blocked reason=recovery_required");
}

void CrossPointSettings::acknowledgeSettingsRecovery() {
  settingsRecoveryRequired = false;
  LOG_INF("CPS", "settings_recovery=acknowledged");
}

void CrossPointSettings::toJson(JsonDocument& doc) const {
  const CrossPointSettings& s = *this;

  for (const auto& info : getPersistedSettingsList()) {
    if (!info.key) continue;
    // These two compatibility-aware enum fields are serialized explicitly
    // below so their raw legacy values never pass through visible-option
    // clamping.
    if (strcmp(info.key, "fontFamily") == 0 || strcmp(info.key, "dictionaryFontFamily") == 0 ||
        strcmp(info.key, "randomSleepOrder") == 0) continue;
    // Sleep screen is serialized below using a compatibility-preserving raw
    // mode value, independent of its compact UI index mapping.
    if (info.nameId == StrId::STR_SLEEP_SCREEN) continue;
    // Dynamic entries (KOReader etc.) are stored in their own files — skip.
    if (!info.valuePtr && !info.stringOffset) continue;

    if (info.stringOffset) {
      const char* strPtr = (const char*)&s + info.stringOffset;
      if (info.obfuscated) {
        char obfKey[OBF_KEY_BUF];
        snprintf(obfKey, sizeof(obfKey), "%s_obf", info.key);
        doc[obfKey] = obfuscation::obfuscateToBase64(strPtr);
      } else {
        doc[info.key] = strPtr;
      }
    } else {
      doc[info.key] = s.*(info.valuePtr);
    }
  }

  // Front button remap — managed by RemapFrontButtons sub-activity, not in SettingsList.
  doc["frontButtonBack"] = frontButtonBack;
  doc["frontButtonConfirm"] = frontButtonConfirm;
  doc["frontButtonLeft"] = frontButtonLeft;
  doc["frontButtonRight"] = frontButtonRight;
  doc["readerFrontButtonBack"] = readerFrontButtonBack;
  doc["readerFrontButtonConfirm"] = readerFrontButtonConfirm;
  doc["readerFrontButtonLeft"] = readerFrontButtonLeft;
  doc["readerFrontButtonRight"] = readerFrontButtonRight;
  doc["bluetoothEnabled"] = bluetoothEnabled;
  doc["bluetoothNoDeviceTimeoutSeconds"] = bluetoothNoDeviceTimeoutSeconds;
  doc["bleControllerPreset"] = bleControllerPreset;
  doc["bleMappingProfileId"] = bleMappingProfileId;
  JsonArray bleMap = doc["bleKeyMap"].to<JsonArray>();
  for (const auto& entry : bleKeyMap) {
    if (!bleinput::mapping::entryIsValid(entry)) continue;
    JsonObject item = bleMap.add<JsonObject>();
    item["k"] = entry.keyKind;
    item["v"] = entry.keyValue;
    if (entry.actionType == bleinput::mapping::kShortcutAction) {
      // Older firmware sees b=0xFF and safely skips this new mapping instead
      // of treating a shortcut index as a physical button.
      item["t"] = bleinput::mapping::kShortcutAction;
      item["a"] = entry.shortcut;
    } else {
      item["b"] = entry.button;
    }
    if (entry.signatureCount > 1 && entry.signatureCount <= BLE_SIGNATURE_MAX_EVENTS) {
      JsonArray signature = item["s"].to<JsonArray>();
      for (uint8_t i = 0; i < entry.signatureCount; ++i) signature.add(entry.signature[i]);
    }
    if (entry.inputLabel[0]) item["n"] = entry.inputLabel;
  }
  // Stable ID is additive; preserve numeric enum values for older firmware.
  doc["fontFamily"] = reader_font_preference::legacyFamilyForStableId(readerFontFamilyId, fontFamily);
  doc["readerFontFamilyId"] = reader_font_preference::safeFamilyId(readerFontFamilyId, fontFamily, sdFontFamilyName);
  doc["fontSizePt"] = fontSizePt;
  doc["fontSize"] = reader_font_preference::legacyIndexFromPointSize(fontSizePt);
  doc["autoPageTurnOption"] = autoPageTurnOption;
  // SD card font family name — not in SettingsList, save manually
  if (sdFontFamilyName[0] != '\0') {
    doc["sdFontFamilyName"] = sdFontFamilyName;
  }
  if (uiFontFamilyName[0] != '\0') {
    doc["uiFontFamilyName"] = uiFontFamilyName;
  }
  // Dictionary folder name — uses dynamic getter/setter in SettingsList, save manually
  if (dictionaryName[0] != '\0') {
    doc["dictionaryName"] = dictionaryName;
  }
  // Sleep screen uses a UI index map so the legacy Cover + Custom option can
  // be hidden without renumbering the persisted modes.
  doc["sleepScreen"] = sleepScreen;
  RandomSleepPool::writePreferences(doc, randomSleepModeMask, randomSleepOrder);
  doc["dictionaryFontFamily"] = dictionaryFontFamily;
  doc["dictionaryFontSize"] = dictionaryFontSize;
  doc["quickActionSlot1"] = quickActionSlot1;
  doc["quickActionSlot2"] = quickActionSlot2;
  doc["quickActionSlot3"] = quickActionSlot3;
  doc["quickActionSlot4"] = quickActionSlot4;
  doc["xtcReadingDirection"] = xtcReadingDirection;
  doc["xtcPageFitMode"] = xtcPageFitMode;
  doc["statusBarLayoutEnabled"] = statusBarLayoutEnabled;
  doc["statusBarLayoutConfigured"] = statusBarLayoutConfigured;
  JsonArray statusBarSlots = doc["statusBarLayoutSlots"].to<JsonArray>();
  for (const uint32_t slot : statusBarLayoutSlots) statusBarSlots.add(slot);

  // Locale code and cache generation are stable across enum reorders and pack updates.
  doc["language"] = language_cache::validCode(languageCode) ? languageCode : "EN";
  doc["languageCacheGeneration"] = languageCacheGeneration;
  // Sleep modes 8+ were simplified in Folio Nooir 1.5.2. Keep a small
  // layout marker so settings written by this firmware are not mistaken for
  // legacy values during the next boot.
  doc["sleepModeLayoutVersion"] = 1;
}

bool CrossPointSettings::fromJson(JsonVariantConst doc) {
  return fromJsonForProfile(doc, false);
}

bool CrossPointSettings::fromJsonForProfile(JsonVariantConst doc, const bool preserveMissingManualFields) {
  CrossPointSettings& s = *this;
  bool needsResave = false;
  const bool currentSleepModeLayout = (doc["sleepModeLayoutVersion"] | (uint8_t)0) == 1;

  auto clamp = [](uint8_t val, uint8_t maxVal, uint8_t def) -> uint8_t { return val < maxVal ? val : def; };

  for (const auto& info : getPersistedSettingsList()) {
    if (!info.key) continue;
    // Load these compatibility-aware enum fields explicitly below, preserving
    // legacy reader=1 and dictionary=2 values without visible-index clamping.
    if (strcmp(info.key, "fontFamily") == 0 || strcmp(info.key, "dictionaryFontFamily") == 0) continue;
    // This field has legacy mode migration and validation handled explicitly
    // below; the device UI descriptor is not its persistence schema.
    if (info.nameId == StrId::STR_SLEEP_SCREEN) continue;
    // Dynamic entries (KOReader etc.) are stored in their own files — skip.
    if (!info.valuePtr && !info.stringOffset) continue;

    if (info.stringOffset) {
      // destPtr starts out holding the struct-initializer default; it stays that
      // way unless the document actually carries a value for this key.
      char* destPtr = (char*)&s + info.stringOffset;
      if (info.stringMaxLen == 0) {
        LOG_ERR("CPS", "Misconfigured SettingInfo: stringMaxLen is 0 for key '%s'", info.key);
        destPtr[0] = '\0';
        needsResave = true;
        continue;
      }

      bool loaded = false;
      if (info.obfuscated) {
        char obfKey[OBF_KEY_BUF];
        snprintf(obfKey, sizeof(obfKey), "%s_obf", info.key);
        bool ok = false;
        const std::string decoded = obfuscation::deobfuscateFromBase64(doc[obfKey] | "", &ok);
        if (ok && !decoded.empty()) {
          copyToField(destPtr, decoded.c_str(), info.stringMaxLen);
          loaded = true;
        }
      }
      if (!loaded) {
        // Read as const char*, never `| std::string(...)`: ArduinoJson's
        // std::string converter drags a per-TU copy of the serializer into
        // flash. See the note in PersistableStore.h.
        const char* raw = doc[info.key].is<const char*>() ? doc[info.key].as<const char*>() : nullptr;
        if (raw) {
          // Obfuscated field recovered from a legacy plaintext value -> resave.
          if (info.obfuscated && strcmp(raw, destPtr) != 0) needsResave = true;
          copyToField(destPtr, raw, info.stringMaxLen);
        }
      }
    } else {
      const uint8_t fieldDefault = s.*(info.valuePtr);  // struct-initializer default, read before we overwrite it
      uint8_t v = doc[info.key] | fieldDefault;
      // Older Folio Nooir builds exposed two cover/overlay variants. Collapse
      // both legacy values into the single current Cover + Overlay mode. The
      // marker keeps new values stable across subsequent boots.
      if (info.key && strcmp(info.key, "sleepScreen") == 0 && !currentSleepModeLayout) {
        const uint8_t legacyValue = v;
        if (legacyValue == 8 || legacyValue == 9) {
          v = COVER_OVERLAY;
        } else if (legacyValue == 10) {
          v = READING_STATS_SLEEP;
        } else if (legacyValue == 11) {
          v = MINIMAL_STATS;
        } else if (legacyValue == 12) {
          v = CLIPPING_COVER;
        }
        if (v != legacyValue) needsResave = true;
      }
      if (info.type == SettingType::ENUM) {
        const auto optionCount = info.enumStringValues.empty() ? info.enumValues.size() : info.enumStringValues.size();
        v = clamp(v, (uint8_t)optionCount, fieldDefault);
      } else if (info.type == SettingType::TOGGLE) {
        v = clamp(v, (uint8_t)2, fieldDefault);
      } else if (info.type == SettingType::VALUE) {
        if (v < info.valueRange.min)
          v = info.valueRange.min;
        else if (v > info.valueRange.max)
          v = info.valueRange.max;
      }
      s.*(info.valuePtr) = v;
    }
  }

  // The former Carousel theme stored its visible 3/5 choice in carouselLayout;
  // the neighboring Recent/Finished keys belong to the main Folio theme and
  // must not be used to initialize or overwrite those preferences. The old
  // Carousel settings had no Lite-specific keys; keep their standalone page
  // on the appended theme ID. Current Lite profiles retain value 5 and their
  // independent saved layout preferences.
  const bool liteRecentLayoutMissing = doc["liteRecentBookLayout"].isNull();
  const bool liteFinishedLayoutMissing = doc["liteFinishedBookLayout"].isNull();
  const bool hasCarouselLayout = !doc["carouselLayout"].isNull();
  const bool legacyStandaloneCarousel =
      HomeThemePolicy::restoreLegacyStandaloneCarousel(
          s.uiTheme, UI_THEME::FOLIO_NOOIR_LITE, hasCarouselLayout,
          !liteRecentLayoutMissing, !liteFinishedLayoutMissing);
  if (legacyStandaloneCarousel) {
    s.uiTheme = UI_THEME::CAROUSEL;
    needsResave = true;
  } else {
    const auto legacyLiteLayoutMigration = HomeThemePolicy::migrateLegacyCarouselLayout(
        s.uiTheme, UI_THEME::FOLIO_NOOIR_LITE, s.carouselLayout, hasCarouselLayout, !liteRecentLayoutMissing,
        s.liteRecentBookLayout, !liteFinishedLayoutMissing, s.liteFinishedBookLayout, CAROUSEL_LAYOUT_THREE_COVER,
        FOLIO_LITE_LAYOUT_THREE_COVER_CAROUSEL, FOLIO_LITE_LAYOUT_FIVE_COVER_CAROUSEL);
    if (legacyLiteLayoutMigration.applied) {
      s.liteRecentBookLayout = legacyLiteLayoutMigration.recentLayout;
      s.liteFinishedBookLayout = legacyLiteLayoutMigration.finishedLayout;
      needsResave = true;
    }
  }
  if (doc["liteRecentBookLayout"].isNull()) {
    liteRecentBookLayout = uiTheme != UI_THEME::FOLIO_NOOIR_LITE
                               ? FOLIO_LITE_LAYOUT_FIVE_COVER_CAROUSEL
                           : FolioLiteLayoutPolicy::fromFolioLayout(recentBookLayout);
    needsResave = true;
  }
  if (doc["liteFinishedBookLayout"].isNull()) {
    liteFinishedBookLayout = uiTheme != UI_THEME::FOLIO_NOOIR_LITE
                                 ? FOLIO_LITE_LAYOUT_FIVE_COVER_CAROUSEL
                             : FolioLiteLayoutPolicy::fromFolioLayout(finishedBookLayout);
    needsResave = true;
  }

  const auto sleepComposerValues = normalizeSleepComposerSettings(
      s.sleepBackgroundElement, s.sleepOverlayAElement, s.sleepOverlayBElement);
  s.sleepBackgroundElement = sleepComposerValues.background;
  s.sleepOverlayAElement = sleepComposerValues.overlayA;
  s.sleepOverlayBElement = sleepComposerValues.overlayB;

  // Profiles created before the visual fields existed receive the 1.6.4
  // presentation defaults. This keeps each old profile independent from the
  // profile that happened to be active immediately before it was selected.
  if (preserveMissingManualFields) {
    if (doc["coverProgressStyle"].isNull()) coverProgressStyle = COVER_PROGRESS_BOOKMARK;
    if (doc["spineDecorationStyle"].isNull()) spineDecorationStyle = SPINE_DECORATION_BALANCED;
    if (doc["spineAppearanceMode"].isNull()) spineAppearanceMode = SPINE_APPEARANCE_ALL_SPINES;
    if (doc["spineFinishStyle"].isNull()) spineFinishStyle = SPINE_FINISH_WHITE;
    if (doc["featuredShowCover"].isNull()) featuredShowCover = 1;
    if (doc["featuredShowAuthor"].isNull()) featuredShowAuthor = 1;
    if (doc["featuredShowSynopsis"].isNull()) featuredShowSynopsis = 1;
    if (doc["featuredShowStatus"].isNull()) featuredShowStatus = 1;
    if (doc["featuredShowProgress"].isNull()) featuredShowProgress = 1;
    if (doc["featuredShowStartedDate"].isNull()) featuredShowStartedDate = 0;
    if (doc["featuredShowFinishedDate"].isNull()) featuredShowFinishedDate = 0;
    if (doc["featuredShowReadingTime"].isNull()) featuredShowReadingTime = 1;
    if (doc["featuredShowSessions"].isNull()) featuredShowSessions = 1;
  }

  // File Type restores the compact 1.6.4 Featured badge. Missing profile or
  // settings keys always migrate to visible, even when applying an older
  // profile over a device where the current value had been turned off.
  const auto storedFeaturedFileType = doc["featuredShowFileType"];
  if (storedFeaturedFileType.isNull()) {
    featuredShowFileType = 1;
    needsResave = true;
  } else if (storedFeaturedFileType.is<bool>()) {
    featuredShowFileType = storedFeaturedFileType.as<bool>() ? 1 : 0;
  } else if (storedFeaturedFileType.is<int>()) {
    const int value = storedFeaturedFileType.as<int>();
    if (value == 0 || value == 1) {
      featuredShowFileType = static_cast<uint8_t>(value);
    } else {
      featuredShowFileType = 1;
      needsResave = true;
    }
  } else {
    featuredShowFileType = 1;
    needsResave = true;
  }

  const auto hasInvalidInteger = [&doc](const char* key, const int minimum, const int maximum) {
    if (doc[key].isNull()) return false;
    if (!doc[key].is<int>()) return true;
    const int value = doc[key].as<int>();
    return value < minimum || value > maximum;
  };
  if (hasInvalidInteger("coverProgressStyle", 0, COVER_PROGRESS_STYLE_COUNT - 1)) {
    coverProgressStyle = COVER_PROGRESS_BOOKMARK;
    needsResave = true;
  }
  if (hasInvalidInteger("spineDecorationStyle", 0, SPINE_DECORATION_STYLE_COUNT - 1)) {
    spineDecorationStyle = SPINE_DECORATION_BALANCED;
    needsResave = true;
  }
  if (hasInvalidInteger("spineAppearanceMode", 0, SPINE_APPEARANCE_MODE_COUNT - 1)) {
    spineAppearanceMode = SPINE_APPEARANCE_ALL_SPINES;
    needsResave = true;
  }
  if (hasInvalidInteger("spineFinishStyle", 0, SPINE_FINISH_STYLE_COUNT - 1)) {
    spineFinishStyle = SPINE_FINISH_WHITE;
    needsResave = true;
  }
  const auto validateFeaturedToggle = [&hasInvalidInteger, &needsResave](const char* key, uint8_t& value,
                                                                         const uint8_t fallback) {
    if (hasInvalidInteger(key, 0, 1)) {
      value = fallback;
      needsResave = true;
    }
  };
  validateFeaturedToggle("featuredShowCover", featuredShowCover, 1);
  validateFeaturedToggle("featuredShowAuthor", featuredShowAuthor, 1);
  validateFeaturedToggle("featuredShowSynopsis", featuredShowSynopsis, 1);
  validateFeaturedToggle("featuredShowStatus", featuredShowStatus, 1);
  validateFeaturedToggle("featuredShowProgress", featuredShowProgress, 1);
  validateFeaturedToggle("featuredShowStartedDate", featuredShowStartedDate, 0);
  validateFeaturedToggle("featuredShowFinishedDate", featuredShowFinishedDate, 0);
  validateFeaturedToggle("featuredShowReadingTime", featuredShowReadingTime, 1);
  validateFeaturedToggle("featuredShowSessions", featuredShowSessions, 1);

  // Sleep screen is dynamically presented to hide the legacy Cover + Custom
  // option, so load its persisted value explicitly. Keep the old 8+ migration
  // for settings files written before the current sleep-mode layout marker.
  uint8_t loadedSleepScreen = doc["sleepScreen"] | s.sleepScreen;
  if (!currentSleepModeLayout) {
    const uint8_t legacyValue = loadedSleepScreen;
    if (legacyValue == 8 || legacyValue == 9) {
      loadedSleepScreen = COVER_OVERLAY;
    } else if (legacyValue == 10) {
      loadedSleepScreen = READING_STATS_SLEEP;
    } else if (legacyValue == 11) {
      loadedSleepScreen = MINIMAL_STATS;
    } else if (legacyValue == 12) {
      loadedSleepScreen = CLIPPING_COVER;
    }
    if (loadedSleepScreen != legacyValue) needsResave = true;
  }
  if (loadedSleepScreen == COVER_CUSTOM) {
    loadedSleepScreen = COVER;
    needsResave = true;
  }
  if (loadedSleepScreen >= SLEEP_SCREEN_MODE_COUNT) {
    loadedSleepScreen = DARK;
    needsResave = true;
  }
  s.sleepScreen = loadedSleepScreen;

  // Existing settings without the pool keys retain the full old Random pool
  // and Random ordering. New installs never load a settings document and keep
  // the struct's compact Cover + Custom / Shuffle defaults.
  needsResave = RandomSleepPool::readPreferences(doc, s.randomSleepModeMask, s.randomSleepOrder,
                                                 preserveMissingManualFields) || needsResave;

  if (!currentSleepModeLayout) needsResave = true;

  // Persist the explicit default values when an older settings file first
  // receives the independent Folio layout options. Missing keys already use
  // the struct defaults above; this only ensures the migration is durable.
  if (doc["recentBookLayout"].isNull() || doc["finishedBookLayout"].isNull() || doc["carouselLayout"].isNull())
    needsResave = true;

  if (doc["sleepTimeoutMinutes"].isNull() && !doc["sleepTimeout"].isNull()) {
    const uint8_t legacyValue =
        clamp(doc["sleepTimeout"] | (uint8_t)SLEEP_10_MIN, SLEEP_TIMEOUT_COUNT, (uint8_t)SLEEP_10_MIN);
    sleepTimeoutMinutes = sleepTimeoutEnumToMinutes(legacyValue);
    needsResave = true;
  }
  // Front button remap — managed by RemapFrontButtons sub-activity, not in SettingsList.
  frontButtonBack = clamp(doc["frontButtonBack"] |
                              (preserveMissingManualFields ? s.frontButtonBack : (uint8_t)FRONT_HW_BACK),
                          FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_BACK);
  frontButtonConfirm =
      clamp(doc["frontButtonConfirm"] |
                (preserveMissingManualFields ? s.frontButtonConfirm : (uint8_t)FRONT_HW_CONFIRM),
            FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_CONFIRM);
  frontButtonLeft = clamp(doc["frontButtonLeft"] |
                              (preserveMissingManualFields ? s.frontButtonLeft : (uint8_t)FRONT_HW_LEFT),
                          FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_LEFT);
  frontButtonRight = clamp(doc["frontButtonRight"] |
                               (preserveMissingManualFields ? s.frontButtonRight : (uint8_t)FRONT_HW_RIGHT),
                           FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_RIGHT);
  validateFrontButtonMapping(s);

  readerFrontButtonBack =
      clamp(doc["readerFrontButtonBack"] |
                (preserveMissingManualFields ? s.readerFrontButtonBack : (uint8_t)FRONT_HW_BACK),
            FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_BACK);
  readerFrontButtonConfirm =
      clamp(doc["readerFrontButtonConfirm"] |
                (preserveMissingManualFields ? s.readerFrontButtonConfirm : (uint8_t)FRONT_HW_CONFIRM),
            FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_CONFIRM);
  readerFrontButtonLeft =
      clamp(doc["readerFrontButtonLeft"] |
                (preserveMissingManualFields ? s.readerFrontButtonLeft : (uint8_t)FRONT_HW_LEFT),
            FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_LEFT);
  readerFrontButtonRight =
      clamp(doc["readerFrontButtonRight"] |
                (preserveMissingManualFields ? s.readerFrontButtonRight : (uint8_t)FRONT_HW_RIGHT),
            FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_RIGHT);
  // Reuse the same duplicate protection for the reader mapping without
  // changing the user's global/home mapping.
  const uint8_t readerMapping[] = {readerFrontButtonBack, readerFrontButtonConfirm, readerFrontButtonLeft,
                                   readerFrontButtonRight};
  bool duplicateReaderMapping = false;
  for (size_t i = 0; i < 4 && !duplicateReaderMapping; ++i) {
    for (size_t j = i + 1; j < 4; ++j) {
      if (readerMapping[i] == readerMapping[j]) {
        duplicateReaderMapping = true;
        break;
      }
    }
  }
  if (duplicateReaderMapping) {
    readerFrontButtonBack = FRONT_HW_BACK;
    readerFrontButtonConfirm = FRONT_HW_CONFIRM;
    readerFrontButtonLeft = FRONT_HW_LEFT;
    readerFrontButtonRight = FRONT_HW_RIGHT;
    needsResave = true;
  }

  bluetoothEnabled = clamp(doc["bluetoothEnabled"] |
                               (preserveMissingManualFields ? s.bluetoothEnabled : (uint8_t)0),
                           2, 0);
  const uint16_t storedNoDeviceTimeout =
      doc["bluetoothNoDeviceTimeoutSeconds"] |
      (preserveMissingManualFields ? s.bluetoothNoDeviceTimeoutSeconds : BLE_NO_DEVICE_TIMEOUT_DEFAULT_SECONDS);
  if (storedNoDeviceTimeout == 0 || storedNoDeviceTimeout == 30 || storedNoDeviceTimeout == 60 ||
      storedNoDeviceTimeout == 90) {
    bluetoothNoDeviceTimeoutSeconds = storedNoDeviceTimeout;
  } else {
    bluetoothNoDeviceTimeoutSeconds = BLE_NO_DEVICE_TIMEOUT_DEFAULT_SECONDS;
    needsResave = true;
  }
  bleControllerPreset = clamp(doc["bleControllerPreset"] |
                                  (preserveMissingManualFields ? s.bleControllerPreset
                                                               : BLE_CONTROLLER_PRESET_GENERIC),
                              BLE_CONTROLLER_PRESET_YISER_J6_RING + 1, BLE_CONTROLLER_PRESET_GENERIC);
  bleMappingProfileId = doc["bleMappingProfileId"] | s.bleMappingProfileId;
  JsonArrayConst storedBleMap = doc["bleKeyMap"];
  if (!storedBleMap.isNull()) {
    for (auto& entry : bleKeyMap) entry = BleKeyMapEntry{};
    uint8_t slot = 0;
    for (JsonObjectConst item : storedBleMap) {
      if (slot >= BLE_MAP_CAPACITY) break;
      bleinput::mapping::PersistedEntry persisted{};
      persisted.keyKind = item["k"] | (uint8_t)0xFF;
      persisted.keyValue = item["v"] | (uint8_t)0;
      persisted.button = item["b"] | (uint8_t)0xFF;
      persisted.actionType = item["t"] | (uint8_t)0xFF;
      persisted.shortcut = item["a"] | (uint8_t)0xFF;
      if (!bleinput::mapping::validIdentity(persisted.keyKind, persisted.keyValue) ||
          (persisted.actionType != 0xFF && persisted.actionType != bleinput::mapping::kButtonAction &&
           persisted.actionType != bleinput::mapping::kShortcutAction)) {
        needsResave = true;
        continue;
      }
      JsonArrayConst signature = item["s"];
      if (!signature.isNull()) {
        uint8_t count = 0;
        bool valid = true;
        for (JsonVariantConst encoded : signature) {
          if (count >= BLE_SIGNATURE_MAX_EVENTS) {
            valid = false;
            break;
          }
          const uint16_t value = encoded | (uint16_t)0xFFFF;
          if (value == 0xFFFF ||
              !bleinput::mapping::validIdentity(static_cast<uint8_t>(value >> 8), static_cast<uint8_t>(value))) {
            valid = false;
            break;
          }
          persisted.signature[count++] = value;
        }
        if (!valid || count < 2 || ((persisted.signature[0] >> 8) != persisted.keyKind) ||
            ((persisted.signature[0] & 0xFF) != persisted.keyValue)) {
          needsResave = true;
          continue;
        }
        persisted.signatureCount = count;
      }
      if (!bleinput::mapping::fromPersisted(persisted, bleKeyMap[slot])) {
        needsResave = true;
        continue;
      }
      const char* inputLabel = item["n"] | "";
      if (!bleinput::mapping::setInputLabel(bleKeyMap[slot], inputLabel)) {
        bleKeyMap[slot] = BleKeyMapEntry{};
        needsResave = true;
        continue;
      }
      slot++;
    }
  } else if (!preserveMissingManualFields) {
    for (auto& entry : bleKeyMap) entry = BleKeyMapEntry{};
  }

  // Font family — uses dynamic getter/setter in SettingsList so the generic loop skips it.
  const uint8_t storedFontFamily = doc["fontFamily"] |
                                   (preserveMissingManualFields ? s.fontFamily : (uint8_t)0);
  // Keep the legacy Noto Sans enum value in storage so rollback to older
  // firmware can restore the user's original preference.
  fontFamily = clamp(storedFontFamily, FONT_FAMILY_COUNT, NOTOSERIF);
  if (hasInvalidInteger("autoPageTurnOption", 0, 4)) {
    autoPageTurnOption = 0;
    needsResave = true;
  } else if (!doc["autoPageTurnOption"].isNull()) {
    autoPageTurnOption = doc["autoPageTurnOption"].as<uint8_t>();
  } else if (!preserveMissingManualFields) {
    autoPageTurnOption = 0;
  }
  // SD card/interface font family names — not in SettingsList, load manually.
  // Older schema-1 profiles may omit these fields; keep the current selection
  // in that compatibility case.  Current RC1-shaped profiles retain the
  // original default-on-absence behavior for exact round-trip compatibility.
  if (!preserveMissingManualFields || !doc["sdFontFamilyName"].isNull()) {
    const char* sfn = doc["sdFontFamilyName"] | "";
    strncpy(sdFontFamilyName, sfn, sizeof(sdFontFamilyName) - 1);
    sdFontFamilyName[sizeof(sdFontFamilyName) - 1] = '\0';
  }
  if (!preserveMissingManualFields || !doc["uiFontFamilyName"].isNull()) {
    copyToField(uiFontFamilyName, doc["uiFontFamilyName"] | "", sizeof(uiFontFamilyName));
  }
  if (storedFontFamily == LEGACY_OPENDYSLEXIC && sdFontFamilyName[0] == '\0') {
    fontFamily = NOTOSERIF;
    strncpy(sdFontFamilyName, "OpenDyslexic", sizeof(sdFontFamilyName) - 1);
    sdFontFamilyName[sizeof(sdFontFamilyName) - 1] = '\0';
    needsResave = true;
  } else if (storedFontFamily >= FONT_FAMILY_COUNT) {
    needsResave = true;
  }

  const JsonVariantConst storedFamilyId = doc["readerFontFamilyId"];
  if (!storedFamilyId.isNull()) {
    const char* requested = storedFamilyId.is<const char*>() ? storedFamilyId.as<const char*>() : "";
    const char* safeId = reader_font_preference::safeFamilyId(requested, storedFontFamily, sdFontFamilyName);
    strncpy(readerFontFamilyId, safeId, sizeof(readerFontFamilyId) - 1);
    readerFontFamilyId[sizeof(readerFontFamilyId) - 1] = '\0';
    if (!reader_font_preference::isKnownFamilyId(requested)) needsResave = true;
  } else if (!preserveMissingManualFields) {
    const char* migrated = reader_font_preference::familyIdFromLegacy(storedFontFamily, sdFontFamilyName);
    strncpy(readerFontFamilyId, migrated, sizeof(readerFontFamilyId) - 1);
    readerFontFamilyId[sizeof(readerFontFamilyId) - 1] = '\0';
    needsResave = true;
  }
  const JsonVariantConst storedPointSize = doc["fontSizePt"];
  if (!storedPointSize.isNull()) {
    const uint8_t requested = storedPointSize.is<uint8_t>() ? storedPointSize.as<uint8_t>() : 0;
    fontSizePt = reader_font_preference::isPointSizeSupported(requested)
                     ? requested
                     : reader_font_preference::pointSizeFromLegacyIndex(fontSize);
    if (requested != fontSizePt) needsResave = true;
    fontSize = reader_font_preference::legacyIndexFromPointSize(fontSizePt);
  } else if (!preserveMissingManualFields) {
    fontSizePt = reader_font_preference::pointSizeFromLegacyIndex(fontSize);
    needsResave = true;
  }
  // Dictionary folder name — uses dynamic getter/setter in SettingsList, load manually
  if (!preserveMissingManualFields || !doc["dictionaryName"].isNull()) {
    copyToField(dictionaryName, doc["dictionaryName"] | "", sizeof(dictionaryName));
  }
  dictionaryFontFamily = clamp(doc["dictionaryFontFamily"] |
                                   (preserveMissingManualFields ? s.dictionaryFontFamily
                                                                 : static_cast<uint8_t>(DICT_USE_READER)),
                               DICT_FONT_FAMILY_COUNT, DICT_USE_READER);
  dictionaryFontSize = clamp(doc["dictionaryFontSize"] |
                                 (preserveMissingManualFields ? s.dictionaryFontSize : static_cast<uint8_t>(MEDIUM)),
                             FONT_SIZE_COUNT, MEDIUM);

  // Quick Actions were added after the existing settings format. Keep the
  // file version unchanged: absent keys use the designed defaults, while
  // malformed/duplicate values are normalised to a safe unique slot set.
  std::array<QuickActions::ActionId, QuickActions::SLOT_COUNT> loadedQuickActions{};
  for (size_t i = 0; i < QuickActions::SLOT_COUNT; ++i) {
    const uint16_t defaultAction = preserveMissingManualFields
                                       ? static_cast<uint16_t>(quickActionField(s, i))
                                       : static_cast<uint16_t>(QUICK_ACTION_DEFAULTS[i]);
    const uint16_t raw = doc[QUICK_ACTION_KEYS[i]] | defaultAction;
    QuickActions::ActionId action = QuickActions::ActionId::None;
    if (raw <= 0xFF && (raw == static_cast<uint8_t>(QuickActions::ActionId::None) ||
                        QuickActions::isKnown(static_cast<QuickActions::ActionId>(raw)))) {
      action = static_cast<QuickActions::ActionId>(raw);
    } else {
      action = static_cast<QuickActions::ActionId>(QUICK_ACTION_DEFAULTS[i]);
      needsResave = true;
    }
    if (action != QuickActions::ActionId::None && actionAlreadyUsed(loadedQuickActions, i, action)) {
      action = QuickActions::ActionId::None;
      needsResave = true;
    }
    loadedQuickActions[i] = action;
    quickActionField(s, i) = static_cast<uint8_t>(action);
  }
  QuickActions::loadSlots(loadedQuickActions);

  // Line spacing was historically stored as the enum 0=Tight, 1=Normal,
  // 2=Wide. The public key remains "lineSpacing" for compatibility, while
  // the value is now a precise percentage.
  const bool lineSpacingMissing = doc["lineSpacing"].isNull();
  const uint16_t storedLineSpacing = doc["lineSpacing"] |
                                     (preserveMissingManualFields && lineSpacingMissing
                                          ? static_cast<uint16_t>(lineSpacingPercent)
                                          : static_cast<uint16_t>(LINE_SPACING_DEFAULT_PERCENT));
  if (preserveMissingManualFields && lineSpacingMissing) {
    // The precise line-spacing field was introduced after older profiles;
    // preserve the current percentage when neither representation exists.
  } else if (storedLineSpacing <= WIDE) {
    static constexpr uint8_t LEGACY_LINE_SPACING[] = {95, 100, 110};
    lineSpacingPercent = LEGACY_LINE_SPACING[storedLineSpacing];
    needsResave = true;
  } else {
    lineSpacingPercent = static_cast<uint8_t>(
        std::clamp<uint16_t>(storedLineSpacing, LINE_SPACING_MIN_PERCENT, LINE_SPACING_MAX_PERCENT));
  }

  // Language identity remains a stable code; downloaded catalogs may not have an enum value.
  if (doc["language"].is<const char*>()) {
    const char* code = doc["language"].as<const char*>();
    if (language_cache::validCode(code)) {
      copyToField(languageCode, code, sizeof(languageCode));
      for (char* c = languageCode; *c; ++c)
        if (*c >= 'a' && *c <= 'z') *c = static_cast<char>(*c - ('a' - 'A'));
      language = static_cast<uint8_t>(I18n::languageFromCode(languageCode));
    } else {
      std::strcpy(languageCode, "EN");
      language = 0;
      needsResave = true;
    }
  } else if (doc["language"].is<uint8_t>()) {
    const uint8_t legacyLanguage = doc["language"].as<uint8_t>();
    language = legacyLanguage < getLanguageCount() ? legacyLanguage : 0;
    copyToField(languageCode, LANGUAGE_CODES[language], sizeof(languageCode));
    needsResave = true;
  }
  if (doc["languageCacheGeneration"].is<uint64_t>()) {
    languageCacheGeneration = doc["languageCacheGeneration"].as<uint64_t>();
  } else if (!doc["languageCacheGeneration"].isNull()) {
    languageCacheGeneration = 0;
    needsResave = true;
  }

  // Optional MangaNooir reader preferences use stable integer values. Older
  // settings and profiles omit them, so settings loads retain their designed
  // left-to-right/fit defaults while applying an older profile keeps the
  // current reader preference. Invalid values are normalized and migrated.
  const auto loadXtcPreference = [&doc, &needsResave, preserveMissingManualFields](
                                    const char* key, const uint8_t current, const uint8_t defaultValue,
                                    const uint8_t optionCount,
                                    const auto normalizer, const auto missingValue) -> uint8_t {
    const JsonVariantConst stored = doc[key];
    if (stored.isNull()) {
      if (!preserveMissingManualFields) needsResave = true;
      return missingValue(preserveMissingManualFields, current);
    }
    if (!stored.is<int>()) {
      needsResave = true;
      return defaultValue;
    }
    const int value = stored.as<int>();
    if (value < 0 || value >= optionCount) {
      needsResave = true;
      return defaultValue;
    }
    return normalizer(value);
  };
  xtcReadingDirection = loadXtcPreference("xtcReadingDirection", xtcReadingDirection, XTC_LEFT_TO_RIGHT,
                                          XTC_READING_DIRECTION_COUNT, normalizeXtcReadingDirection,
                                          missingXtcReadingDirection);
  xtcPageFitMode = loadXtcPreference("xtcPageFitMode", xtcPageFitMode, XTC_FIT_CONTAIN, XTC_PAGE_FIT_MODE_COUNT,
                                     normalizeXtcPageFitMode, missingXtcPageFitMode);
  const auto loadCbzPreference = [&](const char* key, uint8_t& value, const uint8_t maximum) {
    const JsonVariantConst stored = doc[key];
    if (stored.isNull()) {
      if (!preserveMissingManualFields) value = 0;
      return;
    }
    if (hasInvalidInteger(key, 0, maximum - 1)) {
      value = 0;
      needsResave = true;
    } else {
      value = stored.as<uint8_t>();
    }
  };
  loadCbzPreference("cbzViewMode", cbzViewMode, CBZ_VIEW_MODE_COUNT);
  loadCbzPreference("cbzZoomLevel", cbzZoomLevel, 5);
  loadCbzPreference("cbzReadingDirection", cbzReadingDirection, 2);

  const auto loadStatusBarLayoutFlag = [&](const char* key, uint8_t& value) {
    const JsonVariantConst stored = doc[key];
    if (stored.isNull()) {
      if (!preserveMissingManualFields) {
        value = 0;
        needsResave = true;
      }
      return;
    }
    if (!stored.is<int>() || stored.as<int>() < 0 || stored.as<int>() > 1) {
      value = 0;
      needsResave = true;
      return;
    }
    value = static_cast<uint8_t>(stored.as<int>());
  };
  loadStatusBarLayoutFlag("statusBarLayoutEnabled", statusBarLayoutEnabled);
  loadStatusBarLayoutFlag("statusBarLayoutConfigured", statusBarLayoutConfigured);

  const JsonVariantConst storedStatusBarSlots = doc["statusBarLayoutSlots"];
  if (storedStatusBarSlots.isNull()) {
    if (!preserveMissingManualFields) {
      std::fill(std::begin(statusBarLayoutSlots), std::end(statusBarLayoutSlots), 0u);
      needsResave = true;
    }
  } else if (!storedStatusBarSlots.is<JsonArrayConst>()) {
    std::fill(std::begin(statusBarLayoutSlots), std::end(statusBarLayoutSlots), 0u);
    statusBarLayoutEnabled = 0;
    statusBarLayoutConfigured = 0;
    needsResave = true;
  } else {
    const JsonArrayConst savedSlots = storedStatusBarSlots.as<JsonArrayConst>();
    if (savedSlots.size() != status_bar_layout_model::kSlotCount) {
      std::fill(std::begin(statusBarLayoutSlots), std::end(statusBarLayoutSlots), 0u);
      statusBarLayoutEnabled = 0;
      statusBarLayoutConfigured = 0;
      needsResave = true;
    } else {
      for (size_t index = 0; index < status_bar_layout_model::kSlotCount; ++index) {
        const JsonVariantConst saved = savedSlots[index];
        if (!saved.is<uint32_t>()) {
          statusBarLayoutSlots[index] = 0;
          needsResave = true;
          continue;
        }
        const uint32_t raw = saved.as<uint32_t>();
        const uint32_t normalized = status_bar_layout_model::encodeSlot(status_bar_layout_model::decodeSlot(raw));
        statusBarLayoutSlots[index] = normalized;
        if (raw != normalized) needsResave = true;
      }
    }
  }
  if (statusBarLayoutEnabled && !statusBarLayoutConfigured) {
    statusBarLayoutConfigured = 1;
    needsResave = true;
  }

  if (needsResave) {
    LOG_DBG("CPS", "Resaving settings to update format");
    requestResave();
  }

  LOG_DBG("CPS", "Settings loaded from file");

  return true;
}

CrossPointSettings::StatusBarSpec CrossPointSettings::statusBarSpec() const {
  StatusBarSpec spec;
  spec.showTop = readerStatusBarTop != 0;
  spec.showBottom = readerStatusBarBottom != 0;
  spec.showChapterPageCount = statusBarChapterPageCount != 0;
  spec.showBookProgressPercent = statusBarBookProgressPercentage != 0;
  spec.percentageFormat = statusBarPercentageFormat < STATUS_BAR_PERCENTAGE_FORMAT_COUNT
                              ? statusBarPercentageFormat
                              : PERCENTAGE_WHOLE;
  spec.titleMode = statusBarTitle;
  spec.showBattery = statusBarBattery != 0;
  spec.showBatteryPercent = hideBatteryPercentage == HIDE_NEVER;
  spec.clockMode = statusBarClock;
  spec.clock12h = clockFormat == 1;
  spec.clockUtcOffsetQ = clockUtcOffsetQ;
  spec.progressBarMode = statusBarProgressBar;
  spec.progressBarHeightPx =
      statusBarProgressBar != HIDE_PROGRESS ? static_cast<uint8_t>((statusBarProgressBarThickness + 1) * 2) : 0;
  spec.xtcMode = xtcStatusBarMode;
  return spec;
}

CrossPointSettings::StatusBarSpec CrossPointSettings::statusBarSpecForEdge(const bool topPosition) const {
  StatusBarSpec spec = statusBarSpec();
  const uint8_t pageCount = topPosition ? topStatusBarPageCount : bottomStatusBarPageCount;
  const uint8_t progressPercent = topPosition ? topStatusBarProgressPercent : bottomStatusBarProgressPercent;
  const uint8_t progressBar = topPosition ? topStatusBarProgressBar : bottomStatusBarProgressBar;
  const uint8_t title = topPosition ? topStatusBarTitle : bottomStatusBarTitle;
  const uint8_t battery = topPosition ? topStatusBarBattery : bottomStatusBarBattery;
  const uint8_t clock = topPosition ? topStatusBarClock : bottomStatusBarClock;
  using status_bar_edge_override::resolveMode;
  using status_bar_edge_override::resolveVisibility;
  spec.showChapterPageCount = resolveVisibility(pageCount, spec.showChapterPageCount);
  spec.showBookProgressPercent = resolveVisibility(progressPercent, spec.showBookProgressPercent);
  spec.showBattery = resolveVisibility(battery, spec.showBattery);
  spec.titleMode = resolveMode(title, spec.titleMode, HIDE_TITLE, BOOK_TITLE);
  spec.progressBarMode = resolveMode(progressBar, spec.progressBarMode, HIDE_PROGRESS, BOOK_PROGRESS);
  if (progressBar == 0) {
    spec.progressBarHeightPx = 0;
  } else if (progressBar == 1 && spec.progressBarHeightPx == 0) {
    spec.progressBarHeightPx = static_cast<uint8_t>((statusBarProgressBarThickness + 1) * 2);
  }
  const uint8_t defaultClock = topPosition ? STATUS_BAR_CLOCK_RIGHT : STATUS_BAR_CLOCK_LEFT;
  spec.clockMode = resolveMode(clock, spec.clockMode, STATUS_BAR_CLOCK_HIDE, defaultClock);

  if (statusBarLayoutEnabled) {
    const auto layout = getStatusBarLayout();
    const auto assigned = status_bar_layout_model::assignedFieldsForEdge(layout, topPosition);
    // The custom layout owns field visibility and placement. Keep the legacy
    // per-edge controls as defaults while that layout is disabled, and retain
    // their formatting choices for fields selected in the custom layout.
    spec.showChapterPageCount = assigned.pageCount;
    spec.showBookProgressPercent = assigned.progressPercent;
    spec.showBattery = assigned.battery;
    if (assigned.title && !spec.showsTitle()) spec.titleMode = BOOK_TITLE;
    if (assigned.clock && !spec.showsClock()) spec.clockMode = defaultClock;
    const bool hasVisibleField = assigned.any();
    if (!hasVisibleField && !spec.showsProgressBar()) {
      if (topPosition) {
        spec.showTop = false;
      } else {
        spec.showBottom = false;
      }
    }
  }
  return spec;
}

status_bar_layout_model::Layout CrossPointSettings::getStatusBarLayout() const {
  status_bar_layout_model::Layout layout{};
  for (size_t index = 0; index < status_bar_layout_model::kSlotCount; ++index) {
    layout.encodedSlots[index] = statusBarLayoutSlots[index];
  }
  return layout;
}

void CrossPointSettings::setStatusBarLayout(const status_bar_layout_model::Layout& layout) {
  for (size_t index = 0; index < status_bar_layout_model::kSlotCount; ++index) {
    statusBarLayoutSlots[index] = status_bar_layout_model::encodeSlot(
        status_bar_layout_model::decodeSlot(layout.encodedSlots[index]));
  }
}

ReaderRenderSpec CrossPointSettings::readerRenderSpec(const uint16_t viewportWidth,
                                                      const uint16_t viewportHeight) const {
  ReaderRenderSpec spec;
  spec.fontId = getReaderFontId();
  spec.lineCompression = getReaderLineCompression();
  spec.extraParagraphSpacing = extraParagraphSpacing != 0;
  spec.paragraphAlignment = paragraphAlignment;
  spec.viewportWidth = viewportWidth;
  spec.viewportHeight = viewportHeight;
  spec.hyphenationEnabled = hyphenationEnabled != 0;
  spec.embeddedStyle = embeddedStyle != 0;
  spec.imageRendering = imageRendering;
  spec.focusReadingEnabled = focusReadingEnabled != 0;
  spec.forceParagraphIndents = forceParagraphIndents != 0;
  spec.wordSpacing = std::min<uint8_t>(wordSpacing, 8);
  spec.characterSpacing = characterSpacingLevel(characterSpacing);
  return spec;
}

float CrossPointSettings::getReaderLineCompression() const {
  const float percent = static_cast<float>(std::clamp<uint8_t>(
      lineSpacingPercent, LINE_SPACING_MIN_PERCENT, LINE_SPACING_MAX_PERCENT));
  // Preserve the previous family-specific baseline at 100%, then apply the
  // precise percentage uniformly to built-in and SD-card fonts.
  const float familyBaseline = (sdFontFamilyName[0] != '\0' || fontFamily == NOTOSERIF) ? 1.0f : 0.95f;
  return familyBaseline * percent / 100.0f;
}

unsigned long CrossPointSettings::getSleepTimeoutMs() const {
  if (sleepTimeoutMinutes >= SLEEP_TIMEOUT_NEVER_MINUTES) return 0UL;
  const uint8_t minutes =
      std::clamp(sleepTimeoutMinutes, MIN_SLEEP_TIMEOUT_MINUTES, static_cast<uint8_t>(SLEEP_TIMEOUT_NEVER_MINUTES - 1));
  return static_cast<unsigned long>(minutes) * 60UL * 1000UL;
}

int CrossPointSettings::getRefreshFrequency() const {
  switch (refreshFrequency) {
    case REFRESH_1:
      return 1;
    case REFRESH_5:
      return 5;
    case REFRESH_10:
      return 10;
    case REFRESH_15:
    default:
      return 15;
    case REFRESH_30:
      return 30;
  }
}

namespace {

int builtinReaderFontIdForSize(const uint8_t size) {
  switch (size) {
    case CrossPointSettings::SMALL:
      return NOTOSERIF_12_FONT_ID;
    case CrossPointSettings::MEDIUM:
    default:
      return NOTOSERIF_14_FONT_ID;
    case CrossPointSettings::LARGE:
      return NOTOSERIF_16_FONT_ID;
    case CrossPointSettings::EXTRA_LARGE:
      return NOTOSERIF_18_FONT_ID;
  }
}

}  // namespace

int CrossPointSettings::getReaderFontId() const {
  // Resolve the selected stable family against its canonical CPFONT directory.
  // Missing/corrupt files fall through to the embedded Lexend bitmap family;
  // the saved family ID and legacy SD name remain untouched for recovery.
  const char* selectedFamily = reader_font_preference::selectedBitmapPackName(readerFontFamilyId, sdFontFamilyName);
  if (selectedFamily && sdFontIdResolver) {
    const uint8_t requestedPointSize = reader_font_preference::pointSizeForFontResolver(fontSizePt, fontSize);
    int id = sdFontIdResolver(sdFontResolverCtx, selectedFamily, requestedPointSize);
    if (id != 0) return id;
  }

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  // Native-font profiles resolve stable family IDs through the existing font
  // registry. Missing packs keep the stored preference and use the embedded
  // Lexend fallback returned by the resolver. Legacy enum-only builds retain
  // their original bitmap path below.
  if (sdFontFamilyName[0] == '\0' && sdFontIdResolver) {
    const char* familyName = "NotoSerif";
    if (std::strcmp(readerFontFamilyId, reader_font_preference::kLexendDeca) == 0) {
      familyName = "LexendDeca";
    } else if (std::strcmp(readerFontFamilyId, reader_font_preference::kBitter) == 0) {
      familyName = "Bitter";
    } else if (std::strcmp(readerFontFamilyId, reader_font_preference::kNotoSans) == 0) {
      familyName = "NotoSans";
    } else if (std::strcmp(readerFontFamilyId, reader_font_preference::kOpenDyslexic) == 0) {
      familyName = "OpenDyslexic";
    }
    const uint8_t requestedPointSize = reader_font_preference::pointSizeForFontResolver(fontSizePt, fontSize);
    const int id = sdFontIdResolver(sdFontResolverCtx, familyName, requestedPointSize);
    if (id != 0) return id;
  }
#endif

  // Legacy enum-only settings select the same-size compact built-in fallback.
  switch (FontSelectionCompatibility::readerFamilyForRendering(fontFamily)) {
    case NOTOSERIF:
    default:
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
      // Last-resort static face for an allocator failure during the streamed
      // Lexend fallback load. Normal native profiles retain only the 18 pt
      // sleep/statistics face at this ID.
      return SLEEP_NOTOSERIF_18_FONT_ID;
#else
      return builtinReaderFontIdForSize(fontSize);
#endif
  }
}

int CrossPointSettings::getDictionaryFontId() const {
  const uint8_t size = dictionaryFontSize < FONT_SIZE_COUNT ? dictionaryFontSize : MEDIUM;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  if (sdDictionaryFontIdResolver) {
    const char* familyName = "NotoSerif";
    if (dictionaryFontFamily == DICT_USE_READER) {
      if (sdFontFamilyName[0] != '\0') {
        familyName = sdFontFamilyName;
      } else if (std::strcmp(readerFontFamilyId, reader_font_preference::kLexendDeca) == 0) {
        familyName = "LexendDeca";
      } else if (std::strcmp(readerFontFamilyId, reader_font_preference::kBitter) == 0) {
        familyName = "Bitter";
      } else if (std::strcmp(readerFontFamilyId, reader_font_preference::kNotoSans) == 0) {
        familyName = "NotoSans";
      } else if (std::strcmp(readerFontFamilyId, reader_font_preference::kOpenDyslexic) == 0) {
        familyName = "OpenDyslexic";
      }
    }
    const int id = sdDictionaryFontIdResolver(sdFontResolverCtx, familyName,
                                              reader_font_preference::pointSizeFromLegacyIndex(size));
    if (id != 0) return id;
  }
  return getReaderFontId();
#else
  // "Use Reader Font" follows the reader family (including an SD-card font),
  // while retaining the dictionary-specific point size. This keeps the two
  // controls independent instead of silently ignoring Dictionary Font Size.
  if (dictionaryFontFamily == DICT_USE_READER) {
    const char* selectedFamily = reader_font_preference::selectedBitmapPackName(readerFontFamilyId, sdFontFamilyName);
    if (selectedFamily && sdFontIdResolver) {
      const uint8_t requestedPointSize = reader_font_preference::pointSizeFromLegacyIndex(size);
      const int id = sdFontIdResolver(sdFontResolverCtx, selectedFamily, requestedPointSize);
      if (id != 0) return id;
    }
  }

  // A legacy dictionary Noto Sans selection is resolved to the built-in
  // Reader fallback. The existing Use Reader SD-font fast path above remains.
  switch (FontSelectionCompatibility::dictionaryFamilyForRendering(dictionaryFontFamily)) {
    case DICT_USE_READER:
    case DICT_NOTOSERIF:
    default:
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
      return SLEEP_NOTOSERIF_18_FONT_ID;
#else
      return builtinReaderFontIdForSize(size);
#endif
  }
#endif
}

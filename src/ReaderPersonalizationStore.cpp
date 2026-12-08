#include "ReaderPersonalizationStore.h"

#include <HalStorage.h>
#include <Logging.h>
#include <PersistableStore.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#if defined(READER_PERSONALIZATION_HOST_TEST)
#include <CrossPointSettings.h>
#else
#include "CrossPointSettings.h"
#endif

namespace {
constexpr const char* BOOK_SETTINGS_DIR = "/.crosspoint/reader-books";
constexpr const char* PRESET_DIR = "/.crosspoint/reader-presets";
constexpr size_t MAX_PROFILE_BYTES = 4096;

struct ActiveBookSettings {
  std::string path;
  std::string settingsFile;
  ReaderSettingsSnapshot global{};
  ReaderSettingsSnapshot lastSaved{};
  bool active = false;
  bool overridePresent = false;
  bool corruptOverride = false;
  bool hashCollision = false;
};

ActiveBookSettings activeBook;

bool isJsonName(const std::string& name) {
  if (name.size() < 5) return false;
  const size_t dot = name.size() - 5;
  return name[dot] == '.' && std::tolower(static_cast<unsigned char>(name[dot + 1])) == 'j' &&
         std::tolower(static_cast<unsigned char>(name[dot + 2])) == 's' &&
         std::tolower(static_cast<unsigned char>(name[dot + 3])) == 'o' &&
         std::tolower(static_cast<unsigned char>(name[dot + 4])) == 'n';
}

void writeSettings(JsonObject object, const ReaderSettingsSnapshot& s) {
  object["orientation"] = s.orientation;
  object["fontFamily"] = reader_font_preference::legacyFamilyForStableId(s.readerFontFamilyId, s.fontFamily);
  object["readerFontFamilyId"] =
      reader_font_preference::safeFamilyId(s.readerFontFamilyId, s.fontFamily, s.sdFontFamilyName);
  object["fontSizePt"] = s.fontSizePt;
  object["fontSize"] = reader_font_preference::legacyIndexFromPointSize(s.fontSizePt);
  // Zero is a meaningful per-book choice (Reader Default). Always write it so
  // an explicit reset can override a nonzero global publisher-family choice.
  object["epubPublisherFontFamilyId"] = s.epubPublisherFontFamilyId;
  object["lineSpacingPercent"] = s.lineSpacingPercent;
  object["paragraphAlignment"] = s.paragraphAlignment;
  object["extraParagraphSpacing"] = s.extraParagraphSpacing;
  object["forceParagraphIndents"] = s.forceParagraphIndents;
  object["screenMargin"] = s.screenMargin;
  object["hyphenationEnabled"] = s.hyphenationEnabled;
  object["embeddedStyle"] = s.embeddedStyle;
  object["readerDarkMode"] = s.readerDarkMode;
  object["textAntiAliasing"] = s.textAntiAliasing;
  object["textDarkness"] = s.textDarkness;
  object["wordSpacing"] = s.wordSpacing;
  object["characterSpacing"] = s.characterSpacing;
  object["focusReadingEnabled"] = s.focusReadingEnabled;
  object["guideDots"] = s.guideDots;
  object["highlightColor"] = s.highlightColor;
  object["imageRendering"] = s.imageRendering;
  object["xtcReadingDirection"] = s.xtcReadingDirection;
  object["xtcPageFitMode"] = s.xtcPageFitMode;
  object["xtcStatusBarMode"] = s.xtcStatusBarMode;
  object["readerStatusBarTop"] = s.readerStatusBarTop;
  object["readerStatusBarBottom"] = s.readerStatusBarBottom;
  object["autoPageTurnOption"] = s.autoPageTurnOption;
  object["cbzViewMode"] = s.cbzViewMode;
  object["cbzZoomLevel"] = s.cbzZoomLevel;
  object["cbzReadingDirection"] = s.cbzReadingDirection;
  object["sdFontFamilyName"] = s.sdFontFamilyName;
}

bool readOptionalByte(JsonVariantConst object, const char* key, uint8_t& value) {
  const JsonVariantConst field = object[key];
  if (field.isUnbound()) return true;
  if (!field.is<uint8_t>()) return false;
  value = field.as<uint8_t>();
  return true;
}

bool readSettings(JsonVariantConst object, ReaderSettingsSnapshot& s) {
  if (!object.is<JsonObjectConst>()) return false;

  // Older profiles omit fields added by later firmware. Decode into a copy so
  // absent keys inherit the caller's current global/default value and a bad
  // field cannot partially mutate the live settings snapshot.
  ReaderSettingsSnapshot value = s;
  if (!readOptionalByte(object, "orientation", value.orientation) ||
      !readOptionalByte(object, "fontFamily", value.fontFamily) ||
      !readOptionalByte(object, "fontSize", value.fontSize) ||
      !readOptionalByte(object, "lineSpacingPercent", value.lineSpacingPercent) ||
      !readOptionalByte(object, "paragraphAlignment", value.paragraphAlignment) ||
      !readOptionalByte(object, "extraParagraphSpacing", value.extraParagraphSpacing) ||
      !readOptionalByte(object, "forceParagraphIndents", value.forceParagraphIndents) ||
      !readOptionalByte(object, "screenMargin", value.screenMargin) ||
      !readOptionalByte(object, "hyphenationEnabled", value.hyphenationEnabled) ||
      !readOptionalByte(object, "embeddedStyle", value.embeddedStyle) ||
      !readOptionalByte(object, "readerDarkMode", value.readerDarkMode) ||
      !readOptionalByte(object, "textAntiAliasing", value.textAntiAliasing) ||
      !readOptionalByte(object, "textDarkness", value.textDarkness) ||
      !readOptionalByte(object, "wordSpacing", value.wordSpacing) ||
      !readOptionalByte(object, "characterSpacing", value.characterSpacing) ||
      !readOptionalByte(object, "focusReadingEnabled", value.focusReadingEnabled) ||
      !readOptionalByte(object, "guideDots", value.guideDots) ||
      !readOptionalByte(object, "highlightColor", value.highlightColor) ||
      !readOptionalByte(object, "imageRendering", value.imageRendering) ||
      !readOptionalByte(object, "xtcReadingDirection", value.xtcReadingDirection) ||
      !readOptionalByte(object, "xtcPageFitMode", value.xtcPageFitMode) ||
      !readOptionalByte(object, "xtcStatusBarMode", value.xtcStatusBarMode) ||
      !readOptionalByte(object, "readerStatusBarTop", value.readerStatusBarTop) ||
      !readOptionalByte(object, "readerStatusBarBottom", value.readerStatusBarBottom) ||
      !readOptionalByte(object, "autoPageTurnOption", value.autoPageTurnOption) ||
      !readOptionalByte(object, "cbzViewMode", value.cbzViewMode) ||
      !readOptionalByte(object, "cbzZoomLevel", value.cbzZoomLevel) ||
      !readOptionalByte(object, "cbzReadingDirection", value.cbzReadingDirection)) {
    return false;
  }

  const JsonVariantConst publisherFontValue = object["epubPublisherFontFamilyId"];
  if (!publisherFontValue.isUnbound()) {
    if (!publisherFontValue.is<uint64_t>()) return false;
    value.epubPublisherFontFamilyId = publisherFontValue.as<uint64_t>();
  }

  const JsonVariantConst sdFontFamilyNameValue = object["sdFontFamilyName"];
  if (!sdFontFamilyNameValue.isUnbound()) {
    if (!sdFontFamilyNameValue.is<const char*>()) return false;
    const char* fontName = sdFontFamilyNameValue.as<const char*>();
    std::strncpy(value.sdFontFamilyName, fontName, sizeof(value.sdFontFamilyName) - 1);
    value.sdFontFamilyName[sizeof(value.sdFontFamilyName) - 1] = '\0';
  }

  const JsonVariantConst storedFamilyId = object["readerFontFamilyId"];
  if (!storedFamilyId.isUnbound()) {
    const char* familyId = storedFamilyId.is<const char*>() ? storedFamilyId.as<const char*>() : "";
    if (reader_font_preference::isKnownFamilyId(familyId)) {
      std::strncpy(value.readerFontFamilyId, familyId, sizeof(value.readerFontFamilyId) - 1);
      value.readerFontFamilyId[sizeof(value.readerFontFamilyId) - 1] = '\0';
    } else {
      value.readerFontFamilyId[0] = '\0';
    }
  }
  const JsonVariantConst storedPointSize = object["fontSizePt"];
  if (!storedPointSize.isUnbound() && storedPointSize.is<uint8_t>() &&
      reader_font_preference::isPointSizeSupported(storedPointSize.as<uint8_t>())) {
    value.fontSizePt = storedPointSize.as<uint8_t>();
  } else {
    value.fontSizePt = reader_font_preference::pointSizeFromLegacyIndex(value.fontSize);
  }

  // Validate all enum/range values before they reach the renderer. A damaged
  // or hand-edited SD card file falls back to a safe value.
  value.orientation = value.orientation < CrossPointSettings::ORIENTATION_COUNT ? value.orientation : 0;
  value.fontSize = value.fontSize < CrossPointSettings::FONT_SIZE_COUNT ? value.fontSize : CrossPointSettings::MEDIUM;
  value.fontSizePt = reader_font_preference::isPointSizeSupported(value.fontSizePt)
                         ? value.fontSizePt
                         : reader_font_preference::pointSizeFromLegacyIndex(value.fontSize);
  value.fontSize = reader_font_preference::legacyIndexFromPointSize(value.fontSizePt);
  if (storedFamilyId.isUnbound() || !reader_font_preference::isKnownFamilyId(value.readerFontFamilyId)) {
    const char* familyId = reader_font_preference::familyIdFromLegacy(value.fontFamily, value.sdFontFamilyName);
    std::strncpy(value.readerFontFamilyId, familyId, sizeof(value.readerFontFamilyId) - 1);
    value.readerFontFamilyId[sizeof(value.readerFontFamilyId) - 1] = '\0';
  }
  value.lineSpacingPercent = std::clamp<uint8_t>(value.lineSpacingPercent, CrossPointSettings::LINE_SPACING_MIN_PERCENT,
                                                 CrossPointSettings::LINE_SPACING_MAX_PERCENT);
  value.paragraphAlignment = value.paragraphAlignment < CrossPointSettings::PARAGRAPH_ALIGNMENT_COUNT
                                 ? value.paragraphAlignment
                                 : CrossPointSettings::JUSTIFIED;
  value.extraParagraphSpacing = value.extraParagraphSpacing != 0;
  value.forceParagraphIndents = value.forceParagraphIndents != 0;
  value.screenMargin = std::clamp<uint8_t>(value.screenMargin, CrossPointSettings::SCREEN_MARGIN_MIN,
                                           CrossPointSettings::SCREEN_MARGIN_MAX);
  value.hyphenationEnabled = value.hyphenationEnabled != 0;
  value.embeddedStyle = value.embeddedStyle != 0;
  value.readerDarkMode = value.readerDarkMode != 0;
  value.textAntiAliasing = value.textAntiAliasing != 0;
  value.textDarkness = value.textDarkness <= 2 ? value.textDarkness : 0;
  value.wordSpacing = std::min<uint8_t>(value.wordSpacing, ReaderSettingsSnapshot::WORD_SPACING_MAX);
  value.characterSpacing = std::min<uint8_t>(value.characterSpacing, 10);
  value.focusReadingEnabled = value.focusReadingEnabled != 0;
  value.guideDots = value.guideDots != 0;
  value.highlightColor = std::min<uint8_t>(value.highlightColor, 3);
  value.imageRendering = value.imageRendering < CrossPointSettings::IMAGE_RENDERING_COUNT
                             ? value.imageRendering
                             : CrossPointSettings::IMAGES_DISPLAY;
  value.xtcReadingDirection = value.xtcReadingDirection <= 1 ? value.xtcReadingDirection : 0;
  value.xtcPageFitMode = value.xtcPageFitMode < CrossPointSettings::XTC_PAGE_FIT_MODE_COUNT
                             ? value.xtcPageFitMode
                             : CrossPointSettings::XTC_FIT_CONTAIN;
  value.xtcStatusBarMode = value.xtcStatusBarMode < CrossPointSettings::XTC_STATUS_BAR_MODE_COUNT
                               ? value.xtcStatusBarMode
                               : CrossPointSettings::XTC_STATUS_BAR_HIDE;
  value.readerStatusBarTop = value.readerStatusBarTop != 0;
  value.readerStatusBarBottom = value.readerStatusBarBottom != 0;
  value.autoPageTurnOption = std::min<uint8_t>(value.autoPageTurnOption, 4);
  value.cbzViewMode = value.cbzViewMode < CrossPointSettings::CBZ_VIEW_MODE_COUNT ? value.cbzViewMode : 0;
  value.cbzZoomLevel = std::min<uint8_t>(value.cbzZoomLevel, 4);
  value.cbzReadingDirection = std::min<uint8_t>(value.cbzReadingDirection, 1);

  s = value;
  return true;
}

bool removeFileAndCandidates(const std::string& path) {
  bool ok = true;
  const std::string candidates[] = {path, path + ".bak", path + ".tmp"};
  for (const auto& candidate : candidates) {
    if (Storage.exists(candidate.c_str()) && !Storage.remove(candidate.c_str())) ok = false;
  }
  return ok;
}

bool profileCandidatesExist(const std::string& path) {
  const std::string candidates[] = {path, path + ".bak", path + ".tmp"};
  for (const auto& candidate : candidates) {
    if (Storage.exists(candidate.c_str())) return true;
  }
  return false;
}

bool validProfileDocument(JsonDocument& document, const char* expectedBookPath, ReaderSettingsSnapshot& snapshot) {
  if (!document.is<JsonObject>()) {
    LOG_ERR("RSET", "profile_validate=root_not_object");
    return false;
  }
  const JsonVariant schema = document["schema"];
  if (!schema.is<uint8_t>() || schema.as<uint8_t>() != ReaderPersonalizationStore::SCHEMA_VERSION) {
    LOG_ERR("RSET", "profile_validate=unsupported_schema");
    return false;
  }
  if (expectedBookPath) {
    const JsonVariant storedPathValue = document["bookPath"];
    if (!storedPathValue.is<const char*>()) {
      LOG_ERR("RSET", "profile_validate=missing_book_path");
      return false;
    }
    const char* storedPath = storedPathValue.as<const char*>();
    if (std::strcmp(storedPath, expectedBookPath) != 0) {
      LOG_ERR("RSET", "profile_validate=book_path_mismatch stored=%s expected=%s", storedPath, expectedBookPath);
      return false;
    }
  }
  if (!readSettings(document["reader"], snapshot)) {
    LOG_ERR("RSET", "profile_validate=reader_fields_invalid");
    return false;
  }
  return true;
}

bool readBoundedProfileDocument(const std::string& path, JsonDocument& document) {
  const std::string candidates[] = {path, path + ".bak", path + ".tmp"};
  for (size_t candidateIndex = 0; candidateIndex < 3; ++candidateIndex) {
    const auto& candidate = candidates[candidateIndex];
    String json;
    const HalStorageReadStatus status = Storage.readFileChecked(candidate.c_str(), json, MAX_PROFILE_BYTES);
    if (status == HalStorageReadStatus::NotFound || status == HalStorageReadStatus::ParentMissing) continue;
    if (status != HalStorageReadStatus::Success) {
      LOG_ERR("RSET", "profile_read=unavailable candidate=%u status=%u", static_cast<unsigned>(candidateIndex),
              static_cast<unsigned>(status));
      continue;
    }
    document.clear();
    if (!deserializeJson(document, json)) return true;
    document.clear();
    LOG_ERR("RSET", "profile_read=malformed candidate=%u", static_cast<unsigned>(candidateIndex));
  }
  return false;
}

bool readProfile(const std::string& path, ReaderSettingsSnapshot& snapshot, const char* expectedBookPath = nullptr,
                 bool* pathCollision = nullptr) {
  JsonDocument document;
  if (!readBoundedProfileDocument(path, document) || !document.is<JsonObject>() || !document["schema"].is<uint8_t>() ||
      document["schema"].as<uint8_t>() != ReaderPersonalizationStore::SCHEMA_VERSION) {
    return false;
  }
  if (expectedBookPath) {
    const JsonVariantConst storedPathValue = document["bookPath"];
    if (!storedPathValue.is<const char*>()) return false;
    const char* storedPath = storedPathValue.as<const char*>();
    if (std::strcmp(storedPath, expectedBookPath) != 0) {
      if (pathCollision) *pathCollision = true;
      return false;
    }
  }
  return readSettings(document["reader"], snapshot);
}

bool writeProfile(const std::string& path, const ReaderSettingsSnapshot& snapshot, const char* bookPath = nullptr) {
  JsonDocument document;
  if (profileCandidatesExist(path)) {
    // Merge into the last valid candidate so device extensions and fields
    // from newer firmware survive a compatible save. Bounded reads preserve
    // the primary/backup/temp recovery order without relying on an SDK-only
    // maxBytes overload that is absent from this Picco baseline.
    if (!readBoundedProfileDocument(path, document)) {
      LOG_ERR("RSET", "profile_save=read_failed path=%s", path.c_str());
      return false;
    }
    ReaderSettingsSnapshot validatedSnapshot = snapshot;
    if (!validProfileDocument(document, bookPath, validatedSnapshot)) {
      LOG_ERR("RSET", "profile_save=validation_failed path=%s", path.c_str());
      return false;
    }
  } else {
    document["schema"] = ReaderPersonalizationStore::SCHEMA_VERSION;
    if (bookPath) document["bookPath"] = bookPath;
    document["reader"].to<JsonObject>();
  }

  JsonObject reader = document["reader"].as<JsonObject>();
  if (reader.isNull()) {
    LOG_ERR("RSET", "profile_save=reader_object_unavailable path=%s", path.c_str());
    return false;
  }
  writeSettings(reader, snapshot);
  const size_t outputBytes = measureJson(document);
  if (outputBytes > MAX_PROFILE_BYTES) {
    LOG_ERR("RSET", "profile_save=too_large bytes=%u limit=%u", static_cast<unsigned>(outputBytes),
            static_cast<unsigned>(MAX_PROFILE_BYTES));
    return false;
  }
  const bool saved = PersistableStoreBase::writeDocToFile(path.c_str(), document);
  if (!saved) LOG_ERR("RSET", "profile_save=atomic_write_failed path=%s", path.c_str());
  return saved;
}

}  // namespace

ReaderSettingsSnapshot ReaderPersonalizationStore::capture(const CrossPointSettings& settings) {
  ReaderSettingsSnapshot value{};
  value.orientation = settings.orientation;
  value.fontFamily = settings.fontFamily;
  value.fontSize = settings.fontSize;
  std::strncpy(value.readerFontFamilyId, settings.readerFontFamilyId, sizeof(value.readerFontFamilyId) - 1);
  value.readerFontFamilyId[sizeof(value.readerFontFamilyId) - 1] = '\0';
  value.fontSizePt = settings.fontSizePt;
  value.epubPublisherFontFamilyId = settings.epubPublisherFontFamilyId;
  value.lineSpacingPercent = settings.lineSpacingPercent;
  value.paragraphAlignment = settings.paragraphAlignment;
  value.extraParagraphSpacing = settings.extraParagraphSpacing;
  value.forceParagraphIndents = settings.forceParagraphIndents;
  value.screenMargin = settings.screenMargin;
  value.hyphenationEnabled = settings.hyphenationEnabled;
  value.embeddedStyle = settings.embeddedStyle;
  value.readerDarkMode = settings.readerDarkMode;
  value.textAntiAliasing = settings.textAntiAliasing;
  value.textDarkness = settings.textDarkness;
  value.wordSpacing = settings.wordSpacing;
  value.characterSpacing = settings.characterSpacing;
  value.focusReadingEnabled = settings.focusReadingEnabled;
  value.guideDots = settings.guideDots;
  value.highlightColor = settings.highlightColor;
  value.imageRendering = settings.imageRendering;
  value.xtcReadingDirection = settings.xtcReadingDirection;
  value.xtcPageFitMode = settings.xtcPageFitMode;
  value.xtcStatusBarMode = settings.xtcStatusBarMode;
  value.readerStatusBarTop = settings.readerStatusBarTop;
  value.readerStatusBarBottom = settings.readerStatusBarBottom;
  value.autoPageTurnOption = settings.autoPageTurnOption;
  value.cbzViewMode = settings.cbzViewMode;
  value.cbzZoomLevel = settings.cbzZoomLevel;
  value.cbzReadingDirection = settings.cbzReadingDirection;
  std::strncpy(value.sdFontFamilyName, settings.sdFontFamilyName, sizeof(value.sdFontFamilyName) - 1);
  value.sdFontFamilyName[sizeof(value.sdFontFamilyName) - 1] = '\0';
  return value;
}

void ReaderPersonalizationStore::apply(const ReaderSettingsSnapshot& value, CrossPointSettings& settings) {
  settings.orientation = value.orientation;
  settings.fontFamily = value.fontFamily;
  settings.fontSize = value.fontSize;
  std::memcpy(settings.readerFontFamilyId, value.readerFontFamilyId, sizeof(settings.readerFontFamilyId));
  settings.readerFontFamilyId[sizeof(settings.readerFontFamilyId) - 1] = '\0';
  settings.fontSizePt = value.fontSizePt;
  settings.epubPublisherFontFamilyId = value.epubPublisherFontFamilyId;
  settings.lineSpacingPercent = value.lineSpacingPercent;
  settings.paragraphAlignment = value.paragraphAlignment;
  settings.extraParagraphSpacing = value.extraParagraphSpacing;
  settings.forceParagraphIndents = value.forceParagraphIndents;
  settings.screenMargin = value.screenMargin;
  settings.hyphenationEnabled = value.hyphenationEnabled;
  settings.embeddedStyle = value.embeddedStyle;
  settings.readerDarkMode = value.readerDarkMode;
  settings.textAntiAliasing = value.textAntiAliasing;
  settings.textDarkness = value.textDarkness;
  settings.wordSpacing = value.wordSpacing;
  settings.characterSpacing = value.characterSpacing;
  settings.focusReadingEnabled = value.focusReadingEnabled;
  settings.guideDots = value.guideDots;
  settings.highlightColor = value.highlightColor;
  settings.imageRendering = value.imageRendering;
  settings.xtcReadingDirection = value.xtcReadingDirection;
  settings.xtcPageFitMode = value.xtcPageFitMode;
  settings.xtcStatusBarMode = value.xtcStatusBarMode;
  settings.readerStatusBarTop = value.readerStatusBarTop;
  settings.readerStatusBarBottom = value.readerStatusBarBottom;
  settings.autoPageTurnOption = value.autoPageTurnOption;
  settings.cbzViewMode = value.cbzViewMode;
  settings.cbzZoomLevel = value.cbzZoomLevel;
  settings.cbzReadingDirection = value.cbzReadingDirection;
  std::memcpy(settings.sdFontFamilyName, value.sdFontFamilyName, sizeof(settings.sdFontFamilyName));
  settings.sdFontFamilyName[sizeof(settings.sdFontFamilyName) - 1] = '\0';
}

std::string ReaderPersonalizationStore::bookPathFor(const std::string& path) {
  uint64_t hash = UINT64_C(14695981039346656037);
  for (const unsigned char ch : path) {
    hash ^= ch;
    hash *= UINT64_C(1099511628211);
  }
  char name[24];
  std::snprintf(name, sizeof(name), "%016llx.json", static_cast<unsigned long long>(hash));
  return std::string(BOOK_SETTINGS_DIR) + "/" + name;
}

std::string ReaderPersonalizationStore::sanitizeName(const std::string& name) {
  std::string safe;
  safe.reserve(std::min(name.size(), MAX_PRESET_NAME));
  for (const unsigned char ch : name) {
    if (safe.size() >= MAX_PRESET_NAME) break;
    if (std::isalnum(ch) || ch == ' ' || ch == '_' || ch == '-' || ch == '.')
      safe.push_back(static_cast<char>(ch));
    else
      safe.push_back('_');
  }
  while (!safe.empty() && safe.back() == ' ') safe.pop_back();
  size_t first = 0;
  while (first < safe.size() && safe[first] == ' ') ++first;
  if (first) safe.erase(0, first);
  if (safe.empty() || safe == "." || safe == "..") return {};
  return safe;
}

std::string ReaderPersonalizationStore::presetPathFor(const std::string& name) {
  const std::string safe = sanitizeName(name);
  return safe.empty() ? std::string{} : std::string(PRESET_DIR) + "/" + safe + ".json";
}

bool ReaderPersonalizationStore::enterBook(const std::string& path) {
  if (path.empty()) return false;
  if (activeBook.active && activeBook.path == path) return true;
  if (activeBook.active) leaveBook();

  activeBook = {};
  activeBook.path = path;
  activeBook.settingsFile = bookPathFor(path);
  activeBook.global = capture(SETTINGS);
  activeBook.lastSaved = activeBook.global;
  activeBook.active = true;

  if (!profileCandidatesExist(activeBook.settingsFile)) return true;
  // Seed optional settings from the current global defaults so old per-book
  // profiles inherit newly added fields until that book explicitly overrides them.
  ReaderSettingsSnapshot saved = activeBook.global;
  if (!readProfile(activeBook.settingsFile, saved, path.c_str(), &activeBook.hashCollision)) {
    activeBook.corruptOverride = true;
    LOG_ERR("RSET", "Ignoring invalid%s reader settings for %s", activeBook.hashCollision ? " colliding" : "",
            path.c_str());
    return false;
  }
  apply(saved, SETTINGS);
  activeBook.lastSaved = saved;
  activeBook.overridePresent = true;
  return true;
}

bool ReaderPersonalizationStore::leaveBook() {
  if (!activeBook.active) return true;
  const bool saved = saveCurrent();
  apply(activeBook.global, SETTINGS);
  activeBook = {};
  return saved;
}

bool ReaderPersonalizationStore::isActive() { return activeBook.active; }
bool ReaderPersonalizationStore::hasBookOverride() { return activeBook.active && activeBook.overridePresent; }

bool ReaderPersonalizationStore::saveCurrent() {
  if (!activeBook.active) return SETTINGS.saveToFile();
  if (activeBook.corruptOverride) return false;
  const ReaderSettingsSnapshot current = capture(SETTINGS);
  if (current == activeBook.lastSaved) return true;
  if (current == activeBook.global) {
    if (!removeFileAndCandidates(activeBook.settingsFile)) return false;
    activeBook.overridePresent = false;
    activeBook.lastSaved = current;
    return true;
  }
  if (!Storage.mkdir(BOOK_SETTINGS_DIR) && !Storage.exists(BOOK_SETTINGS_DIR)) return false;
  if (!writeProfile(activeBook.settingsFile, current, activeBook.path.c_str())) return false;
  activeBook.overridePresent = true;
  activeBook.lastSaved = current;
  return true;
}

bool ReaderPersonalizationStore::saveGlobalSettings() {
  if (!activeBook.active) return SETTINGS.saveToFile();
  const ReaderSettingsSnapshot current = capture(SETTINGS);
  apply(activeBook.global, SETTINGS);
  const bool saved = SETTINGS.saveToFile();
  apply(current, SETTINGS);
  return saved;
}

bool ReaderPersonalizationStore::resetBookToGlobal() {
  if (!activeBook.active) return false;
  if (activeBook.hashCollision) return false;
  if (!removeFileAndCandidates(activeBook.settingsFile)) return false;
  activeBook.corruptOverride = false;
  activeBook.overridePresent = false;
  activeBook.lastSaved = activeBook.global;
  apply(activeBook.global, SETTINGS);
  return true;
}

std::vector<std::string> ReaderPersonalizationStore::listPresets() {
  std::vector<std::string> names;
  if (!Storage.mkdir(PRESET_DIR) && !Storage.exists(PRESET_DIR)) return names;
  HalFile directory = Storage.open(PRESET_DIR);
  if (!directory) return names;
  char entryName[96];
  for (HalFile entry = directory.openNextFile(); entry && names.size() < MAX_PRESETS;
       entry = directory.openNextFile()) {
    if (entry.isDirectory() || entry.getName(entryName, sizeof(entryName)) == 0) continue;
    std::string name(entryName);
    const size_t slash = name.find_last_of("/\\");
    if (slash != std::string::npos) name.erase(0, slash + 1);
    if (!isJsonName(name)) continue;
    name.erase(name.size() - 5);
    name = sanitizeName(name);
    if (!name.empty()) names.push_back(std::move(name));
  }
  directory.close();
  std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) {
    return std::lexicographical_compare(
        a.begin(), a.end(), b.begin(), b.end(),
        [](const unsigned char lhs, const unsigned char rhs) { return std::tolower(lhs) < std::tolower(rhs); });
  });
  names.erase(std::unique(names.begin(), names.end()), names.end());
  return names;
}

bool ReaderPersonalizationStore::savePreset(const std::string& name, const ReaderSettingsSnapshot& settings) {
  const std::string path = presetPathFor(name);
  if (path.empty()) return false;
  if (!Storage.exists(path.c_str()) && listPresets().size() >= MAX_PRESETS) return false;
  if (!Storage.mkdir(PRESET_DIR) && !Storage.exists(PRESET_DIR)) return false;
  return writeProfile(path, settings);
}

bool ReaderPersonalizationStore::saveCurrentAsPreset(const std::string& name) {
  return savePreset(name, capture(SETTINGS));
}

bool ReaderPersonalizationStore::loadPreset(const std::string& name, ReaderSettingsSnapshot& settings) {
  const std::string path = presetPathFor(name);
  if (path.empty()) return false;
  // Presets written before optional fields existed should inherit current
  // settings for those fields instead of resetting them to struct defaults.
  settings = capture(SETTINGS);
  return readProfile(path, settings);
}

bool ReaderPersonalizationStore::applyPresetToCurrentBook(const std::string& name) {
  ReaderSettingsSnapshot selected{};
  if (!loadPreset(name, selected)) return false;
  const ReaderSettingsSnapshot previous = capture(SETTINGS);
  apply(selected, SETTINGS);
  if (saveCurrent()) return true;
  apply(previous, SETTINGS);
  return false;
}

bool ReaderPersonalizationStore::duplicatePreset(const std::string& source, const std::string& destination) {
  const std::string target = presetPathFor(destination);
  ReaderSettingsSnapshot settings{};
  if (target.empty() || Storage.exists(target.c_str()) || !loadPreset(source, settings)) return false;
  return savePreset(destination, settings);
}

bool ReaderPersonalizationStore::renamePreset(const std::string& source, const std::string& destination) {
  const std::string from = presetPathFor(source);
  const std::string to = presetPathFor(destination);
  if (from.empty() || to.empty() || from == to || Storage.exists(to.c_str())) return false;
  ReaderSettingsSnapshot settings{};
  if (!loadPreset(source, settings) || !savePreset(destination, settings)) return false;
  if (Storage.remove(from.c_str())) return true;
  LOG_ERR("RSET", "Renamed preset remains duplicated after source cleanup failed: %s", source.c_str());
  return false;
}

bool ReaderPersonalizationStore::removePreset(const std::string& name) {
  const std::string path = presetPathFor(name);
  return !path.empty() && removeFileAndCandidates(path);
}

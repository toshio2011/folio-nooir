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
#include <Epub/WordSpacing.h>

namespace {
constexpr const char* BOOK_SETTINGS_DIR = "/.crosspoint/reader-books";
constexpr const char* PRESET_DIR = "/.crosspoint/reader-presets";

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
  object["fontFamily"] = s.fontFamily;
  object["fontSize"] = s.fontSize;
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

bool readSettings(JsonVariantConst object, ReaderSettingsSnapshot& s) {
  if (!object.is<JsonObjectConst>()) return false;
  constexpr const char* keys[] = {"orientation", "fontFamily", "fontSize", "lineSpacingPercent",
                                  "paragraphAlignment", "extraParagraphSpacing", "forceParagraphIndents",
                                  "screenMargin", "hyphenationEnabled", "embeddedStyle", "readerDarkMode",
                                  "textAntiAliasing", "focusReadingEnabled", "guideDots", "highlightColor",
                                  "imageRendering", "xtcReadingDirection", "xtcPageFitMode"};
  for (const char* key : keys) {
    if (!object[key].is<uint8_t>()) return false;
  }
  const JsonVariantConst autoTurnValue = object["autoPageTurnOption"];
  if (!autoTurnValue.isUnbound() && !autoTurnValue.is<uint8_t>()) return false;
  const JsonVariantConst textDarknessValue = object["textDarkness"];
  if (!textDarknessValue.isUnbound() && !textDarknessValue.is<uint8_t>()) return false;
  const JsonVariantConst wordSpacingValue = object["wordSpacing"];
  if (!wordSpacingValue.isUnbound() && !wordSpacingValue.is<uint8_t>()) return false;
  const JsonVariantConst characterSpacingValue = object["characterSpacing"];
  if (!characterSpacingValue.isUnbound() && !characterSpacingValue.is<uint8_t>()) return false;
  const JsonVariantConst publisherFontValue = object["epubPublisherFontFamilyId"];
  if (!publisherFontValue.isUnbound() && !publisherFontValue.is<uint64_t>()) return false;
  const JsonVariantConst xtcStatusBarValue = object["xtcStatusBarMode"];
  if (!xtcStatusBarValue.isUnbound() && !xtcStatusBarValue.is<uint8_t>()) return false;
  const JsonVariantConst readerStatusBarTopValue = object["readerStatusBarTop"];
  const JsonVariantConst readerStatusBarBottomValue = object["readerStatusBarBottom"];
  if ((!readerStatusBarTopValue.isUnbound() && !readerStatusBarTopValue.is<uint8_t>()) ||
      (!readerStatusBarBottomValue.isUnbound() && !readerStatusBarBottomValue.is<uint8_t>())) return false;
  const JsonVariantConst cbzViewModeValue = object["cbzViewMode"];
  const JsonVariantConst cbzZoomLevelValue = object["cbzZoomLevel"];
  const JsonVariantConst cbzReadingDirectionValue = object["cbzReadingDirection"];
  if ((!cbzViewModeValue.isUnbound() && !cbzViewModeValue.is<uint8_t>()) ||
      (!cbzZoomLevelValue.isUnbound() && !cbzZoomLevelValue.is<uint8_t>()) ||
      (!cbzReadingDirectionValue.isUnbound() && !cbzReadingDirectionValue.is<uint8_t>())) return false;

  s.orientation = object["orientation"].as<uint8_t>();
  s.fontFamily = object["fontFamily"].as<uint8_t>();
  s.fontSize = object["fontSize"].as<uint8_t>();
  if (!publisherFontValue.isUnbound()) s.epubPublisherFontFamilyId = publisherFontValue.as<uint64_t>();
  s.lineSpacingPercent = object["lineSpacingPercent"].as<uint8_t>();
  s.paragraphAlignment = object["paragraphAlignment"].as<uint8_t>();
  s.extraParagraphSpacing = object["extraParagraphSpacing"].as<uint8_t>();
  s.forceParagraphIndents = object["forceParagraphIndents"].as<uint8_t>();
  s.screenMargin = object["screenMargin"].as<uint8_t>();
  s.hyphenationEnabled = object["hyphenationEnabled"].as<uint8_t>();
  s.embeddedStyle = object["embeddedStyle"].as<uint8_t>();
  s.readerDarkMode = object["readerDarkMode"].as<uint8_t>();
  s.textAntiAliasing = object["textAntiAliasing"].as<uint8_t>();
  if (!textDarknessValue.isUnbound()) s.textDarkness = textDarknessValue.as<uint8_t>();
  if (!wordSpacingValue.isUnbound()) s.wordSpacing = wordSpacingValue.as<uint8_t>();
  if (!characterSpacingValue.isUnbound()) s.characterSpacing = characterSpacingValue.as<uint8_t>();
  s.focusReadingEnabled = object["focusReadingEnabled"].as<uint8_t>();
  s.guideDots = object["guideDots"].as<uint8_t>();
  s.highlightColor = object["highlightColor"].as<uint8_t>();
  s.imageRendering = object["imageRendering"].as<uint8_t>();
  s.xtcReadingDirection = object["xtcReadingDirection"].as<uint8_t>();
  s.xtcPageFitMode = object["xtcPageFitMode"].as<uint8_t>();
  if (!xtcStatusBarValue.isUnbound()) s.xtcStatusBarMode = xtcStatusBarValue.as<uint8_t>();
  if (!readerStatusBarTopValue.isUnbound()) s.readerStatusBarTop = readerStatusBarTopValue.as<uint8_t>();
  if (!readerStatusBarBottomValue.isUnbound()) s.readerStatusBarBottom = readerStatusBarBottomValue.as<uint8_t>();
  if (!autoTurnValue.isUnbound()) s.autoPageTurnOption = autoTurnValue.as<uint8_t>();
  if (!cbzViewModeValue.isUnbound()) s.cbzViewMode = cbzViewModeValue.as<uint8_t>();
  if (!cbzZoomLevelValue.isUnbound()) s.cbzZoomLevel = cbzZoomLevelValue.as<uint8_t>();
  if (!cbzReadingDirectionValue.isUnbound()) s.cbzReadingDirection = cbzReadingDirectionValue.as<uint8_t>();

  const JsonVariantConst sdFontFamilyNameValue = object["sdFontFamilyName"];
  if (!sdFontFamilyNameValue.isUnbound()) {
    if (!sdFontFamilyNameValue.is<const char*>()) return false;
    const char* fontName = sdFontFamilyNameValue.as<const char*>();
    std::strncpy(s.sdFontFamilyName, fontName, sizeof(s.sdFontFamilyName) - 1);
    s.sdFontFamilyName[sizeof(s.sdFontFamilyName) - 1] = '\0';
  }

  // Validate all enum/range values before they reach the renderer. A damaged
  // or hand-edited SD card file falls back to the current global value.
  s.orientation = s.orientation < CrossPointSettings::ORIENTATION_COUNT ? s.orientation : 0;
  s.fontSize = s.fontSize < CrossPointSettings::FONT_SIZE_COUNT ? s.fontSize : CrossPointSettings::MEDIUM;
  s.lineSpacingPercent = std::clamp<uint8_t>(s.lineSpacingPercent,
                                             CrossPointSettings::LINE_SPACING_MIN_PERCENT,
                                             CrossPointSettings::LINE_SPACING_MAX_PERCENT);
  s.paragraphAlignment = s.paragraphAlignment < CrossPointSettings::PARAGRAPH_ALIGNMENT_COUNT
                             ? s.paragraphAlignment
                             : CrossPointSettings::JUSTIFIED;
  s.extraParagraphSpacing = s.extraParagraphSpacing != 0;
  s.forceParagraphIndents = s.forceParagraphIndents != 0;
  s.screenMargin = std::clamp<uint8_t>(s.screenMargin, CrossPointSettings::SCREEN_MARGIN_MIN,
                                       CrossPointSettings::SCREEN_MARGIN_MAX);
  s.hyphenationEnabled = s.hyphenationEnabled != 0;
  s.embeddedStyle = s.embeddedStyle != 0;
  s.readerDarkMode = s.readerDarkMode != 0;
  s.textAntiAliasing = s.textAntiAliasing != 0;
  s.textDarkness = s.textDarkness <= 2 ? s.textDarkness : 0;
  s.wordSpacing = std::min<uint8_t>(s.wordSpacing, WordSpacing::MAX_VALUE);
  s.characterSpacing = std::min<uint8_t>(s.characterSpacing, 10);
  s.focusReadingEnabled = s.focusReadingEnabled != 0;
  s.guideDots = s.guideDots != 0;
  s.highlightColor = std::min<uint8_t>(s.highlightColor, 3);
  s.imageRendering = s.imageRendering < CrossPointSettings::IMAGE_RENDERING_COUNT
                         ? s.imageRendering
                         : CrossPointSettings::IMAGES_DISPLAY;
  s.xtcReadingDirection = s.xtcReadingDirection <= 1 ? s.xtcReadingDirection : 0;
  s.xtcPageFitMode = s.xtcPageFitMode < CrossPointSettings::XTC_PAGE_FIT_MODE_COUNT
                         ? s.xtcPageFitMode
                         : CrossPointSettings::XTC_FIT_CONTAIN;
  s.xtcStatusBarMode = s.xtcStatusBarMode < CrossPointSettings::XTC_STATUS_BAR_MODE_COUNT
                           ? s.xtcStatusBarMode
                           : CrossPointSettings::XTC_STATUS_BAR_HIDE;
  s.readerStatusBarTop = s.readerStatusBarTop != 0;
  s.readerStatusBarBottom = s.readerStatusBarBottom != 0;
  s.autoPageTurnOption = std::min<uint8_t>(s.autoPageTurnOption, 4);
  s.cbzViewMode = s.cbzViewMode < CrossPointSettings::CBZ_VIEW_MODE_COUNT ? s.cbzViewMode : 0;
  s.cbzZoomLevel = std::min<uint8_t>(s.cbzZoomLevel, 4);
  s.cbzReadingDirection = std::min<uint8_t>(s.cbzReadingDirection, 1);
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

bool readProfile(const std::string& path, ReaderSettingsSnapshot& snapshot, const char* expectedBookPath = nullptr,
                 bool* pathCollision = nullptr) {
  JsonDocument document;
  if (!PersistableStoreBase::readDocFromFile(path.c_str(), document) ||
      (document["schema"] | static_cast<uint8_t>(0)) != ReaderPersonalizationStore::SCHEMA_VERSION) {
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
  document["schema"] = ReaderPersonalizationStore::SCHEMA_VERSION;
  if (bookPath) document["bookPath"] = bookPath;
  JsonObject reader = document["reader"].to<JsonObject>();
  writeSettings(reader, snapshot);
  return PersistableStoreBase::writeDocToFile(path.c_str(), document);
}
}  // namespace

ReaderSettingsSnapshot ReaderPersonalizationStore::capture(const CrossPointSettings& settings) {
  ReaderSettingsSnapshot value{};
  value.orientation = settings.orientation;
  value.fontFamily = settings.fontFamily;
  value.fontSize = settings.fontSize;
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

  if (!Storage.exists(activeBook.settingsFile.c_str())) return true;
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
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](const unsigned char lhs, const unsigned char rhs) {
                                          return std::tolower(lhs) < std::tolower(rhs);
                                        });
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

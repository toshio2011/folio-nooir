#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "util/ReaderFontPreference.h"

class CrossPointSettings;

// Reader-only settings snapshot. Fixed-size fields keep the live per-book
// profile bounded; the collection of all books is never held in RAM.
struct ReaderSettingsSnapshot {
  static constexpr uint8_t WORD_SPACING_MAX = 8;
  uint8_t orientation = 0;
  uint8_t fontFamily = 0;
  uint8_t fontSize = 0;
  char readerFontFamilyId[reader_font_preference::kFamilyIdCapacity] = {};
  uint8_t fontSizePt = reader_font_preference::kDefaultPointSize;
  // Stable normalized EPUB CSS family ID; zero selects the Reader default.
  uint64_t epubPublisherFontFamilyId = 0;
  uint8_t lineSpacingPercent = 100;
  uint8_t paragraphAlignment = 0;
  uint8_t extraParagraphSpacing = 0;
  uint8_t forceParagraphIndents = 0;
  uint8_t screenMargin = 5;
  uint8_t hyphenationEnabled = 0;
  uint8_t embeddedStyle = 1;
  uint8_t readerDarkMode = 0;
  uint8_t textAntiAliasing = 0;
  uint8_t textDarkness = 0;
  uint8_t wordSpacing = 4;
  uint8_t characterSpacing = 5;
  uint8_t focusReadingEnabled = 0;
  uint8_t guideDots = 0;
  uint8_t highlightColor = 0;
  uint8_t imageRendering = 0;
  uint8_t xtcReadingDirection = 0;
  uint8_t xtcPageFitMode = 0;
  uint8_t xtcStatusBarMode = 0;
  uint8_t readerStatusBarTop = 0;
  uint8_t readerStatusBarBottom = 1;
  uint8_t autoPageTurnOption = 0;
  uint8_t cbzViewMode = 0;
  uint8_t cbzZoomLevel = 0;
  uint8_t cbzReadingDirection = 0;
  char sdFontFamilyName[32] = {};
};

inline bool operator==(const ReaderSettingsSnapshot& left, const ReaderSettingsSnapshot& right) {
  return left.orientation == right.orientation && left.fontFamily == right.fontFamily &&
         left.fontSize == right.fontSize &&
         std::strncmp(left.readerFontFamilyId, right.readerFontFamilyId, sizeof(left.readerFontFamilyId)) == 0 &&
         left.fontSizePt == right.fontSizePt && left.epubPublisherFontFamilyId == right.epubPublisherFontFamilyId &&
         left.lineSpacingPercent == right.lineSpacingPercent && left.paragraphAlignment == right.paragraphAlignment &&
         left.extraParagraphSpacing == right.extraParagraphSpacing &&
         left.forceParagraphIndents == right.forceParagraphIndents && left.screenMargin == right.screenMargin &&
         left.hyphenationEnabled == right.hyphenationEnabled && left.embeddedStyle == right.embeddedStyle &&
         left.readerDarkMode == right.readerDarkMode && left.textAntiAliasing == right.textAntiAliasing &&
         left.textDarkness == right.textDarkness && left.wordSpacing == right.wordSpacing &&
         left.characterSpacing == right.characterSpacing && left.focusReadingEnabled == right.focusReadingEnabled &&
         left.guideDots == right.guideDots && left.highlightColor == right.highlightColor &&
         left.imageRendering == right.imageRendering && left.xtcReadingDirection == right.xtcReadingDirection &&
         left.xtcPageFitMode == right.xtcPageFitMode && left.xtcStatusBarMode == right.xtcStatusBarMode &&
         left.readerStatusBarTop == right.readerStatusBarTop &&
         left.readerStatusBarBottom == right.readerStatusBarBottom &&
         left.autoPageTurnOption == right.autoPageTurnOption && left.cbzViewMode == right.cbzViewMode &&
         left.cbzZoomLevel == right.cbzZoomLevel && left.cbzReadingDirection == right.cbzReadingDirection &&
         std::strncmp(left.sdFontFamilyName, right.sdFontFamilyName, sizeof(left.sdFontFamilyName)) == 0;
}
inline bool operator!=(const ReaderSettingsSnapshot& left, const ReaderSettingsSnapshot& right) {
  return !(left == right);
}

// Stores a single active book override plus a small set of named reusable
// reader presets. Files are keyed by a stable path hash and include the source
// path to detect a collision before settings are ever applied.
class ReaderPersonalizationStore final {
 public:
  static constexpr uint8_t SCHEMA_VERSION = 1;
  static constexpr size_t MAX_PRESETS = 24;
  static constexpr size_t MAX_PRESET_NAME = 32;

  static bool enterBook(const std::string& path);
  static bool leaveBook();
  static bool isActive();
  static bool hasBookOverride();
  static bool saveCurrent();
  static bool saveGlobalSettings();
  static bool resetBookToGlobal();

  static std::vector<std::string> listPresets();
  static bool savePreset(const std::string& name, const ReaderSettingsSnapshot& settings);
  static bool saveCurrentAsPreset(const std::string& name);
  static bool loadPreset(const std::string& name, ReaderSettingsSnapshot& settings);
  static bool applyPresetToCurrentBook(const std::string& name);
  static bool duplicatePreset(const std::string& source, const std::string& destination);
  static bool renamePreset(const std::string& source, const std::string& destination);
  static bool removePreset(const std::string& name);
  static std::string sanitizeName(const std::string& name);

 private:
  static ReaderSettingsSnapshot capture(const CrossPointSettings& settings);
  static void apply(const ReaderSettingsSnapshot& snapshot, CrossPointSettings& settings);
  static std::string bookPathFor(const std::string& path);
  static std::string presetPathFor(const std::string& name);
};

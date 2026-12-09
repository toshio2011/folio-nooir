#pragma once

#include <cstdint>

class CrossPointSettings {
 public:
  static constexpr uint8_t ORIENTATION_COUNT = 4;
  static constexpr uint8_t FONT_SIZE_COUNT = 4;
  static constexpr uint8_t MEDIUM = 1;
  static constexpr uint8_t LINE_SPACING_MIN_PERCENT = 70;
  static constexpr uint8_t LINE_SPACING_MAX_PERCENT = 200;
  static constexpr uint8_t PARAGRAPH_ALIGNMENT_COUNT = 5;
  static constexpr uint8_t JUSTIFIED = 0;
  static constexpr uint8_t SCREEN_MARGIN_MIN = 0;
  static constexpr uint8_t SCREEN_MARGIN_MAX = 40;
  static constexpr uint8_t IMAGE_RENDERING_COUNT = 3;
  static constexpr uint8_t IMAGES_DISPLAY = 0;
  static constexpr uint8_t XTC_PAGE_FIT_MODE_COUNT = 2;
  static constexpr uint8_t XTC_FIT_CONTAIN = 0;
  static constexpr uint8_t XTC_STATUS_BAR_MODE_COUNT = 4;
  static constexpr uint8_t XTC_STATUS_BAR_HIDE = 0;
  static constexpr uint8_t CBZ_VIEW_MODE_COUNT = 4;

  uint8_t orientation = 0;
  uint8_t fontFamily = 0;
  uint8_t fontSize = MEDIUM;
  char readerFontFamilyId[24] = "lexend-deca";
  uint8_t fontSizePt = 14;
  uint64_t epubPublisherFontFamilyId = 0;
  uint8_t lineSpacingPercent = 100;
  uint8_t paragraphAlignment = JUSTIFIED;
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
  uint8_t xtcPageFitMode = XTC_FIT_CONTAIN;
  uint8_t xtcStatusBarMode = XTC_STATUS_BAR_HIDE;
  uint8_t readerStatusBarTop = 0;
  uint8_t readerStatusBarBottom = 1;
  uint8_t autoPageTurnOption = 0;
  uint8_t cbzViewMode = 0;
  uint8_t cbzZoomLevel = 0;
  uint8_t cbzReadingDirection = 0;
  char sdFontFamilyName[32] = "";

  bool saveToFile() { return true; }
};

extern CrossPointSettings SETTINGS;

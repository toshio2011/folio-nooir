#include "VisualPreviewActivity.h"

#include <GfxRenderer.h>

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "components/themes/BookCoverTreatment.h"
#include "components/UITheme.h"
#include "components/themes/folio_nooir/FolioNooirTheme.h"
#include "util/SpineFinishPalette.h"
#include "fontIds.h"

namespace {
constexpr StrId kFeaturedFieldLabels[] = {
    StrId::STR_FEATURED_SHOW_COVER,       StrId::STR_FEATURED_SHOW_FILE_TYPE,
    StrId::STR_FEATURED_SHOW_AUTHOR,
    StrId::STR_FEATURED_SHOW_SYNOPSIS,    StrId::STR_FEATURED_SHOW_STATUS,
    StrId::STR_FEATURED_SHOW_PROGRESS,    StrId::STR_FEATURED_SHOW_STARTED,
    StrId::STR_FEATURED_SHOW_FINISHED,    StrId::STR_FEATURED_SHOW_READING_TIME,
    StrId::STR_FEATURED_SHOW_SESSIONS,
};
constexpr uint8_t CrossPointSettings::*kFeaturedFieldSettings[] = {
    &CrossPointSettings::featuredShowCover,       &CrossPointSettings::featuredShowFileType,
    &CrossPointSettings::featuredShowAuthor,
    &CrossPointSettings::featuredShowSynopsis,    &CrossPointSettings::featuredShowStatus,
    &CrossPointSettings::featuredShowProgress,    &CrossPointSettings::featuredShowStartedDate,
    &CrossPointSettings::featuredShowFinishedDate, &CrossPointSettings::featuredShowReadingTime,
    &CrossPointSettings::featuredShowSessions,
};
constexpr StrId kCoverProgressOptions[] = {
    StrId::STR_NONE_OPT, StrId::STR_PLAIN_PERCENTAGE, StrId::STR_BOOKMARK_RIBBON,
    StrId::STR_LIBRARY_LABEL, StrId::STR_READING_STRIP, StrId::STR_CORNER_BADGE,
};
constexpr StrId kSpineDecorationOptions[] = {
    StrId::STR_SPINE_BALANCED, StrId::STR_SPINE_SUBTLE, StrId::STR_SPINE_EXPRESSIVE, StrId::STR_SPINE_BOOKISH,
};
constexpr StrId kSpineAppearanceOptions[] = {
    StrId::STR_SPINE_ALL_SPINES, StrId::STR_SPINE_SPINES_AND_COVERS, StrId::STR_SPINE_COVERS_ONLY,
};
constexpr StrId kSpineFinishOptions[] = {
    StrId::STR_SPINE_CLASSIC, StrId::STR_SPINE_SHADED, StrId::STR_SPINE_ILLUSTRATED,
};
constexpr StrId kPreviewTabs[] = {StrId::STR_FEATURED, StrId::STR_COVER, StrId::STR_SPINE};

uint32_t sampleHash(const uint32_t seed, const uint32_t index) {
  uint32_t value = seed ^ (index * 0x9E3779B9u);
  value ^= value >> 16;
  value *= 0x7FEB352Du;
  value ^= value >> 15;
  value *= 0x846CA68Bu;
  return value ^ (value >> 16);
}

void drawPreviewPattern(const GfxRenderer& renderer, const int x, const int y, const int width, const int height,
                        const uint8_t shade, const uint32_t seed) {
  if (width <= 0 || height <= 0 || shade == 0) return;
  const auto pattern = SpineFinishPalette::pattern(shade, seed);
  const bool darkMode = renderer.isDarkMode();
  for (int py = y; py < y + height; ++py) {
    for (int px = x; px < x + width; ++px) {
      renderer.drawPixel(px, py, SpineFinishPalette::inputStateForOutput(
                                      SpineFinishPalette::outputBlackAt(pattern, px, py), darkMode));
    }
  }
}
}  // namespace

VisualPreviewActivity::VisualPreviewActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : Activity("VisualPreview", renderer, mappedInput) {
  tabs_.reserve(3);
  tabKinds_.reserve(3);
  if (SETTINGS.uiTheme == CrossPointSettings::UI_THEME::FOLIO_NOOIR) {
    tabs_.push_back({I18N.get(kPreviewTabs[0]), false});
    tabKinds_.push_back(Tab::Featured);
  } else {
    tab_ = Tab::Cover;
  }
  tabs_.push_back({I18N.get(kPreviewTabs[1]), false});
  tabKinds_.push_back(Tab::Cover);
  tabs_.push_back({I18N.get(kPreviewTabs[2]), false});
  tabKinds_.push_back(Tab::Spine);
}

void VisualPreviewActivity::onEnter() {
  Activity::onEnter();
  for (size_t index = 0; index < featuredPreview_.size(); ++index) {
    featuredPreview_[index] = SETTINGS.*kFeaturedFieldSettings[index] ? 1 : 0;
  }
  coverProgressPreview_ = SETTINGS.coverProgressStyle;
  recentLayoutPreview_ = SETTINGS.recentBookLayout;
  finishedLayoutPreview_ = SETTINGS.finishedBookLayout;
  spineAppearancePreview_ = SETTINGS.spineAppearanceMode;
  spineDecorationPreview_ = SETTINGS.spineDecorationStyle;
  spineFinishPreview_ = SETTINGS.spineFinish;
  confirmPressSinceEntry_ = false;
  confirmPressConsumed_ = false;
  touchDownSinceEntry_ = false;
  selectedRow_ = 0;
  requestUpdate();
}

int VisualPreviewActivity::rowCount() const {
  switch (tab_) {
    case Tab::Featured: return static_cast<int>(std::size(kFeaturedFieldLabels));
    case Tab::Cover: return 1;
    case Tab::Spine: return 6;
  }
  return 0;
}

int VisualPreviewActivity::previewPanelHeight(const int availableHeight) const {
  const int controlReserve = tab_ == Tab::Featured ? 150 : tab_ == Tab::Cover ? 54 : 206;
  const int maxPreviewHeight = tab_ == Tab::Cover ? 250 : 190;
  return std::max(80, std::min(maxPreviewHeight, availableHeight - controlReserve - 8));
}

void VisualPreviewActivity::selectTab(const int index) {
  if (tabKinds_.empty()) return;
  const int clamped = std::clamp(index, 0, static_cast<int>(tabKinds_.size()) - 1);
  const Tab selectedTab = tabKinds_[static_cast<size_t>(clamped)];
  if (tab_ == selectedTab) return;
  tab_ = selectedTab;
  selectedRow_ = 0;
  requestUpdate();
}

void VisualPreviewActivity::showEnumPicker(const StrId title, const StrId* values, const size_t count,
                                           const uint8_t current, const PreviewEnumField field) {
  const int initial = current < count ? current : 0;
  optionPopup_.show(title, values, static_cast<int>(count), initial,
                    [this, field](const int index) { commitEnumPreview(field, static_cast<uint8_t>(index)); });
  requestUpdate();
}

void VisualPreviewActivity::commitEnumPreview(const PreviewEnumField field, const uint8_t value) {
  uint8_t* previewValue = nullptr;
  uint8_t CrossPointSettings::*setting = nullptr;
  switch (field) {
    case PreviewEnumField::CoverProgress:
      previewValue = &coverProgressPreview_;
      setting = &CrossPointSettings::coverProgressStyle;
      break;
    case PreviewEnumField::SpineAppearance:
      previewValue = &spineAppearancePreview_;
      setting = &CrossPointSettings::spineAppearanceMode;
      break;
    case PreviewEnumField::SpineDecoration:
      previewValue = &spineDecorationPreview_;
      setting = &CrossPointSettings::spineDecorationStyle;
      break;
    case PreviewEnumField::SpineFinish:
      previewValue = &spineFinishPreview_;
      setting = &CrossPointSettings::spineFinish;
      break;
  }
  if (!previewValue || !setting || *previewValue == value) return;
  *previewValue = value;
  SETTINGS.*setting = value;
  SETTINGS.saveToFile();
  requestUpdate();
}

void VisualPreviewActivity::activateRow() {
  if (tab_ == Tab::Featured) {
    if (selectedRow_ >= std::size(kFeaturedFieldSettings)) return;
    const auto setting = kFeaturedFieldSettings[selectedRow_];
    featuredPreview_[selectedRow_] = featuredPreview_[selectedRow_] ? 0 : 1;
    SETTINGS.*setting = featuredPreview_[selectedRow_];
    SETTINGS.saveToFile();
    requestUpdate();
    return;
  }

  if (tab_ == Tab::Cover) {
    showEnumPicker(StrId::STR_COVER_PROGRESS_STYLE, kCoverProgressOptions, std::size(kCoverProgressOptions),
                   coverProgressPreview_, PreviewEnumField::CoverProgress);
    return;
  }

  switch (selectedRow_) {
    case 0:
      spineTarget_ = spineTarget_ == 0 ? 1 : 0;
      requestUpdate();
      break;
    case 1: {
      uint8_t& previewLayout = spineTarget_ == 0 ? recentLayoutPreview_ : finishedLayoutPreview_;
      uint8_t& settingLayout = spineTarget_ == 0 ? SETTINGS.recentBookLayout : SETTINGS.finishedBookLayout;
      const uint8_t next = previewLayout == CrossPointSettings::FOLIO_LAYOUT_SPINE
                               ? CrossPointSettings::FOLIO_LAYOUT_TWO_ROW_SPINE
                               : CrossPointSettings::FOLIO_LAYOUT_SPINE;
      if (previewLayout != next) {
        previewLayout = next;
        settingLayout = next;
        SETTINGS.saveToFile();
      }
      requestUpdate();
      break;
    }
    case 2:
      showEnumPicker(StrId::STR_SPINE_DECORATION, kSpineDecorationOptions,
                     std::size(kSpineDecorationOptions), spineDecorationPreview_,
                     PreviewEnumField::SpineDecoration);
      break;
    case 3:
      showEnumPicker(StrId::STR_SPINE_FINISH, kSpineFinishOptions, std::size(kSpineFinishOptions),
                     spineFinishPreview_, PreviewEnumField::SpineFinish);
      break;
    case 4:
      showEnumPicker(StrId::STR_SPINE_APPEARANCE, kSpineAppearanceOptions,
                     std::size(kSpineAppearanceOptions), spineAppearancePreview_,
                     PreviewEnumField::SpineAppearance);
      break;
    case 5:
      rerollSeed_ += 0x9E3779B9u;
      requestUpdate();
      break;
    default:
      break;
  }
}

bool VisualPreviewActivity::handleTouch(const int listTop, const int listHeight, const int controlColumns,
                                        const int rowHeight) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int tabTop = metrics.topPadding + metrics.headerHeight;
  int x = 0;
  int y = 0;
  const auto tabIndex = [this, tabTop, &metrics](const int tx, const int ty) {
    int index = -1;
    GUI.tabIndexFromPoint(renderer, Rect{0, tabTop, renderer.getScreenWidth(), metrics.tabBarHeight}, tabs_, tx, ty,
                          index);
    return index;
  };

  if (mappedInput.wasScreenTouchDown(x, y)) {
    touchDownSinceEntry_ = true;
    const int index = tabIndex(x, y);
    if (index >= 0) {
      selectTab(index);
      return true;
    }
    if (y >= listTop && y < listTop + listHeight && rowHeight > 0) {
      const int colWidth = renderer.getScreenWidth() / std::max(1, controlColumns);
      const int row = (y - listTop) / rowHeight;
      const int col = std::clamp(x / std::max(1, colWidth), 0, controlColumns - 1);
      const int index = row * controlColumns + col;
      if (index >= 0 && index < rowCount() && selectedRow_ != index) {
        selectedRow_ = static_cast<uint8_t>(index);
        requestUpdate();
      }
      return true;
    }
  }

  if (mappedInput.wasScreenTapped(x, y)) {
    const bool explicitTouch = touchDownSinceEntry_;
    touchDownSinceEntry_ = false;
    if (!explicitTouch) return true;

    const int index = tabIndex(x, y);
    if (index >= 0) {
      selectTab(index);
      return true;
    }
    if (y >= listTop && y < listTop + listHeight && rowHeight > 0) {
      const int colWidth = renderer.getScreenWidth() / std::max(1, controlColumns);
      const int row = (y - listTop) / rowHeight;
      const int col = std::clamp(x / std::max(1, colWidth), 0, controlColumns - 1);
      const int index = row * controlColumns + col;
      if (index >= 0 && index < rowCount()) {
        selectedRow_ = static_cast<uint8_t>(index);
        activateRow();
      }
      return true;
    }
  }
  return false;
}

void VisualPreviewActivity::loop() {
  const bool confirmPressed = mappedInput.wasPressed(MappedInputManager::Button::Confirm);
  if (confirmPressed) confirmPressSinceEntry_ = true;
  const bool popupWasActive = optionPopup_.isActive();
  if (optionPopup_.handleInput(mappedInput, [this] { requestUpdate(); })) {
    if (popupWasActive && confirmPressed) confirmPressConsumed_ = true;
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      confirmPressSinceEntry_ = false;
      confirmPressConsumed_ = false;
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  const auto currentTab = std::find(tabKinds_.begin(), tabKinds_.end(), tab_);
  const int tabCount = static_cast<int>(tabKinds_.size());
  const int currentTabIndex = currentTab == tabKinds_.end()
                                  ? 0
                                  : static_cast<int>(std::distance(tabKinds_.begin(), currentTab));
  if (mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    selectTab((currentTabIndex + tabCount - 1) % tabCount);
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    selectTab((currentTabIndex + 1) % tabCount);
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int top = metrics.topPadding + metrics.headerHeight + metrics.tabBarHeight + metrics.verticalSpacing;
  const int bottom = renderer.getScreenHeight() - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const int previewHeight = previewPanelHeight(bottom - top);
  const int controlTop = top + previewHeight + metrics.verticalSpacing;
  const int controlHeight = std::max(0, bottom - controlTop);
  const int columns = tab_ == Tab::Featured ? 2 : 1;
  const int rows = columns == 2 ? (rowCount() + 1) / 2 : rowCount();
  const int rowHeight = tab_ == Tab::Cover ? std::min(controlHeight, 54)
                                           : (rows > 0 ? controlHeight / rows : 0);
  if (handleTouch(controlTop, controlHeight, columns, rowHeight)) return;

  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    selectedRow_ = selectedRow_ == 0 ? static_cast<uint8_t>(rowCount() - 1) : selectedRow_ - 1;
    requestUpdate();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    selectedRow_ = static_cast<uint8_t>((selectedRow_ + 1) % std::max(1, rowCount()));
    requestUpdate();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (confirmPressSinceEntry_ && !confirmPressConsumed_) activateRow();
    confirmPressSinceEntry_ = false;
    confirmPressConsumed_ = false;
  }
}

void VisualPreviewActivity::renderFeatured(const int x, const int y, const int width, const int height) {
  renderer.fillRect(x, y, width, height, false);
  renderer.drawRect(x, y, width, height, true);
  const int inset = 10;
  const int coverWidth = featuredPreview_[0] ? std::min(112, (width - inset * 3) / 3) : 0;
  const int coverHeight = std::min(height - inset * 2, 176);
  if (coverWidth > 0) {
    const int coverX = x + inset;
    const int coverY = y + (height - coverHeight) / 2;
    renderer.fillRectDither(coverX, coverY, coverWidth, coverHeight, Color::LightGray);
    renderer.drawRect(coverX + 6, coverY + 7, coverWidth - 12, coverHeight - 14, true);
    renderer.drawCenteredText(SMALL_FONT_ID, coverY + coverHeight / 2, "SAMPLE", true);
    BookCoverTreatment::drawFrame(renderer, coverX, coverY, coverWidth, coverHeight, false, true);
    BookCoverTreatment::drawProgress(renderer, coverX, coverY, coverWidth, coverHeight, 62, false, true);
  }

  const int textX = coverWidth > 0 ? x + inset * 2 + coverWidth : x + inset;
  const int textWidth = std::max(1, x + width - inset - textX);
  const int badgeWidth = featuredPreview_[1]
                             ? FolioNooirTheme::featuredFormatBadgeLabelWidth(renderer, "EPUB")
                             : 0;
  const int titleWidth = std::max(1, textWidth - badgeWidth - (badgeWidth > 0 ? 8 : 0));
  const int titleLineHeight = std::max(1, renderer.getLineHeight(UI_12_FONT_ID));
  const int smallLineHeight = std::max(1, renderer.getLineHeight(SMALL_FONT_ID));
  const int metadataLineHeight = smallLineHeight + 1;
  const int textTop = y + inset + 2;
  const int panelBottom = y + height - 2;
  const int usableTextHeight = std::max(0, panelBottom - textTop);
  const bool showAuthor = featuredPreview_[2] != 0;
  const bool showSynopsis = featuredPreview_[3] != 0;
  const bool showCompactMetadata = featuredPreview_[4] || featuredPreview_[5] || featuredPreview_[8] ||
                                   featuredPreview_[9];
  const bool showDates = featuredPreview_[6] || featuredPreview_[7];
  const int authorHeight = showAuthor ? renderer.getLineHeight(UI_10_FONT_ID) + 3 : 0;
  const int metadataHeight = showCompactMetadata
                                 ? metadataLineHeight + (featuredPreview_[5] ? 10 : 0)
                                 : 0;
  const int datesHeight = showDates ? metadataLineHeight : 0;
  const bool titleOnly = !showAuthor && !showSynopsis && !showCompactMetadata && !showDates;
  const int titleAvailableHeight =
      std::max(0, usableTextHeight - authorHeight - metadataHeight - datesHeight -
                       (showSynopsis ? smallLineHeight : 0));
  const int titleAvailableLines = titleAvailableHeight / titleLineHeight;
  const int titleMaxLines = titleOnly ? std::max(1, usableTextHeight / titleLineHeight)
                             : showSynopsis ? std::max(1, std::min(2, titleAvailableLines))
                                            : std::max(1, titleAvailableLines);
  const auto titleLines = renderer.wrappedText(UI_12_FONT_ID, "The Lantern Shore and the Map of Quiet Places",
                                               titleWidth, titleMaxLines);
  int cursorY = titleOnly
                    ? textTop + (usableTextHeight - static_cast<int>(titleLines.size()) * titleLineHeight) / 2
                    : textTop;
  const int titleY = cursorY;
  for (const auto& line : titleLines) {
    if (cursorY + titleLineHeight > panelBottom) break;
    renderer.drawText(UI_12_FONT_ID, textX, cursorY, line.c_str(), true, EpdFontFamily::BOLD);
    cursorY += titleLineHeight;
  }
  if (badgeWidth > 0) {
    FolioNooirTheme::drawFeaturedFormatBadgeLabel(renderer, "EPUB", textX + textWidth, titleY - 3);
  }
  if (showAuthor) {
    renderer.drawText(UI_10_FONT_ID, textX, cursorY, "M. N. Faris");
    cursorY += authorHeight;
  }
  if (showSynopsis) {
    const int synopsisAvailableHeight = std::max(0, panelBottom - cursorY - metadataHeight - datesHeight);
    const int synopsisMaxLines = synopsisAvailableHeight >= smallLineHeight
                                     ? 1 + (synopsisAvailableHeight - smallLineHeight) / metadataLineHeight
                                     : 0;
    if (synopsisMaxLines > 0) {
      const auto synopsisLines = renderer.wrappedText(
          SMALL_FONT_ID,
          "A quiet story of maps, memory, and the places we carry with us. Small choices reshape a familiar coast. "
          "Old letters reveal a path home. Every harbor keeps a different story.",
          textWidth, synopsisMaxLines);
      for (const auto& line : synopsisLines) {
        if (cursorY + smallLineHeight > panelBottom) break;
        renderer.drawText(SMALL_FONT_ID, textX, cursorY, line.c_str());
        cursorY += metadataLineHeight;
      }
    }
  }

  if (showCompactMetadata && cursorY + smallLineHeight <= panelBottom) {
    char compactMetadata[112] = {};
    size_t length = 0;
    const auto appendComponent = [&compactMetadata, &length](const char* component) {
      if (component == nullptr || component[0] == '\0' || length >= sizeof(compactMetadata) - 1) return;
      const size_t remaining = sizeof(compactMetadata) - length;
      const int written = snprintf(compactMetadata + length, remaining, "%s%s", length > 0 ? " · " : "", component);
      if (written > 0) length += std::min(static_cast<size_t>(written), remaining - 1);
    };
    if (featuredPreview_[4]) appendComponent("Ongoing");
    if (featuredPreview_[5]) appendComponent("62%");
    if (featuredPreview_[8]) appendComponent("43 min");
    if (featuredPreview_[9]) appendComponent("22 sessions");
    renderer.drawText(SMALL_FONT_ID, textX, cursorY, compactMetadata);
    cursorY += metadataLineHeight;
    if (featuredPreview_[5] && cursorY + 7 <= panelBottom) {
      const int progressY = cursorY + 1;
      renderer.drawRect(textX, progressY, textWidth, 7);
      const int fillWidth = std::max(0, textWidth - 2) * 62 / 100;
      if (fillWidth > 0) renderer.fillRect(textX + 1, progressY + 1, fillWidth, 5);
      cursorY = progressY + 9;
    }
  }
  if (showDates && cursorY + smallLineHeight <= panelBottom) {
    const char* dates = featuredPreview_[6] && featuredPreview_[7]
                            ? "Started 2026-02-14 · Finished 2026-10-02"
                            : (featuredPreview_[6] ? "Started · 2026-02-14" : "Finished · 2026-10-02");
    const std::string fitted = renderer.truncatedText(SMALL_FONT_ID, dates, textWidth);
    renderer.drawText(SMALL_FONT_ID, textX, cursorY, fitted.c_str());
    cursorY += metadataLineHeight;
  }
}

void VisualPreviewActivity::renderCover(const int x, const int y, const int width, const int height) {
  const int coverHeight = std::min(height - 28, 260);
  const int coverWidth = std::min(width - 32, coverHeight * 2 / 3);
  const int coverX = x + (width - coverWidth) / 2;
  const int coverY = y + 6;
  renderer.fillRectDither(coverX, coverY, coverWidth, coverHeight, Color::LightGray);
  renderer.drawRect(coverX + 9, coverY + 12, coverWidth - 18, coverHeight - 24, true);
  renderer.drawCenteredText(UI_10_FONT_ID, coverY + coverHeight / 2, "SAMPLE COVER", true);
  BookCoverTreatment::drawFrame(renderer, coverX, coverY, coverWidth, coverHeight, true, true);
  BookCoverTreatment::drawProgress(renderer, coverX, coverY, coverWidth, coverHeight, 62, true, true);
  const StrId choice = kCoverProgressOptions[coverProgressPreview_ < std::size(kCoverProgressOptions)
                                                ? coverProgressPreview_
                                                : CrossPointSettings::COVER_PROGRESS_BOOKMARK];
  const char* label = I18N.get(choice);
  renderer.drawCenteredText(UI_10_FONT_ID, y + height - 18, label, true);
}

void VisualPreviewActivity::renderSpine(const int x, const int y, const int width, const int height) {
  renderer.fillRect(x, y, width, height, false);
  renderer.drawRect(x, y, width, height, true);
  const uint8_t layout = spineTarget_ == 0 ? recentLayoutPreview_ : finishedLayoutPreview_;
  const bool twoRows = layout == CrossPointSettings::FOLIO_LAYOUT_TWO_ROW_SPINE;
  const int rowCount = twoRows ? 2 : 1;
  const uint8_t appearance = spineAppearancePreview_ < CrossPointSettings::SPINE_APPEARANCE_MODE_COUNT
                                 ? spineAppearancePreview_
                                 : CrossPointSettings::SPINE_APPEARANCE_ALL_SPINES;
  const int rowHeight = (height - 24) / rowCount;
  const int margin = 16;

  for (int row = 0; row < rowCount; ++row) {
    const int rowTop = y + 8 + row * rowHeight;
    const int shelfY = rowTop + rowHeight - 20;
    const int shelfX = x + margin;
    const int shelfWidth = width - margin * 2;
    const int bookLimit = shelfX + shelfWidth - 48;
    int cursor = shelfX + 4;
    const int bookCount = twoRows ? 8 : 7;
    for (int book = 0; book < bookCount; ++book) {
      const uint32_t hash = sampleHash(rerollSeed_ + static_cast<uint32_t>(row * 61), static_cast<uint32_t>(book));
      const int gap = twoRows ? 3 : 4;
      const int targetWidth = twoRows ? 35 : 42;
      const int variation = twoRows ? 9 : 16;
      const int availableHeight = std::max(24, rowHeight - 28);
      const int heightVariation = std::max(1, availableHeight / 5);
      const int bookHeight = std::max(24, availableHeight - static_cast<int>((hash >> 8) % heightVariation));
      const bool coverFace = appearance == CrossPointSettings::SPINE_APPEARANCE_COVERS_ONLY ||
                             (appearance == CrossPointSettings::SPINE_APPEARANCE_SPINES_AND_COVERS &&
                              sampleHash(0x43E219u, static_cast<uint32_t>(book + row * 17)) % 4u == 0u);
      const int faceWidth = std::max(targetWidth, bookHeight * 2 / 3);
      const int plannedWidth = coverFace ? faceWidth : targetWidth + static_cast<int>(hash % variation) - variation / 2;
      const int bookWidth = std::min(plannedWidth, bookLimit - cursor - 2);
      if (bookWidth < 12) break;
      const int bookY = shelfY - bookHeight;
      const bool bookish = spineDecorationPreview_ == CrossPointSettings::SPINE_DECORATION_BOOKISH;
      const bool illustratedSample = spineFinishPreview_ == CrossPointSettings::SPINE_FINISH_ILLUSTRATED &&
                                     (hash % 3u) == 0u && bookWidth >= 28 && bookHeight >= 78 && !coverFace;
      const bool ink = !renderer.isDarkMode();
      if (spineFinishPreview_ == CrossPointSettings::SPINE_FINISH_CLASSIC) {
        // Classic remains the original clean monochrome sample for each
        // decoration, with the same theme-aware paper/ink relationship.
        const uint8_t tone = static_cast<uint8_t>(hash & 7u);
        if (renderer.isDarkMode()) {
          renderer.fillRect(cursor, bookY, bookWidth, bookHeight, true);
        } else if (bookish) {
          renderer.fillRect(cursor, bookY, bookWidth, bookHeight, tone == 0u);
          if (tone >= 1u && tone <= 3u)
            drawPreviewPattern(renderer, cursor + 2, bookY + 2, std::max(1, bookWidth - 4),
                               std::max(1, bookHeight - 4), 1, hash);
        } else {
          const Color classicTone = tone == 4u || tone == 5u ? Color::LightGray
                                    : tone >= 6u            ? Color::DarkGray
                                                            : Color::White;
          renderer.fillRectDither(cursor, bookY, bookWidth, bookHeight, classicTone);
        }
      } else {
        renderer.fillRect(cursor, bookY, bookWidth, bookHeight, renderer.isDarkMode());
        drawPreviewPattern(renderer, cursor + 3, bookY + 3, std::max(1, bookWidth - 6),
                           std::max(1, bookHeight - 6), 1u + static_cast<uint8_t>(hash & 1u), hash);
        drawPreviewPattern(renderer, cursor + 2, bookY + 10, 2, std::max(1, bookHeight - 20),
                           1, hash >> 3);
        drawPreviewPattern(renderer, cursor + bookWidth - 4, bookY + 10, 2,
                           std::max(1, bookHeight - 20), 1, hash >> 5);
        drawPreviewPattern(renderer, cursor + 5, bookY + 15, std::max(1, bookWidth - 10), 3, 2, hash >> 8);
      }
      renderer.drawRect(cursor, bookY, bookWidth, bookHeight, ink);

      if (coverFace) {
        const char* coverTitle = book % 2 == 0 ? "LANTERN" : "FIELD NOTES";
        const std::string fitted = renderer.truncatedText(UI_10_FONT_ID, coverTitle, std::max(1, bookWidth - 6));
        const int textWidth = renderer.getTextWidth(UI_10_FONT_ID, fitted.c_str());
        renderer.drawText(UI_10_FONT_ID, cursor + (bookWidth - textWidth) / 2,
                          bookY + bookHeight / 2, fitted.c_str(), ink);
      }

      uint32_t styleRoll = (hash >> 16) & 7u;
      if (coverFace) styleRoll = 0;
      if (spineDecorationPreview_ == CrossPointSettings::SPINE_DECORATION_SUBTLE && styleRoll < 5) styleRoll = 0;
      if (spineDecorationPreview_ == CrossPointSettings::SPINE_DECORATION_BALANCED && styleRoll < 3)
        styleRoll = 0;
      if (styleRoll != 0) {
        switch ((hash >> 20) % 4u) {
          case 0:
            renderer.drawLine(cursor + 3, bookY + 8, cursor + bookWidth - 3, bookY + 8, ink);
            break;
          case 1:
            renderer.drawLine(cursor + 3, shelfY - 8, cursor + bookWidth - 3, shelfY - 8, ink);
            break;
          case 2:
            renderer.drawLine(cursor + 4, bookY + 9, cursor + 4, shelfY - 8, ink);
            break;
          default:
            renderer.drawRect(cursor + 4, bookY + 7, std::max(1, bookWidth - 8), 8, ink);
            break;
        }
      }
      if (bookish && !coverFace && bookWidth >= 28 && bookHeight >= 60) {
        const int paperHeight = std::clamp(bookHeight / 11, 9, 14);
        renderer.fillRect(cursor + 5, bookY + 5, bookWidth - 10, paperHeight, renderer.isDarkMode());
        renderer.drawRect(cursor + 5, bookY + 5, bookWidth - 10, paperHeight, ink);
        for (int x = cursor + 8; x < cursor + bookWidth - 7; x += 4) {
          renderer.drawLine(x, bookY + 7, x, bookY + paperHeight + 2, ink);
        }
        renderer.drawLine(cursor + 3, bookY + paperHeight + 10, cursor + bookWidth - 4,
                          bookY + paperHeight + 10, ink);
        renderer.drawLine(cursor + 4, shelfY - 9, cursor + bookWidth - 4, shelfY - 9, ink);
        renderer.drawLine(cursor + 4, bookY + paperHeight + 13, cursor + 4, shelfY - 11, ink);
        renderer.drawLine(cursor + bookWidth - 5, bookY + paperHeight + 13, cursor + bookWidth - 5,
                          shelfY - 11, ink);
      }
      if (illustratedSample) {
        const int panelWidth = std::min(14, bookWidth - 10);
        const int panelHeight = 18;
        const int panelX = cursor + (bookWidth - panelWidth) / 2;
        const int panelY = shelfY - panelHeight - 7;
        drawPreviewPattern(renderer, panelX, panelY, panelWidth, panelHeight, 1, hash >> 9);
        renderer.drawRect(panelX, panelY, panelWidth, panelHeight, ink);
        renderer.drawLine(panelX + 2, panelY + panelHeight - 5, panelX + panelWidth / 2,
                          panelY + 4, ink);
        renderer.drawLine(panelX + panelWidth / 2, panelY + 4, panelX + panelWidth - 2,
                          panelY + panelHeight - 5, ink);
        renderer.drawLine(panelX + 2, panelY + panelHeight - 3, panelX + panelWidth - 2,
                          panelY + panelHeight - 3, !ink);
      }
      const char* sampleTitle = book % 2 == 0 ? "LANTERN" : "FIELD NOTES";
      if (!coverFace && !twoRows && bookWidth >= 22 && bookHeight >= 78) {
        const int titleFont = bookish ? UI_12_FONT_ID : SMALL_FONT_ID;
        const int titleY = bookY + bookHeight / 2 + (illustratedSample ? 2 : (bookish ? 18 : 23));
        renderer.drawTextRotated90CW(titleFont, cursor + bookWidth / 2, titleY, sampleTitle, ink,
                                     bookish ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
      } else if (!coverFace && twoRows && bookWidth >= 32) {
        renderer.drawCenteredText(SMALL_FONT_ID, bookY + bookHeight / 2, book % 2 == 0 ? "LN" : "FN", ink);
      }
      cursor += bookWidth + gap;
      if (cursor >= bookLimit) break;
    }

    renderer.fillRectDither(shelfX, shelfY, shelfWidth, 16, Color::DarkGray);
    renderer.drawRect(shelfX, shelfY, shelfWidth, 16, !renderer.isDarkMode());
    renderer.drawLine(shelfX + 3, shelfY + 3, shelfX + shelfWidth - 4, shelfY + 3, 2,
                      !renderer.isDarkMode());
    renderer.drawLine(shelfX + 5, shelfY + 10, shelfX + shelfWidth - 6, shelfY + 10,
                      !renderer.isDarkMode());

    const int plantX = shelfX + shelfWidth - 32;
    const int plantBase = shelfY;
    const int plantTop = std::max(rowTop + 10, shelfY - (twoRows ? 46 : 66));
    const int centerX = plantX + 12;
    renderer.drawLine(centerX, plantTop + 8, centerX, plantBase - 4, 2, !renderer.isDarkMode());
    const int leaves = 3 + static_cast<int>(sampleHash(rerollSeed_, static_cast<uint32_t>(row + 99)) % 4u);
    for (int leaf = 0; leaf < leaves; ++leaf) {
      const int offset = leaf / 2 * 7 + 4;
      const bool left = (leaf & 1) == 0;
      const int tipX = centerX + (left ? -1 : 1) * (5 + static_cast<int>((rerollSeed_ >> (leaf % 16)) & 3u));
      const int tipY = plantTop + 7 + offset;
      const int branchY = tipY + 4;
      renderer.drawLine(centerX, branchY, tipX, tipY, 2, !renderer.isDarkMode());
    }
    const int potWidth = 18 + static_cast<int>((rerollSeed_ >> (row * 3)) % 8u);
    renderer.drawRect(centerX - potWidth / 2, plantBase - 8, potWidth, 7, !renderer.isDarkMode());
    renderer.drawLine(centerX - potWidth / 2 + 2, plantBase - 2, centerX + potWidth / 2 - 2,
                      plantBase - 2, !renderer.isDarkMode());
  }
}

void VisualPreviewActivity::renderControls(const int x, const int y, const int width, const int height) {
  if (tab_ == Tab::Featured) {
    constexpr int columns = 2;
    const int rowHeight = height / 5;
    const int cellWidth = width / columns;
    for (size_t i = 0; i < std::size(kFeaturedFieldLabels); ++i) {
      const int row = static_cast<int>(i) / columns;
      const int col = static_cast<int>(i) % columns;
      const int cellX = x + col * cellWidth + 4;
      const int cellY = y + row * rowHeight + 2;
      const int cellH = std::max(18, rowHeight - 4);
      renderer.drawRect(cellX, cellY, cellWidth - 8, cellH,
                        selectedRow_ == i ? 2 : 1, true);
      const bool enabled = featuredPreview_[i] != 0;
      char label[96];
      snprintf(label, sizeof(label), "%s %s", enabled ? "[x]" : "[ ]", I18N.get(kFeaturedFieldLabels[i]));
      const std::string fitted = renderer.truncatedText(UI_10_FONT_ID, label, cellWidth - 18);
      renderer.drawText(UI_10_FONT_ID, cellX + 5, cellY + (cellH - renderer.getLineHeight(UI_10_FONT_ID)) / 2,
                        fitted.c_str());
    }
    return;
  }

  const int rows = rowCount();
  const int rowHeight = tab_ == Tab::Cover ? std::min(height, 54) : (rows > 0 ? height / rows : height);
  for (int row = 0; row < rows; ++row) {
    const int rowY = y + row * rowHeight + 2;
    const int rowH = std::max(20, rowHeight - 4);
    renderer.drawRect(x + 4, rowY, width - 8, rowH, selectedRow_ == row ? 2 : 1, true);
    char value[96];
    const char* title = "";
    if (tab_ == Tab::Cover) {
      title = tr(STR_COVER_PROGRESS_STYLE);
      const uint8_t style = coverProgressPreview_ < std::size(kCoverProgressOptions)
                                ? coverProgressPreview_
                                : CrossPointSettings::COVER_PROGRESS_BOOKMARK;
      snprintf(value, sizeof(value), "%s: %s", title, I18N.get(kCoverProgressOptions[style]));
    } else {
      const uint8_t layout = spineTarget_ == 0 ? recentLayoutPreview_ : finishedLayoutPreview_;
      const bool twoRows = layout == CrossPointSettings::FOLIO_LAYOUT_TWO_ROW_SPINE;
      if (row == 0) {
        title = tr(STR_PREVIEW_TARGET);
        snprintf(value, sizeof(value), "%s: %s", title,
                 I18N.get(spineTarget_ == 0 ? StrId::STR_RECENT : StrId::STR_FINISHED));
      } else if (row == 1) {
        title = tr(STR_LAYOUT_SPINE);
        snprintf(value, sizeof(value), "%s: %s", title,
                 I18N.get(twoRows ? StrId::STR_LAYOUT_TWO_ROW_SPINE : StrId::STR_LAYOUT_SPINE));
      } else if (row == 2) {
        const uint8_t style = spineDecorationPreview_ < std::size(kSpineDecorationOptions)
                                  ? spineDecorationPreview_
                                  : CrossPointSettings::SPINE_DECORATION_BALANCED;
        title = tr(STR_SPINE_DECORATION);
        snprintf(value, sizeof(value), "%s: %s", title, I18N.get(kSpineDecorationOptions[style]));
      } else if (row == 3) {
        const uint8_t style = spineFinishPreview_ < std::size(kSpineFinishOptions)
                                  ? spineFinishPreview_
                                  : CrossPointSettings::SPINE_FINISH_CLASSIC;
        title = tr(STR_SPINE_FINISH);
        snprintf(value, sizeof(value), "%s: %s", title, I18N.get(kSpineFinishOptions[style]));
      } else if (row == 4) {
        const uint8_t appearance = spineAppearancePreview_ < std::size(kSpineAppearanceOptions)
                                      ? spineAppearancePreview_
                                      : CrossPointSettings::SPINE_APPEARANCE_ALL_SPINES;
        title = tr(STR_SPINE_APPEARANCE);
        snprintf(value, sizeof(value), "%s: %s", title, I18N.get(kSpineAppearanceOptions[appearance]));
      } else if (row == 5) {
        snprintf(value, sizeof(value), "%s", tr(STR_REROLL_PREVIEW));
      } else {
        value[0] = '\0';
      }
    }
    const std::string fitted = renderer.truncatedText(UI_10_FONT_ID, value, width - 20);
    renderer.drawText(UI_10_FONT_ID, x + 12, rowY + (rowH - renderer.getLineHeight(UI_10_FONT_ID)) / 2,
                      fitted.c_str());
  }
}

void VisualPreviewActivity::render(RenderLock&&) {
  if (optionPopup_.processRender(renderer, mappedInput)) return;

  renderer.clearScreen();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_VISUAL_PREVIEW));
  for (size_t i = 0; i < tabs_.size(); ++i) tabs_[i].selected = tabKinds_[i] == tab_;
  GUI.drawTabBar(renderer, Rect{0, metrics.topPadding + metrics.headerHeight, pageWidth, metrics.tabBarHeight}, tabs_,
                 false);

  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.tabBarHeight + metrics.verticalSpacing;
  const int bottom = pageHeight - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const int previewHeight = previewPanelHeight(bottom - contentTop);
  const int controlTop = contentTop + previewHeight + metrics.verticalSpacing;
  const int controlHeight = std::max(0, bottom - controlTop);
  if (tab_ == Tab::Featured) {
    renderFeatured(8, contentTop, pageWidth - 16, previewHeight);
  } else if (tab_ == Tab::Cover) {
    renderCover(8, contentTop, pageWidth - 16, previewHeight);
  } else {
    renderSpine(8, contentTop, pageWidth - 16, previewHeight);
  }
  renderControls(4, controlTop, pageWidth - 8, controlHeight);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_LEFT), tr(STR_DIR_RIGHT));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  GUI.drawSideButtonHints(renderer, tr(STR_STATS_PREVIOUS_TAB), tr(STR_STATS_NEXT_TAB));
  renderer.displayBuffer();
}

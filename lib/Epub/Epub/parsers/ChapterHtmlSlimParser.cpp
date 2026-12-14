#include "ChapterHtmlSlimParser.h"

#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Utf8.h>
#include <XmlParserUtils.h>
#ifndef SIMULATOR
#include <TaskWatchdog.h>
#endif
#include <expat.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <new>

#include "Epub.h"
#include "Epub/Page.h"
#include "Epub/converters/ImageDecoderFactory.h"
#include "Epub/converters/ImageDimsProbe.h"
#include "Epub/converters/ImageToFramebufferDecoder.h"
#include "Epub/htmlEntities.h"
#include "Epub/parsers/TocNavAmpersandSanitizer.h"
#include "../../../../src/util/EpubDiagnostics.h"

// Minimum file size (in bytes) to show indexing popup - smaller chapters don't benefit from it
constexpr size_t MIN_SIZE_FOR_POPUP = 10 * 1024;  // 10KB
constexpr size_t PARSE_BUFFER_SIZE = 1024;
constexpr size_t PARSER_YIELD_INTERVAL = 8 * 1024;
constexpr size_t MAX_REFERENCED_ANCHORS = 256;
constexpr size_t MAX_UNRESOLVED_INLINE_ANCHORS = 128;

// This number comes from PR #73
// If we have > 750 words buffered up, perform the layout and consume out all but the last line
// There should be enough here to build out 1-2 full pages and doing this will free up a lot of
// memory.
// Spotted when reading Intermezzo, there are some really long text blocks in there.
constexpr size_t TEXT_BLOCK_SOFT_FLUSH_WORDS = 750;

// When CSS is enabled, flush earlier to save RAM. 320 is still more than enough to build a CJK
// page at font size 14
constexpr size_t TEXT_BLOCK_SOFT_FLUSH_WORDS_WITH_CSS = 320;

// Hard cap on the number of anchor IDs recorded per chapter. Legitimate navigation
// anchors (TOC entries, footnotes, cross-references) rarely exceed a few hundred per
// chapter. A runaway count usually means a converter injected machine-generated IDs on
// every text fragment (e.g. Kobo KePub spans). The cap prevents unbounded heap growth
// on resource-constrained devices (~380KB heap). TOC anchors bypass this cap.
constexpr size_t MAX_ANCHORS_PER_CHAPTER = 1024;

// Publisher typography is resolved to the small set of reader fonts already
// registered by the renderer.  These bounds keep malformed CSS from creating
// pathological line boxes or overflowing the compact serialized fields.
constexpr float MIN_EPUB_FONT_SIZE_PT = 8.0f;
constexpr float MAX_EPUB_FONT_SIZE_PT = 72.0f;
constexpr float MIN_EPUB_LINE_HEIGHT_MULTIPLIER = 0.5f;
constexpr float MAX_EPUB_LINE_HEIGHT_MULTIPLIER = 3.0f;
constexpr float CSS_POINTS_TO_PIXELS = 1.3333333f;
constexpr uint16_t MAX_EPUB_LINE_HEIGHT_PX = 256;

constexpr const char* HEADER_TAGS[] = {"h1", "h2", "h3", "h4", "h5", "h6"};
constexpr const char* BLOCK_TAGS[] = {"p", "li", "div", "br", "blockquote", "hgroup", "figure", "figcaption",
                                      "caption",
                                      "header", "footer", "address"};
constexpr const char* BOLD_TAGS[] = {"b", "strong"};
constexpr const char* ITALIC_TAGS[] = {"i", "em"};
constexpr const char* UNDERLINE_TAGS[] = {"u", "ins"};
constexpr const char* LINETHROUGH_TAGS[] = {"del", "s", "strike"};
constexpr const char* IMAGE_TAGS[] = {"img", "image"};
constexpr const char* SKIP_TAGS[] = {"head"};

bool isWhitespace(const char c) { return c == ' ' || c == '\r' || c == '\n' || c == '\t'; }

// Common EPUB redactions use a `.black`/`.redact` span containing a blank, or
// an inline black background. Keep detection deliberately narrow so ordinary
// black text styles are not hidden.
bool isRedactionStyle(const std::string& classAttr, const std::string& styleAttr) {
  const auto hasClassToken = [&classAttr](const char* wanted) {
    size_t start = 0;
    while (start < classAttr.size()) {
      while (start < classAttr.size() && isWhitespace(classAttr[start])) start++;
      size_t end = start;
      while (end < classAttr.size() && !isWhitespace(classAttr[end])) end++;
      if (classAttr.compare(start, end - start, wanted) == 0) return true;
      start = end;
    }
    return false;
  };
  const bool classMatch = hasClassToken("black") || hasClassToken("redact") || hasClassToken("redaction") ||
                          hasClassToken("censor") || hasClassToken("censored");
  const bool styleMatch = styleAttr.find("background-color") != std::string::npos &&
                          (styleAttr.find("black") != std::string::npos || styleAttr.find("#000") != std::string::npos);
  return classMatch || styleMatch;
}

bool containsAsciiFold(const std::string_view value, const std::string_view wanted) {
  if (wanted.empty() || value.size() < wanted.size()) return false;
  for (size_t start = 0; start + wanted.size() <= value.size(); ++start) {
    bool equal = true;
    for (size_t i = 0; i < wanted.size(); ++i) {
      const char left = value[start + i] >= 'A' && value[start + i] <= 'Z'
                            ? static_cast<char>(value[start + i] + ('a' - 'A'))
                            : value[start + i];
      const char right = wanted[i] >= 'A' && wanted[i] <= 'Z'
                             ? static_cast<char>(wanted[i] + ('a' - 'A'))
                             : wanted[i];
      if (left != right) {
        equal = false;
        break;
      }
    }
    if (equal) return true;
  }
  return false;
}

uint8_t semanticFlagsFor(const char* name, const std::string_view classAttr, const std::string_view epubType,
                         const std::string_view role) {
  const bool verse = containsAsciiFold(classAttr, "verse") || containsAsciiFold(epubType, "verse") ||
                     containsAsciiFold(role, "poem") || containsAsciiFold(name ? name : "", "verse");
  const bool letter = containsAsciiFold(classAttr, "letter") || containsAsciiFold(epubType, "letter") ||
                      containsAsciiFold(epubType, "correspondence");
  uint8_t flags = (verse ? uint8_t{1 << 0} : 0) | (letter ? uint8_t{1 << 1} : 0);
  if (name && strcasecmp(name, "header") == 0) flags |= uint8_t{1 << 6};
  if (containsAsciiFold(classAttr, "recipient") || containsAsciiFold(epubType, "recipient")) {
    flags |= uint8_t{1 << 2};
  }
  if (containsAsciiFold(classAttr, "salutation") || containsAsciiFold(epubType, "salutation")) {
    flags |= uint8_t{1 << 3};
  }
  if (containsAsciiFold(classAttr, "valediction") || containsAsciiFold(epubType, "valediction") ||
      containsAsciiFold(classAttr, "closing")) {
    flags |= uint8_t{1 << 4};
  }
  if (containsAsciiFold(classAttr, "signature") || containsAsciiFold(classAttr, "sender") ||
      containsAsciiFold(epubType, "signature") || containsAsciiFold(epubType, "sender")) {
    flags |= uint8_t{1 << 5};
  }
  return flags;
}

bool isFullPageSemantic(const std::string_view classAttr, const std::string_view role,
                        const std::string_view epubType) {
  return containsAsciiFold(classAttr, "full-page") || containsAsciiFold(classAttr, "fullpage") ||
         containsAsciiFold(classAttr, "full-page-image") || containsAsciiFold(role, "doc-cover") ||
         containsAsciiFold(epubType, "cover-image") || containsAsciiFold(epubType, "full-page");
}

bool matches(const char* tag_name, const char* const* possible_tags, size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (strcmp(tag_name, possible_tags[i]) == 0) {
      return true;
    }
  }
  return false;
}

const char* getAttribute(const XML_Char** atts, const char* attrName) {
  if (!atts) return nullptr;
  for (int i = 0; atts[i]; i += 2) {
    if (strcmp(atts[i], attrName) == 0) return atts[i + 1];
  }
  return nullptr;
}

uint8_t parseBoundedColspan(const char* value) {
  if (value == nullptr || *value == '\0') return 1;
  int parsed = 0;
  for (const char* cursor = value; *cursor >= '0' && *cursor <= '9'; ++cursor) {
    parsed = std::min(16, parsed * 10 + (*cursor - '0'));
    if (parsed == 16) break;
  }
  return static_cast<uint8_t>(std::max(1, parsed));
}

// Returns true if the HTML element is a purely inline, non-navigable wrapper.
// IDs on these elements are never meaningful navigation targets in epub content.
// Reading-system converters (Kobo KePub, Calibre, etc.) frequently inject thousands
// of such IDs for progress tracking or internal bookkeeping, and recording each one
// as a navigation anchor exhausts the heap on memory-constrained devices.
// Block-level, sectioning, and structural elements are always considered navigable.
bool isNonNavigableInlineElement(const char* name) { return strcmp(name, "span") == 0; }

bool isInternalEpubLink(const char* href) {
  if (!href || href[0] == '\0') return false;
  if (strncmp(href, "http://", 7) == 0 || strncmp(href, "https://", 8) == 0) return false;
  if (strncmp(href, "mailto:", 7) == 0) return false;
  if (strncmp(href, "ftp://", 6) == 0) return false;
  if (strncmp(href, "tel:", 4) == 0) return false;
  if (strncmp(href, "javascript:", 11) == 0) return false;
  return true;
}

void ChapterHtmlSlimParser::rememberReferencedAnchor(const char* href) {
  if (!href || href[0] != '#') return;
  const char* anchor = href + 1;
  if (*anchor == '\0') return;
  if (referencedAnchorIds.size() < MAX_REFERENCED_ANCHORS &&
      std::find(referencedAnchorIds.begin(), referencedAnchorIds.end(), anchor) == referencedAnchorIds.end()) {
    referencedAnchorIds.emplace_back(anchor);
  }

  const auto unresolved = std::find_if(unresolvedInlineAnchors.begin(), unresolvedInlineAnchors.end(),
                                       [anchor](const auto& candidate) { return candidate.first == anchor; });
  if (unresolved != unresolvedInlineAnchors.end()) {
    if (anchorData.size() < MAX_ANCHORS_PER_CHAPTER) {
      anchorData.push_back(std::move(*unresolved));
    }
    unresolvedInlineAnchors.erase(unresolved);
  }
}

bool ChapterHtmlSlimParser::isReferencedAnchor(const char* id) const {
  if (!id || *id == '\0') return false;
  return std::find(referencedAnchorIds.begin(), referencedAnchorIds.end(), id) != referencedAnchorIds.end();
}

void ChapterHtmlSlimParser::captureSelectorElement(const char* name, const std::string_view classAttr,
                                                   const std::string_view idAttr) {
  if (cssParser == nullptr || !cssParser->hasBoundedSelectors() || name == nullptr || depth < 0 ||
      static_cast<size_t>(depth) >= MAX_SELECTOR_CONTEXT_DEPTH) {
    return;
  }

  auto& frame = selectorFrames[static_cast<size_t>(depth)];
  frame = SelectorFrame{};
  const auto copyBounded = [](char* destination, const size_t capacity, const std::string_view source) {
    const size_t count = std::min(capacity - 1, source.size());
    if (count > 0) std::memcpy(destination, source.data(), count);
    destination[count] = '\0';
  };
  copyBounded(frame.current.tag, sizeof(frame.current.tag), name);
  copyBounded(frame.current.classAttr, sizeof(frame.current.classAttr), classAttr);
  copyBounded(frame.current.id, sizeof(frame.current.id), idAttr);
  frame.current.valid = true;
}

void ChapterHtmlSlimParser::commitSelectorElement(const int elementDepth) {
  if (cssParser == nullptr || !cssParser->hasBoundedSelectors() || elementDepth <= 0 ||
      static_cast<size_t>(elementDepth) >= MAX_SELECTOR_CONTEXT_DEPTH) {
    return;
  }
  const int parentDepth = elementDepth - 1;
  if (static_cast<size_t>(parentDepth) >= MAX_SELECTOR_CONTEXT_DEPTH) return;
  selectorFrames[static_cast<size_t>(parentDepth)].lastChild =
      selectorFrames[static_cast<size_t>(elementDepth)].current;
}

CssMatchContext ChapterHtmlSlimParser::selectorMatchContext() const {
  CssMatchContext context;
  if (cssParser == nullptr || !cssParser->hasBoundedSelectors() || depth <= 0 ||
      static_cast<size_t>(depth) >= MAX_SELECTOR_CONTEXT_DEPTH) {
    return context;
  }

  const auto& parent = selectorFrames[static_cast<size_t>(depth - 1)];
  if (!parent.current.valid) return context;
  context.parentTag = parent.current.tag;
  context.parentClass = parent.current.classAttr;
  context.parentId = parent.current.id;
  if (parent.lastChild.valid) {
    context.previousSiblingTag = parent.lastChild.tag;
    context.previousSiblingClass = parent.lastChild.classAttr;
    context.previousSiblingId = parent.lastChild.id;
  }
  return context;
}

void ChapterHtmlSlimParser::rememberUnresolvedInlineAnchor(const char* id) {
  if (!id || *id == '\0' || unresolvedInlineAnchors.size() >= MAX_UNRESOLVED_INLINE_ANCHORS) return;
  if (std::find_if(unresolvedInlineAnchors.begin(), unresolvedInlineAnchors.end(),
                  [id](const auto& candidate) { return candidate.first == id; }) == unresolvedInlineAnchors.end()) {
    unresolvedInlineAnchors.emplace_back(id, static_cast<uint16_t>(completedPageCount));
  }
}

static void yieldParserWork() {
  yield();
#ifndef SIMULATOR
  resetTaskWatchdogIfSubscribed();
#endif
}

bool isHeaderOrBlock(const char* name) {
  return matches(name, HEADER_TAGS, std::size(HEADER_TAGS)) || matches(name, BLOCK_TAGS, std::size(BLOCK_TAGS));
}

bool isTableStructuralTag(const char* name) {
  return strcmp(name, "table") == 0 || strcmp(name, "tr") == 0 || strcmp(name, "td") == 0 || strcmp(name, "th") == 0;
}

void ChapterHtmlSlimParser::failAllocation(const char* what) {
  allocationFailed_ = true;
  LOG_ERR("EHP", "Out of memory while allocating %s", what);
}

const ChapterHtmlSlimParser::TypographyState& ChapterHtmlSlimParser::currentTypographyState() const {
  static const TypographyState DEFAULT_TYPOGRAPHY{};
  return typographyStack.empty() ? DEFAULT_TYPOGRAPHY : typographyStack.back();
}

ChapterHtmlSlimParser::TypographyState ChapterHtmlSlimParser::makeTypographyState(const CssStyle& cssStyle) const {
  TypographyState result = currentTypographyState();

  const float parentFontSizePt = result.fontSizePt > 0.0f ? result.fontSizePt : 14.0f;
  const float rootFontSizePt = typographyStack.empty() ? parentFontSizePt : typographyStack.front().fontSizePt;

  if (cssStyle.hasFontSize()) {
    float requestedPt = 0.0f;
    switch (cssStyle.fontSize.unit) {
      case CssUnit::Em:
      case CssUnit::Percent:
        requestedPt = parentFontSizePt *
                      (cssStyle.fontSize.unit == CssUnit::Percent ? cssStyle.fontSize.value / 100.0f
                                                                    : cssStyle.fontSize.value);
        break;
      case CssUnit::Rem:
        requestedPt = rootFontSizePt * cssStyle.fontSize.value;
        break;
      case CssUnit::Points:
        requestedPt = cssStyle.fontSize.value;
        break;
      case CssUnit::Pixels:
        requestedPt = cssStyle.fontSize.value / CSS_POINTS_TO_PIXELS;
        break;
      case CssUnit::Unitless:
        // CssParser does not set font-size for unitless values. Keep this
        // guard so a future parser change cannot turn a unitless value into
        // an accidental font-size override.
        break;
    }

    if (std::isfinite(requestedPt) && requestedPt > 0.0f) {
      requestedPt = std::clamp(requestedPt, MIN_EPUB_FONT_SIZE_PT, MAX_EPUB_FONT_SIZE_PT);
      const auto requestedSize = static_cast<uint8_t>(std::clamp<int>(static_cast<int>(requestedPt + 0.5f), 1, 255));
      const int resolvedFontId = renderer.resolveFontIdForPointSize(fontId, requestedSize);
      const uint8_t resolvedPointSize = renderer.getFontPointSize(resolvedFontId);
      if (resolvedPointSize != 0) {
        result.fontPointSize = resolvedPointSize;
        result.fontSizePt = static_cast<float>(resolvedPointSize);
      } else {
        // SD-card fonts intentionally remain at the loaded size. Keep the
        // requested CSS size only as an inheritance reference; it is not
        // serialized as a dynamic font choice.
        result.fontPointSize = 0;
        result.fontSizePt = requestedPt;
      }
    }
  }

  if (cssStyle.hasLineHeight()) {
    result.lineHeightMultiplier = 0.0f;
    result.lineHeightPx = 0;

    float multiplier = 0.0f;
    switch (cssStyle.lineHeight.unit) {
      case CssUnit::Unitless:
      case CssUnit::Em:
      case CssUnit::Rem:
        multiplier = cssStyle.lineHeight.value;
        break;
      case CssUnit::Percent:
        multiplier = cssStyle.lineHeight.value / 100.0f;
        break;
      case CssUnit::Pixels:
        result.lineHeightPx = static_cast<uint16_t>(std::clamp<int>(
            static_cast<int>(cssStyle.lineHeight.value + 0.5f), 1, MAX_EPUB_LINE_HEIGHT_PX));
        break;
      case CssUnit::Points:
        result.lineHeightPx = static_cast<uint16_t>(std::clamp<int>(
            static_cast<int>(cssStyle.lineHeight.value * CSS_POINTS_TO_PIXELS + 0.5f), 1,
            MAX_EPUB_LINE_HEIGHT_PX));
        break;
    }

    if (multiplier > 0.0f && std::isfinite(multiplier)) {
      result.lineHeightMultiplier =
          std::clamp(multiplier, MIN_EPUB_LINE_HEIGHT_MULTIPLIER, MAX_EPUB_LINE_HEIGHT_MULTIPLIER);
    }
  }

  return result;
}

void ChapterHtmlSlimParser::pushTypographyState(const int elementDepth, const CssStyle& cssStyle) {
  if (typographyStack.size() >= MAX_TYPOGRAPHY_DEPTH) return;
  TypographyState state = makeTypographyState(cssStyle);
  state.depth = elementDepth;
  typographyStack.push_back(state);
}

void ChapterHtmlSlimParser::popTypographyState(const int elementDepth) {
  if (!typographyStack.empty() && typographyStack.back().depth == elementDepth) typographyStack.pop_back();
}

void ChapterHtmlSlimParser::applyTypographyToBlockStyle(BlockStyle& blockStyle,
                                                         const TypographyState& typography) const {
  if (typography.fontPointSize != 0) blockStyle.fontPointSize = typography.fontPointSize;

  const int blockFontId = renderer.resolveFontIdForPointSize(fontId, typography.fontPointSize);
  if (typography.lineHeightMultiplier > 0.0f) {
    const int baseLineHeight = renderer.getLineHeight(blockFontId, lineCompression);
    blockStyle.lineHeightPx = static_cast<uint16_t>(std::clamp<int>(
        static_cast<int>(baseLineHeight * typography.lineHeightMultiplier + 0.5f), 1, MAX_EPUB_LINE_HEIGHT_PX));
  } else if (typography.lineHeightPx != 0) {
    blockStyle.lineHeightPx = static_cast<uint16_t>(std::clamp<int>(
        static_cast<int>(typography.lineHeightPx * lineCompression + 0.5f), 1, MAX_EPUB_LINE_HEIGHT_PX));
  }
}

int ChapterHtmlSlimParser::lineHeightForBlock(const BlockStyle& blockStyle) const {
  if (blockStyle.lineHeightPx != 0) return blockStyle.lineHeightPx;
  const int blockFontId = renderer.resolveFontIdForPointSize(fontId, blockStyle.fontPointSize);
  return std::max(1, renderer.getLineHeight(blockFontId, lineCompression));
}

void ChapterHtmlSlimParser::applyDirectionToEntry(StyleStackEntry& entry, const CssStyle& css) {
  if (css.hasDirection()) {
    entry.hasDirection = true;
    entry.direction = css.direction;
  }
}

EpdFontFamily::Style ChapterHtmlSlimParser::fontStyleForTextDecoration(const CssTextDecoration decoration) {
  EpdFontFamily::Style style = EpdFontFamily::REGULAR;
  if ((decoration & CssTextDecoration::Underline) != CssTextDecoration::None) {
    style = static_cast<EpdFontFamily::Style>(style | EpdFontFamily::UNDERLINE);
  }
  if ((decoration & CssTextDecoration::LineThrough) != CssTextDecoration::None) {
    style = static_cast<EpdFontFamily::Style>(style | EpdFontFamily::STRIKETHROUGH);
  }
  return style;
}

void ChapterHtmlSlimParser::applyTextDecorationToEntry(StyleStackEntry& entry, const CssStyle& css) {
  if (css.hasTextDecoration()) {
    entry.hasTextDecoration = true;
    entry.textDecoration = css.textDecoration;
  }
}

void ChapterHtmlSlimParser::pushDecorationStyleEntry(const CssTextDecoration defaultDecoration,
                                                     const CssStyle& cssStyle) {
  StyleStackEntry entry;
  entry.depth = depth;
  entry.hasTextDecoration = true;
  entry.textDecoration = cssStyle.hasTextDecoration() ? cssStyle.textDecoration : defaultDecoration;
  if (cssStyle.hasFontWeight()) {
    entry.hasBold = true;
    entry.bold = isCssBoldWeight(cssStyle.fontWeight);
    entry.hasCssWeight = true;
    entry.cssWeight = static_cast<uint16_t>(cssStyle.fontWeight);
  }
  if (cssStyle.hasFontStyle()) {
    entry.hasItalic = true;
    entry.italic = cssStyle.fontStyle != CssFontStyle::Normal;
    entry.hasCssStyle = true;
    entry.cssStyle = static_cast<uint8_t>(cssStyle.fontStyle);
  }
  if (cssStyle.hasFontVariant()) {
    entry.hasSmallCaps = true;
    entry.smallCaps = cssStyle.fontVariant == CssFontVariant::SmallCaps;
  }
  applyDirectionToEntry(entry, cssStyle);
  inlineStyleStack.push_back(entry);
  updateEffectiveInlineStyle();
}

// Update effective bold/italic/decorations based on block style and inline style stack
void ChapterHtmlSlimParser::updateEffectiveInlineStyle() {
  // Start with block-level styles
  effectiveBold = currentCssStyle.hasFontWeight() && isCssBoldWeight(currentCssStyle.fontWeight);
  effectiveItalic = currentCssStyle.hasFontStyle() && currentCssStyle.fontStyle != CssFontStyle::Normal;
  effectiveCssWeight = currentCssStyle.hasFontWeight() ? static_cast<uint16_t>(currentCssStyle.fontWeight) : 400;
  effectiveCssStyle = currentCssStyle.hasFontStyle() ? static_cast<uint8_t>(currentCssStyle.fontStyle) : 0;
  effectiveSmallCaps = currentCssStyle.hasFontVariant() &&
                       currentCssStyle.fontVariant == CssFontVariant::SmallCaps;
  effectiveTextDecoration =
      currentCssStyle.hasTextDecoration() ? currentCssStyle.textDecoration : CssTextDecoration::None;
  effectiveDirectionDefined = currentCssStyle.hasDirection();
  effectiveDirection = currentCssStyle.direction;
  effectiveSup = false;
  effectiveSub = false;
  effectiveRedaction = false;

  // Apply inline style stack in order
  for (const auto& entry : inlineStyleStack) {
    if (entry.hasBold) {
      effectiveBold = entry.bold;
    }
    if (entry.hasItalic) {
      effectiveItalic = entry.italic;
    }
    if (entry.hasCssWeight) effectiveCssWeight = entry.cssWeight;
    if (entry.hasCssStyle) effectiveCssStyle = entry.cssStyle;
    if (entry.hasSmallCaps) {
      effectiveSmallCaps = entry.smallCaps;
    }
    // CSS line decorations propagate through descendants; child entries add
    // their own lines but cannot cancel an ancestor's already active line.
    if (entry.hasTextDecoration) {
      effectiveTextDecoration = effectiveTextDecoration | entry.textDecoration;
    }
    if (entry.hasDirection) {
      effectiveDirectionDefined = true;
      effectiveDirection = entry.direction;
    }
    if (entry.hasSup) {
      effectiveSup = entry.sup;
      if (entry.sup) effectiveSub = false;
    }
    if (entry.hasSub) {
      effectiveSub = entry.sub;
      if (entry.sub) effectiveSup = false;
    }
    if (entry.hasRedaction) {
      effectiveRedaction = entry.redaction;
    }
  }

  if (!effectiveRedaction) {
    redactionWhitespaceAdded = false;
  }

  // Keep inherited direction in the active empty text block so upcoming block starts
  // can inherit from non-block ancestors such as <html dir="rtl"> / <body dir="rtl">.
  if (currentTextBlock && currentTextBlock->isEmpty()) {
    auto& style = currentTextBlock->getBlockStyle();
    if (effectiveDirectionDefined) {
      style.directionDefined = true;
      style.isRtl = (effectiveDirection == CssTextDirection::Rtl);
    } else {
      style.directionDefined = false;
      style.isRtl = false;
    }
  }
}

void ChapterHtmlSlimParser::flushPendingAnchor() {
  if (pendingAnchorId.empty()) return;

  // If the pending anchor is a TOC chapter boundary, force a page break after the previous
  // block is flushed so the chapter starts on a fresh page.
  if (std::find(tocAnchors.begin(), tocAnchors.end(), pendingAnchorId) != tocAnchors.end()) {
    if (currentPage && !currentPage->elements.empty()) {
      completeCurrentPage();
      completedPageCount++;
      currentPage.reset(new (std::nothrow) Page());
      if (!currentPage) {
        failAllocation("page after anchor break");
        return;
      }
      currentPageNextY = 0;
    }
  }

  // Record deferred anchor after previous block is flushed (and any TOC page break)
  anchorData.push_back({std::move(pendingAnchorId), static_cast<uint16_t>(completedPageCount)});
  pendingAnchorId.clear();
}

// flush the contents of partWordBuffer to currentTextBlock
void ChapterHtmlSlimParser::flushPartWordBuffer() {
  if (!currentTextBlock) {
    failAllocation("text block while flushing");
    return;
  }

  // Determine font style from depth-based tracking and CSS effective style
  const bool isBold = boldUntilDepth < depth || effectiveBold;
  const bool isItalic = italicUntilDepth < depth || effectiveItalic;

  // Combine style flags using bitwise OR
  EpdFontFamily::Style fontStyle = EpdFontFamily::REGULAR;
  if (isBold) {
    fontStyle = static_cast<EpdFontFamily::Style>(fontStyle | EpdFontFamily::BOLD);
  }
  if (isItalic) {
    fontStyle = static_cast<EpdFontFamily::Style>(fontStyle | EpdFontFamily::ITALIC);
  }
  if (effectiveSmallCaps) {
    fontStyle = static_cast<EpdFontFamily::Style>(fontStyle | EpdFontFamily::SMALL_CAPS);
  }
  fontStyle = static_cast<EpdFontFamily::Style>(fontStyle | fontStyleForTextDecoration(effectiveTextDecoration));
  if (effectiveSup) {
    fontStyle = static_cast<EpdFontFamily::Style>(fontStyle | EpdFontFamily::SUP);
  } else if (effectiveSub) {
    fontStyle = static_cast<EpdFontFamily::Style>(fontStyle | EpdFontFamily::SUB);
  }
  if (effectiveRedaction) {
    fontStyle = static_cast<EpdFontFamily::Style>(fontStyle | EpdFontFamily::REDACTION);
    redactionWhitespaceAdded = true;
  }

  // flush the buffer
  partWordBuffer[partWordBufferIndex] = '\0';
  epub_publisher_font_catalog::CssRunSpan cssRun;
  if (publisherCssRunsEnabled) {
    cssRun.familyId = publisherFamilyId;
    cssRun.cssWeight = (isBold || effectiveBold) ? 700 : effectiveCssWeight;
    cssRun.cssStyle = (isItalic || effectiveItalic) ? 1 : effectiveCssStyle;
    cssRun.cssPointSize = currentTypographyState().fontPointSize;
  }
  currentTextBlock->addWord(partWordBuffer, fontStyle, false, nextWordContinues, pendingInlinePaddingLeft, cssRun);
  partWordBufferIndex = 0;
  nextWordContinues = false;
  pendingInlinePaddingLeft = 0;
  listItemBulletOnly = false;
}

// start a new text block if needed
void ChapterHtmlSlimParser::startNewTextBlock(const BlockStyle& blockStyle) {
  nextWordContinues = false;  // New block = new paragraph, no continuation
  if (currentTextBlock) {
    // already have a text block running and it is empty - just reuse it
    if (currentTextBlock->isEmpty()) {
      // The stack accumulates horizontal margins and text properties from ancestors.
      // Vertical margins are per-element and not inherited through the stack, but
      // container elements deposit their vertical margins on the empty block when they
      // open. Merge those into the new style so the first child in a container inherits
      // the container's vertical spacing.
      const auto style = currentTextBlock->getBlockStyle();
      BlockStyle incoming = blockStyle;
      if (style.fromBrElement) {
        // The empty block was created by a <br> section separator. Inject a full line of
        // blank space before the following paragraph so the scene/section break is visible.
        // This only fires when the <br> block stayed empty (i.e. no inline text was added).
        const int16_t lineHeight = static_cast<int16_t>(lineHeightForBlock(incoming));
        incoming.marginTop = BlockStyle::saturatingAdd(incoming.marginTop, lineHeight);
      }

      pendingInlinePaddingLeft = 0;
      currentTextBlock->setBlockStyle(style.getCombinedBlockStyle(incoming, BlockStyle::CombineAxis::Vertical));

      flushPendingAnchor();
      return;
    }

    // <li> added a bullet as the first word, making the block non-empty. When a nested
    // block-level child (<p>, <div>, etc.) opens, reuse the block instead of flushing
    // the bullet to its own line. The bullet stays inline with the child's text.
    if (listItemBulletOnly) {
      const auto style = currentTextBlock->getBlockStyle();
      currentTextBlock->setBlockStyle(style.getCombinedBlockStyle(blockStyle, BlockStyle::CombineAxis::Vertical));
      listItemBulletOnly = false;
      flushPendingAnchor();
      return;
    }

    pendingInlinePaddingLeft = 0;
    makePages();
  }
  // If the pending anchor is a TOC chapter boundary, force a page break after the previous
  // block is flushed so the chapter starts on a fresh page.
  flushPendingAnchor();
  currentTextBlock.reset(
      new (std::nothrow) ParsedText(extraParagraphSpacing, hyphenationEnabled, focusReadingEnabled, blockStyle,
                                     wordSpacing, characterSpacing));
  if (!currentTextBlock) {
    failAllocation("text block");
    return;
  }
  wordsExtractedInBlock = 0;
  listItemBulletOnly = false;
}

void ChapterHtmlSlimParser::consumePendingBlockBoundary() {
  if (!blockBoundaryPending) return;

  // Block tags are kept open until the next parser event so nested block
  // elements can still deposit their closing margins on the same text block.
  // Once content follows, finalize the previous block before creating the next
  // one. Inline siblings therefore remain inline, while content after a closed
  // block cannot be appended to that block's ParsedText.
  if (currentTextBlock && !currentTextBlock->isEmpty()) {
    makePages();
    flushPendingAnchor();
    currentTextBlock.reset();
  } else {
    flushPendingAnchor();
  }
  pendingInlinePaddingLeft = 0;
  blockBoundaryPending = false;
}

void ChapterHtmlSlimParser::emitHorizontalRule(const BlockStyle& blockStyle) {
  if (partWordBufferIndex > 0) {
    flushPartWordBuffer();
  }

  if (currentTextBlock) {
    const BlockStyle parentBlockStyle = currentTextBlock->getBlockStyle();
    startNewTextBlock(parentBlockStyle);
  }

  if (!currentPage) {
    currentPage.reset(new (std::nothrow) Page());
    if (!currentPage) {
      LOG_ERR("EHP", "Failed to create page for horizontal rule");
      return;
    }
    currentPageNextY = 0;
  }

  const int16_t lineHeight = static_cast<int16_t>(lineHeightForBlock(blockStyle));
  const int16_t defaultVerticalSpacing = static_cast<int16_t>(lineHeight / 2);
  const int16_t topSpacing = BlockStyle::saturatingAdd(
      blockStyle.marginTop > 0 ? blockStyle.marginTop : defaultVerticalSpacing,
      blockStyle.paddingTop > 0 ? blockStyle.paddingTop : 0);
  const int16_t bottomSpacing = BlockStyle::saturatingAdd(
      blockStyle.marginBottom > 0 ? blockStyle.marginBottom : defaultVerticalSpacing,
      blockStyle.paddingBottom > 0 ? blockStyle.paddingBottom : 0);
  constexpr uint8_t ruleThickness = 2;
  const int16_t availableWidth =
      std::max<int16_t>(1, static_cast<int16_t>(viewportWidth - blockStyle.totalHorizontalInset()));
  const int16_t width = std::max<int16_t>(1, static_cast<int16_t>(availableWidth / 4));
  const int16_t xPos = static_cast<int16_t>(blockStyle.leftInset() + ((availableWidth - width) / 2));
  const int totalHeight = static_cast<int>(topSpacing) + ruleThickness + bottomSpacing;

  if (!currentPage->elements.empty() && currentPageNextY + totalHeight > viewportHeight) {
    completeCurrentPage();
    completedPageCount++;
    currentPage.reset(new (std::nothrow) Page());
    if (!currentPage) {
      LOG_ERR("EHP", "Failed to create page after horizontal-rule page break");
      return;
    }
    currentPageNextY = 0;
  }

  currentPageNextY = BlockStyle::saturatingAdd(currentPageNextY, topSpacing);

  auto pageRule = makeUniqueNoThrow<PageHorizontalRule>(width, ruleThickness, xPos, currentPageNextY);
  if (!pageRule) {
    LOG_ERR("EHP", "Failed to create PageHorizontalRule");
    return;
  }
  currentPage->elements.push_back(std::move(pageRule));
  currentPageNextY = BlockStyle::saturatingAdd(
      BlockStyle::saturatingAdd(currentPageNextY, ruleThickness), bottomSpacing);

  if (!pendingAnchorId.empty()) {
    anchorData.push_back({std::move(pendingAnchorId), static_cast<uint16_t>(completedPageCount)});
    pendingAnchorId.clear();
  }
}

void XMLCALL ChapterHtmlSlimParser::startElement(void* userData, const XML_Char* name, const XML_Char** atts) {
  auto* self = static_cast<ChapterHtmlSlimParser*>(userData);
  if (self->allocationFailed_) return;
  if (self->depth == 0) self->documentRootSeen_ = true;

  const int elementDepth = self->depth;

  // Middle of skip
  if (self->skipUntilDepth < self->depth) {
    self->pushTypographyState(elementDepth, CssStyle{});
    self->depth += 1;
    return;
  }

  self->consumePendingBlockBoundary();
  if (self->allocationFailed_) return;

  if (strcmp(name, "p") == 0) {
    self->xpathParagraphIndex++;
  }
  if (strcmp(name, "li") == 0) {
    self->xpathListItemIndex++;
  }
  if (strcmp(name, "ul") == 0 || strcmp(name, "ol") == 0) {
    self->listDepth = static_cast<uint8_t>(std::min<int>(self->listDepth + 1, 8));
  }

  // Extract class, style, id, and dir attributes for CSS/RTL processing
  std::string classAttr;
  std::string styleAttr;
  std::string dirAttr;
  std::string idAttr;
  std::string epubTypeAttr;
  std::string roleAttr;
  if (atts != nullptr) {
    for (int i = 0; atts[i]; i += 2) {
      if (strcmp(atts[i], "class") == 0) {
        classAttr = atts[i + 1];
      } else if (strcmp(atts[i], "style") == 0) {
        styleAttr = atts[i + 1];
      } else if (strcmp(atts[i], "id") == 0) {
        idAttr = atts[i + 1];
        // Defer both anchor recording and TOC page breaks until startNewTextBlock,
        // after the previous block is flushed to pages via makePages().
        //
        // Skip IDs on non-navigable inline elements (e.g. <span>): these are never
        // link targets in epub content, but reading-system converters can inject tens
        // of thousands of them per chapter, exhausting the heap. TOC anchors are
        // always recorded regardless of element type, since they drive page breaks.
        const char* idValue = atts[i + 1];
        const bool isTocAnchor =
            std::find(self->tocAnchors.begin(), self->tocAnchors.end(), idValue) != self->tocAnchors.end();
        const bool isReferencedAnchor = self->isReferencedAnchor(idValue);
        if (isTocAnchor || isReferencedAnchor ||
            (!isNonNavigableInlineElement(name) && self->anchorData.size() < MAX_ANCHORS_PER_CHAPTER)) {
          // Flush a displaced anchor before overwriting. Consecutive non-block elements
          // (e.g. <aside id="fn1">text</aside><aside id="fn2">) with no intervening block
          // never trigger startNewTextBlock, so fn1 gets silently overwritten. That leaves
          // fn1 missing from the anchor map -> getPageForAnchor returns nullopt -> reader
          // lands at page 0 (section start) instead of the footnote.
          if (!self->pendingAnchorId.empty()) {
            self->flushPendingAnchor();
          }
          self->pendingAnchorId = idValue;
        } else if (isNonNavigableInlineElement(name)) {
          // Keep only a small look-behind for inline IDs. This allows a
          // same-file link that appears later in the chapter to promote its
          // target, while decorative span IDs are discarded at chapter end.
          self->rememberUnresolvedInlineAnchor(idValue);
        }
      } else if (strcmp(atts[i], "dir") == 0) {
        dirAttr = atts[i + 1];
      } else if (strcmp(atts[i], "epub:type") == 0) {
        epubTypeAttr = atts[i + 1];
      } else if (strcmp(atts[i], "role") == 0) {
        roleAttr = atts[i + 1];
      }
    }
  }

  self->captureSelectorElement(name, classAttr, idAttr);

  auto centeredBlockStyle = BlockStyle();
  centeredBlockStyle.textAlignDefined = true;
  centeredBlockStyle.alignment = CssTextAlign::Center;

  // Compute CSS style for this element early so display:none can short-circuit
  // before tag-specific branches emit any content or metadata.
  CssStyle cssStyle;
  if (self->cssParser) {
    if (self->cssParser->hasBoundedSelectors()) {
      cssStyle = self->cssParser->resolveStyle(name, classAttr, idAttr, self->selectorMatchContext());
    } else {
      // Keep the ordinary EPUB path on the existing direct selector lookup;
      // relationship context is only materialized when the stylesheet needs it.
      cssStyle = self->cssParser->resolveStyle(name, classAttr, idAttr);
    }
    if (!styleAttr.empty()) {
      CssStyle inlineStyle = CssParser::parseInlineStyle(styleAttr);
      cssStyle.applyOver(inlineStyle);
    }
  }
  const bool redactionRequested = isRedactionStyle(classAttr, styleAttr);

  // HTML dir attribute overrides CSS direction (case-insensitive per HTML spec)
  if (!dirAttr.empty()) {
    if (strcasecmp(dirAttr.c_str(), "rtl") == 0) {
      cssStyle.direction = CssTextDirection::Rtl;
      cssStyle.defined.direction = 1;
    } else if (strcasecmp(dirAttr.c_str(), "ltr") == 0) {
      cssStyle.direction = CssTextDirection::Ltr;
      cssStyle.defined.direction = 1;
    }
  }

  // Direction is inherited in HTML/CSS. If this element does not define one, carry
  // the currently active inherited direction into its computed style.
  if (!cssStyle.hasDirection() && self->effectiveDirectionDefined) {
    cssStyle.direction = self->effectiveDirection;
    cssStyle.defined.direction = 1;
  }

  self->pushTypographyState(elementDepth, cssStyle);

  // Skip elements hidden by CSS or the HTML boolean attribute before all fast
  // paths (tables, links, etc.). Any value is valid for a boolean attribute;
  // Expat presents hidden="" as a non-null empty string, just like hidden="hidden".
  const bool hiddenAttribute = getAttribute(atts, "hidden") != nullptr;
  if (hiddenAttribute || (cssStyle.hasDisplay() && cssStyle.display == CssDisplay::None)) {
    self->skipUntilDepth = self->depth;
    self->depth += 1;
    return;
  }

  const uint8_t semanticFlags = semanticFlagsFor(name, classAttr, epubTypeAttr, roleAttr);
  const bool fullPageSemantic = isFullPageSemantic(classAttr, roleAttr, epubTypeAttr);
  if ((semanticFlags & SEMANTIC_VERSE) != 0 && self->verseDepth < 0) self->verseDepth = self->depth;
  if ((semanticFlags & SEMANTIC_LETTER) != 0 && self->letterDepth < 0) self->letterDepth = self->depth;
  if (fullPageSemantic && self->fullPageContainerDepth < 0) self->fullPageContainerDepth = self->depth;
  const bool boundedVerseSpanBlock = strcmp(name, "span") == 0 && self->verseDepth >= 0 &&
                                     cssStyle.hasDisplay() && cssStyle.display == CssDisplay::Block;
  if (boundedVerseSpanBlock) self->verseSpanBlockDepth = self->depth;

  // Tables use a bounded row renderer: each HTML row becomes one flowing text
  // block and cells are separated visibly. This preserves the actual table text
  // without the old synthetic "Tab Row N, Cell N" labels, while still allowing
  // long cells to wrap safely on the narrow, fixed-memory display.
  if (strcmp(name, "table") == 0) {
    // skip nested tables
    if (self->tableDepth > 0) {
      self->tableDepth += 1;
      return;
    }

    if (self->partWordBufferIndex > 0) {
      self->flushPartWordBuffer();
    }
    self->tableDepth += 1;
    self->tableRowIndex = 0;
    self->tableColIndex = 0;
    self->depth += 1;
    return;
  }

  if (self->tableDepth == 1 && strcmp(name, "tr") == 0) {
    self->tableRowIndex += 1;
    self->tableColIndex = 0;
    if (self->partWordBufferIndex > 0) self->flushPartWordBuffer();
    auto tableRowStyle = BlockStyle();
    self->applyTypographyToBlockStyle(tableRowStyle, self->currentTypographyState());
    tableRowStyle.textAlignDefined = true;
    tableRowStyle.alignment = CssTextAlign::Left;
    self->startNewTextBlock(tableRowStyle);
    if (self->allocationFailed_) return;
    self->depth += 1;
    return;
  }

  if (self->tableDepth == 1 && (strcmp(name, "td") == 0 || strcmp(name, "th") == 0)) {
    if (self->partWordBufferIndex > 0) {
      self->flushPartWordBuffer();
    }
    const int cellStartColumn = self->tableColIndex;
    const uint8_t colspan = parseBoundedColspan(getAttribute(atts, "colspan"));
    self->tableColIndex = std::min(16, self->tableColIndex + static_cast<int>(colspan));

    if (cellStartColumn > 0) {
      constexpr char CELL_SEPARATOR[] = " | ";
      self->characterData(userData, CELL_SEPARATOR, sizeof(CELL_SEPARATOR) - 1);
      if (self->partWordBufferIndex > 0) self->flushPartWordBuffer();
    }

    StyleStackEntry cellStyle;
    cellStyle.depth = self->depth;
    if (strcmp(name, "th") == 0 || cssStyle.hasFontWeight()) {
      cellStyle.hasBold = true;
      cellStyle.bold = strcmp(name, "th") == 0 || isCssBoldWeight(cssStyle.fontWeight);
    }
    if (cssStyle.hasFontStyle()) {
      cellStyle.hasItalic = true;
      cellStyle.italic = cssStyle.fontStyle != CssFontStyle::Normal;
    }
    if (cssStyle.hasFontVariant()) {
      cellStyle.hasSmallCaps = true;
      cellStyle.smallCaps = cssStyle.fontVariant == CssFontVariant::SmallCaps;
    }
    applyTextDecorationToEntry(cellStyle, cssStyle);
    applyDirectionToEntry(cellStyle, cssStyle);
    self->inlineStyleStack.push_back(cellStyle);
    self->updateEffectiveInlineStyle();

    self->depth += 1;
    return;
  }

  if (self->tableDepth == 1 && strcmp(name, "hr") == 0) {
    self->depth += 1;
    return;
  }

  if (matches(name, IMAGE_TAGS, std::size(IMAGE_TAGS))) {
    const bool fullPageImage = self->fullPageContainerDepth >= 0 || fullPageSemantic;
    std::string src;
    std::string alt;
    if (atts != nullptr) {
      for (int i = 0; atts[i]; i += 2) {
        if (strcmp(atts[i], "src") == 0) {
          src = atts[i + 1];
        } else if (src.empty() && (strcmp(atts[i], "href") == 0 || strcmp(atts[i], "xlink:href") == 0)) {
          src = atts[i + 1];
        } else if (strcmp(atts[i], "alt") == 0) {
          alt = atts[i + 1];
        }
      }

      const size_t fragmentPos = src.find('#');
      if (fragmentPos != std::string::npos) {
        src.resize(fragmentPos);
      }

      // imageRendering: 0=display, 1=placeholder (alt text only), 2=suppress entirely
      if (self->imageRendering == 2) {
        LOG_INF("EPUBIMG", "decision=suppressed reason=image_rendering_mode src=%s base=%s", src.c_str(),
                self->contentBase.c_str());
        self->skipUntilDepth = self->depth;
        self->depth += 1;
        return;
      }

      if (!src.empty() && self->imageRendering != 1) {
        LOG_DBG("EPUBIMG", "decision=source_candidate src=%s base=%s fullpage=%d", src.c_str(),
                self->contentBase.c_str(), fullPageImage ? 1 : 0);

        {
          // Resolve the image path relative to the HTML file
          std::string resolvedPath = FsHelpers::normalisePath(FsHelpers::decodeUriEscapes(self->contentBase + src));

          if (ImageDecoderFactory::isFormatSupported(resolvedPath)) {
            // Create a unique filename for the cached image
            std::string ext;
            size_t extPos = resolvedPath.rfind('.');
            if (extPos != std::string::npos) {
              ext = resolvedPath.substr(extPos);
            }
            std::string cachedImagePath = self->imageBasePath + std::to_string(self->imageCounter++) + ext;

            {
              // Probe the dimensions from the entry's first bytes (early-aborted
              // inflate, a few KB) instead of extracting the whole image now —
              // extraction is deferred to the first render of the page (see
              // ImageBlock's lazy extractor). This is what keeps first-open of an
              // image-heavy chapter from stalling for seconds per image.
              ImageDimensions dims = {0, 0};
              ImageDimsProbe headerProbe;
              self->epub->readItemContentsToStream(resolvedPath, headerProbe, 1024, /*allowEarlyStop=*/true);
              bool gotDimensions = headerProbe.getDimensions(dims);

              if (!gotDimensions) {
                // No header within the stream (rare) — fall back to extracting the
                // whole image and probing the file. That can take seconds, so
                // surface the indexing popup first (single-shot per parser).
                if (self->popupFn && !self->imagePopupFired) {
                  self->imagePopupFired = true;
                  self->popupFn();
                }
                HalFile cachedImageFile;
                bool extractSuccess = false;
                if (Storage.openFileForWrite("EHP", cachedImagePath, cachedImageFile)) {
                  extractSuccess = self->epub->readItemContentsToStream(resolvedPath, cachedImageFile, 4096);
                  cachedImageFile.flush();
                  cachedImageFile.close();
                }
                if (extractSuccess) {
                  // Retry to absorb SD-card sync latency on slow cards, and to close
                  // the silent-drop bug where a single getDimensions failure was fatal.
                  ImageToFramebufferDecoder* decoder = ImageDecoderFactory::getDecoder(cachedImagePath);
                  for (int attempt = 0; attempt < 3 && !gotDimensions; attempt++) {
                    if (attempt > 0) {
                      delay(50);  // Give a slow SD card time to finish syncing before retrying
                    }
                    gotDimensions = decoder && decoder->getDimensions(cachedImagePath, dims);
                  }
                } else {
                  LOG_ERR("EHP", "Failed to extract image");
                }
              }

              if (gotDimensions) {
                LOG_DBG("EPUBIMG", "decision=page_image source=%s cache=%s dimensions=%dx%d fullpage=%d",
                        resolvedPath.c_str(), cachedImagePath.c_str(), dims.width, dims.height, fullPageImage ? 1 : 0);

                int displayWidth = 0;
                int displayHeight = 0;
                const int imageFontId = self->renderer.resolveFontIdForPointSize(
                    self->fontId, self->currentTypographyState().fontPointSize);
                const float emSize = static_cast<float>(self->renderer.getFontAscenderSize(imageFontId));
                const CssStyle& imgStyle = cssStyle;
                const bool hasCssHeight = imgStyle.hasImageHeight();
                const bool hasCssWidth = imgStyle.hasImageWidth();

                // Compute effective container width for percentage-based image sizes.
                // If the image is inside a block with horizontal margins/padding (e.g.
                // <div style="margin: 1em 40%">), percentage widths like width:100%
                // should resolve against the container width, not the full viewport.
                int containerWidth = self->viewportWidth;
                if (self->currentTextBlock) {
                  const int inset = self->currentTextBlock->getBlockStyle().totalHorizontalInset();
                  if (inset > 0 && inset < self->viewportWidth) {
                    containerWidth = self->viewportWidth - inset;
                  }
                }

                if (hasCssHeight && hasCssWidth && dims.width > 0 && dims.height > 0) {
                  // Both CSS height and width set: resolve both, then clamp to viewport preserving requested ratio
                  displayHeight = static_cast<int>(
                      imgStyle.imageHeight.toPixels(emSize, static_cast<float>(self->viewportHeight)) + 0.5f);
                  displayWidth =
                      static_cast<int>(imgStyle.imageWidth.toPixels(emSize, static_cast<float>(containerWidth)) + 0.5f);
                  if (displayHeight < 1) displayHeight = 1;
                  if (displayWidth < 1) displayWidth = 1;
                  if (displayWidth > containerWidth || displayHeight > self->viewportHeight) {
                    float scaleX =
                        (displayWidth > containerWidth) ? static_cast<float>(containerWidth) / displayWidth : 1.0f;
                    float scaleY = (displayHeight > self->viewportHeight)
                                       ? static_cast<float>(self->viewportHeight) / displayHeight
                                       : 1.0f;
                    float scale = (scaleX < scaleY) ? scaleX : scaleY;
                    displayWidth = static_cast<int>(displayWidth * scale + 0.5f);
                    displayHeight = static_cast<int>(displayHeight * scale + 0.5f);
                    if (displayWidth < 1) displayWidth = 1;
                    if (displayHeight < 1) displayHeight = 1;
                  }
                  LOG_DBG("EHP", "Display size from CSS height+width: %dx%d", displayWidth, displayHeight);
                } else if (hasCssHeight && !hasCssWidth && dims.width > 0 && dims.height > 0) {
                  // Use CSS height (resolve % against viewport height) and derive width from aspect ratio
                  displayHeight = static_cast<int>(
                      imgStyle.imageHeight.toPixels(emSize, static_cast<float>(self->viewportHeight)) + 0.5f);
                  if (displayHeight < 1) displayHeight = 1;
                  displayWidth =
                      static_cast<int>(displayHeight * (static_cast<float>(dims.width) / dims.height) + 0.5f);
                  if (displayHeight > self->viewportHeight) {
                    displayHeight = self->viewportHeight;
                    // Rescale width to preserve aspect ratio when height is clamped
                    displayWidth =
                        static_cast<int>(displayHeight * (static_cast<float>(dims.width) / dims.height) + 0.5f);
                    if (displayWidth < 1) displayWidth = 1;
                  }
                  if (displayWidth > containerWidth) {
                    displayWidth = containerWidth;
                    // Rescale height to preserve aspect ratio when width is clamped
                    displayHeight =
                        static_cast<int>(displayWidth * (static_cast<float>(dims.height) / dims.width) + 0.5f);
                    if (displayHeight < 1) displayHeight = 1;
                  }
                  if (displayWidth < 1) displayWidth = 1;
                  LOG_DBG("EHP", "Display size from CSS height: %dx%d", displayWidth, displayHeight);
                } else if (hasCssWidth && !hasCssHeight && dims.width > 0 && dims.height > 0) {
                  // Use CSS width (resolve % against container width) and derive height from aspect ratio
                  displayWidth =
                      static_cast<int>(imgStyle.imageWidth.toPixels(emSize, static_cast<float>(containerWidth)) + 0.5f);
                  if (displayWidth > containerWidth) displayWidth = containerWidth;
                  if (displayWidth < 1) displayWidth = 1;
                  displayHeight =
                      static_cast<int>(displayWidth * (static_cast<float>(dims.height) / dims.width) + 0.5f);
                  if (displayHeight > self->viewportHeight) {
                    displayHeight = self->viewportHeight;
                    // Rescale width to preserve aspect ratio when height is clamped
                    displayWidth =
                        static_cast<int>(displayHeight * (static_cast<float>(dims.width) / dims.height) + 0.5f);
                    if (displayWidth < 1) displayWidth = 1;
                  }
                  if (displayHeight < 1) displayHeight = 1;
                  LOG_DBG("EHP", "Display size from CSS width: %dx%d", displayWidth, displayHeight);
                } else {
                  // Scale to fit container while maintaining aspect ratio
                  int maxWidth = containerWidth;
                  int maxHeight = self->viewportHeight;
                  float scaleX = (dims.width > maxWidth) ? (float)maxWidth / dims.width : 1.0f;
                  float scaleY = (dims.height > maxHeight) ? (float)maxHeight / dims.height : 1.0f;
                  float scale = (scaleX < scaleY) ? scaleX : scaleY;
                  if (scale > 1.0f) scale = 1.0f;

                  displayWidth = (int)(dims.width * scale);
                  displayHeight = (int)(dims.height * scale);
                  LOG_DBG("EHP", "Display size: %dx%d (scale %.2f)", displayWidth, displayHeight, scale);
                }

                // Flush any pending text block so it appears before the image
                if (self->partWordBufferIndex > 0) {
                  self->flushPartWordBuffer();
                }
                if (self->currentTextBlock && !self->currentTextBlock->isEmpty()) {
                  const BlockStyle parentBlockStyle = self->currentTextBlock->getBlockStyle();
                  self->startNewTextBlock(parentBlockStyle);
                  if (self->allocationFailed_) return;
                }

                // Apply vertical margins from the container to the image.
                // Top margin lives on the empty text block (deposited via vertical merge
                // in startNewTextBlock). Bottom margin was stripped by withoutBottom() for
                // deferred application at element close, so read it from the stack.
                int16_t imageMarginTop = 0;
                int16_t imageMarginBottom = 0;
                if (self->currentTextBlock && self->currentTextBlock->isEmpty()) {
                  const auto& bs = self->currentTextBlock->getBlockStyle();
                  imageMarginTop = bs.topInset();
                  if (self->blockStyleStack.size() > 1) {
                    imageMarginBottom = self->blockStyleStack.back().bottomInset();
                  }
                }

                // The initial size calculation fits the image to the complete
                // content viewport.  Vertical spacing is resolved afterwards,
                // though, so a CSS margin/padding can make an otherwise valid
                // image extend below the actual page content (most visible on
                // the X3's 528x792 geometry).  Fit once more against the space
                // left between those margins.  Scale both dimensions together
                // so the source/requested aspect ratio is preserved, and keep
                // the existing render-time bounds guard as the final safety net.
                const int availableImageHeight = std::max(
                    1, static_cast<int>(self->viewportHeight) - static_cast<int>(imageMarginTop) -
                           static_cast<int>(imageMarginBottom));
                if (displayHeight > availableImageHeight) {
                  const float scale = static_cast<float>(availableImageHeight) / static_cast<float>(displayHeight);
                  displayWidth = std::max(1, static_cast<int>(displayWidth * scale + 0.5f));
                  displayHeight = availableImageHeight;

                  // Keep the horizontal container constraint after the vertical
                  // rescale as well. This is normally already satisfied, but it
                  // protects unusual CSS aspect ratios without cropping.
                  if (displayWidth > containerWidth) {
                    const float widthScale = static_cast<float>(containerWidth) / static_cast<float>(displayWidth);
                    displayWidth = std::max(1, containerWidth);
                    displayHeight = std::max(1, static_cast<int>(displayHeight * widthScale + 0.5f));
                  }
                  LOG_DBG("EHP", "Fitted image inside vertical spacing: %dx%d (available height %d)", displayWidth,
                          displayHeight, availableImageHeight);
                }

                // Create page for image - only break if image won't fit remaining space
                if (self->currentPage && !self->currentPage->elements.empty() &&
                    (fullPageImage ||
                     self->currentPageNextY + imageMarginTop + displayHeight + imageMarginBottom >
                         self->viewportHeight)) {
                  self->completeCurrentPage();
                  self->completedPageCount++;
                  self->currentPage.reset(new (std::nothrow) Page());
                  if (!self->currentPage) {
                    self->failAllocation("page after image break");
                    return;
                  }
                  self->currentPageNextY = 0;
                } else if (!self->currentPage) {
                  self->currentPage.reset(new (std::nothrow) Page());
                  if (!self->currentPage) {
                    self->failAllocation("initial page");
                    return;
                  }
                  self->currentPageNextY = 0;
                }

                // Apply top margin from container block
                self->currentPageNextY = BlockStyle::saturatingAdd(self->currentPageNextY, imageMarginTop);

                // Create ImageBlock and add to page
                // Images arrive mid-parse when the heap is at its most loaded,
                // so both allocations must fail soft into the null-check below.
                auto imageBlock = makeUniqueNoThrow<ImageBlock>(cachedImagePath, resolvedPath, displayWidth, displayHeight);
                if (!imageBlock) {
                  LOG_ERR("EPUBIMG", "placeholder reason=parser_image_block_alloc source=%s cache=%s",
                          resolvedPath.c_str(), cachedImagePath.c_str());
                  self->failAllocation("image block");
                  return;
                }
                int xPos = (self->viewportWidth - displayWidth) / 2;
                auto pageImage =
                    makeUniqueNoThrow<PageImage>(std::move(imageBlock), xPos, self->currentPageNextY);
                if (!pageImage) {
                  LOG_ERR("EPUBIMG", "placeholder reason=parser_page_image_alloc source=%s cache=%s",
                          resolvedPath.c_str(), cachedImagePath.c_str());
                  self->failAllocation("page image");
                  return;
                }
                self->currentPage->elements.push_back(std::move(pageImage));
                self->currentPageNextY = BlockStyle::saturatingAdd(
                    BlockStyle::saturatingAdd(self->currentPageNextY, static_cast<int16_t>(displayHeight)),
                    imageMarginBottom);

                // A full-page figure owns its page. Complete it immediately so
                // following figcaption/text cannot be merged into the image's
                // page, while keeping the existing lazy image extraction and
                // viewport clamps unchanged.
                if (fullPageImage) {
                  self->completeCurrentPage();
                  self->completedPageCount++;
                  self->currentPage.reset(new (std::nothrow) Page());
                  if (!self->currentPage) {
                    self->failAllocation("page after full-page image");
                    return;
                  }
                  self->currentPageNextY = 0;
                }

                // The image consumed the empty block's accumulated vertical spacing.
                // Reset the block so the Vertical merge in startNewTextBlock doesn't
                // re-apply the same margins to the next text paragraph.
                if (self->currentTextBlock && self->currentTextBlock->isEmpty()) {
                  BlockStyle resetStyle;
                  resetStyle.alignment = (self->paragraphAlignment == static_cast<uint8_t>(CssTextAlign::None))
                                             ? CssTextAlign::Justify
                                             : static_cast<CssTextAlign>(self->paragraphAlignment);
                  self->currentTextBlock->setBlockStyle(resetStyle);
                }

                self->depth += 1;
                return;
              } else {
                LOG_ERR("EPUBIMG", "placeholder reason=dimension_probe_failed source=%s cache=%s",
                        resolvedPath.c_str(), cachedImagePath.c_str());
                Storage.remove(cachedImagePath.c_str());
              }
            }
          } else {
            LOG_ERR("EPUBIMG", "placeholder reason=unsupported_format source=%s src=%s", resolvedPath.c_str(),
                    src.c_str());
          }  // isFormatSupported
        }
      }

      // Fallback to alt text if image processing fails
      if (!alt.empty()) {
        LOG_ERR("EPUBIMG", "placeholder reason=parser_alt_fallback src=%s alt=%s base=%s", src.c_str(), alt.c_str(),
                self->contentBase.c_str());
        alt = "[Image: " + alt + "]";
        auto altBlockStyle = self->blockStyleStack.back().getCombinedBlockStyle(
            centeredBlockStyle, BlockStyle::CombineAxis::Horizontal);
        self->applyTypographyToBlockStyle(altBlockStyle, self->currentTypographyState());
        self->startNewTextBlock(altBlockStyle.withoutBottom());
        if (self->allocationFailed_) return;
        self->italicUntilDepth = std::min(self->italicUntilDepth, self->depth);
        self->depth += 1;
        self->characterData(userData, alt.c_str(), alt.length());
        // Skip any child content (skip until parent as we pre-advanced depth above)
        self->skipUntilDepth = self->depth - 1;
        return;
      }

      // No alt text, skip
      LOG_ERR("EPUBIMG", "placeholder reason=parser_no_source_or_alt src=%s base=%s mode=%u", src.c_str(),
              self->contentBase.c_str(), static_cast<unsigned>(self->imageRendering));
      self->skipUntilDepth = self->depth;
      self->depth += 1;
      return;
    }
    LOG_ERR("EPUBIMG", "placeholder reason=parser_missing_attributes base=%s mode=%u", self->contentBase.c_str(),
            static_cast<unsigned>(self->imageRendering));
  }

  if (matches(name, SKIP_TAGS, std::size(SKIP_TAGS))) {
    // start skip
    self->skipUntilDepth = self->depth;
    self->depth += 1;
    return;
  }

  // Detect internal <a href="..."> links (footnotes, cross-references)
  // Note: <aside epub:type="footnote"> elements are rendered as normal content
  // without special handling. Links pointing to them are collected as footnotes.
  if (strcmp(name, "a") == 0) {
    const char* href = getAttribute(atts, "href");

    bool isInternalLink = isInternalEpubLink(href);

    // Special case: javascript:void(0) links with data attributes
    // Example: <a href="javascript:void(0)"
    // data-xyz="{&quot;name&quot;:&quot;OPS/ch2.xhtml&quot;,&quot;frag&quot;:&quot;id46&quot;}">
    if (href && strncmp(href, "javascript:", 11) == 0) {
      isInternalLink = false;
      // TODO: Parse data-* attributes to extract actual href
    }

    if (isInternalLink) {
      self->rememberReferencedAnchor(href);
      // Flush buffer before style change
      if (self->partWordBufferIndex > 0) {
        self->flushPartWordBuffer();
        self->nextWordContinues = true;
      }
      self->insideFootnoteLink = true;
      self->footnoteLinkDepth = self->depth;
      strncpy(self->currentFootnote.href, href, sizeof(self->currentFootnote.href) - 1);
      self->currentFootnote.href[sizeof(self->currentFootnote.href) - 1] = '\0';
      self->currentFootnote.number[0] = '\0';
      self->currentFootnoteLinkTextLen = 0;

      // Apply underline style to visually indicate the link.
      StyleStackEntry entry;
      entry.depth = self->depth;
      entry.hasTextDecoration = true;
      entry.textDecoration = CssTextDecoration::Underline;
      applyDirectionToEntry(entry, cssStyle);
      self->inlineStyleStack.push_back(entry);
      self->updateEffectiveInlineStyle();

      // Skip CSS resolution — we already handled styling for this <a> tag
      self->depth += 1;
      return;
    }
  }

  const auto& typography = self->currentTypographyState();
  const int typographyFontId =
      self->renderer.resolveFontIdForPointSize(self->fontId, typography.fontPointSize);
  const float emSize = static_cast<float>(self->renderer.getFontAscenderSize(typographyFontId));
  auto userAlignmentBlockStyle = BlockStyle::fromCssStyle(
      cssStyle, emSize, static_cast<CssTextAlign>(self->paragraphAlignment), self->viewportWidth);
  self->applyTypographyToBlockStyle(userAlignmentBlockStyle, typography);

  // Some EPUBs flatten paragraphs into consecutive block elements without
  // spacing or indentation. Keep the fallback small and only opt it in for
  // paragraph-like tags; headings and list bullets remain untouched.
  if (self->forceParagraphIndents &&
      (strcmp(name, "p") == 0 || strcmp(name, "div") == 0 || strcmp(name, "blockquote") == 0)) {
    userAlignmentBlockStyle.forceParagraphIndent = true;
  }
  if (strcmp(name, "li") == 0 && self->listDepth > 0) {
    userAlignmentBlockStyle.marginLeft = static_cast<int16_t>(
        std::min<int>(userAlignmentBlockStyle.marginLeft + static_cast<int>(self->listDepth) * 12, 48));
  }

  // Verse lines use the existing block inset/indent primitives. Apply this
  // only to paragraph-like children so a verse container does not double the
  // hanging indent through normal parent-style accumulation.
  if (self->verseDepth >= 0 && (strcmp(name, "p") == 0 || boundedVerseSpanBlock)) {
    const int hang = std::max(1, static_cast<int>(emSize + 0.5f));
    if (!cssStyle.hasMarginLeft()) {
      userAlignmentBlockStyle.marginLeft = std::max<int16_t>(userAlignmentBlockStyle.marginLeft,
                                                               static_cast<int16_t>(hang));
    }
    if (!cssStyle.hasTextIndent()) {
      userAlignmentBlockStyle.textIndent = static_cast<int16_t>(-hang);
      userAlignmentBlockStyle.textIndentDefined = true;
    }
  }

  // Letter roles are a small semantic default layered on top of the existing
  // alignment preference. Explicit CSS or a user-selected alignment remains
  // authoritative; defaults only fill missing publisher intent.
  if (self->letterDepth >= 0 && self->paragraphAlignment == static_cast<uint8_t>(CssTextAlign::None) &&
      !cssStyle.hasTextAlign()) {
    if ((semanticFlags & (SEMANTIC_VALEDICTION | SEMANTIC_SIGNATURE | SEMANTIC_HEADER)) != 0) {
      userAlignmentBlockStyle.alignment = CssTextAlign::Right;
      userAlignmentBlockStyle.textAlignDefined = true;
    } else if ((semanticFlags & (SEMANTIC_RECIPIENT | SEMANTIC_SALUTATION)) != 0) {
      userAlignmentBlockStyle.alignment = CssTextAlign::Left;
      userAlignmentBlockStyle.textAlignDefined = true;
    }
  }

  if (strcmp(name, "hr") == 0) {
    auto hrBlockStyle = BlockStyle::fromCssStyle(cssStyle, emSize, CssTextAlign::Left, self->viewportWidth);
    self->applyTypographyToBlockStyle(hrBlockStyle, typography);
    if (!self->embeddedStyle) {
      hrBlockStyle.marginLeft = 0;
      hrBlockStyle.marginRight = 0;
      hrBlockStyle.marginTop = 0;
      hrBlockStyle.marginBottom = 0;
      hrBlockStyle.paddingLeft = 0;
      hrBlockStyle.paddingRight = 0;
      hrBlockStyle.paddingTop = 0;
      hrBlockStyle.paddingBottom = 0;
      hrBlockStyle.textIndentDefined = false;
      hrBlockStyle.textIndent = 0;
    }
    self->emitHorizontalRule(hrBlockStyle);
    self->depth += 1;
    return;
  }

  if (matches(name, HEADER_TAGS, std::size(HEADER_TAGS))) {
    self->currentCssStyle = cssStyle;
    auto headerBlockStyle = BlockStyle::fromCssStyle(cssStyle, emSize, CssTextAlign::Center, self->viewportWidth);
    self->applyTypographyToBlockStyle(headerBlockStyle, typography);
    headerBlockStyle.textAlignDefined = true;
    if (self->embeddedStyle && cssStyle.hasTextAlign()) {
      headerBlockStyle.alignment = cssStyle.textAlign;
    }
    const auto accumulated =
        self->blockStyleStack.back().getCombinedBlockStyle(headerBlockStyle, BlockStyle::CombineAxis::Horizontal);
    self->blockStyleStack.push_back(accumulated);
    self->startNewTextBlock(accumulated.withoutBottom());
    if (self->allocationFailed_) return;
    if (cssStyle.hasFontVariant()) {
      StyleStackEntry entry;
      entry.depth = self->depth;
      entry.hasSmallCaps = true;
      entry.smallCaps = cssStyle.fontVariant == CssFontVariant::SmallCaps;
      self->inlineStyleStack.push_back(entry);
    }
    self->boldUntilDepth = std::min(self->boldUntilDepth, self->depth);
    self->updateEffectiveInlineStyle();
  } else if (matches(name, BLOCK_TAGS, std::size(BLOCK_TAGS)) || boundedVerseSpanBlock) {
    if (strcmp(name, "br") == 0) {
      if (self->partWordBufferIndex > 0) {
        // flush word preceding <br/> to currentTextBlock before calling startNewTextBlock
        self->flushPartWordBuffer();
      }
      // Tag the new block so startNewTextBlock can inject a full line-height gap if
      // the block remains empty (i.e. <br> is a section separator between paragraphs).
      // If the block gets text added before the next block opens it becomes non-empty,
      // goes through makePages() normally, and the flag has no effect (inline <br> case).
      BlockStyle brStyle =
          self->currentTextBlock ? self->currentTextBlock->getBlockStyle() : self->blockStyleStack.back();
      brStyle.fromBrElement = true;
      self->startNewTextBlock(brStyle);
      if (self->allocationFailed_) return;
    } else {
      self->currentCssStyle = cssStyle;
      if (strcmp(name, "caption") == 0 && self->tableDepth == 1) {
        self->tableCaptionDepth = self->depth;
        if (!cssStyle.hasTextAlign()) {
          userAlignmentBlockStyle.alignment = CssTextAlign::Center;
          userAlignmentBlockStyle.textAlignDefined = true;
        }
      }
      if (strcmp(name, "figcaption") == 0 && !cssStyle.hasTextAlign()) {
        userAlignmentBlockStyle.alignment = CssTextAlign::Center;
        userAlignmentBlockStyle.textAlignDefined = true;
      }
      const auto accumulated = self->blockStyleStack.back().getCombinedBlockStyle(
          userAlignmentBlockStyle, BlockStyle::CombineAxis::Horizontal);
      self->blockStyleStack.push_back(accumulated);
      self->startNewTextBlock(accumulated.withoutBottom());
      if (self->allocationFailed_) return;

      const bool captionDefaultItalic =
          (strcmp(name, "caption") == 0 && self->tableDepth == 1) || strcmp(name, "figcaption") == 0;
      if (captionDefaultItalic || cssStyle.hasFontVariant() || redactionRequested) {
        StyleStackEntry entry;
        entry.depth = self->depth;
        if (captionDefaultItalic && !cssStyle.hasFontStyle()) {
          entry.hasItalic = true;
          entry.italic = true;
        }
        if (cssStyle.hasFontVariant()) {
          entry.hasSmallCaps = true;
          entry.smallCaps = cssStyle.fontVariant == CssFontVariant::SmallCaps;
        }
        if (redactionRequested) {
          entry.hasRedaction = true;
          entry.redaction = true;
        }
        self->inlineStyleStack.push_back(entry);
      }
      if (redactionRequested) {
        self->redactionWhitespaceAdded = false;
      }
      self->updateEffectiveInlineStyle();

      if (strcmp(name, "li") == 0) {
        self->currentTextBlock->addWord("\xe2\x80\xa2", EpdFontFamily::REGULAR);
        self->listItemBulletOnly = true;
      }
    }
  } else if (matches(name, UNDERLINE_TAGS, std::size(UNDERLINE_TAGS))) {
    // Flush buffer before style change so preceding text gets current style
    if (self->partWordBufferIndex > 0) {
      self->flushPartWordBuffer();
      self->nextWordContinues = true;
    }
    self->pushDecorationStyleEntry(CssTextDecoration::Underline, cssStyle);
  } else if (matches(name, LINETHROUGH_TAGS, std::size(LINETHROUGH_TAGS))) {
    // Flush buffer before style change so preceding text gets current style
    if (self->partWordBufferIndex > 0) {
      self->flushPartWordBuffer();
      self->nextWordContinues = true;
    }
    self->pushDecorationStyleEntry(CssTextDecoration::LineThrough, cssStyle);
  } else if (matches(name, BOLD_TAGS, std::size(BOLD_TAGS))) {
    // Flush buffer before style change so preceding text gets current style
    if (self->partWordBufferIndex > 0) {
      self->flushPartWordBuffer();
      self->nextWordContinues = true;
    }
    self->boldUntilDepth = std::min(self->boldUntilDepth, self->depth);
    // Push inline style entry for bold tag
    StyleStackEntry entry;
    entry.depth = self->depth;  // Track depth for matching pop
    entry.hasBold = true;
    entry.bold = true;
    if (cssStyle.hasFontStyle()) {
      entry.hasItalic = true;
      entry.italic = cssStyle.fontStyle != CssFontStyle::Normal;
    }
    if (cssStyle.hasFontVariant()) {
      entry.hasSmallCaps = true;
      entry.smallCaps = cssStyle.fontVariant == CssFontVariant::SmallCaps;
    }
    applyTextDecorationToEntry(entry, cssStyle);
    applyDirectionToEntry(entry, cssStyle);
    self->inlineStyleStack.push_back(entry);
    self->updateEffectiveInlineStyle();
  } else if (matches(name, ITALIC_TAGS, std::size(ITALIC_TAGS))) {
    // Flush buffer before style change so preceding text gets current style
    if (self->partWordBufferIndex > 0) {
      self->flushPartWordBuffer();
      self->nextWordContinues = true;
    }
    self->italicUntilDepth = std::min(self->italicUntilDepth, self->depth);
    // Push inline style entry for italic tag
    StyleStackEntry entry;
    entry.depth = self->depth;  // Track depth for matching pop
    entry.hasItalic = true;
    entry.italic = true;
    if (cssStyle.hasFontWeight()) {
      entry.hasBold = true;
      entry.bold = isCssBoldWeight(cssStyle.fontWeight);
    }
    if (cssStyle.hasFontVariant()) {
      entry.hasSmallCaps = true;
      entry.smallCaps = cssStyle.fontVariant == CssFontVariant::SmallCaps;
    }
    applyTextDecorationToEntry(entry, cssStyle);
    applyDirectionToEntry(entry, cssStyle);
    self->inlineStyleStack.push_back(entry);
    self->updateEffectiveInlineStyle();
  } else if (strcmp(name, "sup") == 0 || strcmp(name, "sub") == 0) {
    if (self->partWordBufferIndex > 0) {
      self->flushPartWordBuffer();
      self->nextWordContinues = true;
    }
    StyleStackEntry entry;
    entry.depth = self->depth;
    if (strcmp(name, "sup") == 0) {
      entry.hasSup = true;
      entry.sup = true;
    } else {
      entry.hasSub = true;
      entry.sub = true;
    }
    self->inlineStyleStack.push_back(entry);
    self->updateEffectiveInlineStyle();
  } else if (strcmp(name, "span") == 0 || !isHeaderOrBlock(name)) {
    // Handle span and other inline elements for CSS styling
    if (cssStyle.hasPaddingLeft()) {
      const int16_t inlinePaddingLeft = cssStyle.paddingLeft.toPixelsInt16(emSize, self->viewportWidth);
      if (inlinePaddingLeft > 0) {
        // An empty inline element still occupies its left padding. Keep the
        // geometry pending until the next real token instead of injecting a
        // synthetic word or changing the serialized TextBlock format.
        if (self->partWordBufferIndex > 0) {
          self->flushPartWordBuffer();
        }
        const uint32_t combinedPadding = static_cast<uint32_t>(self->pendingInlinePaddingLeft) +
                                          static_cast<uint32_t>(inlinePaddingLeft);
        self->pendingInlinePaddingLeft = static_cast<uint16_t>(std::min<uint32_t>(combinedPadding, UINT16_MAX));
        self->nextWordContinues = true;
      }
    }
    if (cssStyle.hasFontWeight() || cssStyle.hasFontStyle() || cssStyle.hasFontVariant() ||
        cssStyle.hasTextDecoration() ||
        cssStyle.hasDirection() || cssStyle.hasVerticalAlign() || redactionRequested) {
      // Flush buffer before style change so preceding text gets current style
      if (self->partWordBufferIndex > 0) {
        self->flushPartWordBuffer();
        self->nextWordContinues = true;
      }
      StyleStackEntry entry;
      entry.depth = self->depth;  // Track depth for matching pop
      if (cssStyle.hasFontWeight()) {
        entry.hasBold = true;
        entry.bold = isCssBoldWeight(cssStyle.fontWeight);
      }
      if (cssStyle.hasFontStyle()) {
        entry.hasItalic = true;
        entry.italic = cssStyle.fontStyle != CssFontStyle::Normal;
      }
      if (cssStyle.hasFontVariant()) {
        entry.hasSmallCaps = true;
        entry.smallCaps = cssStyle.fontVariant == CssFontVariant::SmallCaps;
      }
      applyTextDecorationToEntry(entry, cssStyle);
      applyDirectionToEntry(entry, cssStyle);
      if (cssStyle.hasVerticalAlign()) {
        if (cssStyle.verticalAlign == CssVerticalAlign::Super) {
          entry.hasSup = true;
          entry.sup = true;
        } else if (cssStyle.verticalAlign == CssVerticalAlign::Sub) {
          entry.hasSub = true;
          entry.sub = true;
        }
      }
      if (redactionRequested) {
        entry.hasRedaction = true;
        entry.redaction = true;
        self->redactionWhitespaceAdded = false;
      }
      self->inlineStyleStack.push_back(entry);
      self->updateEffectiveInlineStyle();
    }
  }

  // Unprocessed tag, just increasing depth and continue forward
  self->depth += 1;
}

void XMLCALL ChapterHtmlSlimParser::characterData(void* userData, const XML_Char* s, const int len) {
  auto* self = static_cast<ChapterHtmlSlimParser*>(userData);
  if (self->allocationFailed_) return;

  self->consumePendingBlockBoundary();
  if (self->allocationFailed_) return;
  if (!self->currentTextBlock) {
    const BlockStyle& parentBlockStyle = self->blockStyleStack.empty()
                                             ? BlockStyle()
                                             : self->blockStyleStack.back();
    self->startNewTextBlock(parentBlockStyle);
    if (self->allocationFailed_ || !self->currentTextBlock) return;
  }

  // Text directly under body/html has no block element to carry its computed
  // typography. Apply that inherited style only while the block is empty; an
  // inline span inside a real block therefore remains inline and cannot
  // accidentally resize the whole paragraph.
  if (self->currentTextBlock->isEmpty() && self->blockStyleStack.size() == 1) {
    auto style = self->currentTextBlock->getBlockStyle();
    self->applyTypographyToBlockStyle(style, self->currentTypographyState());
    self->currentTextBlock->setBlockStyle(style);
  }

  // Skip content of nested table
  if (self->tableDepth > 1) {
    return;
  }

  // Middle of skip
  if (self->skipUntilDepth < self->depth) {
    return;
  }

  // Collect footnote link display text (for the number label)
  // Skip whitespace and brackets to normalize noterefs like "[1]" → "1"
  if (self->insideFootnoteLink) {
    int start = 0;
    int end = len - 1;

    // Example input and output texts:
    // "     [  12  ]   " => "12"
    // "   turn to 256  " => "turn to 256"

    // Ignore leading whitespaces and left square brackets
    while (start < len && (isWhitespace(s[start]) || (s[start] == '['))) {
      ++start;
    }

    // Ignore trailing whitespaces and right square brackets
    while (end >= start && (isWhitespace(s[end]) || (s[end] == ']'))) {
      --end;
    }

    // Extract footnote link text
    for (int i = start; (self->currentFootnoteLinkTextLen < sizeof(self->currentFootnote.number) - 1) && (i <= end);
         ++i) {
      self->currentFootnote.number[self->currentFootnoteLinkTextLen++] = s[i];
    }
    self->currentFootnote.number[self->currentFootnoteLinkTextLen] = '\0';
  }

  for (int i = 0; i < len; i++) {
    if (isWhitespace(s[i])) {
      // Currently looking at whitespace, if there's anything in the partWordBuffer, flush it
      if (self->partWordBufferIndex > 0) {
        self->flushPartWordBuffer();
      }
      if (self->effectiveRedaction && !self->redactionWhitespaceAdded) {
        self->currentTextBlock->addWord("\xe2\x80\x83", EpdFontFamily::REDACTION, false, false);
        self->redactionWhitespaceAdded = true;
      }
      // Whitespace is a real word boundary — reset continuation state
      self->nextWordContinues = false;
      // Skip the whitespace char
      continue;
    }

    // Detect U+00A0 (non-breaking space, UTF-8: 0xC2 0xA0) or
    //        U+202F (narrow no-break space, UTF-8: 0xE2 0x80 0xAF).
    //
    // Both are rendered as a visible space but must never allow a line break around them.
    // We split the no-break space into its own word token and link the surrounding words
    // with continuation flags so the layout engine treats them as an indivisible group.
    //
    // Example: "200&#xA0;Quadratkilometer" or "200&#x202F;Quadratkilometer"
    //   Input bytes:  "200\xC2\xA0Quadratkilometer"  (or 0xE2 0x80 0xAF for U+202F)
    //   Tokens produced:
    //     [0] "200"               continues=false
    //     [1] " "                 continues=true   (attaches to "200", no gap)
    //     [2] "Quadratkilometer"  continues=true   (attaches to " ", no gap)
    //
    //   The continuation flags prevent the line-breaker from inserting a line break
    //   between "200" and "Quadratkilometer". However, "Quadratkilometer" is now a
    //   standalone word for hyphenation purposes, so Liang patterns can produce
    //   "200 Quadrat-" / "kilometer" instead of the unusable "200" / "Quadratkilometer".
    if (static_cast<uint8_t>(s[i]) == 0xC2 && i + 1 < len && static_cast<uint8_t>(s[i + 1]) == 0xA0) {
      if (self->partWordBufferIndex > 0) {
        self->flushPartWordBuffer();
      }

      self->partWordBuffer[0] = ' ';
      self->partWordBuffer[1] = '\0';
      self->partWordBufferIndex = 1;
      self->nextWordContinues = true;  // Attach space to previous word (no break).
      self->flushPartWordBuffer();

      self->nextWordContinues = true;  // Next real word attaches to this space (no break).

      i++;  // Skip the second byte (0xA0)
      continue;
    }

    // U+202F (narrow no-break space) — identical logic to U+00A0 above.
    if (static_cast<uint8_t>(s[i]) == 0xE2 && i + 2 < len && static_cast<uint8_t>(s[i + 1]) == 0x80 &&
        static_cast<uint8_t>(s[i + 2]) == 0xAF) {
      if (self->partWordBufferIndex > 0) {
        self->flushPartWordBuffer();
      }

      self->partWordBuffer[0] = ' ';
      self->partWordBuffer[1] = '\0';
      self->partWordBufferIndex = 1;
      self->nextWordContinues = true;
      self->flushPartWordBuffer();

      self->nextWordContinues = true;

      i += 2;  // Skip the remaining two bytes (0x80 0xAF)
      continue;
    }

    // Skip Zero Width No-Break Space / BOM (U+FEFF) = 0xEF 0xBB 0xBF
    const XML_Char FEFF_BYTE_1 = static_cast<XML_Char>(0xEF);
    const XML_Char FEFF_BYTE_2 = static_cast<XML_Char>(0xBB);
    const XML_Char FEFF_BYTE_3 = static_cast<XML_Char>(0xBF);

    if (s[i] == FEFF_BYTE_1) {
      // Check if the next two bytes complete the 3-byte sequence
      if ((i + 2 < len) && (s[i + 1] == FEFF_BYTE_2) && (s[i + 2] == FEFF_BYTE_3)) {
        // Sequence 0xEF 0xBB 0xBF found!
        i += 2;    // Skip the next two bytes
        continue;  // Move to the next iteration
      }
    }

    // If we're about to run out of space, then cut the word off and start a new one.
    // For CJK text (no spaces), this is the primary word-breaking mechanism.
    // We must avoid splitting multi-byte UTF-8 sequences across word boundaries,
    // otherwise the trailing bytes become orphaned continuation bytes that the
    // decoder can't interpret.
    if (self->partWordBufferIndex >= MAX_WORD_SIZE) {
      int safeLen = utf8SafeTruncateBuffer(self->partWordBuffer, self->partWordBufferIndex);

      if (safeLen < self->partWordBufferIndex && safeLen > 0) {
        // Incomplete UTF-8 sequence at the end — save it before flushing
        int overflow = self->partWordBufferIndex - safeLen;
        char saved[4];
        for (int j = 0; j < overflow; j++) {
          saved[j] = self->partWordBuffer[safeLen + j];
        }
        self->partWordBufferIndex = safeLen;
        self->flushPartWordBuffer();
        self->nextWordContinues = true;
        for (int j = 0; j < overflow; j++) {
          self->partWordBuffer[j] = saved[j];
        }
        self->partWordBufferIndex = overflow;
      } else {
        self->flushPartWordBuffer();
        self->nextWordContinues = true;
      }
    }

    self->partWordBuffer[self->partWordBufferIndex++] = s[i];
  }

  // Keep token growth bounded: CSS-heavy spans can fragment text into many tiny
  // words, so flush earlier when embedded CSS is active. We still keep the
  // "exclude last line" behavior to preserve paragraph flow across chunks.
  const size_t blockWordCount = self->currentTextBlock->size();
  const size_t softFlushThreshold =
      self->embeddedStyle ? TEXT_BLOCK_SOFT_FLUSH_WORDS_WITH_CSS : TEXT_BLOCK_SOFT_FLUSH_WORDS;
  if (blockWordCount > softFlushThreshold) {
    LOG_DBG("EHP", "Text block soft flush (%u words)", static_cast<unsigned>(blockWordCount));
    const int horizontalInset = self->currentTextBlock->getBlockStyle().totalHorizontalInset();
    const uint16_t effectiveWidth = (horizontalInset < self->viewportWidth)
                                        ? static_cast<uint16_t>(self->viewportWidth - horizontalInset)
                                        : self->viewportWidth;
    epub_publisher_font_catalog::CssRunTextContext cssContext;
    const auto* activeCssContext = self->bindPublisherCssTextContext(cssContext) ? &cssContext : nullptr;
    self->currentTextBlock->layoutAndExtractLines(
        self->renderer, self->fontId, effectiveWidth,
        [self](std::unique_ptr<TextBlock> textBlock) { self->addLineToPage(std::move(textBlock)); },
        self->lineHeightForBlock(self->currentTextBlock->getBlockStyle()), false, activeCssContext);
  }
}

void XMLCALL ChapterHtmlSlimParser::defaultHandlerExpand(void* userData, const XML_Char* s, const int len) {
  auto* self = static_cast<ChapterHtmlSlimParser*>(userData);
  if (self->allocationFailed_) return;

  // Check if this looks like an entity reference (&...;)
  if (len >= 3 && s[0] == '&' && s[len - 1] == ';') {
    const char* utf8Value = lookupHtmlEntity(s, static_cast<size_t>(len));
    if (utf8Value != nullptr) {
      // Known entity: expand to its UTF-8 value
      characterData(userData, utf8Value, strlen(utf8Value));
      return;
    }
    // Unknown entity: preserve original &...; sequence
    characterData(userData, s, len);
    return;
  }
  // Not an entity we recognize - skip it
}

void XMLCALL ChapterHtmlSlimParser::endElement(void* userData, const XML_Char* name) {
  auto* self = static_cast<ChapterHtmlSlimParser*>(userData);
  if (self->allocationFailed_) return;

  // A skipped element and all of its descendants still produce Expat end
  // callbacks. Restore only the bounded skip/depth state here; running the
  // normal block/table/style teardown for skipped tags could pop an ancestor's
  // state and leak hidden/display:none handling into following siblings.
  if (self->skipUntilDepth < self->depth) {
    const bool closingSkippedRoot = self->depth - 1 == self->skipUntilDepth;
    const int closingDepth = self->depth;
    self->depth -= 1;
    if (self->cssParser && self->cssParser->hasBoundedSelectors()) {
      self->commitSelectorElement(closingDepth - 1);
    }
    self->popTypographyState(self->depth);
    // listDepth is incremented before CSS/hidden state is resolved for the
    // skipped list element itself. Descendants never reach that increment.
    if (closingSkippedRoot && (strcmp(name, "ul") == 0 || strcmp(name, "ol") == 0) && self->listDepth > 0) {
      self->listDepth--;
    }
    if (self->depth == 0 && self->documentRootSeen_) self->documentRootClosed_ = true;
    if (self->skipUntilDepth == self->depth) self->skipUntilDepth = INT_MAX;
    return;
  }

  // Check if any style state will change after we decrement depth
  // If so, we MUST flush the partWordBuffer with the CURRENT style first
  // Note: depth hasn't been decremented yet, so we check against (depth - 1)
  const bool willPopStyleStack =
      !self->inlineStyleStack.empty() && self->inlineStyleStack.back().depth == self->depth - 1;
  const bool willClearBold = self->boldUntilDepth == self->depth - 1;
  const bool willClearItalic = self->italicUntilDepth == self->depth - 1;

  const bool styleWillChange = willPopStyleStack || willClearBold || willClearItalic;
  const bool headerOrBlockTag = isHeaderOrBlock(name);
  const bool boundedVerseSpanBlock = strcmp(name, "span") == 0 && self->verseSpanBlockDepth == self->depth - 1;
  const bool blockElementTag = headerOrBlockTag || boundedVerseSpanBlock;
  const bool tableStructuralTag = isTableStructuralTag(name);

  if (self->tableDepth > 1 && strcmp(name, "table") == 0) {
    // get rid of all text inside the nested table
    self->partWordBufferIndex = 0;
    self->tableDepth -= 1;
    LOG_DBG("EHP", "nested table detected, get rid of its content");
    self->popTypographyState(self->depth);
    return;
  }

  // Flush buffer with current style BEFORE any style changes
  if (self->partWordBufferIndex > 0) {
    // Flush if style will change OR if we're closing a block/structural element
    const bool isInlineTag = !blockElementTag && !tableStructuralTag &&
                             !matches(name, IMAGE_TAGS, std::size(IMAGE_TAGS)) && self->depth != 1;
    const bool shouldFlush = styleWillChange || blockElementTag || matches(name, BOLD_TAGS, std::size(BOLD_TAGS)) ||
                             matches(name, ITALIC_TAGS, std::size(ITALIC_TAGS)) ||
                             matches(name, UNDERLINE_TAGS, std::size(UNDERLINE_TAGS)) ||
                             matches(name, LINETHROUGH_TAGS, std::size(LINETHROUGH_TAGS)) || tableStructuralTag ||
                             matches(name, IMAGE_TAGS, std::size(IMAGE_TAGS)) || self->depth == 1;

    if (shouldFlush) {
      self->flushPartWordBuffer();
      // If closing an inline element, the next word fragment continues the same visual word
      if (isInlineTag) {
        self->nextWordContinues = true;
      }
    }
  }

  const int closingDepth = self->depth;
  self->depth -= 1;
  if (self->cssParser && self->cssParser->hasBoundedSelectors()) {
    self->commitSelectorElement(closingDepth - 1);
  }
  self->popTypographyState(self->depth);
  if (self->depth == 0 && self->documentRootSeen_) self->documentRootClosed_ = true;

  if (strcmp(name, "ul") == 0 || strcmp(name, "ol") == 0) {
    if (self->listDepth > 0) self->listDepth--;
  }

  // Closing a footnote link — create entry from collected text and href
  if (self->insideFootnoteLink && self->depth == self->footnoteLinkDepth) {
    if (self->currentFootnote.number[0] != '\0' && self->currentFootnote.href[0] != '\0') {
      FootnoteEntry entry;
      strncpy(entry.number, self->currentFootnote.number, sizeof(entry.number) - 1);
      entry.number[sizeof(entry.number) - 1] = '\0';
      strncpy(entry.href, self->currentFootnote.href, sizeof(entry.href) - 1);
      entry.href[sizeof(entry.href) - 1] = '\0';
      int wordIndex =
          self->wordsExtractedInBlock + (self->currentTextBlock ? static_cast<int>(self->currentTextBlock->size()) : 0);
      self->pendingFootnotes.push_back({wordIndex, entry});
    }
    self->insideFootnoteLink = false;
  }

  // Leaving skip
  if (self->skipUntilDepth == self->depth) {
    self->skipUntilDepth = INT_MAX;
  }

  if (self->tableDepth == 1 && (strcmp(name, "td") == 0 || strcmp(name, "th") == 0)) {
    self->nextWordContinues = false;
  }

  if (self->tableDepth == 1 && (strcmp(name, "tr") == 0)) {
    self->nextWordContinues = false;
  }

  if (self->tableDepth == 1 && strcmp(name, "table") == 0) {
    self->tableDepth -= 1;
    self->tableRowIndex = 0;
    self->tableColIndex = 0;
    self->nextWordContinues = false;
  }

  // Leaving bold tag
  if (self->boldUntilDepth == self->depth) {
    self->boldUntilDepth = INT_MAX;
  }

  // Leaving italic tag
  if (self->italicUntilDepth == self->depth) {
    self->italicUntilDepth = INT_MAX;
  }

  // Pop from inline style stack if we pushed an entry at this depth
  // This handles all inline elements: b, i, u, span, etc.
  if (!self->inlineStyleStack.empty() && self->inlineStyleStack.back().depth == self->depth) {
    self->inlineStyleStack.pop_back();
    self->updateEffectiveInlineStyle();
  }

  // Clear block style when leaving header or block elements
  if (blockElementTag) {
    self->currentCssStyle.reset();
    self->updateEffectiveInlineStyle();

    // br is self-closing and not a container — it doesn't push/pop the stack.
    if (strcmp(name, "br") != 0 && self->blockStyleStack.size() > 1) {
      // Apply closing element's bottom margin to the current text block so
      // container spacing appears after the element's content (on the last child),
      // not on the first child via the empty-block merge in startNewTextBlock.
      if (self->currentTextBlock) {
        const auto style = self->currentTextBlock->getBlockStyle();
        self->currentTextBlock->setBlockStyle(style.addBottom(self->blockStyleStack.back()));
      }
      self->blockStyleStack.pop_back();
    }

    // </li> closes: if the bullet never got inline text (empty <li> or <li> with only
    // block children that were flushed), clear the flag so the next sibling doesn't
    // merge into this block.
    if (strcmp(name, "li") == 0) {
      self->listItemBulletOnly = false;
    }

    if (strcmp(name, "caption") == 0 && self->tableCaptionDepth == self->depth) {
      self->tableCaptionDepth = -1;
    }
    if (boundedVerseSpanBlock) self->verseSpanBlockDepth = -1;
    self->blockBoundaryPending = true;
  }

  if (self->verseDepth == self->depth && (self->verseDepth >= 0 || (self->depth == 0 && strcmp(name, "body") == 0))) {
    self->verseDepth = -1;
  }
  if (self->letterDepth == self->depth) self->letterDepth = -1;
  if (self->fullPageContainerDepth == self->depth) self->fullPageContainerDepth = -1;
}

ChapterHtmlSlimParser::~ChapterHtmlSlimParser() { abortParse(); }

bool ChapterHtmlSlimParser::bindPublisherCssTextContext(epub_publisher_font_catalog::CssRunTextContext& context) {
  if (!publisherCssRunsEnabled || !publisherCssRenderContext || !currentPage) return false;
  if (!publisherCssPagePassOpen) {
    publisherCssRenderContext->beginPass();
    publisherCssPagePassOpen = true;
  }
  context = *publisherCssRenderContext;
  context.plan = currentPage->beginPublisherCssRunPlan();
  if (!context.plan) return false;
  context.blockId = static_cast<uint16_t>(context.plan->blockCount());
  return true;
}

void ChapterHtmlSlimParser::endPublisherCssPagePass() {
  if (!publisherCssPagePassOpen) return;
  publisherCssRenderContext->endPass();
  publisherCssPagePassOpen = false;
}

void ChapterHtmlSlimParser::completeCurrentPage() {
  endPublisherCssPagePass();
  completePageFn(std::move(currentPage), xpathParagraphIndex, xpathListItemIndex);
}

bool ChapterHtmlSlimParser::writeSanitizedChunk(void* userData, const uint8_t* data, const size_t size) {
  auto* self = static_cast<ChapterHtmlSlimParser*>(userData);
  if (!self->xmlParser_) return false;
  if (XML_Parse(self->xmlParser_, reinterpret_cast<const char*>(data), static_cast<int>(size), XML_FALSE) ==
      XML_STATUS_ERROR) {
    self->parseError_ = XML_GetErrorCode(self->xmlParser_);
    return false;
  }
  return true;
}

bool ChapterHtmlSlimParser::beginParse() {
  EpubDiagnostics::Scope diagnostics("parser_begin_start", "parser_begin_end");
  allocationFailed_ = false;
  parseError_ = XML_ERROR_NONE;
  ampersandSanitizer_.reset();
  recoveryInputBuffer_.reset();
  referencedAnchorIds.clear();
  unresolvedInlineAnchors.clear();
  documentRootSeen_ = false;
  documentRootClosed_ = false;
  blockBoundaryPending = false;
  parserBytesAtLastYield_ = 0;
  // Initialize block style stack with a root entry representing "no ancestor block elements".
  // The user's paragraph alignment is set as the default so child elements without explicit
  // text-align inherit it correctly through getCombinedBlockStyle.
  BlockStyle rootBlockStyle;
  rootBlockStyle.alignment = (this->paragraphAlignment == static_cast<uint8_t>(CssTextAlign::None))
                                 ? CssTextAlign::Justify
                                 : static_cast<CssTextAlign>(this->paragraphAlignment);
  blockStyleStack.clear();
  blockStyleStack.reserve(8);
  blockStyleStack.push_back(rootBlockStyle);

  TypographyState rootTypography;
  const uint8_t readerPointSize = renderer.getFontPointSize(fontId);
  rootTypography.fontSizePt = readerPointSize != 0
                                  ? static_cast<float>(readerPointSize)
                                  : std::max(1.0f, renderer.getFontAscenderSize(fontId) / CSS_POINTS_TO_PIXELS);
  rootTypography.depth = -1;
  typographyStack.clear();
  typographyStack.reserve(8);
  typographyStack.push_back(rootTypography);

  auto paragraphAlignmentBlockStyle = BlockStyle();
  paragraphAlignmentBlockStyle.textAlignDefined = true;
  const auto align = rootBlockStyle.alignment;
  paragraphAlignmentBlockStyle.alignment = align;
  startNewTextBlock(paragraphAlignmentBlockStyle);
  if (allocationFailed_) return false;

  xmlParser_ = XML_ParserCreate(nullptr);
  if (!xmlParser_) {
    LOG_ERR("EHP", "Couldn't allocate memory for parser");
    return false;
  }

  // Handle HTML entities (like &nbsp;) that aren't in XML spec or DTD
  // Using DefaultHandlerExpand preserves normal entity expansion from DOCTYPE
  XML_SetDefaultHandlerExpand(xmlParser_, defaultHandlerExpand);

  if (recoverBareAmpersands_) {
    ampersandSanitizer_.reset(new (std::nothrow) TocNavAmpersandSanitizer(writeSanitizedChunk, this));
    recoveryInputBuffer_.reset(new (std::nothrow) std::array<uint8_t, PARSE_BUFFER_SIZE>());
    if (!ampersandSanitizer_ || !recoveryInputBuffer_) {
      LOG_ERR("EHP", "Couldn't allocate ampersand recovery state");
      ampersandSanitizer_.reset();
      recoveryInputBuffer_.reset();
      destroyXmlParser(xmlParser_);
      xmlParser_ = nullptr;
      return false;
    }
  }

  if (!Storage.openFileForRead("EHP", filepath, parseFile_)) {
    ampersandSanitizer_.reset();
    recoveryInputBuffer_.reset();
    destroyXmlParser(xmlParser_);
    xmlParser_ = nullptr;
    return false;
  }

  // Get file size to decide whether to show indexing popup.
  if (popupFn && parseFile_.size() >= MIN_SIZE_FOR_POPUP) {
    popupFn();
  }

  XML_SetUserData(xmlParser_, this);
  XML_SetElementHandler(xmlParser_, startElement, endElement);
  XML_SetCharacterDataHandler(xmlParser_, characterData);

  parseStartTime_ = millis();
  return true;
}

ChapterHtmlSlimParser::ParseStatus ChapterHtmlSlimParser::parseStep() {
  const auto parseErrorStatus = [this]() {
    const XML_Error error = parseError_ != XML_ERROR_NONE ? parseError_ : XML_GetErrorCode(xmlParser_);
    parseError_ = error;
    if (documentRootClosed_ && error == XML_ERROR_JUNK_AFTER_DOC_ELEMENT) {
      // Some reading-system exporters append a non-XML trailer after the
      // closing XHTML root. Everything useful has already been delivered by
      // Expat, so accept the completed document and discard the trailer.
      LOG_DBG("EHP", "Ignoring trailing content after closed XHTML root");
      return ParseStatus::Done;
    }
    LOG_ERR("EHP", "Parse error at line %lu:\n%s", XML_GetCurrentLineNumber(xmlParser_),
            XML_ErrorString(error));
    return ParseStatus::Error;
  };

  if (recoverBareAmpersands_) {
    const size_t len = parseFile_.read(recoveryInputBuffer_->data(), recoveryInputBuffer_->size());

    if (len == 0 && parseFile_.available() > 0) {
      LOG_ERR("EHP", "File read error");
      return ParseStatus::Error;
    }

    const bool done = parseFile_.available() == 0;
    if (!ampersandSanitizer_ || !ampersandSanitizer_->write(recoveryInputBuffer_->data(), len)) {
      if (parseError_ != XML_ERROR_NONE) return parseErrorStatus();
      LOG_ERR("EHP", "Ampersand recovery failed");
      return ParseStatus::Error;
    }

    if (done) {
      if (!ampersandSanitizer_->finish()) {
        if (parseError_ != XML_ERROR_NONE) return parseErrorStatus();
        LOG_ERR("EHP", "Ampersand recovery flush failed");
        return ParseStatus::Error;
      }
      if (XML_Parse(xmlParser_, nullptr, 0, XML_TRUE) == XML_STATUS_ERROR) {
        parseError_ = XML_GetErrorCode(xmlParser_);
        return parseErrorStatus();
      }
    }

    if (allocationFailed_) return ParseStatus::Error;

    const size_t consumed = parseFile_.position();
    if (consumed - parserBytesAtLastYield_ >= PARSER_YIELD_INTERVAL) {
      yieldParserWork();
      parserBytesAtLastYield_ = consumed;
    }
    return done ? ParseStatus::Done : ParseStatus::More;
  }

  void* const buf = XML_GetBuffer(xmlParser_, PARSE_BUFFER_SIZE);
  if (!buf) {
    LOG_ERR("EHP", "Couldn't allocate memory for buffer");
    return ParseStatus::Error;
  }

  const size_t len = parseFile_.read(buf, PARSE_BUFFER_SIZE);

  if (len == 0 && parseFile_.available() > 0) {
    LOG_ERR("EHP", "File read error");
    return ParseStatus::Error;
  }

  const int done = parseFile_.available() == 0;

  if (XML_ParseBuffer(xmlParser_, static_cast<int>(len), done) == XML_STATUS_ERROR) {
    parseError_ = XML_GetErrorCode(xmlParser_);
    return parseErrorStatus();
  }

  if (allocationFailed_) {
    // The callback may have observed a null page/block during this parse
    // buffer. Stop before the next XML chunk can dereference it or commit a
    // misleading partial section.
    return ParseStatus::Error;
  }

  const size_t consumed = parseFile_.position();
  if (consumed - parserBytesAtLastYield_ >= PARSER_YIELD_INTERVAL) {
    yieldParserWork();
    parserBytesAtLastYield_ = consumed;
  }

  return done ? ParseStatus::Done : ParseStatus::More;
}

void ChapterHtmlSlimParser::abortParse() {
  const bool wasActive = xmlParser_ || parseFile_.isOpen() || ampersandSanitizer_ || recoveryInputBuffer_;
  const unsigned long abortStartMs = millis();
  endPublisherCssPagePass();
  if (wasActive) EpubDiagnostics::record("parser_abort_start");
  if (xmlParser_) {
    destroyXmlParser(xmlParser_);
    xmlParser_ = nullptr;
  }
  ampersandSanitizer_.reset();
  recoveryInputBuffer_.reset();
  // Only close the file if it was successfully opened in beginParse()
  if (parseFile_.isOpen()) {
    parseFile_.close();
  }
  referencedAnchorIds.clear();
  unresolvedInlineAnchors.clear();
  typographyStack.clear();
  if (wasActive) EpubDiagnostics::record("parser_abort_end", -1, -1, millis() - abortStartMs);
}

bool ChapterHtmlSlimParser::finishParse() {
  EpubDiagnostics::Scope diagnostics("parser_finish_start", "parser_finish_end");
  if (xmlParser_) {
    LOG_DBG("EHP", "Time to parse and build pages: %lu ms", millis() - parseStartTime_);
    destroyXmlParser(xmlParser_);
    xmlParser_ = nullptr;
  }
  ampersandSanitizer_.reset();
  recoveryInputBuffer_.reset();
  parseFile_.close();
  referencedAnchorIds.clear();
  unresolvedInlineAnchors.clear();
  typographyStack.clear();

  // Flush any text that is still buffered. A preceding block-boundary event can
  // already have reset currentTextBlock while leaving a non-empty currentPage
  // waiting for EOF, so page finalization must not depend on the text block
  // pointer still being present.
  if (currentTextBlock) {
    makePages();
    currentTextBlock.reset();
  }

  if (!pendingAnchorId.empty()) {
    anchorData.push_back({std::move(pendingAnchorId), static_cast<uint16_t>(completedPageCount)});
    pendingAnchorId.clear();
  }

  // Do not drop a partially filled final page when the last parser event was a
  // skipped/hidden element. Never emit an empty trailing page.
  if (currentPage && !currentPage->elements.empty()) {
    completeCurrentPage();
    completedPageCount++;
  }
  currentPage.reset();

  EpubDiagnostics::record("parser_finish_result", -1, -1, 0, 0, completedPageCount, anchorData.size(), 1);

  return true;
}

bool ChapterHtmlSlimParser::parseAndBuildPages() {
  if (!beginParse()) {
    return false;
  }
  for (;;) {
    const ParseStatus status = parseStep();
    if (status == ParseStatus::Error) {
      abortParse();
      return false;
    }
    if (status == ParseStatus::Done) {
      break;
    }
  }
  return finishParse();
}

void ChapterHtmlSlimParser::addLineToPage(std::unique_ptr<TextBlock> line) {
  const int lineHeight = lineHeightForBlock(line->getBlockStyle());

  if (!currentPage) {
    currentPage.reset(new (std::nothrow) Page());
    if (!currentPage) {
      failAllocation("line page");
      return;
    }
    currentPageNextY = 0;
  }

  if (currentPageNextY + lineHeight > viewportHeight) {
    completeCurrentPage();
    completedPageCount++;
    currentPage.reset(new (std::nothrow) Page());
    if (!currentPage) {
      failAllocation("page after line break");
      return;
    }
    currentPageNextY = 0;
  }

  if (line->cssRunCount() > 0 && !currentPage->admitPublisherCssRuns(line->cssRunCount())) {
    // Admission is whole-line: do not retain a partial CSS prefix once the
    // page contract is exhausted. The legacy bitmap geometry is already final.
    line->clearCssRuns();
  }

  // Track cumulative words to assign footnotes to the page containing their anchor
  wordsExtractedInBlock += line->wordCount();
  auto footnoteIt = pendingFootnotes.begin();
  while (footnoteIt != pendingFootnotes.end() && footnoteIt->first <= wordsExtractedInBlock) {
    currentPage->addFootnote(footnoteIt->second.number, footnoteIt->second.href);
    ++footnoteIt;
  }
  pendingFootnotes.erase(pendingFootnotes.begin(), footnoteIt);

  // Apply horizontal left inset (margin + padding) as x position offset
  const int16_t xOffset = line->getBlockStyle().leftInset();
  auto pageLine = makeUniqueNoThrow<PageLine>(std::move(line), xOffset, currentPageNextY);
  if (!pageLine) {
    failAllocation("page line");
    return;
  }
  currentPage->elements.push_back(std::move(pageLine));
  currentPageNextY = BlockStyle::saturatingAdd(currentPageNextY, static_cast<int16_t>(lineHeight));
}

void ChapterHtmlSlimParser::makePages() {
  if (!currentTextBlock) {
    LOG_ERR("EHP", "!! No text block to make pages for !!");
    return;
  }

  if (!currentPage) {
    currentPage.reset(new (std::nothrow) Page());
    if (!currentPage) {
      failAllocation("paragraph page");
      return;
    }
    currentPageNextY = 0;
  }

  // Apply top spacing before the paragraph (stored in pixels)
  const BlockStyle& blockStyle = currentTextBlock->getBlockStyle();
  const int lineHeight = lineHeightForBlock(blockStyle);
  if (blockStyle.marginTop > 0) {
    currentPageNextY = BlockStyle::saturatingAdd(currentPageNextY, blockStyle.marginTop);
  }
  if (blockStyle.paddingTop > 0) {
    currentPageNextY = BlockStyle::saturatingAdd(currentPageNextY, blockStyle.paddingTop);
  }

  // Calculate effective width accounting for horizontal margins/padding
  const int horizontalInset = blockStyle.totalHorizontalInset();
  const uint16_t effectiveWidth =
      (horizontalInset < viewportWidth) ? static_cast<uint16_t>(viewportWidth - horizontalInset) : viewportWidth;

  epub_publisher_font_catalog::CssRunTextContext cssContext;
  const auto* activeCssContext = bindPublisherCssTextContext(cssContext) ? &cssContext : nullptr;
  currentTextBlock->layoutAndExtractLines(
      renderer, fontId, effectiveWidth,
      [this](std::unique_ptr<TextBlock> textBlock) { addLineToPage(std::move(textBlock)); }, lineHeight, true,
      activeCssContext);

  // Fallback: transfer any remaining pending footnotes to current page.
  // Normally addLineToPage handles this via word-index tracking, but this catches
  // edge cases where a footnote's word index equals the exact block size.
  if (!pendingFootnotes.empty() && currentPage) {
    for (const auto& [idx, fn] : pendingFootnotes) {
      currentPage->addFootnote(fn.number, fn.href);
    }
    pendingFootnotes.clear();
  }

  // Apply bottom spacing after the paragraph (stored in pixels)
  if (blockStyle.marginBottom > 0) {
    currentPageNextY = BlockStyle::saturatingAdd(currentPageNextY, blockStyle.marginBottom);
  }
  if (blockStyle.paddingBottom > 0) {
    currentPageNextY = BlockStyle::saturatingAdd(currentPageNextY, blockStyle.paddingBottom);
  }

  // Extra paragraph spacing if enabled (default behavior)
  if (extraParagraphSpacing) {
    currentPageNextY = BlockStyle::saturatingAdd(currentPageNextY, static_cast<int16_t>(lineHeight / 2));
  }
}

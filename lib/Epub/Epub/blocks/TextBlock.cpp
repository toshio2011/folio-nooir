#include "TextBlock.h"

#include <BidiUtils.h>
#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>
#include <Serialization.h>

#include <cstring>

size_t TextBlock::arenaSize(const uint16_t wordCount, const bool hasFocus, const uint16_t textBytes,
                            const uint8_t cssRunCount) {
  // Layout documented in TextBlock.h: 16-bit arrays first, then 8-bit arrays, then text.
  size_t size = static_cast<size_t>(wordCount) * (sizeof(uint16_t) + sizeof(int16_t) + sizeof(uint8_t));
  if (hasFocus) {
    size += static_cast<size_t>(wordCount) * (sizeof(uint16_t) + sizeof(uint8_t));
  }
  return cssRunCount == 0 ? size + textBytes
                          : cssRunsOffset(wordCount, hasFocus, textBytes) +
                                static_cast<size_t>(cssRunCount) * sizeof(epub_publisher_font_catalog::CssRunSpan);
}

size_t TextBlock::cssRunsOffset(const uint16_t wordCount, const bool hasFocus, const uint16_t textBytes) {
  const size_t dataOffset = arenaSize(wordCount, hasFocus, textBytes, 0);
  constexpr size_t alignment = alignof(epub_publisher_font_catalog::CssRunSpan);
  return (dataOffset + alignment - 1) & ~(alignment - 1);
}

void TextBlock::bindArenaPointers() {
  uint8_t* base = arena.get();
  const size_t wc = numWords;
  textOffArr = reinterpret_cast<const uint16_t*>(base);
  xposArr = reinterpret_cast<const int16_t*>(base + wc * 2);
  size_t off = wc * 4;
  if (focusPresent) {
    focusSuffixXArr = reinterpret_cast<const uint16_t*>(base + off);
    off += wc * 2;
  }
  stylesArr = base + off;
  off += wc;
  if (focusPresent) {
    focusBoundaryArr = base + off;
    off += wc;
  }
  textArr = reinterpret_cast<const char*>(base + off);
  cssRunsArr = nullptr;
  if (cssRunCount_ > 0) {
    cssRunsArr = reinterpret_cast<const epub_publisher_font_catalog::CssRunSpan*>(
        base + cssRunsOffset(numWords, focusPresent, textBytes));
  }
}

TextBlock::TextBlock(const std::vector<std::string>& words, const std::vector<int16_t>& wordXpos,
                     const std::vector<EpdFontFamily::Style>& wordStyles, const std::vector<uint8_t>& focusBoundary,
                     const std::vector<uint16_t>& focusSuffixX, const BlockStyle& blockStyle,
                     const int8_t characterSpacing, const std::vector<epub_publisher_font_catalog::CssRunSpan>& cssRuns)
    : blockStyle(blockStyle),
      characterSpacing(characterSpacing < -5 ? -5 : (characterSpacing > 5 ? 5 : characterSpacing)) {
  // Focus annotations are optional: empty vectors mean no word in this block has a split.
  // When present, they must be sized in lockstep with words[].
  const bool hasFocus = !focusBoundary.empty();
  if (cssRuns.size() > epub_publisher_font_catalog::kPublisherCssRunsPerBlock) {
    LOG_ERR("TXB", "Construction failed: CSS run count %u exceeds limit", static_cast<uint32_t>(cssRuns.size()));
    isValid = false;
    return;
  }
  if (words.size() != wordXpos.size() || words.size() != wordStyles.size() || words.size() > 10000 ||
      (hasFocus && (words.size() != focusBoundary.size() || words.size() != focusSuffixX.size()))) {
    LOG_ERR("TXB", "Construction failed: size mismatch (words=%u, xpos=%u, styles=%u, boundary=%u, suffixX=%u)",
            static_cast<uint32_t>(words.size()), static_cast<uint32_t>(wordXpos.size()),
            static_cast<uint32_t>(wordStyles.size()), static_cast<uint32_t>(focusBoundary.size()),
            static_cast<uint32_t>(focusSuffixX.size()));
    isValid = false;
    return;
  }

  numWords = static_cast<uint16_t>(words.size());
  focusPresent = hasFocus;
  cssRunCount_ = static_cast<uint8_t>(cssRuns.size());
  if (numWords == 0) {
    return;  // valid empty block, no arena
  }

  // Pass 1: total text size, one NUL per word. A line is at most a physical
  // row of the page, so uint16_t offsets are ample; reject anything larger.
  size_t totalText = 0;
  for (const auto& w : words) totalText += w.size() + 1;
  if (totalText > UINT16_MAX) {
    LOG_ERR("TXB", "Construction failed: text size %u exceeds arena limit", static_cast<uint32_t>(totalText));
    numWords = 0;
    focusPresent = false;
    isValid = false;
    return;
  }
  textBytes = static_cast<uint16_t>(totalText);

  for (const auto& span : cssRuns) {
    const uint32_t endWord = static_cast<uint32_t>(span.firstWord) + span.wordCount;
    if (span.familyId == 0 || span.wordCount == 0 || endWord > numWords || span.cssWeight < 1 ||
        span.cssWeight > 1000 || span.cssStyle > 2) {
      LOG_ERR("TXB", "Construction failed: invalid CSS run");
      isValid = false;
      return;
    }
  }

  const size_t size = arenaSize(numWords, focusPresent, textBytes, cssRunCount_);
  arena = makeUniqueNoThrow<uint8_t[]>(size);
  if (!arena) {
    LOG_ERR("TXB", "OOM: arena %u bytes", static_cast<uint32_t>(size));
    numWords = 0;
    textBytes = 0;
    focusPresent = false;
    isValid = false;
    return;
  }
  bindArenaPointers();

  // Pass 2: fill. Mutable aliases of the const views bound above.
  auto* textOff = const_cast<uint16_t*>(textOffArr);
  auto* xpos = const_cast<int16_t*>(xposArr);
  auto* styles = const_cast<uint8_t*>(stylesArr);
  auto* text = const_cast<char*>(textArr);
  uint16_t off = 0;
  for (uint16_t i = 0; i < numWords; i++) {
    textOff[i] = off;
    xpos[i] = wordXpos[i];
    styles[i] = static_cast<uint8_t>(wordStyles[i]);
    memcpy(text + off, words[i].data(), words[i].size());
    off += static_cast<uint16_t>(words[i].size());
    text[off++] = '\0';
  }
  if (cssRunCount_ > 0) {
    auto* runs = const_cast<epub_publisher_font_catalog::CssRunSpan*>(cssRunsArr);
    std::copy(cssRuns.begin(), cssRuns.end(), runs);
  }
  if (focusPresent) {
    auto* suffixX = const_cast<uint16_t*>(focusSuffixXArr);
    auto* boundary = const_cast<uint8_t*>(focusBoundaryArr);
    for (uint16_t i = 0; i < numWords; i++) {
      suffixX[i] = focusSuffixX[i];
      boundary[i] = focusBoundary[i];
    }
  }
}

void TextBlock::render(const GfxRenderer& renderer, const int fontId, const int x, const int y,
                       const bool guideDots,
                       const epub_publisher_font_catalog::CssRunTextContext* cssContext) const {
  if (!isValid) {
    LOG_ERR("TXB", "Render skipped: invalid block");
    return;
  }

  const bool scanning = renderer.isFontCacheScanning();
  const int blockFontId = renderer.resolveFontIdForPointSize(fontId, blockStyle.fontPointSize);
  const int ascender = renderer.getFontAscenderSize(blockFontId);
  const int renderY = y + blockStyle.lineTopOverhangPx;

  struct DecorationLineTracker {
    EpdFontFamily::Style style;
    int yOffset;
    int startX = -1;
    int endX = -1;
    int yPos = 0;

    bool active() const { return startX != -1; }
    void reset() {
      startX = -1;
      endX = -1;
      yPos = 0;
    }
  };

  DecorationLineTracker decorationLines[] = {
      {EpdFontFamily::UNDERLINE, ascender + 2},
      {EpdFontFamily::STRIKETHROUGH, ascender * 4 / 5},
  };

  const auto flushDecoration = [&](DecorationLineTracker& line) {
    if (line.active()) {
      renderer.drawLine(line.startX, line.yPos, line.endX, line.yPos, 2, true);
      line.reset();
    }
  };
  const auto flushDecorations = [&]() {
    for (auto& line : decorationLines) {
      flushDecoration(line);
    }
  };

  const auto cssSpanForWord = [&](const uint16_t wordIndex) -> const epub_publisher_font_catalog::CssRunSpan* {
    for (uint8_t runIndex = 0; runIndex < cssRunCount_; ++runIndex) {
      const auto& span = cssRunsArr[runIndex];
      if (wordIndex >= span.firstWord && wordIndex < static_cast<uint32_t>(span.firstWord) + span.wordCount) {
        return &span;
      }
    }
    return nullptr;
  };
  const auto measureCssWord = [&](const uint16_t wordIndex, std::string_view word, const uint8_t bitmapStyle,
                                  int& width) {
    const auto* span = cssSpanForWord(wordIndex);
    return cssContext && span && cssContext->measureStyle(*span, word, bitmapStyle, width);
  };

  for (uint16_t i = 0; i < numWords; i++) {
    const char* word = wordText(i);
    const int wordX = xposArr[i] + x;
    const EpdFontFamily::Style currentStyle = wordStyle(i);
    const auto baseDir =
        static_cast<BidiUtils::BidiBaseDir>(BidiUtils::detectParagraphLevel(word, blockStyle.isRtl ? 1 : 0));
    const uint8_t boundary = focusBoundary(i);

    // SUP/SUB shift the baseline passed to drawText; the glyph is also scaled 50% inside
    // drawText, so these offsets are chosen relative to the full-size ascender:
    //   SUP: raise by 40% of ascender — sits clearly above the cap-height
    //   SUB: lower by 25% of ascender — descends below baseline without clashing with ascenders below
    int wordY = renderY;
    if ((currentStyle & EpdFontFamily::SUP) != 0) {
      wordY -= ascender * 2 / 5;
    } else if ((currentStyle & EpdFontFamily::SUB) != 0) {
      wordY += ascender / 4;
    }

    const bool redacted = (currentStyle & EpdFontFamily::REDACTION) != 0;
    const auto baseStyle = static_cast<EpdFontFamily::Style>(currentStyle & ~EpdFontFamily::REDACTION);
    bool drawnWithCss = false;

    if (redacted) {
      // Redaction is deliberately a render-time black bar. The original text
      // remains in the cached layout so wrapping stays deterministic, while no
      // unsupported glyph or font allocation is needed to display it.
      if (!scanning) {
        const int width = std::max(2, renderer.getTextWidth(blockFontId, word, baseStyle, baseDir, characterSpacing));
        const int height = std::max(2, ascender - 2);
        renderer.fillRect(wordX, wordY + 1, width, height, true);
      }
      continue;
    }

    if (boundary > 0) {
      // Focus split: draw bold prefix, then the regular suffix at a pre-computed x offset.
      // The bold prefix is bounded to 9 codepoints by the clamp on targetBoldChars in
      // ParsedText::addWord; 9 UTF-8 codepoints occupy at most 9 * 4 = 36 bytes, +1 for null = 37.
      // suffixX is computed at cache-creation time to avoid font metric lookups at render time.
      static constexpr size_t MAX_FOCUS_PREFIX_BYTES = 9 * 4 + 1;
      char boldBuf[40];
      static_assert(sizeof(boldBuf) >= MAX_FOCUS_PREFIX_BYTES,
                    "boldBuf too small for max focus prefix (9 codepoints * 4 UTF-8 bytes + null)");
      const auto boldStyle = static_cast<EpdFontFamily::Style>(currentStyle | EpdFontFamily::BOLD);
      const size_t boldLen =
          std::min<size_t>({static_cast<size_t>(boundary), static_cast<size_t>(wordTextLen(i)), sizeof(boldBuf) - 1});
      memcpy(boldBuf, word, boldLen);
      boldBuf[boldLen] = '\0';
      renderer.drawText(blockFontId, wordX, wordY, boldBuf, true, boldStyle, baseDir, characterSpacing);
      const int suffixX = wordX + focusSuffixXArr[i];
      renderer.drawText(blockFontId, suffixX, wordY, word + boldLen, true, currentStyle, baseDir, characterSpacing);
    } else {
      const uint8_t bitmapStyle = static_cast<uint8_t>(baseStyle) & 0x03;
      const bool cssStyleSupported = (static_cast<uint8_t>(baseStyle) &
                                      static_cast<uint8_t>(EpdFontFamily::SUP | EpdFontFamily::SUB)) == 0;
      if (cssContext && cssStyleSupported && boundary == 0) {
        const auto* span = cssSpanForWord(i);
        drawnWithCss = span && cssContext->drawStyle(*span, word, bitmapStyle, wordX, wordY, true);
      }
      if (!drawnWithCss) {
        renderer.drawText(blockFontId, wordX, wordY, word, true, currentStyle, baseDir, characterSpacing);
      }
    }

    if (scanning) {
      continue;
    }

    if (guideDots && i + 1 < numWords) {
      const char* nextWord = wordText(static_cast<uint16_t>(i + 1));
      int currentWidth = 0;
      if (!drawnWithCss || !measureCssWord(i, word, static_cast<uint8_t>(baseStyle) & 0x03, currentWidth)) {
        currentWidth = renderer.getTextAdvanceX(blockFontId, word, baseStyle, characterSpacing);
      }
      const int nextX = xposArr[i + 1] + x;
      const int gap = nextX - (wordX + currentWidth);
      // A one-pixel dot is enough on e-ink and costs no layout/cache space.
      // Require a real gap so punctuation/continued fragments are untouched.
      if (gap >= 2 && nextWord[0] != '\0') {
        const int dotX = wordX + currentWidth + gap / 2;
        const int dotY = wordY + ascender / 2;
        renderer.drawPixel(dotX, dotY, true);
      }
    }

    if (EpdFontFamily::hasTextDecoration(currentStyle)) {
      int lineStartX = wordX;
      int lineWidth = 0;
      if (!drawnWithCss || !measureCssWord(i, word, static_cast<uint8_t>(baseStyle) & 0x03, lineWidth)) {
        lineWidth = renderer.getTextWidth(blockFontId, word, currentStyle, baseDir, characterSpacing);
      }

      if ((currentStyle & (EpdFontFamily::SUP | EpdFontFamily::SUB)) != 0) {
        lineWidth = (lineWidth + 1) / 2;
      }

      // Do not decorate the synthetic em-space used for paragraph indentation.
      if (wordTextLen(i) >= 3 && static_cast<uint8_t>(word[0]) == 0xE2 && static_cast<uint8_t>(word[1]) == 0x80 &&
          static_cast<uint8_t>(word[2]) == 0x83) {
        const char* visibleText = word + 3;
        lineStartX += renderer.getTextAdvanceX(blockFontId, "\xe2\x80\x83", currentStyle, characterSpacing);
        lineWidth = renderer.getTextWidth(blockFontId, visibleText, currentStyle, baseDir, characterSpacing);
        if ((currentStyle & (EpdFontFamily::SUP | EpdFontFamily::SUB)) != 0) {
          lineWidth = (lineWidth + 1) / 2;
        }
      }

      for (auto& line : decorationLines) {
        if ((currentStyle & line.style) == 0) {
          flushDecoration(line);
          continue;
        }

        const int lineY = wordY + line.yOffset;
        if (line.active() && line.yPos != lineY) {
          flushDecoration(line);
        }
        if (!line.active()) {
          line.startX = lineStartX;
          line.yPos = lineY;
        }
        line.endX = lineStartX + lineWidth;
      }
    } else {
      flushDecorations();
    }
  }
  flushDecorations();
}

bool TextBlock::serialize(HalFile& file) const {
  if (!isValid) {
    LOG_ERR("TXB", "Serialization failed: invalid block");
    return false;
  }

  // Word data: scalars, then the arena verbatim -- its in-memory layout is
  // exactly the on-disk layout (see TextBlock.h), so one write covers all
  // per-word arrays and the text blob.
  serialization::writePod(file, numWords);
  serialization::writePod(file, static_cast<uint8_t>(focusPresent ? 1 : 0));
  serialization::writePod(file, textBytes);
  serialization::writePod(file, cssRunCount_);
  if (numWords > 0) {
    const size_t size = arenaSize(numWords, focusPresent, textBytes, cssRunCount_);
    if (file.write(arena.get(), size) != size) {
      LOG_ERR("TXB", "Serialization failed: arena write (%u bytes)", static_cast<uint32_t>(size));
      return false;
    }
  }

  // Style (alignment + margins/padding/indent)
  serialization::writePod(file, blockStyle.alignment);
  serialization::writePod(file, blockStyle.textAlignDefined);
  serialization::writePod(file, blockStyle.marginTop);
  serialization::writePod(file, blockStyle.marginBottom);
  serialization::writePod(file, blockStyle.marginLeft);
  serialization::writePod(file, blockStyle.marginRight);
  serialization::writePod(file, blockStyle.paddingTop);
  serialization::writePod(file, blockStyle.paddingBottom);
  serialization::writePod(file, blockStyle.paddingLeft);
  serialization::writePod(file, blockStyle.paddingRight);
  serialization::writePod(file, blockStyle.textIndent);
  serialization::writePod(file, blockStyle.textIndentDefined);
  serialization::writePod(file, blockStyle.isRtl);
  serialization::writePod(file, blockStyle.directionDefined);
  serialization::writePod(file, blockStyle.fontPointSize);
  serialization::writePod(file, blockStyle.lineHeightPx);
  serialization::writePod(file, blockStyle.lineTopOverhangPx);
  serialization::writePod(file, characterSpacing);

  return true;
}

std::unique_ptr<TextBlock> TextBlock::deserialize(HalFile& file) {
  uint16_t wc = 0;
  uint8_t hasFocus = 0;
  uint8_t cssRunCount = 0;
  uint16_t textBytes = 0;
  if (!serialization::readPod(file, wc) || !serialization::readPod(file, hasFocus) ||
      !serialization::readPod(file, textBytes) || !serialization::readPod(file, cssRunCount)) {
    LOG_ERR("TXB", "Deserialization failed: truncated text header");
    return nullptr;
  }

  // Sanity checks: cap the arena allocation and reject impossible geometry
  // (every word carries at least its NUL terminator).
  if (wc > 10000) {
    LOG_ERR("TXB", "Deserialization failed: word count %u exceeds maximum", wc);
    return nullptr;
  }
  if (cssRunCount > epub_publisher_font_catalog::kPublisherCssRunsPerBlock) {
    LOG_ERR("TXB", "Deserialization failed: CSS run count %u exceeds limit", cssRunCount);
    return nullptr;
  }
  if (cssRunCount > 0 && wc == 0) {
    LOG_ERR("TXB", "Deserialization failed: CSS runs on an empty line");
    return nullptr;
  }
  if ((wc == 0 && textBytes != 0) || (wc > 0 && textBytes < wc)) {
    LOG_ERR("TXB", "Deserialization failed: bad text size %u for %u words", textBytes, wc);
    return nullptr;
  }

  std::unique_ptr<TextBlock> block(new (std::nothrow) TextBlock());
  if (!block) {
    LOG_ERR("TXB", "OOM: TextBlock");
    return nullptr;
  }
  block->numWords = wc;
  block->textBytes = textBytes;
  block->focusPresent = hasFocus != 0;
  block->cssRunCount_ = cssRunCount;

  if (wc > 0) {
    const size_t size = arenaSize(wc, block->focusPresent, textBytes, cssRunCount);
    block->arena = makeUniqueNoThrow<uint8_t[]>(size);
    if (!block->arena) {
      LOG_ERR("TXB", "OOM: arena %u bytes", static_cast<uint32_t>(size));
      return nullptr;
    }
    if (file.read(block->arena.get(), size) != size) {
      LOG_ERR("TXB", "Deserialization failed: arena read (%u bytes)", static_cast<uint32_t>(size));
      return nullptr;
    }
    block->bindArenaPointers();

    // Validate offsets before anything dereferences wordText(): offset 0 first,
    // strictly increasing, in bounds, and every word NUL-terminated (word i ends
    // at the byte before offset i+1; the last word at the last text byte).
    const uint16_t* textOff = block->textOffArr;
    const char* text = block->textArr;
    if (textOff[0] != 0 || text[textBytes - 1] != '\0') {
      LOG_ERR("TXB", "Deserialization failed: corrupt text layout");
      return nullptr;
    }
    for (uint16_t i = 1; i < wc; i++) {
      if (textOff[i] <= textOff[i - 1] || textOff[i] >= textBytes || text[textOff[i] - 1] != '\0') {
        LOG_ERR("TXB", "Deserialization failed: corrupt word offset %u", i);
        return nullptr;
      }
    }
    for (uint8_t i = 0; i < cssRunCount; ++i) {
      const auto& span = block->cssRunsArr[i];
      const uint32_t endWord = static_cast<uint32_t>(span.firstWord) + span.wordCount;
      if (span.familyId == 0 || span.wordCount == 0 || endWord > wc || span.cssWeight < 1 || span.cssWeight > 1000 ||
          span.cssStyle > 2) {
        LOG_ERR("TXB", "Deserialization failed: invalid CSS run %u", i);
        return nullptr;
      }
    }
  }

  // Style (alignment + margins/padding/indent)
  BlockStyle& blockStyle = block->blockStyle;
  const bool styleRead = serialization::readPod(file, blockStyle.alignment) &&
                         serialization::readPod(file, blockStyle.textAlignDefined) &&
                         serialization::readPod(file, blockStyle.marginTop) &&
                         serialization::readPod(file, blockStyle.marginBottom) &&
                         serialization::readPod(file, blockStyle.marginLeft) &&
                         serialization::readPod(file, blockStyle.marginRight) &&
                         serialization::readPod(file, blockStyle.paddingTop) &&
                         serialization::readPod(file, blockStyle.paddingBottom) &&
                         serialization::readPod(file, blockStyle.paddingLeft) &&
                         serialization::readPod(file, blockStyle.paddingRight) &&
                         serialization::readPod(file, blockStyle.textIndent) &&
                         serialization::readPod(file, blockStyle.textIndentDefined) &&
                         serialization::readPod(file, blockStyle.isRtl) &&
                         serialization::readPod(file, blockStyle.directionDefined) &&
                         serialization::readPod(file, blockStyle.fontPointSize) &&
                         serialization::readPod(file, blockStyle.lineHeightPx) &&
                         serialization::readPod(file, blockStyle.lineTopOverhangPx) &&
                         serialization::readPod(file, block->characterSpacing);
  if (!styleRead || block->characterSpacing < -5 || block->characterSpacing > 5) {
    LOG_ERR("TXB", "Deserialization failed: truncated block style or invalid character spacing");
    return nullptr;
  }

  return block;
}

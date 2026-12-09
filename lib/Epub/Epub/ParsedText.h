#pragma once

#include <EpdFontFamily.h>

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "blocks/BlockStyle.h"
#include "blocks/TextBlock.h"
#include "util/EpubPublisherFontRenderCache.h"

class GfxRenderer;

class ParsedText {
  // CJK and CSS-heavy paragraphs can produce thousands of tokens. A deque
  // avoids moving one large contiguous std::string array when the fragmented
  // X3 heap cannot satisfy the next vector growth request. The compact
  // parallel style/flag arrays remain vectors and are still bulk-reserved.
  std::deque<std::string> words;
  std::vector<EpdFontFamily::Style> wordStyles;
  std::vector<bool> wordContinues;      // true = word attaches to previous with no break
  std::vector<bool> wordNoSpaceBefore;  // true = may break before token, but no synthetic space when joined
  std::vector<bool> wordIsFocusSuffix;  // true = token is the regular tail of a focus bold-prefix split
  // Allocated only when the caller supplies a publisher FamilyId. Keeps exact
  // CSS weight/style/size alongside tokens until each line is finalized.
  std::vector<epub_publisher_font_catalog::CssRunSpan> wordCssRuns;
  std::vector<uint16_t> wordPaddingBefore;  // transient inline padding before the token, not serialized
  BlockStyle blockStyle;
  uint8_t wordSpacing;
  int8_t characterSpacing;
  bool extraParagraphSpacing;
  bool hyphenationEnabled;
  bool focusReadingEnabled;
  bool isNaturalAlign;
  bool hasRtlWord;
  std::vector<std::string> reorderedWordsScratch;
  std::vector<EpdFontFamily::Style> reorderedStylesScratch;
  std::vector<uint16_t> reorderedWidthsScratch;
  std::vector<uint16_t> reorderedPaddingScratch;
  std::vector<bool> reorderedContinuesScratch;
  std::vector<bool> reorderedNoSpaceBeforeScratch;
  std::vector<bool> reorderedFocusSuffixScratch;
  std::vector<epub_publisher_font_catalog::CssRunSpan> reorderedCssRunsScratch;
  std::vector<uint16_t> visualOrderScratch;

  int resolveFirstLineIndent(bool isFirstLine, const GfxRenderer& renderer, int fontId) const;
  std::vector<size_t> computeLineBreaks(const GfxRenderer& renderer, int fontId, int pageWidth,
                                        std::vector<uint16_t>& wordWidths, std::vector<bool>& continuesVec,
                                        std::vector<bool>& noSpaceBeforeVec);
  std::vector<size_t> computeHyphenatedLineBreaks(const GfxRenderer& renderer, int fontId, int pageWidth,
                                                  std::vector<uint16_t>& wordWidths, std::vector<bool>& continuesVec,
                                                  std::vector<bool>& noSpaceBeforeVec);
  bool hyphenateWordAtIndex(size_t wordIndex, int availableWidth, const GfxRenderer& renderer, int fontId,
                            std::vector<uint16_t>& wordWidths, bool allowFallbackBreaks);
  void extractLine(size_t breakIndex, int pageWidth, const std::vector<uint16_t>& wordWidths,
                   const std::vector<bool>& continuesVec, const std::vector<bool>& noSpaceBeforeVec,
                   const std::vector<size_t>& lineBreakIndices,
                   const std::function<void(std::unique_ptr<TextBlock>)>& processLine, const GfxRenderer& renderer,
                   int fontId, int nominalLineHeight);
  std::vector<uint16_t> calculateWordWidths(const GfxRenderer& renderer, int fontId,
                                            const epub_publisher_font_catalog::CssRunTextContext* cssContext = nullptr);

 public:
  explicit ParsedText(const bool extraParagraphSpacing, const bool hyphenationEnabled = false,
                      const bool focusReadingEnabled = false, const BlockStyle& blockStyle = BlockStyle(),
                      const uint8_t wordSpacing = 4, const int8_t characterSpacing = 0)
      : blockStyle(blockStyle),
        wordSpacing(wordSpacing <= 8 ? wordSpacing : 4),
        characterSpacing(characterSpacing < -5 ? -5 : (characterSpacing > 5 ? 5 : characterSpacing)),
        extraParagraphSpacing(extraParagraphSpacing),
        hyphenationEnabled(hyphenationEnabled),
        focusReadingEnabled(focusReadingEnabled),
        isNaturalAlign(false),
        hasRtlWord(false) {}
  ~ParsedText() = default;

  void addWord(std::string word, EpdFontFamily::Style fontStyle, bool underline = false, bool attachToPrevious = false,
               uint16_t paddingBefore = 0, const epub_publisher_font_catalog::CssRunSpan& cssRun = {});
  void setBlockStyle(const BlockStyle& blockStyle) { this->blockStyle = blockStyle; }
  BlockStyle& getBlockStyle() { return blockStyle; }
  size_t size() const { return words.size(); }
  bool isEmpty() const { return words.empty(); }
  void layoutAndExtractLines(const GfxRenderer& renderer, int fontId, uint16_t viewportWidth,
                             const std::function<void(std::unique_ptr<TextBlock>)>& processLine,
                             int nominalLineHeight = 0,
                             bool includeLastLine = true,
                             const epub_publisher_font_catalog::CssRunTextContext* cssContext = nullptr);
};

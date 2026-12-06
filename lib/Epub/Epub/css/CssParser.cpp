#include "CssParser.h"

#include <Arduino.h>
#include <Logging.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstring>
#include <string_view>

#include "../../../../src/util/EpubDiagnostics.h"

namespace {

// Stack-allocated string buffer to avoid heap reallocations during parsing
// Provides string-like interface with fixed capacity
struct StackBuffer {
  static constexpr size_t CAPACITY = 1024;
  char data[CAPACITY];
  size_t len = 0;

  void push_back(char c) {
    if (len < CAPACITY - 1) {
      data[len++] = c;
    }
  }

  void clear() { len = 0; }
  bool empty() const { return len == 0; }
  size_t size() const { return len; }

  // Get string view of current content (zero-copy)
  std::string_view view() const { return std::string_view(data, len); }
  operator std::string_view() const noexcept { return view(); }
};

// Buffer size for reading CSS files
constexpr size_t READ_BUFFER_SIZE = 512;

// Maximum number of CSS rules to store in the selector map
// Prevents unbounded memory growth from pathological CSS files
constexpr size_t MAX_RULES = 1500;

// Minimum free heap required to apply CSS during rendering
// If below this threshold, we skip CSS to avoid display artifacts.
constexpr size_t MIN_FREE_HEAP_FOR_CSS = 48 * 1024;

// Maximum length for a single selector string
// Prevents parsing of extremely long or malformed selectors
constexpr size_t MAX_SELECTOR_LENGTH = 256;

// Check if character is CSS whitespace
constexpr bool isCssWhitespace(const char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }

constexpr std::string_view trimCssWhitespace(std::string_view s) {
  while (!s.empty() && isCssWhitespace(s.front())) s.remove_prefix(1);
  while (!s.empty() && isCssWhitespace(s.back())) s.remove_suffix(1);
  return s;
}

constexpr char asciiToLower(const char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

// Case-insensitive equality on ASCII. lowercaseKeyword MUST already be
// lowercase; CSS keywords are ASCII by spec so byte-wise tolower is safe.
constexpr bool iequalsAscii(std::string_view value, std::string_view lowercaseKeyword) {
  return std::equal(value.begin(), value.end(), lowercaseKeyword.begin(), lowercaseKeyword.end(),
                    [](char a, char b) { return asciiToLower(a) == b; });
}

// Walk s and invoke fn(token) for each non-empty run between delimiters.
// Tokens are boundary-trimmed and yielded as string_views into s; no
// allocation. Runs of consecutive delimiters coalesce — no empty tokens are
// emitted. `isDelimiter` is invoked once per character.
template <typename Pred, typename F>
void forEachDelimitedToken(std::string_view s, Pred isDelimiter, F&& fn) {
  size_t start = 0;
  for (size_t i = 0; i <= s.size(); ++i) {
    if (i == s.size() || isDelimiter(s[i])) {
      const std::string_view trimmed = trimCssWhitespace(s.substr(start, i - start));
      if (!trimmed.empty()) {
        fn(trimmed);
      }
      start = i + 1;
    }
  }
}

// FNV-1a per Fowler/Noll/Vo, sized to match size_t on the target. The firmware
// runs on a 32-bit core where size_t is 32 bits, so naively using the 64-bit
// constants would silently truncate FNV_PRIME to a non-prime and wreck hash
// distribution. The selection below picks the canonical 32- or 64-bit
// constants at compile time so the same source works in a 64-bit host
// simulator. `fnv1aMix` is the per-byte mix step; callers apply any
// byte-level transform (e.g. asciiToLower) first.
static_assert(sizeof(size_t) == 4 || sizeof(size_t) == 8, "FNV constants are only defined for 32- or 64-bit size_t");
constexpr size_t FNV_OFFSET_BASIS =
    sizeof(size_t) == 8 ? static_cast<size_t>(14695981039346656037ULL) : static_cast<size_t>(2166136261U);
constexpr size_t FNV_PRIME =
    sizeof(size_t) == 8 ? static_cast<size_t>(1099511628211ULL) : static_cast<size_t>(16777619U);

constexpr size_t fnv1aMix(size_t hash, unsigned char byte) { return (hash ^ byte) * FNV_PRIME; }

// Parse the entirety of s as a number into `out`. Accepts an optional leading
// '+' (which std::from_chars rejects by spec) so callers can pass CSS-style
// signed numbers without manual trimming. Returns false on empty input, a
// non-numeric suffix, or any from_chars error.
template <typename T>
bool tryParseNumber(std::string_view s, T& out) {
  const char* begin = s.data();
  const char* end = s.data() + s.size();
  if (begin < end && *begin == '+') ++begin;
  const auto r = std::from_chars(begin, end, out);
  return r.ec == std::errc{} && r.ptr == end;
}

// Collect up to 4 whitespace-separated tokens for a CSS edge-value shorthand
// (margin, padding, and the border-* family). Returns the number of tokens
// written; extras are silently dropped. Callers apply the 1/2/3/4-value
// fallback rule using the returned count.
size_t collectEdgeValueTokens(std::string_view s, std::string_view (&out)[4]) {
  size_t count = 0;
  forEachDelimitedToken(s, isCssWhitespace, [&](std::string_view tok) {
    if (count < 4) out[count++] = tok;
  });
  return count;
}

bool stripTrailingImportant(const std::string_view input, std::string_view& stripped) {
  constexpr std::string_view IMPORTANT = "important";
  std::string_view value = trimCssWhitespace(input);
  stripped = value;

  if (value.size() < IMPORTANT.size()) return false;

  const size_t keywordPos = value.size() - IMPORTANT.size();
  if (!iequalsAscii(value.substr(keywordPos), IMPORTANT)) return false;

  std::string_view prefix = trimCssWhitespace(value.substr(0, keywordPos));
  if (prefix.empty() || prefix.back() != '!') return false;

  prefix.remove_suffix(1);
  prefix = trimCssWhitespace(prefix);
  if (prefix.empty() || prefix.find('!') != std::string_view::npos) return false;

  stripped = prefix;
  return true;
}

}  // anonymous namespace

// Transparent case-insensitive hash/equal. Bodies live here (rather than
// inline in the header) so they can share the anonymous-namespace asciiToLower
// with the other ASCII helpers in this translation unit.

size_t CssParser::SvHash::operator()(std::string_view sv) const noexcept {
  size_t h = FNV_OFFSET_BASIS;
  for (char c : sv) h = fnv1aMix(h, asciiToLower(c));
  return h;
}

size_t CssParser::SvHash::operator()(const std::string& s) const noexcept { return operator()(std::string_view(s)); }

size_t CssParser::SvHash::operator()(CompositeKey k) const noexcept {
  // Hash the case-folded concatenation of every piece without materializing
  // it — the running hash continues across pieces as if they were one buffer.
  size_t h = FNV_OFFSET_BASIS;
  for (std::string_view piece : k.pieces) {
    for (char c : piece) h = fnv1aMix(h, asciiToLower(c));
  }
  return h;
}

bool CssParser::SvEqual::operator()(std::string_view a, std::string_view b) const noexcept {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i) {
    if (asciiToLower(a[i]) != asciiToLower(b[i])) return false;
  }
  return true;
}

bool CssParser::SvEqual::operator()(const std::string& a, std::string_view b) const noexcept {
  return operator()(std::string_view(a), b);
}

bool CssParser::SvEqual::operator()(std::string_view a, const std::string& b) const noexcept {
  return operator()(a, std::string_view(b));
}

bool CssParser::SvEqual::operator()(const std::string& a, const std::string& b) const noexcept {
  return operator()(std::string_view(a), std::string_view(b));
}

bool CssParser::SvEqual::operator()(CompositeKey k, std::string_view sv) const noexcept {
  size_t total = 0;
  for (std::string_view piece : k.pieces) total += piece.size();
  if (total != sv.size()) return false;
  size_t i = 0;
  for (std::string_view piece : k.pieces) {
    for (char c : piece) {
      if (asciiToLower(c) != asciiToLower(sv[i++])) return false;
    }
  }
  return true;
}

bool CssParser::SvEqual::operator()(std::string_view sv, CompositeKey k) const noexcept { return operator()(k, sv); }

bool CssParser::parseSelectorMetadata(const std::string_view selector, SelectorMetadata& metadata) {
  metadata = {};
  if (selector.empty() || selector.size() > MAX_SELECTOR_LENGTH) return false;

  const auto isNameChar = [](const char c) {
    return !isCssWhitespace(c) && c != '.' && c != '#' && c != '+' && c != '>' && c != '[' && c != ']' &&
           c != ':' && c != '~' && c != '*' && c != '(' && c != ')' && c != '=' && c != ';' && c != '\\';
  };
  const auto spansEqual = [&selector](const SelectorPart a, const SelectorPart b) {
    if (a.length != b.length) return false;
    for (size_t i = 0; i < a.length; ++i) {
      if (asciiToLower(selector[a.offset + i]) != asciiToLower(selector[b.offset + i])) return false;
    }
    return true;
  };

  size_t pos = 0;
  if (selector[0] != '.' && selector[0] != '#') {
    const size_t start = pos;
    while (pos < selector.size() && selector[pos] != '.' && selector[pos] != '#') {
      if (!isNameChar(selector[pos])) return false;
      ++pos;
    }
    if (pos == start) return false;
    metadata.tag = SelectorPart{static_cast<uint16_t>(start), static_cast<uint16_t>(pos - start)};
    metadata.hasTag = 1;
  }

  while (pos < selector.size()) {
    const char marker = selector[pos++];
    if (marker != '.' && marker != '#') return false;

    const size_t start = pos;
    while (pos < selector.size() && selector[pos] != '.' && selector[pos] != '#') {
      if (!isNameChar(selector[pos])) return false;
      ++pos;
    }
    if (pos == start) return false;

    const SelectorPart part{static_cast<uint16_t>(start), static_cast<uint16_t>(pos - start)};
    if (marker == '#') {
      if (metadata.hasId) return false;
      metadata.id = part;
      metadata.hasId = 1;
      continue;
    }

    if (metadata.classCount >= MAX_COMPOUND_CLASSES) return false;
    for (uint8_t i = 0; i < metadata.classCount; ++i) {
      if (spansEqual(metadata.classes[i], part)) return false;
    }
    metadata.classes[metadata.classCount++] = part;
  }

  if (!metadata.hasTag && !metadata.hasId && metadata.classCount == 0) return false;

  if (metadata.classCount > 0) {
    metadata.anchorClass = 0;
    for (uint8_t i = 1; i < metadata.classCount; ++i) {
      const SelectorPart current = metadata.classes[i];
      const SelectorPart anchor = metadata.classes[metadata.anchorClass];
      const size_t compareLength = std::min<size_t>(current.length, anchor.length);
      bool currentComesFirst = false;
      bool differs = false;
      for (size_t j = 0; j < compareLength; ++j) {
        const char currentChar = asciiToLower(selector[current.offset + j]);
        const char anchorChar = asciiToLower(selector[anchor.offset + j]);
        if (currentChar != anchorChar) {
          currentComesFirst = currentChar < anchorChar;
          differs = true;
          break;
        }
      }
      if ((!differs && current.length < anchor.length) || currentComesFirst) {
        metadata.anchorClass = i;
      }
    }
  }

  return true;
}

bool CssParser::parseBoundedSelectorMetadata(const std::string_view selector,
                                             BoundedSelectorMetadata& metadata) {
  metadata = {};
  if (selector.empty() || selector.size() > MAX_SELECTOR_LENGTH) return false;

  const auto adjustOffsets = [](SelectorMetadata& part, const size_t offset) {
    auto adjust = [offset](SelectorPart& span) {
      if (span.length != 0) span.offset = static_cast<uint16_t>(span.offset + offset);
    };
    adjust(part.tag);
    adjust(part.id);
    for (uint8_t i = 0; i < part.classCount; ++i) adjust(part.classes[i]);
  };

  size_t pos = 0;
  while (true) {
    while (pos < selector.size() && isCssWhitespace(selector[pos])) ++pos;
    const size_t partStart = pos;
    while (pos < selector.size() && !isCssWhitespace(selector[pos]) && selector[pos] != '>' && selector[pos] != '+') {
      ++pos;
    }
    if (partStart == pos || metadata.partCount >= metadata.parts.size()) return false;

    SelectorMetadata part;
    if (!parseSelectorMetadata(selector.substr(partStart, pos - partStart), part)) return false;
    adjustOffsets(part, partStart);
    metadata.parts[metadata.partCount++] = part;

    while (pos < selector.size() && isCssWhitespace(selector[pos])) ++pos;
    if (pos == selector.size()) break;
    const char combinator = selector[pos];
    if (combinator != '>' && combinator != '+') return false;
    if (metadata.partCount > metadata.combinators.size()) return false;
    metadata.combinators[metadata.partCount - 1] = combinator;
    ++pos;
  }

  // The only three-part relationship used by the reference EPUB is
  // ancestor > previous-sibling + current. Rejecting other chains keeps
  // matching shallow and predictable.
  if (metadata.partCount < 2) return false;
  if (metadata.partCount == 3 &&
      (metadata.combinators[0] != '>' || metadata.combinators[1] != '+')) {
    return false;
  }
  return true;
}

bool CssParser::storeSelectorRule(const std::string_view selector, const CssStyle& style,
                                  const uint32_t sourceOrder) {
  if (selector.find_first_of(">+") != std::string_view::npos) {
    BoundedSelectorMetadata metadata;
    if (!parseBoundedSelectorMetadata(selector, metadata)) return false;
    if (ruleCount() >= MAX_RULES) return false;
    boundedRules_.push_back(BoundedRule{style, sourceOrder, std::string(selector), metadata});
    return true;
  }

  SelectorMetadata metadata;
  if (!parseSelectorMetadata(selector, metadata)) return false;
  if (ruleCount() >= MAX_RULES) return false;

  if (!metadata.isCompound()) {
    rulesBySelector_.emplace(std::string(selector), StoredRule{style, sourceOrder});
    return true;
  }

  const SelectorPart anchorPart = metadata.classes[metadata.anchorClass];
  const std::string_view anchor = selector.substr(anchorPart.offset, anchorPart.length);
  if (compoundRulesByAnchor_.count(anchor) >= MAX_COMPOUND_CANDIDATES_PER_ANCHOR) {
    LOG_DBG("CSS", "Compound selector bucket full for class, skipping");
    return false;
  }

  CompoundRule rule{style, sourceOrder, std::string(selector), metadata};
  compoundRulesByAnchor_.emplace(std::string(anchor), std::move(rule));
  return true;
}

// Property value interpreters

CssTextAlign CssParser::interpretAlignment(std::string_view val) {
  val = trimCssWhitespace(val);

  if (iequalsAscii(val, "left") || iequalsAscii(val, "start")) return CssTextAlign::Left;
  if (iequalsAscii(val, "right") || iequalsAscii(val, "end")) return CssTextAlign::Right;
  if (iequalsAscii(val, "center")) return CssTextAlign::Center;
  if (iequalsAscii(val, "justify")) return CssTextAlign::Justify;

  return CssTextAlign::Left;
}

CssFontStyle CssParser::interpretFontStyle(std::string_view val) {
  val = trimCssWhitespace(val);

  if (iequalsAscii(val, "italic")) return CssFontStyle::Italic;
  if (iequalsAscii(val, "oblique")) return CssFontStyle::Oblique;
  return CssFontStyle::Normal;
}

CssFontWeight CssParser::interpretFontWeight(std::string_view val) {
  val = trimCssWhitespace(val);

  // Relative values cannot be resolved without retaining inherited weight;
  // preserve the existing conservative behavior for this limited CSS parser.
  if (iequalsAscii(val, "bold") || iequalsAscii(val, "bolder")) return CssFontWeight::Bold;
  if (iequalsAscii(val, "normal") || iequalsAscii(val, "lighter")) return CssFontWeight::Normal;

  // Preserve integer CSS weights for publisher-font face matching. The
  // bitmap renderer maps 700+ to bold through isCssBoldWeight().
  long numericWeight = 0;
  if (tryParseNumber(val, numericWeight)) {
    if (numericWeight >= 1 && numericWeight <= 1000)
      return static_cast<CssFontWeight>(numericWeight);
  }
  return CssFontWeight::Normal;
}

CssTextDecoration CssParser::interpretDecoration(std::string_view val) {
  // text-decoration can have multiple space-separated values. Compare whole tokens
  // so malformed values like "notunderline" do not accidentally enable a line.
  CssTextDecoration result = CssTextDecoration::None;
  bool explicitNone = false;
  forEachDelimitedToken(val, isCssWhitespace, [&](const std::string_view token) {
    if (iequalsAscii(token, "none")) {
      explicitNone = true;
    } else if (iequalsAscii(token, "underline")) {
      result = result | CssTextDecoration::Underline;
    } else if (iequalsAscii(token, "line-through")) {
      result = result | CssTextDecoration::LineThrough;
    }
  });
  return explicitNone ? CssTextDecoration::None : result;
}

CssLength CssParser::interpretLength(std::string_view val) {
  CssLength result;
  tryInterpretLength(val, result);
  return result;
}

CssLength CssParser::interpretLineHeight(std::string_view val) {
  val = trimCssWhitespace(val);
  CssLength result;
  if (val.empty() || iequalsAscii(val, "normal")) return result;
  if (!tryInterpretLength(val, result) || result.value <= 0.0f) return CssLength{};
  return result;
}

bool CssParser::tryInterpretLength(std::string_view val, CssLength& out) {
  val = trimCssWhitespace(val);
  if (val.empty()) {
    out = CssLength{};
    return false;
  }

  size_t unitStart = val.size();
  for (size_t i = 0; i < val.size(); ++i) {
    const char c = val[i];
    if (!std::isdigit(c) && c != '.' && c != '-' && c != '+') {
      unitStart = i;
      break;
    }
  }

  float numericValue;
  if (!tryParseNumber(val.substr(0, unitStart), numericValue)) {
    out = CssLength{};
    return false;  // No number parsed (e.g. auto, inherit, initial)
  }

  const std::string_view unitPart = val.substr(unitStart);
  auto unit = CssUnit::Unitless;
  if (unitPart.empty()) {
    unit = CssUnit::Unitless;
  } else if (iequalsAscii(unitPart, "px")) {
    unit = CssUnit::Pixels;
  } else if (iequalsAscii(unitPart, "em")) {
    unit = CssUnit::Em;
  } else if (iequalsAscii(unitPart, "rem")) {
    unit = CssUnit::Rem;
  } else if (iequalsAscii(unitPart, "pt")) {
    unit = CssUnit::Points;
  } else if (unitPart == "%") {
    unit = CssUnit::Percent;
  } else {
    out = CssLength{};
    return false;
  }

  out = CssLength{numericValue, unit};
  return true;
}

// Declaration parsing

void CssParser::parseDeclarationIntoStyle(std::string_view decl, CssStyle& style) {
  const size_t colonPos = decl.find(':');
  if (colonPos == std::string_view::npos || colonPos == 0) return;

  const std::string_view name = trimCssWhitespace(decl.substr(0, colonPos));
  const std::string_view rawValue = trimCssWhitespace(decl.substr(colonPos + 1));

  if (name.empty() || rawValue.empty()) return;

  std::string_view value;
  const bool important = stripTrailingImportant(rawValue, value);
  // No supported property accepts '!'. If the suffix was malformed, reject the
  // declaration rather than accidentally treating a priority typo as a value.
  if (!important && rawValue.find('!') != std::string_view::npos) return;
  if (value.empty()) return;

  CssStyle parsed;
  const auto markImportant = [&](const uint8_t property) { parsed.setImportant(property, important); };

  if (iequalsAscii(name, "text-align")) {
    parsed.textAlign = interpretAlignment(value);
    parsed.defined.textAlign = 1;
    markImportant(CssPropertyIndex::TextAlign);
  } else if (iequalsAscii(name, "font-style")) {
    parsed.fontStyle = interpretFontStyle(value);
    parsed.defined.fontStyle = 1;
    markImportant(CssPropertyIndex::FontStyle);
  } else if (iequalsAscii(name, "font-weight")) {
    parsed.fontWeight = interpretFontWeight(value);
    parsed.defined.fontWeight = 1;
    markImportant(CssPropertyIndex::FontWeight);
  } else if (iequalsAscii(name, "font-variant")) {
    if (iequalsAscii(value, "small-caps")) {
      parsed.fontVariant = CssFontVariant::SmallCaps;
      parsed.defined.fontVariant = 1;
      markImportant(CssPropertyIndex::FontVariant);
    } else if (iequalsAscii(value, "normal")) {
      parsed.fontVariant = CssFontVariant::Normal;
      parsed.defined.fontVariant = 1;
      markImportant(CssPropertyIndex::FontVariant);
    }
  } else if (iequalsAscii(name, "text-decoration") || iequalsAscii(name, "text-decoration-line")) {
    parsed.textDecoration = interpretDecoration(value);
    parsed.defined.textDecoration = 1;
    markImportant(CssPropertyIndex::TextDecoration);
  } else if (iequalsAscii(name, "text-indent")) {
    parsed.textIndent = interpretLength(value);
    parsed.defined.textIndent = 1;
    markImportant(CssPropertyIndex::TextIndent);
  } else if (iequalsAscii(name, "margin-top")) {
    parsed.marginTop = interpretLength(value);
    parsed.defined.marginTop = 1;
    markImportant(CssPropertyIndex::MarginTop);
  } else if (iequalsAscii(name, "margin-bottom")) {
    parsed.marginBottom = interpretLength(value);
    parsed.defined.marginBottom = 1;
    markImportant(CssPropertyIndex::MarginBottom);
  } else if (iequalsAscii(name, "margin-left")) {
    parsed.marginLeft = interpretLength(value);
    parsed.defined.marginLeft = 1;
    markImportant(CssPropertyIndex::MarginLeft);
  } else if (iequalsAscii(name, "margin-right")) {
    parsed.marginRight = interpretLength(value);
    parsed.defined.marginRight = 1;
    markImportant(CssPropertyIndex::MarginRight);
  } else if (iequalsAscii(name, "margin")) {
    std::string_view margins[4];
    const size_t count = collectEdgeValueTokens(value, margins);
    if (count > 0) {
      parsed.marginTop = interpretLength(margins[0]);
      parsed.marginRight = count >= 2 ? interpretLength(margins[1]) : parsed.marginTop;
      parsed.marginBottom = count >= 3 ? interpretLength(margins[2]) : parsed.marginTop;
      parsed.marginLeft = count >= 4 ? interpretLength(margins[3]) : parsed.marginRight;
      parsed.defined.marginTop = parsed.defined.marginRight = parsed.defined.marginBottom = parsed.defined.marginLeft = 1;
      markImportant(CssPropertyIndex::MarginTop);
      markImportant(CssPropertyIndex::MarginRight);
      markImportant(CssPropertyIndex::MarginBottom);
      markImportant(CssPropertyIndex::MarginLeft);
    }
  } else if (iequalsAscii(name, "padding-top")) {
    parsed.paddingTop = interpretLength(value);
    parsed.defined.paddingTop = 1;
    markImportant(CssPropertyIndex::PaddingTop);
  } else if (iequalsAscii(name, "padding-bottom")) {
    parsed.paddingBottom = interpretLength(value);
    parsed.defined.paddingBottom = 1;
    markImportant(CssPropertyIndex::PaddingBottom);
  } else if (iequalsAscii(name, "padding-left")) {
    parsed.paddingLeft = interpretLength(value);
    parsed.defined.paddingLeft = 1;
    markImportant(CssPropertyIndex::PaddingLeft);
  } else if (iequalsAscii(name, "padding-right")) {
    parsed.paddingRight = interpretLength(value);
    parsed.defined.paddingRight = 1;
    markImportant(CssPropertyIndex::PaddingRight);
  } else if (iequalsAscii(name, "padding")) {
    std::string_view paddings[4];
    const size_t count = collectEdgeValueTokens(value, paddings);
    if (count > 0) {
      parsed.paddingTop = interpretLength(paddings[0]);
      parsed.paddingRight = count >= 2 ? interpretLength(paddings[1]) : parsed.paddingTop;
      parsed.paddingBottom = count >= 3 ? interpretLength(paddings[2]) : parsed.paddingTop;
      parsed.paddingLeft = count >= 4 ? interpretLength(paddings[3]) : parsed.paddingRight;
      parsed.defined.paddingTop = parsed.defined.paddingRight = parsed.defined.paddingBottom = parsed.defined.paddingLeft =
          1;
      markImportant(CssPropertyIndex::PaddingTop);
      markImportant(CssPropertyIndex::PaddingRight);
      markImportant(CssPropertyIndex::PaddingBottom);
      markImportant(CssPropertyIndex::PaddingLeft);
    }
  } else if (iequalsAscii(name, "height")) {
    CssLength len;
    if (tryInterpretLength(value, len)) {
      parsed.imageHeight = len;
      parsed.defined.imageHeight = 1;
      markImportant(CssPropertyIndex::ImageHeight);
    }
  } else if (iequalsAscii(name, "width")) {
    CssLength len;
    if (tryInterpretLength(value, len)) {
      parsed.imageWidth = len;
      parsed.defined.imageWidth = 1;
      markImportant(CssPropertyIndex::ImageWidth);
    }
  } else if (iequalsAscii(name, "font-size")) {
    CssLength len;
    if (tryInterpretLength(value, len) && len.value > 0.0f && len.unit != CssUnit::Unitless) {
      parsed.fontSize = len;
      parsed.defined.fontSize = 1;
      markImportant(CssPropertyIndex::FontSize);
    }
  } else if (iequalsAscii(name, "line-height")) {
    CssLength len = interpretLineHeight(value);
    if (len.value > 0.0f) {
      parsed.lineHeight = len;
      parsed.defined.lineHeight = 1;
      markImportant(CssPropertyIndex::LineHeight);
    }
  } else if (iequalsAscii(name, "display")) {
    parsed.display = iequalsAscii(value, "none") ? CssDisplay::None : CssDisplay::Block;
    parsed.defined.display = 1;
    markImportant(CssPropertyIndex::Display);
  } else if (iequalsAscii(name, "direction")) {
    if (iequalsAscii(value, "rtl")) {
      parsed.direction = CssTextDirection::Rtl;
      parsed.defined.direction = 1;
      markImportant(CssPropertyIndex::Direction);
    } else if (iequalsAscii(value, "ltr")) {
      parsed.direction = CssTextDirection::Ltr;
      parsed.defined.direction = 1;
      markImportant(CssPropertyIndex::Direction);
    }
  } else if (iequalsAscii(name, "vertical-align")) {
    if (iequalsAscii(value, "super")) {
      parsed.verticalAlign = CssVerticalAlign::Super;
      parsed.defined.verticalAlign = 1;
      markImportant(CssPropertyIndex::VerticalAlign);
    } else if (iequalsAscii(value, "sub")) {
      parsed.verticalAlign = CssVerticalAlign::Sub;
      parsed.defined.verticalAlign = 1;
      markImportant(CssPropertyIndex::VerticalAlign);
    }
  }

  style.applyOver(parsed);
}

CssStyle CssParser::parseDeclarations(std::string_view declBlock) {
  CssStyle style;

  size_t start = 0;
  for (size_t i = 0; i <= declBlock.size(); ++i) {
    if (i == declBlock.size() || declBlock[i] == ';') {
      if (i > start) {
        parseDeclarationIntoStyle(declBlock.substr(start, i - start), style);
      }
      start = i + 1;
    }
  }

  return style;
}

// Rule processing

void CssParser::processRuleBlockWithStyle(std::string_view selectorGroup, const CssStyle& style,
                                          const uint32_t sourceOrder) {
  // Skip rules that don't define any supported properties to save RAM.
  if (!style.defined.anySet()) {
    return;
  }

  // Check if we've reached the rule limit before processing
  if (ruleCount() >= MAX_RULES) {
    LOG_DBG("CSS", "Reached max rules limit (%zu), stopping CSS parsing", MAX_RULES);
    return;
  }

  // Walk comma-separated selectors in place — no vector allocation. The simple
  // path remains a direct hash lookup; only the small supported relationship
  // forms are retained in the bounded flat vector.
  bool limitReached = false;
  forEachDelimitedToken(
      selectorGroup, [](char c) { return c == ','; },
      [&](std::string_view sel) {
        if (limitReached) return;

        if (sel.size() > MAX_SELECTOR_LENGTH) {
          LOG_DBG("CSS", "Selector too long (%zu > %zu), skipping", sel.size(), MAX_SELECTOR_LENGTH);
          return;
        }

        // Skip if this would exceed the rule limit
        if (ruleCount() >= MAX_RULES) {
          LOG_DBG("CSS", "Reached max rules limit, stopping selector processing");
          limitReached = true;
          return;
        }

        // Retain repeated selector blocks separately. This preserves the source
        // order of each declaration block, including when different properties
        // of one selector were declared in different blocks.
        storeSelectorRule(sel, style, sourceOrder);
      });
}

// Main parsing entry point

bool CssParser::loadFromStream(HalFile& source) {
  EpubDiagnostics::Scope diagnostics("css_parse_start", "css_parse_end");
  if (!source) {
    LOG_ERR("CSS", "Cannot read from invalid file");
    return false;
  }

  size_t totalRead = 0;

  // Use stack-allocated buffers for parsing to avoid heap reallocations
  StackBuffer selector;
  StackBuffer declBuffer;

  bool inComment = false;
  bool maybeSlash = false;
  bool prevStar = false;

  bool inAtRule = false;
  int atDepth = 0;

  int bodyDepth = 0;
  bool skippingRule = false;
  CssStyle currentStyle;

  auto handleChar = [&](const char c) {
    if (inAtRule) {
      if (c == '{') {
        ++atDepth;
      } else if (c == '}') {
        if (atDepth > 0) --atDepth;
        if (atDepth == 0) inAtRule = false;
      } else if (c == ';' && atDepth == 0) {
        inAtRule = false;
      }
      return;
    }

    if (bodyDepth == 0) {
      if (selector.empty() && isCssWhitespace(c)) {
        return;
      }
      if (c == '@' && selector.empty()) {
        inAtRule = true;
        atDepth = 0;
        return;
      }
      if (c == '{') {
        bodyDepth = 1;
        currentStyle = CssStyle{};
        declBuffer.clear();
        if (selector.size() > MAX_SELECTOR_LENGTH * 4) {
          skippingRule = true;
        }
        return;
      }
      selector.push_back(c);
      return;
    }

    // bodyDepth > 0
    if (c == '{') {
      ++bodyDepth;
      return;
    }
    if (c == '}') {
      --bodyDepth;
      if (bodyDepth == 0) {
        if (!skippingRule && !declBuffer.empty()) {
          parseDeclarationIntoStyle(declBuffer, currentStyle);
        }
        if (!skippingRule) {
          const uint32_t sourceOrder = nextSourceOrder_;
          if (nextSourceOrder_ != UINT32_MAX) ++nextSourceOrder_;
          processRuleBlockWithStyle(selector, currentStyle, sourceOrder);
        }
        selector.clear();
        declBuffer.clear();
        skippingRule = false;
        return;
      }
      return;
    }
    if (bodyDepth > 1) {
      return;
    }
    if (!skippingRule) {
      if (c == ';') {
        if (!declBuffer.empty()) {
          parseDeclarationIntoStyle(declBuffer, currentStyle);
          declBuffer.clear();
        }
      } else {
        declBuffer.push_back(c);
      }
    }
  };

  char buffer[READ_BUFFER_SIZE];
  while (source.available()) {
    int bytesRead = source.read(buffer, sizeof(buffer));
    if (bytesRead <= 0) break;

    totalRead += static_cast<size_t>(bytesRead);

    for (int i = 0; i < bytesRead; ++i) {
      const char c = buffer[i];

      if (inComment) {
        if (prevStar && c == '/') {
          inComment = false;
          prevStar = false;
          continue;
        }
        prevStar = c == '*';
        continue;
      }

      if (maybeSlash) {
        if (c == '*') {
          inComment = true;
          maybeSlash = false;
          prevStar = false;
          continue;
        }
        handleChar('/');
        maybeSlash = false;
        // fall through to process current char
      }

      if (c == '/') {
        maybeSlash = true;
        continue;
      }

      handleChar(c);
    }
  }

  if (maybeSlash) {
    handleChar('/');
  }

  LOG_DBG("CSS", "Parsed %zu rules from %zu bytes", rulesBySelector_.size(), totalRead);
  EpubDiagnostics::record("css_parse_result", -1, -1, 0, 0, rulesBySelector_.size(), totalRead, 1);
  return true;
}

// Style resolution

CssStyle CssParser::resolveStyle(std::string_view tagName, std::string_view classAttr,
                                  std::string_view idAttr, const CssMatchContext& context) const {
  static bool lowHeapWarningLogged = false;
  if (ESP.getFreeHeap() < MIN_FREE_HEAP_FOR_CSS) {
    if (!lowHeapWarningLogged) {
      lowHeapWarningLogged = true;
      LOG_DBG("CSS", "Warning: low heap (%u bytes) below MIN_FREE_HEAP_FOR_CSS (%u), returning empty style",
              ESP.getFreeHeap(), static_cast<unsigned>(MIN_FREE_HEAP_FOR_CSS));
    }
    return CssStyle{};
  }

  CssStyle result;
  std::array<uint8_t, CssPropertyIndex::Count> propertyImportant{};
  std::array<uint8_t, CssPropertyIndex::Count> propertySpecificities{};
  std::array<uint32_t, CssPropertyIndex::Count> propertySourceOrders{};

  // Cascade only the rules found by the existing direct lookups. The source
  // order is tracked per property because repeated selector blocks can merge
  // different properties at different positions in the stylesheet.
  auto applyRule = [&](const auto& rule, const uint8_t specificity) {
    auto applyProperty = [&](const uint8_t slot, const bool defined, const auto& assign) {
      if (!defined) return;
      const uint8_t important = rule.style.isImportant(slot) ? 1 : 0;
      if (important < propertyImportant[slot] ||
          (important == propertyImportant[slot] &&
           (specificity < propertySpecificities[slot] ||
            (specificity == propertySpecificities[slot] && rule.sourceOrder <= propertySourceOrders[slot])))) {
        return;
      }
      assign();
      result.setImportant(slot, important != 0);
      propertyImportant[slot] = important;
      propertySpecificities[slot] = specificity;
      propertySourceOrders[slot] = rule.sourceOrder;
    };

    const CssStyle& style = rule.style;
    applyProperty(0, style.hasTextAlign(), [&] {
      result.textAlign = style.textAlign;
      result.defined.textAlign = 1;
    });
    applyProperty(1, style.hasFontStyle(), [&] {
      result.fontStyle = style.fontStyle;
      result.defined.fontStyle = 1;
    });
    applyProperty(2, style.hasFontWeight(), [&] {
      result.fontWeight = style.fontWeight;
      result.defined.fontWeight = 1;
    });
    applyProperty(3, style.hasTextDecoration(), [&] {
      result.textDecoration = style.textDecoration;
      result.defined.textDecoration = 1;
    });
    applyProperty(4, style.hasTextIndent(), [&] {
      result.textIndent = style.textIndent;
      result.defined.textIndent = 1;
    });
    applyProperty(5, style.hasMarginTop(), [&] {
      result.marginTop = style.marginTop;
      result.defined.marginTop = 1;
    });
    applyProperty(6, style.hasMarginBottom(), [&] {
      result.marginBottom = style.marginBottom;
      result.defined.marginBottom = 1;
    });
    applyProperty(7, style.hasMarginLeft(), [&] {
      result.marginLeft = style.marginLeft;
      result.defined.marginLeft = 1;
    });
    applyProperty(8, style.hasMarginRight(), [&] {
      result.marginRight = style.marginRight;
      result.defined.marginRight = 1;
    });
    applyProperty(9, style.hasPaddingTop(), [&] {
      result.paddingTop = style.paddingTop;
      result.defined.paddingTop = 1;
    });
    applyProperty(10, style.hasPaddingBottom(), [&] {
      result.paddingBottom = style.paddingBottom;
      result.defined.paddingBottom = 1;
    });
    applyProperty(11, style.hasPaddingLeft(), [&] {
      result.paddingLeft = style.paddingLeft;
      result.defined.paddingLeft = 1;
    });
    applyProperty(12, style.hasPaddingRight(), [&] {
      result.paddingRight = style.paddingRight;
      result.defined.paddingRight = 1;
    });
    applyProperty(13, style.hasImageHeight(), [&] {
      result.imageHeight = style.imageHeight;
      result.defined.imageHeight = 1;
    });
    applyProperty(14, style.hasImageWidth(), [&] {
      result.imageWidth = style.imageWidth;
      result.defined.imageWidth = 1;
    });
    applyProperty(15, style.hasDisplay(), [&] {
      result.display = style.display;
      result.defined.display = 1;
    });
    applyProperty(16, style.hasDirection(), [&] {
      result.direction = style.direction;
      result.defined.direction = 1;
    });
    applyProperty(17, style.hasVerticalAlign(), [&] {
      result.verticalAlign = style.verticalAlign;
      result.defined.verticalAlign = 1;
    });
    applyProperty(18, style.hasFontSize(), [&] {
      result.fontSize = style.fontSize;
      result.defined.fontSize = 1;
    });
    applyProperty(19, style.hasLineHeight(), [&] {
      result.lineHeight = style.lineHeight;
      result.defined.lineHeight = 1;
    });
    applyProperty(20, style.hasFontVariant(), [&] {
      result.fontVariant = style.fontVariant;
      result.defined.fontVariant = 1;
    });
  };

  auto applyMatches = [&](const auto& key, const uint8_t specificity) {
    const auto matches = rulesBySelector_.equal_range(key);
    for (auto it = matches.first; it != matches.second; ++it) {
      applyRule(it->second, specificity);
    }
  };

  const auto equalsAscii = [](const std::string_view left, const std::string_view right) {
    if (left.size() != right.size()) return false;
    for (size_t i = 0; i < left.size(); ++i) {
      if (asciiToLower(left[i]) != asciiToLower(right[i])) return false;
    }
    return true;
  };
  const auto containsClassToken = [&](const std::string_view requiredClass) {
    bool found = false;
    forEachDelimitedToken(classAttr, isCssWhitespace, [&](const std::string_view token) {
      if (equalsAscii(token, requiredClass)) found = true;
    });
    return found;
  };
  const auto matchesCompound = [&](const CompoundRule& rule) {
    const SelectorMetadata& metadata = rule.metadata;
    const std::string_view selector = rule.selector;
    if (metadata.hasTag &&
        !equalsAscii(tagName, selector.substr(metadata.tag.offset, metadata.tag.length))) {
      return false;
    }
    if (metadata.hasId && !equalsAscii(idAttr, selector.substr(metadata.id.offset, metadata.id.length))) {
      return false;
    }
    for (uint8_t i = 0; i < metadata.classCount; ++i) {
      if (!containsClassToken(selector.substr(metadata.classes[i].offset, metadata.classes[i].length))) return false;
    }
    return true;
  };
  const auto applyCompoundMatches = [&]() {
    if (compoundRulesByAnchor_.empty()) return;

    size_t inspectedClasses = 0;
    forEachDelimitedToken(classAttr, isCssWhitespace, [&](const std::string_view classToken) {
      if (inspectedClasses >= MAX_ELEMENT_CLASSES_FOR_COMPOUNDS) return;
      ++inspectedClasses;

      const auto candidates = compoundRulesByAnchor_.equal_range(classToken);
      for (auto it = candidates.first; it != candidates.second; ++it) {
        if (!matchesCompound(it->second)) continue;
        const SelectorMetadata& metadata = it->second.metadata;
        const uint8_t specificity = static_cast<uint8_t>((metadata.hasId ? 16 : 0) +
                                                          (metadata.classCount * 2) + (metadata.hasTag ? 1 : 0));
        applyRule(it->second, specificity);
      }
    });
  };

  const auto matchesSimple = [&](const SelectorMetadata& metadata, const std::string_view selector,
                                 const std::string_view candidateTag, const std::string_view candidateClass,
                                 const std::string_view candidateId) {
    if (metadata.hasTag && !equalsAscii(candidateTag, selector.substr(metadata.tag.offset, metadata.tag.length))) {
      return false;
    }
    if (metadata.hasId && !equalsAscii(candidateId, selector.substr(metadata.id.offset, metadata.id.length))) {
      return false;
    }
    for (uint8_t i = 0; i < metadata.classCount; ++i) {
      const std::string_view required = selector.substr(metadata.classes[i].offset, metadata.classes[i].length);
      bool found = false;
      forEachDelimitedToken(candidateClass, isCssWhitespace,
                            [&](const std::string_view token) {
                              if (equalsAscii(token, required)) found = true;
                            });
      if (!found) return false;
    }
    return true;
  };

  for (const auto& bounded : boundedRules_) {
    const auto& metadata = bounded.metadata;
    const std::string_view selector = bounded.selector;
    bool matched = false;
    if (metadata.partCount == 2 && metadata.combinators[0] == '>') {
      matched = context.hasParent() &&
                matchesSimple(metadata.parts[0], selector, context.parentTag, context.parentClass, context.parentId) &&
                matchesSimple(metadata.parts[1], selector, tagName, classAttr, idAttr);
    } else if (metadata.partCount == 2 && metadata.combinators[0] == '+') {
      matched = context.hasPreviousSibling() &&
                matchesSimple(metadata.parts[0], selector, context.previousSiblingTag,
                              context.previousSiblingClass, context.previousSiblingId) &&
                matchesSimple(metadata.parts[1], selector, tagName, classAttr, idAttr);
    } else if (metadata.partCount == 3 && metadata.combinators[0] == '>' && metadata.combinators[1] == '+') {
      // For A > B + C, C's parent is A and its immediate previous sibling is B.
      matched = context.hasParent() && context.hasPreviousSibling() &&
                matchesSimple(metadata.parts[0], selector, context.parentTag, context.parentClass, context.parentId) &&
                matchesSimple(metadata.parts[1], selector, context.previousSiblingTag,
                              context.previousSiblingClass, context.previousSiblingId) &&
                matchesSimple(metadata.parts[2], selector, tagName, classAttr, idAttr);
    }
    if (matched) {
      uint8_t specificity = 0;
      for (uint8_t i = 0; i < metadata.partCount; ++i) {
        const auto& part = metadata.parts[i];
        specificity = static_cast<uint8_t>(std::min<int>(255, specificity + (part.hasId ? 16 : 0) +
                                                                   (part.classCount * 2) + (part.hasTag ? 1 : 0)));
      }
      applyRule(bounded, specificity);
    }
  }

  // Encode the bounded specificity tuple (ID, class count, tag) so that IDs
  // dominate multi-class selectors, and class count dominates tag presence.
  applyMatches(tagName, 1);
  forEachDelimitedToken(classAttr, isCssWhitespace,
                        [&](std::string_view cls) { applyMatches(CompositeKey{".", cls}, 2); });
  forEachDelimitedToken(classAttr, isCssWhitespace,
                        [&](std::string_view cls) { applyMatches(CompositeKey{tagName, ".", cls}, 3); });
  if (!idAttr.empty()) {
    applyMatches(CompositeKey{"#", idAttr}, 16);
    applyMatches(CompositeKey{tagName, "#", idAttr}, 17);
  }
  applyCompoundMatches();

  return result;
}

// Inline style parsing (static - doesn't need rule database)

CssStyle CssParser::parseInlineStyle(std::string_view styleValue) { return parseDeclarations(styleValue); }

// Cache serialization

// Cache file name (version is CssParser::CSS_CACHE_VERSION)
constexpr char rulesCache[] = "/css_rules.cache";
constexpr char rulesCacheTmp[] = "/css_rules.cache.tmp";
constexpr char rulesCacheBackup[] = "/css_rules.cache.bak";

bool removeCacheArtifact(const std::string& path) {
  return !Storage.exists(path.c_str()) || Storage.remove(path.c_str());
}

bool CssParser::hasCache() const { return Storage.exists((cachePath + rulesCache).c_str()); }

void CssParser::deleteCache() const {
  if (cachePath.empty()) return;
  removeCacheArtifact(cachePath + rulesCache);
  removeCacheArtifact(cachePath + rulesCacheTmp);
  removeCacheArtifact(cachePath + rulesCacheBackup);
}

bool CssParser::saveToCache() const {
  EpubDiagnostics::Scope diagnostics("css_cache_save_start", "css_cache_save_end");
  if (cachePath.empty()) {
    return false;
  }

  const std::string finalPath = cachePath + rulesCache;
  const std::string tempPath = cachePath + rulesCacheTmp;
  const std::string backupPath = cachePath + rulesCacheBackup;

  // A previous interrupted publication can strand the old final as .bak. Recover
  // it before rebuilding when the canonical path is absent; otherwise a stale
  // backup is safe to discard before the next replacement.
  if (!Storage.exists(finalPath.c_str()) && Storage.exists(backupPath.c_str())) {
    if (Storage.rename(backupPath.c_str(), finalPath.c_str())) {
      LOG_DBG("CSS", "Recovered CSS cache backup before replacement");
    }
  }
  if (Storage.exists(finalPath.c_str()) && !removeCacheArtifact(backupPath)) {
    LOG_ERR("CSS", "Could not remove stale CSS cache backup");
    return false;
  }
  if (!removeCacheArtifact(tempPath)) {
    LOG_ERR("CSS", "Could not remove stale CSS cache temp file");
    return false;
  }

  const auto ruleCount = static_cast<uint16_t>(this->ruleCount());
  bool candidateReady = false;
  {
    HalFile file;
    if (!Storage.openFileForWrite("CSS", tempPath, file)) {
      return false;
    }

    auto writeBytes = [&file](const void* data, const size_t length) {
      return file.write(data, length) == length;
    };
    auto writeByte = [&file](const uint8_t value) { return file.write(value) == 1; };

    bool writeOk = writeByte(CssParser::CSS_CACHE_VERSION);

    // Write rule count
    writeOk = writeOk && writeBytes(&ruleCount, sizeof(ruleCount));

    // Write each rule: selector string + CssStyle fields. Compound metadata is
    // reconstructed from the selector string after loading, so the cache
    // payload remains compact while the version bump protects old semantics.
    auto writeRule = [&](const std::string_view selector, const CssStyle& style, const uint32_t sourceOrder) {
      if (!writeOk) return;

      // Write selector string (length-prefixed)
      const auto selectorLen = static_cast<uint16_t>(selector.size());
      writeOk = writeBytes(&selectorLen, sizeof(selectorLen));
      writeOk = writeOk && writeBytes(selector.data(), selectorLen);

      // Persist the declaration block's source order before its style fields.
      writeOk = writeOk && writeBytes(&sourceOrder, sizeof(sourceOrder));

      // Write CssStyle fields (all are POD types)
      writeOk = writeOk && writeByte(static_cast<uint8_t>(style.textAlign));
      writeOk = writeOk && writeByte(static_cast<uint8_t>(style.fontStyle));
      const uint16_t fontWeight = static_cast<uint16_t>(style.fontWeight);
      writeOk = writeOk && writeBytes(&fontWeight, sizeof(fontWeight));
      writeOk = writeOk && writeByte(static_cast<uint8_t>(style.fontVariant));
      writeOk = writeOk && writeByte(static_cast<uint8_t>(style.textDecoration));
      writeOk = writeOk && writeByte(static_cast<uint8_t>(style.direction));

      // Write CssLength fields (value + unit)
      auto writeLength = [&writeOk, &writeBytes](const CssLength& len) {
        writeOk = writeOk && writeBytes(&len.value, sizeof(len.value));
        writeOk = writeOk && writeBytes(&len.unit, sizeof(len.unit));
      };

      writeLength(style.textIndent);
      writeLength(style.marginTop);
      writeLength(style.marginBottom);
      writeLength(style.marginLeft);
      writeLength(style.marginRight);
      writeLength(style.paddingTop);
      writeLength(style.paddingBottom);
      writeLength(style.paddingLeft);
      writeLength(style.paddingRight);
      writeLength(style.imageHeight);
      writeLength(style.imageWidth);
      writeLength(style.fontSize);
      writeLength(style.lineHeight);
      writeOk = writeOk && writeByte(static_cast<uint8_t>(style.display));
      writeOk = writeOk && writeByte(static_cast<uint8_t>(style.verticalAlign));

      // Write defined flags as uint32_t
      uint32_t definedBits = 0;
      if (style.defined.textAlign) definedBits |= 1 << 0;
      if (style.defined.fontStyle) definedBits |= 1 << 1;
      if (style.defined.fontWeight) definedBits |= 1 << 2;
      if (style.defined.textDecoration) definedBits |= 1 << 3;
      if (style.defined.textIndent) definedBits |= 1 << 4;
      if (style.defined.marginTop) definedBits |= 1 << 5;
      if (style.defined.marginBottom) definedBits |= 1 << 6;
      if (style.defined.marginLeft) definedBits |= 1 << 7;
      if (style.defined.marginRight) definedBits |= 1 << 8;
      if (style.defined.paddingTop) definedBits |= 1 << 9;
      if (style.defined.paddingBottom) definedBits |= 1 << 10;
      if (style.defined.paddingLeft) definedBits |= 1 << 11;
      if (style.defined.paddingRight) definedBits |= 1 << 12;
      if (style.defined.imageHeight) definedBits |= 1 << 13;
      if (style.defined.imageWidth) definedBits |= 1 << 14;
      if (style.defined.display) definedBits |= 1 << 15;
      if (style.defined.direction) definedBits |= 1 << 16;
      if (style.defined.verticalAlign) definedBits |= 1 << 17;
      if (style.defined.fontSize) definedBits |= 1 << 18;
      if (style.defined.lineHeight) definedBits |= 1 << 19;
      if (style.defined.fontVariant) definedBits |= 1 << 20;
      writeOk = writeOk && writeBytes(&definedBits, sizeof(definedBits));
      writeOk = writeOk && writeBytes(&style.importantBits, sizeof(style.importantBits));
    };

    for (const auto& pair : rulesBySelector_) {
      writeRule(pair.first, pair.second.style, pair.second.sourceOrder);
    }
    for (const auto& pair : compoundRulesByAnchor_) {
      writeRule(pair.second.selector, pair.second.style, pair.second.sourceOrder);
    }
    for (const auto& rule : boundedRules_) {
      writeRule(rule.selector, rule.style, rule.sourceOrder);
    }

    file.flush();
    const bool closeOk = file.close();
    candidateReady = writeOk && closeOk;
    if (!candidateReady) {
      LOG_ERR("CSS", "Failed to finalize CSS cache candidate");
    }
  }

  if (!candidateReady) {
    removeCacheArtifact(tempPath);
    return false;
  }

  const bool hadFinal = Storage.exists(finalPath.c_str());
  if (hadFinal) {
    if (!Storage.rename(finalPath.c_str(), backupPath.c_str())) {
      LOG_ERR("CSS", "Could not move existing CSS cache to backup");
      removeCacheArtifact(tempPath);
      return false;
    }
  }

  if (!Storage.rename(tempPath.c_str(), finalPath.c_str())) {
    LOG_ERR("CSS", "Could not publish CSS cache candidate");
    if (hadFinal && !Storage.rename(backupPath.c_str(), finalPath.c_str())) {
      LOG_ERR("CSS", "Could not restore previous CSS cache");
    }
    removeCacheArtifact(tempPath);
    return false;
  }

  // The final file is complete. A stale backup is no longer needed; failure to
  // remove it is harmless and will be cleaned on the next cache operation.
  if (Storage.exists(backupPath.c_str()) && !Storage.remove(backupPath.c_str())) {
    LOG_DBG("CSS", "Could not remove stale CSS cache backup");
  }

  LOG_DBG("CSS", "Saved %u rules to cache", ruleCount);
  return true;
}

bool CssParser::loadFromCache() {
  EpubDiagnostics::Scope diagnostics("css_cache_load_start", "css_cache_load_end");
  if (cachePath.empty()) {
    return false;
  }

  const std::string finalPath = cachePath + rulesCache;
  const std::string tempPath = cachePath + rulesCacheTmp;
  const std::string backupPath = cachePath + rulesCacheBackup;

  // Temporary candidates are never authoritative. Remove one left by an
  // interrupted prior write, and recover a backed-up final if publication was
  // interrupted after the old file was moved aside.
  removeCacheArtifact(tempPath);
  if (!Storage.exists(finalPath.c_str()) && Storage.exists(backupPath.c_str()) &&
      Storage.rename(backupPath.c_str(), finalPath.c_str())) {
    LOG_DBG("CSS", "Recovered CSS cache backup");
  }

  HalFile file;
  if (!Storage.openFileForRead("CSS", finalPath, file)) {
    return false;
  }

  // Clear existing rules
  clear();

  // Read and verify version
  uint8_t version = 0;
  if (file.read(&version, 1) != 1 || version != CssParser::CSS_CACHE_VERSION) {
    LOG_DBG("CSS", "Cache version mismatch (got %u, expected %u), removing stale cache for rebuild", version,
            CssParser::CSS_CACHE_VERSION);
    // Explicitly close() file before calling Storage.remove()
    file.close();
    Storage.remove((cachePath + rulesCache).c_str());
    return false;
  }

  // Read rule count
  uint16_t ruleCount = 0;
  if (file.read(&ruleCount, sizeof(ruleCount)) != sizeof(ruleCount)) {
    return false;
  }

  if (ruleCount > MAX_RULES) {
    LOG_DBG("CSS", "Invalid cache rule count (%u > %zu)", ruleCount, MAX_RULES);
    rulesBySelector_.clear();
    return false;
  }

  // Size the bucket array up front to avoid incremental rehashes while loading rules.
  rulesBySelector_.reserve(ruleCount);
  compoundRulesByAnchor_.reserve(ruleCount);
  boundedRules_.reserve(ruleCount);

  auto hasRemainingBytes = [&file](const size_t neededBytes) -> bool {
    return static_cast<size_t>(file.available()) >= neededBytes;
  };

  constexpr size_t CSS_LENGTH_FIELD_COUNT = 13;
  constexpr size_t CSS_LENGTH_BYTES = sizeof(float) + sizeof(uint8_t);
  constexpr size_t CSS_FIXED_STYLE_BYTES = sizeof(uint32_t) +
      6 * sizeof(uint8_t) + (CSS_LENGTH_FIELD_COUNT * CSS_LENGTH_BYTES) + sizeof(uint8_t) +
      2 * sizeof(uint32_t);

  // Read each rule
  for (uint16_t i = 0; i < ruleCount; ++i) {
    // Read selector string
    uint16_t selectorLen = 0;
    if (!hasRemainingBytes(sizeof(selectorLen))) {
      rulesBySelector_.clear();
      return false;
    }
    if (file.read(&selectorLen, sizeof(selectorLen)) != sizeof(selectorLen)) {
      rulesBySelector_.clear();
      return false;
    }

    if (selectorLen == 0 || selectorLen > MAX_SELECTOR_LENGTH || !hasRemainingBytes(selectorLen)) {
      LOG_DBG("CSS", "Invalid selector length in cache: %u", selectorLen);
      rulesBySelector_.clear();
      return false;
    }

    std::string selector;
    selector.resize(selectorLen);
    if (file.read(&selector[0], selectorLen) != selectorLen) {
      rulesBySelector_.clear();
      return false;
    }

    if (!hasRemainingBytes(CSS_FIXED_STYLE_BYTES)) {
      LOG_DBG("CSS", "Truncated CSS cache while reading style payload");
      rulesBySelector_.clear();
      return false;
    }

    uint32_t sourceOrder = 0;
    if (file.read(&sourceOrder, sizeof(sourceOrder)) != sizeof(sourceOrder)) {
      rulesBySelector_.clear();
      return false;
    }

    // Read CssStyle fields
    CssStyle style;
    uint8_t enumVal;

    if (file.read(&enumVal, 1) != 1) {
      rulesBySelector_.clear();
      return false;
    }
    style.textAlign = static_cast<CssTextAlign>(enumVal);

    if (file.read(&enumVal, 1) != 1) {
      rulesBySelector_.clear();
      return false;
    }
    style.fontStyle = static_cast<CssFontStyle>(enumVal);

    uint16_t fontWeight = 0;
    if (file.read(&fontWeight, sizeof(fontWeight)) != sizeof(fontWeight)) {
      rulesBySelector_.clear();
      return false;
    }
    style.fontWeight = static_cast<CssFontWeight>(fontWeight);

    if (file.read(&enumVal, 1) != 1) {
      rulesBySelector_.clear();
      return false;
    }
    style.fontVariant = static_cast<CssFontVariant>(enumVal);

    if (file.read(&enumVal, 1) != 1) {
      rulesBySelector_.clear();
      return false;
    }
    style.textDecoration = static_cast<CssTextDecoration>(enumVal & CSS_TEXT_DECORATION_MASK);

    if (file.read(&enumVal, 1) != 1) {
      rulesBySelector_.clear();
      return false;
    }
    style.direction = static_cast<CssTextDirection>(enumVal);

    // Read CssLength fields
    auto readLength = [&file](CssLength& len) -> bool {
      if (file.read(&len.value, sizeof(len.value)) != sizeof(len.value)) {
        return false;
      }
      uint8_t unitVal;
      if (file.read(&unitVal, 1) != 1) {
        return false;
      }
      len.unit = static_cast<CssUnit>(unitVal);
      return true;
    };

    if (!readLength(style.textIndent) || !readLength(style.marginTop) || !readLength(style.marginBottom) ||
        !readLength(style.marginLeft) || !readLength(style.marginRight) || !readLength(style.paddingTop) ||
        !readLength(style.paddingBottom) || !readLength(style.paddingLeft) || !readLength(style.paddingRight) ||
        !readLength(style.imageHeight) || !readLength(style.imageWidth) || !readLength(style.fontSize) ||
        !readLength(style.lineHeight)) {
      rulesBySelector_.clear();
      return false;
    }

    // Read display value
    uint8_t displayVal;
    if (file.read(&displayVal, 1) != 1) {
      rulesBySelector_.clear();
      return false;
    }
    style.display = static_cast<CssDisplay>(displayVal);

    // Read verticalAlign value
    uint8_t verticalAlignVal;
    if (file.read(&verticalAlignVal, 1) != 1) {
      rulesBySelector_.clear();
      return false;
    }
    style.verticalAlign = static_cast<CssVerticalAlign>(verticalAlignVal);

    // Read defined flags
    uint32_t definedBits = 0;
    if (file.read(&definedBits, sizeof(definedBits)) != sizeof(definedBits)) {
      rulesBySelector_.clear();
      return false;
    }
    style.defined.textAlign = (definedBits & 1 << 0) != 0;
    style.defined.fontStyle = (definedBits & 1 << 1) != 0;
    style.defined.fontWeight = (definedBits & 1 << 2) != 0;
    style.defined.textDecoration = (definedBits & 1 << 3) != 0;
    style.defined.textIndent = (definedBits & 1 << 4) != 0;
    style.defined.marginTop = (definedBits & 1 << 5) != 0;
    style.defined.marginBottom = (definedBits & 1 << 6) != 0;
    style.defined.marginLeft = (definedBits & 1 << 7) != 0;
    style.defined.marginRight = (definedBits & 1 << 8) != 0;
    style.defined.paddingTop = (definedBits & 1 << 9) != 0;
    style.defined.paddingBottom = (definedBits & 1 << 10) != 0;
    style.defined.paddingLeft = (definedBits & 1 << 11) != 0;
    style.defined.paddingRight = (definedBits & 1 << 12) != 0;
    style.defined.imageHeight = (definedBits & 1 << 13) != 0;
    style.defined.imageWidth = (definedBits & 1 << 14) != 0;
    style.defined.display = (definedBits & 1 << 15) != 0;
    style.defined.direction = (definedBits & 1 << 16) != 0;
    style.defined.verticalAlign = (definedBits & 1 << 17) != 0;
    style.defined.fontSize = (definedBits & 1 << 18) != 0;
    style.defined.lineHeight = (definedBits & 1 << 19) != 0;
    style.defined.fontVariant = (definedBits & 1 << 20) != 0;

    if (file.read(&style.importantBits, sizeof(style.importantBits)) != sizeof(style.importantBits)) {
      rulesBySelector_.clear();
      compoundRulesByAnchor_.clear();
      return false;
    }
    style.importantBits &= (uint32_t{1} << CssPropertyIndex::Count) - 1;

    if (!storeSelectorRule(selector, style, sourceOrder)) {
      LOG_DBG("CSS", "Invalid or unsupported selector in CSS cache");
      rulesBySelector_.clear();
      compoundRulesByAnchor_.clear();
      return false;
    }
    if (sourceOrder != UINT32_MAX && nextSourceOrder_ <= sourceOrder) {
      nextSourceOrder_ = sourceOrder + 1;
    }
  }

  const size_t cacheSize = file.size();
  file.close();
  if (Storage.exists(backupPath.c_str()) && !Storage.remove(backupPath.c_str())) {
    LOG_DBG("CSS", "Could not remove stale CSS cache backup");
  }

  LOG_DBG("CSS", "Loaded %u rules from cache", ruleCount);
  EpubDiagnostics::record("css_cache_load_result", -1, -1, 0, 0, ruleCount, cacheSize, 1);
  return true;
}

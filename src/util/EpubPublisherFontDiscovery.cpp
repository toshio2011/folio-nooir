#include "EpubPublisherFontDiscovery.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>

namespace epub_publisher_font_catalog {
namespace {
constexpr size_t kCssTokenBytes = 256;

char lower(char value) { return value >= 'A' && value <= 'Z' ? static_cast<char>(value + ('a' - 'A')) : value; }
bool whitespace(char value) { return value == ' ' || value == '\t' || value == '\r' || value == '\n' || value == '\f'; }
std::string_view trim(std::string_view value) {
  while (!value.empty() && whitespace(value.front())) value.remove_prefix(1);
  while (!value.empty() && whitespace(value.back())) value.remove_suffix(1);
  return value;
}
bool equalsAscii(std::string_view value, std::string_view keyword) {
  if (value.size() != keyword.size()) return false;
  for (size_t index = 0; index < value.size(); ++index)
    if (lower(value[index]) != keyword[index]) return false;
  return true;
}
bool startsWithAscii(std::string_view value, std::string_view keyword) {
  return value.size() >= keyword.size() && equalsAscii(value.substr(0, keyword.size()), keyword);
}
size_t findAsciiInsensitive(std::string_view value, std::string_view keyword, size_t from = 0) {
  if (keyword.empty() || from > value.size()) return std::string_view::npos;
  for (size_t index = from; index + keyword.size() <= value.size(); ++index)
    if (equalsAscii(value.substr(index, keyword.size()), keyword)) return index;
  return std::string_view::npos;
}
size_t findClosingParen(std::string_view value, size_t open) {
  char quote = 0;
  size_t depth = 0;
  for (size_t index = open; index < value.size(); ++index) {
    const char character = value[index];
    if (quote) {
      if (character == '\\' && index + 1 < value.size()) ++index;
      else if (character == quote) quote = 0;
      continue;
    }
    if (character == '\'' || character == '"') quote = character;
    else if (character == '(') ++depth;
    else if (character == ')' && depth && --depth == 0) return index;
  }
  return std::string_view::npos;
}
bool hexDigit(char value) {
  return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'f') || (value >= 'A' && value <= 'F');
}
uint8_t hexValue(char value) {
  if (value >= '0' && value <= '9') return static_cast<uint8_t>(value - '0');
  if (value >= 'a' && value <= 'f') return static_cast<uint8_t>(value - 'a' + 10);
  return static_cast<uint8_t>(value - 'A' + 10);
}
bool appendUtf8(uint32_t codepoint, char* output, size_t capacity, size_t& used) {
  const auto append = [&](uint8_t value) {
    if (used >= capacity) return false;
    output[used++] = static_cast<char>(value);
    return true;
  };
  if (codepoint == 0 || codepoint > 0x10ffff || (codepoint >= 0xd800 && codepoint <= 0xdfff)) return false;
  if (codepoint < 0x80) return append(static_cast<uint8_t>(codepoint));
  if (codepoint < 0x800)
    return append(static_cast<uint8_t>(0xc0 | (codepoint >> 6))) && append(static_cast<uint8_t>(0x80 | (codepoint & 0x3f)));
  if (codepoint < 0x10000)
    return append(static_cast<uint8_t>(0xe0 | (codepoint >> 12))) &&
           append(static_cast<uint8_t>(0x80 | ((codepoint >> 6) & 0x3f))) &&
           append(static_cast<uint8_t>(0x80 | (codepoint & 0x3f)));
  return append(static_cast<uint8_t>(0xf0 | (codepoint >> 18))) &&
         append(static_cast<uint8_t>(0x80 | ((codepoint >> 12) & 0x3f))) &&
         append(static_cast<uint8_t>(0x80 | ((codepoint >> 6) & 0x3f))) &&
         append(static_cast<uint8_t>(0x80 | (codepoint & 0x3f)));
}

bool decodeCssText(std::string_view input, char* output, size_t capacity, size_t& length) {
  input = trim(input);
  length = 0;
  if (input.empty() || !output || capacity == 0) return false;
  char quote = 0;
  if (input.front() == '\'' || input.front() == '"') {
    quote = input.front();
    if (input.size() < 2 || input.back() != quote) return false;
    input.remove_prefix(1);
    input.remove_suffix(1);
  }
  for (size_t index = 0; index < input.size(); ++index) {
    unsigned char character = static_cast<unsigned char>(input[index]);
    if (character == '\\') {
      if (++index >= input.size()) return false;
      if (input[index] == '\r' || input[index] == '\n' || input[index] == '\f') {
        if (input[index] == '\r' && index + 1 < input.size() && input[index + 1] == '\n') ++index;
        continue;
      }
      if (hexDigit(input[index])) {
        uint32_t codepoint = 0;
        size_t digits = 0;
        while (index < input.size() && digits < 6 && hexDigit(input[index])) {
          codepoint = (codepoint << 4) | hexValue(input[index++]);
          ++digits;
        }
        if (index < input.size() && whitespace(input[index])) {
          if (input[index] == '\r' && index + 1 < input.size() && input[index + 1] == '\n') ++index;
        } else if (index < input.size()) {
          --index;
        }
        if (!appendUtf8(codepoint, output, capacity, length)) return false;
        continue;
      }
      character = static_cast<unsigned char>(input[index]);
    } else if ((quote && character == static_cast<unsigned char>(quote)) ||
               (!quote && (character == '\'' || character == '"')) ||
               (quote && (character == '\n' || character == '\r'))) {
      return false;
    }
    if (character == 0 || (character < 0x20 && character != '\t') || character == 0x7f || length >= capacity)
      return false;
    output[length++] = static_cast<char>(character);
  }
  return length != 0;
}

bool parseUnsigned(std::string_view value, uint16_t& output) {
  value = trim(value);
  if (value.empty()) return false;
  unsigned parsed = 0;
  const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
  if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || parsed < 1 || parsed > 1000)
    return false;
  output = static_cast<uint16_t>(parsed);
  return true;
}

bool parseWeight(std::string_view value, uint16_t& minimum, uint16_t& maximum) {
  value = trim(value);
  if (equalsAscii(value, "normal")) {
    minimum = maximum = 400;
    return true;
  }
  if (equalsAscii(value, "bold")) {
    minimum = maximum = 700;
    return true;
  }
  const size_t separator = value.find_first_of(" \t\r\n");
  if (separator == std::string_view::npos) return parseUnsigned(value, minimum) && (maximum = minimum, true);
  if (!parseUnsigned(value.substr(0, separator), minimum)) return false;
  const std::string_view rest = trim(value.substr(separator));
  return parseUnsigned(rest, maximum) && minimum <= maximum;
}

bool parseStyle(std::string_view value, uint8_t& style) {
  value = trim(value);
  const size_t separator = value.find_first_of(" \t\r\n");
  if (separator != std::string_view::npos) value = value.substr(0, separator);  // oblique angles are metadata-neutral.
  if (equalsAscii(value, "normal")) style = kNormalStyle;
  else if (equalsAscii(value, "italic")) style = kItalicStyle;
  else if (equalsAscii(value, "oblique")) style = kObliqueStyle;
  else return false;
  return true;
}

bool pathFormat(std::string_view path, FontFormat& format) {
  const size_t dot = path.find_last_of('.');
  if (dot == std::string_view::npos) return false;
  const auto extension = path.substr(dot);
  if (equalsAscii(extension, ".ttf")) format = FontFormat::TrueType;
  else if (equalsAscii(extension, ".otf")) format = FontFormat::OpenType;
  else return false;
  return true;
}

bool supportedFormatHint(std::string_view sourceItem, FontFormat pathType) {
  size_t position = 0;
  while (position < sourceItem.size()) {
    const size_t format = findAsciiInsensitive(sourceItem, "format", position);
    if (format == std::string_view::npos) return true;
    size_t open = format + 6;
    while (open < sourceItem.size() && whitespace(sourceItem[open])) ++open;
    if (open >= sourceItem.size() || sourceItem[open] != '(') {
      position = open;
      continue;
    }
    const size_t close = findClosingParen(sourceItem, open);
    if (close == std::string_view::npos) return false;
    char hint[kCssTokenBytes]{};
    size_t hintLength = 0;
    if (!decodeCssText(sourceItem.substr(open + 1, close - open - 1), hint, sizeof(hint), hintLength)) return false;
    const std::string_view value(hint, hintLength);
    return pathType == FontFormat::TrueType ? equalsAscii(value, "truetype") || equalsAscii(value, "true-type")
                                            : equalsAscii(value, "opentype") || equalsAscii(value, "open-type");
  }
  return true;
}

bool parseSource(std::string_view value, std::string_view stylesheetPath, char (&resourcePath)[kResourcePathBytes],
                 FontFormat& format) {
  size_t itemStart = 0;
  char quote = 0;
  size_t parentheses = 0;
  for (size_t index = 0; index <= value.size(); ++index) {
    const char character = index == value.size() ? ',' : value[index];
    if (quote) {
      if (character == '\\' && index + 1 < value.size()) {
        ++index;
        continue;
      }
      if (character == quote) quote = 0;
      continue;
    }
    if (character == '\'' || character == '"') {
      quote = character;
      continue;
    }
    if (character == '(') {
      ++parentheses;
      continue;
    }
    if (character == ')' && parentheses) {
      --parentheses;
      continue;
    }
    if (character != ',' || parentheses) continue;

    const std::string_view item = trim(value.substr(itemStart, index - itemStart));
    itemStart = index + 1;
    size_t url = 0;
    while (url < item.size()) {
      const size_t found = findAsciiInsensitive(item, "url", url);
      if (found == std::string_view::npos) break;
      size_t open = found + 3;
      while (open < item.size() && whitespace(item[open])) ++open;
      if (open >= item.size() || item[open] != '(') {
        url = open;
        continue;
      }
      const size_t close = findClosingParen(item, open);
      if (close == std::string_view::npos) break;
      char rawUrl[kResourcePathBytes]{};
      size_t rawLength = 0;
      if (!decodeCssText(item.substr(open + 1, close - open - 1), rawUrl, sizeof(rawUrl) - 1, rawLength)) break;
      char resolved[kResourcePathBytes]{};
      FontFormat candidateFormat{};
      if (resolvePublicationFontPath(stylesheetPath, {rawUrl, rawLength}, resolved, sizeof(resolved)) &&
          pathFormat(resolved, candidateFormat) && supportedFormatHint(item, candidateFormat)) {
        std::memcpy(resourcePath, resolved, std::strlen(resolved) + 1);
        format = candidateFormat;
        return true;
      }
      url = close + 1;
    }
  }
  return false;
}

struct Descriptor {
  char family[kDisplayNameBytes]{};
  char resourcePath[kResourcePathBytes]{};
  uint16_t weightMin = 400;
  uint16_t weightMax = 400;
  uint8_t style = kNormalStyle;
  FontFormat format = FontFormat::TrueType;
  bool hasFamily = false;
  bool hasSource = false;
  bool unsupportedSource = false;
  bool valid = true;
};

bool parseDeclarations(std::string_view block, std::string_view stylesheetPath, Descriptor& descriptor) {
  std::array<char, kMaxFontFaceBlockBytes> uncommented{};
  size_t uncommentedLength = 0;
  char commentQuote = 0;
  for (size_t index = 0; index < block.size(); ++index) {
    const char character = block[index];
    if (commentQuote) {
      if (character == '\\' && index + 1 < block.size()) {
        if (uncommentedLength + 2 > uncommented.size()) return false;
        uncommented[uncommentedLength++] = character;
        uncommented[uncommentedLength++] = block[++index];
        continue;
      }
      if (character == commentQuote) commentQuote = 0;
    } else if (character == '\'' || character == '"') {
      commentQuote = character;
    } else if (character == '/' && index + 1 < block.size() && block[index + 1] == '*') {
      const size_t close = block.find("*/", index + 2);
      if (close == std::string_view::npos || uncommentedLength >= uncommented.size()) return false;
      uncommented[uncommentedLength++] = ' ';
      index = close + 1;
      continue;
    }
    if (uncommentedLength >= uncommented.size()) return false;
    uncommented[uncommentedLength++] = character;
  }
  if (commentQuote) return false;
  block = {uncommented.data(), uncommentedLength};

  size_t declarationStart = 0;
  size_t parentheses = 0;
  char quote = 0;
  for (size_t index = 0; index <= block.size(); ++index) {
    const char character = index == block.size() ? ';' : block[index];
    if (quote) {
      if (character == '\\' && index + 1 < block.size()) {
        ++index;
        continue;
      }
      if (character == quote) quote = 0;
      continue;
    }
    if (character == '\'' || character == '"') {
      quote = character;
      continue;
    }
    if (character == '(') {
      ++parentheses;
      continue;
    }
    if (character == ')' && parentheses) {
      --parentheses;
      continue;
    }
    if (character != ';' || parentheses) continue;

    const std::string_view declaration = trim(block.substr(declarationStart, index - declarationStart));
    declarationStart = index + 1;
    if (declaration.empty()) continue;
    const size_t colon = declaration.find(':');
    if (colon == std::string_view::npos) {
      descriptor.valid = false;
      continue;
    }
    const auto property = trim(declaration.substr(0, colon));
    const auto value = trim(declaration.substr(colon + 1));
    if (equalsAscii(property, "font-family")) {
      char decoded[kDisplayNameBytes]{};
      size_t length = 0;
      if (value.find(',') != std::string_view::npos ||
          !decodeCssText(value, decoded, sizeof(decoded) - 1, length) || length >= sizeof(descriptor.family)) {
        descriptor.valid = false;
        continue;
      }
      std::memcpy(descriptor.family, decoded, length);
      descriptor.hasFamily = true;
    } else if (equalsAscii(property, "font-weight")) {
      if (!parseWeight(value, descriptor.weightMin, descriptor.weightMax)) descriptor.valid = false;
    } else if (equalsAscii(property, "font-style")) {
      if (!parseStyle(value, descriptor.style)) descriptor.valid = false;
    } else if (equalsAscii(property, "src")) {
      descriptor.hasSource = parseSource(value, stylesheetPath, descriptor.resourcePath, descriptor.format);
      descriptor.unsupportedSource = !descriptor.hasSource;
    }
  }
  return descriptor.valid;
}

size_t findFontFace(std::string_view css, size_t from) {
  char quote = 0;
  for (size_t index = from; index < css.size(); ++index) {
    if (quote) {
      if (css[index] == '\\' && index + 1 < css.size()) ++index;
      else if (css[index] == quote) quote = 0;
      continue;
    }
    if (css[index] == '\'' || css[index] == '"') {
      quote = css[index];
      continue;
    }
    if (css[index] == '/' && index + 1 < css.size() && css[index + 1] == '*') {
      const size_t close = css.find("*/", index + 2);
      if (close == std::string_view::npos) return std::string_view::npos;
      index = close + 1;
      continue;
    }
    if (css[index] != '@') continue;
    constexpr std::string_view marker = "@font-face";
    if (index + marker.size() > css.size() || !startsWithAscii(css.substr(index), marker)) continue;
    const size_t after = index + marker.size();
    if (after < css.size() && ((css[after] >= 'a' && css[after] <= 'z') ||
                               (css[after] >= 'A' && css[after] <= 'Z') || css[after] == '-' || css[after] == '_'))
      continue;
    return index;
  }
  return std::string_view::npos;
}

size_t findBlockEnd(std::string_view css, size_t open) {
  char quote = 0;
  size_t parentheses = 0;
  for (size_t index = open + 1; index < css.size(); ++index) {
    if (quote) {
      if (css[index] == '\\' && index + 1 < css.size()) ++index;
      else if (css[index] == quote) quote = 0;
      continue;
    }
    if (css[index] == '\'' || css[index] == '"') {
      quote = css[index];
      continue;
    }
    if (css[index] == '/' && index + 1 < css.size() && css[index + 1] == '*') {
      const size_t close = css.find("*/", index + 2);
      if (close == std::string_view::npos) return std::string_view::npos;
      index = close + 1;
      continue;
    }
    if (css[index] == '(') ++parentheses;
    else if (css[index] == ')' && parentheses) --parentheses;
    else if (css[index] == '}' && !parentheses) return index;
    else if (css[index] == '{' && !parentheses) return std::string_view::npos;
  }
  return std::string_view::npos;
}
}  // namespace

bool resolvePublicationFontPath(const std::string_view stylesheetPath, const std::string_view rawUrl, char* output,
                                const size_t outputCapacity) {
  if (output && outputCapacity) output[0] = '\0';
  if (!output || outputCapacity < 2 || stylesheetPath.empty() || stylesheetPath.size() >= kResourcePathBytes ||
      rawUrl.empty() || rawUrl.size() >= kResourcePathBytes) return false;
  if (stylesheetPath.front() == '/' || stylesheetPath.find('\\') != std::string_view::npos ||
      stylesheetPath.find('\0') != std::string_view::npos) return false;
  size_t stylesheetComponent = 0;
  for (size_t index = 0; index <= stylesheetPath.size(); ++index) {
    if (index != stylesheetPath.size() && stylesheetPath[index] != '/') continue;
    const std::string_view component = stylesheetPath.substr(stylesheetComponent, index - stylesheetComponent);
    if (component.empty() || component == "." || component == "..") return false;
    stylesheetComponent = index + 1;
  }
  std::string_view url = trim(rawUrl);
  const size_t fragment = url.find('#');
  if (fragment != std::string_view::npos) url = url.substr(0, fragment);
  const size_t query = url.find('?');
  if (query != std::string_view::npos) url = url.substr(0, query);
  if (url.empty() || url.starts_with("//") || url.find('\\') != std::string_view::npos) return false;
  const size_t colon = url.find(':');
  const size_t slash = url.find('/');
  if (colon != std::string_view::npos && (slash == std::string_view::npos || colon < slash)) return false;

  char decoded[kResourcePathBytes]{};
  size_t decodedLength = 0;
  for (size_t index = 0; index < url.size(); ++index) {
    unsigned char value = static_cast<unsigned char>(url[index]);
    if (value == '%') {
      if (index + 2 >= url.size() || !hexDigit(url[index + 1]) || !hexDigit(url[index + 2])) return false;
      value = static_cast<unsigned char>((hexValue(url[index + 1]) << 4) | hexValue(url[index + 2]));
      index += 2;
    }
    if (value == 0 || value == '\\' || value < 0x20 || value == 0x7f || decodedLength >= sizeof(decoded)) return false;
    decoded[decodedLength++] = static_cast<char>(value);
  }

  char combined[2 * kResourcePathBytes]{};
  size_t combinedLength = 0;
  const bool rooted = decodedLength && decoded[0] == '/';
  if (rooted) {
    size_t start = 1;
    while (start < decodedLength && decoded[start] == '/') ++start;
    std::memcpy(combined, decoded + start, decodedLength - start);
    combinedLength = decodedLength - start;
  } else {
    const size_t directoryEnd = stylesheetPath.find_last_of('/');
    if (directoryEnd != std::string_view::npos) {
      if (directoryEnd >= sizeof(combined)) return false;
      std::memcpy(combined, stylesheetPath.data(), directoryEnd);
      combinedLength = directoryEnd;
      if (combinedLength) combined[combinedLength++] = '/';
    }
    if (decodedLength > sizeof(combined) - combinedLength) return false;
    std::memcpy(combined + combinedLength, decoded, decodedLength);
    combinedLength += decodedLength;
  }

  char resolved[kResourcePathBytes]{};
  std::array<uint16_t, 2 * kResourcePathBytes> restore{};
  size_t depth = 0;
  size_t written = 0;
  size_t start = 0;
  for (size_t index = 0; index <= combinedLength; ++index) {
    if (index != combinedLength && combined[index] != '/') continue;
    const std::string_view component(combined + start, index - start);
    start = index + 1;
    if (component.empty() || component == ".") continue;
    if (component == "..") {
      if (!depth) return false;
      written = restore[--depth];
      continue;
    }
    if (component.size() > outputCapacity - 1 - written) return false;
    if (written) resolved[written++] = '/';
    if (depth >= restore.size()) return false;
    restore[depth++] = static_cast<uint16_t>(written ? written - 1 : 0);
    std::memcpy(resolved + written, component.data(), component.size());
    written += component.size();
  }
  if (!written || written >= outputCapacity || written >= kResourcePathBytes) return false;
  resolved[written] = '\0';
  std::memcpy(output, resolved, written + 1);
  return true;
}

DiscoveryReport discoverStylesheetFonts(const std::string_view stylesheetPath, const std::string_view css,
                                        Catalog& catalog) {
  DiscoveryReport report{};
  if (css.size() > kMaxStylesheetBytes) {
    report.stylesheetTooLarge = true;
    return report;
  }
  size_t cursor = 0;
  while (cursor < css.size()) {
    const size_t rule = findFontFace(css, cursor);
    if (rule == std::string_view::npos) break;
    size_t open = rule + 10;
    while (open < css.size() && whitespace(css[open])) ++open;
    if (open >= css.size() || css[open] != '{') {
      ++report.rejectedFaces;
      cursor = open;
      continue;
    }
    const size_t close = findBlockEnd(css, open);
    if (close == std::string_view::npos || close - open - 1 > kMaxFontFaceBlockBytes) {
      ++report.rejectedFaces;
      cursor = close == std::string_view::npos ? css.size() : close + 1;
      continue;
    }
    Descriptor descriptor;
    const bool parsed = parseDeclarations(css.substr(open + 1, close - open - 1), stylesheetPath, descriptor);
    if (!parsed || !descriptor.valid || !descriptor.hasFamily || !descriptor.hasSource) {
      ++report.rejectedFaces;
      if (descriptor.unsupportedSource) ++report.unsupportedSources;
    } else if (catalog.addResourceFace(stableFamilyId(descriptor.family), descriptor.family, descriptor.weightMin,
                                       descriptor.weightMax, descriptor.style, descriptor.resourcePath,
                                       descriptor.format)) {
      ++report.acceptedFaces;
    } else {
      ++report.rejectedFaces;
      report.catalogTruncated = catalog.truncated;
    }
    cursor = close + 1;
  }
  report.catalogTruncated = report.catalogTruncated || catalog.truncated;
  return report;
}

}  // namespace epub_publisher_font_catalog

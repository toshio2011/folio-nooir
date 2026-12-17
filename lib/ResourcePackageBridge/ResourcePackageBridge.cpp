#include "ResourcePackageBridge.h"

#include <cstdio>
#include <cstring>

namespace ResourcePackageBridge {
namespace {
bool boundedText(const char* value, size_t maxBytes, bool (*validByte)(unsigned char)) {
  if (!value || !*value) return false;
  size_t length = 0;
  while (value[length]) {
    if (++length > maxBytes || !validByte(static_cast<unsigned char>(value[length - 1]))) return false;
  }
  return true;
}

bool slugByte(const unsigned char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '-'; }

bool validFamilyId(const char* value) {
  if (!value || !*value ||
      !((*value >= 'a' && *value <= 'z') || (*value >= 'A' && *value <= 'Z')))
    return false;
  for (size_t i = 0; value[i]; ++i) {
    const unsigned char ch = static_cast<unsigned char>(value[i]);
    const bool letter = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
    const bool digit = ch >= '0' && ch <= '9';
    if (!letter && !digit && ch != '_' && ch != '-') return false;
    if (i >= MAX_ID_BYTES) return false;
  }
  return true;
}

bool categoryByte(const unsigned char ch) { return (ch >= 'a' && ch <= 'z') || ch == '-'; }

bool formatByte(const unsigned char ch) { return slugByte(ch) || ch == '.'; }

constexpr bool asciiLetter(const unsigned char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); }

constexpr bool asciiDigit(const unsigned char ch) { return ch >= '0' && ch <= '9'; }

bool versionByte(const unsigned char ch) {
  return asciiLetter(ch) || asciiDigit(ch) || ch == '.' || ch == '-' || ch == '+';
}

bool validVersion(const char* value) {
  // The website contract uses semver plus an optional ASCII prerelease/build suffix.
  const char* p = value;
  if (!p || !(*p >= '0' && *p <= '9')) return false;
  for (int component = 0; component < 2; ++component) {
    while (*p >= '0' && *p <= '9') ++p;
    if (*p++ != '.' || !(*p >= '0' && *p <= '9')) return false;
  }
  while (*p >= '0' && *p <= '9') ++p;
  if (*p == '\0') return true;
  if (*p != '-' && *p != '+') return false;
  ++p;
  if (!*p) return false;
  for (; *p; ++p)
    if (!versionByte(static_cast<unsigned char>(*p)) || *p == '+') return false;
  return true;
}

bool pathByte(const unsigned char ch) {
  return slugByte(ch) || (ch >= 'A' && ch <= 'Z') || ch == '.' || ch == '_' || ch == '/';
}

bool isHex(const char* value) {
  if (!value) return false;
  for (size_t i = 0; i < 64; ++i) {
    const char ch = value[i];
    if (!ch || !((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'))) return false;
  }
  return value[64] == '\0';
}

char lower(const char ch) { return ch >= 'A' && ch <= 'F' ? static_cast<char>(ch + ('a' - 'A')) : ch; }

bool contains(const char* const* values, const size_t count, const char* wanted) {
  if (!values || !count || !wanted || !*wanted) return false;
  for (size_t i = 0; i < count; ++i)
    if (values[i] && std::strcmp(values[i], wanted) == 0) return true;
  return false;
}

bool expectedPath(const char* path, const char* category, const char* id, const char* version) {
  const size_t prefixLength = std::strlen(category) + std::strlen(id) + std::strlen(version) + 3;
  if (std::strlen(path) <= prefixLength) return false;
  const char* slash = std::strchr(path, '/');
  if (!slash || static_cast<size_t>(slash - path) != std::strlen(category) ||
      std::strncmp(path, category, static_cast<size_t>(slash - path)) != 0)
    return false;
  const char* idStart = slash + 1;
  slash = std::strchr(idStart, '/');
  if (!slash || static_cast<size_t>(slash - idStart) != std::strlen(id) ||
      std::strncmp(idStart, id, static_cast<size_t>(slash - idStart)) != 0)
    return false;
  const char* versionStart = slash + 1;
  slash = std::strchr(versionStart, '/');
  if (!slash || static_cast<size_t>(slash - versionStart) != std::strlen(version) ||
      std::strncmp(versionStart, version, static_cast<size_t>(slash - versionStart)) != 0 || !slash[1])
    return false;
  const size_t filenameLength = std::strlen(slash + 1);
  return std::strchr(slash + 1, '/') == nullptr && std::strcmp(slash + 1, ".") != 0 &&
         std::strcmp(slash + 1, "..") != 0 && slash[1] != '.' && slash[filenameLength] != '.';
}

bool endsWith(const char* value, const char* suffix) {
  const size_t valueLength = std::strlen(value);
  const size_t suffixLength = std::strlen(suffix);
  return valueLength > suffixLength && std::strcmp(value + valueLength - suffixLength, suffix) == 0;
}

bool validLicense(const char* value) {
  if (!value || !*value || std::strlen(value) >= 24) return false;
  for (const unsigned char* p = reinterpret_cast<const unsigned char*>(value); *p; ++p) {
    const bool alpha = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z');
    if (!alpha && !asciiDigit(*p) && *p != '.' && *p != '-' && *p != '+') return false;
  }
  return true;
}

bool safeReleaseTag(const char* value) {
  return boundedText(value, 63, slugByte) && std::strstr(value, "..") == nullptr;
}

bool copy(char* output, const size_t capacity, const char* value) {
  const size_t length = std::strlen(value);
  if (length >= capacity) return false;
  std::memcpy(output, value, length + 1);
  return true;
}
}  // namespace

Result makePlan(const WebsiteEntryView& entry, const Target& target, Plan& output) {
  const bool requiredPointers = entry.id && entry.version && entry.assetPath && entry.sha256;
  const bool validTarget = boundedText(target.deviceId, 16, slugByte) && boundedText(target.firmware, 80, versionByte);
  const bool validCategory = boundedText(entry.category, 24, categoryByte);
  const bool validId = std::strcmp(entry.category, "bitmap-font") == 0 ? validFamilyId(entry.id)
                                                                       : boundedText(entry.id, MAX_ID_BYTES, slugByte);
  const bool validVersionText = boundedText(entry.version, MAX_VERSION_BYTES, versionByte);
  const bool validPath = boundedText(entry.assetPath, MAX_PATH_BYTES, pathByte);
  if (!requiredPointers || !validTarget || !validCategory || !validId || !validVersionText || !validPath)
    return Result::INVALID_METADATA;
  if (!validVersion(entry.version)) return Result::INVALID_METADATA;
  if (!boundedText(entry.format, 23, formatByte)) return Result::INVALID_METADATA;

  Kind kind;
  uint32_t maxBytes;
  const char* requiredFormat = nullptr;
  const char* requiredSuffix = nullptr;
  const bool hasFontMetrics = entry.styleMask != 0;
  if (std::strcmp(entry.category, "language") == 0) {
    kind = Kind::Language;
    maxBytes = MAX_LANGUAGE_BYTES;
    requiredFormat = "yaml-v1";
    requiredSuffix = ".yaml";
  } else if (std::strcmp(entry.category, "hyphenation") == 0) {
    kind = Kind::Hyphenation;
    maxBytes = MAX_HYPHENATION_BYTES;
    requiredFormat = "cphyph-v1";
    requiredSuffix = ".cphyph";
  } else if (std::strcmp(entry.category, "bitmap-font") == 0) {
    kind = Kind::BitmapFont;
    maxBytes = MAX_BITMAP_FONT_BYTES;
    requiredFormat = "cpfont-v4";
    requiredSuffix = ".cpfont";
    if (!hasFontMetrics || (entry.styleMask & ~0x0fu) || entry.pointSize < 8 || entry.pointSize > 22 ||
        entry.minPointSize || entry.maxPointSize)
      return Result::INVALID_METADATA;
  } else if (std::strcmp(entry.category, "native-font") == 0) {
    kind = Kind::NativeFont;
    maxBytes = MAX_NATIVE_FONT_BYTES;
    if (std::strcmp(entry.format, "ttf") == 0)
      requiredSuffix = ".ttf";
    else if (std::strcmp(entry.format, "otf") == 0)
      requiredSuffix = ".otf";
    else
      return Result::INVALID_METADATA;
    if (!hasFontMetrics || (entry.styleMask & ~0x0fu) || entry.pointSize || entry.minPointSize < 8 ||
        entry.maxPointSize > 22 || entry.minPointSize > entry.maxPointSize)
      return Result::INVALID_METADATA;
  } else if (std::strcmp(entry.category, "dictionary") == 0) {
    kind = Kind::Dictionary;
    maxBytes = MAX_DICTIONARY_BYTES;
    requiredFormat = "stardict-zip-v1";
    requiredSuffix = ".zip";
  } else {
    return Result::UNSUPPORTED_CATEGORY;
  }
  if (kind != Kind::BitmapFont && kind != Kind::NativeFont &&
      (entry.pointSize || entry.minPointSize || entry.maxPointSize || entry.styleMask))
    return Result::INVALID_METADATA;
  if ((requiredFormat && std::strcmp(entry.format, requiredFormat) != 0) || !endsWith(entry.assetPath, requiredSuffix))
    return Result::INVALID_METADATA;
  if (entry.license && !validLicense(entry.license)) return Result::INVALID_METADATA;
  const bool hasReleaseTag = entry.releaseTag && *entry.releaseTag;
  const bool hasReleaseAsset = entry.releaseAssetName && *entry.releaseAssetName;
  if (hasReleaseTag != hasReleaseAsset) return Result::INVALID_METADATA;
  if (hasReleaseTag) {
    if (!safeReleaseTag(entry.releaseTag) || !boundedText(entry.releaseAssetName, 79, formatByte))
      return Result::INVALID_METADATA;
    char expectedAsset[80];
    const int expectedLength =
        std::snprintf(expectedAsset, sizeof(expectedAsset), "%s%s", entry.sha256, requiredSuffix);
    if (expectedLength <= 0 || static_cast<size_t>(expectedLength) >= sizeof(expectedAsset))
      return Result::INVALID_METADATA;
    for (size_t i = 0; i < 64; ++i) expectedAsset[i] = lower(expectedAsset[i]);
    if (std::strcmp(entry.releaseAssetName, expectedAsset) != 0) return Result::INVALID_METADATA;
  }

  if (!contains(entry.compatibleDeviceIds, entry.compatibleDeviceCount, target.deviceId) ||
      !contains(entry.compatibleFirmware, entry.compatibleFirmwareCount, target.firmware))
    return Result::INCOMPATIBLE_TARGET;
  if (!expectedPath(entry.assetPath, entry.category, entry.id, entry.version)) return Result::INVALID_PATH;
  if (!isHex(entry.sha256)) return Result::INVALID_HASH;
  if (!entry.bytes || entry.bytes > maxBytes) return Result::INVALID_SIZE;

  Plan candidate;
  candidate.kind = kind;
  candidate.bytes = static_cast<uint32_t>(entry.bytes);
  candidate.pointSize = entry.pointSize;
  candidate.minPointSize = entry.minPointSize;
  candidate.maxPointSize = entry.maxPointSize;
  candidate.styleMask = entry.styleMask;
  if (!copy(candidate.id, sizeof(candidate.id), entry.id) ||
      !copy(candidate.version, sizeof(candidate.version), entry.version) ||
      !copy(candidate.assetPath, sizeof(candidate.assetPath), entry.assetPath) ||
      !copy(candidate.format, sizeof(candidate.format), entry.format) ||
      (entry.license && !copy(candidate.license, sizeof(candidate.license), entry.license)) ||
      (hasReleaseTag &&
       (!copy(candidate.releaseTag, sizeof(candidate.releaseTag), entry.releaseTag) ||
        !copy(candidate.releaseAssetName, sizeof(candidate.releaseAssetName), entry.releaseAssetName))))
    return Result::INVALID_METADATA;
  for (size_t i = 0; i < 64; ++i) candidate.sha256[i] = lower(entry.sha256[i]);
  candidate.sha256[64] = '\0';
  output = candidate;
  return Result::OK;
}

bool buildReleaseAssetUrl(const Plan& plan, char* output, const size_t capacity) {
  if (!output || !capacity || !safeReleaseTag(plan.releaseTag) || !plan.releaseAssetName[0]) return false;
  const int size = std::snprintf(output, capacity, "https://github.com/toshio2011/folio-nooir/releases/download/%s/%s",
                                 plan.releaseTag, plan.releaseAssetName);
  if (size < 0 || static_cast<size_t>(size) >= capacity) {
    output[0] = '\0';
    return false;
  }
  return true;
}
}  // namespace ResourcePackageBridge

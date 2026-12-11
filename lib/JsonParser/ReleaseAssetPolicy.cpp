#include "ReleaseAssetPolicy.h"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace release_asset_policy {
namespace {

struct ParsedVersion {
  uint32_t major = 0;
  uint32_t minor = 0;
  uint32_t patch = 0;
  const char* prerelease = nullptr;
  size_t prereleaseLength = 0;
  bool hasPrerelease = false;
};

bool parseNumber(const char*& cursor, uint32_t& value) {
  if (!std::isdigit(static_cast<unsigned char>(*cursor))) return false;
  if (*cursor == '0' && std::isdigit(static_cast<unsigned char>(cursor[1]))) return false;
  uint32_t parsed = 0;
  do {
    const uint32_t digit = static_cast<uint32_t>(*cursor - '0');
    if (parsed > (UINT32_MAX - digit) / 10) return false;
    parsed = parsed * 10 + digit;
    ++cursor;
  } while (std::isdigit(static_cast<unsigned char>(*cursor)));
  value = parsed;
  return true;
}

bool validIdentifierTail(const char* cursor) {
  if (*cursor == '\0') return true;
  if (*cursor == '+') {
    ++cursor;
    if (*cursor == '\0') return false;
    bool segmentHasChar = false;
    for (; *cursor; ++cursor) {
      if (std::isalnum(static_cast<unsigned char>(*cursor)) || *cursor == '-') {
        segmentHasChar = true;
      } else if (*cursor == '.' && segmentHasChar) {
        segmentHasChar = false;
      } else {
        return false;
      }
    }
    return segmentHasChar;
  }
  return false;
}

bool validPrereleaseIdentifiers(const char* value, size_t length) {
  size_t start = 0;
  while (start < length) {
    size_t end = start;
    bool numeric = true;
    while (end < length && value[end] != '.') {
      numeric &= std::isdigit(static_cast<unsigned char>(value[end]));
      ++end;
    }
    if (numeric && end - start > 1 && value[start] == '0') return false;
    start = end + 1;
  }
  return true;
}

bool parseVersion(const char* text, ParsedVersion& version) {
  if (!text || !*text) return false;
  const char* cursor = text;
  if (*cursor == 'v') ++cursor;
  if (!parseNumber(cursor, version.major) || *cursor++ != '.' || !parseNumber(cursor, version.minor) ||
      *cursor++ != '.' || !parseNumber(cursor, version.patch)) {
    return false;
  }
  if (*cursor == '-') {
    ++cursor;
    version.prerelease = cursor;
    bool segmentHasChar = false;
    for (; *cursor && *cursor != '+'; ++cursor) {
      if (std::isalnum(static_cast<unsigned char>(*cursor)) || *cursor == '-') {
        segmentHasChar = true;
      } else if (*cursor == '.' && segmentHasChar) {
        segmentHasChar = false;
      } else {
        return false;
      }
    }
    if (!segmentHasChar) return false;
    version.hasPrerelease = true;
    version.prereleaseLength = static_cast<size_t>(cursor - version.prerelease);
    if (!validPrereleaseIdentifiers(version.prerelease, version.prereleaseLength)) return false;
  }
  return validIdentifierTail(cursor);
}

const char* targetFileName(Target target) {
  switch (target) {
    case Target::X3:
    case Target::OriginalX4:
      return "firmware.bin";
    case Target::X4Pro:
      return "firmware-x4pro.bin";
    case Target::X4Classic:
      return "firmware-x4c.bin";
    case Target::Picco:
      return "firmware-picco.bin";
    case Target::Unknown:
      return nullptr;
  }
  return nullptr;
}

int comparePrerelease(const ParsedVersion& left, const ParsedVersion& right) {
  if (!left.hasPrerelease && !right.hasPrerelease) return 0;
  if (!left.hasPrerelease) return 1;
  if (!right.hasPrerelease) return -1;
  size_t leftOffset = 0;
  size_t rightOffset = 0;
  while (leftOffset < left.prereleaseLength && rightOffset < right.prereleaseLength) {
    size_t leftEnd = leftOffset;
    size_t rightEnd = rightOffset;
    while (leftEnd < left.prereleaseLength && left.prerelease[leftEnd] != '.') ++leftEnd;
    while (rightEnd < right.prereleaseLength && right.prerelease[rightEnd] != '.') ++rightEnd;
    const size_t leftLength = leftEnd - leftOffset;
    const size_t rightLength = rightEnd - rightOffset;
    bool leftNumeric = leftLength > 0;
    bool rightNumeric = rightLength > 0;
    for (size_t i = leftOffset; i < leftEnd; ++i) leftNumeric &= std::isdigit(static_cast<unsigned char>(left.prerelease[i]));
    for (size_t i = rightOffset; i < rightEnd; ++i) rightNumeric &= std::isdigit(static_cast<unsigned char>(right.prerelease[i]));
    if (leftNumeric && rightNumeric) {
      if (leftLength != rightLength) return leftLength < rightLength ? -1 : 1;
      const int numeric = std::memcmp(left.prerelease + leftOffset, right.prerelease + rightOffset, leftLength);
      if (numeric != 0) return numeric < 0 ? -1 : 1;
    } else if (leftNumeric != rightNumeric) {
      return leftNumeric ? -1 : 1;
    } else {
      const size_t common = leftLength < rightLength ? leftLength : rightLength;
      const int lexical = std::memcmp(left.prerelease + leftOffset, right.prerelease + rightOffset, common);
      if (lexical != 0) return lexical < 0 ? -1 : 1;
      if (leftLength != rightLength) return leftLength < rightLength ? -1 : 1;
    }
    leftOffset = leftEnd + (leftEnd < left.prereleaseLength ? 1 : 0);
    rightOffset = rightEnd + (rightEnd < right.prereleaseLength ? 1 : 0);
  }
  if (leftOffset == left.prereleaseLength && rightOffset == right.prereleaseLength) return 0;
  return leftOffset == left.prereleaseLength ? -1 : 1;
}

}  // namespace

bool expectedAssetName(const Target target, const char* releaseTag, char* output, const size_t outputSize) {
  if (!output || outputSize == 0) return false;
  output[0] = '\0';
  ParsedVersion version;
  const char* fileName = targetFileName(target);
  if (!fileName || !parseVersion(releaseTag, version)) return false;
  const int written = std::snprintf(output, outputSize, "%s", fileName);
  if (written < 0 || static_cast<size_t>(written) >= outputSize) {
    output[0] = '\0';
    return false;
  }
  return true;
}

const char* assetFileName(const Target target) { return targetFileName(target); }

Target targetForDeviceProfile(const char* profileName) {
  if (!profileName) return Target::Unknown;
  if (std::strcmp(profileName, "xteink_x3") == 0 || std::strcmp(profileName, "xteink_x3_uc8279") == 0)
    return Target::X3;
  if (std::strcmp(profileName, "xteink_x4") == 0) return Target::OriginalX4;
  if (std::strcmp(profileName, "xteink_x4_pro") == 0) return Target::X4Pro;
  if (std::strcmp(profileName, "xteink_x4_classic") == 0) return Target::X4Classic;
  if (std::strcmp(profileName, "picco") == 0) return Target::Picco;
  return Target::Unknown;
}

bool hasValidatedC3OtaPath(const Target target) { return target == Target::X3 || target == Target::OriginalX4; }

Target targetForRuntimeProfile(const bool c3Build, const bool x3Detected, const char* profileName) {
  if (c3Build) return x3Detected ? Target::X3 : Target::OriginalX4;
  return targetForDeviceProfile(profileName);
}

bool canInstallForCurrentTarget(const Target checkedTarget, const Target currentTarget) {
  return checkedTarget != Target::Unknown && checkedTarget == currentTarget && hasValidatedC3OtaPath(checkedTarget);
}

bool permitsLegacyC3Asset(const Target target, const char* releaseTag) {
  if (target != Target::X3 && target != Target::OriginalX4) return false;
  ParsedVersion version;
  if (!parseVersion(releaseTag, version)) return false;
  if (version.major != 1) return version.major < 1;
  if (version.minor != 6) return version.minor < 6;
  return version.patch < 8;
}

bool isNewerVersion(const char* currentVersion, const char* latestVersion) {
  ParsedVersion current;
  ParsedVersion latest;
  if (!parseVersion(currentVersion, current) || !parseVersion(latestVersion, latest)) return false;
  if (latest.major != current.major) return latest.major > current.major;
  if (latest.minor != current.minor) return latest.minor > current.minor;
  if (latest.patch != current.patch) return latest.patch > current.patch;
  return comparePrerelease(latest, current) > 0;
}

bool isTrustedAssetUrl(const char* releaseTag, const char* assetName, const char* url) {
  if (!releaseTag || !assetName || !url) return false;
  char expectedPrefix[640];
  const int written = std::snprintf(expectedPrefix, sizeof(expectedPrefix),
                                    "https://github.com/toshio2011/folio-nooir/releases/download/%s/%s",
                                    releaseTag, assetName);
  return written > 0 && static_cast<size_t>(written) < sizeof(expectedPrefix) && std::strcmp(expectedPrefix, url) == 0;
}

bool parseSha256Digest(const char* digest, char outputHex[65]) {
  if (!digest || !outputHex || std::strncmp(digest, "sha256:", 7) != 0 || std::strlen(digest) != 71) return false;
  for (size_t i = 0; i < 64; ++i) {
    const unsigned char c = static_cast<unsigned char>(digest[i + 7]);
    if (!std::isxdigit(c)) return false;
    outputHex[i] = static_cast<char>(std::tolower(c));
  }
  outputHex[64] = '\0';
  return true;
}

}  // namespace release_asset_policy

#include "ReleaseJsonParser.h"

#include <cstdlib>
#include <cstring>

namespace {

void safeCopy(char* dst, size_t dstSize, const char* src, size_t srcLen) {
  size_t n = srcLen < dstSize - 1 ? srcLen : dstSize - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}

}  // namespace

ReleaseJsonParser::ReleaseJsonParser(const release_asset_policy::Target selectedTarget)
    : parser(JsonCallbacks{this, sOnKey, sOnString, sOnNumber, sOnBool, sOnNull, sOnObjectStart, sOnObjectEnd,
                           sOnArrayStart, sOnArrayEnd}),
      target(selectedTarget) {
  reset();
}

void ReleaseJsonParser::reset() {
  parser.reset();
  position = Position::TOP_LEVEL;
  lastKey = LastKey::NONE;
  depth = 0;
  assetDepth = 0;
  tagName[0] = '\0';
  firmwareAssetName[0] = '\0';
  firmwareUrl[0] = '\0';
  firmwareDigest[0] = '\0';
  firmwareSize = 0;
  tagFound = false;
  firmwareFound = false;
  targetAssetName[0] = '\0';
  targetAssetUrl[0] = '\0';
  targetAssetDigest[0] = '\0';
  targetAssetSize = 0;
  targetAssetSeen = false;
  targetAssetDuplicate = false;
  legacyAssetUrl[0] = '\0';
  legacyAssetDigest[0] = '\0';
  legacyAssetSize = 0;
  legacyAssetSeen = false;
  legacyAssetDuplicate = false;
  currentAssetName[0] = '\0';
  currentAssetUrl[0] = '\0';
  currentAssetDigest[0] = '\0';
  currentAssetSize = 0;
  currentAssetDigest[0] = '\0';
}

void ReleaseJsonParser::feed(const char* data, size_t len) { parser.feed(data, len); }

bool ReleaseJsonParser::foundTag() const { return tagFound; }
bool ReleaseJsonParser::foundFirmware() const { return firmwareFound; }
const char* ReleaseJsonParser::getTagName() const { return tagName; }
const char* ReleaseJsonParser::getFirmwareAssetName() const { return firmwareAssetName; }
const char* ReleaseJsonParser::getFirmwareUrl() const { return firmwareUrl; }
const char* ReleaseJsonParser::getFirmwareDigest() const { return firmwareDigest; }
bool ReleaseJsonParser::isLegacyC3Asset() const { return firmwareFound && strcmp(firmwareAssetName, "firmware.bin") == 0; }
size_t ReleaseJsonParser::getFirmwareSize() const { return firmwareSize; }

void ReleaseJsonParser::commitAsset() {
  const char* suffix = release_asset_policy::assetNameSuffix(target);
  const size_t nameLength = strlen(currentAssetName);
  const size_t suffixLength = suffix ? strlen(suffix) : 0;
  if (suffix && nameLength > suffixLength + 1 && currentAssetName[0] == 'f' &&
      strncmp(currentAssetName, "folio-nooir-", 12) == 0 &&
      currentAssetName[nameLength - suffixLength - 5] == '-' &&
      strncmp(currentAssetName + nameLength - suffixLength - 4, suffix, suffixLength) == 0 &&
      strcmp(currentAssetName + nameLength - 4, ".bin") == 0) {
    if (targetAssetSeen) {
      targetAssetDuplicate = true;
    } else {
      safeCopy(targetAssetName, sizeof(targetAssetName), currentAssetName, nameLength);
      memcpy(targetAssetUrl, currentAssetUrl, sizeof(targetAssetUrl));
      targetAssetSize = currentAssetSize;
      safeCopy(targetAssetDigest, sizeof(targetAssetDigest), currentAssetDigest, strlen(currentAssetDigest));
      targetAssetSeen = true;
    }
  } else if ((target == release_asset_policy::Target::X3 ||
              target == release_asset_policy::Target::OriginalX4) &&
             strcmp(currentAssetName, "firmware.bin") == 0) {
    if (legacyAssetSeen) {
      legacyAssetDuplicate = true;
    } else {
      memcpy(legacyAssetUrl, currentAssetUrl, sizeof(legacyAssetUrl));
      legacyAssetSize = currentAssetSize;
      safeCopy(legacyAssetDigest, sizeof(legacyAssetDigest), currentAssetDigest, strlen(currentAssetDigest));
      legacyAssetSeen = true;
    }
  }
  resolveFirmwareAsset();
  currentAssetName[0] = '\0';
  currentAssetUrl[0] = '\0';
  currentAssetDigest[0] = '\0';
  currentAssetSize = 0;
}

void ReleaseJsonParser::resolveFirmwareAsset() {
  firmwareUrl[0] = '\0';
  firmwareAssetName[0] = '\0';
  firmwareDigest[0] = '\0';
  firmwareSize = 0;
  firmwareFound = false;
  if (!tagFound || targetAssetDuplicate || legacyAssetDuplicate) return;

  char expectedName[sizeof(targetAssetName)];
  if (targetAssetSeen &&
      release_asset_policy::expectedAssetName(target, tagName, expectedName, sizeof(expectedName)) &&
      strcmp(targetAssetName, expectedName) == 0 && targetAssetSize > 0) {
    memcpy(firmwareAssetName, targetAssetName, sizeof(firmwareAssetName));
    memcpy(firmwareUrl, targetAssetUrl, sizeof(firmwareUrl));
    firmwareSize = targetAssetSize;
    safeCopy(firmwareDigest, sizeof(firmwareDigest), targetAssetDigest, strlen(targetAssetDigest));
    firmwareFound = true;
    return;
  }

  if (legacyAssetSeen &&
      release_asset_policy::permitsLegacyC3Asset(target, tagName) && legacyAssetSize > 0) {
    safeCopy(firmwareAssetName, sizeof(firmwareAssetName), "firmware.bin", 12);
    memcpy(firmwareUrl, legacyAssetUrl, sizeof(firmwareUrl));
    firmwareSize = legacyAssetSize;
    safeCopy(firmwareDigest, sizeof(firmwareDigest), legacyAssetDigest, strlen(legacyAssetDigest));
    firmwareFound = true;
  }
}

// -- SAX callbacks (static trampolines) -------------------------------------

void ReleaseJsonParser::sOnKey(void* ctx, const char* key, size_t len) {
  auto* self = static_cast<ReleaseJsonParser*>(ctx);

  switch (self->position) {
    case Position::TOP_LEVEL:
      if (self->depth == 1) {
        if (len == 8 && memcmp(key, "tag_name", 8) == 0)
          self->lastKey = LastKey::TAG_NAME;
        else if (len == 6 && memcmp(key, "assets", 6) == 0)
          self->lastKey = LastKey::ASSETS;
        else
          self->lastKey = LastKey::NONE;
      }
      break;
    case Position::IN_ASSET_OBJECT:
      if (self->assetDepth == 1) {
        if (len == 4 && memcmp(key, "name", 4) == 0)
          self->lastKey = LastKey::ASSET_NAME;
        else if (len == 20 && memcmp(key, "browser_download_url", 20) == 0)
          self->lastKey = LastKey::ASSET_URL;
        else if (len == 4 && memcmp(key, "size", 4) == 0)
          self->lastKey = LastKey::ASSET_SIZE;
        else if (len == 6 && memcmp(key, "digest", 6) == 0)
          self->lastKey = LastKey::ASSET_DIGEST;
        else
          self->lastKey = LastKey::NONE;
      }
      break;
    default:
      break;
  }
}

void ReleaseJsonParser::sOnString(void* ctx, const char* value, size_t len) {
  auto* self = static_cast<ReleaseJsonParser*>(ctx);

  switch (self->lastKey) {
    case LastKey::TAG_NAME:
      if (self->position == Position::TOP_LEVEL && self->depth == 1) {
        safeCopy(self->tagName, sizeof(self->tagName), value, len);
        self->tagFound = true;
        self->resolveFirmwareAsset();
      }
      break;
    case LastKey::ASSET_NAME:
      if (self->position == Position::IN_ASSET_OBJECT && self->assetDepth == 1)
        safeCopy(self->currentAssetName, sizeof(self->currentAssetName), value, len);
      break;
    case LastKey::ASSET_URL:
      if (self->position == Position::IN_ASSET_OBJECT && self->assetDepth == 1)
        safeCopy(self->currentAssetUrl, sizeof(self->currentAssetUrl), value, len);
      break;
    case LastKey::ASSET_DIGEST:
      if (self->position == Position::IN_ASSET_OBJECT && self->assetDepth == 1)
        safeCopy(self->currentAssetDigest, sizeof(self->currentAssetDigest), value, strlen(value));
      break;
    default:
      break;
  }
  self->lastKey = LastKey::NONE;
}

void ReleaseJsonParser::sOnNumber(void* ctx, const char* value, size_t /*len*/) {
  auto* self = static_cast<ReleaseJsonParser*>(ctx);

  if (self->lastKey == LastKey::ASSET_SIZE && self->position == Position::IN_ASSET_OBJECT && self->assetDepth == 1) {
    self->currentAssetSize = static_cast<size_t>(strtoul(value, nullptr, 10));
  }
  self->lastKey = LastKey::NONE;
}

void ReleaseJsonParser::sOnBool(void* ctx, bool /*value*/) {
  static_cast<ReleaseJsonParser*>(ctx)->lastKey = LastKey::NONE;
}

void ReleaseJsonParser::sOnNull(void* ctx) { static_cast<ReleaseJsonParser*>(ctx)->lastKey = LastKey::NONE; }

void ReleaseJsonParser::sOnObjectStart(void* ctx) {
  auto* self = static_cast<ReleaseJsonParser*>(ctx);

  switch (self->position) {
    case Position::TOP_LEVEL:
      self->depth++;
      self->lastKey = LastKey::NONE;
      break;
    case Position::IN_ASSETS_ARRAY:
      self->position = Position::IN_ASSET_OBJECT;
      self->assetDepth = 1;
      self->currentAssetName[0] = '\0';
      self->currentAssetUrl[0] = '\0';
      self->currentAssetDigest[0] = '\0';
      self->currentAssetSize = 0;
      self->currentAssetDigest[0] = '\0';
      self->lastKey = LastKey::NONE;
      break;
    case Position::IN_ASSET_OBJECT:
      self->assetDepth++;
      self->lastKey = LastKey::NONE;
      break;
  }
}

void ReleaseJsonParser::sOnObjectEnd(void* ctx) {
  auto* self = static_cast<ReleaseJsonParser*>(ctx);

  switch (self->position) {
    case Position::TOP_LEVEL:
      if (self->depth > 0) self->depth--;
      break;
    case Position::IN_ASSET_OBJECT:
      self->assetDepth--;
      if (self->assetDepth == 0) {
        self->commitAsset();
        self->position = Position::IN_ASSETS_ARRAY;
      }
      self->lastKey = LastKey::NONE;
      break;
    default:
      break;
  }
}

void ReleaseJsonParser::sOnArrayStart(void* ctx) {
  auto* self = static_cast<ReleaseJsonParser*>(ctx);

  switch (self->position) {
    case Position::TOP_LEVEL:
      if (self->lastKey == LastKey::ASSETS && self->depth == 1) {
        self->position = Position::IN_ASSETS_ARRAY;
      } else {
        self->depth++;
      }
      self->lastKey = LastKey::NONE;
      break;
    case Position::IN_ASSET_OBJECT:
      self->assetDepth++;
      self->lastKey = LastKey::NONE;
      break;
    default:
      break;
  }
}

void ReleaseJsonParser::sOnArrayEnd(void* ctx) {
  auto* self = static_cast<ReleaseJsonParser*>(ctx);

  switch (self->position) {
    case Position::TOP_LEVEL:
      if (self->depth > 0) self->depth--;
      break;
    case Position::IN_ASSETS_ARRAY:
      self->position = Position::TOP_LEVEL;
      break;
    case Position::IN_ASSET_OBJECT:
      self->assetDepth--;
      self->lastKey = LastKey::NONE;
      break;
  }
}

#include "PluginHubManifestReader.h"

#include <string.h>

namespace PluginHubOffline {
namespace {

constexpr uint8_t kNameSeen = 1u << 0;
constexpr uint8_t kTitleSeen = 1u << 1;
constexpr uint8_t kVersionSeen = 1u << 2;
constexpr uint8_t kDisplayRequiredFields = kNameSeen | kVersionSeen;

bool isSpace(const char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

bool isSafePackageId(const char* value) {
  if (!value || value[0] == '\0') return false;
  for (size_t i = 0; value[i] != '\0'; ++i) {
    if (i + 1 >= kIdCapacity) return false;
    const char c = value[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

}  // namespace

ManifestReader::ManifestReader(const char* packageId)
    : parser_({this, onKey, onString, onNumber, onBool, onNull, onObjectStart, onObjectEnd, onArrayStart, onArrayEnd}),
      packageId_{},
      manifestName_{},
      title_{},
      version_{},
      bytesRead_(0),
      depth_(0),
      fieldsSeen_(0),
      field_(Field::None),
      rootSeen_(false),
      rootClosed_(false),
      finished_(false),
      invalid_(false) {
  reset(packageId);
}

bool ManifestReader::reset(const char* packageId) {
  parser_.reset();
  memset(packageId_, 0, sizeof(packageId_));
  memset(manifestName_, 0, sizeof(manifestName_));
  memset(title_, 0, sizeof(title_));
  memset(version_, 0, sizeof(version_));
  bytesRead_ = 0;
  depth_ = 0;
  fieldsSeen_ = 0;
  field_ = Field::None;
  rootSeen_ = false;
  rootClosed_ = false;
  finished_ = false;
  invalid_ = !isSafePackageId(packageId);
  if (!invalid_) memcpy(packageId_, packageId, strlen(packageId) + 1);
  return !invalid_;
}

ManifestReader::Status ManifestReader::feed(const char* data, const size_t length) {
  if (finished_ || invalid_ || (!data && length != 0)) return Status::InvalidManifest;
  if (length > kMaxManifestBytes - bytesRead_) {
    invalid_ = true;
    return Status::ManifestTooLarge;
  }

  for (size_t i = 0; i < length; ++i) {
    const char c = data[i];
    if (!rootSeen_) {
      if (isSpace(c)) continue;
      if (c != '{') {
        invalid_ = true;
        return Status::InvalidManifest;
      }
    } else if (rootClosed_ && !isSpace(c)) {
      invalid_ = true;
      return Status::InvalidManifest;
    }
    parser_.feed(&c, 1);
    if (parser_.hasError() || invalid_) return Status::InvalidManifest;
  }
  bytesRead_ += length;
  return Status::Ready;
}

Result ManifestReader::finish(Catalog& catalog, const SourceKind source, const uint8_t surfaces) {
  const bool displayManifest = source == SourceKind::DisplayManifest;
  const bool requiredFieldsMissing =
      displayManifest && (fieldsSeen_ & kDisplayRequiredFields) != kDisplayRequiredFields;
  const bool mismatchedPackageName = (fieldsSeen_ & kNameSeen) != 0 && strcmp(packageId_, manifestName_) != 0;
  if (finished_ || invalid_ || parser_.hasError() || !rootSeen_ || !rootClosed_ || depth_ != 0 || bytesRead_ == 0 ||
      requiredFieldsMissing || mismatchedPackageName) {
    finished_ = true;
    return Result::InvalidDescriptor;
  }

  const char* displayName = packageId_;
  if ((fieldsSeen_ & kNameSeen) != 0) displayName = manifestName_;
  if ((fieldsSeen_ & kTitleSeen) != 0) displayName = title_;
  const char* version = "0.0.0";
  if ((fieldsSeen_ & kVersionSeen) != 0) version = version_;
  // Catalog::add performs the pinned three-component version validation and
  // bounded ownership copy. The manifest's file list and code remain unread.
  finished_ = true;
  return catalog.add({packageId_, displayName, version, 0, surfaces});
}

ManifestReader* ManifestReader::self(void* context) { return static_cast<ManifestReader*>(context); }

void ManifestReader::onKey(void* context, const char* key, const size_t length) {
  ManifestReader* reader = self(context);
  reader->field_ = Field::None;
  if (reader->depth_ != 1) return;

  uint8_t bit = 0;
  if (length == 4 && memcmp(key, "name", 4) == 0) {
    reader->field_ = Field::Name;
    bit = kNameSeen;
  } else if (length == 5 && memcmp(key, "title", 5) == 0) {
    reader->field_ = Field::Title;
    bit = kTitleSeen;
  } else if (length == 7 && memcmp(key, "version", 7) == 0) {
    reader->field_ = Field::Version;
    bit = kVersionSeen;
  }

  if (bit != 0 && (reader->fieldsSeen_ & bit) != 0) reader->invalid_ = true;
  reader->fieldsSeen_ |= bit;
}

void ManifestReader::onString(void* context, const char* value, const size_t length) {
  self(context)->onScalar(true, value, length);
}

void ManifestReader::onNumber(void* context, const char* /*value*/, const size_t /*length*/) {
  self(context)->onScalar(false, nullptr, 0);
}

void ManifestReader::onBool(void* context, const bool /*value*/) { self(context)->onScalar(false, nullptr, 0); }

void ManifestReader::onNull(void* context) { self(context)->onScalar(false, nullptr, 0); }

void ManifestReader::onObjectStart(void* context) {
  ManifestReader* reader = self(context);
  if (reader->depth_ == 0) {
    if (reader->rootSeen_ || reader->rootClosed_) reader->invalid_ = true;
    reader->rootSeen_ = true;
  } else if (reader->depth_ == 1 && reader->field_ != Field::None) {
    reader->invalid_ = true;
  }
  reader->field_ = Field::None;
  ++reader->depth_;
}

void ManifestReader::onObjectEnd(void* context) {
  ManifestReader* reader = self(context);
  if (reader->depth_ == 1) reader->rootClosed_ = true;
  if (reader->depth_ > 0) --reader->depth_;
}

void ManifestReader::onArrayStart(void* context) {
  ManifestReader* reader = self(context);
  if (reader->depth_ == 0 || (reader->depth_ == 1 && reader->field_ != Field::None)) reader->invalid_ = true;
  reader->field_ = Field::None;
  ++reader->depth_;
}

void ManifestReader::onArrayEnd(void* context) {
  ManifestReader* reader = self(context);
  if (reader->depth_ > 0) --reader->depth_;
}

void ManifestReader::onScalar(const bool isString, const char* value, const size_t length) {
  if (depth_ == 0) {
    invalid_ = true;
    return;
  }
  if (depth_ == 1 && field_ != Field::None) {
    if (!isString) {
      invalid_ = true;
    } else {
      char* destination = nullptr;
      size_t capacity = 0;
      switch (field_) {
        case Field::Name:
          destination = manifestName_;
          capacity = sizeof(manifestName_);
          break;
        case Field::Title:
          destination = title_;
          capacity = sizeof(title_);
          break;
        case Field::Version:
          destination = version_;
          capacity = sizeof(version_);
          break;
        case Field::None:
          break;
      }
      if (destination && !copyField(destination, capacity, value, length)) invalid_ = true;
    }
  }
  field_ = Field::None;
}

bool ManifestReader::copyField(char* destination, const size_t capacity, const char* value, const size_t length) {
  if (!destination || !value || length == 0 || length >= capacity) return false;
  for (size_t i = 0; i < length; ++i) {
    const uint8_t c = static_cast<uint8_t>(value[i]);
    if (c < 0x20 || c == 0x7f) return false;
  }
  memcpy(destination, value, length);
  destination[length] = '\0';
  return true;
}

}  // namespace PluginHubOffline

#include "PluginHubOffline.h"

#include <string.h>

namespace PluginHubOffline {
namespace {

bool isIdentifierCharacter(const unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
}

bool isVersionCharacter(const unsigned char c) { return (c >= '0' && c <= '9') || c == '.'; }

bool isManifestVersion(const char* value, const size_t length) {
  size_t offset = 0;
  for (size_t component = 0; component < 3; ++component) {
    if (component > 0 && (offset >= length || value[offset++] != '.')) return false;
    if (offset >= length || value[offset] < '0' || value[offset] > '9') return false;
    uint64_t number = 0;
    for (; offset < length && value[offset] >= '0' && value[offset] <= '9'; ++offset) {
      number = number * 10 + static_cast<uint64_t>(value[offset] - '0');
      if (number > UINT32_MAX) return false;
    }
  }
  return offset == length;
}

bool copyBounded(char* destination, const size_t capacity, const char* source, const bool identifier,
                 const bool version) {
  if (!destination || capacity == 0 || !source || source[0] == '\0') return false;
  size_t length = 0;
  while (source[length] != '\0') {
    const unsigned char c = static_cast<unsigned char>(source[length]);
    if (length + 1 >= capacity || c < 0x20 || c == 0x7f) return false;
    if (identifier && !isIdentifierCharacter(c)) return false;
    if (version && !isVersionCharacter(c)) return false;
    ++length;
  }
  if (version && !isManifestVersion(source, length)) return false;
  memcpy(destination, source, length + 1);
  return true;
}

}  // namespace

Catalog::Catalog() : entries_{}, size_(0) {}

Result Catalog::add(const DescriptorView& descriptor) {
  Descriptor candidate{};
  if (!copyBounded(candidate.id, sizeof(candidate.id), descriptor.id, true, false) ||
      !copyBounded(candidate.name, sizeof(candidate.name), descriptor.name, false, false) ||
      !copyBounded(candidate.version, sizeof(candidate.version), descriptor.version, false, true) ||
      (descriptor.declaredCapabilities & ~kKnownCapabilities) != 0) {
    return Result::InvalidDescriptor;
  }
  if (find(candidate.id)) return Result::DuplicateId;
  if (size_ >= kMaxEntries) return Result::CatalogFull;
  candidate.declaredCapabilities = descriptor.declaredCapabilities;
  candidate.surfaces = descriptor.surfaces;
  entries_[size_++] = candidate;
  return Result::Ok;
}

void Catalog::clear() {
  memset(entries_, 0, sizeof(entries_));
  size_ = 0;
}

const Descriptor* Catalog::at(const size_t index) const { return index < size_ ? &entries_[index] : nullptr; }

const Descriptor* Catalog::find(const char* id) const {
  if (!id || id[0] == '\0') return nullptr;
  for (size_t i = 0; i < size_; ++i) {
    if (strcmp(entries_[i].id, id) == 0) return &entries_[i];
  }
  return nullptr;
}


bool validPermissionGrant(const uint32_t declaredCapabilities, const PermissionGrantV1& grant) {
  return (declaredCapabilities & ~kKnownCapabilities) == 0 &&
         (grant.grantedCapabilities & ~kKnownCapabilities) == 0 &&
         (grant.grantedCapabilities & ~declaredCapabilities) == 0;
}

bool authorizeReaderMetadata(const uint32_t declaredCapabilities, const PermissionGrantV1& grant) {
  return validPermissionGrant(declaredCapabilities, grant) &&
         (grant.grantedCapabilities & ReaderMetadataRead) != 0;
}

bool authorizeReaderProgressEvents(const uint32_t declaredCapabilities, const PermissionGrantV1& grant) {
  return validPermissionGrant(declaredCapabilities, grant) &&
         (grant.grantedCapabilities & ReaderProgressEventsV1) != 0;
}

bool validReaderEvent(const ReaderEventV1& event) {
  if (event.schema != 1 || event.type != ReaderEventTypeV1::Progress || !event.bookId[0]) return false;
  size_t length = 0;
  for (; length < sizeof(event.bookId) && event.bookId[length]; ++length) {
    const char c = event.bookId[length];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == '-')) return false;
  }
  return length < sizeof(event.bookId) && event.totalPages != 0 && event.currentPage <= event.totalPages;
}

Result RuntimePolicy::setEnabled(const Catalog& catalog, const char* id, const bool enabled) const {
  if (!catalog.find(id)) return Result::NotFound;
  (void)enabled;
  return Result::DisabledByPolicy;
}

Result RuntimePolicy::install(const char* id) const {
  (void)id;
  return Result::Unavailable;
}

Result RuntimePolicy::update(const char* id) const {
  (void)id;
  return Result::Unavailable;
}

Result RuntimePolicy::remove(const char* id) const {
  (void)id;
  return Result::Unavailable;
}

Result RuntimePolicy::dispatchReaderEvent(const char* id, const uint16_t eventId, const uint8_t version) const {
  (void)id;
  (void)eventId;
  (void)version;
  return Result::DisabledByPolicy;
}

}  // namespace PluginHubOffline

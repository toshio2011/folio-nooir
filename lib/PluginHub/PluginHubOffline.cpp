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
    const size_t start = offset;
    while (offset < length && value[offset] >= '0' && value[offset] <= '9') ++offset;
    if (offset == start || (offset - start > 1 && value[start] == '0')) return false;
    if (component < 2) {
      if (offset >= length || value[offset] != '.') return false;
      ++offset;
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

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace PluginHubOffline {

// 1.6.8 exposes only a bounded, in-memory catalog contract. It does not load,
// install, update, remove, or execute plugin packages.
constexpr size_t kMaxEntries = 8;
constexpr size_t kIdCapacity = 25;
constexpr size_t kNameCapacity = 41;
constexpr size_t kVersionCapacity = 21;

enum Capability : uint32_t {
  ReaderMetadataRead = 1u << 0,
  ReaderProgressEventsV1 = 1u << 1,
};
constexpr uint32_t kKnownCapabilities = ReaderMetadataRead | ReaderProgressEventsV1;

// Capability declarations are requests only. The companion host must receive
// an explicit per-plugin grant; firmware does not embed a JavaScript engine.
struct PermissionGrantV1 {
  uint32_t grantedCapabilities = 0;
  uint8_t catalogSha256[32]{};
  bool digestBound = false;
};

enum class ReaderEventTypeV1 : uint8_t { Progress = 1 };
struct ReaderEventV1 {
  uint8_t schema = 1;
  ReaderEventTypeV1 type = ReaderEventTypeV1::Progress;
  char bookId[65]{};
  uint32_t currentPage = 0;
  uint32_t totalPages = 0;
};

bool validPermissionGrant(uint32_t declaredCapabilities, const PermissionGrantV1& grant);
bool authorizeReaderMetadata(uint32_t declaredCapabilities, const PermissionGrantV1& grant);
bool authorizeReaderProgressEvents(uint32_t declaredCapabilities, const PermissionGrantV1& grant);
bool validReaderEvent(const ReaderEventV1& event);

enum Surface : uint8_t {
  BrowserPlugin = 1u << 0,
  DeviceManifest = 1u << 1,
  DisplayManifest = 1u << 2,
};

enum class Result : uint8_t {
  Ok,
  InvalidDescriptor,
  DuplicateId,
  CatalogFull,
  NotFound,
  DisabledByPolicy,
  Unavailable,
};

struct DescriptorView {
  const char* id;
  const char* name;
  const char* version;
  uint32_t declaredCapabilities;
  uint8_t surfaces = 0;
};

// Fixed-size owned display metadata. Keep a catalog in static or activity-owned
// storage; do not place the whole catalog on a device task's stack.
struct Descriptor {
  char id[kIdCapacity];
  char name[kNameCapacity];
  char version[kVersionCapacity];
  uint32_t declaredCapabilities;
  uint8_t surfaces;
};

class Catalog {
 public:
  Catalog();

  // Adds metadata only. Callers must not infer package verification or trust
  // from catalog membership.
  Result add(const DescriptorView& descriptor);
  void clear();
  size_t size() const { return size_; }
  const Descriptor* at(size_t index) const;
  const Descriptor* find(const char* id) const;

 private:
  Descriptor entries_[kMaxEntries];
  size_t size_;
};

// All executable and mutating plugin actions fail closed for 1.6.8. This
// boundary deliberately has no URL, filesystem, network, or code-loader API.
class RuntimePolicy {
 public:
  static constexpr bool remoteInstallEnabled() { return false; }
  static constexpr bool packageMutationEnabled() { return false; }
  static constexpr bool executionEnabled() { return false; }
  static constexpr bool eventDispatchEnabled() { return false; }

  Result setEnabled(const Catalog& catalog, const char* id, bool enabled) const;
  Result install(const char* id) const;
  Result update(const char* id) const;
  Result remove(const char* id) const;
  Result dispatchReaderEvent(const char* id, uint16_t eventId, uint8_t version) const;
};

}  // namespace PluginHubOffline

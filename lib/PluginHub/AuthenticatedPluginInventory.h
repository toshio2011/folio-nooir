#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "PluginHubOffline.h"

namespace PluginHubOffline {

constexpr size_t kMaxAuthenticatedInventoryFiles = 64;
constexpr size_t kInventoryIdCapacity = 25;
constexpr size_t kInventoryVersionCapacity = 32;

enum class InventorySource : uint8_t { NooirRelease = 1, CrossPointHub = 2 };
enum class InventoryLookup : uint8_t { Verified, NotFound, Incompatible, Untrusted, Unavailable };

struct InventoryFileView {
  const char* name;
  uint32_t bytes;
  const uint8_t* sha256;
};

// The provider owns this view and all pointed-to storage until its next call.
// It must only return a non-null view with InventoryLookup::Verified, after
// authenticating the source catalog, enforcing that source's exact HTTPS host
// and redirect policy, and filtering device/firmware compatibility. Package
// hashes are external inventory, never values read from the package.
struct AuthenticatedPluginInventoryView {
  const char* id;
  const char* version;
  InventorySource source;
  const char* catalogUrl;
  const char* packageUrl;
  uint64_t catalogSequence;
  const uint8_t* catalogSha256;
  const InventoryFileView* files;
  size_t fileCount;
  uint32_t declaredCapabilities;
};

class AuthenticatedPluginInventoryProvider {
 public:
  virtual ~AuthenticatedPluginInventoryProvider() = default;
  virtual InventoryLookup resolve(const char* id, const char* deviceId, const char* firmwareId,
                                  const AuthenticatedPluginInventoryView*& output) = 0;
};

inline bool validInventoryUrl(const char* url) {
  if (!url || std::strncmp(url, "https://", 8) != 0) return false;
  const char* authority = url + 8;
  const char* end = authority;
  for (; *end && *end != '/' && *end != '?' && *end != '#'; ++end) {
    const unsigned char c = static_cast<unsigned char>(*end);
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' ||
          c == ':' || c == '[' || c == ']'))
      return false;
  }
  if (end == authority || authority[0] == '.' || end[-1] == '.' || std::strchr(url, '#')) return false;
  return true;
}

inline bool validInventoryFileName(const char* name) {
  if (!name || !*name) return false;
  size_t length = 0;
  for (; name[length]; ++length) {
    const char c = name[length];
    if (length >= 127 || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                           c == '_' || c == '.'))
      return false;
  }
  return name[length - 1] != '.';
}

inline bool sameInventoryNameCaseInsensitive(const char* left, const char* right) {
  if (!left || !right) return false;
  while (*left && *right) {
    char a = *left++, b = *right++;
    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + ('a' - 'A'));
    if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + ('a' - 'A'));
    if (a != b) return false;
  }
  return *left == '\0' && *right == '\0';
}

inline bool validAuthenticatedInventory(const AuthenticatedPluginInventoryView& view) {
  if (!view.id || !*view.id || std::strlen(view.id) >= kInventoryIdCapacity || !view.version || !*view.version ||
      std::strlen(view.version) >= kInventoryVersionCapacity ||
      (view.source != InventorySource::NooirRelease && view.source != InventorySource::CrossPointHub) ||
      !validInventoryUrl(view.catalogUrl) || !validInventoryUrl(view.packageUrl) || !view.catalogSequence ||
      !view.catalogSha256 || !view.files || !view.fileCount || view.fileCount > kMaxAuthenticatedInventoryFiles)
    return false;
  if (view.declaredCapabilities & ~kKnownCapabilities) return false;
  for (size_t i = 0; i < view.fileCount; ++i) {
    const InventoryFileView& file = view.files[i];
    if (!validInventoryFileName(file.name) || !file.bytes || !file.sha256) return false;
    for (size_t j = 0; j < i; ++j)
      if (sameInventoryNameCaseInsensitive(file.name, view.files[j].name)) return false;
  }
  return true;
}

// Adapter helper for PR #84's InventoryAuthorizer. Spec is the existing
// VerifiedFileSpec shape (name, bytes, sha256[32]); no second inventory copy is
// needed, and the comparison is exact before LocalInstallService can copy files.
template <typename Spec>
inline bool matchesInstallRequest(const AuthenticatedPluginInventoryView& view, const char* id, const char* version,
                                  const Spec* requested, const size_t requestedCount) {
  if (!validAuthenticatedInventory(view) || !id || !version || !requested || requestedCount != view.fileCount ||
      std::strcmp(view.id, id) != 0 || std::strcmp(view.version, version) != 0)
    return false;
  for (size_t i = 0; i < requestedCount; ++i) {
    if (!requested[i].name || std::strcmp(view.files[i].name, requested[i].name) != 0 ||
        view.files[i].bytes != requested[i].bytes || std::memcmp(view.files[i].sha256, requested[i].sha256, 32) != 0)
      return false;
  }
  return true;
}

}  // namespace PluginHubOffline

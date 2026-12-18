#include "PluginPackageVerifier.h"

#include <HalStorage.h>
#include <string.h>

#include <memory>
#include <new>

#include "PluginHubManifestReader.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/sha256.h>
#else
#include <openssl/evp.h>
#endif

namespace PluginHubOffline {
namespace {

bool safeName(const char* name) {
  if (!name || !*name || name[0] == '.') return false;
  size_t length = 0;
  for (; name[length]; ++length) {
    if (length >= PluginPackageVerifier::kMaxNameBytes) return false;
    const char c = name[length];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
        c == '.') {
      continue;
    }
    return false;
  }
  return name[length - 1] != '.';
}

char lowerAscii(const char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c; }

bool sameFatName(const char* a, const char* b) {
  while (*a && *b && lowerAscii(*a) == lowerAscii(*b)) {
    ++a;
    ++b;
  }
  return *a == '\0' && *b == '\0';
}

class Sha256 {
 public:
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  Sha256() { mbedtls_sha256_init(&ctx_); }
  ~Sha256() { mbedtls_sha256_free(&ctx_); }
  bool start() { return mbedtls_sha256_starts(&ctx_, 0) == 0; }
  bool update(const uint8_t* data, size_t count) { return mbedtls_sha256_update(&ctx_, data, count) == 0; }
  bool finish(uint8_t* digest) { return mbedtls_sha256_finish(&ctx_, digest) == 0; }

 private:
  mbedtls_sha256_context ctx_;
#else
  Sha256() : ctx_(EVP_MD_CTX_new()) {}
  ~Sha256() { EVP_MD_CTX_free(ctx_); }
  bool start() { return ctx_ && EVP_DigestInit_ex(ctx_, EVP_sha256(), nullptr) == 1; }
  bool update(const uint8_t* data, size_t count) { return EVP_DigestUpdate(ctx_, data, count) == 1; }
  bool finish(uint8_t* digest) {
    unsigned length = 0;
    return EVP_DigestFinal_ex(ctx_, digest, &length) == 1 && length == 32;
  }

 private:
  EVP_MD_CTX* ctx_;
#endif
};

bool verifyFile(HalFile& file, const VerifiedFileSpec& spec, ManifestReader* manifest) {
  if (file.isDirectory() || file.fileSize64() != spec.bytes) return false;
  Sha256 hash;
  if (!hash.start()) return false;
  uint8_t buffer[512];
  uint32_t remaining = spec.bytes;
  while (remaining) {
    const size_t want = remaining < sizeof(buffer) ? remaining : sizeof(buffer);
    const int count = file.read(buffer, want);
    if (count <= 0 || static_cast<size_t>(count) > want || !hash.update(buffer, static_cast<size_t>(count)))
      return false;
    if (manifest && manifest->feed(reinterpret_cast<const char*>(buffer), static_cast<size_t>(count)) !=
                        ManifestReader::Status::Ready)
      return false;
    remaining -= static_cast<uint32_t>(count);
  }
  uint8_t digest[32];
  return !file.hasError() && file.fileSize64() == spec.bytes && hash.finish(digest) &&
         memcmp(digest, spec.sha256, sizeof(digest)) == 0;
}

}  // namespace

PluginPackageVerifier::PluginPackageVerifier(HalStorage& storage, const char* id, const char* expectedVersion,
                                             const VerifiedFileSpec* files, const size_t count)
    : storage_(storage), files_(files), count_(count) {
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  if (!BundleTransaction::pathsFor(id, live_, stage_, backup, journal) || !expectedVersion) return;
  // Reuse the established catalog version/ID validation without putting a
  // full Catalog or streaming parser on the caller's small device stack.
  auto catalog = std::unique_ptr<Catalog>(new (std::nothrow) Catalog());
  if (!catalog || catalog->add({id, id, expectedVersion, 0}) != Result::Ok) return;
  const auto* descriptor = catalog->at(0);
  memcpy(id_, descriptor->id, sizeof(id_));
  memcpy(version_, descriptor->version, sizeof(version_));
  valid_ = validateInventory();
}

bool PluginPackageVerifier::validateInventory() const {
  if (!files_ || count_ == 0 || count_ > kMaxFiles) return false;
  uint32_t total = 0;
  bool runtime = false;
  static const char* const controlNames[] = {"manifest.json", "device.json", "plugin.js"};
  for (size_t i = 0; i < count_; ++i) {
    const auto& spec = files_[i];
    if (!safeName(spec.name) || spec.bytes > kMaxPackageBytes - total) return false;
    for (const char* controlName : controlNames) {
      if (sameFatName(spec.name, controlName) && strcmp(spec.name, controlName) != 0) return false;
    }
    total += spec.bytes;
    for (size_t j = 0; j < i; ++j) {
      if (sameFatName(spec.name, files_[j].name)) return false;
    }
    if (strcmp(spec.name, "manifest.json") == 0) {
      if (!spec.bytes || spec.bytes > ManifestReader::kMaxManifestBytes) return false;
    }
    if (strcmp(spec.name, "device.json") == 0 || strcmp(spec.name, "plugin.js") == 0) {
      if (!spec.bytes) return false;
      runtime = true;
    }
  }
  return runtime;
}

bool PluginPackageVerifier::matchesBytes(const VerifiedFileSpec& spec, const uint8_t* bytes, size_t size) {
  if (!bytes || size != spec.bytes) return false;
  Sha256 hash;
  uint8_t digest[32];
  return hash.start() && hash.update(bytes, size) && hash.finish(digest) &&
         memcmp(digest, spec.sha256, sizeof(digest)) == 0;
}

bool PluginPackageVerifier::verify(const char* directory) {
  if (!valid_ || !validateInventory() || !directory ||
      (strcmp(directory, live_) != 0 && strcmp(directory, stage_) != 0) || !storage_.ready())
    return false;
  bool hasManifest = false;
  for (size_t i = 0; i < count_; ++i) {
    if (strcmp(files_[i].name, "manifest.json") == 0) hasManifest = true;
  }
  auto manifest = hasManifest ? std::unique_ptr<ManifestReader>(new (std::nothrow) ManifestReader(id_)) : nullptr;
  auto catalog = hasManifest ? std::unique_ptr<Catalog>(new (std::nothrow) Catalog()) : nullptr;
  if (hasManifest && (!manifest || !catalog)) return false;
  auto dir = storage_.open(directory);
  if (!dir || !dir.isDirectory()) return false;

  uint64_t seen = 0;
  size_t matched = 0;
  bool ok = true;
  while (true) {
    auto file = dir.openNextFile();
    if (!file) break;
    char name[kMaxNameBytes + 1]{};
    const size_t length = file.getName(name, sizeof(name));
    size_t index = 0;
    if (length == 0 || length >= sizeof(name) || !safeName(name) || file.isDirectory()) {
      ok = false;
    } else {
      while (index < count_ && strcmp(name, files_[index].name) != 0) ++index;
      if (index == count_ || (seen & (uint64_t{1} << index)) ||
          !verifyFile(file, files_[index], strcmp(name, "manifest.json") == 0 ? manifest.get() : nullptr)) {
        ok = false;
      } else {
        seen |= uint64_t{1} << index;
        ++matched;
      }
    }
    const bool closed = file.close();
    if (!ok || !closed) {
      ok = false;
      break;
    }
  }
  const bool cleanIteration = !dir.hasError();
  const bool closed = dir.close();
  if (!ok || !cleanIteration || !closed || matched != count_) return false;
  if (!manifest) return true;
  if (manifest->finish(*catalog) != Result::Ok) return false;
  const auto* descriptor = catalog->at(0);
  return descriptor && strcmp(descriptor->version, version_) == 0;
}

bool PluginPackageVerifier::callback(void* context, const char* directory) {
  return context && static_cast<PluginPackageVerifier*>(context)->verify(directory);
}

}  // namespace PluginHubOffline

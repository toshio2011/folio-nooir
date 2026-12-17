#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

#include "AuthenticatedResourceInstall.h"

using namespace ResourceDownload;

namespace {
class AllowAuthorizer final : public Authorizer {
 public:
  bool authorize(const Request&) override { return true; }
};

class PayloadTransport final : public Transport {
 public:
  bool fetch(const Request&, ChunkCallback onChunk, void* context, bool*) override {
    static constexpr uint8_t payload[] = {'a', 'b', 'c'};
    return onChunk(context, payload, sizeof(payload));
  }
};

class MemoryStage final : public StageStore {
 public:
  bool begin(const char*, const char*, char* path, size_t capacity) override {
    if (!path || capacity < 8) return false;
    std::strcpy(path, "/stage");
    active = true;
    return true;
  }
  bool write(const uint8_t* bytes, size_t length) override {
    if (!active || (!bytes && length)) return false;
    data.append(reinterpret_cast<const char*>(bytes), length);
    return true;
  }
  bool finish() override { return active; }
  bool remove(const char*) override {
    active = false;
    data.clear();
    return true;
  }
  bool recoverIncompleteTransfers() { return true; }
  bool recoverIncomplete() override { return recoverIncompleteTransfers(); }
  bool active = false;
  std::string data;
};

class KnownSha256 final : public Digest {
 public:
  bool begin() override { return true; }
  bool update(const uint8_t*, size_t) override { return true; }
  bool finish(char output[65]) override {
    std::strcpy(output, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    return true;
  }
};

class CaptureInstaller final : public VerifiedResourceInstall::BoundInstallerDispatcher {
 public:
  void bind(const AssetCatalog::Catalog& catalog, const AssetCatalog::Entry& entry, bool* cancel) override {
    boundCatalog = &catalog;
    boundEntry = &entry;
    boundCancel = cancel;
    ++bindCalls;
  }
  void clearBinding() override {
    boundCatalog = nullptr;
    boundEntry = nullptr;
    boundCancel = nullptr;
    ++clearCalls;
  }
  bool shouldContinue() const override { return true; }
  bool install(Kind kind, const char* id, const char* version, const char* path) override {
    installed = true;
    installedKind = kind;
    installedId = id;
    installedVersion = version;
    installedPath = path;
    return true;
  }
  const AssetCatalog::Catalog* boundCatalog = nullptr;
  const AssetCatalog::Entry* boundEntry = nullptr;
  unsigned bindCalls = 0;
  unsigned clearCalls = 0;
  bool* boundCancel = nullptr;
  bool installed = false;
  Kind installedKind = Kind::Language;
  std::string installedId;
  std::string installedVersion;
  std::string installedPath;
};

void reportProgress(void* context, const uint32_t received, const uint32_t total) {
  auto* calls = static_cast<unsigned*>(context);
  assert(calls && received == 3 && total == 3);
  ++*calls;
}

void testAuthenticatedSelectionUsesTheSharedPipeline() {
  AllowAuthorizer authorizer;
  PayloadTransport transport;
  MemoryStage stage;
  KnownSha256 digest;
  CaptureInstaller installer;
  Pipeline pipeline(authorizer, transport, stage, digest, installer);

  AssetCatalog::Catalog catalog{};
  catalog.kind = AssetCatalog::Kind::Translation;
  catalog.channel = AssetCatalog::Channel::Stable;
  catalog.schema = 2;
  std::memset(catalog.revision, 'a', 40);
  catalog.revision[40] = 0;
  std::strcpy(catalog.firmware, "1.6.8-dev");
  catalog.count = 1;
  auto& entry = catalog.entries[0];
  std::strcpy(entry.code, "en");
  std::strcpy(entry.name, "English");
  std::strcpy(entry.version, "1.2.3");
  std::strcpy(entry.assetFormat, "yaml-v1");
  std::strcpy(entry.license, "OFL-1.1");
  std::strcpy(entry.sha256, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  entry.bytes = 3;
  entry.devices = AssetCatalog::DEVICE_X3;

  VerifiedResourceInstall::Context context{&pipeline, "en", "x3", "1.6.8-dev", nullptr, &installer};
  unsigned progressCalls = 0;
  context.progress = reportProgress;
  context.progressContext = &progressCalls;
  assert(VerifiedResourceInstall::publishSelectedEntry(catalog, &context));
  assert(progressCalls == 1);
  assert(context.lastResult == Result::Installed);
  assert(installer.installed);
  assert(installer.installedKind == Kind::Language);
  assert(installer.installedId == "en");
  assert(installer.installedVersion == "1.2.3");
  assert(installer.installedPath == "/stage");
  assert(installer.bindCalls == 1 && installer.clearCalls == 1);
  assert(installer.boundCatalog == nullptr && installer.boundEntry == nullptr && installer.boundCancel == nullptr);
  assert(!stage.active && stage.data.empty());
}
}  // namespace

int main() {
  testAuthenticatedSelectionUsesTheSharedPipeline();
  std::puts("PASS: authenticated resource selection is bound to staged install");
  return 0;
}

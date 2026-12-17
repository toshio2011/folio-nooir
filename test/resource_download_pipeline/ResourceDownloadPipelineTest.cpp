#include "AuthenticatedResourceInstall.h"
#include "AssetCatalog.h"
#include "ResourceDownloadPipeline.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace ResourceDownload;

namespace {
struct FakeAuthorizer final : Authorizer {
  bool allowed = true;
  int calls = 0;
  bool authorize(const Request&) override {
    ++calls;
    return allowed;
  }
};

struct FakeTransport final : Transport {
  enum class Mode { Success, Fail, CancelAfterFirstChunk } mode = Mode::Success;
  int calls = 0;
  std::vector<uint8_t> payload{'a', 'b', 'c', 'd'};
  bool fetch(const Request&, ChunkCallback callback, void* context, bool* cancel) override {
    ++calls;
    if (mode == Mode::Fail) return false;
    if (mode == Mode::CancelAfterFirstChunk) {
      if (!callback(context, payload.data(), 2)) return false;
      if (cancel) *cancel = true;
      return !callback(context, payload.data() + 2, 2);
    }
    for (size_t offset = 0; offset < payload.size(); offset += 2) {
      const size_t length = payload.size() - offset < 2 ? payload.size() - offset : 2;
      if (!callback(context, payload.data() + offset, length)) return false;
    }
    return true;
  }
};

struct FakeStore final : StageStore {
  bool beginOk = true;
  bool writeOk = true;
  bool finishOk = true;
  bool removeOk = true;
  bool recoverOk = true;
  bool began = false;
  bool finished = false;
  bool removed = false;
  int recoverCalls = 0;
  std::string bytes;
  std::string path;
  bool begin(const char* id, const char* sha, char* output, size_t capacity) override {
    began = true;
    if (!beginOk || std::snprintf(output, capacity, "/stage/%s-%s.part", id, sha) >= static_cast<int>(capacity))
      return false;
    path = output;
    return true;
  }
  bool write(const uint8_t* data, size_t length) override {
    if (!writeOk) return false;
    bytes.append(reinterpret_cast<const char*>(data), length);
    return true;
  }
  bool finish() override {
    finished = true;
    return finishOk;
  }
  bool remove(const char* pathToRemove) override {
    removed = pathToRemove && path == pathToRemove;
    bytes.clear();
    return removed && removeOk;
  }
  bool recoverIncomplete() override {
    ++recoverCalls;
    return recoverOk;
  }
};

struct FakeDigest final : Digest {
  bool ok = true;
  bool mismatch = false;
  std::string bytes;
  bool begin() override {
    bytes.clear();
    return ok;
  }
  bool update(const uint8_t* data, size_t length) override {
    if (!ok) return false;
    bytes.append(reinterpret_cast<const char*>(data), length);
    return true;
  }
  bool finish(char hex[65]) override {
    if (!ok || !hex) return false;
    std::memset(hex, mismatch ? 'b' : 'a', 64);
    hex[64] = '\0';
    return true;
  }
};

struct FakeDispatcher final : InstallerDispatcher {
  bool accept = true;
  int calls = 0;
  Kind kind = Kind::Language;
  std::string id;
  std::string version;
  std::string path;
  bool install(Kind receivedKind, const char* receivedId, const char* receivedVersion, const char* stagedPath) override {
    ++calls;
    kind = receivedKind;
    id = receivedId;
    version = receivedVersion;
    path = stagedPath;
    return accept;
  }
};

struct RouteCapture {
  int calls = 0;
  std::string id;
  std::string path;
};

bool captureRoute(void* context, const char* id, const char*, const char* path) {
  auto* capture = static_cast<RouteCapture*>(context);
  ++capture->calls;
  capture->id = id;
  capture->path = path;
  return true;
}

int assertions = 0;
#define CHECK(expr)                 \
  do {                              \
    ++assertions;                   \
    if (!(expr)) return __LINE__;   \
  } while (false)

Request request(Kind kind = Kind::Dictionary) {
  static const char* hosts[] = {"resources.folionoir.example"};
  static const char sha[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  return {kind, "english-basic", "1.2.3", "https://resources.folionoir.example/pkg.zip", sha, 4, hosts, 1};
}

int testHappyPathAndAllCategoryDispatch() {
  for (const Kind kind : {Kind::BitmapFont, Kind::NativeFont, Kind::Language, Kind::Hyphenation, Kind::Dictionary}) {
    FakeAuthorizer auth;
    FakeTransport transport;
    FakeStore store;
    FakeDigest digest;
    FakeDispatcher dispatcher;
    const Request r = request(kind);
    Pipeline pipeline(auth, transport, store, digest, dispatcher);
    CHECK(pipeline.install(r) == Result::Installed);
    CHECK(auth.calls == 1 && transport.calls == 1);
    CHECK(store.finished && store.removed);
    CHECK(dispatcher.calls == 1 && dispatcher.kind == kind);
    CHECK(dispatcher.id == "english-basic" && dispatcher.version == "1.2.3");
    CHECK(dispatcher.path == store.path);
    CHECK(store.bytes.empty());
  }
  return 0;
}

int testAuthorizationAndMetadataGateBeforeNetworkOrStorage() {
  FakeAuthorizer auth;
  auth.allowed = false;
  FakeTransport transport;
  FakeStore store;
  FakeDigest digest;
  FakeDispatcher dispatcher;
  Pipeline pipeline(auth, transport, store, digest, dispatcher);
  Request r = request();
  CHECK(pipeline.install(r) == Result::Unauthorized);
  CHECK(transport.calls == 0 && !store.began && dispatcher.calls == 0);
  r.url = "http://resources.folionoir.example/pkg.zip";
  auth.allowed = true;
  CHECK(pipeline.install(r) == Result::InvalidMetadata);
  CHECK(transport.calls == 0 && !store.began);
  r = request(Kind::Language);
  r.bytes = Pipeline::maxBytes(Kind::Language) + 1;
  CHECK(pipeline.install(r) == Result::UnsupportedSize);
  CHECK(transport.calls == 0 && !store.began);
  return 0;
}

int testSizeHashCancellationNetworkAndInstallerFailuresCleanStage() {
  {
    FakeAuthorizer auth; FakeTransport t; FakeStore s; FakeDigest d; FakeDispatcher i;
    t.payload.push_back('x');
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::SizeMismatch);
    CHECK(s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth; FakeTransport t; FakeStore s; FakeDigest d; FakeDispatcher i;
    d.mismatch = true;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::DigestMismatch);
    CHECK(s.finished && s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth; FakeTransport t; FakeStore s; FakeDigest d; FakeDispatcher i;
    t.mode = FakeTransport::Mode::CancelAfterFirstChunk;
    bool cancel = false;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request(), &cancel) == Result::Canceled);
    CHECK(s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth; FakeTransport t; FakeStore s; FakeDigest d; FakeDispatcher i;
    t.mode = FakeTransport::Mode::Fail;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::NetworkError);
    CHECK(s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth; FakeTransport t; FakeStore s; FakeDigest d; FakeDispatcher i;
    i.accept = false;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::InstallerRejected);
    CHECK(s.removed && i.calls == 1);
  }
  {
    FakeAuthorizer auth; FakeTransport t; FakeStore s; FakeDigest d; FakeDispatcher i;
    s.removeOk = false;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::CleanupError);
  }
  return 0;
}

int testRecoverAndStorageFailures() {
  FakeAuthorizer auth; FakeTransport t; FakeStore s; FakeDigest d; FakeDispatcher i;
  Pipeline p(auth, t, s, d, i);
  CHECK(p.recoverInterruptedTransfers());
  CHECK(s.recoverCalls == 1);
  s.beginOk = false;
  CHECK(p.install(request()) == Result::StorageError);
  CHECK(s.recoverCalls == 2);
  CHECK(t.calls == 0 && i.calls == 0);
  return 0;
}

int testInstallerTableRoutesAndFailsClosed() {
  InstallerTable table;
  RouteCapture language;
  RouteCapture dictionary;
  CHECK(table.set(Kind::Language, captureRoute, &language));
  CHECK(table.set(Kind::Dictionary, captureRoute, &dictionary));
  CHECK(!table.set(Kind::Dictionary, captureRoute, &dictionary));
  CHECK(!table.install(Kind::Hyphenation, "de", "1", "/stage/de.part"));
  CHECK(table.install(Kind::Language, "fr", "1.0", "/stage/fr.part"));
  CHECK(table.install(Kind::Dictionary, "en", "2.0", "/stage/en.part"));
  CHECK(language.calls == 1 && language.id == "fr" && language.path == "/stage/fr.part");
  CHECK(dictionary.calls == 1 && dictionary.id == "en" && dictionary.path == "/stage/en.part");
  return 0;
}
int testAuthenticatedCatalogPublishesExactlyTheSelectedEntry() {
  FakeAuthorizer auth;
  FakeTransport transport;
  FakeStore store;
  FakeDigest digest;
  FakeDispatcher dispatcher;
  Pipeline pipeline(auth, transport, store, digest, dispatcher);

  AssetCatalog::Catalog catalog{};
  catalog.kind = AssetCatalog::Kind::Translation;
  catalog.channel = AssetCatalog::Channel::Stable;
  catalog.schema = 2;
  std::memset(catalog.revision, 'a', 40);
  catalog.revision[40] = '\\0';
  std::strcpy(catalog.firmware, "1.6.8-dev");
  catalog.count = 1;
  auto& entry = catalog.entries[0];
  std::strcpy(entry.code, "en");
  std::strcpy(entry.name, "English");
  std::strcpy(entry.version, "1.2.3");
  std::strcpy(entry.assetFormat, "yaml-v1");
  std::strcpy(entry.license, "OFL-1.1");
  std::memset(entry.sha256, 'a', 64);
  entry.sha256[64] = '\\0';
  entry.bytes = 4;
  entry.devices = AssetCatalog::DEVICE_X3;

  VerifiedResourceInstall::Context context{&pipeline, "en", "x3", "1.6.8-dev", nullptr};
  CHECK(VerifiedResourceInstall::publishSelectedEntry(catalog, &context));
  CHECK(dispatcher.calls == 1 && dispatcher.kind == Kind::Language);
  CHECK(dispatcher.id == "en" && dispatcher.version == "1.2.3");
  CHECK(store.finished && store.removed);
  return 0;
}
}  // namespace

int main() {
  for (const auto test : {testHappyPathAndAllCategoryDispatch, testAuthorizationAndMetadataGateBeforeNetworkOrStorage,
                          testSizeHashCancellationNetworkAndInstallerFailuresCleanStage,
                          testRecoverAndStorageFailures, testInstallerTableRoutesAndFailsClosed,\n                          testAuthenticatedCatalogPublishesExactlyTheSelectedEntry}) {
    const int line = test();
    if (line) {
      std::fprintf(stderr, "FAILED at line %d (%d assertions before failure)\n", line, assertions);
      return 1;
    }
  }
  std::printf("PASS: %d focused resource download pipeline assertions\n", assertions);
  return 0;
}

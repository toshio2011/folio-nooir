#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "ResourceDownloadPipeline.h"

using namespace ResourceDownload;

namespace {
struct ProgressCapture {
  bool* cancel = nullptr;
  unsigned calls = 0;
  uint32_t received = 0;
  uint32_t total = 0;
};
void captureProgress(void* context, uint32_t received, uint32_t total) {
  auto* capture = static_cast<ProgressCapture*>(context);
  if (!capture) return;
  ++capture->calls;
  capture->received = received;
  capture->total = total;
  if (capture->cancel) *capture->cancel = true;
}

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
  bool install(Kind receivedKind, const char* receivedId, const char* receivedVersion,
               const char* stagedPath) override {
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
#define CHECK(expr)               \
  do {                            \
    ++assertions;                 \
    if (!(expr)) return __LINE__; \
  } while (false)

Request request(Kind kind = Kind::Dictionary) {
  static const char* hosts[] = {"resources.folionoir.example"};
  static const char sha[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  Request result{kind,    kind == Kind::BitmapFont ? "LexendDeca" : "english-basic",
                 "1.2.3", "https://resources.folionoir.example/pkg.zip",
                 sha,     4,
                 hosts,   1};
  result.pointSize = kind == Kind::BitmapFont ? 14 : 0;
  return result;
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
    CHECK(dispatcher.id == (kind == Kind::BitmapFont ? "LexendDeca" : "english-basic") &&
          dispatcher.version == "1.2.3");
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
    FakeAuthorizer auth;
    FakeTransport t;
    FakeStore s;
    FakeDigest d;
    FakeDispatcher i;
    t.payload.push_back('x');
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::SizeMismatch);
    CHECK(s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth;
    FakeTransport t;
    FakeStore s;
    FakeDigest d;
    FakeDispatcher i;
    d.mismatch = true;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::DigestMismatch);
    CHECK(s.finished && s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth;
    FakeTransport t;
    FakeStore s;
    FakeDigest d;
    FakeDispatcher i;
    t.mode = FakeTransport::Mode::CancelAfterFirstChunk;
    bool cancel = false;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request(), &cancel) == Result::Canceled);
    CHECK(s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth;
    FakeTransport t;
    FakeStore s;
    FakeDigest d;
    FakeDispatcher i;
    t.mode = FakeTransport::Mode::Fail;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::NetworkError);
    CHECK(s.removed && i.calls == 0);
  }
  {
    FakeAuthorizer auth;
    FakeTransport t;
    FakeStore s;
    FakeDigest d;
    FakeDispatcher i;
    i.accept = false;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::InstallerRejected);
    CHECK(s.removed && i.calls == 1);
  }
  {
    FakeAuthorizer auth;
    FakeTransport t;
    FakeStore s;
    FakeDigest d;
    FakeDispatcher i;
    s.removeOk = false;
    Pipeline p(auth, t, s, d, i);
    CHECK(p.install(request()) == Result::CleanupError);
  }
  return 0;
}

int testProgressCallbackAndUiCancellation() {
  {
    FakeAuthorizer auth;
    FakeTransport transport;
    FakeStore store;
    FakeDigest digest;
    FakeDispatcher dispatcher;
    Pipeline pipeline(auth, transport, store, digest, dispatcher);
    ProgressCapture progress;
    CHECK(pipeline.install(request(), nullptr, captureProgress, &progress) == Result::Installed);
    CHECK(progress.calls == 2 && progress.received == 4 && progress.total == 4);
  }
  {
    FakeAuthorizer auth;
    FakeTransport transport;
    FakeStore store;
    FakeDigest digest;
    FakeDispatcher dispatcher;
    Pipeline pipeline(auth, transport, store, digest, dispatcher);
    bool cancel = false;
    ProgressCapture progress{&cancel};
    CHECK(pipeline.install(request(), &cancel, captureProgress, &progress) == Result::Canceled);
    CHECK(progress.calls == 1 && progress.received == 2 && cancel);
    CHECK(store.removed && dispatcher.calls == 0);
  }
  return 0;
}

int testRecoverAndStorageFailures() {
  FakeAuthorizer auth;
  FakeTransport t;
  FakeStore s;
  FakeDigest d;
  FakeDispatcher i;
  Pipeline p(auth, t, s, d, i);
  CHECK(p.recoverInterruptedTransfers());
  CHECK(s.recoverCalls == 1);
  s.beginOk = false;
  CHECK(p.install(request()) == Result::StorageError);
  CHECK(s.recoverCalls == 2);
  CHECK(t.calls == 0 && i.calls == 0);
  return 0;
}

int testAuthorizedStageRetainsVerifiedFileUntilCallerDiscardsIt() {
  FakeAuthorizer auth;
  FakeTransport transport;
  FakeStore store;
  FakeDigest digest;
  FakeDispatcher dispatcher;
  Pipeline pipeline(auth, transport, store, digest, dispatcher);
  Request r = request(Kind::BitmapFont);
  CHECK(Pipeline::validRequest(r));
  char path[192]{};
  CHECK(pipeline.stageAuthorized(r, auth, path, sizeof(path)) == Result::Staged);
  CHECK(std::strcmp(path, store.path.c_str()) == 0);
  CHECK(store.finished && !store.removed && dispatcher.calls == 0);
  CHECK(pipeline.discardStaged(path));
  CHECK(store.removed);
  r.pointSize = 0;
  CHECK(!Pipeline::validRequest(r));
  r.pointSize = 14;
  r.id = "lexend/unsafe";
  CHECK(!Pipeline::validRequest(r));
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
}  // namespace

int main() {
  for (const auto test :
       {testHappyPathAndAllCategoryDispatch, testAuthorizationAndMetadataGateBeforeNetworkOrStorage,
        testSizeHashCancellationNetworkAndInstallerFailuresCleanStage, testProgressCallbackAndUiCancellation,
        testRecoverAndStorageFailures, testAuthorizedStageRetainsVerifiedFileUntilCallerDiscardsIt,
        testInstallerTableRoutesAndFailsClosed}) {
    const int line = test();
    if (line) {
      std::fprintf(stderr, "FAILED at line %d (%d assertions before failure)\n", line, assertions);
      return 1;
    }
  }
  std::printf("PASS: %d focused resource download pipeline assertions\n", assertions);
  return 0;
}

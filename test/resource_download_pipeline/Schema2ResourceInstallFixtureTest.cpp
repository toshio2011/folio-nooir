#include <openssl/evp.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "AuthenticatedCatalog.h"
#include "AuthenticatedResourceInstall.h"
#include "FixtureInstallCounters.h"
#include "FontFamilyTransactionStorage.h"
#include "ResourceCatalogDevice.h"
#include "ResourceDownloadPipeline.h"
#include "ResourcePackageAdapter.h"
#include "SequenceStore.h"

#ifndef NOOIR_SCHEMA2_FIXTURE_DIR
#error "Schema 2 fixture directory must be configured by CMake"
#endif

namespace {
void check(const bool condition, const char* expression, const int line) {
  if (condition) return;
  std::fprintf(stderr, "CHECK failed at line %d: %s\n", line, expression);
  std::abort();
}
#define CHECK(condition) check(static_cast<bool>(condition), #condition, __LINE__)

using namespace ResourceDownload;
constexpr const char* kFixtureDir = NOOIR_SCHEMA2_FIXTURE_DIR;
constexpr const char* kFirmware = "1.6.8-dev";

bool supportsFixtureTranslation(const char* code, void*) { return code && std::strcmp(code, "fr") == 0; }

std::vector<uint8_t> readBytes(const std::string& path) {
  std::ifstream input(path, std::ios::binary);
  CHECK(input.good());
  return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

std::string readText(const std::string& path) {
  const auto bytes = readBytes(path);
  return std::string(bytes.begin(), bytes.end());
}

class MemorySequenceBackend final : public AssetCatalog::SequenceBackend {
 public:
  AssetCatalog::SequenceRead read(AssetCatalog::Channel, const uint8_t slot,
                                  uint8_t output[AssetCatalog::SEQUENCE_RECORD_BYTES]) override {
    if (!present[slot]) return AssetCatalog::SequenceRead::Missing;
    std::memcpy(output, records[slot].data(), records[slot].size());
    return AssetCatalog::SequenceRead::Found;
  }
  bool write(AssetCatalog::Channel, const uint8_t slot,
             const uint8_t input[AssetCatalog::SEQUENCE_RECORD_BYTES]) override {
    if (slot >= records.size()) return false;
    std::memcpy(records[slot].data(), input, records[slot].size());
    present[slot] = true;
    return true;
  }

 private:
  std::array<std::array<uint8_t, AssetCatalog::SEQUENCE_RECORD_BYTES>, 2> records{};
  std::array<bool, 2> present{};
};

class FixtureTransport final : public Transport {
 public:
  explicit FixtureTransport(const std::string& packagePath) : packagePath_(packagePath) {}
  bool fetch(const Request& request, ChunkCallback onChunk, void* context, bool* cancel) override {
    if (!request.url || std::strncmp(request.url, "https://github.com/", 19) || !request.sha256 || !request.bytes ||
        !onChunk)
      return false;
    const auto bytes = readBytes(packagePath_);
    if (bytes.size() != request.bytes) return false;
    for (size_t offset = 0; offset < bytes.size(); offset += 256) {
      if (cancel && *cancel) return false;
      const size_t length = std::min<size_t>(256, bytes.size() - offset);
      if (!onChunk(context, bytes.data() + offset, length)) return false;
    }
    return true;
  }

 private:
  std::string packagePath_;
};

class FixtureStageStore final : public StageStore {
 public:
  bool begin(const char* id, const char*, char* path, const size_t capacity) override {
    if (!id || !path || capacity < 80 || active_) return false;
    path_ = std::string("/tmp/nooir-schema2-") + id + ".part";
    std::remove(path_.c_str());
    std::snprintf(path, capacity, "%s", path_.c_str());
    output_.open(path_, std::ios::binary | std::ios::trunc);
    active_ = output_.good();
    return active_;
  }
  bool write(const uint8_t* bytes, const size_t length) override {
    if (!active_ || (!bytes && length)) return false;
    output_.write(reinterpret_cast<const char*>(bytes), static_cast<std::streamsize>(length));
    return output_.good();
  }
  bool finish() override {
    if (!active_) return false;
    output_.flush();
    return output_.good();
  }
  bool remove(const char* path) override {
    if (output_.is_open()) output_.close();
    active_ = false;
    const bool ok = path && std::remove(path) == 0;
    path_.clear();
    return ok;
  }
  bool recoverIncomplete() override { return true; }

 private:
  std::string path_;
  std::ofstream output_;
  bool active_ = false;
};

class Sha256 final : public Digest {
 public:
  bool begin() override {
    EVP_MD_CTX_free(context_);
    context_ = EVP_MD_CTX_new();
    return context_ && EVP_DigestInit_ex(context_, EVP_sha256(), nullptr) == 1;
  }
  bool update(const uint8_t* bytes, const size_t length) override {
    return context_ && EVP_DigestUpdate(context_, bytes, length) == 1;
  }
  bool finish(char output[65]) override {
    if (!context_ || !output) return false;
    uint8_t digest[EVP_MAX_MD_SIZE]{};
    unsigned int length = 0;
    if (EVP_DigestFinal_ex(context_, digest, &length) != 1 || length != 32) return false;
    static constexpr char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < length; ++i) {
      output[i * 2] = hex[digest[i] >> 4];
      output[i * 2 + 1] = hex[digest[i] & 0x0f];
    }
    output[64] = '\0';
    return true;
  }
  ~Sha256() override { EVP_MD_CTX_free(context_); }

 private:
  EVP_MD_CTX* context_ = nullptr;
};

// Test adapter permits only canonical GitHub downloads. The production per-call authorizer
// still binds every request to the exact entry from the verified signed fixture catalog.
class FixtureHostAuthorizer final : public Authorizer {
 public:
  bool authorize(const Request& request) override {
    return request.url && std::strncmp(request.url, "https://github.com/", 19) == 0 && request.sha256 &&
           request.bytes > 0 && request.allowedHosts && request.allowedHostCount == 2 &&
           std::strcmp(request.allowedHosts[0], "github.com") == 0 &&
           std::strcmp(request.allowedHosts[1], "release-assets.githubusercontent.com") == 0;
  }
};

class FixtureProgress final {
 public:
  static void report(void* context, const uint32_t received, const uint32_t total) {
    auto* self = static_cast<FixtureProgress*>(context);
    CHECK(self && total > 0 && received <= total);
    ++self->calls;
    self->received = received;
    self->total = total;
    if (self->cancelOnProgress && self->cancel) *self->cancel = true;
  }
  unsigned calls = 0;
  uint32_t received = 0;
  uint32_t total = 0;
  bool cancelOnProgress = false;
  bool* cancel = nullptr;
};

struct Fixture {
  const char* catalog;
  const char* signature;
  const char* package;
  const char* selectedId;
  AssetCatalog::Kind kind;
  uint8_t pointSize;
};

struct ResourceProfileCase {
  bool c3Build;
  bool x3Detected;
  const char* board;
  const char* id;
  uint8_t mask;
};

constexpr ResourceProfileCase kResourceProfiles[] = {
    {true, true, nullptr, "x3", AssetCatalog::DEVICE_X3},
    {true, false, nullptr, "x4", AssetCatalog::DEVICE_ORIGINAL_X4},
    {false, false, "xteink_x4_pro", "x4-pro", AssetCatalog::DEVICE_X4_PRO},
    {false, false, "xteink_x4_classic", "x4-classic", AssetCatalog::DEVICE_X4_CLASSIC},
    {false, false, "picco", "picco", AssetCatalog::DEVICE_PICCO},
};

VerifiedResourceInstall::ResourceCatalogDevice resolve(const ResourceProfileCase& row) {
  return VerifiedResourceInstall::resourceCatalogDevice(
      release_asset_policy::targetForRuntimeProfile(row.c3Build, row.x3Detected, row.board));
}

void testProductionEnrollmentDeviceRouting() {
  using Kind = AssetCatalog::Kind;
  for (const auto& row : kResourceProfiles) {
    const auto device = resolve(row);
    CHECK(device.id && std::strcmp(device.id, row.id) == 0 && device.mask == row.mask);
    for (bool pilot : {false, true}) {
      CHECK(device.permits(Kind::Translation, pilot) == (row.c3Build || pilot));
      CHECK(device.permits(Kind::Hyphenation, pilot) == (row.c3Build || pilot));
      CHECK(device.permits(Kind::BitmapFont, pilot) == row.c3Build);
      CHECK(device.permits(Kind::Dictionary, pilot) == row.c3Build);
      CHECK(device.permits(Kind::NativeFont, pilot) == (!row.c3Build && pilot));
    }
  }
  for (const char* board : {static_cast<const char*>(nullptr), "", "future_board"}) {
    const auto unknown = resolve({false, false, board, nullptr, 0});
    CHECK(!unknown.id && !unknown.mask && !unknown.permits(Kind::Translation, true));
  }
}

void verifyFixture(const Fixture& fixture, const ResourceProfileCase& profile) {
  const std::string root = kFixtureDir;
  const std::string catalogBytes = readText(root + "/" + fixture.catalog);
  const auto signature = readBytes(root + "/" + fixture.signature);
  const auto publicKey = readBytes(root + "/public-key.der");
  std::string keyId = readText(root + "/key-id.txt");
  while (!keyId.empty() && (keyId.back() == '\n' || keyId.back() == '\r')) keyId.pop_back();

  AssetCatalog::Options options{};
  options.expectedKind = fixture.kind;
  options.schema = 2;
  options.expectedChannel = AssetCatalog::Channel::Stable;
  options.expectedFirmware = kFirmware;
  options.deviceMask = profile.mask;
  options.supportedTranslation = fixture.kind == AssetCatalog::Kind::Translation ? supportsFixtureTranslation : nullptr;
  if (fixture.kind == AssetCatalog::Kind::Translation) {
    options.expectedSource = "702c88275f295432d867c6d603f6727ce01101eed7e81a93400b07b8f6e9800b";
    options.expectedKeyset = "5776f4b6439658bf86e9b2d7d518099075bbfff0a1cf1ae17d1ef6d39f048f49";
  }

  const AssetCatalog::TrustAnchor anchor{keyId.c_str(), publicKey.data(), publicKey.size()};
  MemorySequenceBackend backend;
  AssetCatalog::SequenceStore sequences(backend);
  AssetCatalog::VerifiedInstallSession session(options, sequences, AssetCatalog::Channel::Stable);
  CHECK(session.begin(anchor, 1, signature.data(), signature.size()) == AssetCatalog::AuthenticationResult::READY);
  for (size_t offset = 0; offset < catalogBytes.size(); offset += 64) {
    const size_t length = std::min<size_t>(64, catalogBytes.size() - offset);
    CHECK(session.feed(catalogBytes.data() + offset, length));
  }
  CHECK(session.finish() == AssetCatalog::AuthenticationResult::OK);
  const auto* catalog = session.catalog();
  CHECK(catalog && catalog->schema == 2 && catalog->kind == fixture.kind && catalog->count == 1);
  CHECK(std::strcmp(catalog->entries[0].code, fixture.selectedId) == 0);
  // Verifying the existing C3 signature must not authorize an S3/Picco install.
  if (fixture.kind == AssetCatalog::Kind::Translation || fixture.kind == AssetCatalog::Kind::Hyphenation) {
    for (const auto& row : kResourceProfiles) {
      const auto device = resolve(row);
      ResourcePackageBridge::Plan plan{};
      const auto result =
          AssetCatalog::makeResourcePackagePlan(*catalog, catalog->entries[0], device.id, kFirmware, plan);
      CHECK(result ==
            (row.c3Build ? ResourcePackageBridge::Result::OK : ResourcePackageBridge::Result::INCOMPATIBLE_TARGET));
    }
  }

  FixtureTransport transport(root + "/packages/" + fixture.package);
  FixtureStageStore stage;
  Sha256 digest;
  FixtureHostAuthorizer fixtureAuthorizer;
  VerifiedResourceInstall::ExistingCategoryInstallerRoutes routes;
  Pipeline pipeline(fixtureAuthorizer, transport, stage, digest, routes);
  bool cancel = false;
  FixtureProgress progress;
  VerifiedResourceInstall::Context context{};
  context.pipeline = &pipeline;
  context.deviceId = profile.id;
  context.firmware = kFirmware;
  context.cancel = &cancel;
  context.categoryInstallers = &routes;
  context.progress = &FixtureProgress::report;
  context.progressContext = &progress;
  context.session = &session;
  context.selectedId = fixture.selectedId;

  if (fixture.kind == AssetCatalog::Kind::BitmapFont) {
    context.selectedPointSizes = &fixture.pointSize;
    context.selectedPointSizeCount = 1;
  }
  const AssetCatalog::SequenceStatus result = VerifiedResourceInstall::publishVerifiedSelection(session, context);
  if (result != AssetCatalog::SequenceStatus::Ok) {
    std::fprintf(stderr, "fixture %s kind=%u sequence=%u installer=%u progress=%u/%u\n", fixture.selectedId,
                 static_cast<unsigned>(fixture.kind), static_cast<unsigned>(result),
                 static_cast<unsigned>(context.lastResult), progress.received, progress.total);
  }
  CHECK(result == AssetCatalog::SequenceStatus::Ok);
  CHECK(context.lastResult == ResourceDownload::Result::Installed);
  if (fixture.kind == AssetCatalog::Kind::BitmapFont) {
    CHECK(schema2_fixture::fontFamilyCommits == 1);
    const std::string installed = "/tmp/nooir-schema2-fonts/LexendDeca/LexendDeca_8.cpfont";
    CHECK(std::filesystem::exists(installed));
  } else if (fixture.kind == AssetCatalog::Kind::Translation) {
    CHECK(schema2_fixture::languageInstalls == 1);
  } else if (fixture.kind == AssetCatalog::Kind::Hyphenation) {
    CHECK(schema2_fixture::hyphenationInstalls == 1);
  } else if (fixture.kind == AssetCatalog::Kind::Dictionary) {
    CHECK(schema2_fixture::dictionaryInstalls == 1);
  }
  CHECK(progress.calls > 0 && progress.received == progress.total);
  AssetCatalog::SequenceSnapshot snapshot{};
  CHECK(sequences.load(AssetCatalog::Channel::Stable, snapshot) == AssetCatalog::SequenceStatus::Ok);
  CHECK(snapshot.sequence == 1);

  // Constructing a new store over the same backend models restart and verifies
  // that the committed sequence survives the activity/session lifetime.
  AssetCatalog::SequenceStore restartedSequences(backend);
  AssetCatalog::SequenceSnapshot restartedSnapshot{};
  CHECK(restartedSequences.load(AssetCatalog::Channel::Stable, restartedSnapshot) == AssetCatalog::SequenceStatus::Ok);
  CHECK(restartedSnapshot.sequence == 1);
  AssetCatalog::VerifiedInstallSession rollback(options, restartedSequences, AssetCatalog::Channel::Stable);
  CHECK(rollback.begin(anchor, 0, signature.data(), signature.size()) ==
        AssetCatalog::AuthenticationResult::SEQUENCE_ROLLBACK);
}

void verifyCanceledFixture(const Fixture& fixture, const ResourceProfileCase& profile) {
  const std::string root = kFixtureDir;
  const std::string catalogBytes = readText(root + "/" + fixture.catalog);
  const auto signature = readBytes(root + "/" + fixture.signature);
  const auto publicKey = readBytes(root + "/public-key.der");
  std::string keyId = readText(root + "/key-id.txt");
  while (!keyId.empty() && (keyId.back() == '\n' || keyId.back() == '\r')) keyId.pop_back();
  AssetCatalog::Options options{};
  options.expectedKind = fixture.kind;
  options.schema = 2;
  options.expectedChannel = AssetCatalog::Channel::Stable;
  options.expectedFirmware = kFirmware;
  options.deviceMask = profile.mask;
  options.supportedTranslation = fixture.kind == AssetCatalog::Kind::Translation ? supportsFixtureTranslation : nullptr;
  if (fixture.kind == AssetCatalog::Kind::Translation) {
    options.expectedSource = "702c88275f295432d867c6d603f6727ce01101eed7e81a93400b07b8f6e9800b";
    options.expectedKeyset = "5776f4b6439658bf86e9b2d7d518099075bbfff0a1cf1ae17d1ef6d39f048f49";
  }
  const AssetCatalog::TrustAnchor anchor{keyId.c_str(), publicKey.data(), publicKey.size()};
  MemorySequenceBackend backend;
  AssetCatalog::SequenceStore sequences(backend);
  AssetCatalog::VerifiedInstallSession session(options, sequences, AssetCatalog::Channel::Stable);
  CHECK(session.begin(anchor, 1, signature.data(), signature.size()) == AssetCatalog::AuthenticationResult::READY);
  for (size_t offset = 0; offset < catalogBytes.size(); offset += 64) {
    const size_t length = std::min<size_t>(64, catalogBytes.size() - offset);
    CHECK(session.feed(catalogBytes.data() + offset, length));
  }
  CHECK(session.finish() == AssetCatalog::AuthenticationResult::OK);

  FixtureTransport transport(root + "/packages/" + fixture.package);
  FixtureStageStore stage;
  Sha256 digest;
  FixtureHostAuthorizer fixtureAuthorizer;
  VerifiedResourceInstall::ExistingCategoryInstallerRoutes routes;
  Pipeline pipeline(fixtureAuthorizer, transport, stage, digest, routes);
  bool cancel = false;
  FixtureProgress progress;
  progress.cancel = &cancel;
  progress.cancelOnProgress = true;
  VerifiedResourceInstall::Context context{};
  context.pipeline = &pipeline;
  context.deviceId = profile.id;
  context.firmware = kFirmware;
  context.cancel = &cancel;
  context.categoryInstallers = &routes;
  context.progress = &FixtureProgress::report;
  context.progressContext = &progress;
  context.session = &session;
  context.selectedId = fixture.selectedId;
  if (fixture.kind == AssetCatalog::Kind::BitmapFont) {
    context.selectedPointSizes = &fixture.pointSize;
    context.selectedPointSizeCount = 1;
  }
  CHECK(VerifiedResourceInstall::publishVerifiedSelection(session, context) ==
        AssetCatalog::SequenceStatus::InstallFailed);
  CHECK(context.lastResult == ResourceDownload::Result::Canceled);
  CHECK(progress.calls == 1);
  AssetCatalog::SequenceSnapshot snapshot{};
  CHECK(sequences.load(AssetCatalog::Channel::Stable, snapshot) == AssetCatalog::SequenceStatus::Empty);
  CHECK(!std::filesystem::exists(std::string("/tmp/nooir-schema2-") + fixture.selectedId + ".part"));
}

void testFourAuthenticatedCategoryWorkflows() {
  static constexpr Fixture fixtures[] = {
      {"bitmap-font.catalog.json", "bitmap-font.signature.der", "lexenddeca-8.cpfont", "LexendDeca",
       AssetCatalog::Kind::BitmapFont, 8},
      {"language.catalog.json", "language.signature.der", "fr.yaml", "fr", AssetCatalog::Kind::Translation, 0},
      {"hyphenation.catalog.json", "hyphenation.signature.der", "hyph-fr.cphyph", "fr", AssetCatalog::Kind::Hyphenation,
       0},
      {"dictionary.catalog.json", "dictionary.signature.der", "english-basic.zip", "english-basic",
       AssetCatalog::Kind::Dictionary, 0},
  };
  for (const auto& profile : {kResourceProfiles[0], kResourceProfiles[1]}) {
    for (const auto& fixture : fixtures) {
      // The font route has its own multi-file transaction cancellation suite;
      // exercise shared transfer cancellation through each category publisher.
      if (fixture.kind != AssetCatalog::Kind::BitmapFont) verifyCanceledFixture(fixture, profile);
      verifyFixture(fixture, profile);
      schema2_fixture::reset();
    }
  }
}
}  // namespace

int main() {
  testProductionEnrollmentDeviceRouting();
  schema2_fixture::reset();
  std::filesystem::remove_all("/tmp/nooir-schema2-fonts");
  testFourAuthenticatedCategoryWorkflows();
  std::puts("PASS: schema-2 signed fixtures reach authenticated category publication");
  return 0;
}

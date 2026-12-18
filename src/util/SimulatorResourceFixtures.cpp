#include "SimulatorResourceFixtures.h"

#if defined(SIMULATOR)
#include <AuthenticatedResourceInstall.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <ResourceDownloadAdapters.h>
#include <ResourcePackageAdapter.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>

namespace VerifiedResourceInstall {
namespace {
using ResourceDownload::Kind;

struct Fixture {
  Kind kind;
  AssetCatalog::Kind catalogKind;
  const char* stem;
  const char* payload;
};
constexpr Fixture kFixtures[] = {
    {Kind::Language, AssetCatalog::Kind::Translation, "language", "fr.yaml"},
    {Kind::Hyphenation, AssetCatalog::Kind::Hyphenation, "hyphenation", "hyph-fr.cphyph"},
    {Kind::BitmapFont, AssetCatalog::Kind::BitmapFont, "bitmap-font", "lexenddeca-8.cpfont"},
    {Kind::Dictionary, AssetCatalog::Kind::Dictionary, "dictionary", "english-basic.zip"},
};
constexpr char kKeyId[] = "4e681a1311a0a6d0570bbfe62272b37964ee865e2fd5219fb2a244bd0b387202";
constexpr char kFirmware[] = "1.6.8-dev";

class FixtureSequenceBackend final : public AssetCatalog::SequenceBackend {
 public:
  const char* category = nullptr;
  AssetCatalog::SequenceRead read(AssetCatalog::Channel channel, uint8_t slot, uint8_t* output) override {
    if (channel != AssetCatalog::Channel::Stable || slot >= records_.size()) return AssetCatalog::SequenceRead::Error;
    if (!present_[slot]) return AssetCatalog::SequenceRead::Missing;
    std::memcpy(output, records_[slot].data(), records_[slot].size());
    return AssetCatalog::SequenceRead::Found;
  }

  bool write(AssetCatalog::Channel channel, uint8_t slot, const uint8_t* input) override {
    if (channel != AssetCatalog::Channel::Stable || slot >= records_.size()) return false;
    std::memcpy(records_[slot].data(), input, records_[slot].size());
    present_[slot] = true;
    LOG_INF("RES-FIXTURE", "Committed %s", category);
    return true;
  }

 private:
  std::array<std::array<uint8_t, AssetCatalog::SEQUENCE_RECORD_BYTES>, 2> records_{};
  std::array<bool, 2> present_{};
};

class FixtureProvider final : public ActivityContextProvider,
                              private ResourceDownload::Authorizer,
                              private ResourceDownload::Transport {
 public:
  FixtureProvider(const char* directory, bool isX3)
      : directory_(directory),
        device_(isX3 ? "x3" : "x4"),
        deviceMask_(isX3 ? AssetCatalog::DEVICE_X3 : AssetCatalog::DEVICE_ORIGINAL_X4),
        stage_(Storage),
        pipeline_(*this, *this, stage_, digest_, installers_) {}

  Context* acquire(Kind kind) override {
    if (session_) return nullptr;
    for (size_t i = 0; i < std::size(kFixtures); ++i) {
      if (kFixtures[i].kind != kind) continue;
      if (open(kFixtures[i], ledgers_[i])) return &context_;
      LOG_ERR("RES-FIXTURE", "Authentication or staging recovery failed for %s", kFixtures[i].stem);
      reset();
    }
    return nullptr;
  }

  void release(Context* context) override {
    if (context == &context_) reset();
  }

 private:
  struct CloseFile {
    void operator()(FILE* file) const { std::fclose(file); }
  };
  using File = std::unique_ptr<FILE, CloseFile>;
  File fixtureFile(const std::string& name) const { return File(std::fopen((directory_ + "/" + name).c_str(), "rb")); }

  template <size_t N>
  bool readBounded(const std::string& name, uint8_t (&buffer)[N], size_t& length) const {
    const auto file = fixtureFile(name);
    if (!file) return false;
    length = std::fread(buffer, 1, N, file.get());
    return length && std::fgetc(file.get()) == EOF && !std::ferror(file.get());
  }

  bool open(const Fixture& fixture, FixtureSequenceBackend& backend) {
    backend.category = fixture.stem;
    size_t keyBytes = 0, signatureBytes = 0;
    if (!readBounded("public-key.der", key_, keyBytes) ||
        !readBounded(std::string(fixture.stem) + ".signature.der", signature_, signatureBytes))
      return false;
    anchor_ = {kKeyId, key_, keyBytes};
    AssetCatalog::Options options;
    options.schema = 2;
    options.expectedKind = fixture.catalogKind;
    options.expectedFirmware = kFirmware;
    options.deviceMask = deviceMask_;
    if (fixture.kind == Kind::Language) {
      options.expectedSource = I18n::sourceContract();
      options.expectedKeyset = I18n::keysetContract();
      options.supportedTranslation = [](const char* code, void*) { return I18n::supportedDownload(code); };
    }
    sequences_.emplace(backend);
    session_ = makeUniqueNoThrow<AssetCatalog::VerifiedInstallSession>(options, *sequences_, options.expectedChannel);
    if (!session_ ||
        session_->begin(anchor_, 1, signature_, signatureBytes) != AssetCatalog::AuthenticationResult::READY)
      return false;
    const auto catalog = fixtureFile(std::string(fixture.stem) + ".catalog.json");
    if (!catalog) return false;
    std::array<char, 512> chunk{};
    while (const size_t count = std::fread(chunk.data(), 1, chunk.size(), catalog.get())) {
      if (!session_->feed(chunk.data(), count)) return false;
    }
    if (std::ferror(catalog.get()) || session_->finish() != AssetCatalog::AuthenticationResult::OK) return false;
    const auto& verified = *session_->catalog();
    if (verified.count != 1 ||
        AssetCatalog::makeResourcePackagePlan(verified, verified.entries[0], device_, kFirmware, plan_) !=
            ResourcePackageBridge::Result::OK ||
        !ResourcePackageBridge::buildReleaseAssetUrl(plan_, assetUrl_, sizeof(assetUrl_)) ||
        !pipeline_.recoverInterruptedTransfers())
      return false;
    payload_ = fixture.payload;
    context_.pipeline = &pipeline_;
    context_.deviceId = device_;
    context_.firmware = kFirmware;
    context_.categoryInstallers = &installers_;
    context_.session = session_.get();
    LOG_INF("RES-FIXTURE", "Authenticated %s", fixture.stem);
    return true;
  }

  void reset() {
    context_ = {};
    session_.reset();
    sequences_.reset();
    payload_ = nullptr;
  }

  // The pipeline requires both its configured authorizer and the per-install
  // authorizer to approve the request before any package bytes are opened.
  bool authorize(const ResourceDownload::Request& request) override {
    return payload_ && session_ && session_->catalog() && request.kind == plan_.kind && request.url &&
           std::strcmp(request.url, assetUrl_) == 0 && request.id && std::strcmp(request.id, plan_.id) == 0 &&
           request.version && std::strcmp(request.version, plan_.version) == 0 && request.sha256 &&
           std::strcmp(request.sha256, plan_.sha256) == 0 && request.bytes == plan_.bytes &&
           request.pointSize == plan_.pointSize;
  }

  bool fetch(const ResourceDownload::Request& request, ResourceDownload::ChunkCallback onChunk, void* context,
             bool* cancel) override {
    if (!authorize(request)) return false;
    const auto file = fixtureFile(std::string("packages/") + payload_);
    if (!file) return false;
    std::array<uint8_t, 1024> chunk{};
    while (const size_t count = std::fread(chunk.data(), 1, chunk.size(), file.get())) {
      if ((cancel && *cancel) || !onChunk(context, chunk.data(), count)) return false;
    }
    return !std::ferror(file.get()) && (!cancel || !*cancel);
  }

  std::string directory_;
  const char* device_;
  uint8_t deviceMask_;
  FixtureSequenceBackend ledgers_[std::size(kFixtures)];
  std::optional<AssetCatalog::SequenceStore> sequences_;
  std::unique_ptr<AssetCatalog::VerifiedInstallSession> session_;
  uint8_t key_[AssetCatalog::SIGNING_MAX_SPKI_DER_BYTES]{};
  uint8_t signature_[AssetCatalog::SIGNING_MAX_ECDSA_DER_BYTES]{};
  AssetCatalog::TrustAnchor anchor_{};
  const char* payload_ = nullptr;
  char assetUrl_[384]{};
  ResourcePackageBridge::Plan plan_;
  ResourceDownload::HalStorageStageStore stage_;
  ResourceDownload::PlatformSha256 digest_;
  ExistingCategoryInstallerRoutes installers_;
  ResourceDownload::Pipeline pipeline_;
  Context context_{};
};
}  // namespace

ActivityContextProvider* simulatorFixtureProvider(bool isX3) {
  const char* directory = std::getenv("NOOIR_SIM_RESOURCE_FIXTURES");
  if (!directory || !*directory) return nullptr;
  static FixtureProvider provider(directory, isX3);
  return &provider;
}
}  // namespace VerifiedResourceInstall
#endif

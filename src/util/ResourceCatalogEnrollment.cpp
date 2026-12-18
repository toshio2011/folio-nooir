#include "ResourceCatalogEnrollment.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR) && defined(NOOIR_RESOURCE_CATALOG_PROFILE_HEADER)
#include <AuthenticatedResourceInstall.h>
#include <I18n.h>
#include <Memory.h>
#include <ResourceDownloadAdapters.h>
#include <WiFi.h>

#include <charconv>
#include <cstring>
#include <optional>

#include "network/HttpDownloader.h"

// Provides kResourceTrust (AssetCatalog::TrustAnchor), kResourceChannel
// (AssetCatalog::Channel), kResourceFirmware (a canonical compatibility ID)
// and uint64_t nooirResourceMinimumSequence(AssetCatalog::Kind).
#include NOOIR_RESOURCE_CATALOG_PROFILE_HEADER

namespace VerifiedResourceInstall {
namespace {
constexpr char kCatalogRoot[] =
    "https://raw.githubusercontent.com/toshio2011/folio-nooir/refs/heads/resources-production/resources/";
constexpr const char* kCatalogHosts[] = {"raw.githubusercontent.com"};

class Provider final : public ActivityContextProvider, private ResourceDownload::Authorizer {
 public:
  explicit Provider(bool isX3)
      : device_(isX3 ? "x3" : "x4"),
        deviceMask_(isX3 ? AssetCatalog::DEVICE_X3 : AssetCatalog::DEVICE_ORIGINAL_X4),
        pipeline_(*this, transport_, staging_, digest_, routes_) {}

  bool needsNetwork(ResourceDownload::Kind kind) const override {
    return WiFi.status() != WL_CONNECTED && nooirResourceMinimumSequence(catalogKind(kind)) != 0;
  }

  Context* acquire(ResourceDownload::Kind kind) override {
    if (session_ || WiFi.status() != WL_CONNECTED) return nullptr;
    AssetCatalog::Options options{};
    options.schema = 2;
    options.expectedChannel = kResourceChannel;
    options.expectedFirmware = kResourceFirmware;
    options.expectedKind = catalogKind(kind);
    options.deviceMask = deviceMask_;
    if (!nooirResourceMinimumSequence(options.expectedKind)) return nullptr;
    using Kind = ResourceDownload::Kind;
    using Scope = AssetCatalog::PreferencesSequenceBackend::Scope;
    switch (kind) {
      case Kind::Language:
        options.expectedSource = I18n::sourceContract();
        options.expectedKeyset = I18n::keysetContract();
        options.supportedTranslation = [](const char* code, void*) { return I18n::supportedDownload(code); };
        backend_.emplace(Scope::Languages);
        break;
      case Kind::Hyphenation:
        backend_.emplace(Scope::Hyphenation);
        break;
      case Kind::BitmapFont:
        backend_.emplace(Scope::BitmapFonts);
        break;
      case Kind::Dictionary:
        backend_.emplace(Scope::Dictionaries);
        break;
      case Kind::NativeFont:
        return nullptr;
    }
    if (!load(options)) {
      release(&context_);
      return nullptr;
    }
    context_.pipeline = &pipeline_;
    context_.categoryInstallers = &routes_;
    context_.session = session_.get();
    context_.firmware = kResourceFirmware;
    context_.deviceId = device_;
    return &context_;
  }

  void release(Context* context) override {
    if (context != &context_) return;
    context_ = {};
    session_.reset();
    ledger_.reset();
    backend_.reset();
  }

 private:
  static AssetCatalog::Kind catalogKind(ResourceDownload::Kind kind) {
    using Kind = ResourceDownload::Kind;
    using CatalogKind = AssetCatalog::Kind;
    switch (kind) {
      case Kind::Language:
        return CatalogKind::Translation;
      case Kind::Hyphenation:
        return CatalogKind::Hyphenation;
      case Kind::BitmapFont:
        return CatalogKind::BitmapFont;
      case Kind::Dictionary:
        return CatalogKind::Dictionary;
      case Kind::NativeFont:
        return CatalogKind::NativeFont;
    }
    return CatalogKind::NativeFont;
  }

  static bool fetch(const std::string& url, const HttpDownloader::DataCallback& sink) {
    return HttpDownloader::fetchVerifiedHttps(url, sink, kCatalogHosts, 1, nullptr, false);
  }

  static bool fetchBounded(const std::string& url, uint8_t* bytes, size_t capacity, size_t& length) {
    length = 0;
    return fetch(url,
                 [&](const uint8_t* chunk, size_t count) {
                   if (count > capacity - length) return false;
                   std::memcpy(bytes + length, chunk, count);
                   length += count;
                   return true;
                 }) &&
           length != 0;
  }

  bool load(const AssetCatalog::Options& options) {
    char path[AssetCatalog::MAX_CATALOG_PATH];
    if (!AssetCatalog::catalogPath(options, path, sizeof(path))) return false;
    const std::string url = std::string(kCatalogRoot) + path;
    uint8_t sequenceText[21];
    size_t length;
    if (!fetchBounded(url + ".sequence", sequenceText, sizeof(sequenceText), length)) return false;
    const auto* first = reinterpret_cast<const char*>(sequenceText);
    const auto* last = first + length;
    if (last[-1] == '\n') --last;
    uint64_t sequence = 0;
    const auto parsed = std::from_chars(first, last, sequence);
    const uint64_t floor = nooirResourceMinimumSequence(options.expectedKind);
    if (*first < '1' || *first > '9' || parsed.ec != std::errc{} || parsed.ptr != last || !floor || sequence < floor)
      return false;

    if (!fetchBounded(url + ".sig", signature_, sizeof(signature_), length)) return false;
    ledger_.emplace(*backend_);
    session_ = makeUniqueNoThrow<AssetCatalog::VerifiedInstallSession>(options, *ledger_, kResourceChannel);
    if (!session_ ||
        session_->begin(kResourceTrust, sequence, signature_, length) != AssetCatalog::AuthenticationResult::READY)
      return false;
    return fetch(url, [&](const uint8_t* chunk,
                          size_t count) { return session_->feed(reinterpret_cast<const char*>(chunk), count); }) &&
           session_->finish() == AssetCatalog::AuthenticationResult::OK && session_->catalog()->count != 0;
  }

  // The pipeline is private to this context. The existing publish callback also
  // supplies the exact signed-entry request authorizer before any transfer.
  bool authorize(const ResourceDownload::Request&) override { return session_ && session_->catalog(); }

  const char* device_;
  uint8_t deviceMask_;
  std::optional<AssetCatalog::PreferencesSequenceBackend> backend_;
  std::optional<AssetCatalog::SequenceStore> ledger_;
  std::unique_ptr<AssetCatalog::VerifiedInstallSession> session_;
  uint8_t signature_[AssetCatalog::SIGNING_MAX_ECDSA_DER_BYTES]{};
  ResourceDownload::HttpDownloaderTransport transport_;
  ResourceDownload::HalStorageStageStore staging_{Storage};
  ResourceDownload::PlatformSha256 digest_;
  ExistingCategoryInstallerRoutes routes_;
  ResourceDownload::Pipeline pipeline_;
  Context context_{};
};
}  // namespace

ActivityContextProvider* provisionedResourceProvider(bool isX3) {
  if (!kResourceTrust.keyId || !kResourceTrust.subjectPublicKeyInfoDer || !kResourceTrust.subjectPublicKeyInfoDerBytes)
    return nullptr;
  static Provider provider(isX3);
  return &provider;
}
}  // namespace VerifiedResourceInstall
#else
VerifiedResourceInstall::ActivityContextProvider* VerifiedResourceInstall::provisionedResourceProvider(bool) {
  return nullptr;
}
#endif

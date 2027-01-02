#pragma once

#include "AuthenticatedCatalog.h"
#include "ResourceDownloadPipeline.h"

namespace VerifiedResourceInstall {

class BoundInstallerDispatcher;
struct Context;

// Application-owned provider binds the currently authenticated, category-specific
// install session to the existing Settings screens. acquire() returns null when
// no authenticated session is ready; callers then retain their offline workflow.
class ActivityContextProvider {
 public:
  virtual ~ActivityContextProvider() = default;
  virtual bool needsNetwork(ResourceDownload::Kind) const { return false; }
  virtual Context* acquire(ResourceDownload::Kind kind) = 0;
  virtual void release(Context* context) = 0;
};

// Pass as AssetCatalog::VerifiedInstallSession::PublishCallback only after its
// catalog authentication succeeds. The callback binds a single selected id to
// its authenticated entry and returns true only after the existing installer
// dispatcher reports durable publication.
struct Context {
  ResourceDownload::Pipeline* pipeline = nullptr;
  const char* selectedId = nullptr;
  const char* deviceId = nullptr;
  const char* firmware = nullptr;
  bool* cancel = nullptr;
  BoundInstallerDispatcher* categoryInstallers = nullptr;
  const uint8_t* selectedPointSizes = nullptr;
  size_t selectedPointSizeCount = 0;
  ResourceDownload::ProgressCallback progress = nullptr;
  void* progressContext = nullptr;
  ResourceDownload::Result lastResult = ResourceDownload::Result::InvalidMetadata;
  uint64_t installedLanguageGeneration = 0;
  AssetCatalog::VerifiedInstallSession* session = nullptr;
};

// Bind the exact authenticated selection to the dispatcher used by Pipeline for
// the duration of one synchronous install. Implementations must clear borrowed
// references when clearBinding() is called.
class BoundInstallerDispatcher : public ResourceDownload::InstallerDispatcher {
 public:
  virtual void bind(const AssetCatalog::Catalog& catalog, const AssetCatalog::Entry& entry, bool* cancel) = 0;
  virtual void clearBinding() = 0;
  virtual bool shouldContinue() const = 0;
  virtual uint64_t installedLanguageGeneration() const { return 0; }
};

class ExistingCategoryInstallerRoutes final : public BoundInstallerDispatcher {
 public:
  void bind(const AssetCatalog::Catalog& catalog, const AssetCatalog::Entry& entry, bool* cancel) override {
    catalog_ = &catalog;
    entry_ = &entry;
    cancel_ = cancel;
    languageGeneration_ = 0;
  }
  void clearBinding() override {
    catalog_ = nullptr;
    entry_ = nullptr;
    cancel_ = nullptr;
  }
  bool install(ResourceDownload::Kind kind, const char* id, const char* version, const char* stagedPath) override;
  bool shouldContinue() const override { return !cancel_ || !*cancel_; }
  uint64_t installedLanguageGeneration() const override { return languageGeneration_; }

 private:
  const AssetCatalog::Catalog* catalog_ = nullptr;
  const AssetCatalog::Entry* entry_ = nullptr;
  bool* cancel_ = nullptr;
  uint64_t languageGeneration_ = 0;
};

AssetCatalog::SequenceStatus publishVerifiedSelection(AssetCatalog::VerifiedInstallSession& session, Context& context);
bool publishSelectedEntry(const AssetCatalog::Catalog& catalog, void* context);
bool publishSelectedBitmapFamily(const AssetCatalog::Catalog& catalog, void* context);
bool publishSelectedNativeFamily(const AssetCatalog::Catalog& catalog, void* context);

}  // namespace VerifiedResourceInstall

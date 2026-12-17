#pragma once

#include "AssetCatalog.h"
#include "ResourceDownloadPipeline.h"

namespace VerifiedResourceInstall {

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
};

bool publishSelectedEntry(const AssetCatalog::Catalog& catalog, void* context);

}  // namespace VerifiedResourceInstall

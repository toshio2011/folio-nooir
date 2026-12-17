#include "AuthenticatedResourceInstall.h"

#include <ResourcePackageAdapter.h>
#include <ResourcePackageBridge.h>

#include <cstring>

namespace VerifiedResourceInstall {
namespace {
constexpr const char* kAllowedHost = "github.com";

class SelectedEntryAuthorizer final : public ResourceDownload::Authorizer {
 public:
  SelectedEntryAuthorizer() = default;

  void bind(const ResourcePackageBridge::Plan& plan, const char* url) {
    plan_ = &plan;
    url_ = url;
  }

  bool authorize(const ResourceDownload::Request& request) override {
    return plan_ && url_ && request.kind == plan_->kind && request.id && std::strcmp(request.id, plan_->id) == 0 &&
           request.version && std::strcmp(request.version, plan_->version) == 0 && request.url &&
           std::strcmp(request.url, url_) == 0 && request.sha256 && std::strcmp(request.sha256, plan_->sha256) == 0 &&
           request.bytes == plan_->bytes && request.allowedHosts && request.allowedHostCount == 1 &&
           std::strcmp(request.allowedHosts[0], kAllowedHost) == 0;
  }

 private:
  const ResourcePackageBridge::Plan* plan_ = nullptr;
  const char* url_ = nullptr;
};
}  // namespace

bool publishSelectedEntry(const AssetCatalog::Catalog& catalog, void* opaque) {
  auto* context = static_cast<Context*>(opaque);
  if (!context || !context->pipeline || !context->categoryInstallers || !context->selectedId || !context->deviceId ||
      !context->firmware || !context->pipeline->usesInstallerDispatcher(*context->categoryInstallers) ||
      catalog.schema != 2 || catalog.count == 0 || catalog.count > AssetCatalog::MAX_ENTRIES)
    return false;

  const AssetCatalog::Entry* selected = nullptr;
  for (size_t i = 0; i < catalog.count; ++i) {
    if (std::strcmp(catalog.entries[i].code, context->selectedId) != 0) continue;
    if (selected) return false;
    selected = &catalog.entries[i];
  }
  if (!selected) return false;

  ResourcePackageBridge::Plan plan{};
  if (AssetCatalog::makeResourcePackagePlan(catalog, *selected, context->deviceId, context->firmware, plan) !=
      ResourcePackageBridge::Result::OK)
    return false;

  // C3 remains bitmap-only. The signed native-font catalog can be inspected,
  // but this capability-disabled target cannot install or activate native faces.
  // Bitmap packages also fail closed until Master supplies the shared family map.
  if (plan.kind == ResourcePackageBridge::Kind::NativeFont ||
      plan.kind == ResourcePackageBridge::Kind::BitmapFont)
    return false;

  char url[256]{};
  if (!ResourcePackageBridge::buildReleaseAssetUrl(plan, url, sizeof(url))) return false;
  SelectedEntryAuthorizer authorizer;
  authorizer.bind(plan, url);
  ResourceDownload::Request request{};
  request.kind = plan.kind;
  request.id = plan.id;
  request.version = plan.version;
  request.url = url;
  request.sha256 = plan.sha256;
  request.bytes = plan.bytes;
  request.allowedHosts = &kAllowedHost;
  request.allowedHostCount = 1;
  context->categoryInstallers->bind(catalog, *selected, context->cancel);
  const auto result = context->pipeline->installAuthorized(request, authorizer, context->cancel);
  context->categoryInstallers->clearBinding();
  return result == ResourceDownload::Result::Installed;
}

}  // namespace VerifiedResourceInstall

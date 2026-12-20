#pragma once

#include <ReleaseAssetPolicy.h>

namespace VerifiedResourceInstall {
class ActivityContextProvider;
ActivityContextProvider* provisionedResourceProvider(release_asset_policy::Target target);
}  // namespace VerifiedResourceInstall

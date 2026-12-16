#include "NooirResourceDownloader.h"

#include <cstdio>
#include <cstring>
#include <utility>

HttpDownloader::DownloadError NooirResourceDownloader::stage(const ResourcePackageBridge::Plan& plan, char* stagedPath,
                                                             const size_t stagedPathCapacity,
                                                             HttpDownloader::ProgressCallback progress,
                                                             bool* cancelFlag) {
  if (!stagedPath || !stagedPathCapacity || !plan.releaseTag[0] || !plan.releaseAssetName[0] || !plan.bytes ||
      std::strlen(plan.sha256) != 64)
    return HttpDownloader::HTTP_ERROR;

  char url[256]{};
  if (!ResourcePackageBridge::buildReleaseAssetUrl(plan, url, sizeof(url))) return HttpDownloader::HTTP_ERROR;

  char path[96]{};
  const int pathSize = std::snprintf(path, sizeof(path), "/.nooir-resource-%s.part", plan.sha256);
  if (pathSize < 0 || static_cast<size_t>(pathSize) >= sizeof(path) || std::strlen(path) >= stagedPathCapacity)
    return HttpDownloader::FILE_ERROR;

  // GitHub's release URL may redirect once to its asset CDN. Both hops still
  // use verified certificates and the host is checked on every redirect.
  static constexpr const char* kAllowedHosts[] = {"github.com", "release-assets.githubusercontent.com"};
  const auto result = HttpDownloader::downloadVerifiedHttpsToFile(url, path, plan.bytes, plan.sha256, kAllowedHosts,
                                                                  sizeof(kAllowedHosts) / sizeof(kAllowedHosts[0]),
                                                                  std::move(progress), cancelFlag);
  if (result == HttpDownloader::OK) std::memcpy(stagedPath, path, static_cast<size_t>(pathSize) + 1);
  return result;
}

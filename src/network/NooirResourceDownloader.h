#pragma once

#include <cstddef>

#include "HttpDownloader.h"
#include "ResourcePackageBridge.h"

class NooirResourceDownloader {
 public:
  // Returns a verified SD staging path. The caller must run the category's
  // existing validator and transaction publisher before promoting it.
  static HttpDownloader::DownloadError stage(const ResourcePackageBridge::Plan& plan, char* stagedPath,
                                             size_t stagedPathCapacity,
                                             HttpDownloader::ProgressCallback progress = nullptr,
                                             bool* cancelFlag = nullptr);
};

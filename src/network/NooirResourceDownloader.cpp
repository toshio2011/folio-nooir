#include "NooirResourceDownloader.h"

#include <Arduino.h>

#include <cstdio>
#include <cstring>
#include <utility>

#if defined(SIMULATOR)
#include <openssl/evp.h>
#else
#include <mbedtls/sha256.h>
#endif

HttpDownloader::DownloadError NooirResourceDownloader::stage(const ResourcePackageBridge::Plan& plan, char* stagedPath,
                                                             const size_t stagedPathCapacity,
                                                             HttpDownloader::ProgressCallback progress,
                                                             bool* cancelFlag) {
  if (stagedPath && stagedPathCapacity) stagedPath[0] = '\0';
  if (!stagedPath || !stagedPathCapacity || !plan.releaseTag[0] || !plan.releaseAssetName[0] || !plan.bytes ||
      std::strlen(plan.sha256) != 64)
    return HttpDownloader::HTTP_ERROR;

  char url[256]{};
  if (!ResourcePackageBridge::buildReleaseAssetUrl(plan, url, sizeof(url))) return HttpDownloader::HTTP_ERROR;

  char path[96]{};
  const int pathSize = std::snprintf(path, sizeof(path), "/.nooir-resource-%s.part", plan.sha256);
  if (pathSize < 0 || static_cast<size_t>(pathSize) >= sizeof(path) ||
      static_cast<size_t>(pathSize) + 1 > stagedPathCapacity)
    return HttpDownloader::FILE_ERROR;

  // The catalog transport is deliberately the existing verified-HTTPS API;
  // do not route resource downloads through the legacy generic downloader.
  static constexpr const char* kAllowedHosts[] = {"github.com", "release-assets.githubusercontent.com"};
  if (ESP.getFreeHeap() < HttpDownloader::MIN_TLS_FREE_HEAP ||
      ESP.getMaxAllocHeap() < HttpDownloader::MIN_TLS_MAX_ALLOC)
    return HttpDownloader::HTTP_ERROR;
  if (Storage.exists(path) && !Storage.remove(path)) return HttpDownloader::FILE_ERROR;
  HalFile file;
  if (!Storage.openFileForWrite("RESOURCE", path, file)) return HttpDownloader::FILE_ERROR;

  size_t downloaded = 0;
  bool digestReady = false;
  uint8_t digest[32]{};
#if defined(SIMULATOR)
  EVP_MD_CTX* sha = EVP_MD_CTX_new();
  digestReady = sha && EVP_DigestInit_ex(sha, EVP_sha256(), nullptr) == 1;
#else
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  digestReady = mbedtls_sha256_starts(&sha, 0) == 0;
#endif
  if (!digestReady) {
#if defined(SIMULATOR)
    EVP_MD_CTX_free(sha);
#else
    mbedtls_sha256_free(&sha);
#endif
    file.close();
    Storage.remove(path);
    return HttpDownloader::HTTP_ERROR;
  }

  const auto onData = [&](const uint8_t* data, const size_t size) {
    if ((!data && size) || size > plan.bytes - downloaded || file.write(data, size) != size) return false;
#if defined(SIMULATOR)
    if (EVP_DigestUpdate(sha, data, size) != 1) return false;
#else
    if (mbedtls_sha256_update(&sha, data, size) != 0) return false;
#endif
    downloaded += size;
    if (progress) progress(downloaded, plan.bytes);
    return true;
  };
  const bool received = HttpDownloader::fetchVerifiedHttps(
      url, onData, kAllowedHosts, sizeof(kAllowedHosts) / sizeof(kAllowedHosts[0]), cancelFlag);

  bool digestOk = false;
#if defined(SIMULATOR)
  unsigned int digestSize = 0;
  digestOk = EVP_DigestFinal_ex(sha, digest, &digestSize) == 1 && digestSize == sizeof(digest);
  EVP_MD_CTX_free(sha);
#else
  digestOk = mbedtls_sha256_finish(&sha, digest) == 0;
  mbedtls_sha256_free(&sha);
#endif
  const bool closed = file.close();
  static constexpr char hex[] = "0123456789abcdef";
  bool hashMatches = digestOk;
  for (size_t i = 0; i < sizeof(digest) && hashMatches; ++i)
    hashMatches = plan.sha256[i * 2] == hex[digest[i] >> 4] && plan.sha256[i * 2 + 1] == hex[digest[i] & 0x0f];
  if (!received || !closed || downloaded != plan.bytes || !hashMatches) {
    Storage.remove(path);
    return received ? HttpDownloader::FILE_ERROR : HttpDownloader::HTTP_ERROR;
  }
  std::memcpy(stagedPath, path, static_cast<size_t>(pathSize) + 1);
  return HttpDownloader::OK;
}

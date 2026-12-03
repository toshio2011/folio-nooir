#pragma once

#include <cstddef>
#include <cstdint>

namespace release_asset_policy {

// Runtime identities shared by the device-aware release contract. X3 and
// Original X4 share the C3 image; the three ESP32-S3 boards never do.
enum class Target : uint8_t { X3, OriginalX4, X4Pro, X4Classic, Picco, Unknown };

// Construct the exact versioned asset name expected for a release tag.
// Tags may have the conventional leading `v`; the asset name omits it.
bool expectedAssetName(Target target, const char* releaseTag, char* output, size_t outputSize);
const char* assetNameSuffix(Target target);

// Older C3 releases published only `firmware.bin`. Keep that compatibility
// for releases before 1.6.8. Newer C3 releases and every S3 target require an
// exact model-specific asset.
bool permitsLegacyC3Asset(Target target, const char* releaseTag);

// The OTA version gate accepts semantic versions with an optional `v` prefix,
// prerelease suffix, or build suffix. Invalid versions fail closed.
bool isNewerVersion(const char* currentVersion, const char* latestVersion);

// Release assets must be served from the repository's canonical GitHub
// download path. The transport still performs normal HTTPS certificate checks.
bool isTrustedAssetUrl(const char* releaseTag, const char* assetName, const char* url);
bool parseSha256Digest(const char* digest, char outputHex[65]);

}  // namespace release_asset_policy

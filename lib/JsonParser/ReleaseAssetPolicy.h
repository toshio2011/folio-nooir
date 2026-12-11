#pragma once

#include <cstddef>
#include <cstdint>

namespace release_asset_policy {

// Runtime identities shared by the device-aware release contract. X3 and
// Original X4 share the C3 image; the three ESP32-S3 boards never do.
enum class Target : uint8_t { X3, OriginalX4, X4Pro, X4Classic, Picco, Unknown };

// Return the fixed device asset filename for a valid release tag. The tag
// identifies the software version; filenames identify device family.
bool expectedAssetName(Target target, const char* releaseTag, char* output, size_t outputSize);
const char* assetFileName(Target target);

// Map the canonical FreeInk BoardProfile name to a release target. Unknown or
// future boards must be rejected rather than falling back to the C3 image.
Target targetForDeviceProfile(const char* profileName);

// True only for the already-validated C3 updater/partition path.
bool hasValidatedC3OtaPath(Target target);

// Resolve the production build's board identity without falling back for an
// unknown non-C3 profile. C3 X3/X4 identity is detected at runtime.
Target targetForRuntimeProfile(bool c3Build, bool x3Detected, const char* profileName);

// Installation is allowed only when the device still matches the identity
// checked before release discovery and has a validated updater path.
bool canInstallForCurrentTarget(Target checkedTarget, Target currentTarget);

enum class NetworkCheckResult : uint8_t { UnsupportedTarget, NetworkFailed, NetworkSucceeded };

// This is the production pre-network gate used by OtaUpdater. Keeping the
// callback lazy lets host tests prove rejected targets never start a request.
template <typename FetchCallback>
NetworkCheckResult fetchReleaseIfSupported(Target target, FetchCallback&& fetch) {
  if (!hasValidatedC3OtaPath(target)) return NetworkCheckResult::UnsupportedTarget;
  return fetch() ? NetworkCheckResult::NetworkSucceeded : NetworkCheckResult::NetworkFailed;
}

// Releases before 1.6.8 may use the C3 `firmware.bin` path without a GitHub
// asset digest. Newer releases and all other device targets require one.
bool permitsLegacyC3Asset(Target target, const char* releaseTag);

// The OTA version gate accepts semantic versions with an optional `v` prefix,
// prerelease suffix, or build suffix. Invalid versions fail closed.
bool isNewerVersion(const char* currentVersion, const char* latestVersion);

// Release assets must be served from the repository's canonical GitHub
// download path. The transport still performs normal HTTPS certificate checks.
bool isTrustedAssetUrl(const char* releaseTag, const char* assetName, const char* url);
bool parseSha256Digest(const char* digest, char outputHex[65]);

}  // namespace release_asset_policy

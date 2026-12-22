#include "SyncV1FileGrantService.h"

#include <cstring>

#include "NearbyVerifiedReceive.h"

namespace SyncV1FileGrantService {
Result process(const SyncV1Https::Session& session, const uint64_t nowMs, size_t& completed, const bool* cancel) {
  return processWith(
      session, nowMs, completed, cancel,
      [](const SyncV1Https::Session& current, const uint64_t currentTime,
         std::array<SyncV1RemoteContract::FileGrant, SyncV1RemoteContract::kMaxPendingFileGrants>& grants,
         size_t& count, const bool* canceled) {
        return SyncV1Https::fetchPendingFileGrants(current, currentTime, grants, count, canceled);
      },
      [](const SyncV1Https::Session& current, const SyncV1RemoteContract::FileGrant& grant, const bool* canceled) {
        NearbyVerifiedReceive::Result transfer = NearbyVerifiedReceive::Result::Invalid;
        if (grant.operation == SyncV1RemoteContract::FileOperation::DownloadToDevice) {
          NearbyVerifiedReceive::Artifact artifact{grant.fileName, grant.bytes, {}};
          for (size_t byte = 0; byte < artifact.sha256.size(); ++byte) {
            const auto hexByte = [&](const char high, const char low) -> uint8_t {
              const auto nibble = [](const char c) -> uint8_t {
                return static_cast<uint8_t>(c <= '9' ? c - '0' : c - 'a' + 10);
              };
              return static_cast<uint8_t>((nibble(high) << 4) | nibble(low));
            };
            artifact.sha256[byte] = hexByte(grant.sha256[byte * 2], grant.sha256[byte * 2 + 1]);
          }
          transfer = NearbyVerifiedReceive::receiveFromRelay(current, grant.fileId, grant.folder, artifact, canceled,
                                                             grant.overwrite);
        } else if (grant.operation == SyncV1RemoteContract::FileOperation::UploadFromDevice) {
          transfer = NearbyVerifiedReceive::sendToRelay(current, grant.fileId, grant.folder, grant.fileName, canceled);
        }
        return transfer == NearbyVerifiedReceive::Result::Ok;
      },
      [](const SyncV1Https::Session& current, const SyncV1RemoteContract::FileGrant& grant, const bool* canceled) {
        return SyncV1Https::acknowledgeFileGrant(current, grant.grantId, "completed", "ok", canceled);
      });
}
}  // namespace SyncV1FileGrantService

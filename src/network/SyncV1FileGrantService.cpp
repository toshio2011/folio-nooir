#include "SyncV1FileGrantService.h"

#include <cstring>

#include "NearbyVerifiedReceive.h"

namespace SyncV1FileGrantService {
Result process(const SyncV1Https::Session& session, const uint64_t nowMs, size_t& completed, const bool* cancel) {
  completed = 0;
  if (!session.mayReceiveFileGrants) return Result::Unauthorized;

  std::array<SyncV1RemoteContract::FileGrant, SyncV1RemoteContract::kMaxPendingFileGrants> grants{};
  size_t count = 0;
  if (!SyncV1Https::fetchPendingFileGrants(session, nowMs, grants, count, cancel)) return Result::TransferFailed;
  if (!count) return Result::NoPending;

  for (size_t i = 0; i < count; ++i) {
    if (cancel && *cancel) return Result::TransferFailed;
    const auto& grant = grants[i];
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
      transfer = NearbyVerifiedReceive::receiveFromRelay(session, grant.fileId, grant.folder, artifact, cancel,
                                                         grant.overwrite);
    } else if (grant.operation == SyncV1RemoteContract::FileOperation::UploadFromDevice) {
      transfer = NearbyVerifiedReceive::sendToRelay(session, grant.fileId, grant.folder, grant.fileName, cancel);
    }

    if (transfer != NearbyVerifiedReceive::Result::Ok) return Result::TransferFailed;
    if (!SyncV1Https::acknowledgeFileGrant(session, grant.grantId, "completed", "ok", cancel))
      return Result::AcknowledgementFailed;
    ++completed;
  }
  return Result::Completed;
}
}  // namespace SyncV1FileGrantService

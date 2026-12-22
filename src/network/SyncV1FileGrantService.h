#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "SyncV1Https.h"

namespace SyncV1FileGrantService {
enum class Result : uint8_t { NoPending, Completed, Unauthorized, TransferFailed, AcknowledgementFailed };

// Keep queue ordering and acknowledgement semantics testable without a live
// relay. The production overload supplies the pinned HTTPS/SD operations.
template <typename FetchPending, typename Transfer, typename Acknowledge>
Result processWith(const SyncV1Https::Session& session, const uint64_t nowMs, size_t& completed, const bool* cancel,
                   FetchPending&& fetchPending, Transfer&& transfer, Acknowledge&& acknowledge) {
  completed = 0;
  if (!session.mayReceiveFileGrants) return Result::Unauthorized;
  std::array<SyncV1RemoteContract::FileGrant, SyncV1RemoteContract::kMaxPendingFileGrants> grants{};
  size_t count = 0;
  if (!fetchPending(session, nowMs, grants, count, cancel)) return Result::TransferFailed;
  if (count > grants.size()) return Result::TransferFailed;
  if (!count) return Result::NoPending;
  for (size_t i = 0; i < count; ++i) {
    if (cancel && *cancel) return Result::TransferFailed;
    const auto& grant = grants[i];
    if (!transfer(session, grant, cancel)) return Result::TransferFailed;
    if (!acknowledge(session, grant, cancel)) return Result::AcknowledgementFailed;
    ++completed;
  }
  return Result::Completed;
}

// Processes the bounded relay queue using the existing verified file
// transport. The relay retains each action until this method acknowledges it,
// so interruption safely retries the same immutable file ID.
Result process(const SyncV1Https::Session& session, uint64_t nowMs, size_t& completed, const bool* cancel = nullptr);
}  // namespace SyncV1FileGrantService

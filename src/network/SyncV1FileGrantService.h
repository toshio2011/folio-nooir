#pragma once

#include <cstddef>
#include <cstdint>

#include "SyncV1Https.h"

namespace SyncV1FileGrantService {
enum class Result : uint8_t { NoPending, Completed, Unauthorized, TransferFailed, AcknowledgementFailed };

// Processes the bounded relay queue using the existing verified file
// transport. The relay retains each action until this method acknowledges it,
// so interruption safely retries the same immutable file ID.
Result process(const SyncV1Https::Session& session, uint64_t nowMs, size_t& completed,
               const bool* cancel = nullptr);
}  // namespace SyncV1FileGrantService

#pragma once

#include <cstdint>

namespace SyncProgressFeed {
enum class Error : uint8_t {
  OK,
  NO_CREDENTIALS,
  UNSUPPORTED,
  NETWORK_ERROR,
  AUTH_FAILED,
  SERVER_ERROR,
  INVALID_RESPONSE,
  LOW_MEMORY,
  CANCELLED,
  ACCOUNT_MISMATCH,
  STORAGE_ERROR,
  QUEUE_FULL,
};

struct PageResult {
  uint32_t cursor = 0;
  uint8_t received = 0;
  bool more = false;
};

// Fetch and durably park one bounded page. The account-wide cursor advances
// only after every returned position is parked and the cursor file is saved.
// Replaying a page after a storage failure is idempotent.
Error pullNextPage(PageResult& out);
}  // namespace SyncProgressFeed

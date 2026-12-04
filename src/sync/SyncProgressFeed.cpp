#include "SyncProgressFeed.h"

#include <KOReaderCredentialStore.h>

#include "SyncParked.h"
#include "SyncState.h"
#include "KOReaderSyncClient.h"

namespace SyncProgressFeed {
namespace {
struct ParkContext {
  uint8_t received = 0;
  bool storageFailed = false;
  bool unrepresentable = false;
  bool queueFull = false;
};

bool parkChange(const KOReaderProgressChangeView& change, void* context) {
  auto& state = *static_cast<ParkContext*>(context);
  if (!SyncParked::canRepresent(change)) {
    state.unrepresentable = true;
    return false;
  }
  if (!SyncParked::park(change, false, &state.queueFull)) {
    if (state.queueFull) return false;
    state.storageFailed = true;
    return false;
  }
  ++state.received;
  return true;
}

Error mapClientError(const KOReaderSyncClient::Error error, const bool storageFailed, const bool unrepresentable,
                     const bool queueFull) {
  if (storageFailed) return Error::STORAGE_ERROR;
  if (unrepresentable) return Error::INVALID_RESPONSE;
  if (queueFull) return Error::QUEUE_FULL;
  switch (error) {
    case KOReaderSyncClient::OK:
      return Error::OK;
    case KOReaderSyncClient::NO_CREDENTIALS:
      return Error::NO_CREDENTIALS;
    case KOReaderSyncClient::UNSUPPORTED:
      return Error::UNSUPPORTED;
    case KOReaderSyncClient::NETWORK_ERROR:
      return Error::NETWORK_ERROR;
    case KOReaderSyncClient::AUTH_FAILED:
      return Error::AUTH_FAILED;
    case KOReaderSyncClient::SERVER_ERROR:
      return Error::SERVER_ERROR;
    case KOReaderSyncClient::LOW_MEMORY:
      return Error::LOW_MEMORY;
    case KOReaderSyncClient::CANCELLED:
      return Error::CANCELLED;
    case KOReaderSyncClient::ACCOUNT_MISMATCH:
      return Error::ACCOUNT_MISMATCH;
    case KOReaderSyncClient::JSON_ERROR:
    case KOReaderSyncClient::NOT_FOUND:
    case KOReaderSyncClient::USER_EXISTS:
      return Error::INVALID_RESPONSE;
  }
  return Error::SERVER_ERROR;
}
}  // namespace

Error pullNextPage(PageResult& out) {
  if (!KOREADER_STORE.hasCredentials()) return Error::NO_CREDENTIALS;

  // This also clears positions from a previous account before any new response
  // can be parked under the shared local id map.
  const SyncState currentState = SyncState::load();
  SyncScope scope;
  if (!SyncState::findScope("/", scope)) {
    scope.path = "/";
    // Persist the account identity before appending its first scope.
    if (!currentState.save()) return Error::STORAGE_ERROR;
  }

  ParkContext context;
  KOReaderProgressChangesPage page;
  const KOReaderSyncClient::Error clientError =
      KOReaderSyncClient::getProgressChanges(scope.cursor, parkChange, &context, page);
  if (clientError != KOReaderSyncClient::OK)
    return mapClientError(clientError, context.storageFailed, context.unrepresentable, context.queueFull);

  scope.cursor = page.cursor;
  if (!SyncState::putScope(scope)) return Error::STORAGE_ERROR;

  PageResult completed;
  completed.cursor = page.cursor;
  completed.received = context.received;
  completed.more = page.more;
  out = completed;
  return Error::OK;
}
}  // namespace SyncProgressFeed

#pragma once

#include <string>

#include "BookStateStore.h"
#include "RecentBooksStore.h"
#include "util/BookCacheUtils.h"
#include "sync/SyncPending.h"

// Reset the per-book reader position first, then its shelf and statistics
// summaries. Each layer reports persistence failures to the caller.
inline bool resetBookReadingProgress(const std::string& path) {
  // Do not make the on-card position reset if the shelf history is in an
  // uncertain recovery state and cannot safely persist its matching reset.
  if (!RECENT_BOOKS.automaticWritesAllowed()) return false;
  if (!resetBookProgress(path)) return false;
  const bool bookStateSaved = BOOK_STATES.reset(path);
  const bool recentStateSaved = RECENT_BOOKS.resetReading(path);
  // The page position has been reset on-card. Queue that change even when a
  // later summary write fails; stats are queued only when their own durable
  // BookState reset succeeded.
  uint8_t pendingBits = SyncPending::PROGRESS_BIT;
  if (bookStateSaved) pendingBits |= SyncPending::STATS_BIT;
  SyncPending::mark(path, pendingBits);
  return bookStateSaved && recentStateSaved;
}

#pragma once

#include "KOReaderSyncClient.h"

#include <cstddef>
#include <cstdint>

// Bounded decoder for CrossPoint Sync's /api/v1/progress/changes response.
// The callback API keeps page storage out of the caller and reuses one change
// record, avoiding a vector of strings on the C3 heap.
namespace KOReaderProgressChangeFeed {
constexpr size_t MAX_RESPONSE_BYTES = 8 * 1024;
constexpr size_t MAX_CHANGES_PER_PAGE = 20;
constexpr size_t MAX_DOCUMENT_BYTES = 64;
constexpr size_t MAX_PROGRESS_BYTES = 4096;
constexpr size_t MAX_DEVICE_BYTES = 64;

enum class ParseResult : uint8_t { OK, INVALID_JSON, INVALID_SCHEMA, LOW_MEMORY, VISITOR_STOPPED };

// `json` is mutable because ArduinoJson can parse strings in place and avoid
// duplicating response text into its document pool. `outPage` is unchanged on
// failure. No visitor is called unless the entire page is structurally valid.
ParseResult parse(char* json, size_t length, uint32_t since, KOReaderProgressChangeVisitor visitor, void* context,
                  KOReaderProgressChangesPage& outPage);
}  // namespace KOReaderProgressChangeFeed

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "KOReaderSyncClient.h"

namespace KOReaderSessionAckParser {
constexpr size_t MAX_RESPONSE_BYTES = 2048;
constexpr size_t MAX_IDS = 20;

enum class Result : uint8_t { OK, INVALID_JSON, INVALID_SCHEMA };

// Parse a bounded session upload acknowledgment. Outputs are replaced only
// when the complete accepted/refused lists pass validation.
Result parse(const char* json, size_t length, std::vector<std::string>& acknowledged,
             std::vector<KOReaderRejectedSession>& rejected);
}  // namespace KOReaderSessionAckParser

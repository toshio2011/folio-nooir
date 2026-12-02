#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace ReadingJournalStore {

constexpr size_t MAX_NOTE_BYTES = 512;

// Journal entries are stored one bounded sidecar per calendar date, so
// opening a date never loads the full reading history into RAM.
bool load(uint32_t dateKey, std::string& note);
bool save(uint32_t dateKey, const std::string& note);

}  // namespace ReadingJournalStore

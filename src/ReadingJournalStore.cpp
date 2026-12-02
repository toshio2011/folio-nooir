#include "ReadingJournalStore.h"

#include <ArduinoJson.h>
#include <HalStorage.h>
#include <Logging.h>
#include <PersistableStore.h>

#include <array>
#include <cstdio>
#include <cstring>

#include "util/StatisticsDate.h"

namespace {
constexpr char JOURNAL_DIRECTORY[] = "/.crosspoint/journal";
constexpr size_t MAX_DOCUMENT_BYTES = 1024;

bool getPath(const uint32_t dateKey, char* output, const size_t outputSize) {
  if (!StatisticsDate::isValid(dateKey) || !output || outputSize < 40) return false;
  const int written = std::snprintf(output, outputSize, "%s/%08lu.json", JOURNAL_DIRECTORY,
                                    static_cast<unsigned long>(dateKey));
  return written > 0 && static_cast<size_t>(written) < outputSize;
}

enum class CandidateResult : uint8_t { Missing, Uncertain, Invalid, Valid };

CandidateResult readCandidate(const char* path, const uint32_t expectedDate, std::string& note) {
  String json;
  const HalStorageReadStatus status = Storage.readFileChecked(path, json, MAX_DOCUMENT_BYTES);
  if (status == HalStorageReadStatus::NotFound || status == HalStorageReadStatus::ParentMissing)
    return CandidateResult::Missing;
  if (status != HalStorageReadStatus::Success) return CandidateResult::Uncertain;

  JsonDocument document;
  if (deserializeJson(document, json)) return CandidateResult::Invalid;
  const JsonVariantConst root = document.as<JsonVariantConst>();
  if (!root.is<JsonObjectConst>() || root["schema"].as<uint8_t>() != 1 ||
      root["date"].as<uint32_t>() != expectedDate || !root["note"].is<const char*>())
    return CandidateResult::Invalid;
  const char* value = root["note"].as<const char*>();
  const size_t length = std::strlen(value);
  if (length > ReadingJournalStore::MAX_NOTE_BYTES) return CandidateResult::Invalid;
  note.assign(value, length);
  return CandidateResult::Valid;
}

bool validNote(const std::string& note) {
  if (note.size() > ReadingJournalStore::MAX_NOTE_BYTES) return false;
  for (const unsigned char value : note) {
    if ((value < 0x20 && value != '\n' && value != '\r' && value != '\t') || value == 0x7f) return false;
  }
  return true;
}
}  // namespace

bool ReadingJournalStore::load(const uint32_t dateKey, std::string& note) {
  note.clear();
  char primary[48];
  if (!getPath(dateKey, primary, sizeof(primary))) return false;
  const std::array<std::string, 3> candidates = {primary, std::string(primary) + ".bak",
                                                 std::string(primary) + ".tmp"};
  bool anyCandidate = false;
  bool uncertain = false;
  for (size_t index = 0; index < candidates.size(); ++index) {
    std::string recovered;
    const CandidateResult result = readCandidate(candidates[index].c_str(), dateKey, recovered);
    if (result == CandidateResult::Missing) continue;
    anyCandidate = true;
    if (result == CandidateResult::Uncertain) {
      uncertain = true;
      continue;
    }
    if (result == CandidateResult::Invalid) continue;
    note = std::move(recovered);
    if (index > 0) LOG_INF("JOURNAL", "Recovered journal date=%lu from candidate=%u",
                          static_cast<unsigned long>(dateKey), static_cast<unsigned>(index));
    return true;
  }
  // An absent date is an empty journal. Existing but unreadable or malformed
  // data must not be silently replaced by a later edit.
  return !anyCandidate && !uncertain;
}

bool ReadingJournalStore::save(const uint32_t dateKey, const std::string& note) {
  if (!validNote(note)) return false;
  std::string previous;
  if (!load(dateKey, previous)) return false;
  if (previous == note) return true;

  char path[48];
  if (!getPath(dateKey, path, sizeof(path)) || !Storage.ensureDirectoryExists(JOURNAL_DIRECTORY)) return false;
  JsonDocument document;
  document["schema"] = 1;
  document["date"] = dateKey;
  document["note"] = note;
  const bool saved = PersistableStoreBase::writeDocToFile(path, document);
  if (!saved) LOG_ERR("JOURNAL", "Failed to save journal date=%lu", static_cast<unsigned long>(dateKey));
  return saved;
}

#include "BookReviewStore.h"

#include <HalStorage.h>
#include <Logging.h>
#include <PersistableStore.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace {
constexpr const char* kDirectory = "/.crosspoint/book-reviews";
constexpr uint8_t kSchemaVersion = 1;
constexpr size_t kMaxReviewDocumentBytes = 4096;

std::string boundedReview(const std::string& review) {
  size_t length = std::min(review.size(), BookReviewStore::MAX_REVIEW_BYTES);
  if (length < review.size()) {
    while (length > 0 && (static_cast<unsigned char>(review[length]) & 0xC0u) == 0x80u) --length;
  }
  return review.substr(0, length);
}

std::string filePathFor(const std::string& bookPath) {
  uint64_t hash = 14695981039346656037ull;
  for (const unsigned char byte : bookPath) {
    hash ^= byte;
    hash *= 1099511628211ull;
  }
  char name[48];
  std::snprintf(name, sizeof(name), "%s/%016llx.json", kDirectory,
                static_cast<unsigned long long>(hash));
  return name;
}

bool anyCandidateExists(const std::string& path) {
  const std::string candidates[] = {path, path + ".bak", path + ".tmp"};
  for (const auto& candidate : candidates) {
    if (Storage.exists(candidate.c_str())) return true;
  }
  return false;
}

bool verifyExisting(const std::string& filePath, const std::string& bookPath, std::string* review) {
  // Review sidecars are intentionally tiny. Keep them out of the generic
  // unbounded JSON reader so a damaged or hand-edited SD file cannot consume
  // library-sized heap while the shelf is opening.
  const std::string candidates[] = {filePath, filePath + ".bak", filePath + ".tmp"};
  for (size_t index = 0; index < std::size(candidates); ++index) {
    String json;
    const HalStorageReadStatus status = Storage.readFileChecked(
        candidates[index].c_str(), json, kMaxReviewDocumentBytes);
    if (status == HalStorageReadStatus::NotFound || status == HalStorageReadStatus::ParentMissing) continue;
    if (status != HalStorageReadStatus::Success) {
      LOG_ERR("BREV", "Review candidate unavailable or oversized: %s", candidates[index].c_str());
      continue;
    }

    JsonDocument document;
    const auto error = deserializeJson(document, json);
    if (error) continue;
    const JsonVariantConst storedPath = document["bookPath"];
    const JsonVariantConst storedReview = document["review"];
    if ((document["schema"] | static_cast<uint8_t>(0)) != kSchemaVersion ||
        !storedPath.is<const char*>() || std::strcmp(storedPath.as<const char*>(), bookPath.c_str()) != 0 ||
        !storedReview.is<const char*>()) {
      LOG_ERR("BREV", "Refused invalid or colliding review file for %s", bookPath.c_str());
      continue;
    }
    if (review) *review = boundedReview(storedReview.as<const char*>());
    if (index != 0) {
      LOG_INF("BREV", "Recovered review sidecar from candidate %u", static_cast<unsigned>(index));
    }
    return true;
  }
  return false;
}

bool removeCandidates(const std::string& path) {
  bool success = true;
  const std::string candidates[] = {path, path + ".bak", path + ".tmp"};
  for (const auto& candidate : candidates) {
    if (Storage.exists(candidate.c_str()) && !Storage.remove(candidate.c_str())) success = false;
  }
  return success;
}
}  // namespace

bool BookReviewStore::load(const std::string& bookPath, std::string& review) {
  review.clear();
  if (bookPath.empty()) return false;
  const std::string filePath = filePathFor(bookPath);
  if (!anyCandidateExists(filePath)) return true;
  return verifyExisting(filePath, bookPath, &review);
}

bool BookReviewStore::save(const std::string& bookPath, const std::string& review) {
  if (bookPath.empty()) return false;
  const std::string filePath = filePathFor(bookPath);
  const std::string bounded = boundedReview(review);
  if (bounded.empty()) {
    if (!anyCandidateExists(filePath)) return true;
    if (!verifyExisting(filePath, bookPath, nullptr)) return false;
    return removeCandidates(filePath);
  }

  if (anyCandidateExists(filePath) && !verifyExisting(filePath, bookPath, nullptr)) return false;
  JsonDocument document;
  document["schema"] = kSchemaVersion;
  document["bookPath"] = bookPath;
  document["review"] = bounded;
  return PersistableStoreBase::writeDocToFile(filePath.c_str(), document);
}

bool BookReviewStore::remove(const std::string& bookPath) {
  if (bookPath.empty()) return false;
  const std::string filePath = filePathFor(bookPath);
  if (!anyCandidateExists(filePath)) return true;
  if (!verifyExisting(filePath, bookPath, nullptr)) return false;
  return removeCandidates(filePath);
}

bool BookReviewStore::move(const std::string& oldBookPath, const std::string& newBookPath) {
  if (oldBookPath.empty() || newBookPath.empty()) return false;
  if (oldBookPath == newBookPath) return true;
  std::string review;
  if (!load(oldBookPath, review)) return false;
  if (review.empty()) return true;
  std::string destination;
  if (!load(newBookPath, destination) || !destination.empty()) return false;
  return save(newBookPath, review) && remove(oldBookPath);
}

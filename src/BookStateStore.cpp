#include "BookStateStore.h"

#include <algorithm>

#include "HalClock.h"
#include "Logging.h"
#include "util/StatisticsDate.h"

namespace {
std::string boundedReview(const std::string& review) {
  size_t length = std::min(review.size(), BookStateStore::MAX_PERSONAL_REVIEW_BYTES);
  if (length < review.size()) {
    while (length > 0 && (static_cast<unsigned char>(review[length]) & 0xC0u) == 0x80u) --length;
  }
  return review.substr(0, length);
}
}  // namespace

void BookStateStore::toJson(JsonDocument& doc) const {
  JsonArray array = doc["books"].to<JsonArray>();
  for (const auto& book : books) {
    JsonObject item = array.add<JsonObject>();
    item["path"] = book.path;
    item["status"] = static_cast<uint8_t>(book.status);
    item["progress"] = book.progressPercent;
    item["startDate"] = book.startDate;
    item["finishDate"] = book.finishDate;
    item["lastOpenedDate"] = book.lastOpenedDate;
    item["readingSeconds"] = book.readingSeconds;
    item["sessions"] = book.readingSessions;
    item["pagesTurned"] = book.pagesTurned;
    item["rating"] = book.rating;
    if (book.favorite) item["favorite"] = true;
    if (!book.review.empty()) item["review"] = book.review;
  }
}

bool BookStateStore::fromJson(JsonVariantConst doc) {
  books.clear();
  JsonArrayConst array = doc["books"].as<JsonArrayConst>();
  books.reserve(std::min<size_t>(array.size(), 128));
  for (JsonObjectConst item : array) {
    const char* path = item["path"] | "";
    if (!path[0]) continue;
    BookState state;
    state.path = path;
    state.status = static_cast<BookStatus>(std::min<uint8_t>(item["status"] | 0, 3));
    state.progressPercent = std::min<uint8_t>(item["progress"] | 0, 100);
    state.startDate = item["startDate"] | 0;
    state.finishDate = item["finishDate"] | 0;
    state.lastOpenedDate = item["lastOpenedDate"] | 0;
    state.readingSeconds = item["readingSeconds"] | 0;
    state.readingSessions = item["sessions"] | 0;
    state.pagesTurned = item["pagesTurned"] | 0;
    state.rating = std::min<uint8_t>(item["rating"] | 0, 5);
    state.favorite = item["favorite"] | false;
    const char* review = item["review"] | "";
    state.review = boundedReview(review);
    books.push_back(std::move(state));
  }
  return true;
}

BookState& BookStateStore::ensure(const std::string& path) {
  auto it = std::find_if(books.begin(), books.end(), [&](const BookState& state) { return state.path == path; });
  if (it != books.end()) return *it;
  books.push_back(BookState{});
  books.back().path = path;
  return books.back();
}

const BookState* BookStateStore::find(const std::string& path) const {
  const auto it = std::find_if(books.begin(), books.end(), [&](const BookState& state) { return state.path == path; });
  return it == books.end() ? nullptr : &*it;
}

void BookStateStore::recordReading(const std::string& path, const uint8_t progress, const uint32_t elapsedSeconds,
                                   const uint32_t pagesTurned) {
  const bool isNewBook = find(path) == nullptr;
  BookState& state = ensure(path);
  const BookStatus oldStatus = state.status;
  const uint8_t oldProgressPercent = state.progressPercent;
  const uint32_t oldStartDate = state.startDate;
  const uint32_t oldFinishDate = state.finishDate;
  const uint32_t oldLastOpenedDate = state.lastOpenedDate;
  const uint32_t oldReadingSeconds = state.readingSeconds;
  const uint16_t oldReadingSessions = state.readingSessions;
  const uint32_t oldPagesTurned = state.pagesTurned;
  const uint8_t oldRating = state.rating;
  const uint32_t today = halClock.getDateKey();
  state.progressPercent = std::min<uint8_t>(progress, 100);
  state.lastOpenedDate = today;
  if (state.progressPercent >= 100) {
    state.status = BookStatus::Finished;
    if (state.finishDate == 0) state.finishDate = today;
  } else if (state.progressPercent > 0 && state.status != BookStatus::OnHold) {
    state.status = BookStatus::Reading;
    if (state.startDate == 0) state.startDate = today;
    state.finishDate = 0;
  }
  if (elapsedSeconds > 0) {
    state.readingSeconds += std::min<uint32_t>(elapsedSeconds, UINT32_MAX - state.readingSeconds);
    if (state.readingSessions < UINT16_MAX) ++state.readingSessions;
  }
  state.pagesTurned += std::min<uint32_t>(pagesTurned, UINT32_MAX - state.pagesTurned);
  const bool changed = isNewBook || oldStatus != state.status || oldProgressPercent != state.progressPercent ||
                       oldStartDate != state.startDate || oldFinishDate != state.finishDate ||
                       oldLastOpenedDate != state.lastOpenedDate || oldReadingSeconds != state.readingSeconds ||
                       oldReadingSessions != state.readingSessions || oldPagesTurned != state.pagesTurned ||
                       oldRating != state.rating;
  if (changed && !saveToFile()) LOG_ERR("BST", "Failed to save reading state");
}

bool BookStateStore::updateEditable(const std::string& path, const BookStatus status, const uint8_t progress,
                                    const uint32_t startDate, const uint32_t finishDate) {
  if (path.empty()) return false;
  BookState& state = ensure(path);
  state.progressPercent = std::min<uint8_t>(progress, 100);
  state.status = status;
  state.startDate = startDate;
  state.finishDate = finishDate;
  if (state.progressPercent >= 100) state.status = BookStatus::Finished;
  if (state.status == BookStatus::Finished) state.progressPercent = 100;
  if (state.status != BookStatus::Finished && state.progressPercent < 100) state.finishDate = finishDate;
  if (!saveToFile()) {
    LOG_ERR("BST", "Failed to save edited book state: %s", path.c_str());
    return false;
  }
  return true;
}

bool BookStateStore::updateDates(const std::string& path, const uint32_t startDate, const uint32_t finishDate,
                                 const uint32_t lastReadDate) {
  if (path.empty()) return false;

  BookState& state = ensure(path);
  const bool validStart = startDate == state.startDate || startDate == 0 || StatisticsDate::isValid(startDate);
  const bool validFinish = finishDate == state.finishDate || finishDate == 0 || StatisticsDate::isValid(finishDate);
  const bool validLastRead =
      lastReadDate == state.lastOpenedDate || lastReadDate == 0 || StatisticsDate::isValid(lastReadDate);
  if (!validStart || !validFinish || !validLastRead) return false;
  if (state.startDate == startDate && state.finishDate == finishDate && state.lastOpenedDate == lastReadDate)
    return true;
  state.startDate = startDate;
  state.finishDate = finishDate;
  state.lastOpenedDate = lastReadDate;
  if (!saveToFile()) {
    LOG_ERR("BST", "Failed to save edited book dates: %s", path.c_str());
    return false;
  }
  return true;
}

bool BookStateStore::updateRating(const std::string& path, const uint8_t rating) {
  if (path.empty()) return false;
  const BookState* existing = find(path);
  const bool hadState = existing != nullptr;
  if (!hadState && rating == 0) return true;
  const uint8_t previousRating = existing ? existing->rating : 0;
  BookState& state = ensure(path);
  const uint8_t boundedRating = std::min<uint8_t>(rating, 5);
  if (state.rating == boundedRating) return true;
  state.rating = boundedRating;
  if (!saveToFile()) {
    if (hadState) state.rating = previousRating;
    else books.pop_back();
    LOG_ERR("BST", "Failed to save book rating: %s", path.c_str());
    return false;
  }
  return true;
}

bool BookStateStore::updateFavorite(const std::string& path, const bool favorite) {
  if (path.empty()) return false;
  const BookState* existing = find(path);
  const bool hadState = existing != nullptr;
  if (!hadState && !favorite) return true;
  const bool previousFavorite = existing ? existing->favorite : false;
  BookState& state = ensure(path);
  if (state.favorite == favorite) return true;
  state.favorite = favorite;
  if (!saveToFile()) {
    if (hadState) state.favorite = previousFavorite;
    else books.pop_back();
    LOG_ERR("BST", "Failed to save book favorite: %s", path.c_str());
    return false;
  }
  return true;
}

bool BookStateStore::updateReview(const std::string& path, const std::string& review) {
  if (path.empty()) return false;
  const std::string bounded = boundedReview(review);
  const BookState* existing = find(path);
  const bool hadState = existing != nullptr;
  if (!hadState && bounded.empty()) return true;
  const std::string previousReview = existing ? existing->review : std::string{};
  BookState& state = ensure(path);
  if (state.review == bounded) return true;
  state.review = bounded;
  if (!saveToFile()) {
    if (hadState) state.review = previousReview;
    else books.pop_back();
    LOG_ERR("BST", "Failed to save personal book review: %s", path.c_str());
    return false;
  }
  return true;
}

void BookStateStore::setStatus(const std::string& path, const BookStatus status) {
  BookState& state = ensure(path);
  const uint32_t today = halClock.getDateKey();
  state.status = status;
  if (status == BookStatus::Finished) {
    state.progressPercent = 100;
    if (state.startDate == 0) state.startDate = today;
    state.finishDate = today;
  } else {
    if (state.progressPercent >= 100) state.progressPercent = 99;
    if (status == BookStatus::Reading && state.startDate == 0) state.startDate = today;
    if (status != BookStatus::Finished) state.finishDate = 0;
  }
  saveToFile();
}

bool BookStateStore::reset(const std::string& path) {
  if (path.empty()) return false;
  const auto existing = std::find_if(books.begin(), books.end(), [&](const BookState& state) {
    return state.path == path;
  });
  const bool hadState = existing != books.end();
  const BookState previous = hadState ? *existing : BookState{};
  BookState& state = ensure(path);
  // Reading progress can be reset without discarding personal book data.
  state = BookState{};
  state.path = path;
  state.rating = previous.rating;
  state.favorite = previous.favorite;
  state.review = previous.review;
  if (saveToFile()) return true;

  const auto updated = std::find_if(books.begin(), books.end(), [&](const BookState& item) {
    return item.path == path;
  });
  if (updated != books.end()) {
    if (hadState) {
      *updated = previous;
    } else {
      books.erase(updated);
    }
  }
  LOG_ERR("BST", "Failed to reset book state: %s", path.c_str());
  return false;
}

bool BookStateStore::removeByPath(const std::string& path) {
  const auto it = std::find_if(books.begin(), books.end(), [&](const BookState& state) { return state.path == path; });
  if (it == books.end()) return true;
  books.erase(it);
  if (!saveToFile()) {
    LOG_ERR("BST", "Failed to persist removed book state: %s", path.c_str());
    return false;
  }
  return true;
}

bool BookStateStore::clearAll() {
  if (books.empty()) return true;
  books.clear();
  if (!saveToFile()) {
    LOG_ERR("BST", "Failed to persist cleared book states");
    return false;
  }
  return true;
}

void BookStateStore::updatePath(const std::string& oldPath, const std::string& newPath) {
  auto it = std::find_if(books.begin(), books.end(), [&](const BookState& state) { return state.path == oldPath; });
  if (it == books.end()) return;
  it->path = newPath;
  saveToFile();
}

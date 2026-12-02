#include "BookMetadataOverridesStore.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "Logging.h"

namespace {
constexpr size_t MAX_TITLE = 192;
constexpr size_t MAX_AUTHOR = 128;
constexpr size_t MAX_SYNOPSIS = 4096;
constexpr size_t MAX_TAG_BYTES = BookMetadataOverridesStore::MAX_TAGS_BYTES;
constexpr size_t MAX_TAG_COUNT = BookMetadataOverridesStore::MAX_TAG_COUNT;
constexpr size_t MAX_TAG_LABEL_BYTES = 24;
constexpr size_t MAX_COLLECTION_BYTES = BookMetadataOverridesStore::MAX_COLLECTION_BYTES;

std::string bounded(const std::string& value, const size_t limit) { return value.substr(0, limit); }

std::string fold(const std::string& value) {
  std::string result = value;
  std::transform(result.begin(), result.end(), result.begin(), [](const unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return result;
}

bool normalizeTags(const std::string& input, std::string& output) {
  if (input.size() > MAX_TAG_BYTES) return false;
  output.clear();
  size_t start = 0;
  size_t count = 0;
  while (start <= input.size()) {
    const size_t end = input.find(',', start);
    const size_t stop = end == std::string::npos ? input.size() : end;
    size_t first = start;
    size_t last = stop;
    while (first < last && std::isspace(static_cast<unsigned char>(input[first]))) ++first;
    while (last > first && std::isspace(static_cast<unsigned char>(input[last - 1]))) --last;
    if (last > first) {
      const std::string tag = input.substr(first, last - first);
      if (tag.size() > MAX_TAG_LABEL_BYTES) return false;
      for (const unsigned char c : tag) {
        if (c < 0x20 || c == 0x7f) return false;
      }
      const std::string folded = fold(tag);
      bool duplicate = false;
      size_t existingStart = 0;
      while (existingStart < output.size()) {
        const size_t existingEnd = output.find(',', existingStart);
        const std::string existing = output.substr(existingStart, existingEnd == std::string::npos
                                                                      ? std::string::npos
                                                                      : existingEnd - existingStart);
        if (fold(existing) == folded) {
          duplicate = true;
          break;
        }
        if (existingEnd == std::string::npos) break;
        existingStart = existingEnd + 1;
      }
      if (!duplicate) {
        if (++count > MAX_TAG_COUNT) return false;
        if (!output.empty()) output.push_back(',');
        output += tag;
      }
    }
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return true;
}

bool normalizeCollection(const std::string& input, std::string& output) {
  if (input.size() > MAX_COLLECTION_BYTES) return false;
  size_t first = 0;
  size_t last = input.size();
  while (first < last && std::isspace(static_cast<unsigned char>(input[first]))) ++first;
  while (last > first && std::isspace(static_cast<unsigned char>(input[last - 1]))) --last;
  for (size_t i = first; i < last; ++i) {
    const unsigned char c = static_cast<unsigned char>(input[i]);
    if (c < 0x20 || c == 0x7f) return false;
  }
  output.assign(input, first, last - first);
  return true;
}

void appendUnique(std::vector<std::string>& values, const std::string& value, const size_t limit) {
  if (value.empty() || values.size() >= limit) return;
  const std::string folded = fold(value);
  if (std::find_if(values.begin(), values.end(), [&](const std::string& current) {
        return fold(current) == folded;
      }) == values.end()) {
    values.push_back(value);
  }
}

void appendTags(std::vector<std::string>& values, const std::string& tags, const size_t limit) {
  size_t start = 0;
  while (start < tags.size() && values.size() < limit) {
    const size_t end = tags.find(',', start);
    appendUnique(values, tags.substr(start, end == std::string::npos ? std::string::npos : end - start), limit);
    if (end == std::string::npos) break;
    start = end + 1;
  }
}
}  // namespace

void BookMetadataOverridesStore::toJson(JsonDocument& doc) const {
  JsonArray array = doc["books"].to<JsonArray>();
  for (const auto& entry : entries) {
    JsonObject item = array.add<JsonObject>();
    item["path"] = entry.path;
    item["title"] = entry.title;
    item["author"] = entry.author;
    item["synopsis"] = entry.synopsis;
    item["tags"] = entry.tags;
    item["collection"] = entry.collection;
  }
}

bool BookMetadataOverridesStore::fromJson(JsonVariantConst doc) {
  entries.clear();
  JsonArrayConst array = doc["books"].as<JsonArrayConst>();
  entries.reserve(array.size());
  for (JsonObjectConst item : array) {
    const char* path = item["path"] | "";
    if (!path[0]) continue;
    BookMetadataOverride entry;
    entry.path = path;
    entry.title = bounded(std::string(item["title"] | ""), MAX_TITLE);
    entry.author = bounded(std::string(item["author"] | ""), MAX_AUTHOR);
    entry.synopsis = bounded(std::string(item["synopsis"] | ""), MAX_SYNOPSIS);
    const std::string storedTags(item["tags"] | "");
    if (!normalizeTags(storedTags, entry.tags)) entry.tags.clear();
    const std::string storedCollection(item["collection"] | "");
    if (!normalizeCollection(storedCollection, entry.collection)) entry.collection.clear();
    entries.push_back(std::move(entry));
  }
  return true;
}

const BookMetadataOverride* BookMetadataOverridesStore::find(const std::string& path) const {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const BookMetadataOverride& entry) {
    return entry.path == path;
  });
  return it == entries.end() ? nullptr : &*it;
}

bool BookMetadataOverridesStore::update(const std::string& path, const std::string& title,
                                        const std::string& author, const std::string& synopsis,
                                        const std::string* tags, const std::string* collection) {
  if (path.empty()) return false;
  std::string normalizedTags;
  if (tags && !normalizeTags(*tags, normalizedTags)) return false;
  std::string normalizedCollection;
  if (collection && !normalizeCollection(*collection, normalizedCollection)) return false;
  auto it = std::find_if(entries.begin(), entries.end(), [&](const BookMetadataOverride& entry) {
    return entry.path == path;
  });
  const bool inserted = it == entries.end();
  BookMetadataOverride previous;
  if (!inserted) previous = *it;
  if (inserted) {
    BookMetadataOverride entry{path, bounded(title, MAX_TITLE), bounded(author, MAX_AUTHOR),
                               bounded(synopsis, MAX_SYNOPSIS), "", ""};
    if (tags) entry.tags = std::move(normalizedTags);
    if (collection) entry.collection = std::move(normalizedCollection);
    entries.push_back(std::move(entry));
  } else {
    it->title = bounded(title, MAX_TITLE);
    it->author = bounded(author, MAX_AUTHOR);
    it->synopsis = bounded(synopsis, MAX_SYNOPSIS);
    if (tags) it->tags = std::move(normalizedTags);
    if (collection) it->collection = std::move(normalizedCollection);
  }
  if (!saveToFile()) {
    if (inserted) {
      entries.pop_back();
    } else {
      *it = std::move(previous);
    }
    LOG_ERR("BMO", "Failed to save metadata override: %s", path.c_str());
    return false;
  }
  return true;
}

std::vector<std::string> BookMetadataOverridesStore::listTags(const size_t limit) const {
  std::vector<std::string> result;
  result.reserve(std::min(limit, MAX_TAG_COUNT * entries.size()));
  for (const auto& entry : entries) {
    appendTags(result, entry.tags, limit);
    if (result.size() >= limit) break;
  }
  std::sort(result.begin(), result.end(), [](const std::string& left, const std::string& right) {
    return fold(left) < fold(right);
  });
  return result;
}

std::vector<std::string> BookMetadataOverridesStore::listCollections(const size_t limit) const {
  std::vector<std::string> result;
  result.reserve(std::min(limit, entries.size()));
  for (const auto& entry : entries) {
    appendUnique(result, entry.collection, limit);
    if (result.size() >= limit) break;
  }
  std::sort(result.begin(), result.end(), [](const std::string& left, const std::string& right) {
    return fold(left) < fold(right);
  });
  return result;
}

bool BookMetadataOverridesStore::removeByPath(const std::string& path) {
  const auto it = std::find_if(entries.begin(), entries.end(), [&](const BookMetadataOverride& entry) {
    return entry.path == path;
  });
  if (it == entries.end()) return true;
  entries.erase(it);
  return saveToFile();
}

void BookMetadataOverridesStore::updatePath(const std::string& oldPath, const std::string& newPath) {
  auto it = std::find_if(entries.begin(), entries.end(), [&](const BookMetadataOverride& entry) {
    return entry.path == oldPath;
  });
  if (it == entries.end()) return;
  it->path = newPath;
  if (!saveToFile()) LOG_ERR("BMO", "Failed to repoint metadata override: %s", oldPath.c_str());
}

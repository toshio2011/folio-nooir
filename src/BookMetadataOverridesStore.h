#pragma once

#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <string>
#include <vector>

// Explicit metadata edits made from the Web UI.  EPUB/XTCH files remain
// untouched; this small sidecar lets the device shelf show the user's title,
// author, and synopsis for any book, including books that are not in Recent.
struct BookMetadataOverride {
  std::string path;
  std::string title;
  std::string author;
  std::string synopsis;
  // Compact comma-separated user tags avoid one vector/string allocation per
  // tag in the library-wide metadata table.
  std::string tags;
  std::string collection;
};

class BookMetadataOverridesStore final : public PersistableStore<BookMetadataOverridesStore> {
 private:
  std::vector<BookMetadataOverride> entries;

  BookMetadataOverridesStore() = default;
  ~BookMetadataOverridesStore() = default;
  friend class PersistableStore<BookMetadataOverridesStore>;

 public:
  static const char* getFilePath() { return "/.crosspoint/book-metadata.json"; }
  static constexpr size_t MAX_TAGS_BYTES = 128;
  static constexpr size_t MAX_COLLECTION_BYTES = 48;
  static constexpr size_t MAX_TAG_COUNT = 4;

  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  const BookMetadataOverride* find(const std::string& path) const;
  // Saves a bounded, explicit override. Empty values are valid and allow a
  // user to clear a field; the shelf can still fall back to the filename.
  bool update(const std::string& path, const std::string& title, const std::string& author,
              const std::string& synopsis, const std::string* tags = nullptr,
              const std::string* collection = nullptr);
  std::vector<std::string> listTags(size_t limit = 24) const;
  std::vector<std::string> listCollections(size_t limit = 16) const;
  bool removeByPath(const std::string& path);
  void updatePath(const std::string& oldPath, const std::string& newPath);
};

#define BOOK_METADATA_OVERRIDES BookMetadataOverridesStore::getInstance()

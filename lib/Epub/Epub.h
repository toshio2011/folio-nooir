#pragma once

#include <Print.h>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "Epub/BookMetadataCache.h"
#include "Epub/css/CssParser.h"

class ZipFile;

class Epub {
  // the ncx file (EPUB 2)
  std::string tocNcxItem;
  // the nav file (EPUB 3)
  std::string tocNavItem;
  // where is the EPUBfile?
  std::string filepath;
  // the base path for items in the EPUB file
  std::string contentBasePath;
  // Uniq cache key based on filepath
  std::string cachePath;
  // Lightweight metadata used by the bookshelf before a reader cache exists.
  BookMetadataCache::BookMetadata metadataOnly;
  bool metadataOnlyLoaded = false;
  mutable bool packagedThumbnailChecked = false;
  mutable bool packagedThumbnailAvailable = false;
  mutable size_t packagedThumbnailSize = 0;
  // Spine and TOC cache
  std::unique_ptr<BookMetadataCache> bookMetadataCache;
  // CSS parser for styling
  std::unique_ptr<CssParser> cssParser;
  // CSS files
  std::vector<std::string> cssFiles;
  bool cssFilesDiscovered = false;

  bool findContentOpfFile(std::string* contentOpfFile) const;
  bool parseContentOpf(BookMetadataCache::BookMetadata& bookMetadata, bool writeSpineEntries = true);
  const BookMetadataCache::BookMetadata* activeMetadata() const;
  bool probePackagedThumbnail() const;
  bool parseTocNcxFile() const;
  bool parseTocNavFile() const;
  void discoverCssFilesFromZip();
  void parseCssFiles() const;

 public:
  explicit Epub(std::string filepath, const std::string& cacheDir) : filepath(std::move(filepath)) {
    // create a cache key based on the filepath
    cachePath = cacheDir + "/epub_" + std::to_string(std::hash<std::string>{}(this->filepath));
  }
  ~Epub() = default;
  std::string& getBasePath() { return contentBasePath; }
  bool load(bool buildIfMissing = true, bool skipLoadingCss = false);
  // Read only the already-generated metadata header. No EPUB parsing, CSS
  // setup, or spine/TOC work is performed; intended for responsive shelves.
  bool loadCachedMetadataOnly();
  // Parse only the metadata needed by the bookshelf. The full spine/TOC cache
  // is deferred until the EPUB is opened for reading.
  bool loadMetadataOnly();
  bool clearCache() const;
  void setupCacheDir() const;
  const std::string& getCachePath() const;
  const std::string& getPath() const;
  const std::string& getTitle() const;
  const std::string& getAuthor() const;
  const std::string& getLanguage() const;
  const std::string& getDescription() const;
  const std::vector<std::string>& getCssFiles() const { return cssFiles; }
  bool ensureCssFilesDiscovered();
  std::string getCoverBmpPath(bool cropped = false) const;
  // Size of the source cover item, when metadata has identified one. Used by
  // lightweight shelf retrieval to avoid decoding pathological giant covers.
  size_t getCoverImageSize() const;
  bool hasCoverImageReference() const;
  bool supportsThumbnailSource() const;
  bool generateCoverBmp(bool cropped = false) const;
  std::string getThumbBmpPath() const;
  std::string getThumbBmpPath(int height) const;
  bool generateThumbBmp(int height) const;
  uint8_t* readItemContentsToBytes(const std::string& itemHref, size_t* size = nullptr,
                                   bool trailingNullByte = false) const;
  bool readItemContentsToStream(const std::string& itemHref, Print& out, size_t chunkSize,
                                bool allowEarlyStop = false) const;
  // Extract an item to a file on SD. On failure the partial file is removed.
  bool extractItemToFile(const std::string& itemHref, const std::string& destPath) const;
  bool getItemSize(const std::string& itemHref, size_t* size) const;
  bool getItemIntegrityInfo(const std::string& itemHref, size_t* size, uint32_t* crc32) const;
  BookMetadataCache::SpineEntry getSpineItem(int spineIndex) const;
  BookMetadataCache::TocEntry getTocItem(int tocIndex) const;
  int getSpineItemsCount() const;
  int getTocItemsCount() const;
  int getSpineIndexForTocIndex(int tocIndex) const;
  int getTocIndexForSpineIndex(int spineIndex) const;
  size_t getCumulativeSpineItemSize(int spineIndex) const;
  int getSpineIndexForTextReference() const;

  size_t getBookSize() const;
  float calculateProgress(int currentSpineIndex, float currentSpineRead) const;
  CssParser* getCssParser() const { return cssParser.get(); }
  // Safe only at a quiescent Reader boundary: no active Section parser/build
  // may be using the shared parser when this is called.
  bool releaseCssParserRetainedStorage() const {
    return cssParser && cssParser->releaseRetainedStorageIfEmpty();
  }
  int resolveHrefToSpineIndex(const std::string& href) const;
};

#include "EpubPublisherFontEpubAdapter.h"

#include "Epub/Epub.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>

namespace epub_publisher_font_catalog {
namespace {
std::atomic<uint32_t> gNextGeneration{1};

uint32_t allocateGeneration() {
  uint32_t generation = gNextGeneration.fetch_add(1, std::memory_order_relaxed);
  if (generation == 0) generation = gNextGeneration.fetch_add(1, std::memory_order_relaxed);
  return generation;
}

bool sameAscii(std::string_view left, std::string_view right) {
  if (left.size() != right.size()) return false;
  for (size_t index = 0; index < left.size(); ++index) {
    char a = left[index];
    char b = right[index];
    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + ('a' - 'A'));
    if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + ('a' - 'A'));
    if (a != b) return false;
  }
  return true;
}

bool isCanonicalFontPath(std::string_view path) {
  if (path.empty() || path.size() >= kResourcePathBytes || path.front() == '/' ||
      path.find('\\') != std::string_view::npos || path.find('\0') != std::string_view::npos) return false;
  size_t componentStart = 0;
  for (size_t index = 0; index <= path.size(); ++index) {
    if (index != path.size() && path[index] != '/') continue;
    const std::string_view component = path.substr(componentStart, index - componentStart);
    if (component.empty() || component == "." || component == "..") return false;
    for (char value : component)
      if (static_cast<unsigned char>(value) < 0x20 || value == 0x7f) return false;
    componentStart = index + 1;
  }
  const size_t dot = path.find_last_of('.');
  if (dot == std::string_view::npos) return false;
  const std::string_view extension = path.substr(dot);
  return sameAscii(extension, ".ttf") || sameAscii(extension, ".otf");
}

bool hasCssExtension(std::string_view path) {
  if (path.size() < 4) return false;
  return sameAscii(path.substr(path.size() - 4), ".css");
}

class CallbackPrint final : public Print {
 public:
  CallbackPrint(ResourceChunkConsumer consume, void* context) : consume_(consume), context_(context) {}

  size_t write(uint8_t byte) override { return write(&byte, 1); }

  size_t write(const uint8_t* bytes, size_t size) override {
    if (!consume_ || !bytes || size == 0 || !consume_(context_, bytes, size)) return 0;
    return size;
  }

 private:
  ResourceChunkConsumer consume_;
  void* context_;
};
}  // namespace

EpubPublicationFontAdapter::EpubPublicationFontAdapter(Epub& epub)
    : epub_(epub), generation_(allocateGeneration()) {}

DiscoveryReport EpubPublicationFontAdapter::discover(Catalog& catalog) const {
  DiscoveryReport aggregate{};
  const uint64_t expectedGeneration = generation();
  Catalog candidate = catalog;
  if (!epub_.ensureCssFilesDiscovered()) {
    aggregate.stylesheetListUnavailable = true;
    return aggregate;
  }
  const auto& stylesheets = epub_.getCssFiles();
  const size_t stylesheetCount = std::min(stylesheets.size(), kMaxPublisherFontStylesheets);
  aggregate.stylesheetLimitReached = stylesheets.size() > stylesheetCount;
  for (size_t index = 0; index < stylesheetCount; ++index) {
    if (generation() != expectedGeneration) {
      aggregate.staleGeneration = true;
      return aggregate;
    }
    const std::string& path = stylesheets[index];
    if (!hasCssExtension(path)) continue;
    size_t size = 0;
    if (!epub_.getItemSize(path, &size)) {
      ++aggregate.unreadableStylesheets;
      continue;
    }
    if (size > kMaxStylesheetBytes) {
      aggregate.stylesheetTooLarge = true;
      ++aggregate.unreadableStylesheets;
      continue;
    }
    if (size == 0) {
      ++aggregate.stylesheetsScanned;
      continue;
    }
    size_t actualSize = 0;
    uint8_t* bytes = epub_.readItemContentsToBytes(path, &actualSize, false);
    if (!bytes || actualSize > kMaxStylesheetBytes || actualSize != size) {
      std::free(bytes);
      ++aggregate.unreadableStylesheets;
      continue;
    }
    const DiscoveryReport report = discoverStylesheetFonts(path, {reinterpret_cast<const char*>(bytes), actualSize},
                                                           candidate);
    std::free(bytes);
    ++aggregate.stylesheetsScanned;
    aggregate.acceptedFaces += report.acceptedFaces;
    aggregate.rejectedFaces += report.rejectedFaces;
    aggregate.unsupportedSources += report.unsupportedSources;
    aggregate.stylesheetTooLarge = aggregate.stylesheetTooLarge || report.stylesheetTooLarge;
    aggregate.catalogTruncated = aggregate.catalogTruncated || report.catalogTruncated;
  }
  if (generation() != expectedGeneration) {
    aggregate.staleGeneration = true;
    return aggregate;
  }
  catalog = candidate;
  aggregate.catalogTruncated = aggregate.catalogTruncated || catalog.truncated;
  return aggregate;
}

ReadOnlyFontResourceProvider EpubPublicationFontAdapter::provider(const Catalog& catalog) const {
  return ReadOnlyFontResourceProvider(catalog, {this, statResource, streamResource, resourceGeneration});
}

void EpubPublicationFontAdapter::invalidate() {
  generation_.store(allocateGeneration(), std::memory_order_release);
}

bool EpubPublicationFontAdapter::statResource(const void* context, std::string_view path, ResourceInfo& info) {
  const auto& adapter = *static_cast<const EpubPublicationFontAdapter*>(context);
  if (!isCanonicalFontPath(path)) return false;
  size_t size = 0;
  uint32_t crc = 0;
  if (!adapter.epub_.getItemIntegrityInfo(std::string(path), &size, &crc) || size > UINT32_MAX) return false;
  info.size = static_cast<uint32_t>(size);
  info.crc32 = crc;
  info.generation = adapter.generation();
  return true;
}

bool EpubPublicationFontAdapter::streamResource(const void* context, std::string_view path,
                                                ResourceChunkConsumer consume, void* consumeContext) {
  const auto& adapter = *static_cast<const EpubPublicationFontAdapter*>(context);
  if (!isCanonicalFontPath(path) || !consume) return false;
  const std::string canonicalPath(path);
  CallbackPrint sink(consume, consumeContext);
  return adapter.epub_.readItemContentsToStream(canonicalPath, sink, 1024);
}

uint64_t EpubPublicationFontAdapter::resourceGeneration(const void* context) {
  return static_cast<const EpubPublicationFontAdapter*>(context)->generation();
}

}  // namespace epub_publisher_font_catalog

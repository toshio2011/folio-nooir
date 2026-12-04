#pragma once

#include "EpubPublisherFontDiscovery.h"
#include "EpubPublisherFontResourceProvider.h"

#include <atomic>
#include <cstdint>

class Epub;

namespace epub_publisher_font_catalog {

// Bridges the shared catalog/provider contract to the publication's ZIP-backed
// EPUB reader. The Epub and Catalog must outlive every provider call created by
// this adapter. Calls are synchronous and the adapter exposes no write API.
class EpubPublicationFontAdapter {
 public:
  explicit EpubPublicationFontAdapter(const Epub& epub);

  DiscoveryReport discover(Catalog& catalog) const;
  ReadOnlyFontResourceProvider provider(const Catalog& catalog) const;
  uint64_t generation() const { return generation_.load(std::memory_order_acquire); }

  // Call when the publication is reloaded, replaced, or storage is remounted.
  // This invalidates any cached provider result tied to the prior generation.
  void invalidate();

 private:
  static bool statResource(const void* context, std::string_view path, ResourceInfo& info);
  static bool streamResource(const void* context, std::string_view path, ResourceChunkConsumer consume,
                             void* consumeContext);
  static uint64_t resourceGeneration(const void* context);

  const Epub& epub_;
  std::atomic<uint32_t> generation_;
};

}  // namespace epub_publisher_font_catalog

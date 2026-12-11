#include "Page.h"

#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>
#include <Serialization.h>

#include <new>

#include "PageCacheValidation.h"

namespace {

class CssPagePassScope {
 public:
  explicit CssPagePassScope(const epub_publisher_font_catalog::CssRunTextContext* context) : context_(context) {
    if (context_) context_->beginPass();
  }
  ~CssPagePassScope() {
    if (context_) context_->endPass();
  }
  CssPagePassScope(const CssPagePassScope&) = delete;
  CssPagePassScope& operator=(const CssPagePassScope&) = delete;

 private:
  const epub_publisher_font_catalog::CssRunTextContext* context_;
};

template <typename Predicate>
void renderFilteredPageElements(const std::vector<std::unique_ptr<PageElement>>& elements, GfxRenderer& renderer,
                                const int fontId, const int xOffset, const int yOffset, Predicate&& predicate) {
  for (const auto& element : elements) {
    if (predicate(*element)) {
      element->render(renderer, fontId, xOffset, yOffset);
    }
  }
}

}  // namespace

void PageLine::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) {
  block->render(renderer, fontId, xPos + xOffset, yPos + yOffset);
}

void PageLine::renderWithCssPlan(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                                 const epub_publisher_font_catalog::CssRunTextContext& cssContext,
                                 const bool guideDots) const {
  block->render(renderer, fontId, xPos + xOffset, yPos + yOffset, guideDots, &cssContext);
}

void PageLine::renderWithGuideDots(GfxRenderer& renderer, const int fontId, const int xOffset,
                                   const int yOffset) const {
  block->render(renderer, fontId, xPos + xOffset, yPos + yOffset, true);
}

void Page::prepareCssRunPlan(const epub_publisher_font_catalog::CssRunTextContext& cssContext) const {
  // `plan` is supplied only by the parser while a section is being laid out.
  // It is intentionally runtime-only and is null after Page deserialization;
  // rebuild this Page's transient plan from the serialized TextBlock spans.
  if (!cssContext.catalog || !cssContext.selector || !cssContext.identity || !cssContext.adapter) {
    return;
  }
  cssRunCache_.enable();
  uint16_t nextBlockId = 0;
  uint16_t sourceSpanCount = 0;
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const TextBlock* block = static_cast<const PageLine&>(*element).getBlock();
    if (!block || !block->cssRuns()) continue;
    sourceSpanCount = static_cast<uint16_t>(sourceSpanCount + block->cssRunCount());
    for (uint8_t i = 0; i < block->cssRunCount(); ++i) {
      const auto& span = block->cssRuns()[i];
      const auto* plan = cssRunCache_.get();
      if (plan && plan->containsStyle(span)) continue;
      cssRunCache_.appendBlock(nextBlockId++, &span, 1);
    }
  }
  auto* plan = cssRunCache_.get();
  if (plan && plan->spanCount() > 0) plan->resolve(*cssContext.catalog, *cssContext.selector, *cssContext.identity);
  size_t resolvedFaces = 0;
  if (plan) {
    for (size_t i = 0; i < plan->spanCount(); ++i) {
      if (plan->resolvedFace(i, *cssContext.identity) != 0) ++resolvedFaces;
    }
  }
  const auto& identity = *cssContext.identity;
  LOG_INF("PGE", "publisher_css_plan source_spans=%u plan_spans=%u resolved=%u family=%llu pt=%u gens=%llu/%llu/%llu",
          static_cast<unsigned>(sourceSpanCount), static_cast<unsigned>(plan ? plan->spanCount() : 0),
          static_cast<unsigned>(resolvedFaces), static_cast<unsigned long long>(identity.persistedFamilyId),
          static_cast<unsigned>(identity.fontPointSize),
          static_cast<unsigned long long>(identity.publicationGeneration),
          static_cast<unsigned long long>(identity.catalogGeneration),
          static_cast<unsigned long long>(identity.providerGeneration));
}

bool PageLine::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);

  // serialize TextBlock pointed to by PageLine
  return block->serialize(file);
}

std::unique_ptr<PageLine> PageLine::deserialize(HalFile& file) {
  int16_t xPos = 0;
  int16_t yPos = 0;
  if (!serialization::readPod(file, xPos) || !serialization::readPod(file, yPos)) {
    LOG_ERR("PGE", "Deserialization failed: truncated PageLine position");
    return nullptr;
  }

  auto tb = TextBlock::deserialize(file);
  if (!tb) {
    LOG_ERR("PGE", "Deserialization failed: null TextBlock");
    return nullptr;
  }

  auto line = makeUniqueNoThrow<PageLine>(std::move(tb), xPos, yPos);
  if (!line) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate PageLine");
    return nullptr;
  }
  return line;
}

void PageImage::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) {
  // Images don't use fontId or text rendering
  imageBlock->render(renderer, xPos + xOffset, yPos + yOffset);
}

void PageImage::renderForCacheWarmup(GfxRenderer& renderer, const int xOffset, const int yOffset) {
  imageBlock->renderForCacheWarmup(renderer, xPos + xOffset, yPos + yOffset);
}

void PageImage::renderPlaceholder(GfxRenderer& renderer, const int xOffset, const int yOffset) const {
  imageBlock->renderPlaceholder(renderer, xPos + xOffset, yPos + yOffset);
}

bool PageImage::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);

  // serialize ImageBlock
  return imageBlock->serialize(file);
}

std::unique_ptr<PageImage> PageImage::deserialize(HalFile& file) {
  int16_t xPos = 0;
  int16_t yPos = 0;
  if (!serialization::readPod(file, xPos) || !serialization::readPod(file, yPos)) {
    LOG_ERR("PGE", "Deserialization failed: truncated PageImage position");
    return nullptr;
  }

  auto ib = ImageBlock::deserialize(file);
  if (!ib) {
    LOG_ERR("PGE", "Deserialization failed: null ImageBlock");
    return nullptr;
  }
  auto pageImage = makeUniqueNoThrow<PageImage>(std::move(ib), xPos, yPos);
  if (!pageImage) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate PageImage");
    return nullptr;
  }
  return pageImage;
}

void PageHorizontalRule::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) {
  (void)fontId;
  if (width == 0 || thickness == 0) {
    return;
  }

  renderer.drawLine(xPos + xOffset, yPos + yOffset, xPos + xOffset + width - 1, yPos + yOffset, thickness, true);
}

bool PageHorizontalRule::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);
  serialization::writePod(file, width);
  serialization::writePod(file, thickness);
  return true;
}

std::unique_ptr<PageHorizontalRule> PageHorizontalRule::deserialize(HalFile& file) {
  int16_t xPos = 0;
  int16_t yPos = 0;
  uint16_t width = 0;
  uint8_t thickness = 0;
  if (!serialization::readPod(file, xPos) || !serialization::readPod(file, yPos) ||
      !serialization::readPod(file, width) || !serialization::readPod(file, thickness)) {
    LOG_ERR("PGE", "Deserialization failed: truncated horizontal rule metadata");
    return nullptr;
  }

  if (width == 0 || thickness == 0) {
    LOG_ERR("PGE", "Deserialization failed: invalid horizontal rule metadata (width=%u thickness=%u)", width,
            thickness);
    return nullptr;
  }

  auto rule = makeUniqueNoThrow<PageHorizontalRule>(width, thickness, xPos, yPos);
  if (!rule) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate PageHorizontalRule");
    return nullptr;
  }
  return rule;
}

void Page::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset, const bool guideDots,
                  const epub_publisher_font_catalog::CssRunTextContext* cssContext) const {
  CssPagePassScope pass(cssContext);
  epub_publisher_font_catalog::CssRunTextContext pageContext;
  const epub_publisher_font_catalog::CssRunTextContext* activeCssContext = cssContext;
  if (cssContext) {
    prepareCssRunPlan(*cssContext);
    pageContext = *cssContext;
    pageContext.plan = cssRunCache_.get();
    pageContext.blockId = 0;
    activeCssContext = &pageContext;
  }
  for (const auto& element : elements) {
    if (element->getTag() == TAG_PageLine && activeCssContext) {
      static_cast<const PageLine&>(*element).renderWithCssPlan(renderer, fontId, xOffset, yOffset, *activeCssContext,
                                                               guideDots);
    } else if (guideDots && element->getTag() == TAG_PageLine) {
      static_cast<const PageLine&>(*element).renderWithGuideDots(renderer, fontId, xOffset, yOffset);
    } else {
      element->render(renderer, fontId, xOffset, yOffset);
    }
  }
}

void Page::renderImages(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) const {
  renderFilteredPageElements(elements, renderer, fontId, xOffset, yOffset,
                             [](const PageElement& element) { return element.getTag() == TAG_PageImage; });
}

void Page::warmImageCaches(GfxRenderer& renderer, const int xOffset, const int yOffset) const {
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageImage) continue;
    auto& image = static_cast<PageImage&>(*element);
    if (image.getImageBlock().hasValidCache()) continue;
    // This is intentionally a single decode pass.  ImageBlock's cache path
    // makes subsequent BW/gray passes stream from the completed .pxc instead
    // of allocating another decoder or re-reading the EPUB entry.
    image.renderForCacheWarmup(renderer, xOffset, yOffset);
  }
}

void Page::blankImages(GfxRenderer& renderer, const int xOffset, const int yOffset) const {
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageImage) continue;
    const auto& image = static_cast<const PageImage&>(*element);
    renderer.fillRect(image.xPos + xOffset, image.yPos + yOffset, image.getImageBlock().getWidth(),
                      image.getImageBlock().getHeight(), false);
  }
}

void Page::renderWithImagePlaceholders(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                                       const bool guideDots,
                                       const epub_publisher_font_catalog::CssRunTextContext* cssContext) const {
  CssPagePassScope pass(cssContext);
  epub_publisher_font_catalog::CssRunTextContext pageContext;
  const epub_publisher_font_catalog::CssRunTextContext* activeCssContext = cssContext;
  if (cssContext) {
    prepareCssRunPlan(*cssContext);
    pageContext = *cssContext;
    pageContext.plan = cssRunCache_.get();
    pageContext.blockId = 0;
    activeCssContext = &pageContext;
  }
  for (const auto& element : elements) {
    if (element->getTag() == TAG_PageImage) {
      static_cast<const PageImage&>(*element).renderPlaceholder(renderer, xOffset, yOffset);
    } else if (element->getTag() == TAG_PageLine && activeCssContext) {
      static_cast<const PageLine&>(*element).renderWithCssPlan(renderer, fontId, xOffset, yOffset, *activeCssContext,
                                                               guideDots);
    } else if (guideDots && element->getTag() == TAG_PageLine) {
      static_cast<const PageLine&>(*element).renderWithGuideDots(renderer, fontId, xOffset, yOffset);
    } else {
      element->render(renderer, fontId, xOffset, yOffset);
    }
  }
}

bool Page::serialize(HalFile& file) const {
  const uint16_t count = elements.size();
  uint16_t cssRunCount = 0;
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const auto& line = static_cast<const PageLine&>(*element);
    const auto* block = line.getBlock();
    if (block && block->cssRunCount() > MAX_PUBLISHER_CSS_RUNS - cssRunCount) {
      LOG_ERR("PGE", "Serialization failed: publisher CSS span cap exceeded");
      return false;
    }
    if (block) cssRunCount = static_cast<uint16_t>(cssRunCount + block->cssRunCount());
  }
  serialization::writePod(file, count);

  for (const auto& el : elements) {
    // Use getTag() method to determine type
    serialization::writePod(file, static_cast<uint8_t>(el->getTag()));

    if (!el->serialize(file)) {
      return false;
    }
  }

  // Serialize footnotes (clamp to MAX_FOOTNOTES_PER_PAGE to match addFootnote/deserialize limits)
  const uint16_t fnCount = std::min<uint16_t>(footnotes.size(), MAX_FOOTNOTES_PER_PAGE);
  serialization::writePod(file, fnCount);
  for (uint16_t i = 0; i < fnCount; i++) {
    const auto& fn = footnotes[i];
    if (file.write(fn.number, sizeof(fn.number)) != sizeof(fn.number) ||
        file.write(fn.href, sizeof(fn.href)) != sizeof(fn.href)) {
      LOG_ERR("PGE", "Failed to write footnote");
      return false;
    }
  }

  return true;
}

std::unique_ptr<Page> Page::deserialize(HalFile& file) {
  auto page = makeUniqueNoThrow<Page>();
  if (!page) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate Page");
    return nullptr;
  }

  uint16_t count = 0;
  if (!serialization::readPod(file, count)) {
    LOG_ERR("PGE", "Deserialization failed: truncated element count");
    return nullptr;
  }
  const size_t fileSize = file.size();
  const size_t position = file.position();
  if (position > fileSize || !page_cache_validation::elementCountFits(count, fileSize - position)) {
    LOG_ERR("PGE", "Deserialization failed: invalid element count %u", count);
    return nullptr;
  }
  page->elements.reserve(std::min<uint16_t>(count, Page::ELEMENT_RESERVE_LIMIT));

  for (uint16_t i = 0; i < count; i++) {
    uint8_t tag = 0;
    if (!serialization::readPod(file, tag)) {
      LOG_ERR("PGE", "Deserialization failed: truncated element tag %u", i);
      return nullptr;
    }

    if (tag == TAG_PageLine) {
      auto pl = PageLine::deserialize(file);
      if (!pl) {
        return nullptr;
      }
      if (pl->getBlock() && pl->getBlock()->cssRunCount() > 0 &&
          !page->admitPublisherCssRuns(pl->getBlock()->cssRunCount())) {
        LOG_ERR("PGE", "Deserialization failed: publisher CSS span cap exceeded");
        return nullptr;
      }
      page->elements.push_back(std::move(pl));
    } else if (tag == TAG_PageImage) {
      auto pi = PageImage::deserialize(file);
      if (!pi) {
        return nullptr;
      }
      page->elements.push_back(std::move(pi));
    } else if (tag == TAG_PageHorizontalRule) {
      auto rule = PageHorizontalRule::deserialize(file);
      if (!rule) {
        return nullptr;
      }
      page->elements.push_back(std::move(rule));
    } else {
      LOG_ERR("PGE", "Deserialization failed: Unknown tag %u", tag);
      return nullptr;
    }
  }

  // Deserialize footnotes
  uint16_t fnCount = 0;
  if (!serialization::readPod(file, fnCount)) {
    LOG_ERR("PGE", "Deserialization failed: truncated footnote count");
    return nullptr;
  }
  if (fnCount > MAX_FOOTNOTES_PER_PAGE) {
    LOG_ERR("PGE", "Invalid footnote count %u", fnCount);
    return nullptr;
  }
  page->footnotes.resize(fnCount);
  for (uint16_t i = 0; i < fnCount; i++) {
    auto& entry = page->footnotes[i];
    if (file.read(entry.number, sizeof(entry.number)) != sizeof(entry.number) ||
        file.read(entry.href, sizeof(entry.href)) != sizeof(entry.href)) {
      LOG_ERR("PGE", "Failed to read footnote %u", i);
      return nullptr;
    }
    entry.number[sizeof(entry.number) - 1] = '\0';
    entry.href[sizeof(entry.href) - 1] = '\0';
  }

  LOG_INF("PGE", "publisher_css_cache_restore elements=%u spans=%u", static_cast<unsigned>(count),
          static_cast<unsigned>(page->publisherCssRunCount()));

  return page;
}

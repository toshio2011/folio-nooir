#include "Section.h"

#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Serialization.h>

#include <algorithm>

#include "Epub/css/CssParser.h"
#include "Page.h"
#include "hyphenation/Hyphenator.h"
#include "parsers/ChapterHtmlSlimParser.h"
#include "../../../src/util/EpubDiagnostics.h"

namespace {
// v28: text decoration bits now include line-through in serialized wordStyles.
// v29: TextBlock word data stored as one flat arena (offset table + NUL-terminated
// text blob) instead of length-prefixed strings and per-field arrays.
// v30: Arabic shaping changed both drawing and measurement (getTextAdvanceX now
//      measures the shaped visual text); cached word positions from v29 no longer
//      match what drawText renders.
// v32: ImageBlock serializes the book-internal source href after the cache path
//      (lazy extraction: images are header-probed at build time and extracted on
//      first render).
// v33: HTML tables render one text block per row with visible cell separators.
// v34: force-paragraph-indent is part of the layout spec.
// v35: image dimensions are fitted after vertical margins are resolved, so cached
// page geometry from v34 may place an image below the content viewport.
// v36: FootnoteEntry href storage increased from 96 to 256 bytes.
// v37: Explicitly records the text-layout contracts that affect serialized
//      word positions, including the glyph-level Arabic fallback contract.
// v38: preserve XHTML block-flow boundaries when inline content follows a
//      closed block element, changing section pagination and page geometry.
// v39: serialize the bounded publisher font-size and line-height metrics on
//      each cached text line, changing pagination geometry.
// v40: always serialize a non-empty trailing page at XHTML EOF, including when
//      a hidden/page-map element reset the active text block first.
// v41: store per-line fallback-glyph top compensation and effective line height.
// v42: persist word-spacing in section parameters so each setting change reflows the book.
// v43: persist character spacing so cached pagination matches per-book text geometry.
// v44: serialize bounded publisher CSS runs and key the section on the stable
//      publisher family preference. Old and partial caches safely rebuild.
constexpr uint8_t SECTION_FILE_VERSION = 44;
// v2: bidi output now removes non-rendering Unicode format controls after
// ordering/shaping, changing measured/rendered text where those controls
// were previously replaced by a visible fallback glyph.
constexpr uint8_t SECTION_TEXT_BIDI_SHAPING_CONTRACT_VERSION = 2;
constexpr uint8_t SECTION_TEXT_MARK_CONTRACT_VERSION = 1;
// v2 routes post-shaped Arabic codepoints through the matching fallback before
// measuring/rendering, so cached page geometry from v1 is no longer equivalent.
constexpr uint8_t SECTION_TEXT_FALLBACK_CONTRACT_VERSION = 2;
// Written into the version field while a build is in progress; patched to
// SECTION_FILE_VERSION only when the build is finalized. An abandoned /
// crash-interrupted .bin therefore carries version 0, which loadSectionFile rejects
// as unknown and clears -- so an incomplete file is never mistaken for a valid one.
constexpr uint8_t SECTION_FILE_INCOMPLETE_VERSION = 0;
// Written when a build is suspended partway (reader exited or device slept mid-build).
// The file carries valid pages 0..pageCount-1, all LUTs, and a trailer with the parse
// watermark (bytesConsumed, totalBytes) appended after the li LUT. loadSectionFile
// accepts it so a resume shows those pages instantly; the reader extends it by
// rebuilding in the background. Uses the same header layout as SECTION_FILE_VERSION,
// so finalized files are untouched by this feature; older firmware treats the sentinel
// as an unknown version and rebuilds, which is a safe downgrade.
// MUST change in lockstep with SECTION_FILE_VERSION: the sentinel IS the partial's
// format version, so a stale-format partial otherwise passes the header check and
// only fails (noisily, via the block-decode error path) when a page is loaded.
// Derived so the pairing can't be forgotten: 0xFE for v28, 0xFD for v29, ...
constexpr uint8_t SECTION_FILE_PARTIAL_VERSION = 0xFE - (SECTION_FILE_VERSION - 28);
constexpr uint32_t HEADER_SIZE = 4 * sizeof(uint8_t) + sizeof(int) + sizeof(float) + 6 * sizeof(bool) +
                                 3 * sizeof(uint8_t) + 3 * sizeof(uint16_t) + sizeof(int8_t) + sizeof(uint64_t) +
                                 4 * sizeof(uint32_t);

void logSectionMemory(const char* stage, const int spine, const uint16_t pages = 0) {
  LOG_INF("SCT", "%s spine=%d pages=%u free=%u largest=%u", stage, spine, static_cast<unsigned>(pages),
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
}
}  // namespace

// Out-of-line so the unique_ptr<ChapterHtmlSlimParser> in BuildContext can be
// constructed/destroyed where the parser's full definition is visible.
Section::Section(const std::shared_ptr<Epub>& epub, const int spineIndex, GfxRenderer& renderer)
    : epub(epub),
      spineIndex(spineIndex),
      renderer(renderer),
      filePath(epub->getCachePath() + "/sections/" + std::to_string(spineIndex) + ".bin") {}

// Suspend any in-progress build so every section.reset() / navigation / sleep path
// persists the pages already laid out as a partial .bin instead of discarding them
// (no-op once a build has completed or never started).
Section::~Section() {
  suspendBuild();
  logSectionMemory("section_destroyed", spineIndex, pageCount);
}

uint32_t Section::onPageComplete(std::unique_ptr<Page> page) {
  if (!file) {
    LOG_ERR("SCT", "File not open for writing page %d", builtPageCount_);
    return 0;
  }

  const uint32_t position = file.position();
  if (!page->serialize(file)) {
    LOG_ERR("SCT", "Failed to serialize page %d", builtPageCount_);
    return 0;
  }
  LOG_DBG("SCT", "Page %d processed", builtPageCount_);

  builtPageCount_++;
  // pageCount is the pages available to read: a rebuild over a partial only raises it
  // once it has laid out more pages than the partial already covers.
  if (builtPageCount_ > pageCount) {
    pageCount = builtPageCount_;
  }
  return position;
}

void Section::writeSectionFileHeader(const ReaderRenderSpec& spec) {
  if (!file) {
    LOG_DBG("SCT", "File not open for writing header");
    return;
  }
  static_assert(HEADER_SIZE == sizeof(SECTION_FILE_INCOMPLETE_VERSION) +
                                   sizeof(SECTION_TEXT_BIDI_SHAPING_CONTRACT_VERSION) +
                                   sizeof(SECTION_TEXT_MARK_CONTRACT_VERSION) +
                                   sizeof(SECTION_TEXT_FALLBACK_CONTRACT_VERSION) + sizeof(spec.fontId) +
                                   sizeof(spec.lineCompression) + sizeof(spec.extraParagraphSpacing) +
                                   sizeof(spec.paragraphAlignment) + sizeof(spec.viewportWidth) +
                                   sizeof(spec.viewportHeight) + sizeof(pageCount) + sizeof(spec.hyphenationEnabled) +
                                   sizeof(spec.embeddedStyle) + sizeof(spec.imageRendering) +
                                   sizeof(spec.focusReadingEnabled) + sizeof(spec.forceParagraphIndents) +
                                   sizeof(spec.wordSpacing) + sizeof(spec.characterSpacing) +
                                   sizeof(spec.publisherFamilyId) + sizeof(spec.publisherCssRunsEnabled) +
                                   4 * sizeof(uint32_t),
                "Header size mismatch");
  // Written as the incomplete sentinel; finalizeBuild() patches it to
  // SECTION_FILE_VERSION as the last step, committing the file.
  serialization::writePod(file, SECTION_FILE_INCOMPLETE_VERSION);
  serialization::writePod(file, SECTION_TEXT_BIDI_SHAPING_CONTRACT_VERSION);
  serialization::writePod(file, SECTION_TEXT_MARK_CONTRACT_VERSION);
  serialization::writePod(file, SECTION_TEXT_FALLBACK_CONTRACT_VERSION);
  serialization::writePod(file, spec.fontId);
  serialization::writePod(file, spec.lineCompression);
  serialization::writePod(file, spec.extraParagraphSpacing);
  serialization::writePod(file, spec.paragraphAlignment);
  serialization::writePod(file, spec.viewportWidth);
  serialization::writePod(file, spec.viewportHeight);
  serialization::writePod(file, spec.hyphenationEnabled);
  serialization::writePod(file, spec.embeddedStyle);
  serialization::writePod(file, spec.imageRendering);
  serialization::writePod(file, spec.focusReadingEnabled);
  serialization::writePod(file, spec.forceParagraphIndents);
  serialization::writePod(file, spec.wordSpacing);
  serialization::writePod(file, spec.characterSpacing);
  serialization::writePod(file, spec.publisherFamilyId);
  serialization::writePod(file, spec.publisherCssRunsEnabled);
  serialization::writePod(file, pageCount);  // Placeholder for page count (will be initially 0, patched later)
  serialization::writePod(file, static_cast<uint32_t>(0));  // Placeholder for LUT offset (patched later)
  serialization::writePod(file, static_cast<uint32_t>(0));  // Placeholder for anchor map offset (patched later)
  serialization::writePod(file, static_cast<uint32_t>(0));  // Placeholder for paragraph LUT offset (patched later)
  serialization::writePod(file, static_cast<uint32_t>(0));  // Placeholder for li LUT offset (patched later)
}

bool Section::loadSectionFile(const ReaderRenderSpec& spec) {
  EpubDiagnostics::Scope diagnostics("section_cache_load_start", "section_cache_load_end", spineIndex);
  logSectionMemory("section_deserialize_begin", spineIndex, pageCount);
  if (!Storage.openFileForRead("SCT", filePath, file)) {
    logSectionMemory("section_deserialize_fail reason=cache_missing_or_open", spineIndex, pageCount);
    return false;
  }

  const auto rejectMalformed = [this](const char* reason) {
    file.close();
    LOG_ERR("SCT", "Deserialization failed: %s", reason);
    clearCache();
    logSectionMemory("section_deserialize_fail reason=malformed", spineIndex, pageCount);
  };
  if (file.size() < HEADER_SIZE) {
    rejectMalformed("truncated section header");
    return false;
  }

  // Match parameters
  bool filePartial = false;
  {
    uint8_t version = 0;
    if (!serialization::readPod(file, version)) {
      rejectMalformed("truncated section version");
      return false;
    }
    if (version != SECTION_FILE_VERSION && version != SECTION_FILE_PARTIAL_VERSION) {
      // Explicit close() required: member variable persists beyond function scope
      file.close();
      LOG_ERR("SCT", "Deserialization failed: Unknown version %u", version);
      clearCache();
      logSectionMemory("section_deserialize_fail reason=version", spineIndex, pageCount);
      return false;
    }
    filePartial = (version == SECTION_FILE_PARTIAL_VERSION);

    uint8_t fileBidiShapingContractVersion = 0;
    uint8_t fileMarkContractVersion = 0;
    uint8_t fileFallbackContractVersion = 0;
    if (!serialization::readPod(file, fileBidiShapingContractVersion) ||
        !serialization::readPod(file, fileMarkContractVersion) ||
        !serialization::readPod(file, fileFallbackContractVersion)) {
      rejectMalformed("truncated text-layout contract");
      return false;
    }
    if (fileBidiShapingContractVersion != SECTION_TEXT_BIDI_SHAPING_CONTRACT_VERSION ||
        fileMarkContractVersion != SECTION_TEXT_MARK_CONTRACT_VERSION ||
        fileFallbackContractVersion != SECTION_TEXT_FALLBACK_CONTRACT_VERSION) {
      file.close();
      LOG_ERR("SCT", "Deserialization failed: Text-layout contract does not match");
      clearCache();
      logSectionMemory("section_deserialize_fail reason=text_contract", spineIndex, pageCount);
      return false;
    }

    int fileFontId = 0;
    uint16_t fileViewportWidth = 0, fileViewportHeight = 0;
    float fileLineCompression = 0;
    bool fileExtraParagraphSpacing = false;
    uint8_t fileParagraphAlignment = 0;
    bool fileHyphenationEnabled = false;
    bool fileEmbeddedStyle = false;
    uint8_t fileImageRendering = 0;
    bool fileFocusReadingEnabled = false;
    bool fileForceParagraphIndents = false;
    uint8_t fileWordSpacing = 4;
    int8_t fileCharacterSpacing = 0;
    uint64_t filePublisherFamilyId = 0;
    bool filePublisherCssRunsEnabled = false;
    const bool headerRead = serialization::readPod(file, fileFontId) &&
                            serialization::readPod(file, fileLineCompression) &&
                            serialization::readPod(file, fileExtraParagraphSpacing) &&
                            serialization::readPod(file, fileParagraphAlignment) &&
                            serialization::readPod(file, fileViewportWidth) &&
                            serialization::readPod(file, fileViewportHeight) &&
                            serialization::readPod(file, fileHyphenationEnabled) &&
                            serialization::readPod(file, fileEmbeddedStyle) &&
                            serialization::readPod(file, fileImageRendering) &&
                            serialization::readPod(file, fileFocusReadingEnabled) &&
                            serialization::readPod(file, fileForceParagraphIndents) &&
                            serialization::readPod(file, fileWordSpacing) &&
                            serialization::readPod(file, fileCharacterSpacing) &&
                            serialization::readPod(file, filePublisherFamilyId) &&
                            serialization::readPod(file, filePublisherCssRunsEnabled);
    if (!headerRead) {
      rejectMalformed("truncated section parameters");
      return false;
    }

    uint16_t mismatchMask = 0;
    if (spec.fontId != fileFontId) mismatchMask |= 1U << 0;
    if (spec.lineCompression != fileLineCompression) mismatchMask |= 1U << 1;
    if (spec.extraParagraphSpacing != fileExtraParagraphSpacing) mismatchMask |= 1U << 2;
    if (spec.paragraphAlignment != fileParagraphAlignment) mismatchMask |= 1U << 3;
    if (spec.viewportWidth != fileViewportWidth) mismatchMask |= 1U << 4;
    if (spec.viewportHeight != fileViewportHeight) mismatchMask |= 1U << 5;
    if (spec.hyphenationEnabled != fileHyphenationEnabled) mismatchMask |= 1U << 6;
    if (spec.embeddedStyle != fileEmbeddedStyle) mismatchMask |= 1U << 7;
    if (spec.imageRendering != fileImageRendering) mismatchMask |= 1U << 8;
    if (spec.focusReadingEnabled != fileFocusReadingEnabled) mismatchMask |= 1U << 9;
    if (spec.forceParagraphIndents != fileForceParagraphIndents) mismatchMask |= 1U << 10;
    if (spec.wordSpacing != fileWordSpacing) mismatchMask |= 1U << 11;
    if (spec.characterSpacing != fileCharacterSpacing) mismatchMask |= 1U << 12;
    if (spec.publisherFamilyId != filePublisherFamilyId) mismatchMask |= 1U << 13;
    if (spec.publisherCssRunsEnabled != filePublisherCssRunsEnabled) mismatchMask |= 1U << 14;
    if (mismatchMask != 0) {
      file.close();
      LOG_ERR("SCT", "Deserialization failed: Parameters do not match mask=0x%03X", mismatchMask);
      clearCache();
      logSectionMemory("section_deserialize_fail reason=params", spineIndex, pageCount);
      return false;
    }
  }

  if (!serialization::readPod(file, pageCount)) {
    rejectMalformed("truncated page count");
    pageCount = 0;
    return false;
  }

  if (filePartial) {
    // A partial's pageCount is the watermark of a suspended build. Read the watermark
    // trailer (appended after the li LUT) so estimatedTotalPages can extrapolate.
    uint32_t liLutOffset = 0;
    if (!file.seek(HEADER_SIZE - sizeof(uint32_t)) || !serialization::readPod(file, liLutOffset)) {
      rejectMalformed("truncated partial LUT metadata");
      pageCount = 0;
      return false;
    }
    const size_t fileSize = file.size();
    const size_t liBytes = static_cast<size_t>(pageCount) * sizeof(uint16_t);
    const bool trailerValid =
        pageCount > 0 && liLutOffset >= HEADER_SIZE && liLutOffset <= fileSize &&
        fileSize - liLutOffset >= liBytes + 2 * sizeof(uint32_t);
    if (!trailerValid) {
      file.close();
      LOG_ERR("SCT", "Deserialization failed: malformed partial section");
      clearCache();
      pageCount = 0;
      return false;
    }
    const size_t trailerOffset = static_cast<size_t>(liLutOffset) + liBytes;
    if (!file.seek(trailerOffset) || !serialization::readPod(file, partialBytesConsumed_) ||
        !serialization::readPod(file, partialTotalBytes_)) {
      rejectMalformed("truncated partial progress metadata");
      pageCount = 0;
      return false;
    }
    partial_ = true;
    partialPageCount_ = pageCount;
  }

  // Explicit close() required: member variable persists beyond function scope
  const size_t cacheBytes = file.size();
  file.close();
  EpubDiagnostics::record("section_cache_load_result", spineIndex, -1, 0, 0, pageCount, cacheBytes,
                          filePartial ? 2 : 1);
  LOG_DBG("SCT", "Deserialization succeeded: %d pages%s", pageCount, filePartial ? " (partial)" : "");
  logSectionMemory("section_deserialize_complete", spineIndex, pageCount);
  return true;
}

// Your updated class method (assuming you are using the 'SD' object, which is a wrapper for a specific filesystem)
bool Section::clearCache() const {
  const std::string tmpBin = binTmpPath();
  bool ok = true;
  if (Storage.exists(tmpBin.c_str()) && !Storage.remove(tmpBin.c_str())) ok = false;
  if (Storage.exists(filePath.c_str()) && !Storage.remove(filePath.c_str())) ok = false;
  const bool partRemains = Storage.exists(tmpBin.c_str());
  const bool cacheRemains = Storage.exists(filePath.c_str());
  ok = ok && !partRemains && !cacheRemains;
  LOG_INF("SCT", "section_cache_invalidated spine=%d ok=%d bin_remains=%d part_remains=%d free=%u largest=%u",
          spineIndex, ok ? 1 : 0, cacheRemains ? 1 : 0, partRemains ? 1 : 0,
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  return ok;
}

bool Section::createSectionFile(const ReaderRenderSpec& spec, const std::function<void()>& popupFn) {
  // One-shot build: start, then lay out the whole section in a single pass.
  if (!startBuild(spec, popupFn)) {
    return false;
  }
  if (!buildSomeMore(0)) {  // 0 = build to completion
    return false;
  }
  return buildComplete_;
}

bool Section::startBuild(const ReaderRenderSpec& spec, const std::function<void()>& popupFn,
                         const bool recoverBareAmpersands) {
  EpubDiagnostics::Scope diagnostics("section_build_start", "section_build_setup_end", spineIndex);
  if (build_) {
    LOG_ERR("SCT", "startBuild called while a build is already active");
    logSectionMemory("section_build_fail reason=already_active", spineIndex, builtPageCount_);
    return false;
  }
  logSectionMemory("section_build_begin", spineIndex, pageCount);
  // Reclaim rebuildable font caches before CSS and layout allocations. Font
  // metadata, coverage and advance state remain resident; only disposable
  // glyph/bitmap/kerning buffers are released.
  if (auto* fontCache = renderer.getFontCacheManager()) {
    fontCache->releaseSdFontCaches();
    EpubDiagnostics::record("section_font_cache_release", spineIndex, -1, 0, 0, 1, 0, 1);
  }
  buildComplete_ = false;
  builtPageCount_ = 0;
  // Pages from a loaded partial stay readable (from filePath) while this build writes
  // to the tmp .bin, so availability never drops below the partial's watermark.
  pageCount = partial_ ? partialPageCount_ : 0;

  // Remove a stale tmp .bin from a crash-interrupted build; this build recreates it.
  {
    const std::string staleTmp = binTmpPath();
    if (Storage.exists(staleTmp.c_str())) {
      Storage.remove(staleTmp.c_str());
    }
  }

  const auto localPath = epub->getSpineItem(spineIndex).href;
  const auto htmlDir = epub->getCachePath() + "/html";
  const auto htmlPath = htmlDir + "/" + std::to_string(spineIndex) + ".html";
  const auto tmpHtmlPath = htmlDir + "/.tmp_" + std::to_string(spineIndex) + ".html";

  // Create cache directory if it doesn't exist
  {
    const auto sectionsDir = epub->getCachePath() + "/sections";
    Storage.mkdir(sectionsDir.c_str());
  }

  // Reuse the previously unzipped HTML if we already have it. The unzipped HTML is keyed only on the
  // book (it lives in the per-book cache dir), not on render settings, so it survives the invalidation
  // that wipes the layout (.bin) caches when font/margin/orientation change -- rebuilds then skip zip
  // inflation entirely. It's promoted by an atomic rename as soon as the inflate succeeds (below), so
  // even a window-only giant spine -- whose .bin never finalizes -- still caches its HTML, letting a
  // reopen skip the multi-second inflate. If htmlPath exists it is known-complete.
  const bool reusedHtml = Storage.exists(htmlPath.c_str());
  bool htmlCached = reusedHtml;
  if (reusedHtml) {
    EpubDiagnostics::record("html_cache_reuse", spineIndex, -1, 0, 0, 1, 0, 1);
    LOG_DBG("SCT", "Reusing cached HTML %s", htmlPath.c_str());
  } else {
    Storage.mkdir(htmlDir.c_str());

    // Retry logic for SD card timing issues
    bool streamed = false;
    uint32_t fileSize = 0;
    for (int attempt = 0; attempt < 3 && !streamed; attempt++) {
      if (attempt > 0) {
        LOG_DBG("SCT", "Retrying stream (attempt %d)...", attempt + 1);
        delay(50);  // Brief delay before retry
      }

      // Remove any incomplete file from previous attempt before retrying
      if (Storage.exists(tmpHtmlPath.c_str())) {
        Storage.remove(tmpHtmlPath.c_str());
      }

      HalFile tmpHtml;
      if (!Storage.openFileForWrite("SCT", tmpHtmlPath, tmpHtml)) {
        continue;
      }
      // Larger chunks mean far fewer SD writes inflating the HTML; a 1KB chunk turned a 584KB
      // single-spine novel into ~570 tiny writes (multi-second). 8KB keeps the transient buffers
      // small while cutting the write count 8x.
      streamed = epub->readItemContentsToStream(localPath, tmpHtml, 8192);
      fileSize = tmpHtml.size();
      // Explicitly close() file before calling Storage.remove()
      tmpHtml.close();

      // If streaming failed, remove the incomplete file immediately
      if (!streamed && Storage.exists(tmpHtmlPath.c_str())) {
        Storage.remove(tmpHtmlPath.c_str());
        LOG_DBG("SCT", "Removed incomplete temp file after failed attempt");
      }
    }

    if (!streamed) {
      EpubDiagnostics::record("html_cache_inflate", spineIndex, -1, 0, fileSize, 0, fileSize, 0);
      LOG_ERR("SCT", "Failed to stream item contents to temp file after retries");
      logSectionMemory("section_build_fail reason=html_inflate", spineIndex, builtPageCount_);
      logSectionMemory("section_transients_released", spineIndex, builtPageCount_);
      return false;
    }

    EpubDiagnostics::record("html_cache_inflate", spineIndex, -1, 0, fileSize, 1, fileSize, 1);
    LOG_DBG("SCT", "Streamed temp HTML to %s (%d bytes)", tmpHtmlPath.c_str(), fileSize);

    // Promote to the persistent HTML cache immediately -- the inflate is complete and the bytes are
    // valid regardless of whether the layout build finishes, so reopening (even a window-only spine
    // that never finalizes its .bin) skips re-inflation. If the rename fails we just parse the temp.
    if (Storage.rename(tmpHtmlPath.c_str(), htmlPath.c_str())) {
      htmlCached = true;
    } else {
      LOG_DBG("SCT", "Failed to promote HTML cache; parsing from temp");
    }
  }

  if (!Storage.openFileForWrite("SCT", binTmpPath(), file)) {
    if (!reusedHtml) Storage.remove(tmpHtmlPath.c_str());
    logSectionMemory("section_build_fail reason=section_file_open", spineIndex, builtPageCount_);
    logSectionMemory("section_transients_released", spineIndex, builtPageCount_);
    return false;
  }
  // Header is written with the incomplete-version sentinel; finalizeBuild() commits it.
  writeSectionFileHeader(spec);

  auto ctx = makeUniqueNoThrow<BuildContext>();
  if (!ctx) {
    LOG_ERR("SCT", "OOM: BuildContext");
    file.close();
    Storage.remove(binTmpPath().c_str());
    if (!reusedHtml) Storage.remove(tmpHtmlPath.c_str());
    logSectionMemory("section_build_fail reason=context_alloc", spineIndex, builtPageCount_);
    logSectionMemory("section_transients_released", spineIndex, builtPageCount_);
    return false;
  }
  // htmlCached == "htmlPath is the live cache" (reused, or just promoted). finalizeBuild/abandonBuild
  // then leave the cached HTML alone; only an un-promoted temp (rename failed) is theirs to clean up.
  ctx->reusedHtml = htmlCached;
  ctx->spec = spec;
  ctx->htmlPath = htmlPath;
  ctx->tmpHtmlPath = tmpHtmlPath;
  ctx->parsePath = htmlCached ? htmlPath : tmpHtmlPath;

  // Derive the content base directory and image cache path prefix for the parser
  const size_t lastSlash = localPath.find_last_of('/');
  ctx->contentBase = (lastSlash != std::string::npos) ? localPath.substr(0, lastSlash + 1) : "";
  ctx->imageBasePath = epub->getCachePath() + "/img_" + std::to_string(spineIndex) + "_";

  if (spec.embeddedStyle) {
    ctx->cssParser = epub->getCssParser();
    EpubDiagnostics::record("css_cache_prepare", spineIndex, -1, 0, 0, ctx->cssParser ? 1 : 0);
    if (ctx->cssParser && !ctx->cssParser->loadFromCache()) {
      LOG_ERR("SCT", "Failed to load CSS from cache");
    }
  }

  // Collect TOC anchors for this spine so the parser can insert page breaks at chapter boundaries
  std::vector<std::string> tocAnchors;
  const int startTocIndex = epub->getTocIndexForSpineIndex(spineIndex);
  if (startTocIndex >= 0) {
    for (int i = startTocIndex; i < epub->getTocItemsCount(); i++) {
      auto entry = epub->getTocItem(i);
      if (entry.spineIndex != spineIndex) break;
      if (!entry.anchor.empty()) {
        tocAnchors.push_back(std::move(entry.anchor));
      }
    }
  }

  // The parser stores the path/contentBase/imageBasePath by reference, so they must
  // live in the BuildContext (which outlives the parser). The page-complete callback
  // captures the BuildContext pointer to append to its in-RAM LUT; build_ owns the
  // context for the parser's whole lifetime.
  BuildContext* ctxPtr = ctx.get();
  ctx->parser = makeUniqueNoThrow<ChapterHtmlSlimParser>(
      epub, ctxPtr->parsePath, renderer, spec.fontId, spec.lineCompression, spec.extraParagraphSpacing,
      spec.paragraphAlignment, spec.viewportWidth, spec.viewportHeight, spec.hyphenationEnabled,
      spec.focusReadingEnabled, spec.forceParagraphIndents, spec.wordSpacing,
      [this, ctxPtr](std::unique_ptr<Page> page, const uint16_t paragraphIndex, const uint16_t listItemIndex) {
        ctxPtr->lut.push_back({this->onPageComplete(std::move(page)), paragraphIndex, listItemIndex});
      },
      spec.embeddedStyle, ctxPtr->contentBase, ctxPtr->imageBasePath, spec.imageRendering, std::move(tocAnchors),
      popupFn, ctxPtr->cssParser, recoverBareAmpersands, spec.characterSpacing, spec.publisherFamilyId,
      spec.publisherCssRunsEnabled);
  if (!ctx->parser) {
    LOG_ERR("SCT", "OOM: ChapterHtmlSlimParser");
    if (ctx->cssParser) ctx->cssParser->clearAndReleaseStorage();
    file.close();
    Storage.remove(binTmpPath().c_str());
    if (!reusedHtml) Storage.remove(tmpHtmlPath.c_str());
    logSectionMemory("section_build_fail reason=parser_alloc", spineIndex, builtPageCount_);
    logSectionMemory("section_transients_released", spineIndex, builtPageCount_);
    return false;
  }

  Hyphenator::setPreferredLanguage(epub->getLanguage());
  build_ = std::move(ctx);

  if (!build_->parser->beginParse()) {
    LOG_ERR("SCT", "Failed to begin parse");
    logSectionMemory("section_build_fail reason=begin_parse", spineIndex, builtPageCount_);
    abandonBuild();
    return false;
  }
  build_->totalBytes = build_->parser->parseTotalBytes();
  EpubDiagnostics::record("section_build_parser_ready", spineIndex, -1, 0, 0, 0, build_->totalBytes,
                          recoverBareAmpersands ? 2 : 1);
  logSectionMemory("section_build_active", spineIndex, builtPageCount_);
  return true;
}

bool Section::buildSomeMore(const int maxPages) {
  const unsigned long chunkStartMs = millis();
  const int chunkStartPageCount = builtPageCount_;
  const auto recordChunk = [this, chunkStartMs, chunkStartPageCount](const int result) {
    const size_t consumed = build_ && build_->parser ? build_->parser->parseBytesConsumed() : 0;
    const size_t total = build_ ? build_->totalBytes : 0;
    if (result && build_ && total > 0) {
      const size_t percent = static_cast<size_t>(std::min<uint64_t>(
          100, static_cast<uint64_t>(consumed) * 100ULL / static_cast<uint64_t>(total)));
      const uint8_t bucket = static_cast<uint8_t>(percent / 20);
      if (bucket > build_->lastLoggedProgressBucket) {
        build_->lastLoggedProgressBucket = bucket;
        LOG_INF("SCT", "section_build_progress spine=%d percent=%u pages=%u free=%u largest=%u", spineIndex,
                static_cast<unsigned>(bucket * 20), static_cast<unsigned>(builtPageCount_),
                static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
      }
    }
    EpubDiagnostics::record("section_build_chunk", spineIndex, builtPageCount_, millis() - chunkStartMs, 0,
                            builtPageCount_ - chunkStartPageCount, consumed, result);
    EpubDiagnostics::record("section_build_progress", spineIndex, builtPageCount_, 0, 0, consumed, total, result);
  };
  if (!build_ || !build_->parser) {
    LOG_ERR("SCT", "buildSomeMore with no active build");
    logSectionMemory("section_build_fail reason=missing_context", spineIndex, builtPageCount_);
    return false;
  }
  // Pace on pages laid out by THIS build, not pageCount: during a rebuild over a partial,
  // pageCount stays pinned at the partial's watermark until the build passes it, which
  // would otherwise turn one "small" chunk into a blocking rebuild of the whole watermark.
  int startCount = builtPageCount_;
  for (;;) {
    const auto status = build_->parser->parseStep();
    if (status == ChapterHtmlSlimParser::ParseStatus::Error) {
      if (build_->parser->shouldRetryWithAmpersandRecovery()) {
        const ReaderRenderSpec retrySpec = build_->spec;
        LOG_DBG("SCT", "Retrying section after invalid token with bare-ampersand recovery");
        resetBuildForRetry();
        if (!startBuild(retrySpec, nullptr, true)) {
          recordChunk(0);
          return false;
        }
        startCount = 0;
        continue;
      }
      LOG_ERR("SCT", "Parse error during incremental build");
      logSectionMemory("section_build_fail reason=parse", spineIndex, builtPageCount_);
      recordChunk(0);
      abandonBuild();
      return false;
    }
    if (status == ChapterHtmlSlimParser::ParseStatus::Done) {
      const bool finalized = finalizeBuild();
      recordChunk(finalized ? 1 : 0);
      if (!finalized) logSectionMemory("section_build_fail reason=finalize", spineIndex, builtPageCount_);
      return finalized;
    }
    // ParseStatus::More: yield once we've laid out the requested number of pages.
    if (maxPages > 0 && (builtPageCount_ - startCount) >= maxPages) {
      build_->bytesConsumed = build_->parser->parseBytesConsumed();
      recordChunk(1);
      return true;
    }
  }
}

void Section::resetBuildForRetry() {
  if (!build_) return;

  if (build_->parser) build_->parser->abortParse();
  if (build_->cssParser) build_->cssParser->clear();
  if (file) {
    file.close();
    Storage.remove(binTmpPath().c_str());
  }
  if (!build_->reusedHtml && Storage.exists(build_->tmpHtmlPath.c_str())) {
    Storage.remove(build_->tmpHtmlPath.c_str());
  }

  // Keep filePath and its partial metadata intact. startBuild() will recreate
  // only the temporary layout file, while the retry owns a fresh parser and LUT.
  build_.reset();
  buildComplete_ = false;
  pageCount = partial_ ? partialPageCount_ : 0;
  builtPageCount_ = 0;
}

bool Section::hasHtmlCache() const {
  const std::string htmlPath = epub->getCachePath() + "/html/" + std::to_string(spineIndex) + ".html";
  return Storage.exists(htmlPath.c_str());
}

std::optional<uint16_t> Section::findAnchorDuringBuild(const std::string& anchor) const {
  if (!build_ || !build_->parser) return std::nullopt;
  for (const auto& [key, page] : build_->parser->getAnchors()) {
    if (key == anchor) return page;
  }
  return std::nullopt;
}

std::optional<uint16_t> Section::findAnchor(const std::string& anchor) const {
  if (const auto page = findAnchorDuringBuild(anchor)) {
    return page;
  }
  // Fall back to the on-disk anchor map: a finalized section, or a partial whose map
  // covers everything up to its watermark (nullopt past it -- build further and retry).
  return getPageForAnchor(anchor);
}

uint16_t Section::estimatedTotalPages() const {
  // Extrapolation from a suspended session's watermark trailer. A static snapshot, so no EMA
  // damping is needed. Also the best guess while a rebuild is running but hasn't laid out
  // enough pages yet to extrapolate from its own progress.
  const auto partialEstimate = [this]() -> uint16_t {
    if (!partial_ || partialBytesConsumed_ == 0 || partialTotalBytes_ <= partialBytesConsumed_) {
      return pageCount;
    }
    const uint64_t est = static_cast<uint64_t>(partialPageCount_) * partialTotalBytes_ / partialBytesConsumed_;
    if (est <= pageCount) return pageCount;
    return est > 60000 ? 60000 : static_cast<uint16_t>(est);
  };

  if (!build_) {
    return partial_ ? partialEstimate() : pageCount;  // partial -> extrapolate, finalized -> exact
  }
  const uint32_t consumed = build_->bytesConsumed;
  const uint32_t total = build_->totalBytes;
  if (builtPageCount_ == 0 || consumed == 0 || total <= consumed) return partialEstimate();

  // Raw extrapolation: scale the pages built so far by the fraction of HTML still unparsed. This
  // re-derives from a growing, non-uniform sample, so it jitters up and down as the build crosses
  // dense vs sparse regions of the chapter.
  const uint64_t raw = static_cast<uint64_t>(builtPageCount_) * total / consumed;

  // Damp that jitter with an exponential moving average. Step it once per build advance (keyed on
  // bytesConsumed) rather than per status-bar redraw, so the smoothing rate doesn't depend on how
  // often we repaint. As the build nears the end, consumed -> total and raw -> the built count, so
  // the average settles onto the true count (and finalizeBuild then returns the exact pageCount).
  constexpr float ALPHA = 0.25f;  // weight of each new sample; lower = steadier but slower to settle
  if (build_->smoothedEstimate <= 0) {
    build_->smoothedEstimate = static_cast<float>(raw);  // seed on the first estimate
  } else if (consumed != build_->smoothedAtConsumed) {
    build_->smoothedEstimate += ALPHA * (static_cast<float>(raw) - build_->smoothedEstimate);
  }
  build_->smoothedAtConsumed = consumed;

  const uint64_t est = static_cast<uint64_t>(build_->smoothedEstimate + 0.5f);
  if (est <= pageCount) return pageCount;  // never fewer than the pages already available
  return est > 60000 ? 60000 : static_cast<uint16_t>(est);
}

// Write the LUTs and anchor map into the open tmp .bin, patch the header with the built
// page count and table offsets, stamp `version` as the commit point, then swap the tmp
// file over filePath. For SECTION_FILE_PARTIAL_VERSION a watermark trailer
// (bytesConsumed, totalBytes) is appended after the li LUT so a later open can estimate
// the total page count. The parser must still be alive (anchors are read from it).
// On failure the tmp is removed and any pre-existing file at filePath is left intact.
bool Section::commitBuildFile(const uint8_t version, const uint32_t bytesConsumed, const uint32_t totalBytes) {
  const bool asPartial = (version == SECTION_FILE_PARTIAL_VERSION);

  const auto failCommit = [this]() {
    // Explicit close() required before remove (member variable, O_RDWR handle).
    file.close();
    Storage.remove(binTmpPath().c_str());
    return false;
  };

  const uint32_t lutOffset = file.position();
  for (const auto& entry : build_->lut) {
    if (entry.fileOffset == 0) {
      LOG_ERR("SCT", "Failed to write LUT due to invalid page positions");
      return failCommit();
    }
    serialization::writePod(file, entry.fileOffset);
  }

  // Write anchor-to-page map for fragment navigation (e.g. footnote targets). For a
  // partial, skip anchors that landed on the incomplete trailing page the suspend drops.
  const uint32_t anchorMapOffset = file.position();
  const auto& anchors = build_->parser->getAnchors();
  uint16_t anchorCount = 0;
  for (const auto& [anchor, page] : anchors) {
    if (!asPartial || page < builtPageCount_) anchorCount++;
  }
  serialization::writePod(file, anchorCount);
  for (const auto& [anchor, page] : anchors) {
    if (asPartial && page >= builtPageCount_) continue;
    serialization::writeString(file, anchor);
    serialization::writePod(file, page);
  }

  const uint32_t paragraphLutOffset = file.position();
  serialization::writePod(file, static_cast<uint16_t>(build_->lut.size()));
  for (const auto& entry : build_->lut) {
    serialization::writePod(file, entry.paragraphIndex);
  }

  const uint32_t liLutFileOffset = static_cast<uint32_t>(file.position());
  for (const auto& entry : build_->lut) {
    serialization::writePod(file, entry.listItemIndex);
  }

  if (asPartial) {
    // Watermark trailer, located on load as liLutOffset + pageCount * sizeof(uint16_t).
    serialization::writePod(file, bytesConsumed);
    serialization::writePod(file, totalBytes);
  }

  // Patch header with the built page count and section offsets...
  file.seek(HEADER_SIZE - sizeof(uint32_t) * 4 - sizeof(builtPageCount_));
  serialization::writePod(file, builtPageCount_);
  serialization::writePod(file, lutOffset);
  serialization::writePod(file, anchorMapOffset);
  serialization::writePod(file, paragraphLutOffset);
  serialization::writePod(file, liLutFileOffset);
  // ...then commit by overwriting the sentinel version with the real one. Writing the
  // version last makes it the commit point: a crash before here leaves version 0.
  file.seek(0);
  serialization::writePod(file, version);
  // Explicit close() required: member variable persists beyond function scope
  file.close();

  // Swap into place. A crash between remove and rename loses the old file but keeps a
  // fully-committed tmp; the next build just removes it and rebuilds.
  if (Storage.exists(filePath.c_str())) {
    Storage.remove(filePath.c_str());
  }
  if (!Storage.rename(binTmpPath().c_str(), filePath.c_str())) {
    LOG_ERR("SCT", "Failed to move built section into place");
    Storage.remove(binTmpPath().c_str());
    return false;
  }
  return true;
}

bool Section::finalizeBuild() {
  EpubDiagnostics::Scope diagnostics("section_build_finalize_start", "section_build_finalize_end", spineIndex);
  const size_t freeAtFinalizeStart = ESP.getFreeHeap();
  const size_t largestAtFinalizeStart = ESP.getMaxAllocHeap();
  // Flush the trailing page (emits the last page via the completePageFn into the LUT).
  build_->parser->finishParse();

  if (!build_->reusedHtml) {
    // Parse succeeded: promote the freshly unzipped HTML to the persistent cache so future
    // rebuilds skip zip inflation. If promotion fails, drop the temp -- the build still succeeded.
    if (!Storage.rename(build_->tmpHtmlPath.c_str(), build_->htmlPath.c_str())) {
      LOG_DBG("SCT", "Failed to promote HTML cache, removing temp");
      Storage.remove(build_->tmpHtmlPath.c_str());
    }
  }

  const bool committed = commitBuildFile(SECTION_FILE_VERSION, 0, 0);
  const size_t freeBeforeCssClear = ESP.getFreeHeap();
  const size_t largestBeforeCssClear = ESP.getMaxAllocHeap();
  const size_t lutCapacityBytes = build_->lut.capacity() * sizeof(PageLutEntry);
  const size_t buildStringCapacity = build_->parsePath.capacity() + build_->contentBase.capacity() +
                                     build_->imageBasePath.capacity() + build_->htmlPath.capacity() +
                                     build_->tmpHtmlPath.capacity();
  const size_t cssRulesBeforeClear = build_->cssParser ? build_->cssParser->ruleCount() : 0;
  const size_t cssBucketsBeforeClear = build_->cssParser ? build_->cssParser->bucketCount() : 0;
  if (build_->cssParser) {
    if (committed) {
      build_->cssParser->clear();
    } else {
      LOG_INF("SCT", "section_css_release spine=%d rules=%u buckets=%u", spineIndex,
              static_cast<unsigned>(build_->cssParser->ruleCount()),
              static_cast<unsigned>(build_->cssParser->bucketCount()));
      build_->cssParser->clearAndReleaseStorage();
    }
  }
  const size_t freeAfterCssClear = ESP.getFreeHeap();
  const size_t largestAfterCssClear = ESP.getMaxAllocHeap();
  const size_t cssBucketsAfterClear = build_->cssParser ? build_->cssParser->bucketCount() : 0;
  const size_t freeBeforeBuildContextRelease = ESP.getFreeHeap();
  const size_t largestBeforeBuildContextRelease = ESP.getMaxAllocHeap();
  const size_t cssBucketsBeforeRelease = cssBucketsAfterClear;
  LOG_INF("SCT",
          "section_post_persist_before_release spine=%d pages=%u free=%u largest=%u lut_cap=%u path_cap=%u "
          "css_rules=%u css_buckets=%u",
          spineIndex, static_cast<unsigned>(builtPageCount_), static_cast<unsigned>(freeBeforeBuildContextRelease),
          static_cast<unsigned>(largestBeforeBuildContextRelease), static_cast<unsigned>(lutCapacityBytes),
          static_cast<unsigned>(buildStringCapacity), static_cast<unsigned>(cssRulesBeforeClear),
          static_cast<unsigned>(cssBucketsBeforeRelease));
  build_.reset();
  const size_t freeAfterBuildContextRelease = ESP.getFreeHeap();
  const size_t largestAfterBuildContextRelease = ESP.getMaxAllocHeap();

  // The serialized page contains resolved styles, so an empty CSS parser is no
  // longer needed by this section. Release only its retained hash buckets after
  // the parser/build context is gone; this never touches live rules or any
  // shared font/image cache. The next styled section reloads rules from cache.
  bool cssStorageReleased = false;
  size_t freeBeforeCssRelease = freeAfterBuildContextRelease;
  size_t largestBeforeCssRelease = largestAfterBuildContextRelease;
  size_t freeAfterCssRelease = freeAfterBuildContextRelease;
  size_t largestAfterCssRelease = largestAfterBuildContextRelease;
  size_t cssBucketsAfterRelease = cssBucketsBeforeRelease;
  if (committed && epub) {
    freeBeforeCssRelease = ESP.getFreeHeap();
    largestBeforeCssRelease = ESP.getMaxAllocHeap();
    cssStorageReleased = epub->releaseCssParserRetainedStorage();
    freeAfterCssRelease = ESP.getFreeHeap();
    largestAfterCssRelease = ESP.getMaxAllocHeap();
    if (const auto* cssParser = epub->getCssParser()) cssBucketsAfterRelease = cssParser->bucketCount();
  }
  LOG_INF("SCT",
          "section_post_persist_after_release spine=%d pages=%u free=%u largest=%u free_gain=%u largest_gain=%u "
          "build_context_free=%u css_buckets=%u->%u css_free=%u css_released=%u",
          spineIndex, static_cast<unsigned>(builtPageCount_), static_cast<unsigned>(freeAfterCssRelease),
          static_cast<unsigned>(largestAfterCssRelease),
          static_cast<unsigned>(freeAfterCssRelease > freeBeforeBuildContextRelease
                                   ? freeAfterCssRelease - freeBeforeBuildContextRelease
                                   : 0),
          static_cast<unsigned>(largestAfterCssRelease > largestBeforeBuildContextRelease
                                   ? largestAfterCssRelease - largestBeforeBuildContextRelease
                                   : 0),
          static_cast<unsigned>(freeAfterBuildContextRelease > freeBeforeBuildContextRelease
                                   ? freeAfterBuildContextRelease - freeBeforeBuildContextRelease
                                   : 0),
          static_cast<unsigned>(cssBucketsBeforeRelease), static_cast<unsigned>(cssBucketsAfterRelease),
          static_cast<unsigned>(freeAfterCssRelease > freeBeforeCssRelease ? freeAfterCssRelease - freeBeforeCssRelease
                                                                             : 0),
          cssStorageReleased ? 1U : 0U);
  LOG_INF("HEAPSHAPE", "stage=section_core_a spine=%d pages=%u free=%u/%u/%u/%u", spineIndex,
          static_cast<unsigned>(builtPageCount_), static_cast<unsigned>(freeAtFinalizeStart),
          static_cast<unsigned>(freeBeforeCssClear), static_cast<unsigned>(freeAfterCssClear),
          static_cast<unsigned>(ESP.getFreeHeap()));
  LOG_INF("HEAPSHAPE", "stage=section_core_b spine=%d largest=%u/%u/%u/%u min=%u", spineIndex,
          static_cast<unsigned>(largestAtFinalizeStart), static_cast<unsigned>(largestBeforeCssClear),
          static_cast<unsigned>(largestAfterCssClear), static_cast<unsigned>(ESP.getMaxAllocHeap()),
          static_cast<unsigned>(ESP.getMinFreeHeap()));
  LOG_INF("HEAPSHAPE", "stage=section_caps spine=%d lut=%u path=%u css=%u buckets=%u>%u", spineIndex,
          static_cast<unsigned>(lutCapacityBytes), static_cast<unsigned>(buildStringCapacity),
          static_cast<unsigned>(cssRulesBeforeClear), static_cast<unsigned>(cssBucketsBeforeClear),
          static_cast<unsigned>(cssBucketsAfterClear));
  LOG_INF("HEAPSHAPE", "stage=section_post_persist spine=%d free=%u/%u/%u largest=%u/%u/%u css=%u>%u",
          spineIndex, static_cast<unsigned>(freeBeforeBuildContextRelease),
          static_cast<unsigned>(freeAfterBuildContextRelease), static_cast<unsigned>(freeAfterCssRelease),
          static_cast<unsigned>(largestBeforeBuildContextRelease), static_cast<unsigned>(largestAfterBuildContextRelease),
          static_cast<unsigned>(largestAfterCssRelease), static_cast<unsigned>(cssBucketsBeforeRelease),
          static_cast<unsigned>(cssBucketsAfterRelease));
  if (!committed) {
    // commitBuildFile removed filePath before the failed swap, so nothing valid remains.
    partial_ = false;
    partialPageCount_ = 0;
    pageCount = 0;
    builtPageCount_ = 0;
    logSectionMemory("section_build_fail reason=commit", spineIndex, pageCount);
    logSectionMemory("section_transients_released", spineIndex, pageCount);
    return false;
  }
  buildComplete_ = true;
  partial_ = false;
  partialPageCount_ = 0;
  pageCount = builtPageCount_;
  EpubDiagnostics::record("section_build_finalized", spineIndex, pageCount, 0, 0, pageCount, 0, 1);
  logSectionMemory("section_build_complete", spineIndex, pageCount);
  logSectionMemory("section_transients_released", spineIndex, pageCount);
  return true;
}

void Section::suspendBuild() {
  if (!build_) return;
  logSectionMemory("section_suspend_begin", spineIndex, builtPageCount_);

  EpubDiagnostics::Scope diagnostics("section_build_suspend_start", "section_build_suspend_end", spineIndex,
                                     builtPageCount_);

  // Only worth persisting if this build produced pages a pre-existing partial doesn't
  // already cover; otherwise keep the older (bigger) partial and just drop the tmp.
  const bool worthKeeping = builtPageCount_ > 0 && (!partial_ || builtPageCount_ > partialPageCount_);

  bool committed = false;
  if (worthKeeping) {
    // Capture the parse watermark and commit before tearing the parser down (the anchor
    // map is read from it). The incomplete trailing page is intentionally not flushed:
    // only fully laid-out pages are persisted, and the rebuild re-derives the rest.
    const uint32_t consumed = static_cast<uint32_t>(build_->parser->parseBytesConsumed());
    committed = commitBuildFile(SECTION_FILE_PARTIAL_VERSION, consumed, build_->totalBytes);
    if (committed) {
      partial_ = true;
      partialPageCount_ = builtPageCount_;
      partialBytesConsumed_ = consumed;
      partialTotalBytes_ = build_->totalBytes;
      LOG_INF("SCT", "Suspended build: %u pages persisted", builtPageCount_);
    }
  }

  if (build_->parser) build_->parser->abortParse();
  if (build_->cssParser) build_->cssParser->clear();
  if (!committed && file) {
    // Explicit close() required before remove (member variable, O_RDWR handle).
    file.close();
    Storage.remove(binTmpPath().c_str());
  }
  if (!build_->reusedHtml && Storage.exists(build_->tmpHtmlPath.c_str())) {
    Storage.remove(build_->tmpHtmlPath.c_str());
  }
  build_.reset();
  buildComplete_ = false;
  pageCount = partial_ ? partialPageCount_ : 0;
  builtPageCount_ = 0;
  LOG_INF("SCT", "section_stopped spine=%d persisted=%d pages=%u building=%d free=%u largest=%u",
          spineIndex, committed ? 1 : 0, static_cast<unsigned>(pageCount), isBuilding() ? 1 : 0,
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  logSectionMemory("section_transients_released", spineIndex, pageCount);
}

void Section::abandonBuild() {
  if (!build_) return;
  logSectionMemory("section_abandon_begin", spineIndex, builtPageCount_);
  if (build_->parser) build_->parser->abortParse();
  if (build_->cssParser) {
    LOG_INF("SCT", "section_css_release spine=%d rules=%u buckets=%u", spineIndex,
            static_cast<unsigned>(build_->cssParser->ruleCount()),
            static_cast<unsigned>(build_->cssParser->bucketCount()));
    build_->cssParser->clearAndReleaseStorage();
  }
  if (file) {
    // Explicit close() required before remove (member variable, O_RDWR handle).
    file.close();
    Storage.remove(binTmpPath().c_str());
  }
  // A parse error would recur against the same HTML, so drop any partial too -- resuming
  // from it would just re-enter the failing build every open.
  if (Storage.exists(filePath.c_str())) {
    Storage.remove(filePath.c_str());
  }
  if (!build_->reusedHtml && Storage.exists(build_->tmpHtmlPath.c_str())) {
    Storage.remove(build_->tmpHtmlPath.c_str());
  }
  build_.reset();
  buildComplete_ = false;
  partial_ = false;
  partialPageCount_ = 0;
  pageCount = 0;
  builtPageCount_ = 0;
  logSectionMemory("section_transients_released", spineIndex, pageCount);
}

std::unique_ptr<Page> Section::loadPageDuringBuild(const int page) {
  EpubDiagnostics::Scope diagnostics("page_deserialize_build_start", "page_deserialize_build_end", spineIndex, page);
  if (!build_ || page < 0 || page >= static_cast<int>(build_->lut.size()) || !file) {
    return nullptr;
  }
  const uint32_t pos = build_->lut[page].fileOffset;
  if (pos == 0) {
    return nullptr;
  }
  // The .bin is open O_RDWR for the build. Read the already-written page, then restore
  // the write cursor so the next onPageComplete keeps appending where it left off.
  const uint32_t writePos = file.position();
  if (!file.seek(pos)) return nullptr;
  auto p = Page::deserialize(file);
  if (!file.seek(writePos)) return nullptr;
  return p;
}

// Read a page from the committed file at filePath (finalized section or partial from a
// previous session). Uses a local handle so it is safe while a build holds the member
// `file` open on the tmp .bin.
std::unique_ptr<Page> Section::loadPageAt(const int page) const {
  EpubDiagnostics::Scope diagnostics("page_deserialize_start", "page_deserialize_end", spineIndex, page);
  HalFile f;
  if (!Storage.openFileForRead("SCT", filePath, f)) {
    return nullptr;
  }

  const size_t fileSize = f.size();
  if (fileSize < HEADER_SIZE || page < 0 || page >= pageCount ||
      !f.seek(HEADER_SIZE - sizeof(uint32_t) * 4)) {
    return nullptr;
  }
  uint32_t lutOffset = 0;
  if (!serialization::readPod(f, lutOffset) || lutOffset < HEADER_SIZE || lutOffset > fileSize ||
      static_cast<size_t>(pageCount) > (fileSize - lutOffset) / sizeof(uint32_t)) {
    return nullptr;
  }
  const size_t pageEntryOffset = static_cast<size_t>(lutOffset) + sizeof(uint32_t) * page;
  if (!f.seek(pageEntryOffset)) return nullptr;
  uint32_t pagePos = 0;
  if (!serialization::readPod(f, pagePos) || pagePos < HEADER_SIZE || pagePos >= lutOffset || pagePos >= fileSize ||
      !f.seek(pagePos)) {
    return nullptr;
  }

  return Page::deserialize(f);
  // No f.close() needed -- DESTRUCTOR_CLOSES_FILE=1 handles it at scope exit
}

std::unique_ptr<Page> Section::loadPage(const int page) {
  if (page < 0) {
    return nullptr;
  }
  if (build_ && page < static_cast<int>(build_->lut.size())) {
    return loadPageDuringBuild(page);
  }
  // Not (yet) in the active build: serve from the file on disk -- a finalized section,
  // or a partial from a previous session whose pages the rebuild hasn't reached again.
  const int onDisk = partial_ ? partialPageCount_ : (build_ ? 0 : pageCount);
  if (page >= onDisk) {
    return nullptr;
  }
  return loadPageAt(page);
}

std::string Section::getTextFromSectionFile() {
  std::string fullText;
  auto p = loadPage(currentPage);
  if (p) {
    for (const auto& el : p->elements) {
      if (el->getTag() == TAG_PageLine) {
        const auto& line = static_cast<const PageLine&>(*el);
        if (line.getBlock()) {
          const auto& block = *line.getBlock();
          for (uint16_t i = 0; i < block.wordCount(); i++) {
            if (!fullText.empty()) fullText += " ";
            fullText += block.wordText(i);
          }
        }
      }
    }
  }
  return fullText;
}

std::optional<uint16_t> Section::getCachedPageCount() const {
  HalFile f;
  if (!Storage.openFileForRead("SCT", filePath, f)) {
    return std::nullopt;
  }

  const uint32_t fileSize = f.size();
  if (fileSize < HEADER_SIZE) {
    return std::nullopt;
  }

  // Only a finalized section's count is the chapter total; a partial's count is just the
  // suspended build's watermark, which would skew progress mapping. Callers fall back to
  // their own estimates.
  uint8_t version;
  serialization::readPod(f, version);
  if (version != SECTION_FILE_VERSION) {
    return std::nullopt;
  }

  f.seek(HEADER_SIZE - sizeof(uint32_t) * 4 - sizeof(uint16_t));
  uint16_t count;
  serialization::readPod(f, count);
  return count;
}

std::optional<uint16_t> Section::getPageForAnchor(const std::string& anchor) const {
  HalFile f;
  if (!Storage.openFileForRead("SCT", filePath, f)) {
    return std::nullopt;
  }

  const uint32_t fileSize = f.size();
  f.seek(HEADER_SIZE - sizeof(uint32_t) * 3);
  uint32_t anchorMapOffset;
  serialization::readPod(f, anchorMapOffset);
  if (anchorMapOffset == 0 || anchorMapOffset >= fileSize) {
    return std::nullopt;
  }

  f.seek(anchorMapOffset);
  uint16_t count;
  serialization::readPod(f, count);
  for (uint16_t i = 0; i < count; i++) {
    std::string key;
    uint16_t page;
    serialization::readString(f, key);
    serialization::readPod(f, page);
    if (key == anchor) {
      return page;
    }
  }

  return std::nullopt;
}

std::optional<uint16_t> Section::getPageForParagraphIndex(const uint16_t pIndex) const {
  HalFile f;
  if (!Storage.openFileForRead("SCT", filePath, f)) {
    return std::nullopt;
  }

  const uint32_t fileSize = f.size();
  f.seek(HEADER_SIZE - sizeof(uint32_t) * 2);
  uint32_t paragraphLutOffset;
  serialization::readPod(f, paragraphLutOffset);
  if (paragraphLutOffset == 0 || paragraphLutOffset >= fileSize) {
    return std::nullopt;
  }

  f.seek(paragraphLutOffset);
  uint16_t count;
  serialization::readPod(f, count);
  if (count == 0) {
    return std::nullopt;
  }

  const uint32_t lutEnd = paragraphLutOffset + sizeof(uint16_t) + count * sizeof(uint16_t);
  if (lutEnd > fileSize) {
    return std::nullopt;
  }

  uint16_t resultPage = count - 1;
  for (uint16_t i = 0; i < count; i++) {
    uint16_t pagePIdx;
    serialization::readPod(f, pagePIdx);
    if (pagePIdx >= pIndex) {
      resultPage = i;
      break;
    }
  }

  return resultPage;
}

std::optional<uint16_t> Section::getParagraphIndexForPage(const uint16_t page) const {
  HalFile f;
  if (!Storage.openFileForRead("SCT", filePath, f)) {
    return std::nullopt;
  }

  const uint32_t fileSize = f.size();
  f.seek(HEADER_SIZE - sizeof(uint32_t) * 2);
  uint32_t paragraphLutOffset;
  serialization::readPod(f, paragraphLutOffset);
  if (paragraphLutOffset == 0 || paragraphLutOffset >= fileSize) {
    return std::nullopt;
  }

  f.seek(paragraphLutOffset);
  uint16_t count;
  serialization::readPod(f, count);
  if (count == 0 || page >= count) {
    return std::nullopt;
  }

  const uint32_t entryEnd = paragraphLutOffset + sizeof(uint16_t) + (page + 1) * sizeof(uint16_t);
  if (entryEnd > fileSize) {
    return std::nullopt;
  }

  f.seek(paragraphLutOffset + sizeof(uint16_t) + page * sizeof(uint16_t));
  uint16_t pIdx;
  serialization::readPod(f, pIdx);
  return pIdx;
}

std::optional<uint16_t> Section::getPageForListItemIndex(const uint16_t liIndex) const {
  HalFile f;
  if (!Storage.openFileForRead("SCT", filePath, f)) {
    return std::nullopt;
  }

  const uint32_t fileSize = f.size();
  f.seek(HEADER_SIZE - sizeof(uint32_t));
  uint32_t liLutOffset;
  serialization::readPod(f, liLutOffset);
  if (liLutOffset == 0 || liLutOffset >= fileSize) {
    return std::nullopt;
  }

  // The li LUT shares count with the paragraph LUT; read count from paragraphLutOffset
  f.seek(HEADER_SIZE - sizeof(uint32_t) * 2);
  uint32_t paragraphLutOffset;
  serialization::readPod(f, paragraphLutOffset);
  if (paragraphLutOffset == 0 || paragraphLutOffset >= fileSize) {
    return std::nullopt;
  }

  f.seek(paragraphLutOffset);
  uint16_t count;
  serialization::readPod(f, count);
  if (count == 0) {
    return std::nullopt;
  }

  const uint32_t lutEnd = liLutOffset + count * sizeof(uint16_t);
  if (lutEnd > fileSize) {
    return std::nullopt;
  }

  f.seek(liLutOffset);
  uint16_t resultPage = count - 1;
  for (uint16_t i = 0; i < count; i++) {
    uint16_t pageLiIdx;
    serialization::readPod(f, pageLiIdx);
    if (pageLiIdx >= liIndex) {
      resultPage = i;
      break;
    }
  }

  return resultPage;
}

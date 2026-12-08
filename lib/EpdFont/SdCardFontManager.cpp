#include "SdCardFontManager.h"

#include <Arduino.h>
#include <EpdFontFamily.h>
#include <GfxRenderer.h>
#include <Logging.h>
#include <SdCardFont.h>
#include <SdCardFontRegistry.h>

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include "../../src/util/S3BuiltinFontSource.h"
#include "../../src/util/S3NativeFontFamily.h"
#endif

#ifndef NOOIR_INTERFACE_FONT_DIAGNOSTICS
#define NOOIR_INTERFACE_FONT_DIAGNOSTICS 0
#endif

#if NOOIR_INTERFACE_FONT_DIAGNOSTICS
namespace {
uint8_t interfaceFontLoadDiagnosticRecords = 0;
}
#endif

SdCardFontManager::~SdCardFontManager() {
  for (auto& lf : loaded_) {
    delete lf.font;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
    delete lf.native;
#endif
  }
}

// FNV-1a continuation: seeds with contentHash, then hashes family name + point size.
// Produces a deterministic ID that is stable across load/unload cycles and reboots,
// and changes when font content changes (different header/TOC = different contentHash).
int SdCardFontManager::computeFontId(const uint32_t contentHash, const char* familyName,
                                     const uint8_t pointSize) const {
  static constexpr uint32_t FNV_PRIME = 16777619u;
  uint32_t hash = contentHash ^ idSalt_;
  while (*familyName) {
    hash ^= static_cast<uint8_t>(*familyName++);
    hash *= FNV_PRIME;
  }
  hash ^= pointSize;
  hash *= FNV_PRIME;
  int id = static_cast<int>(hash);
  return id != 0 ? id : 1;  // 0 is reserved as "not found" sentinel
}

bool SdCardFontManager::loadFile(const SdCardFontFileInfo& file, const char* familyName, GfxRenderer& renderer,
                                 const uint8_t styleMask, int& fontId, uint8_t* loadedStyleMask) {
  fontId = 0;
  if (loadedStyleMask) *loadedStyleMask = 0;
  auto* font = new (std::nothrow) SdCardFont();
  if (!font) {
    LOG_ERR("SDMGR", "Failed to allocate SdCardFont for %s", file.path.c_str());
    return false;
  }

  const unsigned long startedMs = millis();
  if (!font->load(file.path.c_str(), styleMask)) {
    LOG_ERR("SDMGR", "Failed to load %s", file.path.c_str());
    delete font;
    return false;
  }
  const uint8_t loadedMask = font->loadedStyleMask();
  if (loadedStyleMask) *loadedStyleMask = loadedMask;
  if (loadedMask == 0) {
    delete font;
    return true;
  }
#if NOOIR_INTERFACE_FONT_DIAGNOSTICS
  if (interfaceFontLoadDiagnosticRecords < 16) {
    LOG_INF("UIFONT", "load pt=%u ms=%lu styles=%u", file.pointSize, millis() - startedMs, font->styleCount());
    ++interfaceFontLoadDiagnosticRecords;
  }
#endif

  fontId = computeFontId(font->contentHash(), familyName, file.pointSize);
  // Guard against collision with built-in font IDs (astronomically unlikely
  // with FNV-1a hashes, but provides a safety net)
  if (renderer.getFontMap().count(fontId) != 0) {
    LOG_ERR("SDMGR", "Font ID %d collides with existing font, skipping %s", fontId, file.path.c_str());
    delete font;
    return false;
  }
  if (file.pointSize == 8) {
    const uint32_t coverageBytes = font->retainedCoverageBytes();
    LOG_INF("SDMEM", "owner=8pt_coverage event=loaded role=%s manager=%p font=%p id=%d bytes=%u free=%u largest=%u",
            idSalt_ == 0 ? "reader_or_fallback" : "interface", static_cast<const void*>(this),
            static_cast<const void*>(font), fontId, static_cast<unsigned>(coverageBytes),
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
    font->logCoverageOwners();
  }
  renderer.registerSdCardFont(fontId, font);
  renderer.registerFontPointSize(fontId, file.pointSize);
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  loaded_.push_back({font, fontId, file.pointSize, nullptr});
#else
  loaded_.push_back({font, fontId, file.pointSize});
#endif

  LOG_DBG("SDMGR", "Loaded %s size=%u id=%d styles=%u", file.path.c_str(), file.pointSize, fontId, font->styleCount());

  EpdFontFamily fontFamily(font->getEpdFont(0), font->getEpdFont(1), font->getEpdFont(2), font->getEpdFont(3));
  renderer.insertFont(fontId, fontFamily);
  return true;
}

bool SdCardFontManager::loadFamily(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, uint8_t fontSizeEnum) {
  static constexpr uint8_t kReaderPointSizes[] = {12, 14, 16, 18};
  const uint8_t sizeIndex = fontSizeEnum < 4 ? fontSizeEnum : 1;
  return loadFamily(family, renderer, fontSizeEnum, kReaderPointSizes[sizeIndex]);
}

bool SdCardFontManager::loadFamily(const SdCardFontFamilyInfo& family, GfxRenderer& renderer,
                                   const uint8_t fontSizeEnum, const uint8_t physicalPointSize) {
  // Unload any previously loaded family first
  if (!loadedFamilyName_.empty()) {
    unloadAll(renderer);
  }

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  // Preserve the established .cpfont path whenever the family contains one.
  // A scalable face is used only for a native-only family discovered on S3.
  if (family.files.empty() && !family.nativeFontPath.empty()) {
    if (family.hasNativeStyleSet()) return loadNativeStyleSet(family, renderer, physicalPointSize);
    return loadNativePointSize(family, renderer, physicalPointSize);
  }
#endif

  // Select the physical point size closest to the built-in reader sizes. Some
  // CJK font packs only ship larger sizes, so ordinal selection can make
  // MEDIUM load 18pt+ and produce oversized pages on small devices.
  const SdCardFontFileInfo* selected = family.findClosestReaderSize(fontSizeEnum);
  if (!selected) {
    LOG_ERR("SDMGR", "Family %s has no files to load", family.name.c_str());
    return false;
  }

  int fontId = 0;
  if (!loadFile(*selected, family.name.c_str(), renderer, SdCardFontStyleMask::kAll, fontId) || fontId == 0) {
    return false;
  }

  renderer.bindArabicFallbackForPointSize(fontId, selected->pointSize);
  loadedFamilyName_ = family.name;
  loadedPointSize_ = selected->pointSize;
  return true;
}

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
bool SdCardFontManager::loadNativeFamily(const SdCardFontFamilyInfo& family, GfxRenderer& renderer,
                                         const uint8_t fontSizeEnum) {
  static constexpr uint8_t kReaderPointSizes[] = {12, 14, 16, 18};
  const uint8_t sizeIndex = fontSizeEnum < 4 ? fontSizeEnum : 1;
  return loadNativePointSize(family, renderer, kReaderPointSizes[sizeIndex]);
}

bool SdCardFontManager::loadNativePointSize(const SdCardFontFamilyInfo& family, GfxRenderer& renderer,
                                            const uint8_t pointSize) {
  return loadNativeSize(family, renderer, pointSize, true);
}

bool SdCardFontManager::loadNativeStyleSet(const SdCardFontFamilyInfo& family, GfxRenderer& renderer,
                                           const uint8_t pointSize) {
  if (!family.hasNativeStyleSet() || pointSize < 8 || pointSize > 22) return false;
  std::unique_ptr<S3NativeFontFamily> native(new (std::nothrow) S3NativeFontFamily());
  if (!native || !native->loadStyleSet(family.nativeStylePaths, pointSize, true)) return false;
  return registerNativeFamily(std::move(native), family.name.c_str(), family.nativeStylePaths[0].c_str(), renderer,
                              pointSize);
}

bool SdCardFontManager::loadNativeSize(const SdCardFontFamilyInfo& family, GfxRenderer& renderer,
                                       const uint8_t pointSize, const bool enableGlyphCache) {
  if (family.nativeFontPath.empty() || pointSize == 0) return false;

  std::unique_ptr<S3NativeFontFamily> native(new (std::nothrow) S3NativeFontFamily());
  if (!native || !native->load(family.nativeFontPath.c_str(), pointSize, enableGlyphCache)) return false;
  return registerNativeFamily(std::move(native), family.name.c_str(), family.nativeFontPath.c_str(), renderer,
                              pointSize);
}

bool SdCardFontManager::loadBuiltinNativeTypeface(const char* stableFamilyId, GfxRenderer& renderer,
                                                  const uint8_t pointSize, const bool enableGlyphCache) {
  if (pointSize < 8 || pointSize > 22) return false;
  S3BuiltinTypeface typeface{};
  if (!s3BuiltinTypefaceFromStableId(stableFamilyId, typeface)) return false;
  const char* familyName = nullptr;
  switch (typeface) {
    case S3BuiltinTypeface::LexendDeca:
      familyName = "Lexend Deca";
      break;
    case S3BuiltinTypeface::Bitter:
      familyName = "Bitter";
      break;
    default:
      return false;
  }

  if (!loadedFamilyName_.empty()) unloadAll(renderer);
  auto source = openS3BuiltinTypeface(typeface);
  std::unique_ptr<S3NativeFontFamily> native(new (std::nothrow) S3NativeFontFamily());
  if (!source || !native || !native->load(std::move(source), pointSize, enableGlyphCache)) return false;
  return registerNativeFamily(std::move(native), familyName, familyName, renderer, pointSize);
}

bool SdCardFontManager::registerNativeFamily(std::unique_ptr<S3NativeFontFamily> native, const char* familyName,
                                             const char* sourceDescription, GfxRenderer& renderer,
                                             const uint8_t pointSize) {
  if (!native || !native->ready() || !familyName || !familyName[0] || pointSize == 0) return false;
  // Runtime font IDs must be positive. Mix a bounded file fingerprint with
  // the existing family/size identity, then refuse all collisions.
  const uint32_t hash =
      static_cast<uint32_t>(computeFontId(native->contentFingerprint(), familyName, pointSize)) & 0x7fffffffu;
  const int fontId = static_cast<int>(hash == 0 ? 1 : hash);
  if (renderer.getFontMap().count(fontId) != 0 ||
      !renderer.registerRuntimeFontFamily(fontId, native->epdFamily(), pointSize)) {
    LOG_ERR("SDMGR", "Native font ID collision for %s", familyName);
    return false;
  }

  renderer.bindArabicFallbackForPointSize(fontId, pointSize);
  loaded_.push_back({nullptr, fontId, pointSize, native.release()});
  if (loadedFamilyName_.empty()) loadedFamilyName_ = familyName;
  if (loadedPointSize_ == 0 || loadedPointSize_ == pointSize) loadedPointSize_ = pointSize;
  LOG_INF("SDMGR", "Loaded scalable family=%s source=%s point=%u id=%d", familyName, sourceDescription,
          static_cast<unsigned>(pointSize), fontId);
  return true;
}
#endif

bool SdCardFontManager::loadFamilyUiSizes(const SdCardFontFamilyInfo& family, GfxRenderer& renderer) {
  if (!beginFamilyUiSizes(family, renderer)) return false;

  static constexpr uint8_t kUiPointSizes[] = {8, 10, 12};
  static constexpr uint8_t kUiStyleMasks[] = {0x01, 0x03, 0x03};
  for (size_t i = 0; i < sizeof(kUiPointSizes) / sizeof(kUiPointSizes[0]); ++i) {
    if (!loadFamilyUiSize(family, renderer, kUiPointSizes[i], kUiStyleMasks[i])) {
      unloadAll(renderer, false);
      return false;
    }
  }

  return true;
}

bool SdCardFontManager::beginFamilyUiSizes(const SdCardFontFamilyInfo& family, GfxRenderer& renderer) {
  unloadAll(renderer, false);
  if (!family.hasInterfaceSizes()
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
      && family.nativeFontPath.empty()
#endif
  )
    return false;
  loadedFamilyName_ = family.name;
  loadedPointSize_ = 0;
  return true;
}

bool SdCardFontManager::loadFamilyUiSize(const SdCardFontFamilyInfo& family, GfxRenderer& renderer,
                                         const uint8_t pointSize, const uint8_t styleMask) {
  const SdCardFontFileInfo* file = family.findFile(pointSize);
  if (!file) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
    return !family.nativeFontPath.empty() && loadNativeSize(family, renderer, pointSize, false);
#else
    return false;
#endif
  }
  int fontId = 0;
  return loadFile(*file, family.name.c_str(), renderer, styleMask, fontId);
}

int SdCardFontManager::loadFamilyExtraSize(const SdCardFontFamilyInfo& family, GfxRenderer& renderer,
                                           uint8_t pointSize) {
  const SdCardFontFileInfo* file = family.findFile(pointSize);
  if (!file) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
    if (!family.nativeFontPath.empty()) {
      for (const auto& lf : loaded_)
        if (lf.size == pointSize) return lf.fontId;
      return loadNativeSize(family, renderer, pointSize, false) ? getFontIdForPointSize(pointSize) : 0;
    }
#endif
    return 0;  // family has no .cpfont at this exact size
  }

  // Reuse an already-loaded font of the same size (e.g. when a reader size
  // happens to match a UI size) instead of double-loading the file.
  for (const auto& lf : loaded_) {
    if (lf.size == pointSize) return lf.fontId;
  }

  int fontId = 0;
  if (!loadFile(*file, family.name.c_str(), renderer, SdCardFontStyleMask::kAll, fontId)) return 0;
  return fontId;
}

void SdCardFontManager::unloadAll(GfxRenderer& renderer, const bool clearRendererFallbacks) {
  // Reader and interface-font managers may coexist. Remove only IDs owned by
  // this manager; never clear the renderer-wide SD registry here.
  if (clearRendererFallbacks) renderer.clearFallbackFonts();
  bool releasedEightPointOwner = false;
  size_t eightPointFreeBefore = 0;
  size_t eightPointLargestBefore = 0;
  for (auto& lf : loaded_) {
    if (lf.size == 8 && lf.font) {
      if (!releasedEightPointOwner) {
        releasedEightPointOwner = true;
        eightPointFreeBefore = ESP.getFreeHeap();
        eightPointLargestBefore = ESP.getMaxAllocHeap();
      }
      LOG_INF("SDMEM", "owner=8pt_coverage event=release_begin role=%s manager=%p font=%p id=%d bytes=%u",
              idSalt_ == 0 ? "reader_or_fallback" : "interface", static_cast<const void*>(this),
              static_cast<const void*>(lf.font), lf.fontId, static_cast<unsigned>(lf.font->retainedCoverageBytes()));
      lf.font->logCoverageOwners();
    }
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
    if (lf.native) {
      renderer.unregisterRuntimeFontFamily(lf.fontId);
    } else {
      renderer.removeFont(lf.fontId);
    }
#else
    renderer.removeFont(lf.fontId);
#endif
    delete lf.font;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
    delete lf.native;
#endif
  }
  if (releasedEightPointOwner) {
    LOG_INF("SDMEM", "owner=8pt_coverage event=released role=%s manager=%p free=%u->%u largest=%u->%u",
            idSalt_ == 0 ? "reader_or_fallback" : "interface", static_cast<const void*>(this),
            static_cast<unsigned>(eightPointFreeBefore), static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(eightPointLargestBefore), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  }
  loaded_.clear();
  loadedFamilyName_.clear();
  loadedPointSize_ = 0;
}

void SdCardFontManager::releaseUiFallbackCaches() {
  // loaded_[0] is the reader-size font selected by loadFamily().  Any later
  // entries were loaded only for size-matched UI fallback.  Keep the selected
  // font's current mini data warm; the UI copies are rebuildable and can be
  // repopulated lazily when the UI is shown again.
  for (size_t i = 1; i < loaded_.size(); ++i) {
    if (loaded_[i].font) loaded_[i].font->releaseDisposableCaches();
  }
}

void SdCardFontManager::releaseReaderCaches() {
  for (auto& lf : loaded_) {
    if (lf.font) lf.font->releaseReaderCaches();
  }
}

void SdCardFontManager::releaseReaderFontOwner(GfxRenderer& renderer) {
  if (loaded_.empty() || loadedPointSize_ == 0 || loaded_.front().size != loadedPointSize_) return;

  const auto selected = loaded_.front();
  const bool sharedWithUiFallback = renderer.isUiFontReferenced(selected.fontId);
  const uint32_t coverageBytes = selected.font ? selected.font->retainedCoverageBytes() : 0;
  const size_t beforeFree = ESP.getFreeHeap();
  const size_t beforeLargest = ESP.getMaxAllocHeap();
  if (selected.font) selected.font->logCoverageOwners();
  if (sharedWithUiFallback) {
    LOG_INF("SDMEM",
            "owner=reader_font_coverage result=retained_actual_ui_reference pt=%u id=%d bytes=%u free=%u largest=%u",
            static_cast<unsigned>(selected.size), selected.fontId, static_cast<unsigned>(coverageBytes),
            static_cast<unsigned>(beforeFree), static_cast<unsigned>(beforeLargest));
    return;
  }

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  if (selected.native) {
    renderer.unregisterRuntimeFontFamily(selected.fontId);
    delete selected.native;
    loaded_.erase(loaded_.begin());
    loadedPointSize_ = 0;
    LOG_INF("SDMEM", "owner=native_reader_font result=unloaded pt=%u id=%d free=%u->%u largest=%u->%u",
            static_cast<unsigned>(selected.size), selected.fontId, static_cast<unsigned>(beforeFree),
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(beforeLargest),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    return;
  }
#endif

  renderer.removeFont(selected.fontId);
  delete selected.font;
  loaded_.erase(loaded_.begin());
  // Keep the family identity so ensureLoaded() can reload the selected size
  // at the next Reader entry, while preventing a remaining UI fallback font
  // from being mistaken for the selected Reader font.
  loadedPointSize_ = 0;
  LOG_INF("SDMEM",
          "owner=reader_font_coverage result=unloaded pt=%u id=%d ui_referenced=0 bytes=%u free=%u->%u largest=%u->%u",
          static_cast<unsigned>(selected.size), selected.fontId, static_cast<unsigned>(coverageBytes),
          static_cast<unsigned>(beforeFree), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(beforeLargest), static_cast<unsigned>(ESP.getMaxAllocHeap()));
}

void SdCardFontManager::beginAllocationRetryBoundary() {
  for (auto& lf : loaded_) {
    if (lf.font) lf.font->beginAllocationRetryBoundary();
  }
}

#if NOOIR_SD_FONT_DIAGNOSTICS
void SdCardFontManager::logMemoryStats(const char* stage) const {
  if (loaded_.empty()) {
    LOG_INF("SDMEM", "stage=%s n=0 free=%u min=%u max=%u", stage ? stage : "?", ESP.getFreeHeap(), ESP.getMinFreeHeap(),
            ESP.getMaxAllocHeap());
    return;
  }

  for (size_t slot = 0; slot < loaded_.size(); ++slot) {
    const auto& loaded = loaded_[slot];
    if (!loaded.font) continue;
    const auto mem = loaded.font->getMemoryStats();
    LOG_INF("SDMEM",
            "stage=%s slot=%u id=%d pt=%u ci=%u cov=%u ae=%u adv=%u pk=%u pl=%u mi=%u mg=%u mb=%u mk=%u ov=%u/%u "
            "tot=%u free=%u min=%u max=%u",
            stage ? stage : "?", static_cast<unsigned>(slot), loaded.fontId, static_cast<unsigned>(loaded.size),
            mem.coverageIntervals, mem.coverageBytes, mem.advanceEntries, mem.advanceBytes, mem.persistentKernBytes,
            mem.persistentLigatureBytes, mem.miniIntervalBytes, mem.miniGlyphBytes, mem.miniBitmapBytes,
            mem.miniKernBytes, mem.overflowGlyphs, mem.overflowBitmapBytes, mem.totalBytes, ESP.getFreeHeap(),
            ESP.getMinFreeHeap(), ESP.getMaxAllocHeap());
  }
}
#endif

int SdCardFontManager::getFontId(const std::string& familyName) const {
  if (familyName != loadedFamilyName_ || loaded_.empty() || loadedPointSize_ == 0) return 0;
  for (const auto& lf : loaded_) {
    if (lf.size == loadedPointSize_) return lf.fontId;
  }
  return 0;
}

int SdCardFontManager::getFontIdForPointSize(const uint8_t pointSize) const {
  for (const auto& lf : loaded_) {
    if (lf.size == pointSize) return lf.fontId;
  }
  return 0;
}

uint8_t SdCardFontManager::getLoadedStyleMaskForPointSize(const uint8_t pointSize) const {
  for (const auto& lf : loaded_) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
    if (lf.size == pointSize && lf.native) return 0x0f;
#endif
    if (lf.size == pointSize && lf.font) return lf.font->loadedStyleMask();
  }
  return 0;
}

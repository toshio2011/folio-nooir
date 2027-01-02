#pragma once

#include <SdCardFontManager.h>
#include <SdCardFontRegistry.h>

#include <atomic>
#include <string>

#ifndef NOOIR_SD_FONT_DIAGNOSTICS
#define NOOIR_SD_FONT_DIAGNOSTICS 0
#endif

class GfxRenderer;

/// Facade that owns the SD card font registry, manager, and resolver logic.
/// Hides implementation details behind a single begin() + ensureLoaded() API.
class SdCardFontSystem {
 public:
  SdCardFontSystem() = default;
  SdCardFontSystem(const SdCardFontSystem&) = delete;
  SdCardFontSystem& operator=(const SdCardFontSystem&) = delete;
  /// Discover SD card fonts and load user's saved selection. Call once during setup.
  void begin(GfxRenderer& renderer);

  /// Ensure the correct SD font family is loaded for the current settings.
  /// Call before entering the reader or after settings change.
  /// Also re-discovers if the registry has been marked dirty (e.g. by web upload).
  void ensureLoaded(GfxRenderer& renderer);
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  void ensureDictionaryFontLoaded(GfxRenderer& renderer);
  void releaseDictionaryFont(GfxRenderer& renderer);
#endif

  /// Lazily load the separately selected interface font. Boot, recovery,
  /// sleep, and update activities deliberately do not call this method.
  void ensureUiLoaded(GfxRenderer& renderer);

  /// Advance one bounded interface-font load step. Returns true only when a
  /// load attempt finished and the caller should repaint.
  bool progressUiLoad(GfxRenderer& renderer);

  /// Resolve an SD card font ID from family name + requested physical point size.
  /// Returns 0 if not found. Used by CrossPointSettings::getReaderFontId().
  int resolveFontId(const char* familyName, uint8_t requestedPointSize) const;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  int resolveDictionaryFontId(const char* familyName, uint8_t requestedPointSize) const;
#endif

  /// Access the registry (e.g. for settings UI to enumerate available fonts).
  const SdCardFontRegistry& registry() const { return registry_; }

  /// Non-const access to the registry (for FontInstaller).
  SdCardFontRegistry& registry() { return registry_; }

  /// Mark the registry as needing re-discovery.
  /// Thread-safe: can be called from the web server task.
  void markRegistryDirty() { registryDirty_.store(true, std::memory_order_release); }

  /// If the registry is dirty, re-scan the SD card now and clear the flag.
  /// Used by the web UI so uploaded/deleted fonts appear in the list
  /// without waiting for the reader activity to run ensureLoaded().
  void refreshIfDirty() {
    if (registryDirty_.exchange(false, std::memory_order_acquire)) {
      registry_.discover();
      uiReloadRequested_.store(true, std::memory_order_release);
    }
  }

  /// Drop only disposable state belonging to size-matched UI fallback fonts.
  /// The selected reader-size font remains loaded and its current page cache
  /// is left warm. Coverage, metadata, and advance state are never dropped.
  void releaseUiFallbackCaches();

  /// Release rebuildable reader layout/glyph state while keeping the selected
  /// font objects and coverage registered for the next UI/Reader session.
  void releaseReaderCaches();

  /// Fully unload the separately selected interface-font assets at hard
  /// Reader/Web/Sleep boundaries. The saved setting and registry stay intact;
  /// the ActivityManager reloads the family lazily after returning to a light
  /// screen.
  void releaseInterfaceFontCaches();
  bool interfaceFontResident() const { return !uiManager_.currentFamilyName().empty(); }

  /// Release only glyph/layout caches for pressure reclaim paths that should
  /// retain the selected interface font's intervals and renderer registration.
  void releaseInterfaceFontGlyphCaches();

  /// Drop the selected Reader-size font's coverage owner after Reader exit;
  /// separately loaded UI fallback sizes remain available to RecentBooks.
  void releaseReaderFontOwner(GfxRenderer& renderer);

  /// Permit one later retry of memoized font arena failures after a genuine
  /// section/heavy-render lifecycle event, without clearing warm page caches.
  void signalReaderFontLifecycleBoundary();

#if NOOIR_SD_FONT_DIAGNOSTICS
  /// Emit one bounded SDMEM checkpoint for the diagnostic firmware. Repeated
  /// render-task calls are coalesced for lifecycle stages.
  void diagnosticCheckpoint(const char* stage);
#endif

 private:
  // Load the active SD family at the built-in UI point sizes and register each
  // as a size-matched CJK fallback for the corresponding UI font, so CJK book
  // titles/list rows render at the same size as the surrounding Latin UI text.
  // No-op when no SD family is loaded. Safe to call repeatedly (sizes already
  // loaded are reused).
  void setupUiFallbacks(GfxRenderer& renderer);

  SdCardFontRegistry registry_;
  GfxRenderer* renderer_ = nullptr;  // global renderer outlives this font-system facade
  SdCardFontManager manager_;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  SdCardFontManager embeddedFallbackManager_{0x4c5844u};
  SdCardFontManager dictionaryManager_{0x444943u};
  bool ensureEmbeddedReaderFallback(GfxRenderer& renderer, uint8_t pointSize);
#endif
  SdCardFontManager uiManager_{0x554946u};  // distinct IDs from the reader manager
  std::atomic<bool> registryDirty_{false};
  std::atomic<bool> readerSelectionRetry_{false};
  std::atomic<bool> uiReloadRequested_{false};
  // Keep a saved Reader family choice when its pack is absent or invalid.
  // The built-in renderer remains the fallback; a registry refresh or a new
  // Reader lifecycle boundary permits a later retry without losing the user's
  // selection.
  std::string unavailableReaderFamily_;
  std::string uiAttemptedFamily_;
  std::string uiLoadingFamily_;
  bool uiDeferredFallbackLogged_ = false;
  uint8_t uiLoadingStep_ = 0;
  bool uiLoadInProgress_ = false;

#if NOOIR_SD_FONT_DIAGNOSTICS
  bool diagnosticHomeRendered_ = false;
  bool diagnosticLibraryRendered_ = false;
  bool diagnosticReaderFirstRender_ = false;
  bool diagnosticReaderSession_ = false;
  bool diagnosticHomeReturn_ = false;
#endif
};

// Global SD card font system instance (defined in main.cpp).
extern SdCardFontSystem sdFontSystem;

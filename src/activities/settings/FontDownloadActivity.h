#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "FontCatalogSizeSelection.h"
#include "FontInstaller.h"
#include "SdCardFont.h"
#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

namespace VerifiedResourceInstall {
struct Context;
}

#ifndef NOOIR_KOSYNC_FONT_DIAGNOSTICS
#define NOOIR_KOSYNC_FONT_DIAGNOSTICS 0
#endif

// JSON schema version of the fonts.json manifest. The canonical version for
// the build tooling lives in lib/EpdFont/scripts/cpfont_version.py. This
// firmware-side copy must be bumped manually when the firmware is updated to
// support a new manifest schema.
#define FONTS_MANIFEST_VERSION 1

#ifndef FONT_MANIFEST_URL
// Manifest + .cpfont assets are published by .github/workflows/release-fonts.yml
// to the crosspoint-fonts repo under the "sd-fonts-m<META>-b<BIN>" tag. The tag
// pattern must stay in sync with the workflow; it derives its version numbers
// from lib/EpdFont/scripts/cpfont_version.py.
#define FONT_MANIFEST_URL_STRINGIFY_INNER(x) #x
#define FONT_MANIFEST_URL_STRINGIFY(x) FONT_MANIFEST_URL_STRINGIFY_INNER(x)
#define FONT_MANIFEST_URL                                                                                           \
  "https://github.com/crosspoint-reader/crosspoint-fonts/releases/download/sd-fonts-m" FONT_MANIFEST_URL_STRINGIFY( \
      FONTS_MANIFEST_VERSION) "-b" FONT_MANIFEST_URL_STRINGIFY(CPFONT_VERSION) "/fonts.json"
#endif

class FontDownloadActivity : public Activity {
 public:
  explicit FontDownloadActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                VerifiedResourceInstall::Context* installContext = nullptr);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override {
    return state_ == LOADING_MANIFEST || state_ == DOWNLOADING ||
           // The download is synchronous and blocks the main loop until it
           // completes, so activityManager.preventAutoSleep() is never polled
           // during downloading.
           state_ == COMPLETE || state_ == ERROR;
  }
  bool skipLoopDelay() override { return true; }
  bool bluetoothResourceSensitive() const override { return true; }

 private:
  enum State {
    WIFI_SELECTION,
    LOADING_MANIFEST,
    FAMILY_LIST,
    DOWNLOADING,
    COMPLETE,
    ERROR,
    SIZE_SELECT,
  };

  struct ManifestFile {
    std::string name;
    std::string sha256;
    std::string assetFormat;
    size_t size = 0;
    uint32_t crc32 = 0;
    uint8_t pointSize = 0;
  };

  struct ManifestFamily {
    std::string name;
    std::string description;
    std::string catalogFamilyId;
    std::vector<ManifestFile> files;
    std::vector<uint8_t> availablePointSizes;
    size_t totalSize = 0;
    bool native = false;
    bool installed = false;
    bool hasUpdate = false;
  };

  State state_ = WIFI_SELECTION;
  FontInstaller fontInstaller_;
  VerifiedResourceInstall::Context* installContext_ = nullptr;
  uint8_t selectedVerifiedPointSizes_[16]{};
  unsigned long lastProgressRenderMs_ = 0;
  ButtonNavigator buttonNavigator_;

  // Manifest data
  std::string baseUrl_;
  std::vector<ManifestFamily> families_;
  int selectedIndex_ = 0;
  int selectedFamilyForSize_ = -1;

  // Download progress
  size_t currentFileIndex_ = 0;
  size_t currentFileTotal_ = 0;
  size_t fileProgress_ = 0;
  size_t fileTotal_ = 0;
  int downloadingFamilyIndex_ = 0;
  uint8_t downloadingPointSize_ = 0;
  std::string errorMessage_;
  bool cancelRequested_ = false;

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  uint32_t diagnosticMinFree_ = 0xFFFFFFFFu;
  uint32_t diagnosticMinMaxAlloc_ = 0xFFFFFFFFu;

  void diagnosticReset();
  void diagnosticRecord(const char* stage, size_t requestedBytes = 0, int result = 0,
                        size_t itemCount = 0);
#endif

  void onWifiSelectionComplete(bool success);
  bool loadVerifiedFontCatalog();
  static void verifiedDownloadProgress(void* context, uint32_t receivedBytes, uint32_t totalBytes);
  bool fetchAndParseManifest();
  void downloadFamily(ManifestFamily& family, uint8_t pointSize = 0);
  void downloadAll();
  void updateAll();
  static bool computeFileCrc32(const char* path, uint32_t& outCrc);
  static bool computeFileSha256(const char* path, char outputHex[65]);
  void refreshFamilyStatus(ManifestFamily& family);
  bool showDownloadAllRow() const;
  bool showUpdateAllRow() const;
  int specialRowCount() const;
  bool isDownloadAllRow(int index) const;
  bool isUpdateAllRow(int index) const;
  bool isSelectedFamilyDeletable() const;
  void promptDeleteSelectedFamily();
  void onDeleteConfirmationResult(const ActivityResult& result);
  int familyIndexFromList(int listIndex) const { return listIndex - specialRowCount(); }
  int listItemCount() const;
  size_t totalDownloadSize() const;
  size_t totalUpdateSize() const;
  static std::string formatSize(size_t bytes);
};

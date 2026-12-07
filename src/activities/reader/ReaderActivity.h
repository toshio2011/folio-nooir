#pragma once
#include <memory>
#include <optional>

#include "activities/Activity.h"
#include "activities/ActivityResult.h"
#include "activities/home/FileBrowserActivity.h"
#include "util/EpubPublisherFontDeviceAdapter.h"

class Epub;
class Xtc;
class Txt;
class Cbz;

class ReaderActivity final : public Activity {
  std::string initialBookPath;
  std::optional<ProgressChangeResult> initialBookmark;
  epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter{};
  std::string currentBookPath;  // Track current book path for navigation
  // Non-static (unlike the other loaders): draws the first-open indexing popup, which needs the renderer.
  std::unique_ptr<Epub> loadEpub(const std::string& path);
  std::unique_ptr<Xtc> loadXtc(const std::string& path);
  static std::unique_ptr<Txt> loadTxt(const std::string& path);
  std::unique_ptr<Cbz> loadCbz(const std::string& path);
  static bool isXtcFile(const std::string& path);
  static bool isTxtFile(const std::string& path);
  static bool isCbzFile(const std::string& path);
  static bool isBmpFile(const std::string& path);

  void goToLibrary(const std::string& fromBookPath = "");
  void onGoToEpubReader(std::unique_ptr<Epub> epub);
  void onGoToXtcReader(std::unique_ptr<Xtc> xtc);
  void onGoToTxtReader(std::unique_ptr<Txt> txt);
  void onGoToCbzReader(std::unique_ptr<Cbz> cbz);
  void onGoToBmpViewer(const std::string& path);

  void onGoBack();

 public:
  explicit ReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string initialBookPath,
                          epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter = {})
      : Activity("Reader", renderer, mappedInput),
        initialBookPath(std::move(initialBookPath)),
        publisherFontDeviceAdapter(publisherFontDeviceAdapter) {}
  ReaderActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string initialBookPath,
                 ProgressChangeResult initialBookmark,
                 epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter = {})
      : Activity("Reader", renderer, mappedInput),
        initialBookPath(std::move(initialBookPath)),
        initialBookmark(std::move(initialBookmark)),
        publisherFontDeviceAdapter(publisherFontDeviceAdapter) {}
  void onEnter() override;
  bool isReaderActivity() const override { return true; }
  // ReaderActivity performs synchronous format/container loading before it
  // hands off to the concrete reader. Keep BLE stopped for that transient
  // allocation-heavy phase as well as for EPUB's first stable render.
  bool bluetoothResourceSensitive() const override { return true; }
};

#pragma once

#include <Epub.h>

#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/EpubPublisherFontChooser.h"
#include "util/EpubPublisherFontDeviceAdapter.h"

class EpubPublisherFontChooserActivity final : public Activity {
 public:
  EpubPublisherFontChooserActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                   std::shared_ptr<Epub> publication,
                                   const epub_publisher_font_catalog::Catalog& catalog,
                                   epub_publisher_font_catalog::Capabilities capabilities,
                                   epub_publisher_font_catalog::FamilyId savedFamilyId,
                                   epub_publisher_font_catalog::ChooserSelectionCallback persistSelection,
                                   void* persistContext,
                                   epub_publisher_font_catalog::DeviceAdapterCallbacks deviceAdapter);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool handleHomeGesture() override;
  bool hasModalOverlay() const override { return optionPopup.isActive(); }

 private:
  void showOptions();
  void selectOption(int optionIndex);
  void complete(bool changed);
  void closeCancelled();

  std::shared_ptr<Epub> publication;
  const epub_publisher_font_catalog::Catalog& catalog;
  epub_publisher_font_catalog::Chooser chooser;
  epub_publisher_font_catalog::ChooserSelectionCallback persistSelection = nullptr;
  void* persistContext = nullptr;
  epub_publisher_font_catalog::DeviceAdapterCallbacks deviceAdapter{};
  OptionPopup optionPopup;
  std::vector<epub_publisher_font_catalog::ChooserOption> options;
  std::vector<std::string> optionLabels;
  bool unavailableSelection = false;
  bool persistenceFailed = false;
  bool resultSent = false;
};

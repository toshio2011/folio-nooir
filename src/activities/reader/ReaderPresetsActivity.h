#pragma once

#include <string>
#include <vector>

#include "ReaderPersonalizationStore.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"

class ReaderPresetsActivity final : public Activity {
 public:
  ReaderPresetsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("ReaderPresets", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void reload();
  void showActions();
  void applySelected();
  void editSelected();
  void saveAs(const std::string& initialName = {});
  void duplicateSelected();
  void renameSelected();
  void deleteSelected();
  void saveToSelected();
  void resetBook();

  std::vector<std::string> presets;
  std::string statusMessage;
  int selectedIndex = 0;
  bool readerSettingsChanged = false;
  ButtonNavigator buttonNavigator;
  OptionPopup actionsPopup;
};

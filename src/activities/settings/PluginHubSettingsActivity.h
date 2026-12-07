#pragma once

#include <memory>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"
#include "util/PluginHubLocalCatalogProvider.h"

class PluginHubSettingsActivity final : public Activity {
 public:
  PluginHubSettingsActivity(GfxRenderer& renderer, MappedInputManager& input);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  int rowCount() const;
  void showSelectedDetails();

  std::unique_ptr<PluginHubOffline::LocalCatalogProvider> provider_;
  OptionPopup detailsPopup_;
  ButtonNavigator buttonNavigator_;
  int selected_ = 0;
};

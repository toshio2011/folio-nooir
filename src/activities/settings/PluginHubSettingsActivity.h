#pragma once

#include <memory>

#include "PluginHubLocalScanner.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"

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
  bool recoverPendingTransactions();

  // Parser and fixed-capacity catalog stay in activity-owned storage.
  std::unique_ptr<PluginHubOffline::Catalog> catalog_;
  std::unique_ptr<PluginHubOffline::ManifestReader> manifestReader_;
  PluginHubOffline::LocalScanReport scanReport_{};
  OptionPopup detailsPopup_;
  ButtonNavigator buttonNavigator_;
  int selected_ = 0;
  bool recoveryRequired_ = false;
};

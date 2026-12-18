#pragma once

#include <memory>

#include "PluginHubLocalScanner.h"
#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"

class PluginHubSession;

class PluginHubSettingsActivity final : public Activity {
 public:
  PluginHubSettingsActivity(GfxRenderer& renderer, MappedInputManager& input);
  ~PluginHubSettingsActivity() override;
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  int rowCount() const;
  void showSelectedDetails();
  bool recoverPendingTransactions();
  void refreshCatalog();
  void refreshOnlineRows();
  std::unique_ptr<PluginHubSession> plugins_;
  std::vector<std::string> onlineRows_;
  StrId status_ = StrId::STR_PLUGIN_HUB_NOTICE;
  bool inventoryLoaded_ = false;
  bool showStatus_ = false;

  // Parser and fixed-capacity catalog stay in activity-owned storage.
  std::unique_ptr<PluginHubOffline::Catalog> catalog_;
  std::unique_ptr<PluginHubOffline::ManifestReader> manifestReader_;
  PluginHubOffline::LocalScanReport scanReport_{};
  OptionPopup detailsPopup_;
  ButtonNavigator buttonNavigator_;
  int selected_ = 0;
  bool recoveryRequired_ = false;
};

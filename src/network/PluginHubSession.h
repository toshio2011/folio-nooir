#pragma once

#include <PluginHubActions.h>

#include <memory>

class PluginHubSession {
  using InventoryLookup = PluginHubOffline::InventoryLookup;
  AssetCatalog::PreferencesSequenceBackend backend_{AssetCatalog::PreferencesSequenceBackend::Scope::Plugins};
  AssetCatalog::SequenceStore sequences_{backend_};
  PluginHubOffline::SignedPluginInventory inventory_;

 public:
  PluginHubSession();
  ~PluginHubSession();
  static bool configured();
  bool ownsDevice(const char* deviceId) const;
  bool loadInventory();
  InventoryLookup discover();
  const PluginHubOffline::AuthenticatedPluginInventoryView* lookup(const char* id);
  PluginHubOffline::LocalInstallResult installOnline(const char* id, const bool* cancel = nullptr);
  PluginHubOffline::PluginHubActions actions;
};

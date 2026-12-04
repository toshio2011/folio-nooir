#pragma once

#include <GfxRenderer.h>
#include <I18n.h>

#include <functional>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UITheme.h"
#include "util/ButtonNavigator.h"

class MappedInputManager;

/** Select an embedded or SD-installed UI language pack. */
class LanguageSelectActivity final : public Activity {
 public:
  explicit LanguageSelectActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("LanguageSelect", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum class PendingAction : uint8_t { None, UseOrUpdate, ConfirmRemove, Remove };
  void handleSelection();
  void showPackActions();
  void removeSelectedPack();
  void onBack() { finish(); }
  ButtonNavigator buttonNavigator;
  I18n::Catalog catalog{};
  I18n::Option selectedPack{};
  OptionPopup popup_;
  PendingAction pendingAction_ = PendingAction::None;
  bool applyRequested_ = false;
  int selectedIndex = 0;
  int totalItems = 0;
  bool restartRequired = false;
};

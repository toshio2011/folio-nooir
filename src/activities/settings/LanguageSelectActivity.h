#pragma once

#include <GfxRenderer.h>
#include <I18n.h>

#include <cstdint>
#include <functional>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "components/UITheme.h"
#include "util/ButtonNavigator.h"

class MappedInputManager;
namespace VerifiedResourceInstall {
struct Context;
}

/** Select an embedded or SD-installed UI language pack. */
class LanguageSelectActivity final : public Activity {
 public:
  explicit LanguageSelectActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                  VerifiedResourceInstall::Context* installContext = nullptr)
      : Activity("LanguageSelect", renderer, mappedInput), installContext_(installContext) {}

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
  bool selectPreparedLanguage(const char* code, uint64_t generation);
  ButtonNavigator buttonNavigator;
  I18n::Catalog catalog{};
  I18n::Option selectedPack{};
  OptionPopup popup_;
  PendingAction pendingAction_ = PendingAction::None;
  bool applyRequested_ = false;
  int selectedIndex = 0;
  int totalItems = 0;
  int localItemCount = 0;
  bool restartRequired = false;
  VerifiedResourceInstall::Context* installContext_ = nullptr;
  bool onlineInstalling_ = false;
  bool onlineCancel_ = false;
  uint32_t onlineReceived_ = 0;
  uint32_t onlineTotal_ = 0;
  unsigned long onlineLastProgressRenderMs_ = 0;
  static void onlineProgress(void* context, uint32_t receivedBytes, uint32_t totalBytes);
};

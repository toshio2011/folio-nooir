#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"

namespace VerifiedResourceInstall {
struct Context;
}

class HyphenationPackManagerActivity final : public Activity {
 public:
  HyphenationPackManagerActivity(GfxRenderer& renderer, MappedInputManager& input,
                                 VerifiedResourceInstall::Context* installContext = nullptr);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr size_t MAX_ROWS = 48;
  static constexpr size_t MAX_LOCAL_PACKS = 16;
  struct Row {
    char code[3] = {};
    char label[96] = {};
    bool builtIn = false;
    bool installed = false;
    bool hasSource = false;
    bool onlineAvailable = false;
  };
  struct Catalog {
    Row rows[MAX_ROWS] = {};
    size_t count = 0;
  };
  enum class Pending : uint8_t { None, Select, Install, InstallOnline, Remove, List };
  void rebuildCatalog();
  void selectRow();
  void apply(bool remove, bool online = false);
  void showMissingPack();
  void showError();
  const Row* selectedRow() const;

  std::unique_ptr<Catalog> catalog_;
  OptionPopup popup_;
  ButtonNavigator buttonNavigator_;
  int selected_ = 0;
  Pending pending_ = Pending::None;
  VerifiedResourceInstall::Context* installContext_ = nullptr;
  bool onlineInstalling_ = false;
  bool onlineCancel_ = false;
  uint32_t onlineReceived_ = 0;
  uint32_t onlineTotal_ = 0;
  unsigned long onlineLastProgressRenderMs_ = 0;
  static void onlineProgress(void* context, uint32_t receivedBytes, uint32_t totalBytes);
};


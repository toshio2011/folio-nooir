#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"

class HyphenationPackManagerActivity final : public Activity {
 public:
  HyphenationPackManagerActivity(GfxRenderer& renderer, MappedInputManager& input);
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
  };
  struct Catalog {
    Row rows[MAX_ROWS] = {};
    size_t count = 0;
  };
  enum class Pending : uint8_t { None, Select, Install, Remove, List };
  void rebuildCatalog();
  void selectRow();
  void apply(bool remove);
  void showMissingPack();
  void showError();
  const Row* selectedRow() const;

  std::unique_ptr<Catalog> catalog_;
  OptionPopup popup_;
  ButtonNavigator buttonNavigator_;
  int selected_ = 0;
  Pending pending_ = Pending::None;
};

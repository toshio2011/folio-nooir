#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "AssetCatalog.h"
#include "activities/Activity.h"
#include "util/ButtonNavigator.h"
#include "util/Dictionary.h"
#include "util/DictionaryRegistry.h"

// Explicit, one-dictionary-at-a-time StarDict sidecar preparation. Indexing is
// deliberately kept out of the reader's fallback path so a missing word can
// never trigger several long SD-card scans.
namespace VerifiedResourceInstall {
struct Context;
}

class DictionaryIndexActivity final : public Activity {
 public:
  explicit DictionaryIndexActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                   VerifiedResourceInstall::Context* installContext = nullptr)
      : Activity("DictionaryIndexes", renderer, mappedInput), installContext_(installContext) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  bool skipLoopDelay() override { return true; }
  void render(RenderLock&&) override;

 private:
  enum class State : uint8_t { List, Indexing, Installing, Complete, Cancelled, Failed };

  void refreshEntries();
  void beginIndex();
  void beginImport();
  void beginOnlineInstall();
  void finishFromResult();
  static void indexYield(void* ctx);
  static bool indexProgress(void* ctx, uint32_t processedBytes, uint32_t totalBytes);
  static bool importProgress(void* ctx, uint64_t processedBytes, uint64_t totalBytes);
  static void onlineProgress(void* ctx, uint32_t processedBytes, uint32_t totalBytes);

  struct ImportArchive {
    std::string path;
    std::string id;
  };

  std::vector<DictionaryEntry> entries;
  std::vector<ImportArchive> importArchives;
  std::vector<bool> indexed;
  std::vector<bool> resumable;
  std::vector<const AssetCatalog::Entry*> onlineEntries;
  VerifiedResourceInstall::Context* installContext_ = nullptr;
  bool onlineCancel = false;
  bool onlineSessionConsumed = false;
  ButtonNavigator buttonNavigator;
  int selectedIndex = 0;
  State state = State::List;
  std::string statusName;
  uint8_t progressPercent = 0;
  unsigned long lastProgressRenderMs = 0;
  bool resuming = false;
  bool suppressBackRelease = false;
};

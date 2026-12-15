#pragma once
#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <cstdint>
#include <string>

class CrossPointState : public PersistableStore<CrossPointState> {
  CrossPointState() = default;

  friend class PersistableStore<CrossPointState>;

 public:
  static constexpr uint8_t SLEEP_RECENT_COUNT = 16;

  std::string openEpubPath;
  // User-selected sleep artwork. The source path is kept separate from the
  // optional rendered BMP cache so transparent PNGs can still be used for
  // overlays without decoding them during normal custom sleep.
  std::string favoriteSleepImagePath;
  std::string favoriteSleepImageBmpPath;
  // True after the user explicitly clears the legacy /sleep.bmp favorite.
  // Keeping the file allows older installations to migrate without deleting
  // user data while still making Clear Favorite return to random mode.
  bool legacySleepImageDisabled = false;
  uint16_t recentSleepImages[SLEEP_RECENT_COUNT] = {};  // circular buffer of recent wallpaper indices
  uint8_t recentSleepPos = 0;                           // next write slot
  uint8_t recentSleepFill = 0;                          // valid entries (0..SLEEP_RECENT_COUNT)
  uint8_t readerActivityLoadCount = 0;
  bool lastSleepFromReader = false;
  // One-shot persisted wake intent. This remains pending while wake resumes
  // directly into Reader and is consumed when Home is next opened.
  bool selectFirstHomeBookAfterWake = false;
  bool showBootScreen = true;
  // Last release-notes version acknowledged by the user. Stored separately
  // from preferences so a software upgrade never changes reader settings.
  uint16_t whatsNewVersion = 0;
  // Compact Random Sleep cycle state. This is written with the existing
  // state snapshot at sleep; preview keeps a separate stack-local copy.
  uint16_t randomSleepShuffleRemainingMask = 0;
  uint16_t randomSleepShufflePoolMask = 0;
  uint32_t randomSleepSequenceState = 0;
  // Resolved sleep mode for this in-memory transition only. Deliberately
  // omitted from toJson/fromJson so Random is rerolled at the next sleep.
  uint8_t activeSleepScreenMode = 0;

  static const char* getFilePath() { return "/.crosspoint/state.json"; }
  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  // Returns true if idx was shown within the last checkCount picks.
  // Walks backwards from the most recently written slot.
  bool isRecentSleep(uint16_t idx, uint8_t checkCount) const;

  void pushRecentSleep(uint16_t idx);
};

// Helper macro to access state
#define APP_STATE CrossPointState::getInstance()

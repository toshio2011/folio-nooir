#include <Arduino.h>
#include <BoardConfig.h>
#include <Epub.h>
#include <FontCacheManager.h>
#include "util/FreeInkFontMemory.h"
#include <FontDecompressor.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalDisplay.h>
#include <HalGPIO.h>
#include <HalPowerManager.h>
#if (NOOIR_S3_SDK_COMPAT || NOOIR_SIM_FRONTLIGHT) && FREEINK_CAP_FRONTLIGHT
#include <HalFrontlight.h>
#endif
#include <HalStorage.h>
#include <HalSystem.h>
#include <HalTiltSensor.h>
#include "util/PiccoFunctionSwitchPolicy.h"
#include <I18n.h>
#include <Logging.h>
#include <SdFat.h>
#include <SPI.h>
#include <WiFi.h>
#include <esp_system.h>
#include <builtinFonts/all.h>

#include <cstring>

#include "BleInput.h"
#include "ClockWeatherSyncService.h"
#include "CrossPointSettings.h"
#include "HyphenationPackStore.h"
#include "CrossPointState.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "platform/UsbSerialJtagHandoff.h"
#include "NooirDeviceIdentity.h"
#include "NooirFirmwareIdentity.h"
#include "OpdsServerStore.h"
#include "RecentBooksStore.h"
#include "BookStateStore.h"
#include "BookMetadataOverridesStore.h"
#include "ReadingStatsStore.h"
#include "WeatherStore.h"
#include "ToDoStore.h"
#include "SdCardFontSystem.h"
#include "activities/Activity.h"
#include "activities/ActivityManager.h"
#include "activities/RenderLock.h"
#include "activities/settings/SdFirmwareUpdateActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "images/LoadingIcon.h"
#include "util/ButtonNavigator.h"
#include "util/BleMemoryPolicy.h"
#include "util/EpubDiagnostics.h"
#include "util/HeapLifetimeDiagnostics.h"
#include "util/ScreenshotUtil.h"
#include "util/SleepScreenMode.h"
#include "activities/reader/ReaderUtils.h"
#include "util/MemoryPressureReclaimer.h"
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include "util/S3PublisherFontStaging.h"
#endif
#if FREEINK_DEVICE_PICCO
#include "util/SlideSwitchToggle.h"
#endif

GfxRenderer renderer(display);
MappedInputManager mappedInputManager(gpio, renderer);
ActivityManager activityManager(renderer, mappedInputManager);
FontDecompressor fontDecompressor;
SdCardFontSystem sdFontSystem;
FontCacheManager fontCacheManager(renderer.getFontMap(), renderer.getSdCardFonts(), &renderer);
static unsigned long allowSleepAt = 0;
#if FREEINK_DEVICE_PICCO
static SlideSwitchToggle piccoSlideSwitch;

static void handlePiccoFunctionSwitch() {
  if (!gpio.hasToggleSwitch() || !piccoSlideSwitch.update(gpio.isToggleSwitchOn())) return;

  switch (static_cast<CrossPointSettings::SLIDE_SWITCH_ACTION>(SETTINGS.slideSwitchAction)) {
    case CrossPointSettings::SLIDE_SWITCH_OFF:
      return;
    case CrossPointSettings::SLIDE_SWITCH_FRONTLIGHT:
#if FREEINK_CAP_FRONTLIGHT
      if (!Frontlight.present()) return;
      SETTINGS.frontlightOn = !SETTINGS.frontlightOn;
      Frontlight.setOn(SETTINGS.frontlightOn != 0);
#else
      return;
#endif
      break;
    case CrossPointSettings::SLIDE_SWITCH_DARK_MODE:
      SETTINGS.readerDarkMode = SETTINGS.readerDarkMode ? 0 : 1;
      break;
    case CrossPointSettings::SLIDE_SWITCH_TOUCH_CONTROLS:
      SETTINGS.touchReaderControls = PiccoFunctionSwitchPolicy::toggleTouchControls(
          SETTINGS.touchReaderControls, CrossPointSettings::TOUCH_READER_ON,
          CrossPointSettings::TOUCH_READER_OFF);
      break;
    case CrossPointSettings::SLIDE_SWITCH_TILT_PAGE_TURN:
      if (!halTiltSensor.isAvailable()) return;
      SETTINGS.tiltPageTurn = SETTINGS.tiltPageTurn == CrossPointSettings::TILT_OFF
                                  ? CrossPointSettings::TILT_NORMAL
                                  : CrossPointSettings::TILT_OFF;
      halTiltSensor.clearPendingEvents();
      break;
    default:
      LOG_ERR("SWITCH", "Unknown Picco function-switch action");
      return;
  }
  SETTINGS.saveToFile();
  activityManager.requestUpdate();
}
#endif

// Fonts
EpdFont notoserif14RegularFont(&notoserif_14_regular);
EpdFont notoserif14BoldFont(&notoserif_14_bold);
EpdFont notoserif14ItalicFont(&notoserif_14_italic);
EpdFont notoserif14BoldItalicFont(&notoserif_14_bolditalic);
EpdFontFamily notoserif14FontFamily(&notoserif14RegularFont, &notoserif14BoldFont, &notoserif14ItalicFont,
                                    &notoserif14BoldItalicFont);
EpdFont arabic14RegularFont(&arabic_14_regular);
EpdFont arabic14BoldFont(&arabic_14_bold);
EpdFontFamily arabic14FontFamily(&arabic14RegularFont, &arabic14BoldFont);
#ifndef OMIT_FONTS
EpdFont notoserif12RegularFont(&notoserif_12_regular);
EpdFont notoserif12BoldFont(&notoserif_12_bold);
EpdFont notoserif12ItalicFont(&notoserif_12_italic);
EpdFont notoserif12BoldItalicFont(&notoserif_12_bolditalic);
EpdFontFamily notoserif12FontFamily(&notoserif12RegularFont, &notoserif12BoldFont, &notoserif12ItalicFont,
                                    &notoserif12BoldItalicFont);
EpdFont notoserif16RegularFont(&notoserif_16_regular);
EpdFont notoserif16BoldFont(&notoserif_16_bold);
EpdFont notoserif16ItalicFont(&notoserif_16_italic);
EpdFont notoserif16BoldItalicFont(&notoserif_16_bolditalic);
EpdFontFamily notoserif16FontFamily(&notoserif16RegularFont, &notoserif16BoldFont, &notoserif16ItalicFont,
                                    &notoserif16BoldItalicFont);
EpdFont notoserif18RegularFont(&notoserif_18_regular);
EpdFont notoserif18BoldFont(&notoserif_18_bold);
EpdFont notoserif18ItalicFont(&notoserif_18_italic);
EpdFont notoserif18BoldItalicFont(&notoserif_18_bolditalic);
EpdFontFamily notoserif18FontFamily(&notoserif18RegularFont, &notoserif18BoldFont, &notoserif18ItalicFont,
                                    &notoserif18BoldItalicFont);

EpdFont arabic12RegularFont(&arabic_12_regular);
EpdFont arabic12BoldFont(&arabic_12_bold);
EpdFontFamily arabic12FontFamily(&arabic12RegularFont, &arabic12BoldFont);
EpdFont arabic16RegularFont(&arabic_16_regular);
EpdFont arabic16BoldFont(&arabic_16_bold);
EpdFontFamily arabic16FontFamily(&arabic16RegularFont, &arabic16BoldFont);
EpdFont arabic18RegularFont(&arabic_18_regular);
EpdFont arabic18BoldFont(&arabic_18_bold);
EpdFontFamily arabic18FontFamily(&arabic18RegularFont, &arabic18BoldFont);

#endif  // OMIT_FONTS

EpdFont smallFont(&notosans_8_regular);
EpdFontFamily smallFontFamily(&smallFont);

EpdFont ui10RegularFont(&ubuntu_10_regular);
EpdFont ui10BoldFont(&ubuntu_10_bold);
EpdFontFamily ui10FontFamily(&ui10RegularFont, &ui10BoldFont);

EpdFont ui12RegularFont(&ubuntu_12_regular);
EpdFont ui12BoldFont(&ubuntu_12_bold);
EpdFontFamily ui12FontFamily(&ui12RegularFont, &ui12BoldFont);

// measurement of power button press duration calibration value
unsigned long t1 = 0;
unsigned long t2 = 0;

// Definitions for SilentRestart.h. RTC_NOINIT survives ESP.restart() but not power loss.
RTC_NOINIT_ATTR uint32_t silentRebootMagic;
RTC_NOINIT_ATTR uint32_t silentRebootTarget;
constexpr uint32_t SILENT_REBOOT_MAGIC = 0xC1EAB007;
constexpr uint32_t SILENT_REBOOT_TARGET_HOME = 0;
constexpr uint32_t SILENT_REBOOT_TARGET_READER = 1;

// How the device is coming back to life, resolved once at boot. Both resume
// flows suppress the splash and leave the panel holding its pre-boot frame; a
// plain boot shows the splash. See setup() for the resolution.
enum class BootResume : uint8_t {
  Splash,       // cold boot, flash, panic, or plain reboot
  Silent,       // heap-defrag ESP.restart() (RTC flag; lost on power loss)
  QuickResume,  // wake from a quick-resume deep sleep (SD flag; survives power loss)
};

// Latched true once enterDeepSleep() commits to sleeping, before it tears down
// the current activity. WiFi activities call silentRestart() in onExit() to
// clear heap fragmentation on the way out, but deep sleep is a full chip reset
// on wake and already clears the heap, so rebooting here would just power the
// device back up against the user's sleep gesture. Never cleared:
// startDeepSleep() does not return, so a set latch only ends at the wakeup reset.
static bool deepSleepInProgress = false;
static bool sleepBleTeardownPending = false;
static bool sleepPendingFromTimeout = false;
static bool sleepRequestLogged = false;

void silentRestart() {
  if (deepSleepInProgress) return;  // sleeping supersedes the heap-defrag reboot
  silentRebootTarget = SILENT_REBOOT_TARGET_HOME;
  silentRebootMagic = SILENT_REBOOT_MAGIC;
  LOG_DBG("MAIN", "Silent restart (target=home)");
  // E-ink retains the previous frame until Home's first paint lands (~2-3s).
  // Without an overlay, users don't see the reboot and fire input through to
  // Home. Select on the default selectorIndex=0 then opens the most-recent
  // book, looking like a trampoline back to the reader they just exited.
  GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  delay(50);
  ESP.restart();
}

void restartToHomeAfterStorageHandoff() {
  if (deepSleepInProgress) return;
  silentRebootTarget = SILENT_REBOOT_TARGET_HOME;
  silentRebootMagic = SILENT_REBOOT_MAGIC;
  LOG_DBG("MAIN", "Restart after exclusive SD storage handoff (target=home)");
  GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  delay(50);
#if defined(NOOIR_S3_SDK_COMPAT) && NOOIR_S3_SDK_COMPAT && defined(FREEINK_CAP_USB_MSC) && FREEINK_CAP_USB_MSC
  handoffUsbOtgToSerialJtag();
#endif
  ESP.restart();
}
void silentRestartToReader() {
  if (deepSleepInProgress) return;  // sleeping supersedes the heap-defrag reboot
  silentRebootTarget = SILENT_REBOOT_TARGET_READER;
  silentRebootMagic = SILENT_REBOOT_MAGIC;
  LOG_DBG("MAIN", "Silent restart (target=reader)");
  GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  delay(50);
  ESP.restart();
}

void waitForPowerRelease() {
  gpio.update();
  while (gpio.isPressed(HalGPIO::BTN_POWER)) {
    delay(50);
    gpio.update();
  }
}

constexpr char SLEEP_FRAME_FILE[] = "/.crosspoint/sleep_frame.bin";

static void saveSleepFrameBuffer() {
  HalFile file;
  if (!Storage.openFileForWrite("SLP", SLEEP_FRAME_FILE, file)) return;
  file.write(renderer.getFrameBuffer(), renderer.getBufferSize());
  file.close();
}

static bool loadSleepFrameBuffer() {
  HalFile file;
  if (!Storage.openFileForRead("SLP", SLEEP_FRAME_FILE, file)) return false;
  const size_t bufferSize = display.getBufferSize();
  const size_t bytesRead = file.read(display.getFrameBuffer(), bufferSize);
  file.close();
  if (bytesRead != bufferSize) {
    Storage.remove(SLEEP_FRAME_FILE);
    return false;
  }
  Storage.remove(SLEEP_FRAME_FILE);
  return true;
}

// Enter deep sleep mode
void enterDeepSleep(bool fromTimeout = false) {
  bool asynchronousBleStopWaited = false;
#if FREEINK_CAP_BLE_HID_HOST
  if (BleHid.isRunning()) {
    if (!sleepBleTeardownPending) {
      // Sleep is a two-step main-loop transition: request asynchronous teardown,
      // then continue only after pollLifecycle acknowledges full deinit.
      sleepBleTeardownPending = true;
      sleepPendingFromTimeout = fromTimeout;
      deepSleepInProgress = true;
      if (!sleepRequestLogged) {
        EpubDiagnostics::startPhase();
        EpubDiagnostics::phaseRecord("sleep_request", fromTimeout ? 2 : 1);
        LOG_INF("SLEEP", "sleep_requested timeout=%d free=%u largest=%u", fromTimeout ? 1 : 0,
                static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
        sleepRequestLogged = true;
      }
      bleinput::clearReaderBleReturnPending();
      bleinput::clearReAdmissionPending();
      bleinput::stop();
      LOG_INF("SLEEP", "ble_stop_requested running=%u pending=%u free=%u largest=%u",
              BleHid.isRunning() ? 1U : 0U, bleinput::stopPending() ? 1U : 0U,
              static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
    }
    return;
  }
#endif
  if (sleepBleTeardownPending) {
    asynchronousBleStopWaited = true;
    fromTimeout = sleepPendingFromTimeout;
    sleepBleTeardownPending = false;
  }
  // Latch before selecting/persisting the final mode so no lifecycle service
  // can admit new BLE work while sleep state is being committed.
  deepSleepInProgress = true;
  if (!sleepRequestLogged) {
    EpubDiagnostics::startPhase();
    EpubDiagnostics::phaseRecord("sleep_request", fromTimeout ? 2 : 1);
    LOG_INF("SLEEP", "sleep_requested timeout=%d free=%u largest=%u", fromTimeout ? 1 : 0,
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
    sleepRequestLogged = true;
  }
  HalPowerManager::Lock powerLock;  // Ensure we are at normal CPU frequency for sleep preparation
  APP_STATE.lastSleepFromReader = activityManager.isReaderActivity();
  APP_STATE.selectFirstHomeBookAfterWake = true;
  if (SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM) {
    RandomSleepPool::SequenceState sequence{APP_STATE.randomSleepShuffleRemainingMask,
                                            APP_STATE.randomSleepShufflePoolMask,
                                            APP_STATE.randomSleepSequenceState};
    const auto order = SETTINGS.randomSleepOrder == CrossPointSettings::RANDOM_SLEEP_ORDER_RANDOM
                           ? RandomSleepPool::Order::Random
                           : RandomSleepPool::Order::Shuffle;
    APP_STATE.activeSleepScreenMode = RandomSleepPool::choose(
        SETTINGS.randomSleepModeMask, order, sequence, static_cast<uint32_t>(esp_random()));
    APP_STATE.randomSleepShuffleRemainingMask = sequence.remainingMask;
    APP_STATE.randomSleepShufflePoolMask = sequence.activePoolMask;
    APP_STATE.randomSleepSequenceState = sequence.randomState;
  } else {
    APP_STATE.activeSleepScreenMode = SETTINGS.sleepScreen;
  }

  const bool isQuickResumeSleep =
      APP_STATE.activeSleepScreenMode == CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME ||
      (fromTimeout &&
       SETTINGS.quickResumeSleepScreen == CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT);
  APP_STATE.showBootScreen = !isQuickResumeSleep;

  APP_STATE.saveToFile();
  EpubDiagnostics::phaseRecord("sleep_state_persisted");

  // The latch above prevents BLE admission/rearm and suppresses the network
  // activities' silent restart while their normal onExit() teardown runs.
  // BLE is stopped here; Web/DNS/mDNS/socket teardown and Wi-Fi shutdown occur
  // in the outgoing network activity before SleepActivity renders.
  LOG_INF("SLEEP", "sleep_quiesce_begin free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  if (SETTINGS.bluetoothEnabled || BleHid.isRunning()) {
    bleinput::clearReaderBleReturnPending();
    bleinput::clearReAdmissionPending();
    LOG_INF("SLEEP", "ble_quiesced runtime=%s pending=%u async_waited=%u free=%u largest=%u",
            BleHid.isRunning() ? "running" : "stopped", bleinput::stopPending() ? 1U : 0U,
            asynchronousBleStopWaited ? 1U : 0U,
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  }

  activityManager.goToSleep(fromTimeout);
  int bleRunningAfterRender = 0;
  int bleConnectedAfterRender = 0;
  int bleConnectingAfterRender = 0;
#if FREEINK_CAP_BLE_HID_HOST
  bleRunningAfterRender = BleHid.isRunning() ? 1 : 0;
  bleConnectedAfterRender = BleHid.isConnected() ? 1 : 0;
  bleConnectingAfterRender = BleHid.isConnecting() ? 1 : 0;
#endif
  LOG_INF("SLEEP", "sleep_final_cleanup_done ble=%d ble_connected=%d ble_connecting=%d wifi_on=%d wifi_mode=%d "
                    "outgoing_activity_exit=complete ui_font_assets_resident=%d sleep_boundary_reclaim=complete "
                    "render_temporaries_released=1 free=%u largest=%u",
          bleRunningAfterRender, bleConnectedAfterRender, bleConnectingAfterRender,
          WiFi.getMode() != WIFI_MODE_NULL ? 1 : 0, static_cast<int>(WiFi.getMode()),
          sdFontSystem.interfaceFontResident() ? 1 : 0,
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  LOG_INF("SLEEP", "sleep_screen_ready free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  EpubDiagnostics::phaseRecord("sleep_screen_ready");

  if (isQuickResumeSleep) {
    saveSleepFrameBuffer();
    EpubDiagnostics::phaseRecord("sleep_quick_frame_saved");
  }

  halTiltSensor.deepSleep();
  EpubDiagnostics::phaseRecord("sleep_peripherals_cleaned");
  display.deepSleep();
  EpubDiagnostics::phaseRecord("sleep_display_suspended");
#if defined(NOOIR_S3_SDK_COMPAT) && NOOIR_S3_SDK_COMPAT && defined(FREEINK_CAP_FRONTLIGHT) && FREEINK_CAP_FRONTLIGHT
  // Keep the saved on/off preference intact; park the Pro LED pins at their
  // inactive level before the S3 enters deep sleep. Setup restores the setting
  // only after the next power-button wake is accepted.
  Frontlight.prepareForDeepSleep();
#endif
  LOG_DBG("MAIN", "Entering deep sleep");

  LOG_INF("SLEEP", "deep_sleep_enter free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  EpubDiagnostics::phaseRecord("sleep_enter");
  powerManager.startDeepSleep(gpio);
}

void setupDisplayAndFonts(bool seamless = false) {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  static bool freeInkAllocatorSetupAttempted = false;
  if (!freeInkAllocatorSetupAttempted) {
    freeInkAllocatorSetupAttempted = true;
    if (!freeink_memory::configureS3Allocator()) {
      LOG_ERR("FONT", "FreeInk allocator setup failed; native font loading will remain unavailable");
    }
  }
#endif
  display.begin(seamless);
  renderer.begin();
  activityManager.begin();
  EpubDiagnostics::phaseRecord("boot_display_ready");
  LOG_DBG("MAIN", "Display initialized");

  // Initialize font decompressor for compressed reader fonts
  if (!fontDecompressor.init()) {
    LOG_ERR("MAIN", "Font decompressor init failed");
  }
  fontCacheManager.setFontDecompressor(&fontDecompressor);
  renderer.setFontCacheManager(&fontCacheManager);
  renderer.insertFont(NOTOSERIF_14_FONT_ID, notoserif14FontFamily);
  renderer.insertFont(ARABIC_14_FONT_ID, arabic14FontFamily);
#ifndef OMIT_FONTS
  renderer.insertFont(NOTOSERIF_12_FONT_ID, notoserif12FontFamily);
  renderer.insertFont(NOTOSERIF_16_FONT_ID, notoserif16FontFamily);
  renderer.insertFont(NOTOSERIF_18_FONT_ID, notoserif18FontFamily);

  renderer.insertFont(ARABIC_12_FONT_ID, arabic12FontFamily);
  renderer.insertFont(ARABIC_16_FONT_ID, arabic16FontFamily);
  renderer.insertFont(ARABIC_18_FONT_ID, arabic18FontFamily);
#endif  // OMIT_FONTS
  renderer.insertFont(UI_10_FONT_ID, ui10FontFamily);
  renderer.insertFont(UI_12_FONT_ID, ui12FontFamily);
  renderer.insertFont(SMALL_FONT_ID, smallFontFamily);

  // Arabic is selected per glyph.  Keep the primary reader font's metrics and
  // route only Arabic codepoints that it cannot render to the matching-size
  // compressed fallback family. SD reader fonts use the point-size map below.
  renderer.setArabicFallbackFont(NOTOSERIF_14_FONT_ID, ARABIC_14_FONT_ID);
  renderer.setArabicFallbackForPointSize(14, ARABIC_14_FONT_ID);
#ifndef OMIT_FONTS
  renderer.setArabicFallbackFont(NOTOSERIF_12_FONT_ID, ARABIC_12_FONT_ID);
  renderer.setArabicFallbackFont(NOTOSERIF_16_FONT_ID, ARABIC_16_FONT_ID);
  renderer.setArabicFallbackFont(NOTOSERIF_18_FONT_ID, ARABIC_18_FONT_ID);
  renderer.setArabicFallbackForPointSize(12, ARABIC_12_FONT_ID);
  renderer.setArabicFallbackForPointSize(16, ARABIC_16_FONT_ID);
  renderer.setArabicFallbackForPointSize(18, ARABIC_18_FONT_ID);
#endif

  // Discover and load SD card fonts
  sdFontSystem.begin(renderer);

  EpubDiagnostics::phaseRecord("boot_fonts_ready");
#if NOOIR_SD_FONT_DIAGNOSTICS
  sdFontSystem.diagnosticCheckpoint("boot_fonts_ready");
#endif
  LOG_DBG("MAIN", "Fonts setup");
}

void setup() {
  BoardConfig::holdPowerRails();

  t1 = millis();
  EpubDiagnostics::startPhase();

#ifdef ENABLE_SERIAL_LOG
  // Earliest possible Serial setup. The 250 ms stall before begin() lets the
  // USB Serial/JTAG peripheral finish power-on and lets the host complete USB
  // enumeration before we touch the CDC state — otherwise cold boot races
  // and the host has to be physically replugged for logs to flow. Warm reboot
  // worked without the delay because USB was already enumerated.
  delay(250);
  Serial.begin(115200);
#if LOG_SERIAL_HAS_TX_TIMEOUT
  logSerial.setTxTimeoutMs(1);  // This is a load-bearing 1. Do not modify.
#endif
#endif

  EpubDiagnostics::phaseRecord("boot_start");

  HalSystem::begin();

  // Read-and-clear so a panic later in setup() doesn't loop into silent reboot.
  // Bound the target range too — RTC_NOINIT memory is uninitialized on cold boot.
  const bool isSilentReboot = (silentRebootMagic == SILENT_REBOOT_MAGIC);
  const uint32_t snapshotTarget =
      (isSilentReboot && silentRebootTarget <= SILENT_REBOOT_TARGET_READER) ? silentRebootTarget : 0;
  silentRebootMagic = 0;
  silentRebootTarget = 0;

  gpio.begin();
  powerManager.begin();
  halTiltSensor.begin();
  halClock.begin();
  // Keep radio callbacks short and allocation-free: the main task consumes a
  // single pending station event and performs NTP through the shared clock.
  WiFi.onEvent([](arduino_event_id_t) { ClockWeatherSyncService::notifyWifiConnectedEvent(); },
               ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.onEvent([](arduino_event_id_t) { ClockWeatherSyncService::notifyWifiDisconnectedEvent(); },
               ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  EpubDiagnostics::phaseRecord("boot_hardware_ready");

  LOG_INF("MAIN", "Hardware detect: %s",
          nooir::device_identity::statusName(nooir::device_identity::currentModel(gpio)));

  // SD Card Initialization
  // We need 6 open files concurrently when parsing a new chapter
  if (!Storage.begin()) {
    LOG_ERR("MAIN", "SD card initialization failed");
    setupDisplayAndFonts(isSilentReboot);
    activityManager.goToFullScreenMessage("SD card error", EpdFontFamily::BOLD);
    return;
  }
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  if (!S3PublisherFontStaging::cleanupOrphanedFiles()) {
    LOG_ERR("MAIN", "Orphaned publisher-font staging cleanup incomplete; native publisher faces may fall back");
  }
#endif
  EpubDiagnostics::phaseRecord("boot_sd_ready");

  HalSystem::checkPanic();

  const bool settingsLoaded = SETTINGS.loadFromFile();
  if (!settingsLoaded) {
    if (SETTINGS.isSettingsRecoveryRequired()) {
      LOG_ERR("MAIN", "Settings could not be loaded; using built-in defaults (recovery failed)");
    } else {
      LOG_INF("MAIN", "No settings file found; using first-boot defaults");
    }
  }
  renderer.setUiScalePercent(SETTINGS.uiScalePercent);
  APP_STATE.loadFromFile();
  BOOK_METADATA_OVERRIDES.loadFromFile();
  const bool recentBooksLoaded = RECENT_BOOKS.loadFromFile();
  const RecentBooksLoadResult recentLoadResult = RECENT_BOOKS.getLoadResult();
  if (recentBooksLoaded || recentLoadResult == RecentBooksLoadResult::MissingFirstBoot) {
    LOG_INF("RBS", "boot_load=%s count=%u free=%u largest=%u",
            recentBooksLoadResultName(recentLoadResult), static_cast<unsigned>(RECENT_BOOKS.getCount()),
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  } else {
    LOG_ERR("RBS", "boot_load=%s count=%u free=%u largest=%u recovery_candidates_preserved=1",
            recentBooksLoadResultName(recentLoadResult), static_cast<unsigned>(RECENT_BOOKS.getCount()),
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  }
  BOOK_STATES.loadFromFile();
  READING_STATS.loadFromFile();
  WEATHER_STORE.loadFromFile();
  TODO_STORE.loadFromFile();
  if (!halClock.isAvailable() && WEATHER_STORE.lastClockSyncEpoch > 100000) {
    // X4 has no RTC. Restore the last known UTC time so the clock page is
    // useful immediately after boot; an explicit Sync now can refresh it.
    halClock.restoreFromEpoch(WEATHER_STORE.lastClockSyncEpoch);
  }
  I18N.begin(SETTINGS.languageCode, SETTINGS.languageCacheGeneration);
  HyphenationPackStore::begin();
  KOREADER_STORE.loadFromFile();
  OPDS_STORE.loadFromFile();
  UITheme::getInstance().reload();
  ButtonNavigator::setMappedInputManager(mappedInputManager);
  EpubDiagnostics::phaseRecord("boot_state_ready");

  const auto wakeupReason = gpio.getWakeupReason();
  switch (wakeupReason) {
    case HalGPIO::WakeupReason::PowerButton:
      LOG_DBG("MAIN", "Verifying power button press duration");
      if (!gpio.verifyPowerButtonWakeup(SETTINGS.getPowerButtonDuration(),
                                        SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP)) {
        powerManager.startDeepSleep(gpio);
      }
      break;
    case HalGPIO::WakeupReason::AfterUSBPower:
      // If USB power caused a cold boot, go back to sleep
      LOG_DBG("MAIN", "Wakeup reason: After USB Power");
      powerManager.startDeepSleep(gpio);
      break;
    case HalGPIO::WakeupReason::AfterFlash:
      // After flashing, just proceed to boot
    case HalGPIO::WakeupReason::Other:
    default:
      break;
  }

#if (NOOIR_S3_SDK_COMPAT || NOOIR_SIM_FRONTLIGHT) && FREEINK_CAP_FRONTLIGHT
  Frontlight.begin(SETTINGS.frontlightBrightness, SETTINGS.frontlightWarmth, SETTINGS.frontlightOn != 0);
#endif

#if !NOOIR_EXPERIMENTAL_DEVICE_BUILD && !NOOIR_DISABLE_FIRMWARE_FLASHING
  // Recovery firmware mode: hold left side button (BTN_UP) together with the power button at
  // boot to skip directly to the SD-card firmware update screen.
  bool recoveryFirmwareMode = false;
  if (wakeupReason == HalGPIO::WakeupReason::PowerButton) {
    // Refresh the cached button state a few times — isPressed() needs ~half a second to settle
    // after boot per the HalGPIO contract. Use a millis-based deadline so we always wait the full
    // settle window even if the loop body takes longer than expected on slow boots.
    const unsigned long settleStart = millis();
    while (millis() - settleStart < 500) {
      gpio.update();
      delay(10);
    }
    if (gpio.isPressed(HalGPIO::BTN_UP)) {
      recoveryFirmwareMode = true;
      LOG_INF("MAIN", "Recovery firmware mode (UP + POWER held at boot)");
    }
  }
#endif

  // First serial output only here to avoid timing inconsistencies for power button press duration verification
#if defined(FREEINK_BLE_HID_LIFECYCLE_DIAGNOSTICS) && defined(NOOIR_BUILD_SHA) && defined(NOOIR_APP_VERSION)
  // Emit the exact source identity in diagnostic builds so a serial capture
  // remains attributable even when monitoring starts after the boot banner.
  LOG_INF("BUILD", "source_sha=%s app=%s", NOOIR_BUILD_SHA, NOOIR_APP_VERSION);
  const auto& sdPins = BoardConfig::ACTIVE.sd;
  const auto& displayPins = BoardConfig::ACTIVE.display;
  const int8_t sdSclk = sdPins.sclk >= 0 ? sdPins.sclk : (sdPins.separateSpi ? -1 : displayPins.sclk);
  const int8_t sdMosi = sdPins.mosi >= 0 ? sdPins.mosi : (sdPins.separateSpi ? -1 : displayPins.mosi);
  const uint32_t sdSpiHz = sdPins.spiHz != 0 ? sdPins.spiHz : 40000000UL;
#if defined(USE_SPI_ARRAY_TRANSFER) && USE_SPI_ARRAY_TRANSFER == 1
  const char* sdTransferMode = "array";
#elif !defined(USE_SPI_ARRAY_TRANSFER) || USE_SPI_ARRAY_TRANSFER == 0
  const char* sdTransferMode = "byte";
#else
  const char* sdTransferMode = "unsupported";
#endif
#if defined(NOOIR_SDFAT_RECENT_FREE_HINT)
  constexpr unsigned fatHintEnabled = 1;
#else
  constexpr unsigned fatHintEnabled = 0;
#endif
#if defined(NOOIR_BLE_READER_COEXISTENCE) && NOOIR_BLE_READER_COEXISTENCE
  constexpr unsigned blePolicyVersion = bleinput::kReaderBleReadmissionPolicyVersion;
#else
  constexpr unsigned blePolicyVersion = 0;
#endif
  LOG_INF("BUILD", "device=%s sd_spi=%s %luHz pins=%d/%d/%d/%d fat_hint=%u ble_policy=%u",
          BoardConfig::ACTIVE.name, sdTransferMode, static_cast<unsigned long>(sdSpiHz), sdSclk,
          sdPins.miso, sdMosi, sdPins.cs, fatHintEnabled, blePolicyVersion);
#endif
  LOG_DBG("MAIN", "Starting CrossPoint version " CROSSPOINT_VERSION);

  // Resolve the single boot-presentation decision. Skipping the splash also
  // skips the panel-clearing pass and the X3 initial-full-sync arming (see
  // HalDisplay::begin), so the first paint is FAST_REFRESH (~500ms) over the
  // retained frame and input dispatches against a visible UI.
  const BootResume resume = isSilentReboot              ? BootResume::Silent
                            : !APP_STATE.showBootScreen ? BootResume::QuickResume
                                                        : BootResume::Splash;

  setupDisplayAndFonts(resume != BootResume::Splash);

  switch (resume) {
    case BootResume::Silent:
      // Splash skipped: the routing block below picks the target activity; the
      // panel keeps showing the pre-reboot popup until that first paint lands.
      break;
    case BootResume::QuickResume:
      // One-shot flag: re-arm the splash for the next non-quick-resume boot. Save
      // before any painting so a hang in the blocking paint path can't strand
      // us in a quick-resume-with-no-frame loop on the next boot.
      APP_STATE.showBootScreen = true;
      APP_STATE.saveToFile();
      if (loadSleepFrameBuffer()) {
        EpubDiagnostics::phaseRecord("wake_frame_restore", 1, display.getBufferSize());
        // Frame restored: swap the sleep moon for the loading icon.
        const auto pageHeight = renderer.getScreenHeight();
        renderer.drawImage(LoadingIcon, 0, pageHeight - LOADINGICON_HEIGHT, LOADINGICON_WIDTH, LOADINGICON_HEIGHT);
        renderer.displayBuffer(HalDisplay::HALF_REFRESH);
      } else {
        EpubDiagnostics::phaseRecord("wake_frame_restore", 0, display.getBufferSize());
        activityManager.goToBoot();  // frame file missing, fall back to the splash
      }
      break;
    case BootResume::Splash:
      activityManager.goToBoot();
      break;
  }

#if !NOOIR_EXPERIMENTAL_DEVICE_BUILD && !NOOIR_DISABLE_FIRMWARE_FLASHING
  if (recoveryFirmwareMode) {
    // Skip normal home/reader routing: jump straight into the SD firmware picker.
    activityManager.replaceActivity(
        std::make_unique<SdFirmwareUpdateActivity>(renderer, mappedInputManager, /*recoveryMode=*/true));
  } else
#endif
  if (HalSystem::isRebootFromPanic()) {
    // If we rebooted from a panic, go to crash report screen to show the panic info
    activityManager.goToCrashReport();
  } else if (resume == BootResume::Silent && snapshotTarget == SILENT_REBOOT_TARGET_READER &&
             !APP_STATE.openEpubPath.empty()) {
    activityManager.goToReader(APP_STATE.openEpubPath);
  } else if (resume == BootResume::Silent) {
    // target == home (or reader with no open book): land on home — don't fall
    // through to the sleep-wake "resume reader" logic, which fires on stale
    // openEpubPath + lastSleepFromReader from a prior session.
    activityManager.goHome();
  } else if (APP_STATE.openEpubPath.empty() || !APP_STATE.lastSleepFromReader ||
             !SETTINGS.resumeReaderOnWake ||
             mappedInputManager.isPressed(MappedInputManager::Button::Back) || APP_STATE.readerActivityLoadCount > 0) {
    // Boot to home screen if no book is open, last sleep was not from reader, back button is held, or reader activity
    // crashed (indicated by readerActivityLoadCount > 0)
    activityManager.goHome();
  } else {
    // Clear app state to avoid getting into a boot loop if the epub doesn't load
    const auto path = APP_STATE.openEpubPath;
    APP_STATE.openEpubPath = "";
    APP_STATE.readerActivityLoadCount++;
    APP_STATE.saveToFile();
    activityManager.goToReader(path);
  }

  EpubDiagnostics::phaseRecord("boot_activity_selected", resume == BootResume::Splash ? 1 : 2);

  // lastSleepFromReader is a one-boot routing hint.  Clear it after the wake
  // destination has been selected so a later, ordinary reader exit does not
  // accidentally skip its ghost-clearing refresh when overlay sleep is enabled.
  if (resume != BootResume::Splash) {
    APP_STATE.lastSleepFromReader = false;
    APP_STATE.saveToFile();
  }

  if (const char* settingsNotice = SETTINGS.consumeSettingsRecoveryNotice()) {
    activityManager.postSettingsRecoveryNotification(settingsNotice);
  }

  if (resume == BootResume::Silent) {
    // Block until the first paint physically completes. refreshDisplay()
    // waits on the panel BUSY pin so when this returns the user can see the
    // new activity. Without the wait, an edge captured by gpio.update()
    // during boot dispatches against an invisible Home and the default
    // selectorIndex=0 opens the most-recent book.
    activityManager.requestUpdateAndWait();
    // Absorb any button held at this point into currentState as a non-edge:
    // two gpio.update() calls separated by > InputManager's 5ms debounce
    // transition the held bit through lastDebounceTime into currentState
    // without setting pressedEvents, so the first loop()'s own gpio.update()
    // sees state == currentState and emits nothing.
    gpio.update();
    delay(10);
    gpio.update();
  }

  EpubDiagnostics::phaseRecord("boot_setup_complete");

  // Ensure we're not still holding the power button before leaving setup
  waitForPowerRelease();
  allowSleepAt = millis() + 2000;
}

void updateBluetoothLifecycle() {
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_BLE_READER_COEXISTENCE
  static bool resourceDeferReported = false;
  static bool bluetoothSettingsRenderDeferReported = false;
  static bool settingsBleReturnFloorDeferReported = false;
  static bool homeBleReclaimAttempted = false;
  // Sleep owns one teardown request and will resume this function only after
  // the main loop acknowledges the stopped state. Do not emit repeated stop
  // requests while the worker is finishing.
  if (sleepBleTeardownPending) return;
  // Pending activity transitions own shutdown ordering. Do not admit or
  // restart BLE between the stop acknowledgement and destination onEnter().
  if (activityManager.bleShutdownRequiredForPendingTransition() || bleinput::stopPending()) {
    if (BleHid.isRunning() && !bleinput::stopPending()) {
      LOG_INF("BLELC", "stage=transition_stop_request activity=%.20s free=%u largest=%u",
              activityManager.currentActivityName(), ESP.getFreeHeap(), ESP.getMaxAllocHeap());
      bleinput::stop();
    }
    return;
  }
  // The worker may already have deinitialized NimBLE while the main loop has
  // not yet consumed its completion edge. Wait for pollLifecycle() to publish
  // that acknowledgement before evaluating admission again.
  if (bleinput::stopPending()) return;
  if (bleinput::webExclusiveActive()) {
    bleinput::setReaderWaitingForMemory(false);
    resourceDeferReported = false;
    bluetoothSettingsRenderDeferReported = false;
    settingsBleReturnFloorDeferReported = false;
    homeBleReclaimAttempted = false;
    if (BleHid.isRunning()) {
      bleinput::stop();
      bleinput::recordDiagnosticEvent("ble_suspend reason=web_exclusive");
    }
    return;
  }
  const char* activityName = activityManager.currentActivityName();
  const bool homeActivity = strcmp(activityName, "Home") == 0 || strcmp(activityName, "RecentBooks") == 0;
  if (!homeActivity) homeBleReclaimAttempted = false;
  const bool wanted =
      !deepSleepInProgress && bleinput::bluetoothEnabled() && activityManager.bluetoothShouldBeActive() &&
      WiFi.getMode() == WIFI_MODE_NULL;
  const bool readerContext = activityManager.isReaderActivity();
  const bool resourceSensitive = activityManager.bluetoothResourceSensitive();
  // A stable, cached Reader page may still have queued render work. That work
  // is intentionally not a reason to tear down an already-running NimBLE host;
  // the Reader activity's resource-sensitive predicate covers the allocations
  // that genuinely need the heap back. Cold admission still applies its
  // existing render/lock guard in connectionAdmissionAllowed().
  // Diagnostic only: includes a queued or in-flight render notification as
  // well as the RenderLock. It is not a static activity classification.
  const bool renderWorkPendingOrInFlight =
      readerContext && (RenderLock::peek() || activityManager.hasPendingRenderWork());
  const bool blocked = resourceSensitive;

  if (!wanted) {
    bleinput::setReaderWaitingForMemory(false);
    homeBleReclaimAttempted = false;
    // A Bluetooth control screen can remain open while Wi-Fi is active. Report
    // the admission outcome so its Preparing state cannot wait forever; the
    // screen's explicit Retry action will queue the next attempt.
    if (strcmp(activityManager.currentActivityName(), "BluetoothSettings") == 0 &&
        bleinput::bluetoothEnabled() && activityManager.bluetoothShouldBeActive() &&
        WiFi.getMode() != WIFI_MODE_NULL) {
      activityManager.notifyBluetoothActivationResult(false);
      bleinput::clearReAdmissionPending();
      (void)bleinput::takeLifecycleReevaluation();
      LOG_INF("BLEMEM", "stage=bluetooth_settings_failed reason=wifi_active free=%u largest=%u",
              ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    }
    resourceDeferReported = false;
    bluetoothSettingsRenderDeferReported = false;
    settingsBleReturnFloorDeferReported = false;
    bleinput::clearReaderBleReturnPending();
    if (BleHid.isRunning()) {
      bleinput::stop();
      bleinput::recordDiagnosticEvent("ble_suspend reason=activity_or_wifi_or_disabled");
    }
    return;
  }

  if (blocked) {
    // This is an active Reader resource phase, not a completed-page heap
    // admission failure. The Reader status must not call it a memory wait.
    bleinput::setReaderWaitingForMemory(false);
    const bool settingsContext = strcmp(activityManager.currentActivityName(), "Settings") == 0;
    if (settingsContext) settingsBleReturnFloorDeferReported = false;
    if (BleHid.isRunning()) {
      // Preserve the enabled/controller intent while the heavy Reader phase
      // temporarily suppresses BLE. The next real lifecycle signal can retry;
      // there is no timer-based polling path.
      bleinput::requestLifecycleReevaluation();
      bleinput::recordDiagnosticEvent("ble_suspend reason=resource_pressure");
      if (readerContext) {
        bleinput::stopForReaderResourcePressure();
      } else {
        bleinput::clearReaderBleReturnPending();
        bleinput::stop();
      }
      if (settingsContext) bleinput::recordDiagnosticEvent("settings_ble_return_deferred");
      resourceDeferReported = true;
    } else if (!resourceDeferReported) {
      resourceDeferReported = true;
      LOG_INF("BLEMEM", "stage=admission_deferred reason=resource activity=%.20s sensitive=%d render_work_pending_or_inflight=%d reader=%d free=%u largest=%u",
              activityManager.currentActivityName(), resourceSensitive ? 1 : 0,
              renderWorkPendingOrInFlight ? 1 : 0,
              readerContext ? 1 : 0, ESP.getFreeHeap(),
              ESP.getMaxAllocHeap());
      bleinput::recordDiagnosticEvent("ble_suspend reason=resource_pressure");
    }
    return;
  }

  resourceDeferReported = false;
  // Toggle-on from BluetoothSettings requests a redraw. Do not admit BLE in
  // the same loop that queues that redraw: transient menu/render buffers must
  // be quiescent first. The render task signals the next lifecycle pass when
  // it completes; no timer or polling loop is needed.
  const bool bluetoothSettingsRenderPending =
      !BleHid.isRunning() && strcmp(activityManager.currentActivityName(), "BluetoothSettings") == 0 &&
      activityManager.hasPendingRenderWork();
  if (bluetoothSettingsRenderPending) {
    if (!bluetoothSettingsRenderDeferReported) {
      bluetoothSettingsRenderDeferReported = true;
      LOG_INF("BLEMEM", "stage=admission_deferred reason=bluetooth_settings_render free=%u largest=%u",
              ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    }
    return;
  }
  bluetoothSettingsRenderDeferReported = false;
  if (strcmp(activityManager.currentActivityName(), "BluetoothSettings") == 0 &&
      activityManager.bluetoothSettingsActivationFailed()) {
    // Failed is a one-shot outcome. Leave the saved Bluetooth preference
    // intact, but wait for the screen's explicit Retry action to re-arm it.
    bleinput::clearReAdmissionPending();
    (void)bleinput::takeLifecycleReevaluation();
    return;
  }
  if (BleHid.isRunning()) {
    bleinput::setReaderWaitingForMemory(false);
    activityManager.notifyBluetoothActivationResult(true);
    bleinput::clearReAdmissionPending();
    return;
  }
  if (!bleinput::reAdmissionPending()) return;
  if (!bleinput::takeLifecycleReevaluation()) return;

  const bool xtcStreamingAdmission = strcmp(activityManager.currentActivityName(), "XtcReader") == 0;
  const size_t coldAdmissionMinFree = xtcStreamingAdmission ? bleinput::kXtcBleStartMinFreeHeap
                                                            : bleinput::kReaderBleStartMinFreeHeap;
  LOG_INF("BLEMEM", "stage=before_cold_admission activity=%.20s rule=%s runtime=%s enabled=%u free=%u largest=%u floors=%u/%u",
          activityManager.currentActivityName(), xtcStreamingAdmission ? "xtc_stream" : "default",
          bleinput::runtimeStateName(),
          bleinput::bluetoothEnabled() ? 1U : 0U, ESP.getFreeHeap(), ESP.getMaxAllocHeap(),
          static_cast<unsigned>(coldAdmissionMinFree),
          static_cast<unsigned>(bleinput::kReaderBleStartMinLargestBlock));
  bool admitted = bleinput::connectionAdmissionAllowed();

  if (!admitted) {
    const bool quiescentReaderHeapDefer = readerContext && activityManager.isCurrentReaderActivity() &&
        bleinput::readerBleReturnPending() && !resourceSensitive && !RenderLock::peek() &&
        !activityManager.hasPendingRenderWork() && WiFi.getMode() == WIFI_MODE_NULL;
    // At this point intent/activity/Wi-Fi/render/resource gates are clear;
    // the rejected result is from the existing memory admission predictor.
    bleinput::setReaderWaitingForMemory(quiescentReaderHeapDefer);
    const bool renderBusy = RenderLock::peek() || activityManager.hasPendingRenderWork();
    const bool reclaimAllowed =
        homeActivity && bleinput::homeBleStartReclaimAllowed(
                            bleinput::bluetoothEnabled(), bleinput::webExclusiveActive(),
                            WiFi.getMode() != WIFI_MODE_NULL, readerContext, renderBusy,
                            static_cast<size_t>(ESP.getFreeHeap()),
                            static_cast<size_t>(ESP.getMaxAllocHeap()), homeBleReclaimAttempted);
    if (reclaimAllowed) {
      homeBleReclaimAttempted = true;
      const auto reclaim = memorypressure::reclaimForHeadroom(
          renderer, bleinput::kReaderBleStartMinFreeHeap, bleinput::kReaderBleStartMinLargestBlock,
          "ble_home_cold_start", memorypressure::ReclaimLevel::Reconstructible);
      LOG_INF("BLEMEM",
              "stage=home_admission_reclaim result=%u free=%u->%u largest=%u->%u",
              static_cast<unsigned>(reclaim.result), static_cast<unsigned>(reclaim.freeBefore),
              static_cast<unsigned>(reclaim.freeAfter), static_cast<unsigned>(reclaim.largestBefore),
              static_cast<unsigned>(reclaim.largestAfter));
      if (reclaim.memoryImproved()) {
        admitted = bleinput::connectionAdmissionAllowed();
        if (!admitted) {
          // One bounded retry consumes the updated heap shape. If the
          // reconstructible caches did not close the gap, the next pass sees
          // no additional candidate and leaves BLE deferred without polling.
          bleinput::requestLifecycleReevaluation();
          return;
        }
      }
    }
  }

  if (!admitted) {
    activityManager.notifyBluetoothActivationResult(false);
    if (strcmp(activityManager.currentActivityName(), "BluetoothSettings") == 0) {
      // The control screen owns a single explicit retry. Do not let a later
      // unrelated lifecycle signal silently start another attempt.
      bleinput::clearReAdmissionPending();
      (void)bleinput::takeLifecycleReevaluation();
    }
    if (strcmp(activityManager.currentActivityName(), "Settings") == 0 && !settingsBleReturnFloorDeferReported) {
      settingsBleReturnFloorDeferReported = true;
      LOG_INF("BLEMEM", "stage=settings_ble_return_defer free=%u largest=%u floors=%u/%u", ESP.getFreeHeap(),
              ESP.getMaxAllocHeap(), static_cast<unsigned>(bleinput::kReaderBleStartMinFreeHeap),
              static_cast<unsigned>(bleinput::kReaderBleStartMinLargestBlock));
      bleinput::recordDiagnosticEvent("settings_ble_return_defer");
    }
    bleinput::recordDiagnosticEvent("ble_admit result=defer reason=normal_heap reader=%d free=%u max=%u",
                                    readerContext ? 1 : 0, ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    return;
  }

  LOG_INF("BLEMEM", "stage=cold_admission result=allow activity=%.20s runtime=%s enabled=%u free=%u largest=%u",
          activityManager.currentActivityName(), bleinput::runtimeStateName(),
          bleinput::bluetoothEnabled() ? 1U : 0U, ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  bleinput::setReaderWaitingForMemory(false);
  if (strcmp(activityManager.currentActivityName(), "Settings") == 0) {
    settingsBleReturnFloorDeferReported = false;
    LOG_INF("BLEMEM", "stage=settings_ble_return_admit free=%u largest=%u", ESP.getFreeHeap(),
            ESP.getMaxAllocHeap());
    bleinput::recordDiagnosticEvent("settings_ble_return_admit");
  }
  bleinput::recordDiagnosticEvent("ble_admit result=allow free=%u max=%u", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
  const bool started = bleinput::ensureStarted();
  if (!started) {
    LOG_ERR("BLELC", "start failed free=%u maxAlloc=%u", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    bleinput::recordDiagnosticEvent("ble_resume result=failed");
    activityManager.notifyBluetoothActivationResult(false);
    if (strcmp(activityManager.currentActivityName(), "BluetoothSettings") == 0) {
      bleinput::clearReAdmissionPending();
      (void)bleinput::takeLifecycleReevaluation();
    }
    return;
  }
  activityManager.notifyBluetoothAdmission();
  activityManager.notifyBluetoothActivationResult(true);
  bleinput::clearReAdmissionPending();
  bleinput::recordDiagnosticEvent("ble_resume result=started");
#else
  if (BleHid.isRunning()) bleinput::stop();
#endif
}

void loop() {
  static unsigned long maxLoopDuration = 0;
  const unsigned long loopStartTime = millis();
  static unsigned long lastMemPrint = 0;

  gpio.setSharedConfirmPowerShortPressEmitsPower(SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::SLEEP);
  gpio.update();
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_EPUB_BLE_IDLE_ADMISSION_DIAGNOSTIC
  bool bleInputDrainedBeforeLifecycle = false;
  // In the compile-gated sequential experiment, deliver any already received
  // mapped command before lifecycle policy can request a stop and clear host
  // input state. The ordinary path retains its existing ordering.
  if (bleinput::epubIdleBleDiagnosticArmed() && SETTINGS.bluetoothEnabled && BleHid.isRunning()) {
    BleHid.poll();
    mappedInputManager.pollBle();
    bleInputDrainedBeforeLifecycle = true;
  }
#endif
  updateBluetoothLifecycle();
  if (activityManager.requiresExclusiveStorageLoop()) {
    // USB Drive owns the unmounted raw SD card. Skip weather writes, sleep,
    // screenshots, shortcuts, settings work and ordinary navigation until the
    // activity observes eject/disconnect and restarts the device.
    activityManager.loop();
    powerManager.setPowerSaving(false);
    delay(10);
    return;
  }
#if FREEINK_DEVICE_PICCO
  handlePiccoFunctionSwitch();
#elif NOOIR_CAP_FRONTLIGHT_SWITCH && FREEINK_CAP_FRONTLIGHT
  if (gpio.hasToggleSwitch()) {
    const bool switchOn = gpio.isToggleSwitchOn();
    static bool previousSwitchOn = switchOn;
    if (switchOn != previousSwitchOn) {
      previousSwitchOn = switchOn;
      if (Frontlight.present()) {
        SETTINGS.frontlightOn = !SETTINGS.frontlightOn;
        Frontlight.setOn(SETTINGS.frontlightOn != 0);
        SETTINGS.saveToFile();
      }
    }
  }
#endif
  ClockWeatherSyncService::processPendingWifiConnection();
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_EPUB_BLE_IDLE_ADMISSION_DIAGNOSTIC
  if (BleHid.isRunning() && !bleInputDrainedBeforeLifecycle) BleHid.poll();
#else
  if (BleHid.isRunning()) BleHid.poll();
#endif
#if FREEINK_CAP_BLE_HID_HOST
  bleinput::pollLifecycle();
  char bleNotification[64];
  if (bleinput::takeNotification(bleNotification, sizeof(bleNotification))) {
    activityManager.postBluetoothNotification(bleNotification);
  }
#endif
#if NOOIR_BLE_DIAGNOSTICS
  bleinput::setActivityContext(activityManager.currentActivityName());
#endif
  if (sleepBleTeardownPending) {
#if FREEINK_CAP_BLE_HID_HOST
    if (BleHid.isRunning()) {
      vTaskDelay(pdMS_TO_TICKS(1));
      return;
    }
#endif
    enterDeepSleep(sleepPendingFromTimeout);
    return;
  }
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_EPUB_BLE_IDLE_ADMISSION_DIAGNOSTIC
  if (!bleInputDrainedBeforeLifecycle) mappedInputManager.pollBle();
#else
  mappedInputManager.pollBle();
#endif
  // Let Reader classify the resulting action before changing BLE state. A
  // cached page turn is not resource-sensitive; heavy Reader work requests
  // lifecycle reevaluation through the centralized admission path below.
  halTiltSensor.update(SETTINGS.tiltPageTurn, SETTINGS.orientation, activityManager.isReaderActivity());

  renderer.setFadingFix(SETTINGS.fadingFix);
  renderer.setUiScalePercent(SETTINGS.uiScalePercent);

  if (Serial && millis() - lastMemPrint >= 10000) {
    LOG_INF("MEM", "activity=%.20s free=%d total=%d minFree=%d largest=%d bleRunning=%d bleConnected=%d",
            activityManager.currentActivityName(), ESP.getFreeHeap(), ESP.getHeapSize(), ESP.getMinFreeHeap(),
            ESP.getMaxAllocHeap(), BleHid.isRunning() ? 1 : 0, BleHid.isConnected() ? 1 : 0);
    lastMemPrint = millis();
  }

  // Handle incoming serial commands,
  // nb: we use logSerial from logging to avoid deprecation warnings
#if NOOIR_HEAP_LIFETIME_TRACE
  bool heapTraceDumpRequested = false;
#endif
  if (logSerial.available() > 0) {
    String line = logSerial.readStringUntil('\n');
    if (line.startsWith("CMD:")) {
      String cmd = line.substring(4);
      cmd.trim();
      if (cmd == "SCREENSHOT") {
        const uint32_t bufferSize = display.getBufferSize();
        logSerial.printf("SCREENSHOT_START:%d\n", bufferSize);
        uint8_t* buf = display.getFrameBuffer();
        logSerial.write(buf, bufferSize);
        logSerial.printf("SCREENSHOT_END\n");
      }
#if NOOIR_EPUB_BLE_IDLE_ADMISSION_DIAGNOSTIC
      else if (cmd == "EPUB_IDLE_BLE_ARM") {
        const bool armed = bleinput::armEpubIdleBleDiagnostic();
        logSerial.printf("EPUB_IDLE_BLE_ARM:%s\n", armed ? "ARMED" : "REJECTED_CHECK_LOG");
      } else if (cmd == "EPUB_IDLE_BLE_DISARM") {
        bleinput::disarmEpubIdleBleDiagnostic("serial_command");
        logSerial.printf("EPUB_IDLE_BLE_DISARM:DONE\n");
      } else if (cmd == "EPUB_IDLE_BLE_STATUS") {
        logSerial.printf("EPUB_IDLE_BLE_STATUS:armed=%u fault=%u permit=%u starting=%u running=%u pending=%u free=%u largest=%u required=%u/%u\n",
                         bleinput::epubIdleBleDiagnosticArmed() ? 1U : 0U,
                         bleinput::epubIdleBleDiagnosticFaulted() ? 1U : 0U,
                         bleinput::epubIdleBleDiagnosticPermitPending() ? 1U : 0U,
                         bleinput::epubIdleBleDiagnosticStarting() ? 1U : 0U,
                         BleHid.isRunning() ? 1U : 0U, bleinput::stopPending() ? 1U : 0U,
                         static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()),
                         static_cast<unsigned>(bleinput::kReaderBleEpubIdleOnlyRequiredFree),
                         static_cast<unsigned>(bleinput::kReaderBleEpubIdleOnlyRequiredLargest));
      }
#endif
#if NOOIR_HEAP_LIFETIME_TRACE
      else if (cmd == "HEAPTRACE_DUMP") {
        heapTraceDumpRequested = true;
      }
#endif
    }
  }
#if NOOIR_HEAP_LIFETIME_TRACE
  if (heapTraceDumpRequested) {
    heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::TraceControl);
    heap_lifetime_trace::stopAndDump();
  }
#endif

  // Check for any user activity (button press or release) or active background work
  static unsigned long lastActivityTime = millis();
  if (gpio.wasAnyPressed() || gpio.wasAnyReleased() || gpio.wasHomeKeyPressed() || gpio.wasTouchActivity() ||
      halTiltSensor.hadActivity() || mappedInputManager.bleHadActivityThisFrame() ||
      activityManager.preventAutoSleep()) {
    lastActivityTime = millis();         // Reset inactivity timer
    powerManager.setPowerSaving(false);  // Restore normal CPU frequency on user activity
  }

  static bool screenshotButtonsReleased = true;
  static bool screenshotComboActive = false;
  if (gpio.isPressed(HalGPIO::BTN_POWER) && gpio.isPressed(HalGPIO::BTN_DOWN)) {
    screenshotComboActive = true;
    if (screenshotButtonsReleased) {
      screenshotButtonsReleased = false;
      {
        RenderLock lock;
        ScreenshotUtil::takeScreenshot(renderer);
      }
    }
    return;
  }
  if (screenshotComboActive) {
    if (gpio.isPressed(HalGPIO::BTN_POWER)) return;
    if (gpio.wasReleased(HalGPIO::BTN_POWER)) {
      screenshotButtonsReleased = true;
      screenshotComboActive = false;
      return;
    }
    screenshotButtonsReleased = true;
    screenshotComboActive = false;
  }

  const unsigned long sleepTimeoutMs = SETTINGS.getSleepTimeoutMs();
  if (sleepTimeoutMs > 0 && millis() - lastActivityTime >= sleepTimeoutMs) {
    LOG_DBG("SLP", "Auto-sleep triggered after %lu ms of inactivity", sleepTimeoutMs);
    enterDeepSleep(true);
    // This should never be hit as `enterDeepSleep` calls esp_deep_sleep_start
    return;
  }

  static bool longPowerToggleFired = false;
  const bool configuredLongPowerToggle = SETTINGS.longPwrBtn == CrossPointSettings::LP_PWR_TOGGLE_BLUETOOTH;
  if (gpio.wasReleased(HalGPIO::BTN_POWER)) {
    const bool wasLongToggle = longPowerToggleFired;
    longPowerToggleFired = false;
    if (!wasLongToggle && SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::TOGGLE_BLUETOOTH &&
        gpio.getPowerButtonHeldTime() < ReaderUtils::GO_HOME_MS) {
      bleinput::toggleBluetooth();
    }
  }
  if (configuredLongPowerToggle && gpio.isPressed(HalGPIO::BTN_POWER) &&
      gpio.getPowerButtonHeldTime() >= ReaderUtils::GO_HOME_MS && !longPowerToggleFired) {
    longPowerToggleFired = true;
    bleinput::toggleBluetooth();
  }

  const bool readerOwnsLongPower =
      (activityManager.isReaderActivity() && SETTINGS.longPwrBtn != CrossPointSettings::LP_PWR_SLEEP) ||
      configuredLongPowerToggle;
  if (millis() >= allowSleepAt && gpio.isPressed(HalGPIO::BTN_POWER) &&
      gpio.getPowerButtonHeldTime() > SETTINGS.getPowerButtonDuration() && !readerOwnsLongPower) {
    // If the screenshot combination is potentially being pressed, don't sleep
    if (gpio.isPressed(HalGPIO::BTN_DOWN)) {
      return;
    }
    enterDeepSleep();
    // This should never be hit as `enterDeepSleep` calls esp_deep_sleep_start
    return;
  }

  // Refresh screen when power button is short-pressed with FORCE_REFRESH setting.
  if (SETTINGS.shortPwrBtn == CrossPointSettings::SHORT_PWRBTN::FORCE_REFRESH &&
      mappedInputManager.wasReleased(MappedInputManager::Button::Power)) {
    LOG_DBG("MAIN", "Manual screen refresh triggered");
    RenderLock lock;
    renderer.displayBuffer(HalDisplay::HALF_REFRESH);
  }

  // Refresh the battery icon when USB is plugged or unplugged.
  // Placed after sleep guards so we never queue a render that won't be processed.
  if (gpio.wasUsbStateChanged()) {
    activityManager.requestUpdate();
  }

  const unsigned long activityStartTime = millis();
  activityManager.loop();
  const unsigned long activityDuration = millis() - activityStartTime;

  // A reader shortcut may request sleep after it has handled the button hold.
  // Consume it here so the normal SleepActivity/deep-sleep sequence runs from
  // the main task instead of leaving a static sleep screen on the panel.
  if (activityManager.consumeSleepRequest()) {
    enterDeepSleep();
    return;
  }

  const unsigned long loopDuration = millis() - loopStartTime;
  if (loopDuration > maxLoopDuration) {
    maxLoopDuration = loopDuration;
    if (maxLoopDuration > 50) {
      LOG_DBG("LOOP", "New max loop duration: %lu ms (activity: %lu ms)", maxLoopDuration, activityDuration);
    }
  }

  // Add delay at the end of the loop to prevent tight spinning
  // When an activity requests skip loop delay (e.g., webserver running), use yield() for faster response
  // Otherwise, use longer delay to save power
  if (activityManager.skipLoopDelay()) {
    powerManager.setPowerSaving(false);  // Make sure we're at full performance when skipLoopDelay is requested
    yield();                             // Give FreeRTOS a chance to run tasks, but return immediately
  } else {
    if (!BleHid.isRunning() && millis() - lastActivityTime >= HalPowerManager::IDLE_POWER_SAVING_MS) {
      // If we've been inactive for a while, increase the delay to save power
      powerManager.setPowerSaving(true);  // Lower CPU frequency after extended inactivity
      delay(50);
    } else {
      if (BleHid.isRunning()) powerManager.setPowerSaving(false);
      // Short delay to prevent tight loop while still being responsive
      delay(10);
    }
  }
}

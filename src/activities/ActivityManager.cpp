#include "ActivityManager.h"

#include <FontCacheManager.h>
#include <HalPowerManager.h>
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstring>
#include <new>

#if defined(SIMULATOR)
using UBaseType_t = unsigned int;
#endif

#include "OpdsServerStore.h"
#include "BleInput.h"
#include "util/BleMemoryPolicy.h"
#include "util/TransientNotificationPolicy.h"
#include "InterfaceFontSelection.h"
#include "SdCardFontSystem.h"
#include "components/UITheme.h"
#include "util/UiDarkModePolicy.h"
#include "boot_sleep/BootActivity.h"
#include "boot_sleep/SleepActivity.h"
#include "browser/OpdsBookBrowserActivity.h"
#include "home/CrashActivity.h"
#include "home/FileBrowserActivity.h"
#include "home/FolioLibraryActivity.h"
#include "home/HomeActivity.h"
#include "home/RecentBooksActivity.h"
#include "home/ToDoListActivity.h"
#include "home/ReadingStatsActivity.h"
#include "network/CrossPointWebServerActivity.h"
#include "reader/ReaderActivity.h"
#include "reader/EpubReaderClippingListActivity.h"
#include "settings/OpdsServerListActivity.h"
#include "settings/BluetoothSettingsActivity.h"
#include "settings/SettingsActivity.h"
#include "util/EpubDiagnostics.h"
#include "util/FullScreenMessageActivity.h"
#include "util/CbzDiagnostics.h"
#include "util/HeapLifetimeDiagnostics.h"
#include "util/ReaderMemoryDiagnostics.h"

static portMUX_TYPE activityManagerSpinlock = portMUX_INITIALIZER_UNLOCKED;
#if NOOIR_EPUB_DIAGNOSTICS
static bool lifecycleHomeConstructionRecorded = false;
static bool lifecycleFirstRenderRecorded = false;
static bool lifecycleFirstRefreshRecorded = false;
static bool lifecycleFirstUsableRecorded = false;
#endif

static bool isSdIndependentUiActivityName(const std::string& name) {
  return name == "Boot" || name == "Sleep" || name == "Crash" || name == "OtaUpdate" ||
         name == "SdFirmwareUpdate" || name == "FontDownload";
}

#if FREEINK_CAP_BLE_HID_HOST
static constexpr unsigned long BLUETOOTH_NOTIFICATION_DURATION_MS = 2400;

static void logActivityHeapShape(const char* stage) {
  LOG_INF("HEAPSHAPE", "stage=%s ble_runtime=%s ble_enabled=%u free=%u largest=%u min=%u internal8=%u/%u dma8=%u/%u",
          stage ? stage : "unknown", bleinput::runtimeStateName(), bleinput::bluetoothEnabled() ? 1U : 0U,
          static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()),
          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_8BIT)),
          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_8BIT)));
}
#endif
static constexpr unsigned long SETTINGS_NOTIFICATION_DURATION_MS = 3000;

void ActivityManager::begin() {
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  // FreeType pagination runs synchronously on this task. The previous 8 KiB
  // stack left only 216 bytes at 22 pt in a passing Picco run, and the current
  // Reader section build canary-fault while rasterizing at 14/22 pt. Reserve a
  // bounded 4 KiB margin for native-font profiles; keep the C3 bitmap path at
  // its established stack size.
  constexpr uint32_t renderTaskStackBytes = 12U * 1024U;
#else
  constexpr uint32_t renderTaskStackBytes = 8U * 1024U;
#endif
#if defined(configNUM_CORES) && configNUM_CORES > 1
  constexpr BaseType_t renderTaskCore = 1;
#else
  constexpr BaseType_t renderTaskCore = 0;
#endif
  xTaskCreatePinnedToCore(&renderTaskTrampoline, "ActivityManagerRender",
                          renderTaskStackBytes,  // Stack size in bytes (ESP-IDF FreeRTOS)
                          this,                  // Parameters
                          1,                     // Priority
                          &renderTaskHandle,     // Task handle
                          renderTaskCore  // Keep long renders/cover decodes off CPU 0's idle watchdog when available
  );
  assert(renderTaskHandle != nullptr && "Failed to create render task");
}

void ActivityManager::renderTaskTrampoline(void* param) {
  auto* self = static_cast<ActivityManager*>(param);
  self->renderTaskLoop();
}

void ActivityManager::renderTaskLoop() {
  static UBaseType_t lastReportedStackHighWaterBytes = static_cast<UBaseType_t>(-1);
  while (true) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    // Move the notification into the in-flight state while holding the same
    // spinlock used by lifecycle admission. A new notification cannot be
    // lost between queued and in-flight, and readers of hasPendingRenderWork()
    // never observe an unowned render interval.
    taskENTER_CRITICAL(&activityManagerSpinlock);
    renderInFlight.store(true, std::memory_order_release);
    renderQueued.store(false, std::memory_order_release);
    taskEXIT_CRITICAL(&activityManagerSpinlock);

    // Acquire the lock before reading currentActivity to avoid a TOCTOU race
    // where the main task deletes the activity between the null-check and render().
    RenderLock lock;
    if (currentActivity) {
      HalPowerManager::Lock powerLock;  // Ensure we don't go into low-power mode while rendering
      bool notificationBackdropRestored = false;
      if (transientNotificationBackingValid) {
        if (transientNotificationBackingOwner == currentActivity.get() && transientNotificationBacking &&
            renderer.copyBufferToRegion(transientNotificationBackingRect.x, transientNotificationBackingRect.y,
                                        transientNotificationBackingRect.width,
                                        transientNotificationBackingRect.height,
                                        transientNotificationBacking.get(), transientNotificationBackingSize)) {
          notificationBackdropRestored = true;
          LOG_INF("NOTIFY", "stage=backdrop_restored activity=%.20s bytes=%u",
                  currentActivity->name.c_str(), static_cast<unsigned>(transientNotificationBackingSize));
        } else if (transientNotificationBackingOwner != currentActivity.get()) {
          // The new activity owns a different full-screen frame; its render
          // will replace the old notification region. Never copy old pixels
          // over that newer screen.
          transientNotificationBacking.reset();
          transientNotificationBackingSize = 0;
        }
        transientNotificationBackingValid = false;
        transientNotificationBackingOwner = nullptr;
      }
      // Each activity starts with UI text scaling enabled. The Folio shelf
      // activities explicitly disable it for their featured book and grid so
      // changing UI Scale cannot alter the bookshelf presentation.
      renderer.setUiScaleTextEnabled(true);
      const bool readerContext = currentActivity->isReaderActivity() ||
                                 std::any_of(stackActivities.begin(), stackActivities.end(), [](const auto& activity) {
                                   return activity && activity->isReaderActivity();
                                 });
      renderer.setDarkMode(ui_dark_mode_policy::darkModeForActivity(
          SETTINGS.uiDarkMode != 0, SETTINGS.readerDarkMode != 0, readerContext, currentActivity->name == "Sleep"));
      const bool modalOverlayBeforeRender = currentActivity->hasModalOverlay();
      const bool modalOverlayClosed = modalOverlayWasDisplayed && !modalOverlayBeforeRender;
      const uint32_t displayUpdateSequenceBeforeRender = renderer.getDisplayUpdateSequence();
#if NOOIR_HEAP_LIFETIME_TRACE
      const bool renderingHome = currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks";
      if (renderingHome) heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::HomeRender);
#endif
      currentActivity->render(std::move(lock));
#if NOOIR_HEAP_LIFETIME_TRACE
      if (renderingHome) heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::HomeActivity);
#endif
      if (currentActivity->isReaderActivity() || currentActivity->name == "RecentBooks") {
        const UBaseType_t stackHighWaterBytes = uxTaskGetStackHighWaterMark(nullptr);
        if (stackHighWaterBytes < lastReportedStackHighWaterBytes) {
          lastReportedStackHighWaterBytes = stackHighWaterBytes;
          LOG_INF("STACK", "activity=%.20s render_stack_high_water_bytes=%u", currentActivity->name.c_str(),
                  static_cast<unsigned>(stackHighWaterBytes));
        }
      }
#if NOOIR_SD_FONT_DIAGNOSTICS
      if (currentActivity->isReaderActivity()) {
        sdFontSystem.diagnosticCheckpoint("reader_first_render");
      } else if (currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks") {
        sdFontSystem.diagnosticCheckpoint("home_rendered");
      } else if (currentActivity->name == "FolioLibrary") {
        sdFontSystem.diagnosticCheckpoint("library_rendered");
      }
#endif
#if NOOIR_EPUB_DIAGNOSTICS
      if (!lifecycleFirstRenderRecorded) {
        lifecycleFirstRenderRecorded = true;
        EpubDiagnostics::phaseRecord("lifecycle_first_render");
      }
      if (!lifecycleFirstRefreshRecorded) {
        lifecycleFirstRefreshRecorded = true;
        EpubDiagnostics::phaseRecord("lifecycle_first_refresh");
      }
      if (!lifecycleFirstUsableRecorded &&
          (currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks" ||
           currentActivity->isReaderActivity())) {
        lifecycleFirstUsableRecorded = true;
        EpubDiagnostics::phaseRecord("lifecycle_first_usable", currentActivity->isReaderActivity() ? 2 : 1);
      }
#endif
      const bool modalOverlayActive = currentActivity->hasModalOverlay();
      modalOverlayWasDisplayed = modalOverlayActive;
#if FREEINK_CAP_BLE_HID_HOST
      char bluetoothNotification[sizeof(pendingBluetoothNotification)] = {};
      bool showBluetoothNotification = false;
      taskENTER_CRITICAL(&activityManagerSpinlock);
      if (hasBluetoothNotification &&
          TransientNotificationPolicy::canPaint(isReaderActivity(), modalOverlayActive)) {
        strncpy(visibleBluetoothNotification, pendingBluetoothNotification,
                sizeof(visibleBluetoothNotification) - 1);
        visibleBluetoothNotification[sizeof(visibleBluetoothNotification) - 1] = '\0';
        pendingBluetoothNotification[0] = '\0';
        hasBluetoothNotification = false;
        bluetoothNotificationVisible = visibleBluetoothNotification[0] != '\0';
        bluetoothNotificationShownAt = millis();
      }
      if (bluetoothNotificationVisible &&
          TransientNotificationPolicy::canPaint(isReaderActivity(), modalOverlayActive)) {
        if (millis() - bluetoothNotificationShownAt < BLUETOOTH_NOTIFICATION_DURATION_MS) {
          strncpy(bluetoothNotification, visibleBluetoothNotification, sizeof(bluetoothNotification) - 1);
          showBluetoothNotification = bluetoothNotification[0] != '\0';
        } else {
          bluetoothNotificationVisible = false;
          visibleBluetoothNotification[0] = '\0';
        }
      }
      taskEXIT_CRITICAL(&activityManagerSpinlock);
#endif
      char settingsNotification[sizeof(pendingSettingsNotification)] = {};
      bool showSettingsNotification = false;
      taskENTER_CRITICAL(&activityManagerSpinlock);
      if (hasSettingsNotification && TransientNotificationPolicy::canPaint(false, modalOverlayActive)) {
        strncpy(visibleSettingsNotification, pendingSettingsNotification, sizeof(visibleSettingsNotification) - 1);
        visibleSettingsNotification[sizeof(visibleSettingsNotification) - 1] = '\0';
        pendingSettingsNotification[0] = '\0';
        hasSettingsNotification = false;
        settingsNotificationVisible = visibleSettingsNotification[0] != '\0';
        settingsNotificationShownAt = millis();
      }
      if (settingsNotificationVisible && TransientNotificationPolicy::canPaint(false, modalOverlayActive)) {
        if (millis() - settingsNotificationShownAt < SETTINGS_NOTIFICATION_DURATION_MS) {
          strncpy(settingsNotification, visibleSettingsNotification, sizeof(settingsNotification) - 1);
          showSettingsNotification = settingsNotification[0] != '\0';
        } else {
          settingsNotificationVisible = false;
          visibleSettingsNotification[0] = '\0';
        }
      }
      taskEXIT_CRITICAL(&activityManagerSpinlock);

      bool showAnyNotification = showSettingsNotification;
#if FREEINK_CAP_BLE_HID_HOST
      showAnyNotification = showAnyNotification || showBluetoothNotification;
#endif
      if (showAnyNotification) {
        constexpr size_t kMaxTransientNotificationBackingBytes = 8 * 1024;
        Rect backingRect{};
        bool hasBackingRect = false;
        const auto includePopup = [&](const char* message) {
          if (!message || message[0] == '\0') return;
          const Rect bounds = GUI.popupPaintBounds(renderer, message);
          if (bounds.width <= 0 || bounds.height <= 0) return;
          if (!hasBackingRect) {
            backingRect = bounds;
            hasBackingRect = true;
          } else {
            const int left = std::min(backingRect.x, bounds.x);
            const int top = std::min(backingRect.y, bounds.y);
            const int right = std::max(backingRect.x + backingRect.width, bounds.x + bounds.width);
            const int bottom = std::max(backingRect.y + backingRect.height, bounds.y + bounds.height);
            backingRect = Rect{left, top, right - left, bottom - top};
          }
        };
#if FREEINK_CAP_BLE_HID_HOST
        if (showBluetoothNotification) includePopup(bluetoothNotification);
#endif
        // showAnyNotification is the OR of settings and optional BLE notices;
        // each child notice remains independently optional.
        // cppcheck-suppress identicalInnerCondition
        if (showSettingsNotification) includePopup(settingsNotification);
        const size_t needed = hasBackingRect
                                  ? renderer.getRegionByteSize(backingRect.x, backingRect.y,
                                                               backingRect.width, backingRect.height)
                                  : 0;
        bool backingReady = needed > 0 && needed <= kMaxTransientNotificationBackingBytes;
        if (backingReady && transientNotificationBackingSize < needed) {
          std::unique_ptr<uint8_t[]> replacement(new (std::nothrow) uint8_t[needed]);
          if (replacement) {
            transientNotificationBacking = std::move(replacement);
            transientNotificationBackingSize = needed;
          } else {
            backingReady = false;
          }
        }
        if (backingReady) {
          backingReady = renderer.copyRegionToBuffer(backingRect.x, backingRect.y,
                                                     backingRect.width, backingRect.height,
                                                     transientNotificationBacking.get(), needed);
        }
        if (backingReady) {
          transientNotificationBackingRect = backingRect;
          transientNotificationBackingOwner = currentActivity.get();
          transientNotificationBackingValid = true;
#if FREEINK_CAP_BLE_HID_HOST
          if (showBluetoothNotification) GUI.drawPopup(renderer, bluetoothNotification, true);
#endif
          // Settings and BLE notices can be independently visible here.
          // cppcheck-suppress identicalInnerCondition
          if (showSettingsNotification) GUI.drawPopup(renderer, settingsNotification, true);
        } else {
          // Dropping a toast is safer than painting un-restorable text over a
          // Home snapshot or modal frame when memory is unusually constrained.
          LOG_INF("NOTIFY", "stage=backdrop_unavailable bytes=%u activity=%.20s",
                  static_cast<unsigned>(needed), currentActivity->name.c_str());
        }
      } else {
        transientNotificationBacking.reset();
        transientNotificationBackingSize = 0;
        transientNotificationBackingOwner = nullptr;
        transientNotificationBackingValid = false;
      }
      // Some snapshot and queued-frame fast paths intentionally return without
      // a panel update. If a toast underlay was restored, submit that corrected
      // framebuffer once so the e-paper panel cannot keep the dismissed text.
      if (notificationBackdropRestored &&
          renderer.getDisplayUpdateSequence() == displayUpdateSequenceBeforeRender) {
        renderer.displayBuffer(HalDisplay::FAST_REFRESH);
        LOG_INF("NOTIFY", "stage=backdrop_refresh activity=%.20s", currentActivity->name.c_str());
      }
      if (modalOverlayClosed && renderer.getDisplayUpdateSequence() == displayUpdateSequenceBeforeRender) {
        renderer.displayBuffer(HalDisplay::FAST_REFRESH);
        LOG_INF("ACT", "stage=modal_close_refresh mode=fast activity=%.20s", currentActivity->name.c_str());
      }
    }
    // Notify any task blocked in requestUpdateAndWait() that the render is done.
    TaskHandle_t waiter = nullptr;
    taskENTER_CRITICAL(&activityManagerSpinlock);
    waiter = waitingTaskHandle;
    waitingTaskHandle = nullptr;
    renderInFlight.store(false, std::memory_order_release);
    taskEXIT_CRITICAL(&activityManagerSpinlock);
#if FREEINK_CAP_BLE_HID_HOST
    if (!bluetoothSettingsActivationFailed_.load(std::memory_order_acquire)) {
      bleinput::requestLifecycleReevaluation();
      // The failure can arrive between the first check and reevaluation. In
      // that case discard this stale signal; an explicit Retry clears the
      // latch before queuing its own lifecycle request.
      if (bluetoothSettingsActivationFailed_.load(std::memory_order_acquire)) {
        bleinput::clearReAdmissionPending();
        (void)bleinput::takeLifecycleReevaluation();
      }
    }
#else
    bleinput::requestLifecycleReevaluation();
#endif
    if (waiter) {
      xTaskNotify(waiter, 1, eIncrement);
    }
  }
}

void ActivityManager::loop() {
  bool settingsToastActive = false;
  unsigned long settingsToastShownAt = 0;
  taskENTER_CRITICAL(&activityManagerSpinlock);
  settingsToastActive = settingsNotificationVisible;
  settingsToastShownAt = settingsNotificationShownAt;
  taskEXIT_CRITICAL(&activityManagerSpinlock);
  if (settingsToastActive && millis() - settingsToastShownAt >= SETTINGS_NOTIFICATION_DURATION_MS) {
    bool dismissed = false;
    taskENTER_CRITICAL(&activityManagerSpinlock);
    if (settingsNotificationVisible && settingsNotificationShownAt == settingsToastShownAt) {
      settingsNotificationVisible = false;
      visibleSettingsNotification[0] = '\0';
      dismissed = true;
    }
    taskEXIT_CRITICAL(&activityManagerSpinlock);
    if (dismissed) requestUpdate();
  }
#if FREEINK_CAP_BLE_HID_HOST
  bool bluetoothToastActive = false;
  unsigned long bluetoothToastShownAt = 0;
  taskENTER_CRITICAL(&activityManagerSpinlock);
  bluetoothToastActive = bluetoothNotificationVisible;
  bluetoothToastShownAt = bluetoothNotificationShownAt;
  taskEXIT_CRITICAL(&activityManagerSpinlock);
  if (bluetoothToastActive) {
    const bool timedOut = millis() - bluetoothToastShownAt >= BLUETOOTH_NOTIFICATION_DURATION_MS;
    bool mappedButtonActive = mappedInput.wasAnyPressed() || mappedInput.wasAnyReleased();
    if (!mappedButtonActive) {
      for (uint8_t index = 0; index < MappedInputManager::kButtonCount; ++index) {
        if (mappedInput.isPressed(static_cast<MappedInputManager::Button>(index))) {
          mappedButtonActive = true;
          break;
        }
      }
    }
    if (timedOut || mappedButtonActive) {
      bool dismissed = false;
      taskENTER_CRITICAL(&activityManagerSpinlock);
      if (bluetoothNotificationVisible &&
          ((timedOut && bluetoothNotificationShownAt == bluetoothToastShownAt) || mappedButtonActive)) {
        bluetoothNotificationVisible = false;
        visibleBluetoothNotification[0] = '\0';
        dismissed = true;
      }
      taskEXIT_CRITICAL(&activityManagerSpinlock);
      // Queue the normal activity redraw so the popup disappears, then let the
      // same mapped input continue through the activity loop below.
      if (dismissed) requestUpdate();
    }
  }
#endif
  // A queued transition must not process more input or let the destination
  // allocate while the asynchronous BLE owner is still releasing NimBLE.
#if FREEINK_CAP_BLE_HID_HOST
  if (bleShutdownRequiredForPendingTransition() && (BleHid.isRunning() || bleinput::stopPending())) {
    const bool exitingReader = currentActivity && currentActivity->isReaderActivity() &&
                               (pendingAction == PendingAction::Replace || pendingAction == PendingAction::Pop);
    if (exitingReader) bleinput::clearReaderBleReturnPending();
    if (BleHid.isRunning() && !bleinput::stopPending()) {
      LOG_INF("BLELC", "stage=activity_transition_stop_request target=%.20s",
              pendingActivity ? pendingActivity->name.c_str() : (pendingSettingsConstruction ? "Settings" : "stack"));
      bleinput::stop();
    }
    return;
  }
#endif
  const bool sleepTransitionPending = pendingActivity && pendingActivity->name == "Sleep";
  if (suppressRestoredReaderInput && !sleepTransitionPending) {
    const auto button = [this](const MappedInputManager::Button input) {
      return mappedInput.isPressed(input) || mappedInput.wasReleased(input);
    };
    const bool closingInput = button(MappedInputManager::Button::Back) ||
                              button(MappedInputManager::Button::Confirm) ||
                              button(MappedInputManager::Button::Power) ||
                              button(MappedInputManager::Button::Left) ||
                              button(MappedInputManager::Button::Right) ||
                              button(MappedInputManager::Button::Up) ||
                              button(MappedInputManager::Button::Down);
    if (!closingInput) suppressRestoredReaderInput = false;
    return;
  }

#if FREEINK_CAP_BLE_HID_HOST
  uint8_t bleShortcut = 0xFF;
  if (mappedInput.takeBleShortcut(bleShortcut) && !sleepTransitionPending) {
    switch (bleShortcut) {
      case bleinput::mapping::kShortcutHome:
        goHome();
        break;
      case bleinput::mapping::kShortcutLibrary:
        if (prepareWebExclusiveExit()) goToFileBrowser();
        break;
      case bleinput::mapping::kShortcutRecent:
        goToRecentBooks();
        break;
      case bleinput::mapping::kShortcutClippings:
        goToClippings();
        break;
      default:
        if (currentActivity && bleinput::mapping::isReaderActionShortcut(bleShortcut)) {
          currentActivity->handleBleMappedAction(
              static_cast<uint8_t>(bleShortcut - bleinput::mapping::kReaderShortcutBase));
        }
        break;
    }
    return;
  }
#endif

  if (currentActivity && !sleepTransitionPending) {
    if (!currentActivity->isHomeActivity() && !currentActivity->hasModalOverlay() && mappedInput.wasHomeGesture()) {
      if (currentActivity->handleHomeGesture()) {
        return;
      }
      // Reader child menus and dialogs keep the reader's touch map active.
      // Let the active child own its gesture routing so a Home-edge swipe does
      // not escape a popup or drawer. The main Reader routes Home after its
      // own modal controls have had the first opportunity to consume input.
      if (!(mappedInput.isReaderMappingMode() && !currentActivity->isReaderActivity())) {
        goHome();
        return;
      }
    }

    // Note: do not hold a lock here, the loop() method must be responsible for acquire one if needed
    currentActivity->loop();
  }

  while (pendingAction != PendingAction::None) {
#if FREEINK_CAP_BLE_HID_HOST
    if (bleShutdownRequiredForPendingTransition() && (BleHid.isRunning() || bleinput::stopPending())) {
      const bool exitingReader = currentActivity && currentActivity->isReaderActivity() &&
                                 (pendingAction == PendingAction::Replace || pendingAction == PendingAction::Pop);
      if (exitingReader) bleinput::clearReaderBleReturnPending();
      if (BleHid.isRunning() && !bleinput::stopPending()) {
        LOG_INF("BLELC", "stage=activity_transition_stop_request target=%.20s",
                pendingActivity ? pendingActivity->name.c_str() : (pendingSettingsConstruction ? "Settings" : "stack"));
        bleinput::stop();
      }
      return;
    }
#endif
    if (pendingAction == PendingAction::Pop) {
      RenderLock lock;

      if (!currentActivity) {
        // Should never happen in practice
        LOG_ERR("ACT", "Pop set but currentActivity is null; ignoring pop request");
        pendingAction = PendingAction::None;
        continue;
      }

      const bool readingStatsActivity = currentActivity->name == "ReadingStats" || currentActivity->name == "ReadingCalendar";
      ActivityResult pendingResult = std::move(currentActivity->result);

      // Destroy the current activity
      if (!exitActivity(lock)) {
        currentActivity->result = std::move(pendingResult);
        lock.unlock();
        if (currentActivity->isReaderActivity()) bleinput::clearReaderBleReturnPending();
        if (!bleinput::stopPending()) bleinput::stop();
        return;
      }
      pendingAction = PendingAction::None;

      if (stackActivities.empty()) {
        LOG_DBG("ACT", "No more activities on stack, going home");
        lock.unlock();  // goHome may acquire its own lock
        goHome();
        continue;  // Will launch goHome immediately

      } else {
        currentActivity = std::move(stackActivities.back());
        stackActivities.pop_back();
        bleinput::clearNoDeviceTimeoutSuppression();
        LOG_DBG("ACT", "Popped from activity stack, new size = %zu", stackActivities.size());
        if (currentActivity->isReaderActivity()) suppressRestoredReaderInput = true;
        bool lockReleasedForHandler = false;
        // Handle result if necessary
        if (currentActivity->resultHandler) {
          LOG_DBG("ACT", "Handling result for popped activity");

          // Move it here to avoid the case where handler calling another startActivityForResult()
          auto handler = std::move(currentActivity->resultHandler);
          currentActivity->resultHandler = nullptr;
          lock.unlock();  // Handler may acquire its own lock
          lockReleasedForHandler = true;
          handler(pendingResult);
        }

        // Request an update to ensure the popped activity gets re-rendered
        if (pendingAction == PendingAction::None) {
          if (currentActivity && currentActivity->name == "RecentBooks") {
            auto* recentBooks = static_cast<RecentBooksActivity*>(currentActivity.get());
            if (lockReleasedForHandler) {
              RenderLock restoreLock;
              if (readingStatsActivity) {
                recentBooks->restoreTransientStateAfterReadingStats();
              } else {
                recentBooks->restoreRecentBooksViewAfterChild(true);
              }
            } else {
              if (readingStatsActivity) {
                recentBooks->restoreTransientStateAfterReadingStats();
              } else {
                recentBooks->restoreRecentBooksViewAfterChild(true);
              }
            }
          }
          bleinput::requestLifecycleReevaluation();
          requestUpdate();
          if (readingStatsActivity && currentActivity && currentActivity->name == "RecentBooks") {
            LOG_INF("RSDIAG", "stage=parent_redraw_requested free=%u largest=%u",
                    static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
          }
        }

        // Handler may request another pending action, we will handle it in the next loop iteration
        continue;
      }

    } else if (pendingActivity || pendingSettingsConstruction) {
      const bool constructSettingsAfterExit = pendingSettingsConstruction;
#if FREEINK_CAP_BLE_HID_HOST
      if (constructSettingsAfterExit && BleHid.isRunning()) {
        bleinput::clearReaderBleReturnPending();
        bleinput::stop();
      }
#endif
      const bool webActivityOnStack = std::any_of(stackActivities.begin(), stackActivities.end(), [](const auto& activity) {
        return activity && activity->name == "CrossPointWebServer";
      });
      const bool leavingWebExclusive = pendingAction == PendingAction::Replace &&
                                       ((currentActivity && currentActivity->name == "CrossPointWebServer") ||
                                        webActivityOnStack);
      const bool recentBooksToReader = currentActivity && pendingActivity && currentActivity->name == "RecentBooks" &&
                                       pendingActivity->name == "Reader" && pendingAction == PendingAction::Replace;
      const bool recentBooksToReadingStats = currentActivity && pendingActivity &&
                                             currentActivity->name == "RecentBooks" &&
                                             (pendingActivity->name == "ReadingStats" ||
                                              pendingActivity->name == "ReadingCalendar") &&
                                             pendingAction == PendingAction::Push;
      const bool recentBooksToChild = currentActivity && currentActivity->name == "RecentBooks" &&
                                      pendingAction == PendingAction::Push;
      const bool readerShellToConcrete = currentActivity && pendingActivity && currentActivity->name == "Reader" &&
                                         pendingActivity->name == "EpubReader" && pendingAction == PendingAction::Replace;
#if NOOIR_READER_TRANSITION_DIAGNOSTICS
      const bool readerShellToConcreteReader = currentActivity && pendingActivity && currentActivity->name == "Reader" &&
                                               pendingActivity->isReaderActivity() &&
                                               pendingActivity->name != "Reader" &&
                                               pendingAction == PendingAction::Replace;
#endif
#if FREEINK_CAP_BLE_HID_HOST
      if (recentBooksToReader) logActivityHeapShape("reader_transition_before_recentbooks_exit");
      if (readerShellToConcrete) logActivityHeapShape("reader_transition_before_reader_shell_exit");
#endif
#if NOOIR_READER_TRANSITION_DIAGNOSTICS
      if (readerShellToConcreteReader) {
        NOOIR_READER_MEMORY_CHECKPOINT("reader_shell_exit_begin", "Reader activity shell");
      }
#endif
      // Current activity has requested a new activity to be launched
      RenderLock lock;
      const size_t webExitBeforeFree = leavingWebExclusive ? ESP.getFreeHeap() : 0;
      const size_t webExitBeforeLargest = leavingWebExclusive ? ESP.getMaxAllocHeap() : 0;

      if (recentBooksToReadingStats) {
        static_cast<RecentBooksActivity*>(currentActivity.get())->releaseTransientStateForReadingStats();
      } else if (recentBooksToChild) {
        static_cast<RecentBooksActivity*>(currentActivity.get())->releaseRecentBooksViewForChild();
      }

      if (pendingAction == PendingAction::Replace) {
        // Destroy the current activity
        if (!exitActivity(lock)) {
          lock.unlock();
          if (currentActivity && currentActivity->isReaderActivity()) bleinput::clearReaderBleReturnPending();
          if (!bleinput::stopPending()) bleinput::stop();
          return;
        }
        // Clear the stack
        while (!stackActivities.empty()) {
          stackActivities.back()->onExit();
          stackActivities.pop_back();
        }
      } else if (pendingAction == PendingAction::Push) {
        // Move current activity to stack
        stackActivities.push_back(std::move(currentActivity));
        LOG_DBG("ACT", "Pushed to activity stack, new size = %zu", stackActivities.size());
      }
      if (constructSettingsAfterExit) {
        LOG_INF("SETDIAG", "stage=before_settings_construction free=%u largest=%u",
                ESP.getFreeHeap(), ESP.getMaxAllocHeap());
        pendingSettingsConstruction = false;
        pendingActivity =
            std::make_unique<SettingsActivity>(renderer, mappedInput, nullptr, resourceInstallContextProvider_);
        LOG_INF("SETDIAG", "stage=after_settings_construction free=%u largest=%u",
                ESP.getFreeHeap(), ESP.getMaxAllocHeap());
      }
      if (leavingWebExclusive) {
        LOG_INF("WEBMEM", "owner=web_activity_and_child_stack free=%u->%u largest=%u->%u",
                static_cast<unsigned>(webExitBeforeFree), static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(webExitBeforeLargest), static_cast<unsigned>(ESP.getMaxAllocHeap()));
        LOG_INF("WEBMEM", "stage=exclusive_exit_clean free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(ESP.getMaxAllocHeap()));
      }
#if FREEINK_CAP_BLE_HID_HOST
      if (recentBooksToReader) logActivityHeapShape("reader_transition_after_recentbooks_destroyed");
      if (readerShellToConcrete) logActivityHeapShape("reader_transition_after_reader_shell_destroyed");
#endif
#if NOOIR_READER_TRANSITION_DIAGNOSTICS
      if (readerShellToConcreteReader) {
        NOOIR_READER_MEMORY_CHECKPOINT("reader_shell_destroyed", "Reader activity shell");
      }
#endif
      pendingAction = PendingAction::None;
      currentActivity = std::move(pendingActivity);
      bleinput::clearNoDeviceTimeoutSuppression();
#if NOOIR_HEAP_LIFETIME_TRACE
      if (currentActivity && (currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks")) {
        heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::HomeActivity);
        heap_lifetime_trace::checkpoint("home_after_old_activity_destroy");
      } else if (currentActivity && (currentActivity->name == "Reader" || currentActivity->isReaderActivity())) {
        heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::ReaderEntry);
      } else if (currentActivity && currentActivity->name == "Sleep") {
        heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::SleepCleanup);
      }
#endif
      // These screens do not use the SD-backed UI font and may need the heap
      // immediately. Release its complete asset set while the transition lock
      // is still held, before the activity's onEnter() starts its own work.
      // Sleep and Web perform their own logged teardown boundaries.
      if (isSdIndependentUiActivityName(currentActivity->name) && currentActivity->name != "Sleep") {
        sdFontSystem.releaseInterfaceFontCaches();
      }

      lock.unlock();  // onEnter may acquire its own lock
#if FREEINK_CAP_BLE_HID_HOST
      if (recentBooksToReader) logActivityHeapShape("reader_transition_before_reader_activity_enter");
      if (readerShellToConcrete) logActivityHeapShape("reader_transition_before_epub_reader_enter");
#endif
      if (currentActivity->name == "Sleep") {
        LOG_INF("SLEEP", "sleep_quiesce_complete section_stopped free=%u largest=%u",
                static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
        EpubDiagnostics::phaseRecord("sleep_section_stopped");
      }
#if FREEINK_CAP_BLE_HID_HOST
      // Keep an established host connected across ordinary navigation. Yield
      // only for activities that declare a real memory-sensitive phase (for
      // example, opening a book or building an EPUB section).
      const bool bleRunning = BleHid.isRunning();
      if (bleinput::activityTransitionNeedsBleSuspension(bleRunning, currentActivity->bluetoothResourceSensitive())) {
        bleinput::recordDiagnosticEvent("resource_stop activity=%.20s", currentActivity->name.c_str());
        if (currentActivity->isReaderActivity()) {
          bleinput::stopForReaderResourcePressure();
        } else {
          bleinput::clearReaderBleReturnPending();
          bleinput::stop();
        }
      }
#endif
#if NOOIR_READER_TRANSITION_DIAGNOSTICS
      if (readerShellToConcreteReader) {
        NOOIR_READER_MEMORY_CHECKPOINT("concrete_reader_pre_onEnter", currentActivity->name.c_str());
      }
#endif
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_BLE_IINE_TOUCH_GESTURES
      if (bleinput::bluetoothEnabled() && currentActivity &&
          (currentActivity->isReaderActivity() || currentActivity->name == "Reader"))
        bleinput::clearPendingIineGesture();
#endif
      currentActivity->onEnter();
#if NOOIR_HEAP_LIFETIME_TRACE
      if (currentActivity && (currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks")) {
        heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::HomeActivity);
        heap_lifetime_trace::checkpoint("home_activity_enter_complete");
      }
#endif
#if FREEINK_CAP_BLE_HID_HOST
      if (leavingWebExclusive) {
        // CrossPointWebServerActivity has already torn down HTTP, WebSocket,
        // discovery, mDNS, and Wi-Fi. Re-enable normal BLE admission only
        // after the replacement UI has been constructed and entered.
        bleinput::setWebExclusive(false);
        bleinput::requestLifecycleReevaluation();
        LOG_INF("WEBMEM", "stage=exclusive_exit_ready free=%u largest=%u activity=%.20s",
                static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()),
                currentActivity ? currentActivity->name.c_str() : "none");
      }
#endif
#if FREEINK_CAP_BLE_HID_HOST
      if (recentBooksToReader) logActivityHeapShape("reader_transition_after_reader_activity_enter");
      if (readerShellToConcrete) logActivityHeapShape("reader_transition_after_epub_reader_enter");
#endif
#if NOOIR_READER_TRANSITION_DIAGNOSTICS
      if (readerShellToConcreteReader) {
        NOOIR_READER_MEMORY_CHECKPOINT("concrete_reader_post_onEnter", currentActivity->name.c_str());
      }
#endif
      bleinput::requestLifecycleReevaluation();
#if NOOIR_EPUB_DIAGNOSTICS
      if (!lifecycleHomeConstructionRecorded &&
          (currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks")) {
        lifecycleHomeConstructionRecorded = true;
        EpubDiagnostics::phaseRecord("boot_home_construct");
      }
#endif

      // onEnter may request another pending action, we will handle it in the next loop iteration
      continue;
    }
  }

  // Keep optional interface-font I/O out of the render task and out of the
  // input path above. One bounded .cpfont metadata file is processed per main
  // loop pass; built-in UI remains active until all three sizes finish.
  if (currentActivity) {
    const bool webExclusiveActivityActive = currentActivity->name == "CrossPointWebServer" ||
        std::any_of(stackActivities.begin(), stackActivities.end(), [](const auto& activity) {
          return activity && activity->name == "CrossPointWebServer";
        });
    const bool sdIndependentScreen = isSdIndependentUiActivityName(currentActivity->name);
    const bool readerActivityActive = isReaderActivity();
    bool bluetoothOwnsHeap = bleinput::reAdmissionPending();
#if FREEINK_CAP_BLE_HID_HOST
    bluetoothOwnsHeap = bluetoothOwnsHeap || BleHid.isRunning();
#endif
    // Heavy activities unload custom interface fonts. Do not reload while a
    // Reader is current or on the activity stack, Web owns the heap, an
    // independent recovery/sleep screen is active, or BLE admission is
    // pending/active. A light activity will lazily restore the saved choice.
    if (InterfaceFontSelection::mayLoadUiFontsNow(readerActivityActive, webExclusiveActivityActive,
                                                  sdIndependentScreen, bluetoothOwnsHeap)) {
      // UI font load steps register/replace renderer families. Serialize them
      // with render use just like the lifecycle teardown path.
      RenderLock uiFontLock;
      sdFontSystem.ensureUiLoaded(renderer);
      if (sdFontSystem.progressUiLoad(renderer)) requestUpdate();
    }
  }

  if (requestedUpdate.load(std::memory_order_acquire)) {
    // Consume the deferred request and publish queued state together under
    // the same lock so lifecycle admission cannot observe a false-idle gap.
    queueRenderNotification();
  }
}

bool ActivityManager::exitActivity(const RenderLock& lock) {
  // Note: lock must be held by the caller
#if FREEINK_CAP_BLE_HID_HOST
  if (currentActivity && (currentActivity->isReaderActivity() || currentActivity->bluetoothResourceSensitive()) &&
      (BleHid.isRunning() || bleinput::stopPending())) {
    LOG_ERR("BLELC", "stage=activity_exit_refused activity=%.20s host_running=%u stop_pending=%u",
            currentActivity->name.c_str(), BleHid.isRunning() ? 1U : 0U,
            bleinput::stopPending() ? 1U : 0U);
    return false;
  }
#endif
  if (currentActivity) {
    const bool readerActivity = currentActivity->isReaderActivity();
    const bool readingStatsActivity = currentActivity->name == "ReadingStats" || currentActivity->name == "ReadingCalendar";
    const bool epubReaderActivity = currentActivity->name == "EpubReader";
    const bool wifiSelectionActivity = currentActivity->name == "WifiSelection";
#if NOOIR_HEAP_LIFETIME_TRACE
    const bool homeActivity = currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks";
    const bool readerActivityForTrace = currentActivity->name == "Reader" || currentActivity->isReaderActivity();
    if (homeActivity) {
      heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::HomeDestroy);
      heap_lifetime_trace::checkpoint("home_destroy_begin");
    } else if (readerActivityForTrace) {
      heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::ReaderExit);
      heap_lifetime_trace::checkpoint("reader_destroy_begin");
    }
#endif
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_BLE_IINE_TOUCH_GESTURES
    if (bleinput::bluetoothEnabled() && readerActivity) bleinput::clearPendingIineGesture();
#endif
    currentActivity->onExit();
    transientNotificationBacking.reset();
    transientNotificationBackingSize = 0;
    transientNotificationBackingOwner = nullptr;
    transientNotificationBackingValid = false;
    currentActivity.reset();
#if NOOIR_HEAP_LIFETIME_TRACE
    if (homeActivity) heap_lifetime_trace::checkpoint("home_destroy_complete");
    if (readerActivityForTrace) heap_lifetime_trace::checkpoint("reader_destroy_complete");
#endif
    if (readingStatsActivity) {
      LOG_INF("RSDIAG", "stage=child_destroyed free=%u largest=%u",
              static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
    }
#if FREEINK_CAP_BLE_HID_HOST
    if (epubReaderActivity) {
      LOG_INF("MEM", "reader_exit stage=activity_destroyed free=%u max=%u",
              static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
      logActivityHeapShape("after_activity_destroyed");
    }
    if (wifiSelectionActivity) {
      LOG_INF("WIFI", "selection_destroyed free=%u largest=%u",
              static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
    }
#endif
#if NOOIR_EPUB_DIAGNOSTICS
    if (readerActivity) EpubDiagnostics::phaseRecord("reader_exit_activity_destroyed");
#endif
    bleinput::requestLifecycleReevaluation();
  }
  return true;
}

void ActivityManager::replaceActivity(std::unique_ptr<Activity>&& newActivity) {
  pendingSettingsConstruction = false;
#if NOOIR_HEAP_LIFETIME_TRACE
  if (newActivity && (newActivity->isHomeActivity() || newActivity->name == "RecentBooks")) {
    // Start only once, before Home onEnter/render allocations. The diagnostic
    // capture then spans Reader and sleep transitions without resetting owners.
    heap_lifetime_trace::start();
    heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::HomeActivity);
    heap_lifetime_trace::checkpoint("home_before_activity_enter");
  }
#endif
  // Note: no lock here, this is usually called by loop() and we may run into deadlock
  if (currentActivity) {
    const bool recentBooksToReader = currentActivity->name == "RecentBooks" && newActivity && newActivity->name == "Reader";
#if FREEINK_CAP_BLE_HID_HOST
    if (recentBooksToReader) logActivityHeapShape("reader_transition_requested_reader_shell_pending");
#endif
    // Defer launch if we're currently in an activity, to avoid deleting the current activity
    // leading to the "delete this" problem
    pendingActivity = std::move(newActivity);
    pendingAction = PendingAction::Replace;
  } else {
    if (BleHid.isRunning() && newActivity &&
        (newActivity->isReaderActivity() || newActivity->bluetoothResourceSensitive() ||
         newActivity->name == "Sleep" || newActivity->name == "CrossPointWebServer")) {
      // Even the initial launch path must defer resource-sensitive onEnter()
      // until the asynchronous host teardown has been acknowledged.
      pendingActivity = std::move(newActivity);
      pendingAction = PendingAction::Replace;
      return;
    }
    // No current activity, safe to launch immediately
    currentActivity = std::move(newActivity);
    bleinput::clearNoDeviceTimeoutSuppression();
#if FREEINK_CAP_BLE_HID_HOST
    if (bleinput::activityTransitionNeedsBleSuspension(BleHid.isRunning(),
                                                       currentActivity->bluetoothResourceSensitive())) {
      bleinput::recordDiagnosticEvent("resource_stop activity=%.20s", currentActivity->name.c_str());
      if (currentActivity->isReaderActivity()) {
        bleinput::stopForReaderResourcePressure();
      } else {
        bleinput::clearReaderBleReturnPending();
        bleinput::stop();
      }
    }
#endif
#if NOOIR_HEAP_LIFETIME_TRACE
    if (currentActivity->name == "Reader" || currentActivity->isReaderActivity()) {
      heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::ReaderEntry);
    } else if (currentActivity->name == "Sleep") {
      heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::SleepCleanup);
    }
#endif
#if FREEINK_CAP_BLE_HID_HOST && NOOIR_BLE_IINE_TOUCH_GESTURES
    if (bleinput::bluetoothEnabled() && currentActivity &&
        (currentActivity->isReaderActivity() || currentActivity->name == "Reader"))
      bleinput::clearPendingIineGesture();
#endif
    currentActivity->onEnter();
#if NOOIR_HEAP_LIFETIME_TRACE
    if (currentActivity && (currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks")) {
      heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::HomeActivity);
      heap_lifetime_trace::checkpoint("home_activity_enter_complete");
    }
#endif
    bleinput::requestLifecycleReevaluation();
#if NOOIR_EPUB_DIAGNOSTICS
    if (!lifecycleHomeConstructionRecorded &&
        (currentActivity->isHomeActivity() || currentActivity->name == "RecentBooks")) {
      lifecycleHomeConstructionRecorded = true;
      EpubDiagnostics::phaseRecord("boot_home_construct");
    }
#endif
  }
}

void ActivityManager::goToFileTransfer() {
  bleinput::setWebExclusive(true);
  replaceActivity(std::make_unique<CrossPointWebServerActivity>(renderer, mappedInput));
}

void ActivityManager::goToSettings() {
  if (currentActivity) {
    pendingActivity.reset();
    pendingSettingsConstruction = true;
    pendingAction = PendingAction::Replace;
    return;
  }
#if FREEINK_CAP_BLE_HID_HOST
  if (BleHid.isRunning()) bleinput::stop();
#endif
  replaceActivity(std::make_unique<SettingsActivity>(renderer, mappedInput, nullptr, resourceInstallContextProvider_));
}

void ActivityManager::goToFileBrowser(std::string path) {
  if (GUI.usesGraphicalLibrary()) {
    replaceActivity(std::make_unique<FolioLibraryActivity>(renderer, mappedInput, path.empty() ? "/" : std::move(path)));
    return;
  }
  replaceActivity(std::make_unique<FileBrowserActivity>(renderer, mappedInput, std::move(path)));
}

void ActivityManager::goToFolioShelf(const uint8_t tab) {
  if (!prepareWebExclusiveExit()) return;
  replaceActivity(std::make_unique<RecentBooksActivity>(renderer, mappedInput, tab));
}

void ActivityManager::goToRecentBooks() {
  if (!prepareWebExclusiveExit()) return;
  replaceActivity(std::make_unique<RecentBooksActivity>(renderer, mappedInput));
}

void ActivityManager::goToClippings() {
  if (!prepareWebExclusiveExit()) return;
  replaceActivity(std::make_unique<EpubReaderClippingListActivity>(renderer, mappedInput, "", "All books", true));
}

void ActivityManager::goToReadingStats() {
  replaceActivity(std::make_unique<ReadingStatsActivity>(renderer, mappedInput));
}

void ActivityManager::goToToDoList() {
  replaceActivity(std::make_unique<ToDoListActivity>(renderer, mappedInput));
}

void ActivityManager::goToBrowser() {
  const auto& servers = OPDS_STORE.getServers();
  // Skip the server picker when there's only one server configured
  if (servers.size() == 1) {
    replaceActivity(std::make_unique<OpdsBookBrowserActivity>(renderer, mappedInput, servers[0]));
  } else {
    replaceActivity(std::make_unique<OpdsServerListActivity>(renderer, mappedInput, true));
  }
}

void ActivityManager::goToReader(std::string path) { goToReader(std::move(path), defaultReaderFontDeviceAdapter); }

void ActivityManager::goToReader(std::string path,
                                 const epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter) {
  logCbzPath("activity-manager-go-to-reader", path);
  replaceActivity(std::make_unique<ReaderActivity>(renderer, mappedInput, std::move(path), publisherFontDeviceAdapter));
}

void ActivityManager::goToReaderAtBookmark(std::string path, ProgressChangeResult bookmark) {
  goToReaderAtBookmark(std::move(path), std::move(bookmark), defaultReaderFontDeviceAdapter);
}

void ActivityManager::goToReaderAtBookmark(
    std::string path, ProgressChangeResult bookmark,
    const epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter) {
  logCbzPath("activity-manager-go-to-reader-bookmark", path);
  replaceActivity(std::make_unique<ReaderActivity>(renderer, mappedInput, std::move(path), std::move(bookmark),
                                                   publisherFontDeviceAdapter));
}

void ActivityManager::goToSleep(bool fromTimeout) {
  replaceActivity(std::make_unique<SleepActivity>(renderer, mappedInput, fromTimeout));
  loop();  // Important: sleep screen must be rendered immediately, the caller will go to sleep right after this returns
}

void ActivityManager::goToBoot() { replaceActivity(std::make_unique<BootActivity>(renderer, mappedInput)); }

void ActivityManager::goToFullScreenMessage(std::string message, EpdFontFamily::Style style) {
  replaceActivity(std::make_unique<FullScreenMessageActivity>(renderer, mappedInput, std::move(message), style));
}

void ActivityManager::goHome(HomeMenuItem initialMenuItem) {
  // Web/Wi-Fi owns the heap until its complete teardown. Do this before the
  // replacement RecentBooks/Home activity is constructed; its persistent
  // library reconstruction then runs only after the exclusive session ends.
  if (!prepareWebExclusiveExit()) return;
  if (GUI.usesBookshelfHome()) {
    replaceActivity(std::make_unique<RecentBooksActivity>(renderer, mappedInput));
    return;
  }
  if (initialMenuItem == HomeMenuItem::NONE && currentActivity) {
    const auto& activityName = currentActivity->name;
    if (activityName == "FileBrowser") {
      initialMenuItem = HomeMenuItem::FILE_BROWSER;
    } else if (activityName == "RecentBooks") {
      initialMenuItem = HomeMenuItem::RECENTS;
    } else if (activityName == "OpdsBookBrowser") {
      initialMenuItem = HomeMenuItem::OPDS_BROWSER;
    } else if (activityName == "CrossPointWebServer") {
      initialMenuItem = HomeMenuItem::FILE_TRANSFER;
    } else if (activityName == "Settings") {
      initialMenuItem = HomeMenuItem::SETTINGS_MENU;
    }
  }
  replaceActivity(std::make_unique<HomeActivity>(renderer, mappedInput, initialMenuItem));
}

bool ActivityManager::prepareWebExclusiveExit() {
  CrossPointWebServerActivity* webActivity = nullptr;
  if (currentActivity && currentActivity->name == "CrossPointWebServer") {
    webActivity = static_cast<CrossPointWebServerActivity*>(currentActivity.get());
  }
  if (!webActivity) {
    for (auto it = stackActivities.rbegin(); it != stackActivities.rend(); ++it) {
      if (*it && (*it)->name == "CrossPointWebServer") {
        webActivity = static_cast<CrossPointWebServerActivity*>(it->get());
        break;
      }
    }
  }
  if (!webActivity) return true;

  const bool released = webActivity->prepareForExit();
  if (!released) {
    LOG_ERR("WEBMEM", "stage=exclusive_exit_blocked free=%u largest=%u",
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  }
  return released;
}
void ActivityManager::goToCrashReport() { replaceActivity(std::make_unique<CrashActivity>(renderer, mappedInput)); }

void ActivityManager::pushActivity(std::unique_ptr<Activity>&& activity) {
  pendingSettingsConstruction = false;
  if (pendingActivity) {
    // Should never happen in practice
    LOG_ERR("ACT", "pendingActivity while pushActivity is not expected");
    pendingActivity.reset();
  }
  pendingActivity = std::move(activity);
  pendingAction = PendingAction::Push;
}

void ActivityManager::popActivity() {
  pendingSettingsConstruction = false;
  if (pendingActivity) {
    // Should never happen in practice
    LOG_ERR("ACT", "pendingActivity while popActivity is not expected");
    pendingActivity.reset();
  }
  pendingAction = PendingAction::Pop;
}

bool ActivityManager::preventAutoSleep() const { return currentActivity && currentActivity->preventAutoSleep(); }

void ActivityManager::requestSleep() { sleepRequested = true; }

bool ActivityManager::consumeSleepRequest() {
  const bool requested = sleepRequested;
  sleepRequested = false;
  return requested;
}

bool ActivityManager::isReaderActivity() const {
  return std::any_of(stackActivities.begin(), stackActivities.end(),
                     [](const auto& activity) { return activity->isReaderActivity(); }) ||
         (currentActivity && currentActivity->isReaderActivity());
}

bool ActivityManager::isCurrentReaderActivity() const {
  return currentActivity && currentActivity->isReaderActivity();
}

const char* ActivityManager::currentActivityName() const {
  return currentActivity ? currentActivity->name.c_str() : "none";
}

bool ActivityManager::bluetoothShouldBeActive() const {
  return currentActivity && currentActivity->acceptsBluetoothInput();
}

bool ActivityManager::bleShutdownRequiredForPendingTransition() const {
  if (pendingSettingsConstruction) return true;
  const auto requiresStoppedHost = [](const Activity* activity) {
    return activity && (activity->isReaderActivity() || activity->bluetoothResourceSensitive() ||
                        activity->name == "Sleep" || activity->name == "CrossPointWebServer");
  };
  const bool outgoingResourceOwner = requiresStoppedHost(currentActivity.get()) ||
                                     std::any_of(stackActivities.begin(), stackActivities.end(),
                                                 [&requiresStoppedHost](const auto& activity) {
                                                   return requiresStoppedHost(activity.get());
                                                 });
  if (pendingAction == PendingAction::Replace) {
    return outgoingResourceOwner || requiresStoppedHost(pendingActivity.get());
  }
  if (pendingAction == PendingAction::Push) {
    return requiresStoppedHost(currentActivity.get()) || requiresStoppedHost(pendingActivity.get());
  }
  if (pendingAction == PendingAction::Pop) {
    return requiresStoppedHost(currentActivity.get()) ||
           (!stackActivities.empty() && requiresStoppedHost(stackActivities.back().get()));
  }
  return false;
}

bool ActivityManager::bluetoothResourceSensitive() const {
  if (currentActivity && currentActivity->bluetoothResourceSensitive()) return true;
  // BluetoothSettings is an explicit, lightweight BLE control surface. Its
  // parent Settings activity remains on the stack while the child is shown,
  // but that parent must not keep a user-requested BLE start blocked until the
  // user navigates Home.
  if (currentActivity && currentActivity->name == "BluetoothSettings") {
    return std::any_of(stackActivities.begin(), stackActivities.end(), [](const auto& activity) {
      // Settings is the lightweight parent that remains underneath this
      // child. A Reader (or another genuinely sensitive parent) still wins.
      return activity->name != "Settings" && activity->bluetoothResourceSensitive();
    });
  }
  return std::any_of(stackActivities.begin(), stackActivities.end(),
                     [](const auto& activity) { return activity->bluetoothResourceSensitive(); });
}

bool ActivityManager::bluetoothRenderSafe() const {
  return currentActivity && currentActivity->bluetoothRenderSafe();
}

void ActivityManager::notifyBluetoothAdmission() {
  if (currentActivity && currentActivity->name == "Settings") {
    static_cast<SettingsActivity*>(currentActivity.get())->markBluetoothAdmitted();
  }
}

void ActivityManager::notifyBluetoothActivationResult(const bool started) {
  if (currentActivity && currentActivity->name == "BluetoothSettings") {
    static_cast<BluetoothSettingsActivity*>(currentActivity.get())->onBluetoothActivationResult(started);
  }
}

void ActivityManager::setBluetoothSettingsActivationFailed(const bool failed) {
#if FREEINK_CAP_BLE_HID_HOST
  bluetoothSettingsActivationFailed_.store(failed, std::memory_order_release);
#else
  (void)failed;
#endif
}

bool ActivityManager::bluetoothSettingsActivationFailed() const {
#if FREEINK_CAP_BLE_HID_HOST
  return bluetoothSettingsActivationFailed_.load(std::memory_order_acquire);
#else
  return false;
#endif
}

bool ActivityManager::hasPendingRenderWork() const {
  taskENTER_CRITICAL(&activityManagerSpinlock);
  const bool pending = requestedUpdate.load(std::memory_order_acquire) ||
                       renderQueued.load(std::memory_order_acquire) ||
                       renderInFlight.load(std::memory_order_acquire);
  taskEXIT_CRITICAL(&activityManagerSpinlock);
  return pending;
}

void ActivityManager::postBluetoothNotification(const char* message) {
#if FREEINK_CAP_BLE_HID_HOST
  if (!message || !message[0]) return;
  taskENTER_CRITICAL(&activityManagerSpinlock);
  strncpy(pendingBluetoothNotification, message, sizeof(pendingBluetoothNotification) - 1);
  pendingBluetoothNotification[sizeof(pendingBluetoothNotification) - 1] = '\0';
  hasBluetoothNotification = true;
  taskEXIT_CRITICAL(&activityManagerSpinlock);
  if (!isReaderActivity()) requestUpdate();
#else
  (void)message;
#endif
}

void ActivityManager::postSettingsRecoveryNotification(const char* message) {
  if (!message || !message[0]) return;
  taskENTER_CRITICAL(&activityManagerSpinlock);
  strncpy(pendingSettingsNotification, message, sizeof(pendingSettingsNotification) - 1);
  pendingSettingsNotification[sizeof(pendingSettingsNotification) - 1] = '\0';
  hasSettingsNotification = true;
  taskEXIT_CRITICAL(&activityManagerSpinlock);
  requestUpdate();
}

bool ActivityManager::skipLoopDelay() const { return currentActivity && currentActivity->skipLoopDelay(); }

ScreenshotInfo ActivityManager::getScreenshotInfo() const {
  if (currentActivity) {
    return currentActivity->getScreenshotInfo();
  }
  return {};
}

void ActivityManager::requestUpdate(bool immediate) {
  if (immediate) {
    queueRenderNotification();
  } else {
    // Deferring the update until current loop is finished
    // This is to avoid multiple updates being requested in the same loop
    requestedUpdate = true;
  }
}

void ActivityManager::queueRenderNotification() {
  TaskHandle_t taskToNotify = nullptr;
  taskENTER_CRITICAL(&activityManagerSpinlock);
  if (renderTaskHandle) {
    taskToNotify = renderTaskHandle;
    requestedUpdate.exchange(false, std::memory_order_acq_rel);
    // Publish queued state before handing the notification to the render task.
    renderQueued.store(true, std::memory_order_release);
  }
  taskEXIT_CRITICAL(&activityManagerSpinlock);

  // FreeRTOS notification may enter its own critical section and wake a task.
  // Keep it outside this application spinlock to avoid nesting scheduler locks.
  if (taskToNotify) xTaskNotify(taskToNotify, 1, eIncrement);
}
void ActivityManager::requestUpdateAndWait() {
  if (!renderTaskHandle) {
    return;
  }

  // These FreeRTOS queries are kept outside the application spinlock. In
  // particular, xSemaphoreGetMutexHolder() enters a kernel critical section.
  const auto currTaskHandler = xTaskGetCurrentTaskHandle();
  const auto mutexHolder = xSemaphoreGetMutexHolder(renderingMutex);

  // Protect only the shared waiter state and render-task identity snapshot.
  taskENTER_CRITICAL(&activityManagerSpinlock);
  bool isRenderTask = (currTaskHandler == renderTaskHandle);
  bool alreadyWaiting = (waitingTaskHandle != nullptr);
  bool holdingRenderLock = (mutexHolder == currTaskHandler);
  if (!alreadyWaiting && !isRenderTask && !holdingRenderLock) {
    waitingTaskHandle = currTaskHandler;
  }
  taskEXIT_CRITICAL(&activityManagerSpinlock);

  // Render task cannot call requestUpdateAndWait() or it will cause a deadlock
  assert(!isRenderTask && "Render task cannot call requestUpdateAndWait()");

  // There should never be the case where 2 tasks are waiting for a render at the same time
  assert(!alreadyWaiting && "Already waiting for a render to complete");

  // Cannot call while holding RenderLock or it will cause a deadlock
  assert(!holdingRenderLock && "Cannot call requestUpdateAndWait() while holding RenderLock");

  queueRenderNotification();
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}

// RenderLock

RenderLock::RenderLock() {
  xSemaphoreTake(activityManager.renderingMutex, portMAX_DELAY);
  isLocked = true;
}

RenderLock::RenderLock([[maybe_unused]] Activity&) {
  xSemaphoreTake(activityManager.renderingMutex, portMAX_DELAY);
  isLocked = true;
}

RenderLock::~RenderLock() {
  if (isLocked) {
    xSemaphoreGive(activityManager.renderingMutex);
    isLocked = false;
  }
}

void RenderLock::unlock() {
  if (isLocked) {
    xSemaphoreGive(activityManager.renderingMutex);
    isLocked = false;
  }
}

/**
 *
 * Checks if renderingMutex is busy.
 *
 * @return true if renderingMutex is busy, otherwise false.
 *
 */
bool RenderLock::peek() { return xQueuePeek(activityManager.renderingMutex, NULL, 0) != pdTRUE; };

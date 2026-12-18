#pragma once

#include <BoardConfig.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <atomic>
#include <cassert>
#include <memory>
#include <string>
#include <vector>

#include "ActivityResult.h"
#include "GfxRenderer.h"
#include "MappedInputManager.h"
#include "components/themes/BaseTheme.h"
#include "util/EpubPublisherFontDeviceAdapter.h"
#include "util/ScreenshotInfo.h"

class Activity;    // forward declaration
class RenderLock;  // forward declaration
namespace VerifiedResourceInstall {
class ActivityContextProvider;
}

enum class HomeMenuItem { NONE, FILE_BROWSER, RECENTS, OPDS_BROWSER, FILE_TRANSFER, SETTINGS_MENU };

/**
 * ActivityManager
 *
 * This mirrors the same concept of Activity in Android, where an activity represents a single screen of the UI. The
 * manager is responsible for launching activities, and ensuring that only one activity is active at a time.
 *
 * It also provides a stack mechanism to allow activities to launch sub-activities and get back the results when the
 * sub-activity is done. For example, the WebServer activity can launch a WifiSelect activity to let the user choose a
 * wifi network, and get back the selected network when the user is done.
 *
 * Main differences from Android's ActivityManager:
 * - No onPause/onResume, since we don't have a concept of background activities
 * - onActivityResult is implemented via a callback instead of a separate method, for simplicity
 */
class ActivityManager {
  friend class RenderLock;

 protected:
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;
  // Profile adapter registered before begin(). C3 leaves the default empty so
  // ordinary Reader routes remain capability-disabled and bitmap-only.
  epub_publisher_font_catalog::DeviceAdapterCallbacks defaultReaderFontDeviceAdapter{};
  VerifiedResourceInstall::ActivityContextProvider* resourceInstallContextProvider_ = nullptr;
  std::vector<std::unique_ptr<Activity>> stackActivities;
  std::unique_ptr<Activity> currentActivity;

  bool exitActivity(const RenderLock& lock);
  bool prepareWebExclusiveExit();

  // Pending activity to be launched on next loop iteration
  std::unique_ptr<Activity> pendingActivity;
  // Main Settings must be allocated after the outgoing shelf/BLE owners are
  // gone. Its shell otherwise survives in a hole of the connected heap.
  bool pendingSettingsConstruction = false;
  enum class PendingAction { None, Push, Pop, Replace };
  PendingAction pendingAction = PendingAction::None;

  // Task to render and display the activity
  TaskHandle_t renderTaskHandle = nullptr;
  static void renderTaskTrampoline(void* param);
  [[noreturn]] virtual void renderTaskLoop();

  // Set by requestUpdateAndWait(); read and cleared by the render task after render completes.
  // Note: only one waiting task is supported at a time
  TaskHandle_t waitingTaskHandle = nullptr;

  // Mutex to protect rendering operations from race conditions
  // Must only be used via RenderLock
  SemaphoreHandle_t renderingMutex = nullptr;

  // Whether to trigger a render after the current loop()
  // This variable must only be set by the main loop, to avoid race conditions
  std::atomic<bool> requestedUpdate{false};

  // Render notifications are consumed by a separate FreeRTOS task. Keep the
  // notification and render-task ownership visible to lifecycle admission so
  // a cleared requestedUpdate cannot create a false idle window.
  std::atomic<bool> renderQueued{false};
  std::atomic<bool> renderInFlight{false};
#if FREEINK_CAP_BLE_HID_HOST
  // A failed Bluetooth Settings activation waits for an explicit Retry. Keep
  // renderer completion from silently re-arming BLE admission while its error
  // screen is being redrawn.
  std::atomic<bool> bluetoothSettingsActivationFailed_{false};
#endif

  void queueRenderNotification();

  // A button can still be held (or report its release edge) when a modal
  // activity finishes.  Keep the restored reader input-gated until that
  // closing gesture is idle, otherwise Reader Options can immediately be
  // interpreted as Home/Back and leave the book.
  bool suppressRestoredReaderInput = false;
  bool sleepRequested = false;
  char pendingSettingsNotification[64] = {};
  bool hasSettingsNotification = false;
  char visibleSettingsNotification[64] = {};
  bool settingsNotificationVisible = false;
  unsigned long settingsNotificationShownAt = 0;
  // Global notifications briefly paint over the current framebuffer. Keep
  // only that small region so the next activity render can restore its true
  // underlay before a modal popup is composed.
  std::unique_ptr<uint8_t[]> transientNotificationBacking;
  size_t transientNotificationBackingSize = 0;
  Rect transientNotificationBackingRect{};
  Activity* transientNotificationBackingOwner = nullptr;
  bool transientNotificationBackingValid = false;
  bool modalOverlayWasDisplayed = false;
#if FREEINK_CAP_BLE_HID_HOST
  char pendingBluetoothNotification[64] = {};
  bool hasBluetoothNotification = false;
  char visibleBluetoothNotification[64] = {};
  bool bluetoothNotificationVisible = false;
  unsigned long bluetoothNotificationShownAt = 0;
#endif

 public:
  explicit ActivityManager(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : renderer(renderer), mappedInput(mappedInput), renderingMutex(xSemaphoreCreateMutex()) {
    assert(renderingMutex != nullptr && "Failed to create rendering mutex");
    stackActivities.reserve(10);
  }
  ~ActivityManager() { assert(false); /* should never be called */ };

  void begin();
  void loop();

  // Will replace currentActivity and drop all activities on stack
  void replaceActivity(std::unique_ptr<Activity>&& newActivity);

  // goTo... functions are convenient wrapper for replaceActivity()
  void goToFileTransfer();
  void goToSettings();
  void goToFileBrowser(std::string path = {});
  void goToFolioShelf(uint8_t tab = 1);
  void goToRecentBooks();
  void goToClippings();
  void goToReadingStats();
  void goToToDoList();
  void goToBrowser();
  // Register the profile's existing Reader font adapter once before begin().
  // The adapter and any CSS run context it references must outlive its Reader session.
  // Register the authenticated resource-session provider before the first
  // Settings activity is opened. A null provider leaves online installs disabled.
  void setVerifiedResourceInstallContextProvider(VerifiedResourceInstall::ActivityContextProvider* provider) {
    resourceInstallContextProvider_ = provider;
  }
  void setDefaultReaderFontDeviceAdapter(
      epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter) {
    defaultReaderFontDeviceAdapter = publisherFontDeviceAdapter;
  }
  // Ordinary routes use the registered profile adapter. Explicit overloads
  // remain available to callers that need a per-open adapter or an empty override.
  void goToReader(std::string path);
  void goToReader(std::string path, epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter);
  // Open a book and land on a saved bookmark position selected from a
  // cross-book bookmark list.
  void goToReaderAtBookmark(std::string path, ProgressChangeResult bookmark);
  void goToReaderAtBookmark(std::string path, ProgressChangeResult bookmark,
                            epub_publisher_font_catalog::DeviceAdapterCallbacks publisherFontDeviceAdapter);
  void goToSleep(bool fromTimeout = false);
  void goToBoot();
  void goToFullScreenMessage(std::string message, EpdFontFamily::Style style = EpdFontFamily::REGULAR);
  void goToCrashReport();
  void goHome(HomeMenuItem initialMenuItem = HomeMenuItem::NONE);

  // This will move current activity to stack instead of deleting it
  void pushActivity(std::unique_ptr<Activity>&& activity);

  // Remove the currentActivity, returning the last one on stack
  // Note: if popActivity() on last activity on the stack, we will goHome()
  void popActivity();

  bool preventAutoSleep() const;
  // Activities request a real deep sleep through the main loop so the normal
  // reader-exit, sleep-screen, and hardware shutdown sequence is preserved.
  void requestSleep();
  bool consumeSleepRequest();
  bool isReaderActivity() const;
  bool isCurrentReaderActivity() const;
  const char* currentActivityName() const;
  bool bluetoothShouldBeActive() const;
  bool bluetoothResourceSensitive() const;
  // True while a queued activity transition or deferred Settings construction
  // requires BLE to be fully stopped before the old/new activity can proceed.
  bool bleShutdownRequiredForPendingTransition() const;
  bool bluetoothRenderSafe() const;
  // Notify the current activity only after a cold BLE admission succeeds.
  // Settings uses this to consume its explicit return transition; ordinary
  // redraws remain unrelated to BLE resource sensitivity.
  void notifyBluetoothAdmission();
  // BluetoothSettings uses the centralized lifecycle's actual start result to
  // leave its preparing screen only after a real host activation.
  void notifyBluetoothActivationResult(bool started);
  void setBluetoothSettingsActivationFailed(bool failed);
  bool bluetoothSettingsActivationFailed() const;
  bool hasPendingUpdate() const { return requestedUpdate.load(std::memory_order_acquire); }
  bool hasPendingRenderWork() const;
  void postBluetoothNotification(const char* message);
  void postSettingsRecoveryNotification(const char* message);
  bool skipLoopDelay() const;
  ScreenshotInfo getScreenshotInfo() const;

  // If immediate is true, the update will be triggered immediately.
  // Otherwise, it will be deferred until the end of the current loop iteration.
  void requestUpdate(bool immediate = false);

  // Trigger a render and block until it completes.
  // Must NOT be called from the render task or while holding a RenderLock.
  void requestUpdateAndWait();
};

extern ActivityManager activityManager;  // singleton, to be defined in main.cpp

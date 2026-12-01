"""Source contracts for quiescing BLE before USB MSC takes exclusive SD ownership."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
USB_ACTIVITY = (ROOT / "src/activities/network/UsbDriveActivity.h").read_text(encoding="utf-8")
MANAGER = (ROOT / "src/activities/ActivityManager.cpp").read_text(encoding="utf-8")
MAIN = (ROOT / "src/main.cpp").read_text(encoding="utf-8")
BLE = (ROOT / "src/BleInput.cpp").read_text(encoding="utf-8")


def function_body(source: str, signature: str) -> str:
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 0
    for index in range(opening, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[opening + 1 : index]
    raise AssertionError(f"unclosed function: {signature}")


class UsbBleResourceContract(unittest.TestCase):
    def test_usb_activity_declares_ble_suspension_and_exclusive_storage(self):
        self.assertIn("requiresExclusiveStorageLoop() const override { return true; }", USB_ACTIVITY)
        self.assertIn("bluetoothResourceSensitive() const override { return true; }", USB_ACTIVITY)

    def test_pending_usb_transition_is_a_ble_shutdown_boundary(self):
        transition = function_body(MANAGER, "bool ActivityManager::bleShutdownRequiredForPendingTransition() const")
        self.assertIn("activity->bluetoothResourceSensitive()", transition)

        manager_loop = function_body(MANAGER, "void ActivityManager::loop()")
        gate = manager_loop.index(
            "bleShutdownRequiredForPendingTransition() && (BleHid.isRunning() || bleinput::stopPending())"
        )
        activity_loop = manager_loop.index("currentActivity->loop();", gate)
        self.assertLess(gate, activity_loop)
        self.assertIn("bleinput::stop();", manager_loop[gate:activity_loop])
        self.assertIn("return;", manager_loop[gate:activity_loop])

    def test_ble_lifecycle_waits_before_reentry_and_main_loop_yields_sd_users(self):
        lifecycle = function_body(MAIN, "void updateBluetoothLifecycle()")
        transition_gate = lifecycle.index("activityManager.bleShutdownRequiredForPendingTransition() || bleinput::stopPending()")
        transition_stop = lifecycle.index("bleinput::stop();", transition_gate)
        transition_return = lifecycle.index("return;", transition_stop)
        self.assertLess(transition_gate, transition_stop)
        self.assertLess(transition_stop, transition_return)

        main_loop = function_body(MAIN, "void loop()")
        exclusive = main_loop.index("if (activityManager.requiresExclusiveStorageLoop())")
        activity_loop = main_loop.index("activityManager.loop();", exclusive)
        return_after_owner = main_loop.index("return;", activity_loop)
        self.assertLess(exclusive, activity_loop)
        self.assertLess(activity_loop, return_after_owner)

    def test_usb_exit_requests_ble_readmission_after_storage_ownership_ends(self):
        transition = function_body(MANAGER, "void ActivityManager::replaceActivity(")
        self.assertIn("bleinput::requestLifecycleReevaluation();", transition)

        admission = function_body(BLE, "bool connectionAdmissionAllowed()")
        self.assertIn("!SETTINGS.bluetoothEnabled", admission)
        self.assertIn("!activityManager.bluetoothShouldBeActive()", admission)
        self.assertIn("activityManager.bluetoothResourceSensitive()", admission)

        lifecycle = function_body(MAIN, "void updateBluetoothLifecycle()")
        self.assertIn("if (!bleinput::reAdmissionPending()) return;", lifecycle)
        self.assertIn("bleinput::connectionAdmissionAllowed()", lifecycle)
        self.assertIn("bleinput::ensureStarted()", lifecycle)
        self.assertIn('bleinput::recordDiagnosticEvent("ble_resume result=started");', lifecycle)

if __name__ == "__main__":
    unittest.main()

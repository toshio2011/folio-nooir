# S3 tilt input adapter host validation — 2026-12-04

## Scope

This adds deterministic host coverage for the existing S3 `HalTiltSensor` state machine. It compiles production `lib/hal/HalTiltSensor.cpp` against a mock FreeInk `Imu` and controllable clock. No production gesture or sensor behavior was changed.

## Results

Seven host cases passed as part of the 745/745 CTest run:

- Portrait, inverted portrait, landscape clockwise and landscape counter-clockwise gyro-axis/sign mapping to forward/back page events.
- Startup stabilization and polling interval, no sensor reads outside Reader, and the 600 ms gesture cooldown.
- IMU wake on enabling tilt, sleep on disabling tilt, and clearing pending Reader events.
- Neutral-position requirement before a second gesture.

The tests exercise the device-neutral SDK `Imu` call boundary and the orientation mapping used by the shared CrossPoint tilt setting. They do not emulate I2C, identify a physical sensor, validate Classic board orientation, confirm power consumption, or prove page-turn integration with Classic hardware. Those checks remain in the consolidated physical acceptance session. The same `Imu` SDK surface can be reused by Picco when its board profile exposes a compatible gyro, with device-specific capability and orientation owned by that workstream.

## Reproduction

From the repository root:

```sh
cmake -S test -B <build-dir>
cmake --build <build-dir> --target S3TiltSensorTest
ctest --test-dir <build-dir> -R 'HalTiltSensorTest|OrientationMappingTest' --output-on-failure
ctest --test-dir <build-dir> --output-on-failure
```

The common application still owns tilt preferences and navigation semantics. The S3 adapter owns sensor lifecycle and hardware axis mapping. Classic physical buttons remain available regardless of tilt support. No firmware was built or written for this host-only milestone, and no shared Cloud configuration or public release version changed.

# S3 IMU standby retry — 2026-12-06

**Source:** `a17309e006d7ed18e8675bfc78474fe57da294d7`  
**Profile:** X4 Classic tilt-capable S3 adapter; same capability-gated adapter is shared by S3 profiles that expose an IMU.

## Change

If initial IMU standby fails during `HalTiltSensor::begin()`, the adapter now records the sensor as potentially awake. The normal main-loop update then retries standby outside Reader activity. This avoids silently leaving the IMU powered until the next tilt-enabled Reader session. The Reader wake path already retried failed wakes; fault-injection tests now protect both directions.

## Validation

- Focused host CTest: **6/6** `HalTiltSensorTest` cases passed, including startup standby failure/retry and Reader wake failure/retry without polling before wake success.
- Firmware-build, SDL2 and CTest workflow `47594644158` passed at the immediately preceding held-touch source `be2357a0`; this new IMU change is queued for exact-source Actions validation after publication.
- Host mocks only. Physical IMU standby current, wake latency and sleep/wake acceptance remain open.
- No shared application/settings contract, SDK pin, firmware-write path, or panel waveform changed.

# S3 IMU standby retry — 2026-12-06

**Source:** `a17309e006d7ed18e8675bfc78474fe57da294d7`  
**Profile:** X4 Classic tilt-capable S3 adapter; same capability-gated adapter is shared by S3 profiles that expose an IMU.

## Change

If initial IMU standby fails during `HalTiltSensor::begin()`, the adapter now records the sensor as potentially awake. The normal main-loop update then retries standby outside Reader activity. This avoids silently leaving the IMU powered until the next tilt-enabled Reader session. The Reader wake path already retried failed wakes; fault-injection tests now protect both directions.

## Validation

- Focused host CTest: **6/6** `HalTiltSensorTest` cases passed, including startup standby failure/retry and Reader wake failure/retry without polling before wake success.
- Exact-source Actions [47595787321](https://github.com/toshio2011/folio-nooir/actions/runs/47595787321) passed **837/837 CTest**, Pro and Classic firmware builds, and Classic SDL2 five-format/settings/CFF/publisher chooser/UI-fallback validation.
- Current Actions artifacts: Pro firmware `15964484343`, Classic firmware `15964953064`, CTest `15965027252`, Classic SDL2 `15964874027`. Source manifests pin Python `3.12.14`, pioarduino `6.2.0.post1`, semantic-version `2.10.0`, base SDK `958720659ea289ae325e83db20049d0ea844800d`, and S3 SDK `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Pro resource report: 5,687,334 / 6,553,600 B flash (86.8%), 101,484 / 327,680 B static RAM (31.0%), dedicated IRAM 100%. Classic: 5,684,195 / 6,553,600 B flash (86.7%), 101,324 / 327,680 B static RAM (30.9%), dedicated IRAM 100%. No partitions changed.
- Host mocks only. Physical IMU standby current, wake latency and sleep/wake acceptance remain open.
- No shared application/settings contract, SDK pin, firmware-write path, or panel waveform changed.

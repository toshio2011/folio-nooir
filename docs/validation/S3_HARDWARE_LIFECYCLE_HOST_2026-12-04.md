# S3 hardware lifecycle host mocks — 2026-12-04

## Provenance and results

- S3 source checkout: `a69e92fc`; pinned `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Tool: GNU C++ 14.2.0, Python 3.12.14 for the RTC test runner. Host-only mocks; no firmware code or SDK source was changed.
- Passed suites: BLE keyboard host model (765 checks), Nearby Wi-Fi radio policy and ESP-NOW lifecycle, SD stream/raw/SDMMC/startup/write/recovery mocks, USB MSC checked-write/flush/suspend/I/O-drain mock, RTC/PMIC (18 RTC and 26 PMIC fault points plus RTC-disabled fallback), IMU tilt (SC7A20H and BMI270 identity/scaling/failure/sleep-wake tests), Picco frontlight behavior, and battery/charger/USB power detection. Picco-specific SGM41562 passed 4,562 checks; CW2015 passed 31; battery estimate passed 37; USB detect passed.
- Battery monitor's X3/X4 BQ27220 case passed 54,178 checks.
- The stock FrontlightManager and BatteryMonitor host scripts fail to compile their Picco profile because the committed host `driver/gpio.h` stub omits the `gpio_set_level` declaration now required by `BoardConfig.h`. This is a test-stub gap. The same frontlight and SGM41562 test sources passed when compiled with a temporary `.cloud`-local no-op declaration for that GPIO call; no submodule/test source was edited. Logs include both stock-script compiler failures and the supplemental successful compile/run.

## Evidence limits

These deterministic host checks exercise mocked state transitions and error paths only. They do not establish electrical behavior, radio coexistence on hardware, real USB host/device contention, SDMMC transfer rates, PSRAM usage, wake timing, charger accuracy, panel response or physical power consumption. Classic physical buttons and tilt remain hardware acceptance items; supported tilt sensor lifecycle is mocked for SC7A20H/BMI270.

Sanitized output logs and the temporary host-only GPIO declaration are in the private archive at `folio-nooir/s3/validation/2026-12-04-s3-hardware-lifecycle-host/evidence.zip`, 6,158 bytes, SHA-256/LFS OID `c08ab787ed455d7b9c8254513faed79a481da7bfd22bb89af0a80c1faa7cbaba`. Fresh depth-one clone at payload commit `accf5e8` passed the outer checksum, ZIP integrity and all 13 embedded hashes; archive index/recovery head is `a275ba3`. No firmware write, partition change, stable merge or release occurred.

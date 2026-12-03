# Picco follow-on validation — 2026-12-03

This record continues the Picco hardware foundation without changing the shared Cloud environment. Validation was performed against the existing isolated Picco profiles and the pinned common S3 SDK/toolchain.

## CBZ touch and page readiness

The fixture was not the cause: `502-original-manga.cbz` contains eight page images with eight distinct SHA-256 values. The host simulator injected the touch while the CBZ reader did not handle tap turns on its normal reading path. The touch-page-turn check existed only in the end-of-book branch. The reader now dispatches the same logical left/right thirds used by EPUB, TXT and XTC after modal, Back and Zoom handling, with an accepted-input diagnostic and a page-ready diagnostic after render.

The Picco SDL2 run passed all five formats (EPUB, TXT, XTC, XTCH and CBZ), including two Reader entries/exits, physical page movement and touch capture. In CBZ the runner requires the input-accepted log, page-ready logs for pages 2 and 3 before their captures, and pixel changes for both button and touch turns. Full report: `/workspace/scratch/picco-evidence/sdl2-full-cbz-fix/report.json` (Cloud scratch evidence; archive it before workspace retirement).

## Firmware build and Picco QEMU

The rebuilt `nooir167_picco_exp` image compiled successfully using the existing pioarduino 6.2.0.post1 / Espressif32 55.03.37 profile and pinned S3 SDK gitlinks. Static build accounting reports 93,216 bytes of RAM used from the configured 327,680 bytes and a 5,939,168-byte app image within the 15,138,816-byte app slot. The clean commit image SHA-256 is `7d1c3d865e57b0d7cdfab015b2c93c0eac64b740814b6d4ebf6716497955d7cc`; the paired ELF SHA-256 is `238c7f3699ab0e4d06eb6e08ad437a9cb2b8dc588ef694c46a28696d7f3febbb`. The image export retains the experimental identity and app-only guard; no flash or update target was run.

The checksum-verified eink-qemu 0.9.3 Picco model boots the exact commit image, produces a settled Home screenshot, and accepts touch and side-button navigation there. Its guest heap walk reported 224,748 bytes internal free / 184,756-byte largest block and 7,644,960 bytes PSRAM free / 7,644,952-byte largest block. A seeded EPUB Reader page was opened with the preceding build from the same source delta: that walk reported 216,560 bytes internal free / 173,060-byte largest block and 7,649,960 bytes PSRAM free / 7,644,828-byte largest block. That run measured a 106 ms median bandwidth render and a 2,328 ms median total render for its single measured page. These are emulator observations, not hardware timings. QEMU log error counts include expected unsupported boot/peripheral paths and are not treated as firmware defects without a matching supported-path failure.

The five-format seeded RecentBooks list was parsed in QEMU (`count=5`), and touch switched its tab. Attempts to activate a book by card touch, repeat touch or power input did not enter Reader. The Picco QEMU CLI exposes touch plus up/down/power, but no logical Confirm input; its tested card-touch path also did not advance from the selected book to Reader. This is an emulator input-coverage gap, not evidence of a firmware reader defect. Five-format *guest Reader* coverage remains open and must not be inferred from the SDL2 host run.

Restored reading position and a changed-setting cold-restart check are also not established. A seeded `openEpubPath` by itself does not exercise the normal resume route or verify a saved page position. A real settings change and cold restart through the guest UI remain blocked on the same unavailable Confirm interaction. Keep these as open gates rather than treat fixture seeding as persistence validation.

At code head `1ab8958624ad66411a522a39316b9253f0f76c0a` (later follow-on commits only update validation records), Picco Actions run [47066245910](https://github.com/toshio2011/folio-nooir/actions/runs/47066245910) passed both the pinned firmware build/identity/write-guard job and simulator job. The simulator exercised Reader entry, page turns, touch turns and exit/reopen for EPUB, TXT, XTC, XTCH and CBZ; its CBZ report confirms eight unique page-image hashes and accepted-touch/page-ready logs. These are SDL2 host-simulator results, not QEMU firmware results. The retained Actions artifacts include the JSON report, screenshots and per-format logs.

The sanitized evidence bundle is retained in the private archive at `folio-nooir/s3/validation/2026-12-03-picco-actions-47066245910/evidence.zip`, archive commit `5cc2e9d`. Its size is 339,015 bytes and SHA-256/LFS OID is `fc4520d0201965dc561fc59fd5b0648651179834e8ba74616fc58c988e9e4ea9`. A fresh clone retrieved the LFS object and passed the outer checksum, ZIP integrity check, and all 39 embedded checksums.

## Emulator scope versus hardware checks

QEMU Picco 0.9.3 models the SSD1677 panel, touch, up/down/power, RTC, IMU, SDMMC and a simplified SGM41562 charger. Its display waveforms and charging behavior are simplified. Frontlight brightness and multitouch are not modeled; neither is the GPIO6 function switch. It cannot establish the physical switch debounce, dual-channel frontlight retention, USB MSC/SD arbitration, actual charging, panel ghosting/refresh performance, standby current, deep-sleep wake reliability, or rotated touch calibration. Run these checks on hardware only in an authorized physical-validation session.

The QEMU heap walk exposes free and largest blocks per memory region. Summing `free - largest` separately across the guest's DRAM heap regions gives a 108-byte gap at Home and a 3,788-byte gap in Reader; the PSRAM gaps are 8 and 5,132 bytes, respectively. ELF attribution was unavailable because the QEMU invocation used the app BIN rather than an adjacent ELF. BLE HID remains disabled in the baseline; BLE lifecycle/coexistence/resource admission stays with the S3 owner and is not duplicated here.

## Recovery and integration boundaries

Official BOOX guidance describes model-specific `.upx` packages through the device updater or its documented local package flow, and warns that the wrong model package can make the device unbootable. It does not document a Picco-specific app-only install or stock restoration procedure. A recoverable stock image has not been verified. Preserve bootloader, partition table, NVS, OTA metadata, safeboot, SPIFFS, coredump and all other stock ranges. Existing identity checks and firmware-write guards remain active; OTA and SD firmware update remain disabled.

Continue the common S3 build foundation with isolated `nooir167_picco_exp` and `simulator_nooir167_picco` output directories. No shared Cloud configuration or S3 SDK pins changed. Reuse the S3 owner’s validated shared improvements, including C3 1.6.8 integration, only after their existing owner validation; do not duplicate typography, BLE, UI or Metalio investigations. No owner communication or hardware action is implied by this record.

# Folio Nooir X4 Pro / X4 Classic — Codex Cloud continuation

## Current reproducible checkpoint

The active S3 source branch is `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`. The latest exact-source Pro and Classic firmware pairs were built from S3 source commit `aecd8fb66503550cc8026b38dc94e9a9db9ad371`; Actions `47513244324` passed both builds, CTest 834/834, and Classic SDL2. Pro firmware-QEMU passed settings migration, backup-only recovery and cold restart. Exact hashes, linker reports and validation scope are in [`validation/S3_SETTINGS_PR6_ADOPTION_2026-12-05.md`](validation/S3_SETTINGS_PR6_ADOPTION_2026-12-05.md). Matching artifacts are privately archived at `folio-nooir/s3/checkpoints/2026-12-05-reader-settings-pr6-aecd8fb/`. The user-designated firmware baseline remains `2756113f2ebd9e8c05cf33e817655f1883fa338f`; retain separate CFF candidates and never commit large firmware bundles into ordinary source history or public releases.

Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, SDK gitlinks `958720659ea289ae325e83db20049d0ea844800d` and `4d01f71ec5f322987cad4a309684ae2f6f6dc047` are the inputs for the recorded S3 pairs. The current task's published network policy is unrestricted and enforced; TLS verification is enabled using the system CA trust store. The saved configuration draft still requires owner review/publication and is not active configuration. This Cloud image does not have root/sudo, CMake or SDL2 development headers; use GitHub Actions for CTest and Classic SDL2 coverage until these dependencies are available.

The settings-fix Pro/Classic pairs are durably archived in private LFS checkpoint `folio-nooir/s3/checkpoints/2026-12-03-settings-fix-30fd/`; matching regression and SDL2 evidence is in `folio-nooir/s3/validation/2026-12-03-actions-47035220774/`. The exact LFS OIDs and fresh-clone recovery record are in [`S3_ARTIFACT_ARCHIVE.md`](S3_ARTIFACT_ARCHIVE.md) and the archive's `ARTIFACT_INDEX.md`. Actions run `47059049283` passed 732/732 CTest checks and Classic SDL2 five-format lifecycle coverage. Use the archived payloads rather than temporary Cloud output paths when resuming.

This document is the Linux build and restart guide for the isolated S3 workstream. The Windows/WSL environment is a separate historical workflow; preserved artifacts and current Cloud build evidence are indexed in `PORT_HANDOFF.md` and `docs/S3_ARTIFACT_ARCHIVE.md`.

## Repository and immutable inputs

- Repository: https://github.com/toshio2011/folio-nooir
- Development branch: codex/nooir-crosspoint-hardware-foundation-feasibility-20261127
- Reproduce the current validation from exact S3 source `aecd8fb66503550cc8026b38dc94e9a9db9ad371`. For future work, record each immutable source pin rather than silently substituting a branch tip.
- Previous root commit before this publication: a813188726288d2efb28e78e099cd5c49eae55aa
- The parent repository pins the S3 SDK as a gitlink. Do not advance the submodule to its branch tip.
- Base SDK gitlink: 958720659ea289ae325e83db20049d0ea844800d.
- S3 SDK gitlink: 4d01f71ec5f322987cad4a309684ae2f6f6dc047. This is the published user-fork commit corresponding to local SDK commit 241820166e4cfd120e969ead80e31d70e284c946, on branch codex/nooir-s3-capability-20261201.
- Both SDK submodules use https://github.com/toshio2011/freeink-sdk.git. The parent commit records the exact trees; use git submodule update rather than manually changing either SDK.

## Linux environment

Use a Linux-native checkout and filesystem in Codex Cloud. Do not build through a Windows-mounted local path or use the local WSL/ext4 simulator helper.

The tested Windows environment reported Python 3.12.10, pioarduino Core 6.2.0.post1, and semantic-version 2.10.0. Install the same pinned Python packages in an isolated virtual environment. pioarduino is the independent Core fork used for the successful local build; installing the unrelated PyPI platformio 6.2.0 package does not reproduce that Core identity. The pioarduino 6.2.0.post1 package metadata requires Python 3.10 or later:
- https://pypi.org/project/pioarduino/6.2.0.post1/
- https://docs.platformio.org/en/stable/core/installation/requirements.html

From the Cloud Linux shell:

~~~bash
git clone --branch codex/nooir-crosspoint-hardware-foundation-feasibility-20261127 --recurse-submodules https://github.com/toshio2011/folio-nooir.git folio-nooir-s3
cd folio-nooir-s3
git checkout <PINNED_CLOUD_COMMIT>
git submodule sync --recursive
git submodule update --init --recursive

test "$(git -C freeink-sdk rev-parse HEAD)" = "958720659ea289ae325e83db20049d0ea844800d"
test "$(git -C freeink-sdk-s3 rev-parse HEAD)" = "4d01f71ec5f322987cad4a309684ae2f6f6dc047"

python3 -m venv .venv
source .venv/bin/activate
python -m pip install "pioarduino==6.2.0.post1" "semantic-version==2.10.0" "Pillow==13.0.0"

mkdir -p .cloud/platformio-home .cloud/tmp
export PLATFORMIO_CORE_DIR="$PWD/.cloud/platformio-home"
export TMPDIR="$PWD/.cloud/tmp"
export TMP="$TMPDIR"
export TEMP="$TMPDIR"

python -m platformio --version
python -m platformio run --environment nooir167_x4pro_ble_exp --jobs 2
python -m platformio run --environment nooir167_x4classic_ble_exp --jobs 2

sha256sum .pio/build/nooir167_x4pro_ble_exp/firmware.bin .pio/build/nooir167_x4pro_ble_exp/firmware.elf
sha256sum .pio/build/nooir167_x4classic_ble_exp/firmware.bin .pio/build/nooir167_x4classic_ble_exp/firmware.elf
~~~

Expected Core output is 6.2.0.post1. The build profiles fetch pioarduino Espressif32 release 55.03.37 from the immutable URL in platformio.ini and use Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2, and Xtensa 14.2.0+20251107. The S3 board profile is esp32-s3-devkitc1-n16r8 with 16 MiB DIO flash at 80 MHz, 8 MiB OPI PSRAM, and the unchanged 6,553,600-byte application slot.

The profiles retain FREEINK_CAP_NATIVE_FONTS=1 and enable `FREEINK_FONT_ENABLE_CFF=1` in the shared S3-only profile; C3 profiles do not inherit this flag. Device-specific X4PRO/X4CLASSIC identity and both firmware-write safeguards remain: NOOIR_DISABLE_FIRMWARE_FLASHING=1 and NOOIR_EXPERIMENTAL_DEVICE_BUILD=1. The BLE experimental profiles use nooir167_x4pro_ble_exp and nooir167_x4classic_ble_exp. Run plain build commands only; do not add upload, program, erase, or uploadfs targets. Build outputs are experimental app images and are not physical-flash candidates.

## Pro firmware QEMU setup

Install the official x86_64 `eink-qemu` 0.9.2 release under ignored `.cloud/tools`. These commands use normal TLS certificate verification and check both pinned archive hashes before extraction:

~~~bash
mkdir -p .cloud/tools/eink-qemu-0.9.2
cd .cloud/tools/eink-qemu-0.9.2
curl --fail --location --retry 3 --output eink-qemu-cli-0.9.2-x86_64-unknown-linux-gnu.tar.xz \
  https://github.com/serialx/eink-qemu/releases/download/0.9.2/eink-qemu-cli-0.9.2-x86_64-unknown-linux-gnu.tar.xz
curl --fail --location --retry 3 --output eink-qemu-xtensa-softmmu-0.9.2-x86_64-linux-gnu.tar.xz \
  https://github.com/serialx/eink-qemu/releases/download/0.9.2/eink-qemu-xtensa-softmmu-0.9.2-x86_64-linux-gnu.tar.xz
printf '%s  %s\n' \
  ad2dd43245bfa731e477d1ad47972b8dc95be9d5a03730f2cdd2549ec0c6b815 \
  eink-qemu-cli-0.9.2-x86_64-unknown-linux-gnu.tar.xz \
  c2efb1cfb8adba1e99a64acdba4d5f1f678ee399e65970faeeb351d101c58378 \
  eink-qemu-xtensa-softmmu-0.9.2-x86_64-linux-gnu.tar.xz | sha256sum --check
tar -xJf eink-qemu-cli-0.9.2-x86_64-unknown-linux-gnu.tar.xz
tar -xJf eink-qemu-xtensa-softmmu-0.9.2-x86_64-linux-gnu.tar.xz
cd ../../../..
~~~

In restricted network policy, the release download reaches `github.com` and redirects to `release-assets.githubusercontent.com`. Permit those hosts only if the selected environment blocks these verified downloads. The current Cloud session followed the redirect successfully. The Pro format runner uses Pillow 13.0.0 to compare CBZ page pixels while excluding its transient prefetch banner and changing footer.

The successful Cloud build evidence is recorded in `PORT_HANDOFF.md`. The exact `2756113f` Pro/Classic BIN/ELF pairs remain distinct from CFF candidates. CFF-enabled Classic compiled from the S3-only profile; its Pro counterpart passed static OTF Pro QEMU. Rebuild into a new dated candidate directory for any source/config change, and record source commit/tree state, packages, SDK pins, logs, memory map, file sizes, checksums and test level. Do not overwrite preserved candidates.

## Host regression and Classic simulator in GitHub Actions

`.github/workflows/s3-cloud-validation.yml` runs the `test/` CTest suite and builds/runs the S3 Classic SDL2 host profile on an Ubuntu runner with SDL2 development dependencies. It resolves pinned S3 PlatformIO dependencies and generates ignored localization headers before CTest. Actions run `47059049283` passed 732/732 checks and Classic host Reader lifecycle for EPUB/TXT/XTC/XTCH/CBZ, including page turns, exit and reopen twice. This is host simulation, not Classic firmware execution. Run `47029144961` is the earlier 725/725 plus menu-smoke checkpoint. Actions artifacts have 30-day retention; the private archive copy is independent. Pro guest settings migration, backup recovery and cold restart passed through `scripts/run_s3_pro_qemu_settings_persistence.py`. Pro firmware QEMU also passes EPUB/TXT/XTC/XTCH/CBZ open, page turn, exit, guest cold restart and reading-position restoration. Guest rejection of truncated temp settings and malformed-primary backup recovery are complete. A separate Pro UI runner changes font size 14→16 pt through Reader Menu → Text Settings, verifies EPUB reflow, and checks preference/position restoration after a cold guest restart. Visual and runtime memory/performance checks and physical validation remain open. Durable evidence and recovery checks are in `S3_ARTIFACT_ARCHIVE.md`.

## Current implementation and known gaps

The S3 path now discovers a native .ttf or .otf in an SD font-family directory and streams the selected face through FreeInk FtFont/FontChain into Nooir's existing EpdFont/GfxRenderer path. Existing .cpfont loading remains available. Layout uses FreeType metrics without rasterizing every measured character. A bounded 64 KiB PSRAM glyph LRU is optional; workspace fallback continues to render when the cache is unavailable or a glyph is too large. Reader sizes map to 12, 14, 16, and 18 points.

The exact checkpoint Pro BIN passed a 24-step Pro QEMU TTF render/exit/reopen run and a 14-step malformed-font fallback run. A separate CFF-enabled Pro candidate passed 24-step static OTF render/exit/reopen coverage. The integrated settings fix passes Pro firmware-QEMU legacy migration/temp verification/promotion, backup recovery and cold restart; run `python3 scripts/run_s3_pro_qemu_settings_persistence.py` to reproduce. Run `python3 scripts/run_s3_pro_qemu_settings_faults.py` to exercise interrupted temporary-file rejection and malformed-primary/valid-backup recovery. Run `python3 scripts/run_s3_pro_qemu_reader_formats.py` to exercise EPUB/TXT/XTC/XTCH/CBZ in the Pro firmware guest, including page turns, Reader exit, same-card cold restart and position restoration. Run `python3 scripts/run_s3_pro_qemu_reader_settings.py` to exercise GT911 menu input, 14→16 pt selection, EPUB reflow and preference/position restore after cold restart. For repeated native-font memory/performance coverage, preserve the exact CFF candidate at `.cloud/build-cff-roadmap/nooir167_x4pro_ble_exp_cffroadmap` and run `python3 scripts/run_s3_pro_qemu_native_font_long_session.py`; it verifies the preserved BIN hash and runs one long-lived guest through repeated Reader/font/reflow/two-book operations on a disposable SD. The candidate is not rebuilt or written. The 2026-12-03 evidence includes heap/cache/render samples and is distinct from the one-book baseline. All four regression runners create disposable images under `.cloud/qemu` and configure XDG state there automatically. The format runner requires Pillow 13.0.0. This is firmware-emulator evidence only. Classic has no firmware-execution QEMU machine; use the cloud SDL2 simulator. Shared Reader settings/drawers belong to the 1.6.8 application owner; S3 supplies input/rendering/storage adapters only. The proposed common S3/Picco environment contract is recorded in `S3_CLOUD_ENVIRONMENT_SPEC.md`; the bound shared Cloud draft was not changed.

For interactive Cloud commands, initialize the same paths with `eval "$(python3 scripts/qemu_xdg.py --print-shell)"`. The Pro regression runner calls the helper automatically. The Actions workflow exports the workspace-local `XDG_DATA_HOME`, `XDG_CONFIG_HOME` and `XDG_CACHE_HOME` for every job and runs `scripts/qemu_xdg.py` after checkout to create them. This keeps QEMU state disposable and avoids its default read-only home path.

## Cloud continuation prompt

For the preserved Pro CFF firmware candidate, `python3 scripts/run_s3_pro_qemu_native_font_long_session.py --build-dir <candidate-build-dir> --cycles 16` exercises repeated Reader entry/exit, page turns, UI font-size reflow, switches between two EPUB paths, cache teardown and heap snapshots in one long-lived QEMU guest. The runner accepts 1–16 cycles, verifies the expected CFF Pro BIN SHA-256 before execution, and creates its virtual SD and XDG state under `.cloud`. It does not rebuild or write firmware. The 16-cycle/33-entry evidence is recorded in `docs/validation/S3_NATIVE_FONT_LONG_SESSION_33_ENTRY_2026-12-03.md`; it retains known settings-temp and one stale-section-cache diagnostic on this old candidate. Restore the exact candidate BIN/ELF from the private artifact archive before using this runner in a fresh Cloud session.

The separate `python3 scripts/run_s3_pro_qemu_native_font_cache_stress.py --build-dir <candidate-build-dir>` runner generates its deterministic Latin-1 stress EPUB and disposable SD/XDG outputs under `.cloud`, verifies preserved BIN and ELF hashes, and checks for a full 64-slot CFF cache, evictions, supported-fixture glyph coverage, and clean Reader exit. It does not rebuild or write firmware. The 2026-12-03 run's measurements and limitations are in `docs/validation/S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md`; this shorter saturation test complements rather than replaces the 17-entry lifecycle run. Broad Unicode fallback remains open.

Historical bootstrap diagnosis from checkout `f6526398` was incomplete: adding an explicit `platformio @ <URL>` alias does reproduce a metadata-name mismatch (`platformio` versus `pioarduino-core`), but the pinned Espressif32 `penv_setup.py` actually passes its v6.1.19 archive URL as a bare URL. Under that real bootstrap path, the same isolated Python 3.12.14 / pioarduino Core 6.2.0.post1 environment resolved all 47 platform dependencies with TLS verification enabled and completed both current-source builds. The alias-only failure was not the current build blocker. See the 2026-12-03 continuation record below; do not change the shared Cloud configuration or disable TLS.

## Current-source build and settings verification — 2026-12-04

- Source branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, firmware source `3faf4da184ea234276bcb5a8136676b8e16daa16`; SDK gitlinks `958720659ea289ae325e83db20049d0ea844800d` and `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Inputs: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7, ESP-IDF 5.5.2, esptool 5.1.2 and Xtensa 14.2.0+20251107. TLS validation used `/etc/ssl/certs/ca-certificates.crt`; PlatformIO strict SSL remained enabled.
- `nooir167_x4pro_ble_exp` and `nooir167_x4classic_ble_exp` both compiled. Current artifact hashes, memory/slot use, linker-map references and build logs are in `PORT_HANDOFF.md`. CFF remains enabled only through the S3 profile; partition sizes and both firmware-write safeguards are unchanged.
- Against the exact Pro BIN, guest runs passed migration/temp semantic validation/primary promotion, backup-only restore, cold restart, truncated-temp rejection and malformed-primary/valid-backup recovery. The UI flow switched OpenDyslexic OTF/CFF → DejaVuSans TTF → OpenDyslexic OTF/CFF, persisted both changes through verified temporary files, restored selected family and 16 pt after cold restart, and restored the saved spine/page. Font changes invalidated stale section-cache parameters and rebuilt sections successfully. This validates external SD fonts only; embedded EPUB fonts and physical PSRAM remain open.
- QEMU 0.9.2 documents `x3`, `x4`, `x4pro` and `picco` machine profiles; it has no `x4classic` machine. Generic `x4pro` booting Classic firmware is compatibility-only evidence. Continue Classic SDL2, SDK host and mocked-device coverage without altering production behavior for emulator convenience.
- Evidence and current-source BIN/ELF/maps are retained in private Git LFS at the archive path and SHA recorded in `S3_ARTIFACT_ARCHIVE.md`; a fresh clone verified the outer hash, ZIP and all 280 embedded hashes. No physical writes occurred.

For a fresh task, verify the current S3 branch/HEAD and the two exact SDK gitlinks before touching build outputs. Read `PORT_HANDOFF.md`, `PORT_SOURCE_DELTA.json`, `ROADMAP.md`, `docs/S3_CLOUD_BUILD.md`, `docs/S3_C3_FEATURE_PARITY.md`, and the settings-migration investigation. Use Python 3.12, pioarduino 6.2.0.post1, semantic-version 2.10.0 and Pillow 13.0.0; keep PlatformIO core, caches, generated firmware, QEMU tools, fixtures/runs, and artifacts under `.cloud`/`.pio`. Use the system CA bundle with TLS verification enabled. Preserve the firmware-write macros. Build `nooir167_x4pro_ble_exp` and `nooir167_x4classic_ble_exp`; CFF is an intentional S3-only profile flag. Run CTest and Classic host simulation through `.github/workflows/s3-cloud-validation.yml` when the selected Cloud image lacks SDL2/CMake system dependencies. With the checksum-verified eink-qemu 0.9.2 tool installed under `.cloud/tools`, run both Pro settings and five-format Reader regression scripts. Use `scripts/verify_git_lfs_staging.py` to validate staged large payload pointers against their local payloads before every private archive commit. Read `ROADMAP.md` for gates and ownership. Do not flash hardware, merge stable, publish firmware, or weaken safeguards.

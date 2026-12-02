# Folio Nooir 1.6.8 cloud build and regression

Updated 2026-12-02. No flashing, release, or stable merge.

## Pinned inputs
- Repository: toshio2011/folio-nooir; branch codex/folio-nooir-1.6.8-development.
- Python 3.12.10; PlatformIO Core pioarduino v6.1.19.
- Platform pioarduino Espressif32 55.03.37, fixed release ZIP URL in platformio.ini.
- Profile gh_release_nooir168_dev_x4; Original X4, ESP32-C3; board esp32-c3-devkitm-1.
- Arduino 3.3.7; ESP-IDF 5.5.2; C3 riscv32-esp-elf 14.2.0+20251107.
- SCons 4.8.1 (platform package 4.40801.0); do not install another SCons.
- ESP-IDF component versions/hashes: tracked dependencies.lock, target esp32c3.
- FreeInk SDK gitlink 958720659ea289ae325e83db20049d0ea844800d. Nooir patch patches/freeink-sdk/nooir-1.6.7_20261120_04.patch has SHA-256 3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f; scripts/apply_nooir_freeink_patch.py verifies/applies it.
- PlatformIO libraries: ArduinoJson 7.4.2, QRCode 0.0.1, PNGdec 1.1.6, JPEGDEC commit 86282979224c8a32fd51e091ed5a35b0c699a52b, WebSockets 2.7.3, Arduino-wolfSSL 5.7.2, NimBLE-Arduino 2.5.1.
- Host tests: C++20, CMake minimum 3.16, Ninja, GoogleTest v1.17.0, and ArduinoJson v7.4.2 fetched from their pinned tags in test/CMakeLists.txt. The host suite needs no prior PlatformIO library installation.

Successful local Dec 2 build reports 92.3% app flash and 21.0% static RAM. This is local candidate evidence, not a cloud result or physical test.

## Branch workflow
.github/workflows/folio-nooir-1.6.8-cloud.yml runs on development-branch pushes or manual dispatch. Ubuntu 24.04 and Python 3.12.10; recursive submodules; full host CTest; then C3 compilation if tests pass. It uploads test log and matching BIN/ELF, manifest, tool record, and firmware log. It invokes no upload target and uses no cross-run PlatformIO cache, avoiding stale package/SCons mismatches. Cloud outcome remains pending until Actions confirms it.

## Manual clean-cloud reproduction
1. Check out branch and submodules:

       git clone --branch codex/folio-nooir-1.6.8-development --recurse-submodules https://github.com/toshio2011/folio-nooir.git folio-nooir-1.6.8
       cd folio-nooir-1.6.8
       git submodule update --init --recursive

2. Use Python 3.12.10 and pinned pioarduino Core:

       python3.12 -m venv .venv
       . .venv/bin/activate
       python -m pip install --disable-pip-version-check https://github.com/pioarduino/platformio-core/archive/refs/tags/v6.1.19.zip

3. Set UTF-8, install host tools, and run regression:

       export PYTHONUTF8=1
       export PYTHONIOENCODING=utf-8
       export LC_ALL=C.UTF-8
       sudo apt-get update
       sudo apt-get install -y cmake ninja-build
       cmake -S test -B build/test -G Ninja -DCMAKE_BUILD_TYPE=Release
       cmake --build build/test --parallel 2
       ctest --test-dir build/test --output-on-failure --parallel 2

4. After tests pass, compile only:

       pio run -e gh_release_nooir168_dev_x4 -j 2

Firmware output is under .pio/build/gh_release_nooir168_dev_x4/. Record commit, BIN/ELF hashes, flash/RAM, tool versions, and test result.

## Evidence status
The 719/719 result from 2026-11-30 predates current integration. Focused host checks and the Dec 2 local candidate are recorded in the checklist. Branch push starts first full cloud regression on this revision. Until Actions passes, current full host regression and cloud C3 compile are pending. Physical Bookish/Reader/BLE testing remains pending.


Cloud configure note from run 46830088071: the first attempt exposed a host-test dependency on .pio/libdeps for ArduinoJson. The standalone test project now fetches the same pinned ArduinoJson v7.4.2 directly, so host configuration does not require the firmware package setup. The failed attempt ran no test binaries and skipped the firmware job; the next branch push reruns both gates. https://github.com/toshio2011/folio-nooir/actions/runs/46830088071


The root test CMake project generates its ignored English i18n headers into build/test/generated/i18n during configuration. The checked-in generator uses its lightweight YAML parser and Python standard library, so no extra host pip package is needed.

Cloud finding from run 46830534578: CMake configuration succeeded after pinning ArduinoJson, but compilation failed because SettingsGroups.h needs generated I18nKeys.h. CMake now generates these headers in its build tree and adds that directory to the host-test include path. No CTest cases ran and the firmware job was skipped; the next branch push will verify the fix. https://github.com/toshio2011/folio-nooir/actions/runs/46830534578

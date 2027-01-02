# Folio Nooir 1.6.8 cloud build and regression

Updated 2026-12-02. No flashing, release, or stable merge.

## Pinned inputs
- Repository: toshio2011/folio-nooir; original development branch codex/folio-nooir-1.6.8-development is left untouched; cloud continuation branch codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02 starts at verified commit 45a9f2cb44059e44e075a058a75ed2241d22b3bc.
- Python 3.12.10; PlatformIO Core pioarduino v6.1.19.
- Platform pioarduino Espressif32 55.03.37, fixed release ZIP URL in platformio.ini.
- Profile gh_release_nooir168_dev_x4; Original X4, ESP32-C3; board esp32-c3-devkitm-1.
- Arduino 3.3.7; ESP-IDF 5.5.2; C3 riscv32-esp-elf 14.2.0+20251107.
- SCons 4.8.1 (platform package 4.40801.0); do not install another SCons.
- ESP-IDF component versions/hashes: tracked dependencies.lock, target esp32c3.
- FreeInk SDK gitlink 958720659ea289ae325e83db20049d0ea844800d. Nooir patch patches/freeink-sdk/nooir-1.6.7_20261120_04.patch has SHA-256 e30fbecc7b58f8ab250375839d06741abb3d4a4cc10fc39f2690918c11cb6fa5; scripts/apply_nooir_freeink_patch.py verifies/applies it. The pinned SDK itself stays clean in Git; the four-file Nooir delta is applied locally by the build hook.
- PlatformIO libraries: ArduinoJson 7.4.2, QRCode 0.0.1, PNGdec 1.1.6, JPEGDEC commit 86282979224c8a32fd51e091ed5a35b0c699a52b, WebSockets 2.7.3, Arduino-wolfSSL 5.7.2, NimBLE-Arduino 2.5.1.
- Host tests: C++20, CMake minimum 3.16, Ninja, GoogleTest v1.17.0, and ArduinoJson v7.4.2 fetched from their pinned tags in test/CMakeLists.txt. The host suite needs no prior PlatformIO library installation.

Successful local Dec 2 build reports 92.3% app flash and 21.0% static RAM. This is local candidate evidence, not a cloud result or physical test.

## Branch workflow
.github/workflows/folio-nooir-1.6.8-cloud.yml runs on development-branch and cloud-continuation pushes or manual dispatch. Ubuntu 24.04 and Python 3.12.10; recursive submodules; full host CTest; then C3 compilation if tests pass. It uploads test log and matching BIN/ELF, manifest, tool record, and firmware log. It invokes no upload target and uses no cross-run PlatformIO cache, avoiding stale package/SCons mismatches. The manifest now selects the final RAM and Flash linker measurements rather than the first intermediate lines.

## Reusable cloud setup

From the repository root, run `scripts/cloud/setup_folio_nooir_cloud.sh` and then source `scripts/cloud/activate_folio_nooir_cloud.sh`. Setup provisions managed Python 3.12.10 and pioarduino PlatformIO Core 6.1.19 in the ignored `.codex-cloud/` directory. It checks the FreeInk SDK gitlink and the Nooir patch SHA-256 before setup completes. TLS verification remains enabled.

Use `scripts/cloud/run_host_regression.sh` for a fresh local host build in a unique ignored directory, and `scripts/cloud/build_original_x4_c3.sh` for a C3-only build with a commit-specific, no-overwrite cloud output path. GitHub Actions remains the source of reviewed clean-run evidence. The Linux SDL2 smoke workflow is `.github/workflows/folio-nooir-1.6.8-cloud-simulator.yml`; it runs separately from firmware validation.

For the reusable `Folio-Nooir-C3` environment, mount repository ID `1323697471` at `folio-nooir` and check out `refs/heads/codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`. Its Linux packages are `build-essential`, `cmake`, `ninja-build`, `pkg-config`, `libsdl2-dev`, `libssl-dev`, `xvfb`, `xdotool`, `x11-utils`, and `imagemagick`. Enable the package-manager network preset and permit `github.com`, `api.github.com`, `codeload.github.com`, `raw.githubusercontent.com`, `objects.githubusercontent.com`, `release-assets.githubusercontent.com`, `platformio.org`, `api.registry.platformio.org`, `registry.platformio.org`, `dl.registry.platformio.org`, `espressif.github.io`, `dl.espressif.com`, and `downloads.arduino.cc`. Keep TLS certificate verification enabled. The environment editor must publish/promote this configuration for later tasks; the current Cloud task controls do not expose an environment rename or publication action.

## Manual clean-cloud reproduction
1. Check out branch and submodules:

       git clone --branch codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02 --recurse-submodules https://github.com/toshio2011/folio-nooir.git folio-nooir-1.6.8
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
       sudo apt-get install -y build-essential cmake ninja-build pkg-config libssl-dev
       cmake -S test -B build/test -G Ninja -DCMAKE_BUILD_TYPE=Release
       cmake --build build/test --parallel 2
       ctest --test-dir build/test --output-on-failure --parallel 2

4. After tests pass, compile only:

       pio run -e gh_release_nooir168_dev_x4 -j 2

Firmware output is under .pio/build/gh_release_nooir168_dev_x4/. Record commit, BIN/ELF hashes, flash/RAM, tool versions, and test result.

## Cloud validation — run 46844624822

- Source commit: `45a9f2cb44059e44e075a058a75ed2241d22b3bc` on `codex/folio-nooir-1.6.8-development`.
- Clean Linux host regression: **859/859 passed**. Job `143338631026`; host log artifact `15587372335`.
- Original X4 ESP32-C3 build: **passed** with profile `gh_release_nooir168_dev_x4`. Job `143339976636`; firmware artifact `15587382938`.
- GitHub-reported firmware artifact ZIP SHA-256: `ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1`. The original firmware artifact ZIP and its BIN/ELF members have not yet been independently rehashed from recovered bytes in this Cloud continuation.
- Build manifest/log report `firmware.bin`: 6,082,816 bytes, SHA-256 `461a93cb183bf25f290c5b8c71bc6c66796fa56d500ace2a99a9b9e56ce29b3a`.
- Build manifest/log report `firmware.elf`: 94,153,328 bytes, SHA-256 `97b8dc90a874c6e20dbff98e58cc17848fc19983886f8dc8739b3c597cb59cc0`.
- Final firmware log: 6,068,661 / 6,553,600 app bytes (92.6%); 69,252 / 327,680 static RAM bytes (21.1%).
- The uploaded manifest captured earlier intermediate values (12.4% RAM and a 15.5% flash line). The final log contains the correct linker summary; the workflow selector is fixed on the isolated cloud-continuation worktree. This correction does not replace or rebuild the existing candidate. A separate recovery workflow is being used to compare the artifact members against the manifest and retain the original candidate under private Git LFS.
- Artifacts expire 2027-03-02. No physical-device validation is established by this run. Full run evidence is in [the cloud validation investigation](../investigations/FOLIO_NOOIR_1.6.8_CLOUD_VALIDATION_2026-12-02.md).

The 719/719 result from 2026-11-30 predates current integration. Earlier configure/build failures below are historical and were resolved before the successful 859/859 run. Physical Bookish/Reader/BLE testing remains pending.


Cloud configure note from run 46830088071: the first attempt exposed a host-test dependency on .pio/libdeps for ArduinoJson. The standalone test project now fetches the same pinned ArduinoJson v7.4.2 directly, so host configuration does not require the firmware package setup. The failed attempt ran no test binaries and skipped the firmware job. https://github.com/toshio2011/folio-nooir/actions/runs/46830088071


The root test CMake project generates its ignored English i18n headers into build/test/generated/i18n during configuration. The checked-in generator uses its lightweight YAML parser and Python standard library, so no extra host pip package is needed.

Cloud finding from run 46830534578: CMake configuration succeeded after pinning ArduinoJson, but compilation failed because SettingsGroups.h needs generated I18nKeys.h. CMake now generates these headers in its build tree and adds that directory to the host-test include path. No CTest cases ran and the firmware job was skipped. https://github.com/toshio2011/folio-nooir/actions/runs/46830534578

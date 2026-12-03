# Picco Cloud build environment

This is a reusable owner-review specification for the common S3 Cloud environment. Picco is an additional build profile in the S3 checkout; do not create a third per-device Cloud image. Keep profile output paths separate and keep PlatformIO caches task-local until an owner publishes a shared configuration.

## Pinned common toolchain

| Component | Pin / requirement |
| --- | --- |
| OS for CI | Ubuntu 24.04 |
| Python | 3.12.14 |
| PlatformIO Core | pioarduino 6.2.0.post1 |
| Python support package | semantic-version 2.10.0 |
| Espressif platform | pioarduino 55.03.37, fetched by the immutable URL in `platformio.ini` |
| Arduino-ESP32 | 3.3.7 |
| ESP-IDF components | 5.5.0+sha.87912cd291 |
| esptool | 5.1.2 |
| Xtensa compiler | 14.2.0+20251107 |
| CMake / native build | CMake, GCC/G++, pkg-config, OpenSSL development files |
| SDL2 | SDL2 runtime and development headers; `libsdl2-dev` on Ubuntu 24.04 |
| headless UI | Xvfb and xauth for CI SDL2 interaction |
| SDK pins | `freeink-sdk` 958720659ea289ae325e83db20049d0ea844800d; `freeink-sdk-s3` 4d01f71ec5f322987cad4a309684ae2f6f6dc047 |

The ESP-IDF version reported by the installed platform package is 5.5.2; its bundled Arduino library package identifies components as 5.5.0+sha.87912cd291. Retain the package pin and submodule gitlinks from `platformio.ini`; do not resolve newer branches during reproduction.

## Isolated targets

- Picco firmware: `nooir167_picco_exp`, outputs under `.pio/build/nooir167_picco_exp/`.
- Picco host simulator: `simulator_nooir167_picco`, outputs under `.pio/build/simulator_nooir167_picco/`.
- Existing Pro and Classic environments retain their own names and build directories.
- Install Python packages in a virtual environment. Keep `PLATFORMIO_CORE_DIR`, temporary downloads and caches inside a task-local `.cloud/` directory.
- On the current Cloud image, SDL2 runtime libraries are present but SDL2 headers, CMake and Xvfb are absent. CI installs those packages on an ephemeral Ubuntu runner. No shared image or environment configuration was changed.

## Reproduction

From the repository root, after checking out the source commit and verifying both SDK gitlinks:

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install 'pioarduino==6.2.0.post1' 'semantic-version==2.10.0'
mkdir -p .cloud/platformio-home .cloud/tmp
export PLATFORMIO_CORE_DIR="$PWD/.cloud/platformio-home"
export TMPDIR="$PWD/.cloud/tmp" TMP="$PWD/.cloud/tmp" TEMP="$PWD/.cloud/tmp"
python -m platformio run --environment nooir167_picco_exp --jobs 2
python -m platformio run --environment simulator_nooir167_picco --jobs 2
```

Run host reader checks on Ubuntu 24.04 with SDL2 development files and Xvfb:

```sh
xvfb-run -a python scripts/run_classic_sdl2_reader_smoke.py --picco \
  --output "$PWD/.cloud/picco-reader"
```

The `picco-cloud-validation.yml` workflow is the current hosted path for clean builds and simulator checks. Firmware and simulator profiles build in separate matrix jobs. CI enables PlatformIO strict SSL. For the current managed Cloud image only, pioarduino's bundled certifi file did not trust the configured GitHub proxy; a task-local link to the system CA trust bundle restored downloads without disabling TLS verification. Do not change `SSL_NO_VERIFY`, shared CA config, network policy or other workstream environment settings.

## Owner review boundary

This file proposes a package and toolchain specification only. It does not modify the shared Cloud image or request additional persistent dependencies. If the owner chooses to update that image, keep the existing Pro/Classic setup and add CMake, SDL2 headers, Xvfb and xauth to the common Linux build environment; retain the Python/PIO/SDK pins above. GitHub Actions remains the simulator path until those packages are available in an approved shared image.

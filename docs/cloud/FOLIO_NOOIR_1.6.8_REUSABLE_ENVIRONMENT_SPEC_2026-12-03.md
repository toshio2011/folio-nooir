# Folio Nooir C3 reusable Cloud environment

**Prepared for review:** 2026-12-03

**Repository:** `toshio2011/folio-nooir` (GitHub repository ID `1323697471`)

**Environment name:** `Folio-Nooir-C3`

This is the exact configuration for the reusable development environment. The current task instance is not that reusable environment: its controls do not expose environment rename or publication, its repository is not mounted, and its shell HTTPS requests are not completing. Do not treat this task instance as proof that the named environment exists, is published, or has working network access.

## Source and device scope

| Setting | Value |
| --- | --- |
| Repository | `toshio2011/folio-nooir` (`1323697471`) |
| Checkout ref | `refs/heads/codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02` |
| Repository mount | `folio-nooir` |
| Verified starting ancestor | `45a9f2cb44059e44e075a058a75ed2241d22b3bc` |
| Device targets | Original X4 and X3, ESP32-C3 shared application workstream |
| Python | `3.12.10` |
| PlatformIO Core | pioarduino `v6.1.19` |
| Firmware profile | `gh_release_nooir168_dev_x4` |
| Espressif32 platform | pioarduino `55.03.37` |

The continuation branch is deliberately separate from `codex/folio-nooir-1.6.8-development`. Check the current branch head before updating the environment ref; keep the verified source ancestor in this record even as reviewed continuation commits are added.

## Environment settings

Configure a Linux environment with these packages:

```text
build-essential
cmake
ninja-build
pkg-config
libsdl2-dev
libssl-dev
xvfb
xdotool
x11-utils
imagemagick
tesseract-ocr
```

Select the `package_managers` network preset and use this restricted host allowlist:

```text
github.com
api.github.com
codeload.github.com
raw.githubusercontent.com
objects.githubusercontent.com
release-assets.githubusercontent.com
platformio.org
api.registry.platformio.org
registry.platformio.org
dl.registry.platformio.org
espressif.github.io
dl.espressif.com
downloads.arduino.cc
```

Do not add environment variables, secret bindings, or network-secret bindings. Keep certificate and hostname verification enabled for every HTTPS client. The scripts use normal verified TLS defaults and do not configure insecure TLS overrides.

## Setup and startup

At repository root, run the committed setup, then source the activation script in each interactive shell:

```bash
bash scripts/cloud/setup_folio_nooir_cloud.sh
source scripts/cloud/activate_folio_nooir_cloud.sh
```

The setup creates a project-local `.codex-cloud/` runtime, requires the Cloud base `uv` command, installs managed Python `3.12.10` and pioarduino PlatformIO Core `6.1.19`, validates the FreeInk SDK gitlink and verifies the Nooir patch checksum. The source Cloud runtime used for this task provides `uv` at startup; check `command -v uv` in a newly published environment before running setup. It does not modify the pinned SDK checkout. The startup script activates that environment and sets UTF-8, PlatformIO Core location, and locale variables.

Pinned SDK details are maintained in `docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md` and checked by `scripts/cloud/setup_folio_nooir_cloud.sh`:

- FreeInk SDK: `958720659ea289ae325e83db20049d0ea844800d`.
- Nooir patch: `patches/freeink-sdk/nooir-1.6.7_20261120_04.patch`.
- Patch SHA-256: `3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f`.
- PlatformIO platform package: pioarduino Espressif32 `55.03.37`; Arduino `3.3.7`; ESP-IDF `5.5.2`; C3 RISC-V compiler `14.2.0+20251107`; SCons `4.8.1` (platform package `4.40801.0`).
- Library pins: ArduinoJson `7.4.2`, QRCode `0.0.1`, PNGdec `1.1.6`, JPEGDEC commit `86282979224c8a32fd51e091ed5a35b0c699a52b`, WebSockets `2.7.3`, Arduino-wolfSSL `5.7.2`, NimBLE-Arduino `2.5.1`. ESP-IDF component hashes and versions are locked in `dependencies.lock`.

Run host checks with `scripts/cloud/run_host_regression.sh`; compile the C3 profile with `scripts/cloud/build_original_x4_c3.sh`. Reviewed clean regression and firmware evidence must come from `.github/workflows/folio-nooir-1.6.8-cloud.yml`. Native SDL2 X3/X4 simulation is a separate workflow at `.github/workflows/folio-nooir-1.6.8-cloud-simulator.yml`; actual C3 QEMU boot evidence is separate from host SDL2 evidence.

## Network verification and publication steps

Current task environment observation: status is current and reports an enforced **unrestricted** policy, no secrets or environment variables, and only an SSH portal. It is not the named reusable environment. A restricted-policy request for this task instance did not receive confirmation; status afterward still showed unrestricted, so no setting changed. The inherited shell proxy failed (`000`). Separate read-only HTTPS checks outside that sandbox path, with ordinary certificate validation on, returned HTTP `200` for `https://github.com/`, `https://api.registry.platformio.org/`, and the exact pioarduino Core `v6.1.19` archive URL after its redirect to `codeload.github.com`. This verifies those current-task direct routes, not the named environment or its future restricted allowlist.

After publishing, verify from the named reusable environment with ordinary HTTPS requests, for example:

```bash
curl --fail --show-error --location --proto '=https' --tlsv1.2 https://github.com/
curl --fail --show-error --location --proto '=https' --tlsv1.2 https://api.registry.platformio.org/
```

If a domain is blocked, inspect the environment network diagnostics and add only a specifically required trusted hostname through the environment settings review. Do not use `curl -k`, `--insecure`, `GIT_SSL_NO_VERIFY`, a PIP trusted-host option, or a wider unrestricted policy.

### Manual environment editor actions

1. Open **Codex Cloud → Environments** and create or edit `Folio-Nooir-C3`.
2. Attach repository ID `1323697471`, mount it at `folio-nooir`, and select the continuation ref above.
3. Add the listed Linux packages, `package_managers` preset, and exact restricted hostname allowlist.
4. Leave all environment variables and secret bindings empty. Set the startup instruction to the two setup/activation commands above (setup once after a clean environment; activate in each new shell).
5. Review the resulting configuration, publish it as a reusable environment, and verify network access and the SDK/patch checks from a new task using that environment.

The environment settings editor or a new task provisioned from the published environment is required to complete and verify publication; current task controls cannot do that. No personal or local-only data is needed for the environment.

## Follow-up observation from the continuation task — 2026-12-03

The selected task instance reports environment ID `ccarenv_b64_Y2NhcmVudl9jZDU4OGIxYzQ5Mjg4MTkxOGEzZDY1ODYyZWQ2ZWRlNQ`, source configuration version `cecfgver_6b11e493f6a08193b3c6109a6f278c37`, and enforced **unrestricted** networking. Its latest published configuration is `cecfgver_34586318853081938cd4d11f4ff255a8`, which is newer than the configuration snapshot running this task. The running instance has no secret bindings, runtime variables or outbound identities; `NOOIR_ARCHIVE_WRITE_TOKEN` is therefore not available to this task even though the user reports configuring it in the newer environment configuration. No environment settings were changed.

Observed package state against the package list above:

| Package | Observed |
| --- | --- |
| `build-essential` | installed |
| `cmake` | missing |
| `ninja-build` | missing |
| `pkg-config` | missing |
| `libsdl2-dev` | missing |
| `libssl-dev` | installed |
| `xvfb` | missing |
| `xdotool` | missing |
| `x11-utils` | installed |
| `imagemagick` | installed |
| `tesseract-ocr` | installed |

`uv` is present. The shell reports Python 3.12.14, and PlatformIO is absent; the required Python 3.12.10 and pioarduino PlatformIO Core 6.1.19 are therefore not provisioned in this task instance. The source still pins FreeInk SDK `958720659ea289ae325e83db20049d0ea844800d` and Nooir patch SHA-256 `3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f`.

The configured `HTTP_PROXY`/`HTTPS_PROXY` host is `proxy:8080` (no credential values were read). Its hostname resolved to `172.31.0.109`, but the TLS-verified request to `https://api.registry.platformio.org/` could not open a TCP connection to that proxy (`curl` exit 7, HTTP `000`). A read-only Git probe to the private archive also failed at proxy TCP connection before authentication. TLS certificate verification remained enabled; no TLS handshake occurred. Direct registry or archive routing is not an authorized workaround under this configuration. No dependency installation was attempted after this failure. An environment owner needs to start a task from the newer published configuration, review/publish the exact package-manager preset and hostname allowlist in this document, then verify from that task.

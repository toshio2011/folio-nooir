# S3 shared Reader touch policy validation — 2026-12-04

## Source and ownership

The authoritative shared Reader touch policy is C3 commit `32e04ef75ecd7f4a1b01de27ba06718f58af4ff2`; its simulator follow-up is `d8eb63a94901744beed724528a03a4614c73de34`, and the C3 roadmap update is `55dc458ce1605556217b88ee350be0760906f23d`. S3 consumes the common `ReaderTouchGesturePolicy` and shared frontlight-panel action. The policy header is byte-identical at S3 `4f40fb0193ed28bf2a5072ae0431168207ad90ad` (SHA-256 `220cb9953a065087b7953586cfb0115cf748abf2cfc42bc47e6f245ff298f0b1`). S3 retains only board/input/render adapters, including the touch transition gate that rejects a contact spanning a lock-state change. It does not add a parallel gesture settings model.

The shared policy retains whole-Reader touch lock, configurable vertical shortcuts, the legacy top-edge menu priority, frontlight panel action, modal/drawer ownership, orientation-transformed logical coordinates, and same-frame input coalescing. Pro physical buttons and its capacitive Home key remain available for recovery. Classic remains button-only. Format-specific Reader actions remain in their existing activities.

## S3 exact-source checks

All evidence below is from S3 source `4f40fb0193ed28bf2a5072ae0431168207ad90ad`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.

| Validation | Result | Limits |
|---|---|---|
| Full host CTest | 752/752 passed (final run log retained in the private evidence bundle) | Host tests; not device execution |
| Pro firmware QEMU | Passed EPUB, TXT, XTC, XTCH, CBZ lifecycle, touch lock inertness, physical page navigation, and cold restart position restoration; evidence `.cloud/qemu/runs/pro-touch-policy-4f40fb01/evidence.json` | QEMU X4 Pro model; its touch/memory peripherals are simulated |
| Classic SDL2 five-format smoke | Passed EPUB, TXT, XTC, XTCH, CBZ page turns, Reader exit and reopen. Report `.cloud/sdl2/runs/classic-touch-policy-4f40fb01/report.json` | Host simulator only |
| Classic SDL2 Reader settings | Passed button navigation, 14→16 pt reflow, persistence and simulator restart. Report `.cloud/sdl2/runs/classic-settings-4f40fb01/report.json` | Host simulator only |
| Pro firmware build | Passed; app-only BIN SHA-256 `d88b94ee3f06a1a36f949cfaf92a9f17258f4394e53a81ec1d1609c2e97498cd`; ELF SHA-256 `1e1271729ec1c2a5c7ded12e35da4cf5e09855eafb47522ad922a204fd0ea536`; map SHA-256 `34a66a7f866981532efebe5cd71b4c65d04b3b9300a38ed66561e5e3b022aacb` | No device write; 94.8% application flash, 30.3% static RAM, 53.97% DIRAM, dedicated IRAM 100% |
| Classic firmware build | Passed; app-only BIN SHA-256 `6db71dd08970b7090502f6054f44f7d7e56479623d3c196b9013edf32132e427`; ELF SHA-256 `b32e5a1028f2465bdbb76fbddd96bf0a30b62d5f5adbb324535fa944d74a5f2a`; map SHA-256 `d03a6b52352937f68edd907f26ad48c0b2abe4180fde1080bed9585ba25d1255` | No device write; 94.8% application flash, 30.2% static RAM, 53.78% DIRAM, dedicated IRAM 100% |

Both SDK submodules are at committed revisions `freeink-sdk=958720659ea289ae325e83db20049d0ea844800d` and `freeink-sdk-s3=4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Builds used Python 3.12, pioarduino 6.2.0.post1, semantic-version 2.10.0 and the system CA bundle with TLS verification enabled. Firmware-write safeguards were set; flash and recovery were not performed.

Durable private archive: `folio-nooir/s3/checkpoints/2026-12-04-touch-policy-4f40fb01/bundle.zip` (149,587,299 bytes; SHA-256/LFS OID `486a6ae9f68c2736b868ab27dd5f59a61f4209633de838c69ab6c072bf8e50de`). Mandatory staged-pointer verification passed. Fresh depth-one clone at archive commit `2afe7bdd11de61ad0586ae2332c0e3265a8c2962` retrieved the LFS object; outer hash, ZIP integrity and all 323 embedded hashes passed. The BIN/ELF pairs remain app-only experimental artifacts, not flash instructions or public release files.

## Picco forward-port validation

Picco source received the shared-policy adapter fixes: Reader input polling now advances the touch-lock transition gate, and the simulator target explicitly enables the frontlight panel UI for its declared frontlight capability. GPIO6 function-switch assignments and tilt adapter behavior remain intact. The focused Picco host tests passed, including touch/power-on initialization and switch helper coverage. Firmware and SDL2 simulator builds passed; firmware writes and recovery were not performed.

Picco firmware compiled from production source ancestry `6b759caa`; its five-format SDL2 runner changes are published at Picco branch checkpoint `06554112` (validation-record commit `82b203d5`). Picco CTest/mock hardware helpers passed. The five-format SDL2 report verifies Reader enter/exit/reopen and page turns for EPUB, TXT, XTC, XTCH and CBZ; touch lock prevented page changes for every format, GPIO6 switch unlock enabled touch for every format, and swipe-down opened the shared frontlight panel in every format. The panel path selects `FAST_REFRESH`; the simulator does not emulate the physical partial-region e-paper waveform or ghosting. Firmware resource use was 5,942,742/15,138,816 application flash (39.3%), 93,216/327,680 static RAM (28.4%), DIRAM 160,298/341,760 (46.9%) and dedicated IRAM 100%. BIN/ELF/map SHA-256 values are recorded in the archive manifest. The runner isolates disposable XDG config/data/cache/state/runtime directories. A Picco SDL2 test does not expose a dedicated Back key; synthetic Back/Home key attempts did not close the Reader, while the final existing touch-gesture route passed the all-format suite. No production behavior was changed to accommodate that limitation. Physical switch and display validation remain deferred.

## Remaining work

- Complete durable LFS archival and fresh-clone verification of the exact-source S3 and Picco binaries, maps, build logs, CTest/QEMU/SDL2 reports, screenshots and checksums.
- Continue native-font, BLE, USB, Wi-Fi, SDMMC, sleep and memory work independently.
- Defer real touch, switch, tilt, e-paper partial refresh and ghosting validation to the consolidated physical acceptance session.

# Folio Nooir cross-device feature and evidence matrix

**Reference:** latest published C3 cloud-continuation commit `4e76082cbdbca26632fbb0d2fa1902c85a220633`, inspected read-only on 2026-12-03. Its inherited clean C3 regression/build evidence is from source commit `45a9f2cb44059e44e075a058a75ed2241d22b3bc` (859/859 host checks and a successful C3 compile); the later continuation adds reproducible cloud build and SDL2 smoke workflows. **S3 source checkpoint:** `e0f24c22fdf4ce9199f43bb400f16065dac80909`, based on exact firmware baseline `2756113f2ebd9e8c05cf33e817655f1883fa338f`. A C3 result never proves S3 behavior.

## Ownership

Nooir remains the application foundation for X3, original X4/C3, X4 Pro/S3 and X4 Classic/S3. C3/1.6.8 owns shared models, settings/persistence, reader actions, per-book overrides, presets, UI flows and library/product behavior. The S3 branch owns board profiles, native-font raster/render adapters, touch/button/tilt input, SDMMC/USB/BLE/Wi-Fi lifecycle, memory allocation, display/power integration and device-specific firmware update guards. CrossInk and CrossPoint are compatibility references; neither replaces Nooir architecture or existing behavior. Do not copy shared application models into S3 or merge branches prematurely.

## Feature parity

Legend: **C3 1.6.8** = state in the cited published source/handoff; **S3** = exact checkpoint state unless a separate candidate is identified. `source` means implemented in source; `host` means host-tested; `compiled` means firmware compilation; `emulator` means QEMU/SDL2; `physical` means actual device validation.

| Feature area | C3 1.6.8 state | S3 state / evidence | Ownership and remaining gate |
|---|---|---|---|
| Nooir 1.6.7 baseline formats, reader, persistence, Main/Lite, Web UI | Retained in shared source; current C3 clean suite reported 859/859 by user | Both S3 targets compiled at checkpoint; Pro QEMU exercised EPUB Reader only | Shared app; validate every format on S3/Classic SDL2 |
| Main, Lite, Original Spine, Bookish themes | Main/Lite and Original Spine are shared; Bookish is optional source feature | S3 build inherits baseline rendering; no full S3 visual validation | Shared theme/planner; S3-specific display adapter |
| Reader drawers, live preview, presets, per-book settings | Present in C3 1.6.8 source/handoff; host tests listed there | Not integrated into S3; Pro adapter remains input/render boundary | Shared model/action/persistence stays C3 owner; S3 waits on stable public contract |
| Font family/size, language and hyphenation management | Existing font selection plus local language/hyphenation packs implemented in C3 source | `.cpfont` retained; native TTF QEMU pass; static OTF passes only with separate CFF probe; UI fallback and publisher fonts pending | Shared selection/settings; S3 renderer/streaming/memory adapter |
| Native TTF/OTF and glyph cache | C3 font feasibility remains pending in cited handoff | Pro TTF pass; CFF candidate OTF pass; glyph cache observed (52 inserts, 0 evictions in OTF run); no physical validation | S3-only CFF config, compile Classic, measure RAM/flash/PSRAM |
| Independent status bars, Dark Mode, Text Darkness | Per-edge status controls and Text Darkness implemented in C3 source; broad whole-UI Dark Mode remains pending | S3 UI behavior not integrated/validated | Shared setting/model/render semantics; device adaptation only |
| Personal review, ratings, favorites, collections, journal/statistics | Implemented in C3 source; focused host evidence in 1.6.8 handoff | No S3-specific feature validation at checkpoint | Shared state and UI remain C3 owner; validate storage bounds on S3 |
| Clippings, highlights, annotations, auto-page-turn | C3 source has annotation and shared auto-turn work; formats differ by integration level | S3 uses inherited baseline clipping/reader; new 1.6.8 behavior not integrated | Shared model/actions; S3 render/input adapter |
| Sync Books / CrossPoint sync / Nearby transfer | Not complete in cited C3 handoff; CrossPoint contracts still to inspect | Not implemented/validated for S3 milestone | Shared protocol/state owner; S3 transport adapters later |
| Plugins / Plugin Hub | Pending in C3 handoff | Not implemented/validated | Shared plugin contracts and user-facing hub; hardware sandboxing later |
| Pro touch, gestures, lighting | C3 product model does not own S3 hardware | Pro touch profile compiled; QEMU font workflows pass; touch/lighting physical behavior untested | S3 adapter; shared drawer models remain C3-owned |
| Classic buttons and tilt-page-turn | C3 shared navigation semantics remain device-neutral | Classic firmware compiled touchless; no Classic firmware QEMU machine; Cloud SDL2 coverage is next gate | S3 GPIO/button/tilt adapter; preserve button navigation |
| BLE, USB, Wi-Fi, SDMMC, PSRAM, power | C3 reports its own C3-specific tests only | BLE-enabled profiles compile; Pro QEMU uses virtual SD/PSRAM; coexistence and physical cycles untested | S3 lifecycle/memory/network adapters; don't transfer C3 thresholds blindly |
| Safe firmware updates/recovery | C3 and S3 safeguards are profile-specific | Both safeguards enabled; manifests mark app-only/not-for-flashing; no flashing | S3 owner; exact-model backup/recovery review required before any separate write authorization |
| Cloud compilation | C3 user-reported clean 859/859 and successful compile at cited checkpoint | Both S3 BLE targets compiled under pinned cloud toolchain; hashes in PORT_HANDOFF | Independent profiles and artifacts; no automatic shared release |
| Simulator coverage | C3 native simulator/CTest coverage described in its handoff | Pro QEMU TTF/OTF/fallback evidence; Classic SDL2 cloud run not yet established | Keep QEMU Pro and SDL2 Classic evidence distinct |

## Explicit format and feature coverage

The C3 branch is the shared-application source of truth. The 1.6.8 additions below are source/host states as documented by the C3 handoff; the successful C3 binary predates some later local source additions, so it is not evidence that every listed item is firmware-integrated. The S3 checkpoint binaries likewise prove compilation only for their source revision.

| Capability | C3 1.6.8 source / evidence | X4 Pro / X4 Classic S3 state | Next parity check |
|---|---|---|---|
| EPUB, TXT, XTC/XTCH, CBZ reader and library baseline | Existing Nooir 1.6.7 behavior retained; C3 baseline regression and cloud build passed | Existing shared paths compile; Pro QEMU covers EPUB only; Classic SDL2 coverage is not yet published from this cloud environment | Exercise each format, reopen, progress and exit on both simulator profiles |
| Library, folders, collections, ratings, favorites and journal/statistics | Ratings, favorites, collections, journal and library work are implemented at varying source/host-test levels; large-library bounds remain open | Inherited baseline only; no S3 feature-parity run | Validate shared data contracts and storage bounds without duplicating library state |
| Clippings, highlights, notes, page annotations and auto-page-turn | Existing clipping store retained; page-only notes and shared auto-turn work have focused host evidence; per-format integration varies | Inherited baseline only | Test every supported format and Classic button navigation against shared actions |
| Main, Lite, Original Spine and Bookish themes | Main/Lite and Original Spine retained; Bookish is optional, implemented and host-tested at planner level | Firmware compilation only; no full S3 visual acceptance | Compare rendered geometry on Pro and Classic SDL2 while preserving Original Spine |
| Reader drawers, preview/reflow, presets, per-book overrides and status bars | Shared Reader model/activity changes exist in C3 source; focused host suites pass, but the newest all-source cloud compile is not established by the handoff | No duplicate S3 model; adapter integration pending | Consume the C3 public model/action contracts read-only and implement only S3 input/render adapters |
| Font management, languages and hyphenation | Existing font selection and local language/hyphenation pack management are in C3 source; online catalogs remain blocked on endpoint/format compatibility | `.cpfont` compatibility and TTF path preserved; static OTF/CFF candidate renders on Pro QEMU | Add publisher fonts and UI fallback through existing shared selection semantics; validate Classic SDL2 |
| Dark Mode and Text Darkness | Text Darkness is implemented in shared Reader settings; broad whole-UI Dark Mode remains pending | S3-specific appearance not validated | Verify grayscale/palette behavior and fallback on both S3 displays |
| Sync Books, Nearby and synchronization | CrossPoint-compatible sync and Nearby product contracts remain incomplete | BLE/USB transports compile in profile but sync/coexistence is not runtime-validated | C3 owns protocol/state; S3 contributes transport adapters only |
| Plugins and Plugin Hub | Pending shared application work | Not implemented/validated on S3 | Wait for C3-owned plugin contracts; S3 supplies sandbox/platform hooks only |
| Pro touch, gestures, sliders, contextual actions, lighting | Shared actions/drawers are C3-owned; Pro product controls remain an S3 adapter concern | Touch-capable profile compiles; QEMU touch used only in font workflows; lighting and full gesture behavior are unvalidated | Connect touch/slider/context input to shared actions without adding S3 menus |
| Classic buttons and tilt-page-turn | Device-neutral Reader actions remain shared | Classic profile is touchless and BLE-capable; physical buttons compile; SDL2 cloud flow and tilt behavior remain open | Preserve button mappings and validate tilt capability when simulator/physical evidence exists |
| BLE, USB, Wi-Fi, SDMMC, PSRAM and power management | C3 evidence is device-specific and does not transfer to S3 | Pro/Classic BLE builds compile; QEMU provides virtual SD/heap evidence only; coexistence, SDMMC and power are unvalidated physically | Measure internal heap/largest block/PSRAM and run lifecycle cases per device |
| Device update, recovery and cloud delivery | C3 and S3 packages must remain device-specific | S3 images are app-only, safeguards remain enabled, and no device has been flashed | Keep model-specific recovery and partition checks mandatory; no shared image composition |

## Evidence state discipline

For each feature, record separately: implemented, integrated, host-tested, firmware-compiled, emulator-tested, and physically validated. Do not promote a C3 status to S3 or an S3 host test to firmware runtime. Preserve source commit, toolchain, SDK pins, device profile, artifacts and simulator version with each result.

# Folio Nooir cross-device feature and evidence matrix

**Reference:** published C3 1.6.8 development commit `45a9f2cb44059e44e075a058a75ed2241d22b3bc`, inspected read-only on 2026-12-02. **S3 baseline:** `2756113f2ebd9e8c05cf33e817655f1883fa338f`. This matrix separates source presence, integration, test level and hardware evidence; a C3 result never proves S3 behavior.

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

## Evidence state discipline

For each feature, record separately: implemented, integrated, host-tested, firmware-compiled, emulator-tested, and physically validated. Do not promote a C3 status to S3 or an S3 host test to firmware runtime. Preserve source commit, toolchain, SDK pins, device profile, artifacts and simulator version with each result.

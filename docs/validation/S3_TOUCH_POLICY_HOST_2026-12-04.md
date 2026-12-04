# S3 shared touch policy host validation — 2026-12-04

## Source and scope

This validation applies to the local S3 working tree based on commit `f83a4c35` and its uncommitted touch-policy changes. The S3 SDK gitlinks remain unchanged. No firmware write, OTA action, stable merge, release, or physical device test was performed.

The policy accepts coordinates already transformed by the active renderer orientation. It has bounded, allocation-free classification for vertical swipes and rejects invalid geometry, short/diagonal gestures, disabled touch, devices without touch, inactive Reader contexts, overlays and open drawers. Gesture bindings are injectable to permit device/application configuration without a second menu model.

## Results

- Full host CTest suite: **754/754 passed**.
- Focused touch-policy tests: **8/8 passed**.
- The tests cover existing top-edge menu behavior, bottom-edge Home priority, swipe-up menu, frontlight capability gating, complete touch lock, modal/drawer priority, configurable bindings, portrait/landscape logical dimensions, and invalid/diagonal input.
- `MappedInputManager` caches and consumes one decoded swipe per input frame. Reader touchscreen lock gates taps, touch-down/drag, and swipe gestures while physical button input remains available. The dedicated Pro Home-key event remains available as a recovery route.
- Existing EPUB/XTC Reader Menu actions are reused. TXT and CBZ route the menu shortcut to their existing text-settings and view-mode actions. Classic, X3, and original X4 remain without touch capabilities and continue to use buttons.

## Current limits

The current C3 source does not publish a shared frontlight quick-panel action/model or persisted per-gesture settings. The policy recognizes and capability-gates a swipe-down frontlight-panel action, but no UI panel is opened yet. Runtime bindings are injectable; user-facing preference storage awaits the C3-owned settings contract. The Picco owner was asked to review the shared action/settings contract on PR #4.

The Pro firmware build was attempted with the existing pinned PlatformIO environment and TLS verification enabled. It stopped before compilation while installing Python dependencies into PlatformIO's isolated environment (`Failed to install Python dependencies into penv`, exit 2), consistent with the previously observed pinned bare-URL issuer validation issue. No TLS verification setting was disabled. Firmware compilation, QEMU touch-event delivery, physical touch, frontlight panel rendering, partial-refresh response, and Picco function-switch wiring are not validated by this host report.

## Recovery and follow-up

Re-run the Pro and Classic pinned builds once the secure PlatformIO penv bootstrap succeeds. Then connect the shared frontlight action/model and persisted gesture preferences after C3 owner review, wire Picco's function-switch unlock to the common lock setting, and validate all five reader formats with QEMU/SDL2 or mocked input. Keep physical acceptance separate from emulator evidence.

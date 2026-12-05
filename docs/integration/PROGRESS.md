# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Scope: one shared application foundation with distinct C3/S3 hardware adapters. This is development source, not a firmware candidate or release authorization.

## Current checkpoint

- Isolated checkout created at `/workspace/folio-nooir-unified-integration`; the mounted continuation checkout was left unchanged.
- Completed exact frozen-revision ancestry/count checks and a local pairwise path audit for C3, S3 and Picco. Detailed results and overlap decisions are in [THREE_WAY_SOURCE_SDK_AUDIT.md](THREE_WAY_SOURCE_SDK_AUDIT.md); the machine-readable file inventory is [THREE_WAY_AUDIT_MANIFEST.json](THREE_WAY_AUDIT_MANIFEST.json).
- Added an evidence-backed source queue in [QUEUE.md](QUEUE.md). C3 remains the provisional base.
- Started the first shared hardware boundary: a small compile-time model table records MCU family, runtime selection, PSRAM and native-font availability. Pin, input, display and power behavior remain adapter-owned. Host coverage is added for the five-model table.
- Kept C3's SDK pin separate from the S3/Picco SDK pin; no SDK revision is collapsed or replaced.
- Confirmed the isolated workspace is not ENOSPC-blocked. The original mounted checkout remains unchanged. The local image has `g++` but no CMake, Ninja or PlatformIO; the standalone C++20 profile smoke check passes, while the repository host suite cannot run here.
- Inspected the Actions workflow through GitHub: it supports `workflow_dispatch`, but the available GitHub connector exposes only Actions reads and reruns, not dispatch. To restore exact-source validation without desktop dispatch, the existing C3 validation workflow now includes the integration branch in its push filter.

## Validation and baseline status

- Parent C3 baseline at `13ec6a5`: Actions 47476056607 passed host regression 991/991, Original X4 production and QEMU-visible profile compilation, and QEMU boot smoke. Reported flash is 5,865,647 / 6,553,600 B; static RAM 69,524 / 327,680 B.
- S3 and Picco evidence is indexed in [QUEUE.md](QUEUE.md), including exact source checkpoints and run limits.
- Current S3 tip `0101b36` is two documentation-only commits beyond validated source `1fb48c6` (Actions 47479897489 passed). Current Picco tip `5bfcded` is two documentation-only commits beyond `5ac7aa1` (Picco Actions 47482185516 passed); the generic CI run was still in progress and newer runs were cancelled. These are source-level intake findings, not validation of this integration branch.
- The above are historical source baselines, not measurements of this integration change. Runtime internal/external heap, largest block, stack, page timings, library/CBZ timings and power have not been measured on matched devices. No strict device-specific regression budgets are set until those baselines are captured.
- Local CMake/Ninja host build passed; CTest passed 995/995 with 10 evaluation cases skipped by their existing policy. The profile header also passed a standalone `g++ -std=c++20 -Wall -Wextra -Werror -pedantic` smoke compile. The new integration commit has not yet completed Actions validation or a firmware build. No physical test is claimed; no device was flashed and no release was published.

## Next integration increments

1. Consume reviewed X4 Pro, X4 Classic and Picco build profiles while retaining two SDK gitlinks, C3 source exclusions/toolchain and all three partition/output identities.
2. Adapt board initialization, display, input, storage and power at HAL boundaries; keep C3 runtime X3/X4 detection and preserve each S3/Picco lifecycle path.
3. Continue the original 1.6.8 roadmap as small shared slices: sync/Nearby, plugins/resources/OTA, Home/Spine/Bookish, reader customization, annotations/journal/statistics, library performance, BLE/UI and native-font feasibility.
4. Record exact-source host, compile, simulator and physical results independently at each checkpoint; do not promote mock/emulator evidence to physical acceptance.

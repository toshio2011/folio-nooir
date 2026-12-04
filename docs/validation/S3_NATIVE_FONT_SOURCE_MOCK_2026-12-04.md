# Injected S3 native font source validation — 2026-12-04

## Scope and provenance

- Branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Production renderer source under test: `f83a4c35` (continuing the accepted streamed-source implementation from `1fbdf4db`). This milestone adds an isolated host test; it does not alter production firmware behavior.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Host toolchain: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0. No PlatformIO firmware build was needed for this test-only change.

## Results

The full configured S3/C3 host CTest suite passed **745/745** after adding five isolated injected-resource tests and seven deterministic IMU state-machine cases. The font target compiles the production `S3NativeFontFamily`, EPD adapter, FreeInk font implementation and FreeType sources, then supplies a random-access memory provider and tracked allocator. The separate tilt target compiles the production `HalTiltSensor` against a mock IMU.

The injected-provider cases verify:

- Valid TTF loading from the owning `std::unique_ptr<S3NativeFontSource>` overload, FreeType random-access reads, glyph rasterization and missing-glyph reporting.
- Malformed font rejection, short-read rejection, maximum-size rejection before any read, and provider destruction on success and each failure path.
- Stable resource identity/content fingerprint changes when a resource is replaced, exercising the invalidation key used by Reader section caches.
- Twenty-four successive family/size switches, each rendering a glyph, returning tracked allocations to baseline, and retaining a fixed 65,536-byte cache arena and fixed workspace allocation. Cache construction/destruction counts balance at completion.

One representative deterministic host run recorded 226 source reads / 254,697 bytes read, 419 µs for one load plus glyph render, and 4,044 µs for 24 family switches. The allocator reported 257,294 bytes peak tracked FreeType heap during the switch workload. These timings are host observations, not an embedded performance guarantee.

## Memory and performance limits

The host mock maps the glyph-cache allocator to ordinary host `malloc`; its 65,536-byte measurement demonstrates the configured fixed cache bound only. It is **not** a physical PSRAM allocation measurement. Likewise, host allocator high-water values do not establish ESP32 internal heap, largest-free-block, fragmentation, hardware loading latency or page-turn performance. Those require firmware QEMU/runtime instrumentation and ultimately physical acceptance. No full font copy is made by the injected source adapter; the test checks random-access provider calls and bounded source behavior.

The full suite command is `ctest --test-dir <build-dir> --output-on-failure`. The isolated executable emits GoogleTest XML properties including source read count, host latency, tracked heap high-water, cache bytes and repeated-switch totals. Generated test files remain in the disposable Cloud workspace; the reproducible test and this sanitized result record are in source control.

## Unchanged integration boundary

Publisher CSS `@font-face` parsing, EPUB resource identity/catalog and per-book preference serialization remain C3-owned shared contracts. This milestone validates the S3 renderer injection seam only. It adds no EPUB parser, format support, settings model, new document format or MOBI support. `1.6.8-dev` remains internal. No firmware binary was built or written, no shared Cloud configuration changed, and firmware-write safeguards remain enabled.

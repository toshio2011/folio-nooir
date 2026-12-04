# Folio Nooir external resource contract

**Status:** development contract; generated manifests are unsigned and remote installation remains disabled.

**Resource source checkpoint:** `779318a9565b807f11c0edf605a338f32d4a4b7a`, on `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`. Its latest integrated code checkpoint is `408572556d5828678e6df1275b5fdf5ab07176d1`.
**Updated:** 2026-12-04.

## Ownership and distribution

C3 owns the resource formats, pack generators, catalog compatibility rules, trust policy, and on-device validation and installation. Workstream E, the [official Nooir Website & Tools repository](https://github.com/toshio2011/nooir-website), will host versioned public catalogs and downloadable resources. That repository is currently empty, so this sanitized contract stays in Folio Nooir until its website integration is initialized.

Do not consume CrossInk catalogs directly. CrossInk source is useful for implementation reference, but its catalog source and keyset hashes are not this firmware's compatibility contract. A future network installer must use an allowlisted Nooir origin, authenticated catalog metadata, hash and size checks, verified downloads, staging, atomic publication, and rollback. The current build manifests explicitly say `unsigned-build-output`; they are not trust roots and must not enable online installation.

## Built-in resources and compatibility

- The production C3 profile `gh_release_nooir168_dev_x4` sets `custom_i18n_builtin_langs = en`. A generated profile check compiled only English interface strings; the other 30 supported UI languages remain available as generated SD packs. Missing translations resolve to the built-in English string.
- English Liang hyphenation remains compiled in. The other nine registered language tables (`de`, `es`, `fi`, `fr`, `it`, `pl`, `ru`, `sv`, `uk`) are serialized into packs from the checked-in generated trie headers. Existing language identities and the `hyphenationEnabled` setting are unchanged.
- No MOBI or other document formats are added. Fonts are not included until compatible publisher-font packs and licensing/resource limits are settled with the S3 owner.

| Resource | Format | Canonical SD path | Runtime contract |
|---|---|---|---|
| UI language | Flat UTF-8 YAML accepted by `lib/LanguageCache` | `/.crossink/languages/<lowercase-code>.yaml` | Validates language identity, source template hash, ordered keyset hash, UTF-8, key names, format strings, and 64 KiB cache-slot feasibility. Missing keys use English. |
| EPUB hyphenation | CPHY v1, 24-byte little-endian header plus Liang payload, CRC32 checked | `/.crossink/hyphenation/hyph-<code>.cphyph` | Only the nine registered non-English languages are packable; English stays built in. Install validates the trie, writes an inactive bank, verifies it, then publishes the commit marker. |
| Publisher fonts | Pending compatible font-pack contract | Reserved for the future Nooir catalog | No font payload is generated or installed by this checkpoint. |

The existing `.crossink` paths and settings remain authoritative. The hyphenation store reserves the final two 64 KiB UI language slots and preserves the existing C3 tail reservation. Pack names are case-sensitive; arbitrary CrossPoint paths are not accepted.

## Migration for existing users

Existing language preferences are stored by stable language code. The existing V1 numeric preference migration remains intact. A missing or invalid cached translation leaves the preference untouched and displays English; valid cached language slots continue to be opened against the compiled key schema, with English fallback for keys not present in an older cache.

The `hyphenationEnabled` setting and already-installed hyphenation banks are preserved. When a non-English CPHY pack is absent, explicit word-break markers continue to work and the reader uses the existing generic fallback behavior. The manager reports that the language pack is missing and accepts an SD copy at the canonical path. A copied pack is fully validated before the inactive bank is changed; interrupted writes retain the previously committed bank. This path does not rewrite the user's settings.

For a firmware release that removes the embedded non-English tables, its release bundle must include the nine CPHY files and instructions to copy them into `/.crossink/hyphenation/` before using the affected language. A staged Wi-Fi installer is future work; this contract does not claim that one is available yet. The generated offline bundle in this checkpoint is intentionally marked `complete: false` because compatible font packs remain pending.

## Generation and provenance

- `scripts/package_languages.py` filters source translations against the English keyset and C printf-format signatures, then creates 30 deterministic language packs. Its manifest records each translation source hash, pack hash, English source hash, keyset hash, source revision, and modified inputs.
- `scripts/package_hyphenation.py` reads the nine checked-in `lib/Epub/Epub/hyphenation/generated/hyph-*.trie.h` inputs and records each header SHA-256, generator SHA-256, payload SHA-256, full pack SHA-256, root offset, and CRC32 in `hyphenation-manifest.json`.
- Those trie snapshots were generated from `typst/hypher` commit `181f0a97bdb938b42f5557cf48cd57a38d24ae77`; the corresponding upstream notice is kept at `licenses/Typst-Hypher-NOTICE.txt`.
- `scripts/package_offline_resources.py` combines language and hyphenation resources in a reproducible ZIP. Its manifest lists individual files and checksums, marks the bundle incomplete while fonts are pending, and carries no signature.

The source checkpoint above is the base revision for this development output. The working tree was modified while packs were generated; therefore generated manifests identify their source tree as modified and must not be treated as release provenance. A release must regenerate them from a clean, exact source commit and have Workstream E publish the resulting signed catalog and artifact checksums. No private signing material, credentials, or archive details belong in this public contract.

## Capacity, heap, and lookup evidence

- The nine trie payloads total **323,454 bytes (315.87 KiB)**; their CPHY v1 files total **323,670 bytes** including nine 24-byte headers. All pack bytes match their checked-in header arrays exactly.
- Running `gen_i18n.py` twice on the same source snapshot and profile flags (`--strip-unused --builtin-langs all` versus `--builtin-langs en`) measured **325,882 bytes** versus **68,746 bytes** for generated string data plus offset tables, a **257,136-byte** source-data difference. Both runs retained the same 854 active keys and stripped the same 24 unused keys.
- A matched production-profile C3 build pair measured the linked result after externalizing UI translations and nine non-English hyphenation tables together. Baseline commit `0637298e3327a220d53c096f90d20993dfe4d904`, Actions run `47284016657`: **6,087,959 / 6,553,600 bytes app flash (92.9%)**, **69,372 / 327,680 bytes RAM (21.2%)**, BIN 6,102,112 bytes. Resource source checkpoint `779318a9565b807f11c0edf605a338f32d4a4b7a`, built by run `47307791365` at harness-only commit `92df462338117ad9549e41ec881e5f245e393266`: **5,765,121 / 6,553,600 bytes app flash (88.0%)**, **69,212 / 327,680 bytes RAM (21.1%)**, BIN 5,779,280 bytes. The matched net app-flash reduction is **322,838 bytes (315.27 KiB)**, leaving **788,479 bytes** in the app partition. The pair used the same production profile and pinned toolchain: Python 3.12.10, PlatformIO Core 6.1.19, pioarduino Espressif32 55.03.37, Arduino 3.3.7 / ESP-IDF 5.5.2, riscv32-esp-elf 14.2.0+20251107, and SCons 4.8.1. The after-build harness commit changed only test/workflow files; firmware source is the exact resource checkpoint.
- The source-data deltas above total **580,590 bytes** before link-time/code-size effects. They are not a substitute for linked app measurements. The measured **322,838-byte** result is for the combined UI-language and hyphenation externalization; it does not isolate each change's individual contribution.
- The generated C++ production-parser check validates all **30** UI language packs against the current compiled English source/keyset and confirms each fits the 64 KiB cache slot. The cache holds one active language snapshot, not all source YAMLs in heap.
- The nine CPHY assets were installed together by the host pack-store test with the C3 bank layout and 384 KiB tail reservation. All coexisted within the bounded bank without touching the language slots.
- Cold language-cache parsing uses a workspace statically bounded below 5,120 bytes. Cold CPHY trie validation is bounded below 14 KiB; it is released after install. Runtime lookup points into the mapped bank and does not copy trie payloads into heap.
- Host hyphenation fixtures retained their prior expected break scores. Per-language 5,000-case host fixture timings were:

  | Language | Embedded baseline (µs) | External pack (µs) |
  |---|---:|---:|
  | English | 6,743 | 6,519 |
  | French | 5,286 | 5,810 |
  | German | 7,465 | 8,071 |
  | Russian | 7,942 | 9,607 |
  | Spanish | 5,573 | 5,689 |
  | Italian | 5,895 | 5,100 |
  | Polish | 9,778 | 5,920 |
  | Swedish | 7,643 | 7,096 |

  These are host fixture timings; target latency remains pending. Target heap headroom and device lookup latency remain for Cloud firmware/runtime profiling and consolidated physical acceptance.

## Remaining validation gates before network installation

1. Profile target heap before/after pack installation and representative language lookup latency; the present heap figures are build-time static RAM, not runtime peak heap. Exercise missing, corrupt, interrupted, and rollback paths on target during consolidated acceptance.
2. Agree a public catalog signature algorithm, verification key distribution/rotation, compatibility version rules, and redirect/origin allowlist with Workstream E.
3. Keep staged install, checksum verification, cancellation, rollback, and old SD paths covered in the release acceptance matrix.

# Folio Nooir 1.6.8 — remaining scope reconciliation

**13 December 2026. Review proposal only.** Integrated source: `2f4e04d73f6b57570d4f39df7ee1e2982f73fb6d`. This supplements the existing roadmap; it does not remove approved requirements or claim physical acceptance.

| Area | Current status | Remaining work |
| --- | --- | --- |
| Bookshelf, drawer, settings and long press | Integrated; approved designs frozen | Exact candidate and device acceptance |
| Pro simulator focus | Passing PR #58 head dcc4485, run 49092595225 | Isolated harness-only branch codex/nooir-pro-focus-harness-only-20261213, commit 4d874ae; review and validate before intake |
| Tags, collections, folder thumbnails | Implemented per Master's latest source audit | Target memory, cancellation and error-path checks |
| Heatmaps, streaks, journal | Implemented per Master's latest source audit | Physical acceptance |
| Reader format controls | Implemented; profile builds pass | Five-format, touch/buttons, layout and physical checks |
| Progress, stats, individual Nearby books | Implemented; previous tests retained | Endpoint and hardware acceptance |
| Annotation and folder sync | End-to-end implementation not established | Agree trusted protocol, then implement and test |
| Resources | 20 existing bitmap review entries, 42 indexed upstream candidates, 10 generation slots; 30 UI packs stale | Download, regenerate, license, validate, sign; no production publication yet |
| Website | Mobile layout/offline PWA passed per Website report | Android ARM64 reference evidence, conversion parity and trusted device contract |
| Plugin Hub | Local read-only foundation | Decide exact agreed install/runtime scope; no untrusted code execution |
| Guides | Both languages drafted | Durable screenshots, physical instructions and PDF/EPUB publication |
| Archive | First draft bundle verified per Master | Review, exact-board recovery and approval |
| Performance | 1.6.7 host compatibility paused | Mandatory controlled comparison with official 1.6.7 on physical C3; per-profile appropriate baselines and target budgets on other hardware |
| Stable release | Not ready | Full physical, Quran, BLE, migration, recovery and performance gates |

Master's isolated checkout is blocked by its proxy; do not disturb dirty worktrees or repeat failed clone attempts. PR #58 contains the paused baseline experiment, not a required firmware feature. The isolated Pro harness branch has the exact script blob from successful dcc4485; exact new branch validation is not claimed. No source changes, merge, or automatic flashing authorized here.

## Proposed sync acceptance contract (not approved API)

Grounded at the source above: `lib/KOReaderSync/KOReaderSyncClient.h` exposes progress, global stats and reading sessions; `src/util/ClipFile.h` limits each book to 32 clippings, notes to 256 bytes and text to 1024 bytes. `src/sync/SyncFiles.h` provides CRC-checked tmp/bak persistence. `docs/integration/NEARBY_TRANSFER_RESUME_PROTOCOL_2026-12-05.md` describes single-file checkpointing with one 1 KiB buffer. CRC is not peer authentication. Reuse these contracts, do not invent an existing server endpoint.

1. Negotiate explicit versioned annotation and folder capabilities with a reviewed, authenticated endpoint; use verified TLS or a separately reviewed paired local transport. No fallback to unauthenticated clipping/file APIs. Account isolation and explicit opt-in required. Unsupported peers retain existing progress/stats and single-book transfer behavior.
2. Annotation identity must include content/document identity, durable record ID, revision and explicit deletion marker. Keep format-specific location (EPUB spine/position; raster/page notes as appropriate); do not assume page numbers survive reflow. Existing local clipping data must migrate losslessly. Respect existing text/note/count bounds, page small batches within measured C3 heap budget, acknowledge durable application only, retain unacknowledged changes, use replay-safe IDs and cursors. Conflicts must preserve both versions or require explicit user resolution; clock time alone is not authoritative. No silent eviction at capacity.
3. Folder transfer starts with a bounded paged manifest of supported book types, normalized relative paths, sizes and content digests. Reject absolute paths, traversal, ambiguous/colliding names and unsupported files; no device system folders. Explicit sender/receiver approval and free-space checks. Reuse existing single-file resume semantics where compatible, with authenticated manifest identity and final hash verification; persist a bounded progress checkpoint and publish each file atomically. Never silently overwrite or propagate deletion. Cancellation preserves completed files and clearly reports partial completion.
4. Acceptance: schema rejection, authentication/account mismatch, replay/reconnect, conflict and delete behavior, corrupt state recovery, path traversal, interrupted transfers, low heap/storage, coexistence with BLE, old-peer compatibility, exact device coverage. Document wire format, payload bounds and server implementation before firmware changes. No production endpoint, credentials, permission expansion or network execution created by this proposal.

Open decision: choose a supported server/paired peer transport after reviewing actual upstream capabilities. This document is a proposed safety/functional baseline, not a claim of upstream compatibility or a working feature. Keep Metalio and other 1.6.9 additions out of this release.

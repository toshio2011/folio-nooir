# Lexend bitmap matched build measurement

This file records the source/profile contract for the one refreshed PR #39 measurement.

- Agreed integration baseline: `fa080849fa9fca3fee7a6a1ebdef19ac5080e405`.
- Candidate change: the eight existing Noto Serif 12/14/16/18 pt regular/bold bitmap tables in this PR replaced by the validated Lexend Deca regular 400/bold 700 tables.
- Matched profile: standard `CI (build)`, PlatformIO C3 `default`; use the exact-head linked Flash/RAM summaries from each run.
- Preserved: Noto Serif italic/bold-italic and Arabic/Quran bitmap fallback; no runtime FreeType or settings/ID changes.
- Prior result on base `11c373a31bf1c876cb40a102229f17b5c8ca242e` is historical and must not be represented as the refreshed measurement.
- Candidate packages and the font-table comparison remain review evidence only; this is not approval to remove the fallback or promote an external resource.

No archive size is used as linked flash evidence.

# Lexend bitmap measurement baseline

Temporary exact-source baseline for the draft PR #39 font-table measurement.

- Baseline source: `fa080849fa9fca3fee7a6a1ebdef19ac5080e405` (the PR #39 agreed integration base).
- Build: standard `CI (build)`, PlatformIO `default` profile; capture the linked flash and RAM summaries from the exact-head workflow.
- Matched candidate: PR #39, same base and CI profile, changing only the existing Lexend/Noto Serif table comparison.
- Scope: Noto Serif regular/bold tables at 12/14/16/18 pt versus authentic Lexend regular 400/bold 700 tables at those same sizes. Preserve Noto italic/bold-italic and Arabic tables.
- This evidence-only baseline branch does not alter firmware or generated resources. Close the temporary PR after recording the paired results.

Do not treat an archive `size_in_bytes` value as linked flash usage.
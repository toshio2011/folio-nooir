# Native Noto Serif TTF review package

This review-only archive contains the four original, unmodified static TTF faces and their OFL 1.1 license. It is a native TTF package, separate from the CPFONT v4 bitmap candidates in the adjacent CrossPoint review directory. It is not a catalog entry or an installation-ready production release.

## Source and byte verification

Pinned source is `crosspoint-reader/crosspoint-reader` commit `c5f82709c00f76ef4fdd1e8995400c7947549c94`, tree `83fc7c934f3edc5edcc086c59e872d1953a30379`, under `lib/EpdFont/builtinFonts/source/NotoSerif/`. The face and OFL hashes match the S3 compatibility report and the pinned source. `package-manifest.json` gives per-file sizes, SHA-256 values, license provenance, family/styles, size range and script/fallback limits. Inside the ZIP, `NotoSerif/SHA256SUMS.txt` covers all four faces, OFL and manifest. The outer `SHA256SUMS.txt` covers the ZIP and sidecar manifest.

Archive: `NotoSerif-native-ttf-review-only.zip`
Bytes: 1,043,391
SHA-256: `f92268104950236ccdc1abee6108482eda80ac0e5318c6693b11a7fd8ea24f50`

The archive retains the exact face names expected by the bounded native resolver and a `NotoSerif/` family directory. The candidate manual SD location is `/.fonts/NotoSerif/` (or `/fonts/NotoSerif/` where that root is used). The manifest is package metadata only; it does not define a second catalog.

## Updated resolver and acceptance status

Folio Nooir merge `ba4a9decd56cd07c3ad5b73b481f6139c056ff52` includes native style-set discovery and physical 8–22 pt forwarding via merged PR #36. PR #36 passed exact-source profile builds for X4 Pro, X4 Classic and Picco, plus its host/simulator regression. The PR's evidence does not establish installation or full Reader rendering of this exact package on those devices. The S3 compatibility report also contains focused S3-branch adapter and Pro-QEMU evidence; that separate branch result is not a substitute for acceptance on the merged integration baseline.

S3/Picco owner acceptance remains pending, especially exact-package face selection/rendering, missing/malformed-face fallback, Arabic/Quran and mixed-script fallback, cold restart and SD/USB lifecycle, and physical display/heap/latency checks. X3 and Original X4 C3 are not claimed compatible by this native package; C3 bitmap resource distribution remains CPFONT-only. Keep embedded Noto Serif and existing fallbacks until the firmware replacement gates pass.

No firmware write, direct device install, production catalog change or public resource publication was performed.

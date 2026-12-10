# Resource candidate intake from Website PR #3

This directory consolidates existing review-only packages into the Folio Nooir repository. No resource is approved for firmware download, installation, or public catalog publication by this intake.

## Provenance and status

Source repository: `toshio2011/nooir-website`  
Source PR head: `a3627a12d49edc29468b2010c29b5d22de44a14a`  
Source workflow: C3 resource and font review handoff. Package contents are copied without regeneration.

- `1.6.8-dev-c3-resources-d47-20261208`: 30 language packs and nine CPHY packs; unsigned; current source commit `d47c2952ae49b0d46b60775ef92dc117881ecba0`; archive SHA-256 `ad1d6fe3cd014373b8f2146ffea05f0812360045c3a5a4b7bfe070c1fa21e83f`.
- `crosspoint-sd-fonts-m1-b4-r14`: CPFONT v4 Bitter and Noto Serif review archives; Lexend Deca source/license and coverage metadata only; compatibility and production acceptance pending.
- `native-noto-serif-ttf-c5f82709`: native Noto Serif TTF review archive; owner device, Arabic/Quran, lifecycle and performance acceptance pending.

Archive payloads are stored as `.base64` text so this repository-only intake preserves exact bytes using the available UTF-8 GitHub transfer path. Decode each file by removing `.base64`, then verify using the adjacent README and SHA256SUMS. The README/manifests/license files are retained verbatim.

The earlier `7a81` language/CPHY archive is omitted because the current `d47` candidate supersedes its pack payload and carries current-source compatibility metadata; this avoids storing the same generated packs twice. The Website browsing/link implementation is not copied here.

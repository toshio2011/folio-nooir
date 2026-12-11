# C3 resource review candidate — current integration

This is an unsigned review-only candidate generated for Folio Nooir source commit `d47c2952ae49b0d46b60775ef92dc117881ecba0`, tree `d3578aa09169e0f9825e215040c0218b746c66ea`.

- Archive: `candidate.tar.gz`
- Archive SHA-256: `ad1d6fe3cd014373b8f2146ffea05f0812360045c3a5a4b7bfe070c1fa21e83f`
- 30 language packs regenerated with the existing generator against the current English template/keyset; per-pack sizes and SHA-256 values are in the inventory and draft catalog.
- Nine CPHY packs reused byte-for-byte after the existing generator reproduced every asset hash; source and current compatibility metadata were refreshed.
- Existing MIT and Typst Hypher notices retained. Internal `SHA256SUMS.txt` covers the candidate contents.
- The offline ZIP remains explicitly incomplete pending compatible fonts. Authentication remains unsigned; the production catalog is unchanged and online installation is disabled.

The source transfer checkpoint `7736186d9bc5ddd5388f48fb3ce6eeab051b4f83` was used as the clean generator workspace. GitHub's exact compare from that checkpoint to the current integration showed no language or CPHY generator/input changes; the candidate metadata names the current commit and tree above. Focused resource pack tests, catalog validation, and archive checksums pass.

Review and extract with `tar -xzf candidate.tar.gz`, then verify the internal `SHA256SUMS.txt`. This is a Website review candidate, not an approved production resource package.

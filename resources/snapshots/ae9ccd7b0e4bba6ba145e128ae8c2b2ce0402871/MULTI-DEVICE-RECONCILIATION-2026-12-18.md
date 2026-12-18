# Production resource reconciliation — 2026-12-18

Status: HOLD — preparation verified, production activation not approved.

## Verified owner-machine checkpoint
- Draft release resources-stable-ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871: 59 payloads and five license attachments; owner-reported size and SHA-256 verification passed.
- All 59 catalog entries match the uploaded payloads. Three stable catalog signatures independently verified with OpenSSL, sequence 1 each.
- Public SPKI SHA-256: 0df836983ea03a9258775c80967c36f14f9acee4ca46b3068b829a2cf0babbfe.
- Preserve original signed bytes and private key offline. Never reuse sequence 1 for changed bytes; use next unused sequence per category/channel (at least 2 for replacements).

## Scope discrepancy resolved
Unified integration head checked at ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871. The December 4 resource contract explicitly limits original candidates to X3/X4 and 1.6.8-dev. Open [PR #91](https://github.com/toshio2011/folio-nooir/pull/91), head d489b4a9beeadd85c424c9c5d2e518fadb9112bc, deliberately retains that scope; its enrollment guide documents 59 managed packages, 15 native TTF faces and 15 extra CPHY packs as manual inventory, no approved dictionary. This is not evidence of all-device online install support.
AssetCatalog.h defines X3=1, X4=2, Pro=4, Classic=8, Picco=16. Current mask 3 is C3 only. ResourcePackageAdapter.cpp requires exact firmware compatibility ID. Shared hosting does not imply identical binary compatibility. PR #71 is a metadata bridge, not authenticated installation. PRs #4/#63/#40 provide Picco/native font or simulator evidence, not proof of production catalog installation for every category.

## Next gates
1. Reconcile PR #91 with shared bridge #71 and S3/Picco adapters: per-device language source/keyset, CPHY registry/storage, CPFONT v4 support or native font alternative, authenticated transport, install/rollback and sequence persistence. Obtain exact-source tests for each supported combination; do not blindly set mask 31.
2. Agree final firmware compatibility ID and regenerate only affected metadata; preserve identical payload hashes. Advance sequences and independently verify signatures. Existing draft payloads need not be reuploaded if unchanged.
3. Enroll public key and stable endpoints in approved firmware profiles; no private key in Git. Plugin Hub trust is separate and not automatically enrolled by resource signatures.
4. Resolve redistribution approval and notice/source delivery (see DISTRIBUTION.md and release-notices/README.md). Repository-wide immutable releases remain disabled pending impact review; branch protection already active.
5. Publish approved release assets before atomic catalog sidecar commit; test real download, cancellation, rollback, offline fallback, and physical acceptance. Website consumes the same canonical approved inventory. Complete manual/offline bundle and native resource distribution separately; no dictionary payload approved.

No firmware branch changes, catalog activation, release publication or new CI requested by this log.

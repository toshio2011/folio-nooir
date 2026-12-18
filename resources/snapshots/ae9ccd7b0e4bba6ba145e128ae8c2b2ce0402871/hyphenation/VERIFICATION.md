# Pinned upstream equivalence verification — 2026-12-18

Upstream typst/hypher revision 181f0a97bdb938b42f5557cf48cd57a38d24ae77. Firmware revision ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871.

Decoded upstream GitHub base64 binary content and parsed every byte literal in the pinned generated header. Compared upstream bytes after the four-byte root prefix, and compared the header root offset with the upstream big-endian root minus four.

| Code | Upstream bytes | Header bytes | Upstream root | Header root | Result |
|---|---:|---:|---:|---:|---|
| ru | 33344 | 33340 | 33327 | 33323 | exact |
| sv | 23595 | 23591 | 23510 | 23506 | exact |
| uk | 21312 | 21308 | 21293 | 21289 | exact |

This verifies upstream-to-header equivalence, not an independent reconstruction of the final signed CPHY assets.

NOTICE reconciliation: upstream 83126 bytes, original snapshot LICENSE.txt 83060 bytes. Full text comparison after removing trailing spaces/tabs on each line matched exactly. Preserved original snapshot and added UPSTREAM-NOTICE.txt in commit 9a3ace02e728f8854c4dbf00549b46fae65bb460; verified exact content and identical upstream Git blob 0f7c127ca3380225b82066c9506dc4ca225a4483. Include the verbatim upstream notice in distribution. No signed files changed.

Publication remains held pending final package verification, distribution obligations, font approval and production activation gates.

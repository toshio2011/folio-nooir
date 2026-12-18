# Resource roadmap alignment — 2026-12-18

Companion to MULTI-DEVICE-RECONCILIATION-2026-12-18.md; no replacement roadmap or new feature scope.

Reviewed pinned unified source ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871:
- docs/roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md: lines 6, 36–48, 100. CrossInk v2.0.0 and CrossPoint adaptation, Nooir foundation retained. CrossInk catalog/cache/pack parsers already adopted with attribution. C3 language/CPHY host evidence exists; upstream live keyset differs. Native C3 fonts require measured feasibility.
- docs/roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md: lines 15–17, 56. Unified plan and completion matrix govern convergence.
- docs/roadmaps/FOLIO_NOOIR_1.6.8_UPSTREAM_ADOPTION_MATRIX.md: lines 27–31, 50–56. Shared models, hardware-specific adapters, bounded storage, no competing catalog.
- docs/integration/FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md: lines 23, 29–30, 37, 42, 61–70. Preserve native S3/Picco rendering and compile-gated C3 native path; shared resource contracts and independent device validation.
- docs/integration/QUEUE.md: F-1 and U-1; stable family IDs, C3 bitmap and S3/Picco native paths, pinned upstream compatibility.
- docs/validation/S3_1.6.8_CHECKPOINT_AND_PHYSICAL_ACCEPTANCE_2026-12-15.md: native font physical gates remain.
- PR #91 head d489b4a9beeadd85c424c9c5d2e518fadb9112bc: C3-only signed enrollment, 59 managed and 30 manual inventory items (15 native TTF, 15 extra CPHY); no approved dictionary payload. PR #71 is shared metadata bridge.

Execution: reuse existing PR #91 and #71 rather than create competing manager. Inspect pinned CrossInk implementation (queue records d53849e1c620b7d600d9fe02b544fdf1534d4f51) and compare actual per-device Nooir language keyset, hyphenation storage/registry, font formats and authenticated install adapters. Establish compatibility per category and profile, not blanket mask 31. Keep native font/manual inventory and existing dictionary functionality distinct from approved online package availability. Preserve Nooir origins, signing, rollback and device safety. Confirm final compatibility ID; advance sequence for changed signed metadata; retain existing payloads. Website consumes canonical approved inventory. Complete offline/manual bundle and notices. No new CI, firmware edits, publication or upstream parity claims in this log. Exact CrossInk source comparison and latest Website branch evidence remain outstanding.

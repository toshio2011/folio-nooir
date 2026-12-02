# Folio Nooir 1.6.8 development

## Scope
This branch owns the shared Nooir application and original-X4/X3 C3-compatible workstream. Do not change the Pro/Classic S3 port, standalone Web Emulator, MihonNooir, original 1.6.7 release, or other worktrees.

## Read before continuing
- .skills/SKILL.md
- docs/roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md
- docs/roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md
- docs/milestones/FOLIO_NOOIR_1.6.8_DEV_HANDOFF_2026-12-01.md
- docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md
- Relevant docs/investigations, especially C3 native-build and Bookish rendering notes

## Safety
- Do not flash hardware, publish a release, merge to stable, or edit another workstream.
- Preserve every BIN/ELF candidate, manifest, log, host result, local-only file, and user simulator datum. Never overwrite a candidate.
- Keep source implemented, host-tested, firmware-compiled, and physically tested status distinct. Source code alone is not completion.
- Use pinned cloud instructions. The dedicated Actions workflow runs host regression before Original-X4 C3. Avoid repeated local production builds.
- Never invoke a flash/upload target.
- Keep the FreeInk SDK gitlink pinned and use its checked Nooir patch. Do not commit the dirty local freeink-sdk submodule.
- Do not stage .pio-home-wsl/, .tmp/, virtual environments, generated sdkconfig files, .cache/, .logs/, artifacts/, fs_* or personal simulator data.
- Retain Main, Lite, Original Spine, and optional Bookish. Preserve deterministic bounded drawing, partial redraws, C3 memory safety, reading stability, BLE lifecycle, and X3 compatibility.
- Record actual Actions results before claiming cloud validation.
- Keep local builds/dependencies/evidence on D:. Cloud runner files are ephemeral.

## Cloud build
Follow docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md for branch checkout, tool pins, CMake/CTest, and firmware profile. If a pin changes, update the guide and build investigation in the same change.

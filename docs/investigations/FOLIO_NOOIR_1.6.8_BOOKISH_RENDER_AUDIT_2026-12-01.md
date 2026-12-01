# Folio Nooir 1.6.8 — Bookish renderer audit

**Date:** 2026-12-01
**Scope:** Read-only rendering and geometry review of the optional Bookish spine style.

## Findings

The Bookish draw path uses fixed-size planner rectangles, four-point/three-point stack arrays, and bounded fillPolygon/drawLine/fillRect calls. The Bookish page-edge and paper geometry uses skewed polygons and a small number of leaf lines; it does not rotate or allocate per-book bitmaps. Shadows use bounded dither rectangles within the planner's gutter/shelf geometry. Rendering reuses the existing book-slot draw and partial refresh structure.

The SpineShelfPlanner host suite passed 35/35 and includes bounds/determinism cases. This is host geometry evidence only. Firmware compilation, pixel appearance, Main/Lite integration, actual partial-refresh correctness, display cost, and physical evaluation of the latest refinement remain pending.

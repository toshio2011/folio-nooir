# INX Realistic Bookshelf Attribution

This refinement uses INX as a geometry and rendering reference. No INX cover artwork, UI assets, or device photographs are included.

## Repositories and source revisions reviewed

- [inx](https://github.com/obijuankenobiii/inx), branch `release/1.0.20`, revision `e0eba7a4008b3cc6fb4015394acd508bdcd39a9d`; the photo-matching `src/activity/page/components/widget/verticalbookshelf/VerticalBookshelf.cpp` (blob `1867845af938de993e98bd35d3717a271bf79d43`) and companion three-row `src/activity/page/components/widget/bookshelf/Bookshelf.cpp` (blob `378fbb4aa94d91158ef61bbcb00428f00c6a974c`).
- [inx-pro](https://github.com/obijuankenobiii/inx-pro), branch `release/1.3.3`, revision `23e0f1d6290c1159ab0722e0f8dba8864e9b7995`; `src/activity/page/components/widget/verticalbookshelf/VerticalBookshelf.cpp` (blob `4979484fa1158739009c50c62a2b94e7fc8704b9`) and `src/activity/page/components/widget/WidgetRender.cpp` (blob `931eaf4919203f8ced7f2c2839cd44891803b5b4`).

## Source comparison and adapted concepts

The supplied photo matches INX `release/1.0.20`'s `VerticalBookshelf.cpp`: the code explicitly labels its ordering “Like the reference image,” uses two shelves with six books each, centers a forward-facing book in the upper row, uses a fixed per-slot height table, and reserves a low shelf front. Its geometry uses a 20 px outer margin, 15 px book gap, 10 px shelf front, and 20 px bottom lift.

Its narrow-spine page block uses `max(10, min(book height / 3, spine width))`; a forward-facing cover receives a shallower band. The body is painted first and the top page block is painted after it. A cached thumbnail is rendered with `cropToFill=true` and a top anchor. Missing thumbnails receive a rotated title on spine books. The companion display cache in `WidgetRender.cpp` uses asynchronous display caching and a shared widget cache namespace.

INX Pro `release/1.3.3` is not the exact photograph layout: its vertical shelf uses five slots per row and may choose a bottom front-facing book using `esp_random`. It retains the width-based narrow-spine page rule, cached crop-to-fill path, and missing-cover title fallback. Both repositories contain the MIT license copied below.

Folio adapts the matching INX width cue, constraining the result to the approved 15–25% page-block range. Its page painter uses the same integrated top paper, side rails, lower binding and deterministic fine vertical groove pattern, while preserving Folio's contrast-aware Light/Dark polarity. The existing cached cover crop is drawn in the body before the exposed pages; titles remain readable for coverless books. Folio keeps its own Main/Lite shelf planner, deterministic layout, touch/navigation geometry, settings IDs, bitmap cache, Bookish renderer and bounded drawing path. It does not use INX's full-frame per-book pixel allocation for the leaning effect or the Pro branch's random face-cover choice. No upstream cover artwork, product imagery, or bookshelf screenshot is copied into fixtures.

## License

Both reviewed repositories contain this MIT License notice:

```
MIT License

Copyright (c) 2025 Dave Allie

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

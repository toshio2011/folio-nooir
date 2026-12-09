# INX Realistic Bookshelf Attribution

This refinement uses INX as a geometry and rendering reference. No INX cover artwork, UI assets, or device photographs are included.

## Repositories and source revisions reviewed

- [inx](https://github.com/obijuankenobiii/inx), branch `release/1.0.20`, revision `e0eba7a4008b3cc6fb4015394acd508bdcd39a9d`; `src/activity/page/components/widget/bookshelf/Bookshelf.cpp` (blob `378fbb4aa94d91158ef61bbcb00428f00c6a974c`).
- [inx-pro](https://github.com/obijuankenobiii/inx-pro), branch `release/1.3.3`, revision `23e0f1d6290c1159ab0722e0f8dba8864e9b7995`; `src/activity/page/components/widget/verticalbookshelf/VerticalBookshelf.cpp` (blob `4979484fa1158739009c50c62a2b94e7fc8704b9`) and `src/activity/page/components/widget/WidgetRender.cpp` (blob `931eaf4919203f8ced7f2c2839cd44891803b5b4`).

## Adapted concepts

The Realistic planner now sizes the exposed page band from the actual spine width, following INX Pro's `min(book height / 3, spine width)` relationship, then clamps it to Folio's approved 15–25% range. The renderer keeps the existing order of painting a cached cover crop into the book body and painting the exposed page block above it. Coverless spines retain Folio's readable title fallback.

The following INX implementation details were reviewed but not copied: the two-shelf/five-book layout, random front-facing selection, the separate WidgetRender cache, and per-book full-pixel-buffer allocations for leaning. Folio continues to use its own Main/Lite planner, deterministic per-book choices, cached thumbnail resolver, navigation geometry, Bookish renderer, and bounded rendering path.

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

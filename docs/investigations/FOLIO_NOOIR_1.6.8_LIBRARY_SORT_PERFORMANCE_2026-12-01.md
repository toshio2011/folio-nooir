# Folio Nooir 1.6.8 — library sort performance audit

**Date:** 2026-12-01
**Scope:** Source-only audit of the new author/series sort path in FolioLibraryActivity. No source change or benchmark was made in this audit.

## Finding

FolioLibraryActivity::applyLibraryFilter sorts file indices, which avoids duplicating the full visible filename vector. However, for author/series ordering, the std::sort comparator calls cachedLibraryGroupKey for both sides on every comparison. That helper builds a path string, performs a linear BookMetadataOverridesStore::find, obtains a locked RecentBooksReadView, scans recent entries by path, and returns the selected author/series as a string. Comparisons can therefore repeat store lookups and path/key construction O(n log n) times. This is a static source inference; its impact has not been measured on target or a representative large library.

## Next steps

1. Keep the single filename catalog and index-backed visible list.
2. Before accepting author/series sorting for large libraries, resolve keys once per sort invocation or introduce a bounded/indexed lookup that does not retain duplicate full paths or long strings for every item.
3. Add focused host tests for key precedence (explicit author override, recent author/series, empty fallback), stable ordering, duplicate keys, directories, and bounded behavior.
4. Measure host and C3 sort latency, allocations/peak heap, and list responsiveness with small, typical, and large fixture sizes. Preserve filter behavior and folder navigation.
5. If safe pre-resolution cannot fit C3 RAM, keep metadata sort explicitly limited and do not remove existing title/filename sort.

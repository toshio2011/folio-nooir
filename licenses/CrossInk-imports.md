# CrossInk v2.0.0 subsystem provenance

Folio Nooir adapts the following reusable resource-pack components from CrossInk v2.0.0, tag `2cdd6117568c8877c3180d5fac8d5b20e55d1ac7`:

- `lib/AssetCacheStorage`, `lib/AssetCatalog`, `lib/AssetCompanionIndex`, `lib/HalFlashPartition`, `lib/HyphenationPack`, and `lib/LanguageCache`
- `lib/I18n/I18n.h` and `lib/I18n/I18n.cpp`
- `scripts/gen_i18n.py` (with Nooir's frozen language registry in `lib/I18n/languages.json`)
- `src/HyphenationPackStore.h` and `src/HyphenationPackStore.cpp`
- The local-pack selection, update, removal, and restart-safe menu flow in `src/activities/settings/HyphenationPackManagerActivity.*`, adapted to Nooir's existing `HalStorage`, `APP_STATE`, and activity APIs
- The SD language source refresh/removal actions in `src/activities/settings/LanguageSelectActivity.*`, adapted to Nooir's existing locale cache and English fallback
- the external-pack extension to `lib/Epub/Epub/hyphenation/LanguageRegistry`
- the coverage mapping in `lib/GfxRenderer/TextDarkness.h` and Reader-only Text Darkness option semantics
- the crash-safe sync state and pending queue in `src/sync/SyncFiles.*`, `SyncPending.*`, `SyncState.*`, `SyncParked.*`, and `SyncIds.*`

The upstream CrossInk MIT license is preserved in `licenses/CrossInk-MIT.txt`. Local adaptations retain Nooir's existing language identifiers, settings format, `HalFile` storage abstraction, and ten existing embedded hyphenators.

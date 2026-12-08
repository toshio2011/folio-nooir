# Scalable Reader font asset provenance

These assets are source inputs for the S3 FreeType reader adapter. They do not alter shared family IDs or settings; C3 owns that migration contract. Preserve the adjacent OFL 1.1 notices when redistributing these font files.

## Lexend Deca

CrossInk's public [`crossink-assets`](https://github.com/uxjulia/crossink-assets) commit `39335ffec6d63bd3b32b33cff459adcf062d54bf` lists Lexend Deca as a supported downloadable family and contains its four static style TTFs. To preserve 1 pt scaling without embedding four copies, the native S3 source uses the matching upstream variable font and license from [`googlefonts/lexend`](https://github.com/googlefonts/lexend), commit `20491885ca2cf7ffc556432973e7bdbc701952b5`, paths `fonts/deca/variable/LexendDeca[wght].ttf` and `OFL.txt`. CrossInk's static resources derive from this same upstream family. FreeInk `FtFont` applies the variable weight axis for Regular/Bold and synthetic slant for Italic/Bold Italic.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `LexendDeca[wght].ttf` | 175,928 | `d11c12298f431d7e416a1e615d33f2c2b98bda2318a0c186c8c94f08c2d90ce8` |

## Bitter

`Bitter[wght].ttf` and `OFL.txt` are copied unmodified from [`solmatas/BitterPro`](https://github.com/solmatas/BitterPro), commit `3238d7ae2cb0b564b81225d68b3c893a40b1d3ce`, path `fonts/variable/Bitter[wght].ttf` and repository-root `OFL.txt`. This is the same Bitter source commit documented by CrossInk's font asset metadata for its cpfont family. The variable `wght` axis supplies Regular/Bold; FreeInk `FtFont` supports synthetic Italic/Bold Italic when no `ital` axis exists.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `Bitter[wght].ttf` | 328,636 | `ef2b9a711fb02f1e5823b34da1b7450e0fc76793b7d733a8b41006e24916d4a7` |

All files were downloaded over HTTPS with certificate verification enabled. The selected scalable data totals **504,564 bytes** before generated wrapper overhead. Confirm bytes with `sha256sum` before use. Asset inclusion is not production registration: family IDs, legacy settings migration, reader defaults, fallback routing and bitmap-resource removal remain gated on the shared C3 contract and exact-source Pro/Classic validation.

#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
HYPHER_SOURCE_REV="181f0a97bdb938b42f5557cf48cd57a38d24ae77"

cd "$ROOT_DIR"

process() {
  local lang="$1"

  mkdir -p "build"
  mkdir -p "build/hyphenation-source"
  curl --fail --location --silent --show-error \
    "https://raw.githubusercontent.com/typst/hypher/${HYPHER_SOURCE_REV}/tries/${lang}.bin" \
    -o "build/hyphenation-source/$lang.bin"

  python scripts/generate_hyphenation_trie.py \
    --input "build/hyphenation-source/$lang.bin" \
    --output "lib/Epub/Epub/hyphenation/generated/hyph-${lang}.trie.h"
}

process en
process fr
process de
process es
process ru
process it
process uk
process pl
process sv
process fi

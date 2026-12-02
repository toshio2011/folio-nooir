#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
source "$ROOT/scripts/cloud/activate_folio_nooir_cloud.sh"
SOURCE_SHA="$(git -C "$ROOT" rev-parse HEAD)"
OUTPUT_DIR="${NOOIR_CLOUD_OUTPUT_DIR:-$ROOT/.codex-cloud/output/$SOURCE_SHA}"
FIRMWARE_OUTPUT="$OUTPUT_DIR/firmware.bin"
if [[ -e "$FIRMWARE_OUTPUT" ]]; then
  echo "Refusing to overwrite an existing cloud firmware candidate: $FIRMWARE_OUTPUT" >&2
  exit 2
fi
mkdir -p "$OUTPUT_DIR"
cd "$ROOT"
NOOIR_FIRMWARE_OUTPUT="$FIRMWARE_OUTPUT" pio run -e gh_release_nooir168_dev_x4 -j 2

#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
source "$ROOT/scripts/cloud/activate_folio_nooir_cloud.sh"
for tool in cmake ninja c++; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Missing host build tool: $tool. Install cmake, ninja-build, and build-essential, or run the GitHub Actions workflow." >&2
    exit 2
  fi
done

SOURCE_SHA="$(git -C "$ROOT" rev-parse --short HEAD)"
BUILD_DIR="${NOOIR_HOST_BUILD_DIR:-$ROOT/.codex-cloud/build/host-${SOURCE_SHA}-$(date -u +%Y%m%dT%H%M%SZ)}"
mkdir -p "$BUILD_DIR"
cmake -S "$ROOT/test" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR" --parallel 2
set -o pipefail
ctest --test-dir "$BUILD_DIR" --output-on-failure --parallel 2 2>&1 | tee "$BUILD_DIR/ctest.log"

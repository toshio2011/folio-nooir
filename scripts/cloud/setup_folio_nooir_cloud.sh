#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
CLOUD_ROOT="$ROOT/.codex-cloud"
PYTHON_INSTALL_DIR="$CLOUD_ROOT/python"
UV_CACHE_DIR="$CLOUD_ROOT/uv-cache"
VENV_DIR="$CLOUD_ROOT/venv"
PIO_CORE_DIR="$CLOUD_ROOT/platformio-core"
SDK_COMMIT="958720659ea289ae325e83db20049d0ea844800d"
PATCH_FILE="$ROOT/patches/freeink-sdk/nooir-1.6.7_20261120_04.patch"
PATCH_SHA256="3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f"
PIO_CORE_URL="https://github.com/pioarduino/platformio-core/archive/refs/tags/v6.1.19.zip"

if ! command -v uv >/dev/null 2>&1; then
  echo "uv is required to provision the pinned Python 3.12.10 runtime." >&2
  exit 2
fi
if ! git -C "$ROOT/freeink-sdk" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
  echo "FreeInk SDK submodule is missing. Run: git submodule update --init --recursive" >&2
  exit 2
fi

actual_sdk="$(git -C "$ROOT/freeink-sdk" rev-parse HEAD)"
if [[ "$actual_sdk" != "$SDK_COMMIT" ]]; then
  echo "FreeInk SDK revision mismatch: expected $SDK_COMMIT, found $actual_sdk" >&2
  exit 2
fi
if [[ ! -f "$PATCH_FILE" ]]; then
  echo "Nooir FreeInk SDK patch is missing: $PATCH_FILE" >&2
  exit 2
fi
actual_patch="$(sha256sum "$PATCH_FILE" | awk '{print $1}')"
if [[ "$actual_patch" != "$PATCH_SHA256" ]]; then
  echo "Nooir FreeInk SDK patch hash mismatch: $actual_patch" >&2
  exit 2
fi

mkdir -p "$CLOUD_ROOT" "$PIO_CORE_DIR"
export UV_PYTHON_INSTALL_DIR="$PYTHON_INSTALL_DIR"
export UV_CACHE_DIR
export UV_MANAGED_PYTHON=1
uv python install --no-bin 3.12.10
python_bin="$(uv python find 3.12.10 --managed-python)"
python_version="$("$python_bin" --version)"
if [[ "$python_version" != "Python 3.12.10" ]]; then
  echo "Expected Python 3.12.10, found $python_version" >&2
  exit 2
fi

if [[ -x "$VENV_DIR/bin/python" ]]; then
  existing_version="$("$VENV_DIR/bin/python" --version 2>/dev/null || true)"
  if [[ "$existing_version" != "Python 3.12.10" ]]; then
    rm -rf -- "$VENV_DIR"
  fi
fi
if [[ ! -x "$VENV_DIR/bin/python" ]]; then
  uv venv --python "$python_bin" "$VENV_DIR"
fi

export PLATFORMIO_CORE_DIR="$PIO_CORE_DIR"
if ! "$VENV_DIR/bin/pio" --version 2>/dev/null | grep -Fxq 'PlatformIO Core, version 6.1.19'; then
  uv pip install --python "$VENV_DIR/bin/python" --reinstall "$PIO_CORE_URL"
fi

printf 'Cloud toolchain ready: %s; %s\n' "$python_version" "$($VENV_DIR/bin/pio --version)"
printf 'FreeInk SDK: %s\n' "$actual_sdk"
printf 'Nooir patch SHA-256: %s\n' "$actual_patch"
printf 'Next: source %s/scripts/cloud/activate_folio_nooir_cloud.sh\n' "$ROOT"

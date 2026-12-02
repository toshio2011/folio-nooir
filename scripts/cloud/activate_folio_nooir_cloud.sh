#!/usr/bin/env bash

if [[ "${BASH_SOURCE[0]}" == "$0" ]]; then
  echo "Source this file in the shell: source scripts/cloud/activate_folio_nooir_cloud.sh" >&2
  exit 2
fi

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
VENV_DIR="$ROOT/.codex-cloud/venv"
if [[ ! -f "$VENV_DIR/bin/activate" ]]; then
  echo "Cloud toolchain is not initialized. Run scripts/cloud/setup_folio_nooir_cloud.sh first." >&2
  return 2
fi

source "$VENV_DIR/bin/activate"
export PLATFORMIO_CORE_DIR="$ROOT/.codex-cloud/platformio-core"
export PYTHONUTF8=1
export PYTHONIOENCODING=utf-8
export LC_ALL=C.UTF-8
printf 'Activated Folio Nooir cloud tools: %s; %s\n' "$(python --version)" "$(pio --version)"

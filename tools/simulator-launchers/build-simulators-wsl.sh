#!/usr/bin/env bash
set -euo pipefail
PROJECT=/mnt/d/fatiha/side/_worktrees/nooir-hardware-foundation-feasibility-20261127
DATA=/mnt/d/fatiha/side/_builds/nooir-hardware-foundation-20261127/local-simulator
mkdir -p "$DATA/logs" "$DATA/tmp" "$DATA/wsl-home" "$DATA/platformio-home-wsl" "$DATA/platformio-cache-wsl" "$DATA/xdg-cache-wsl" "$DATA/pycache-wsl"
export HOME="$DATA/wsl-home"
export PLATFORMIO_CORE_DIR="$DATA/platformio-home-wsl"
export PLATFORMIO_CACHE_DIR="$DATA/platformio-cache-wsl"
export XDG_CACHE_HOME="$DATA/xdg-cache-wsl"
export PYTHONPYCACHEPREFIX="$DATA/pycache-wsl"
export TMPDIR="$DATA/tmp"
export TMP="$DATA/tmp"
export TEMP="$DATA/tmp"
PIO=/home/fatiha/.platformio/penv/bin/pio
if [[ ! -x "$PIO" ]]; then
  echo "Existing WSL PlatformIO executable was not found at $PIO" >&2
  exit 3
fi
cd "$PROJECT"
for profile in simulator_nooir167_x4pro simulator_nooir167_x4classic; do
  stamp=$(date +%Y%m%d-%H%M%S-%3N)
  log="$DATA/logs/$profile-$stamp-build.log"
  echo "Building $profile once; log: $log"
  "$PIO" run -e "$profile" 2>&1 | tee "$log"
  bin="$PROJECT/.pio/build/$profile/program"
  if [[ ! -x "$bin" ]]; then echo "Build succeeded without expected executable: $bin" >&2; exit 4; fi
  sha256sum "$bin" | tee -a "$log"
done

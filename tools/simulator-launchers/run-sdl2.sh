#!/usr/bin/env bash
set -euo pipefail
PROJECT=/mnt/d/fatiha/side/_worktrees/nooir-hardware-foundation-feasibility-20261127
DATA=/mnt/d/fatiha/side/_builds/nooir-hardware-foundation-20261127/local-simulator
LAUNCH=/mnt/d/fatiha/side/_worktrees/nooir-hardware-foundation-feasibility-20261127/tools/simulator-launchers
case "${1:-}" in
  pro)
    PROFILE=simulator_nooir167_x4pro
    DEVICE=X4Pro-SDL2
    PORT=18080
    ;;
  classic)
    PROFILE=simulator_nooir167_x4classic
    DEVICE=X4Classic-SDL2
    PORT=18081
    ;;
  *) echo "Usage: run-sdl2.sh {pro|classic}" >&2; exit 2 ;;
esac
BIN="$PROJECT/.pio/build/$PROFILE/program"
SD="$DATA/virtual-sd/$DEVICE"
LOGS="$DATA/logs"
mkdir -p "$SD" "$LOGS" "$DATA/tmp" "$DATA/wsl-home" "$DATA/xdg-cache-wsl" "$DATA/xdg-config-wsl" "$DATA/xdg-data-wsl" "$DATA/xdg-state-wsl"
export HOME="$DATA/wsl-home"
export XDG_CACHE_HOME="$DATA/xdg-cache-wsl"
export XDG_CONFIG_HOME="$DATA/xdg-config-wsl"
export XDG_DATA_HOME="$DATA/xdg-data-wsl"
export XDG_STATE_HOME="$DATA/xdg-state-wsl"
export TMPDIR="$DATA/tmp"
export TMP="$DATA/tmp"
export TEMP="$DATA/tmp"
if [[ ! -x "$BIN" ]]; then
  echo "Simulator executable is missing: $BIN" >&2
  echo "Run the one-time Build-Simulators-Once.bat launcher first." >&2
  exit 3
fi
stamp=$(date +%Y%m%d-%H%M%S-%3N)
log="$LOGS/$PROFILE-$stamp.log"
cd "$PROJECT"
export CROSSPOINT_SIM_SD="$SD"
export CROSSPOINT_SIM_HTTP_PORT="$PORT"
printf 'Folio Nooir 1.6.7 · %s · SDL2 native UI simulator\nSD folder: %s\nLog: %s\n' "$DEVICE" "$SD" "$log"
"$BIN" 2>&1 | tee "$log"

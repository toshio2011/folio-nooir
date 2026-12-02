#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-}"
OUTPUT_DIR="${2:-}"
case "$PROFILE" in
  simulator_x4|simulator_x3) ;;
  *) echo "usage: run_native_simulator_smoke.sh simulator_x4|simulator_x3 OUTPUT_DIR" >&2; exit 2 ;;
esac
if [[ -z "$OUTPUT_DIR" ]]; then
  echo "An isolated output directory is required." >&2
  exit 2
fi
for tool in xdotool xwd convert identify timeout; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Missing simulator smoke tool: $tool" >&2
    exit 2
  fi
done

PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
if [[ ! -x "$PROGRAM" ]]; then
  echo "Simulator binary not found: $PROGRAM" >&2
  exit 2
fi
mkdir -p "$OUTPUT_DIR"
if [[ -n "$(find "$OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)" ]]; then
  echo "Refusing to overwrite simulator output: $OUTPUT_DIR" >&2
  exit 2
fi
SD_ROOT="$OUTPUT_DIR/virtual-sd"
mkdir -p "$SD_ROOT"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$SD_ROOT" \
  >"$OUTPUT_DIR/fixture.log" 2>&1

START_NS="$(date +%s%N)"
CROSSPOINT_SIM_SD="$SD_ROOT" "$PROGRAM" >"$OUTPUT_DIR/simulator.log" 2>&1 &
SIM_PID=$!
cleanup() {
  if kill -0 "$SIM_PID" 2>/dev/null; then
    kill -TERM "$SIM_PID" 2>/dev/null || true
    wait "$SIM_PID" 2>/dev/null || true
  fi
}
trap cleanup EXIT INT TERM

WINDOW=""
for attempt in $(seq 1 80); do
  if ! kill -0 "$SIM_PID" 2>/dev/null; then
    echo "Simulator exited before creating its SDL window." >&2
    cat "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  WINDOW_LIST="$(xdotool search --onlyvisible --pid "$SIM_PID" 2>/dev/null || true)"
  if [[ -n "$WINDOW_LIST" ]]; then
    WINDOW="${WINDOW_LIST%%$'\n'*}"
    break
  fi
  sleep 0.25
done
if [[ -z "$WINDOW" ]]; then
  echo "Timed out waiting for the SDL window." >&2
  cat "$OUTPUT_DIR/simulator.log" >&2
  exit 1
fi
WINDOW_NS="$(date +%s%N)"
STARTUP_MS="$(( (WINDOW_NS - START_NS) / 1000000 ))"
xdotool windowfocus --sync "$WINDOW"

PEAK_RSS_KB=0
sample_rss() {
  local rss
  rss="$(ps -o rss= -p "$SIM_PID" 2>/dev/null | tr -d ' ' || true)"
  if [[ "$rss" =~ ^[0-9]+$ ]] && (( rss > PEAK_RSS_KB )); then
    PEAK_RSS_KB="$rss"
  fi
}
capture() {
  local stage="$1" raw="$OUTPUT_DIR/$PROFILE-$1.xwd" image="$OUTPUT_DIR/$PROFILE-$1.png"
  xwd -silent -id "$WINDOW" -out "$raw"
  convert "$raw" "$image"
  rm -f "$raw"
  identify "$image" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
  test -s "$image"
  sample_rss
}
press() {
  local key="$1" label="$2"
  xdotool key --clearmodifiers "$key"
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  sleep 0.35
  sample_rss
}

printf 'utc_time,event\n' > "$OUTPUT_DIR/input-events.csv"
capture home
press Escape home_back_menu
capture home_menu
press Down home_menu_down
capture after_down
press Up home_menu_up
capture after_up
press Return home_confirm
capture after_confirm
press Escape home_back
capture after_back
if [[ "$PROFILE" == simulator_x3 ]]; then
  press a x3_tilt_left
  press d x3_tilt_right
  capture x3_tilt_inputs
fi

sample_rss
cat > "$OUTPUT_DIR/report.txt" <<EOF
profile=$PROFILE
simulation=native SDL2 host HAL; not ESP32-C3 firmware emulation
startup_to_window_ms=$STARTUP_MS
peak_process_rss_kb=$PEAK_RSS_KB
fixture_formats=EPUB,TXT,CBZ
navigation_events=$(($(wc -l < "$OUTPUT_DIR/input-events.csv") - 1))
screenshots=$(find "$OUTPUT_DIR" -maxdepth 1 -type f -name '*.png' | wc -l)
EOF
sha256sum "$OUTPUT_DIR"/*.png > "$OUTPUT_DIR/screenshots.sha256"
cleanup
trap - EXIT INT TERM

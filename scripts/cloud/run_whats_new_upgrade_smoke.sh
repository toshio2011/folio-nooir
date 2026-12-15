#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-simulator_x4}"
OUTPUT_DIR="${2:-}"
if [[ "$PROFILE" != simulator_x4 || -z "$OUTPUT_DIR" ]]; then
  echo "usage: run_whats_new_upgrade_smoke.sh simulator_x4 OUTPUT_DIR" >&2
  exit 2
fi
for tool in xdotool xwd convert tesseract; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Missing simulator smoke tool: $tool" >&2; exit 2; }
done
PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
[[ -x "$PROGRAM" ]] || { echo "Simulator binary not found: $PROGRAM" >&2; exit 2; }
mkdir -p "$OUTPUT_DIR"
[[ -z "$(find "$OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)" ]] || {
  echo "Refusing to overwrite simulator output: $OUTPUT_DIR" >&2; exit 2;
}
SD_ROOT="$OUTPUT_DIR/virtual-sd"
mkdir -p "$SD_ROOT/books/.crosspoint"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$SD_ROOT" \
  >"$OUTPUT_DIR/fixture.log" 2>&1
# Model a valid pre-1.6.8 state file: unrelated state is retained, and the
# release marker is absent exactly as it is for an upgraded installation.
printf '{"showBootScreen":true}\n' > "$SD_ROOT/books/.crosspoint/state.json"
printf '{"fontFamily":0,"fontSize":1,"sleepScreen":0,"orientation":0,"uiTheme":4}\n' \
  > "$SD_ROOT/books/.crosspoint/settings.json"

start_simulator() {
  local label="$1"
  local log="$OUTPUT_DIR/$label.log"
  CROSSPOINT_SIM_SD="$SD_ROOT/books" "$PROGRAM" >"$log" 2>&1 &
  SIM_PID=$!
  WINDOW=""
  for _ in $(seq 1 100); do
    WINDOW="$(xdotool search --onlyvisible --pid "$SIM_PID" 2>/dev/null | head -n1 || true)"
    [[ -n "$WINDOW" ]] && break
    kill -0 "$SIM_PID" 2>/dev/null || { cat "$log" >&2; return 1; }
    sleep 0.1
  done
  [[ -n "$WINDOW" ]] || { echo "Timed out waiting for simulator window." >&2; return 1; }
  xdotool windowfocus --sync "$WINDOW"
  sleep 2
}
stop_simulator() {
  if [[ -n "${SIM_PID:-}" ]] && kill -0 "$SIM_PID" 2>/dev/null; then
    kill -TERM "$SIM_PID" 2>/dev/null || true
    wait "$SIM_PID" 2>/dev/null || true
  fi
}
capture_ocr() {
  local name="$1"
  xwd -silent -id "$WINDOW" -out "$OUTPUT_DIR/$name.xwd"
  convert "$OUTPUT_DIR/$name.xwd" "$OUTPUT_DIR/$name.png"
  rm "$OUTPUT_DIR/$name.xwd"
  tesseract "$OUTPUT_DIR/$name.png" "$OUTPUT_DIR/$name" --psm 6 2>/dev/null
}
trap 'stop_simulator' EXIT INT TERM

start_simulator upgrade
capture_ocr fresh-upgrade
grep -Fq "[ACT] Entering activity: WhatsNew" "$OUTPUT_DIR/upgrade.log" || {
  echo "A legacy state without a release marker did not enter the What's New activity." >&2
  cat "$OUTPUT_DIR/upgrade.log" >&2
  exit 1
}
# OCR may split a heading across lines; preserve the full title/version
# assertion while matching the captured screen as one normalized line.
normalized_title="$(tr '\n' ' ' < "$OUTPUT_DIR/fresh-upgrade.txt")"
grep -Eiq "WHAT'?S NEW.*1[.]6[.]8" <<<"$normalized_title" || {
  echo "A legacy state without a release marker did not show 1.6.8 What's New." >&2
  cat "$OUTPUT_DIR/fresh-upgrade.txt" >&2
  exit 1
}
xdotool key --clearmodifiers Return
sleep 0.8
"${PYTHON:-python}" - "$SD_ROOT/books/.crosspoint/state.json" <<'PY'
import json, sys
with open(sys.argv[1], encoding="utf-8") as stream:
    state = json.load(stream)
assert state.get("whatsNewVersion") == 168, "acknowledgement was not persisted"
PY
stop_simulator
start_simulator acknowledged-upgrade
capture_ocr acknowledged-home
if grep -Eiq "WHAT'?S NEW.*1[.]6[.]8" "$OUTPUT_DIR/acknowledged-home.txt"; then
  echo "An acknowledged upgrade showed the one-time release notice again." >&2
  exit 1
fi
grep -Eq "\\[ACT\\] Entering activity: (Home|RecentBooks)" "$OUTPUT_DIR/acknowledged-upgrade.log" || {
  echo "Acknowledged upgrade did not enter a normal Home/RecentBooks screen." >&2
  cat "$OUTPUT_DIR/acknowledged-upgrade.log" >&2
  exit 1
}
printf "PASS legacy state shows What's New, persists acknowledgement, and opens Home on restart\n" \
  > "$OUTPUT_DIR/assertions.txt"

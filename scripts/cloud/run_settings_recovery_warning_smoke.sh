#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-}"
ORIENTATION="${2:-0}"
OUTPUT_DIR="${3:-}"
case "$PROFILE" in
  simulator_x4|simulator_x3|simulator_x4pro_touch|simulator_picco_touch) ;;
  *) echo "usage: run_settings_recovery_warning_smoke.sh PROFILE 0|1 OUTPUT_DIR" >&2; exit 2 ;;
esac
case "$ORIENTATION" in 0|1) ;; *) echo "orientation must be 0 (portrait) or 1 (landscape)" >&2; exit 2 ;; esac
[[ -n "$OUTPUT_DIR" ]] || { echo "An isolated output directory is required." >&2; exit 2; }
for tool in xdotool xwd convert identify tesseract; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Missing simulator smoke tool: $tool" >&2; exit 2; }
done

PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
[[ -x "$PROGRAM" ]] || { echo "Simulator binary not found: $PROGRAM" >&2; exit 2; }
mkdir -p "$OUTPUT_DIR"
[[ -z "$(find "$OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)" ]] || {
  echo "Refusing to overwrite simulator output: $OUTPUT_DIR" >&2; exit 2;
}
SD_ROOT="$OUTPUT_DIR/virtual-sd"
mkdir -p "$SD_ROOT"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$SD_ROOT" >"$OUTPUT_DIR/fixture.log" 2>&1
mkdir -p "$SD_ROOT/books/.crosspoint"
# Mark the one-time release notice as acknowledged so this smoke tests the
# recovery warning rather than being intercepted by the What's New activity.
printf '{"whatsNewVersion":168}\n' > "$SD_ROOT/books/.crosspoint/state.json"
# A malformed settings record plus the existing recovery marker reproduces a
# guarded recovery state without altering production or user data.
printf '{"truncated": ' > "$SD_ROOT/books/.crosspoint/settings.json"
printf '{ "interrupted": true }\n' > "$SD_ROOT/books/.crosspoint/settings.recovery-in-progress"
printf '{"profile":"%s","orientation":"%s"}\n' "$PROFILE" "$ORIENTATION" > "$OUTPUT_DIR/case.json"

CROSSPOINT_SIM_SD="$SD_ROOT/books" "$PROGRAM" >"$OUTPUT_DIR/simulator.log" 2>&1 &
SIM_PID=$!
WINDOW=""
cleanup() {
  if [[ -n "${SIM_PID:-}" ]] && kill -0 "$SIM_PID" 2>/dev/null; then
    kill -TERM "$SIM_PID" 2>/dev/null || true
    wait "$SIM_PID" 2>/dev/null || true
  fi
}
trap cleanup EXIT INT TERM
for attempt in $(seq 1 100); do
  WINDOW="$(xdotool search --onlyvisible --pid "$SIM_PID" 2>/dev/null | head -n1 || true)"
  [[ -n "$WINDOW" ]] && break
  kill -0 "$SIM_PID" 2>/dev/null || { cat "$OUTPUT_DIR/simulator.log" >&2; exit 1; }
  sleep 0.1
done
[[ -n "$WINDOW" ]] || { echo "Timed out waiting for simulator window." >&2; cat "$OUTPUT_DIR/simulator.log" >&2; exit 1; }
xdotool windowfocus --sync "$WINDOW"
sleep 1
if grep -Fq '[ACT] Entering activity: WhatsNew' "$OUTPUT_DIR/simulator.log"; then
  echo "Recovery smoke was intercepted by the one-time What's New activity." >&2
  exit 1
fi

press() {
  xdotool key --clearmodifiers --delay 8 "$1"
  sleep 0.3
}
capture() {
  local name="$1"
  xwd -silent -id "$WINDOW" -out "$OUTPUT_DIR/$name.xwd"
  convert "$OUTPUT_DIR/$name.xwd" "$OUTPUT_DIR/$name.png"
  rm -f "$OUTPUT_DIR/$name.xwd"
  identify "$OUTPUT_DIR/$name.png" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
  tesseract "$OUTPUT_DIR/$name.png" "$OUTPUT_DIR/$name" --psm 6 2>/dev/null
}
# Navigate from the real bookshelf menu into System settings.
press Escape
press Down
press Return
sleep 0.6
# Display -> Reader -> Controls -> System, then expand the System section.
press Down
press Down
press Down
press Right
press Right
press Return
sleep 0.3

selected=0
for attempt in $(seq 0 15); do
  capture "settings-profile-row-$attempt"
  if "${PYTHON:-python}" "$ROOT/scripts/cloud/detect_simulator_selected_settings_row.py" \
      "$OUTPUT_DIR/settings-profile-row-$attempt.png" "Settings Profiles"; then
    selected=1
    break
  fi
  press Right
done
[[ "$selected" == 1 ]] || {
  echo "Could not select Settings Profiles." >&2
  cat "$OUTPUT_DIR/simulator.log" >&2
  exit 1
}
press Return
sleep 0.5
capture settings-recovery-warning
"${PYTHON:-python}" "$ROOT/scripts/cloud/assert_settings_recovery_notice_bounds.py" \
  "$OUTPUT_DIR/settings-recovery-warning.png"
grep -Fq 'settings_source=defaults save_guard=1' "$OUTPUT_DIR/simulator.log" || {
  echo "Recovery save guard was not retained." >&2
  tail -n 100 "$OUTPUT_DIR/simulator.log" >&2
  exit 1
}
printf 'PASS settings recovery warning wraps within screen bounds; recovery save guard remains active\n' \
  > "$OUTPUT_DIR/assertions.txt"

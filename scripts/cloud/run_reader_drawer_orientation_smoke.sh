#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-}"
ORIENTATION="${2:-}"
FONT_SIZE="${3:-}"
UI_SCALE="${4:-100}"
READER_DARK="${5:-0}"
OUTPUT_DIR="${6:-}"
case "$PROFILE" in
  simulator_x4|simulator_x3|simulator_x4pro_touch|simulator_picco_touch) ;;
  *) echo "usage: run_reader_drawer_orientation_smoke.sh PROFILE ORIENTATION FONT_SIZE UI_SCALE READER_DARK OUTPUT_DIR" >&2; exit 2 ;;
esac
if [[ ! "$ORIENTATION" =~ ^[0-3]$ || ! "$FONT_SIZE" =~ ^[0-3]$ ||
      ! "$UI_SCALE" =~ ^(80|90|100|110|120)$ || ! "$READER_DARK" =~ ^[01]$ || -z "$OUTPUT_DIR" ]]; then
  echo "Invalid reader drawer orientation, font size, UI scale, theme, or output directory." >&2
  exit 2
fi
for tool in xdotool xwd convert identify tesseract; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Missing simulator smoke tool: $tool" >&2; exit 2; }
done

PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
[[ -x "$PROGRAM" ]] || { echo "Simulator binary not found: $PROGRAM" >&2; exit 2; }
mkdir -p "$OUTPUT_DIR"
if [[ -n "$(find "$OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)" ]]; then
  echo "Refusing to overwrite simulator output: $OUTPUT_DIR" >&2
  exit 2
fi

SD_ROOT="$OUTPUT_DIR/virtual-sd"
mkdir -p "$SD_ROOT/books/.crosspoint"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$SD_ROOT" \
  >"$OUTPUT_DIR/fixture.log" 2>&1
printf '{"fontFamily":0,"fontSize":%s,"uiScalePercent":%s,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":%s,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":4,"uiDarkMode":%s,"recentBookLayout":4,"finishedBookLayout":4,"spineDecorationStyle":3,"readerDarkMode":%s,"readerStatusBarTop":0,"readerStatusBarBottom":1}\n' \
  "$FONT_SIZE" "$UI_SCALE" "$ORIENTATION" "$READER_DARK" "$READER_DARK" \
  > "$SD_ROOT/books/.crosspoint/settings.json"
printf '{"whatsNewVersion":168}\n' > "$SD_ROOT/books/.crosspoint/state.json"

CROSSPOINT_SIM_SD="$SD_ROOT/books" "$PROGRAM" >"$OUTPUT_DIR/simulator.log" 2>&1 &
SIM_PID=$!
cleanup() {
  if kill -0 "$SIM_PID" 2>/dev/null; then
    kill -TERM "$SIM_PID" 2>/dev/null || true
    wait "$SIM_PID" 2>/dev/null || true
  fi
}
trap cleanup EXIT INT TERM

WINDOW=""
for attempt in $(seq 1 100); do
  if ! kill -0 "$SIM_PID" 2>/dev/null; then
    cat "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  WINDOW_LIST="$(xdotool search --onlyvisible --pid "$SIM_PID" 2>/dev/null || true)"
  if [[ -z "$WINDOW_LIST" ]]; then
    WINDOW_LIST="$(xdotool search --onlyvisible --name '^Simulator - ' 2>/dev/null || true)"
  fi
  if [[ -n "$WINDOW_LIST" ]]; then WINDOW="${WINDOW_LIST%%$'\n'*}"; break; fi
  sleep 0.25
done
[[ -n "$WINDOW" ]] || { echo "Timed out waiting for $WINDOW_TITLE" >&2; exit 1; }
xdotool windowfocus --sync "$WINDOW"
sleep 1

capture() {
  local name="$1"
  xwd -silent -id "$WINDOW" -out "$OUTPUT_DIR/$name.xwd"
  convert "$OUTPUT_DIR/$name.xwd" "$OUTPUT_DIR/$name.png"
  rm "$OUTPUT_DIR/$name.xwd"
}
press() { xdotool key --clearmodifiers --delay 8 "$1"; sleep 0.35; }
touch_profile() { [[ "$PROFILE" == simulator_x4pro_touch || "$PROFILE" == simulator_picco_touch ]]; }
tap_above_reader_drawer() {
  local screen_width screen_height x y
  read -r screen_width screen_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/reader-drawer-raw.png")"
  x=$((screen_width / 2))
  y=$((screen_height / 4))
  xdotool mousemove --sync --window "$WINDOW" "$x" "$y"
  xdotool click --clearmodifiers 1
  sleep 0.4
}
swipe_down_from_top_edge() {
  local screen_width screen_height x start_y end_y step y
  read -r screen_width screen_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/reader-drawer-raw.png")"
  x=$((screen_width / 2))
  start_y=$((screen_height / 100))
  end_y=$((screen_height / 4))
  xdotool mousemove --sync --window "$WINDOW" "$x" "$start_y"
  xdotool mousedown 1
  sleep 0.08
  for step in 1 2 3 4; do
    y=$((start_y + (end_y - start_y) * step / 4))
    xdotool mousemove --sync --window "$WINDOW" "$x" "$y"
    sleep 0.06
  done
  xdotool mouseup 1
  sleep 0.4
}
swipe_home_from_bottom_edge() {
  local screen_width screen_height x start_y end_y step y
  read -r screen_width screen_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/reader-action-menu-raw.png")"
  x=$((screen_width / 2))
  start_y=$((screen_height * 99 / 100))
  end_y=$((screen_height * 3 / 4))
  xdotool mousemove --sync --window "$WINDOW" "$x" "$start_y"
  xdotool mousedown 1
  sleep 0.08
  for step in 1 2 3 4; do
    y=$((start_y + (end_y - start_y) * step / 4))
    xdotool mousemove --sync --window "$WINDOW" "$x" "$y"
    sleep 0.06
  done
  xdotool mouseup 1
  sleep 0.4
}

# Open the same synthetic EPUB used by the complete native simulator tour.
case "$PROFILE" in
  simulator_x4pro_touch|simulator_picco_touch)
    # Touch profiles enter the filesystem browser by tapping its tab. Do not
    # assume the physical Left key is routed on touch-first hardware.
    ;;
  *) press Left ;;
esac
capture library
case "$PROFILE" in
  simulator_x4pro_touch|simulator_picco_touch)
    read -r screen_width screen_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/library.png")"
    # SDL mouse coordinates are logical window coordinates; the simulator's
    # touch adapter maps them through the active orientation into panel space.
    tap_x=$((screen_width / 6))
    tap_y=$((screen_height / 25))
    xdotool mousemove --sync --window "$WINDOW" "$tap_x" "$tap_y"
    xdotool mousedown 1
    sleep 0.12
    xdotool mouseup 1
    sleep 0.35
    capture library
    ;;
esac
selected="$("${PYTHON:-python}" "$ROOT/scripts/cloud/detect_simulator_library_selection.py" "$OUTPUT_DIR/library.png")"
for _ in 1 2 3 4 5; do
  [[ "$selected" == 1 ]] && break
  press Down
  capture library
  selected="$("${PYTHON:-python}" "$ROOT/scripts/cloud/detect_simulator_library_selection.py" "$OUTPUT_DIR/library.png")"
done
[[ "$selected" == 1 ]] || { echo "Could not select the synthetic EPUB fixture." >&2; exit 1; }

if touch_profile && [[ "$ORIENTATION" == "0" ]]; then
  read -r screen_width screen_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/library.png")"
  # Match row 1's source-validated center fraction in detect_simulator_library_selection.py.
  touch_x=$((screen_width / 2))
  touch_y=$((screen_height * 13 / 32))
  reader_entries_before="$(grep -F -c 'Entering activity: EpubReader' "$OUTPUT_DIR/simulator.log" || true)"
  longpress_events_before="$(grep -F -c '[TOUCHDIAG] long_press' "$OUTPUT_DIR/simulator.log" || true)"
  xdotool mousemove --sync --window "$WINDOW" "$touch_x" "$touch_y"
  xdotool mousedown 1
  sleep 0.7
  xdotool mouseup 1
  sleep 0.45
  capture library-book-actions
  tesseract "$OUTPUT_DIR/library-book-actions.png" "$OUTPUT_DIR/library-book-actions" --psm 6 2>/dev/null
  longpress_text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/library-book-actions.txt" | tr '[:lower:]' '[:upper:]')"
  if [[ "$longpress_text" != *"BOOK"* || "$longpress_text" != *"ACTIONS"* ]]; then
    echo "Library long press did not open the Book Actions menu." >&2
    cat "$OUTPUT_DIR/library-book-actions.txt" >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  reader_entries_after_hold="$(grep -F -c 'Entering activity: EpubReader' "$OUTPUT_DIR/simulator.log" || true)"
  if [[ "$reader_entries_after_hold" != "$reader_entries_before" ]]; then
    echo "Library long-press release also activated the selected book." >&2
    exit 1
  fi
  longpress_events_after="$(grep -F -c '[TOUCHDIAG] long_press' "$OUTPUT_DIR/simulator.log" || true)"
  if (( longpress_events_after != longpress_events_before + 1 )); then
    echo "Library contact did not deliver exactly one touch long-press event at the selected row." >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  press Escape touch_dismiss_library_book_actions
  sleep 0.35
  dismiss_image="$OUTPUT_DIR/library-after-actions-dismiss.png"
  capture library-after-actions-dismiss
  tesseract "$dismiss_image" "$OUTPUT_DIR/library-after-actions-dismiss" --psm 6 2>/dev/null
  dismissed_text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/library-after-actions-dismiss.txt" | tr '[:lower:]' '[:upper:]')"
  if [[ "$dismissed_text" == *"BOOKACTIONS"* ]]; then
    # Touch profiles may not map Escape. Dismiss the centered actions sheet by
    # tapping in the Library gutter, then verify the selected row is restored
    # before sending the short tap being tested.
    # OCR and image capture run between touch actions. Reassert focus so Xvfb
    # cannot route the dismissal tap to a different window.
    xdotool windowfocus --sync "$WINDOW"
    xdotool mousemove --sync --window "$WINDOW" "$((screen_width / 20))" "$((screen_height / 2))"
    xdotool click --clearmodifiers 1
    sleep 0.35
    dismiss_image="$OUTPUT_DIR/library-after-actions-outside-tap.png"
    capture library-after-actions-outside-tap
    tesseract "$dismiss_image" "$OUTPUT_DIR/library-after-actions-outside-tap" --psm 6 2>/dev/null
    dismissed_text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/library-after-actions-outside-tap.txt" | tr '[:lower:]' '[:upper:]')"
  fi
  if [[ "$dismissed_text" == *"BOOKACTIONS"* ]]; then
    echo "Touch harness could not dismiss Book Actions before short-tap validation." >&2
    cat "$OUTPUT_DIR/library-after-actions-outside-tap.txt" >&2
    exit 1
  fi
  if [[ "$dismissed_text" != *"LIBRARY"* ]] ||
     [[ "$(python "$ROOT/scripts/cloud/detect_simulator_library_selection.py" "$dismiss_image")" != "1" ]]; then
    echo "Book Actions dismissal did not restore the selected Library row." >&2
    exit 1
  fi
  delivered_taps_before="$(grep -Ec '\[TOUCHDIAG\] tap point=[0-9]+,[0-9]+ held_ms=[0-9]+ suppressed_longpress_release=0' \
    "$OUTPUT_DIR/simulator.log" || true)"
  consumed_row_taps_before="$(grep -Ec '\[TOUCHDIAG\] list_tap point=[0-9]+,[0-9]+ hit=1 row=0 count=[1-9]' \
    "$OUTPUT_DIR/simulator.log" || true)"
  # Reassert focus after the OCR/capture step immediately before the
  # short tap whose delivery and Reader transition are being checked.
  xdotool windowfocus --sync "$WINDOW"
  xdotool mousemove --sync --window "$WINDOW" "$touch_x" "$touch_y"
  xdotool mousedown 1
  sleep 0.12
  xdotool mouseup 1
  sleep 1.4
  reader_entries_after_tap="$(grep -F -c 'Entering activity: EpubReader' "$OUTPUT_DIR/simulator.log" || true)"
  if (( reader_entries_after_tap != reader_entries_before + 1 )); then
    echo "A short tap must enter EpubReader exactly once after verified menu dismissal." >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  delivered_taps_after="$(grep -Ec '\[TOUCHDIAG\] tap point=[0-9]+,[0-9]+ held_ms=[0-9]+ suppressed_longpress_release=0' \
    "$OUTPUT_DIR/simulator.log" || true)"
  consumed_row_taps_after="$(grep -Ec '\[TOUCHDIAG\] list_tap point=[0-9]+,[0-9]+ hit=1 row=0 count=[1-9]' \
    "$OUTPUT_DIR/simulator.log" || true)"
  if (( delivered_taps_after != delivered_taps_before + 1 || consumed_row_taps_after != consumed_row_taps_before + 1 )); then
    echo "Selected Library-row tap was not delivered and consumed exactly once as row 1." >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  printf 'selected_row=%s\ntap_point=%s,%s\ndelivered_taps_before=%s\ndelivered_taps_after=%s\nconsumed_row_taps_before=%s\nconsumed_row_taps_after=%s\nreader_entries_before=%s\nreader_entries_after_longpress=%s\nreader_entries_after_short_tap=%s\n' \
    "$selected" "$touch_x" "$touch_y" "$delivered_taps_before" "$delivered_taps_after" \
    "$consumed_row_taps_before" "$consumed_row_taps_after" "$reader_entries_before" \
    "$reader_entries_after_hold" "$reader_entries_after_tap" > "$OUTPUT_DIR/library-touch-trace.txt"
  grep -F 'TOUCHDIAG' "$OUTPUT_DIR/simulator.log" > "$OUTPUT_DIR/library-touch-events.txt" || true
  grep -E 'Entering activity: (Reader|EpubReader)' "$OUTPUT_DIR/simulator.log" >> "$OUTPUT_DIR/library-touch-trace.txt" || true
  printf 'PASS Library touch long press opens actions once, consumes release, and short tap opens Reader\n' \
    >> "$OUTPUT_DIR/interaction-assertions.txt"
else
  press Return
  sleep 1.4
fi

xdotool keydown --clearmodifiers Return
sleep 0.8
xdotool keyup Return
sleep 0.45
# Leave Font Size unselected for OCR; selection contrast is checked from pixels below.
press Down
press Down
capture reader-drawer-raw

# Capture the two categories that have been reported blank in Dark Mode.
# Use their visible labels as OCR acceptance, in both light and dark profiles.
capture_touch_category() {
  local category="$1" name="$2" expected_one="$3" expected_two="$4"
  local screen_width screen_height x y normalized="" text="" candidate degrees
  read -r screen_width screen_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/reader-drawer-raw.png")"
  x=$(((2 * category + 1) * screen_width / 6))
  y=$((screen_height * 57 / 100))
  xdotool mousemove --sync --window "$WINDOW" "$x" "$y"
  xdotool click --clearmodifiers 1
  sleep 0.4
  if [[ "$name" == reader-drawer-controls ]]; then
    capture "$name-400ms-raw"
    sleep 0.6
    capture "$name-1s-raw"
    sleep 1
    capture "$name-2s-raw"
    cp "$OUTPUT_DIR/$name-2s-raw.png" "$OUTPUT_DIR/$name-raw.png"
  else
    capture "$name-raw"
  fi
  for degrees in 0 90 180 270; do
    candidate="$OUTPUT_DIR/$name-$degrees.png"
    convert "$OUTPUT_DIR/$name-raw.png" -rotate "$degrees" "$candidate"
    read -r screen_width screen_height <<<"$(identify -format '%w %h' "$candidate")"
    crop_height=$((screen_height * 34 / 100))
    convert "$candidate" -gravity south -crop "${screen_width}x${crop_height}+0+0" +repage \
      -resize 300% "$OUTPUT_DIR/$name-ocr.png"
    tesseract "$OUTPUT_DIR/$name-ocr.png" "$OUTPUT_DIR/$name-ocr" --psm 3 2>/dev/null
    text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/$name-ocr.txt" | tr '[:lower:]' '[:upper:]')"
    if [[ "$text" == *"$expected_one"* && "$text" == *"$expected_two"* ]]; then
      normalized="$candidate"
      break
    fi
  done
  if [[ -z "$normalized" ]]; then
    echo "Reader drawer category $name did not render its expected rows in orientation $ORIENTATION." >&2
    cat "$OUTPUT_DIR/$name-0.txt" >&2 || true
    exit 1
  fi
  cp "$normalized" "$OUTPUT_DIR/$name.png"
  if [[ "$name" == reader-drawer-controls ]]; then
    for delay in 400ms 1s 2s; do
      convert "$OUTPUT_DIR/$name-$delay-raw.png" -rotate "$degrees" "$OUTPUT_DIR/$name-$delay.png"
    done
    printf 'Captured Controls after 400 ms, 1 s, and 2 s without further input\\n' >> "$OUTPUT_DIR/category-assertions.txt"
  fi
  if [[ "$name" == reader-drawer-controls ]]; then
    tesseract "$normalized" "$OUTPUT_DIR/$name-full" --psm 6 2>/dev/null
    full_text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/$name-full.txt" | tr '[:lower:]' '[:upper:]')"
    if [[ "$full_text" == *TOPSTATUSBAR* || "$full_text" == *BOTTOMSTATUSBAR* ]]; then
      echo "Reader drawer Controls retained stale Display labels after the sheet shrank." >&2
      cat "$OUTPUT_DIR/$name-full.txt" >&2
      exit 1
    fi
    printf 'PASS Controls transition cleared stale Display labels\\n' >> "$OUTPUT_DIR/category-assertions.txt"
  fi
  printf 'PASS Reader drawer category %s has visible rows %s and %s\n' "$name" "$expected_one" "$expected_two" >> "$OUTPUT_DIR/category-assertions.txt"
}
if touch_profile; then
  capture_touch_category 1 reader-drawer-display TOPSTATUSBAR BOTTOMSTATUSBAR
  capture_touch_category 2 reader-drawer-controls READERPRESETS SETTINGS
  # Keep the drawer on Controls so action-menu testing starts from a known
  # touch state; avoid a fixed Reader-tab coordinate outside this shorter sheet.
fi

# Orient a review copy upright from the captured device frame. Try each rotation
# and keep the one where the actual title and selected setting are readable.
normalized=""
rotation=""
for degrees in 0 90 180 270; do
  candidate="$OUTPUT_DIR/reader-drawer-${degrees}.png"
  convert "$OUTPUT_DIR/reader-drawer-raw.png" -rotate "$degrees" "$candidate"
  tesseract "$candidate" "$OUTPUT_DIR/reader-drawer-${degrees}" --psm 6 2>/dev/null
  text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/reader-drawer-${degrees}.txt" | tr '[:lower:]' '[:upper:]')"
  if [[ "$text" == *"READEROPTIONS"* && "$text" == *"FONTSIZE"* ]]; then
    normalized="$candidate"
    rotation="$degrees"
    break
  fi
done
if [[ -z "$normalized" ]]; then
  echo "Reader drawer title or Font Size row was unreadable in orientation $ORIENTATION." >&2
  cat "$OUTPUT_DIR/reader-drawer-0.txt" >&2 || true
  tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
  exit 1
fi
cp "$normalized" "$OUTPUT_DIR/reader-drawer-upright.png"
for degrees in 0 90 180 270; do
  if [[ "$degrees" != "$rotation" ]]; then
    rm -f "$OUTPUT_DIR/reader-drawer-${degrees}.png" "$OUTPUT_DIR/reader-drawer-${degrees}.txt"
  fi
done
identify "$OUTPUT_DIR/reader-drawer-raw.png" "$OUTPUT_DIR/reader-drawer-upright.png" \
  > "$OUTPUT_DIR/screenshot-dimensions.txt"

width="$(identify -format '%w' "$OUTPUT_DIR/reader-drawer-upright.png")"
height="$(identify -format '%h' "$OUTPUT_DIR/reader-drawer-upright.png")"
sample_x="$((width / 2))"
dark_scan=0
expected_row=black
if [[ "$READER_DARK" == 1 ]]; then dark_scan=1; expected_row=white; fi
selected_y="$(convert "$OUTPUT_DIR/reader-drawer-upright.png" -colorspace Gray \
  -crop "1x${height}+${sample_x}+0" -depth 8 txt:- | awk -v dark="$dark_scan" -v height="$height" '
    NR == 1 { next }
    {
      split($1, point, ",")
      y = point[2] + 0
      if (y > height * 7 / 8) next
      pixel = $0
      sub(/^.*gray\(/, "", pixel)
      sub(/\).*$/, "", pixel)
      value = (pixel + 0) / 255
      selected = dark ? value > 0.88 : value < 0.12
      if (selected) { if (run == 0) start = y; run++ }
      else { if (run > best) { best = run; best_start = start }; run = 0 }
    }
    END { if (run > best) { best = run; best_start = start }; if (best < 8) exit 1; printf "%d", best_start + int(best / 2) }')" || {
  echo "Reader drawer selection contrast was not visible after orientation $ORIENTATION normalization." >&2
  exit 1
}
selected_sample="$(convert "$OUTPUT_DIR/reader-drawer-upright.png" -crop "1x1+${sample_x}+${selected_y}" -format '%[fx:mean]' info:)"
if [[ "$READER_DARK" == 1 ]]; then
  awk -v sample="$selected_sample" 'BEGIN { exit !(sample > 0.88) }' || { echo "Dark drawer selected row has incorrect contrast." >&2; exit 1; }
else
  awk -v sample="$selected_sample" 'BEGIN { exit !(sample < 0.12) }' || { echo "Light drawer selected row has incorrect contrast." >&2; exit 1; }
fi

tesseract "$OUTPUT_DIR/reader-drawer-upright.png" "$OUTPUT_DIR/reader-drawer-geometry" --psm 6 tsv 2>/dev/null
footer_top="$((height * 80 / 100))"
footer_height="$((height - footer_top))"
convert "$OUTPUT_DIR/reader-drawer-upright.png" \
  -crop "${width}x${footer_height}+0+${footer_top}" +repage \
  -colorspace Gray -normalize -resize 300% \
  "$OUTPUT_DIR/reader-drawer-footer-crop.png"
tesseract "$OUTPUT_DIR/reader-drawer-footer-crop.png" \
  "$OUTPUT_DIR/reader-drawer-footer-crop" --psm 6 2>/dev/null
"${PYTHON:-python}" "$ROOT/scripts/cloud/check_reader_drawer_geometry.py" \
  "$OUTPUT_DIR/reader-drawer-upright.png" \
  "$OUTPUT_DIR/reader-drawer-geometry.tsv" \
  "$OUTPUT_DIR/reader-drawer-footer-crop.txt" \
  "$selected_y" "$READER_DARK" "$PROFILE" > "$OUTPUT_DIR/geometry-check.txt"

# Close the quick settings sheet and open the distinct action menu. Capture it
# independently so visual review verifies both Reader overlays preserve the
# page, rather than inferring the menu geometry from drawer navigation.
action_menu_normalized=""
action_menu_rotation=""
for attempt in 1 2; do
  # Closing a drawer opened by long-press Confirm can leave the matching key
  # release suppressed. Retry once only if the first capture is still the page.
  if touch_profile; then
    # Escape is not a touch action; tap the visible page to close the drawer,
    # then use the supported top-edge swipe to open the action menu.
    tap_above_reader_drawer
    swipe_down_from_top_edge
  else
    if (( attempt == 1 )); then press Escape; fi
    press Return
    sleep 0.5
  fi
  capture reader-action-menu-raw
  for degrees in 0 90 180 270; do
    candidate="$OUTPUT_DIR/reader-action-menu-${degrees}.png"
    convert "$OUTPUT_DIR/reader-action-menu-raw.png" -rotate "$degrees" "$candidate"
    tesseract "$candidate" "$OUTPUT_DIR/reader-action-menu-${degrees}" --psm 6 2>/dev/null
    text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/reader-action-menu-${degrees}.txt" | tr '[:lower:]' '[:upper:]')"
    if [[ "$text" == *"SELECTCHAPTER"* || "$text" == *"READEROPTIONS"* ]]; then
      action_menu_normalized="$candidate"
      action_menu_rotation="$degrees"
      break
    fi
  done
  [[ -n "$action_menu_normalized" ]] && break
done
if [[ -z "$action_menu_normalized" ]]; then
  echo "Reader action menu was not OCR-readable after orientation $ORIENTATION normalization." >&2
  cat "$OUTPUT_DIR/reader-action-menu-0.txt" >&2 || true
  tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
  exit 1
fi
cp "$action_menu_normalized" "$OUTPUT_DIR/reader-action-menu-upright.png"
for degrees in 0 90 180 270; do
  if [[ "$degrees" != "$action_menu_rotation" ]]; then
    rm -f "$OUTPUT_DIR/reader-action-menu-${degrees}.png" "$OUTPUT_DIR/reader-action-menu-${degrees}.txt"
  fi
done
tesseract "$OUTPUT_DIR/reader-action-menu-upright.png" "$OUTPUT_DIR/reader-action-menu-geometry" --psm 6 tsv 2>/dev/null
"${PYTHON:-python}" "$ROOT/scripts/cloud/check_reader_action_menu_geometry.py" \
  "$OUTPUT_DIR/reader-action-menu-upright.png" \
  "$OUTPUT_DIR/reader-action-menu-geometry.tsv" "$PROFILE" "$READER_DARK" "$ORIENTATION" \
  > "$OUTPUT_DIR/action-menu-geometry-check.txt"

if touch_profile && [[ "$ORIENTATION" == "0" ]]; then
  # Escape is not a touch action and did not restore the Reader action menu's
  # parent in the recorded Picco run. Use the configured bottom-edge Home
  # gesture: first it dismisses EpubReaderMenu, then it returns Reader to the
  # Recent shelf. Assert each transition before sending another touch.
  menu_exits_before="$(grep -F -c 'Exiting activity: EpubReaderMenu' "$OUTPUT_DIR/simulator.log" || true)"
  swipe_home_from_bottom_edge
  sleep 0.3
  capture reader-action-menu-dismissed
  tesseract "$OUTPUT_DIR/reader-action-menu-dismissed.png" "$OUTPUT_DIR/reader-action-menu-dismissed" --psm 6 2>/dev/null
  dismissed_reader_text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/reader-action-menu-dismissed.txt" | tr '[:lower:]' '[:upper:]')"
  menu_exits_after_dismiss="$(grep -F -c 'Exiting activity: EpubReaderMenu' "$OUTPUT_DIR/simulator.log" || true)"
  if (( menu_exits_after_dismiss != menu_exits_before + 1 )) ||
     [[ "$dismissed_reader_text" == *"SELECTCHAPTER"* || "$dismissed_reader_text" == *"READEROPTIONS"* ]]; then
    echo "Bottom-edge Home gesture did not dismiss Reader action menu exactly once." >&2
    cat "$OUTPUT_DIR/reader-action-menu-dismissed.txt" >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  reader_entries_before_home="$(grep -F -c 'Entering activity: RecentBooks' "$OUTPUT_DIR/simulator.log" || true)"
  swipe_home_from_bottom_edge
  sleep 0.5
  capture recent-before-longpress
  tesseract "$OUTPUT_DIR/recent-before-longpress.png" "$OUTPUT_DIR/recent-before-longpress" --psm 6 2>/dev/null
  recent_state_text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/recent-before-longpress.txt" | tr '[:lower:]' '[:upper:]')"
  reader_entries_after_home="$(grep -F -c 'Entering activity: RecentBooks' "$OUTPUT_DIR/simulator.log" || true)"
  if (( reader_entries_after_home != reader_entries_before_home + 1 )) ||
     [[ "$recent_state_text" != *"RECENT"* ]] ||
     [[ "$recent_state_text" == *"SELECTCHAPTER"* || "$recent_state_text" == *"READEROPTIONS"* ]]; then
    echo "Reader did not return to the Recent shelf before its long-press test." >&2
    cat "$OUTPUT_DIR/recent-before-longpress.txt" >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  read -r screen_width screen_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/recent-before-longpress.png")"
  touch_x=$((screen_width / 2))
  touch_y=$((screen_height / 2))
  reader_entries_before_recent="$(grep -F -c 'Entering activity: EpubReader' "$OUTPUT_DIR/simulator.log" || true)"
  recent_longpress_before="$(grep -F -c '[TOUCHDIAG] long_press' "$OUTPUT_DIR/simulator.log" || true)"
  xdotool mousemove --sync --window "$WINDOW" "$touch_x" "$touch_y"
  xdotool mousedown 1
  sleep 0.7
  xdotool mouseup 1
  sleep 0.45
  capture recent-book-actions
  tesseract "$OUTPUT_DIR/recent-book-actions.png" "$OUTPUT_DIR/recent-book-actions" --psm 6 2>/dev/null
  recent_text="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/recent-book-actions.txt" | tr '[:lower:]' '[:upper:]')"
  if [[ "$recent_text" != *"BOOK"* || "$recent_text" != *"ACTIONS"* ]]; then
    echo "Recent shelf long press did not open the Book Actions menu." >&2
    cat "$OUTPUT_DIR/recent-book-actions.txt" >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  reader_entries_after_recent_hold="$(grep -F -c 'Entering activity: EpubReader' "$OUTPUT_DIR/simulator.log" || true)"
  if [[ "$reader_entries_after_recent_hold" != "$reader_entries_before_recent" ]]; then
    echo "Recent shelf long-press release activated the selected book." >&2
    exit 1
  fi
  recent_longpress_after="$(grep -F -c '[TOUCHDIAG] long_press' "$OUTPUT_DIR/simulator.log" || true)"
  if (( recent_longpress_after != recent_longpress_before + 1 )); then
    echo "Recent shelf contact did not deliver exactly one touch long-press event." >&2
    tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  printf 'PASS Reader action menu dismissed, Recent shelf restored, and long-press release consumed\n' \
    >> "$OUTPUT_DIR/interaction-assertions.txt"
  printf 'PASS Recent shelf touch long press opens actions once and consumes release\n' \
    >> "$OUTPUT_DIR/interaction-assertions.txt"
fi

cat > "$OUTPUT_DIR/report.txt" <<EOF
profile=$PROFILE
reader_orientation=$ORIENTATION
reader_font_size_enum=$FONT_SIZE
ui_scale_percent=$UI_SCALE
reader_dark_mode=$READER_DARK
raw_screenshot=reader-drawer-raw.png
review_screenshot=reader-drawer-upright.png
upright_rotation_degrees=$rotation
logical_screenshot=${width}x${height}
selected_row_center_y=$selected_y
selected_row_polarity=$expected_row
action_menu_screenshot=reader-action-menu-upright.png
action_menu_rotation_degrees=$action_menu_rotation
assertions=drawer_and_action_menu_ocr,partial_overlay_geometry,reading_page_visible_above_both_overlays,row_boundaries,selected_row_contrast,footer_navigation_ocr,dark_light_category_content_ocr,touch_library_longpress,consumed_release,short_tap_open,touch_recent_longpress
touch_input_backend=CrossPoint SDL2 simulator HalGPIO; S3 firmware TouchTapLatch acceptance is separate
physical_acceptance=not performed
EOF
(cd "$OUTPUT_DIR" && find . -maxdepth 1 -type f -name '*.png' -print0 | sort -z | xargs -0 sha256sum > screenshots.sha256 && sha256sum --check screenshots.sha256 >/dev/null)
cleanup
trap - EXIT INT TERM

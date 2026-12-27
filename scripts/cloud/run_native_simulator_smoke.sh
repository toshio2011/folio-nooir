#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-}"
OUTPUT_DIR="${2:-}"
case "$PROFILE" in
  simulator_x4|simulator_x4classic|simulator_x3|simulator_picco_touch) ;;
  *) echo "usage: run_native_simulator_smoke.sh simulator_x4|simulator_x4classic|simulator_x3|simulator_picco_touch OUTPUT_DIR" >&2; exit 2 ;;
esac
if [[ -z "$OUTPUT_DIR" ]]; then
  echo "An isolated output directory is required." >&2
  exit 2
fi
for tool in stdbuf xdotool xwd convert identify compare tesseract; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Missing simulator smoke tool: $tool" >&2
    exit 2
  fi
done

PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
WINDOW_TITLE="Simulator - XTEINK X4"
if [[ "$PROFILE" == simulator_x3 ]]; then
  WINDOW_TITLE="Simulator - XTEINK X3"
fi
if [[ "$PROFILE" == simulator_picco_touch ]]; then
  WINDOW_TITLE="Simulator - BOOX Picco"
fi
WINDOW_TITLE_FALLBACK=""
if [[ "$PROFILE" == simulator_x4classic ]]; then
  WINDOW_TITLE="Simulator - XTEINK X4 Classic"
  WINDOW_TITLE_FALLBACK="Simulator - XTEINK X4"
fi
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
# Use a fully valid minimal settings document so each run opens the shared
# Recent/Finished bookshelf, Bookish spine layout, and format Reader options.
# Keep it inside this run's disposable virtual SD fixture.
mkdir -p "$SD_ROOT/books/.crosspoint"
tilt_setting=""
if [[ "$PROFILE" == simulator_x3 ]]; then
  tilt_setting=',"tiltPageTurn":1,"dictionaryName":"english-basic"'
fi
printf '{"fontFamily":0,"fontSize":1,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":4,"recentBookLayout":4,"finishedBookLayout":4,"spineDecorationStyle":3,"readerDarkMode":0,"readerStatusBarTop":0,"readerStatusBarBottom":1%s}\n' \
  "$tilt_setting" > "$SD_ROOT/books/.crosspoint/settings.json"
printf '{"whatsNewVersion":168}\n' > "$SD_ROOT/books/.crosspoint/state.json"
if [[ "$PROFILE" == simulator_x4classic ]]; then
  today="$(date -u +%Y%m%d)"
  mkdir -p "$SD_ROOT/books/.crosspoint/journal"
  printf '{"schema":1,"date":%s,"note":"Fixture journal entry"}\n' "$today" \
    > "$SD_ROOT/books/.crosspoint/journal/$today.json"
fi

START_NS="$(date +%s%N)"
CROSSPOINT_SIM_SD="$SD_ROOT/books" CROSSINK_LANGUAGE_FLASH="$SD_ROOT/asset-flash.bin" \
  stdbuf -oL -eL "$PROGRAM" >"$OUTPUT_DIR/simulator.log" 2>&1 &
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
    echo "Simulator exited before creating its SDL window." >&2
    cat "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  WINDOW_LIST="$(xdotool search --onlyvisible --pid "$SIM_PID" 2>/dev/null || true)"
  if [[ -z "$WINDOW_LIST" ]]; then
    WINDOW_LIST="$(xdotool search --onlyvisible --name "^${WINDOW_TITLE}$" 2>/dev/null || true)"
  fi
  if [[ -z "$WINDOW_LIST" && -n "$WINDOW_TITLE_FALLBACK" ]]; then
    WINDOW_LIST="$(xdotool search --onlyvisible --name "^${WINDOW_TITLE_FALLBACK}$" 2>/dev/null || true)"
  fi
  if [[ -n "$WINDOW_LIST" ]]; then
    WINDOW="${WINDOW_LIST%%$'\n'*}"
    break
  fi
  sleep 0.25
done
if [[ -z "$WINDOW" ]]; then
  echo "Timed out waiting for the SDL window: $WINDOW_TITLE" >&2
  xwininfo -root -tree >&2 || true
  ps -o pid=,stat=,comm= -p "$SIM_PID" >&2 || true
  cat "$OUTPUT_DIR/simulator.log" >&2
  exit 1
fi
WINDOW_NS="$(date +%s%N)"
STARTUP_MS="$(( (WINDOW_NS - START_NS) / 1000000 ))"
xdotool windowfocus --sync "$WINDOW"
sleep 2

PEAK_RSS_KB=0
ASSERTIONS="$OUTPUT_DIR/assertions.txt"
printf 'profile=%s\n' "$PROFILE" > "$ASSERTIONS"
printf 'utc_time,event\n' > "$OUTPUT_DIR/input-events.csv"
printf 'before,after,pixel_difference\n' > "$OUTPUT_DIR/screenshot-comparisons.csv"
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
  tesseract "$image" "$OUTPUT_DIR/$PROFILE-$stage" --psm 6 2>/dev/null
  sample_rss
}
press() {
  local key="$1" label="$2"
  xdotool key --clearmodifiers --delay 8 "$key"
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  sleep 0.35
  sample_rss
}
press_hold() {
  local key="$1" label="$2"
  xdotool keydown --clearmodifiers "$key"
  sleep 0.8
  xdotool keyup "$key"
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  sleep 0.35
  sample_rss
}
press_once() {
  local key="$1" label="$2"
  # Keep the edge long enough for the simulator HAL polling loop to observe,
  # but below SDL2's normal key-repeat delay so one press cannot become two.
  xdotool keydown --clearmodifiers "$key"
  sleep 0.12
  xdotool keyup "$key"
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  sleep 0.35
  sample_rss
}
touch_profile() { [[ "$PROFILE" == simulator_picco_touch ]]; }
touch_tap() {
  local x="$1" y="$2" label="$3"
  xdotool mousemove --sync --window "$WINDOW" "$x" "$y"
  xdotool mousedown 1
  sleep 0.12
  xdotool mouseup 1
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  sleep 0.4
  sample_rss
}
touch_swipe() {
  local x="$1" start_y="$2" end_y="$3" label="$4" step y
  xdotool mousemove --sync --window "$WINDOW" "$x" "$start_y"
  xdotool mousedown 1
  sleep 0.08
  for step in 1 2 3 4; do
    y="$((start_y + (end_y - start_y) * step / 4))"
    xdotool mousemove --sync --window "$WINDOW" "$x" "$y"
    sleep 0.06
  done
  xdotool mouseup 1
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  sleep 0.45
  sample_rss
}
touch_swipe_horizontal() {
  local start_x="$1" end_x="$2" y="$3" label="$4" step x
  xdotool mousemove --sync --window "$WINDOW" "$start_x" "$y"
  xdotool mousedown 1
  sleep 0.08
  for step in 1 2 3 4; do
    x="$((start_x + (end_x - start_x) * step / 4))"
    xdotool mousemove --sync --window "$WINDOW" "$x" "$y"
    sleep 0.06
  done
  xdotool mouseup 1
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  sleep 0.45
  sample_rss
}
touch_ocr_text() {
  local image="$1" query="$2" label="$3" coords x y
  coords="$(tesseract "$image" stdout --psm 6 tsv 2>/dev/null | "${PYTHON:-python}" -c \
    'import csv,sys; rows=csv.DictReader(sys.stdin,delimiter=chr(9)); q=sys.argv[1].casefold(); hit=next((r for r in rows if q in r["text"].casefold()),None); print("{} {}".format(int(hit["left"])+int(hit["width"])//2, int(hit["top"])+int(hit["height"])//2) if hit else "")' "$query")"
  if [[ -z "$coords" ]]; then
    echo "Could not find $query in $image for $label." >&2
    exit 1
  fi
  read -r x y <<<"$coords"
  touch_tap "$x" "$y" "$label"
}
touch_ocr_text_last() {
  local image="$1" query="$2" label="$3" coords x y
  coords="$(tesseract "$image" stdout --psm 6 tsv 2>/dev/null | "${PYTHON:-python}" -c \
    'import csv,sys; rows=csv.DictReader(sys.stdin,delimiter=chr(9)); q=sys.argv[1].casefold(); hits=[r for r in rows if q == r["text"].casefold()]; hit=hits[-1] if hits else None; print("{} {}".format(int(hit["left"])+int(hit["width"])//2, int(hit["top"])+int(hit["height"])//2) if hit else "")' "$query")"
  if [[ -z "$coords" ]]; then
    echo "Could not find the last $query in $image for $label." >&2
    exit 1
  fi
  read -r x y <<<"$coords"
  touch_tap "$x" "$y" "$label"
}
touch_ocr_value() {
  local image="$1" query="$2" label="$3" direction="$4" coords x y width
  coords="$(tesseract "$image" stdout --psm 6 tsv 2>/dev/null | "${PYTHON:-python}" -c \
    'import csv,sys; rows=csv.DictReader(sys.stdin,delimiter=chr(9)); q=sys.argv[1].casefold(); hit=next((r for r in rows if q in r["text"].casefold()),None); print("{} {}".format(int(hit["left"])+int(hit["width"])//2, int(hit["top"])+int(hit["height"])//2) if hit else "")' "$query")"
  if [[ -z "$coords" ]]; then
    echo "Could not find value $query in $image for $label." >&2
    exit 1
  fi
  read -r _ y <<<"$coords"
  width="$(identify -format '%w' "$image")"
  case "$direction" in
    decrease) x="$((width * 3 / 4))" ;;
    increase) x="$((width * 11 / 12))" ;;
    *) echo "Unknown touch value direction: $direction" >&2; exit 1 ;;
  esac
  touch_tap "$x" "$y" "$label"
}
open_library() {
  if touch_profile; then
    local width height
    read -r width height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/$PROFILE-home.png")"
    touch_tap "$((width / 6))" "$((height / 25))" home_open_library_touch
  else
    press Left home_open_library
  fi
}
open_selected_book() {
  local format="$1" row="$2"
  if touch_profile; then
    local width height y_milli
    local -a row_center_milli=(0 406 455 505 555 605)
    read -r width height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/$PROFILE-library.png")"
    y_milli="${row_center_milli[$row]}"
    touch_tap "$((width / 2))" "$((height * y_milli / 1000))" "open_${format}_touch"
  else
    press Return "open_$format"
  fi
}
touch_page_turn() {
  local direction="$1" format="$2" image="$OUTPUT_DIR/$PROFILE-reader_${format}_page1.png"
  local width height x
  read -r width height <<<"$(identify -format '%w %h' "$image")"
  if [[ "$direction" == next ]]; then x="$((width * 2 / 3))"; else x="$((width / 6))"; fi
  touch_tap "$x" "$((height / 2))" "reader_${format}_${direction}_page_touch"
}
return_home() {
  local format="$1"
  if touch_profile; then
    local width height
    read -r width height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/$PROFILE-reader_${format}_page_back.png")"
    touch_swipe "$((width / 2))" "$((height * 99 / 100))" "$((height * 3 / 4))" \
      "reader_${format}_home_edge_swipe"
  else
    press Escape "reader_${format}_return_home"
  fi
}
assert_changed() {
  local before="$1" after="$2" metric
  metric="$(compare -metric AE "$OUTPUT_DIR/$PROFILE-$before.png" "$OUTPUT_DIR/$PROFILE-$after.png" null: 2>&1 || true)"
  metric="${metric%% *}"
  if [[ ! "$metric" =~ ^[0-9]+$ ]] || (( metric == 0 )); then
    echo "Screen did not change after navigation: $before -> $after ($metric pixels)" >&2
    exit 1
  fi
  printf '%s,%s,%s\n' "$before" "$after" "$metric" >> "$OUTPUT_DIR/screenshot-comparisons.csv"
  printf 'PASS screen changed: %s -> %s (%s pixels)\n' "$before" "$after" "$metric" >> "$ASSERTIONS"
}
assert_reader_text() {
  local stage="$1" format="$2" text_file normalized
  text_file="$OUTPUT_DIR/$PROFILE-$stage.txt"
  normalized="$(tr -cd '[:alnum:]' < "$text_file" | tr '[:lower:]' '[:upper:]')"
  if [[ "$normalized" != *"CLOUDSMOKE"* ]]; then
    echo "OCR did not find the synthetic $format reader marker in $stage." >&2
    cat "$text_file" >&2
    echo "--- Simulator trace at the failed reader assertion ---" >&2
    cat "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  if [[ "$format" == "XTC" ]]; then
    if ! grep -Fq 'Header: magic=0x00435458 (XTC), ver=1.0, pages=2, bitDepth=1' "$OUTPUT_DIR/simulator.log" ||
       ! grep -Fq 'Rendered page 1/2 (1-bit)' "$OUTPUT_DIR/simulator.log"; then
      echo "XTC reader trace did not confirm the 1-bit fixture and page render." >&2
      cat "$text_file" >&2
      tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
      exit 1
    fi
  elif [[ "$format" == "XTCH" ]]; then
    # XTCH's grayscale streaming path returns after its multi-pass render, before
    # the generic XTC page-summary log. Verify the parsed 2-bit header here;
    # visible fixture text and subsequent page-difference/navigation checks
    # below prove the rendered output without depending on that generic log.
    if ! grep -Fq 'Header: magic=0x48435458 (XTCH), ver=1.0, pages=2, bitDepth=2' "$OUTPUT_DIR/simulator.log" ||
       ! grep -Fq 'stage=workspace_allocated kind=xtch bytes=' "$OUTPUT_DIR/simulator.log" ||
       ! grep -Fq 'stage=workspace_released kind=xtch bytes=' "$OUTPUT_DIR/simulator.log" ||
       grep -Fq 'Failed to stream XTCH page' "$OUTPUT_DIR/simulator.log"; then
      echo "XTCH reader trace did not confirm a valid 2-bit fixture render." >&2
      cat "$text_file" >&2
      tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
      exit 1
    fi
  elif [[ "$normalized" != *"$format"* ]]; then
    echo "OCR did not identify the synthetic $format title in $stage." >&2
    cat "$text_file" >&2
    exit 1
  fi
  printf 'PASS %s reader rendered its synthetic %s title\n' "$stage" "$format" >> "$ASSERTIONS"
}

assert_ocr_text() {
  local stage="$1" needle="$2" text_file normalized
  text_file="$OUTPUT_DIR/$PROFILE-$stage.txt"
  normalized="$(tr -cd '[:alnum:]' < "$text_file" | tr '[:lower:]' '[:upper:]')"
  if [[ "$normalized" != *"$needle"* ]]; then
    echo "OCR did not find '$needle' in $stage." >&2
    cat "$text_file" >&2
    exit 1
  fi
  printf 'PASS %s screen contains %s\n' "$stage" "$needle" >> "$ASSERTIONS"
}
assert_reader_page_marker() {
  local format="$1" stage="$2" page="$3" marker
  case "$format:$page" in
    EPUB:1|EPUB:back) marker=PAGE1 ;;
    EPUB:2) marker=PAGE5 ;;
    TXT:1|TXT:back) marker=SECTION1 ;;
    TXT:2) marker=SECTION5 ;;
    CBZ:1|CBZ:back|XTC:1|XTC:back|XTCH:1|XTCH:back) marker=CLOUDSMOKE ;;
    CBZ:2|XTC:2|XTCH:2) marker=PAGE ;;
    *) echo "Unknown page marker: $format/$page" >&2; exit 2 ;;
  esac
  assert_ocr_text "$stage" "$marker"
}

assert_reader_page_restored() {
  local format="$1" reference="$OUTPUT_DIR/$PROFILE-reader_${1}_page1.png"
  local actual="$OUTPUT_DIR/$PROFILE-reader_${1}_page_back.png" dimensions width height body_height area max_pixels metric tmp_dir
  dimensions="$(identify -format '%w %h' "$reference")"
  read -r width height <<< "$dimensions"
  body_height="$((height - 128))"
  area="$((width * body_height))"
  max_pixels="$(((area + 199) / 200))" # 0.5% pixel tolerance for partial-refresh residue.
  tmp_dir="$(mktemp -d)"
  convert "$reference" -crop "${width}x${body_height}+0+64" +repage "$tmp_dir/reference.png"
  convert "$actual" -crop "${width}x${body_height}+0+64" +repage "$tmp_dir/actual.png"
  metric="$(compare -metric AE "$tmp_dir/reference.png" "$tmp_dir/actual.png" null: 2>&1 || true)"
  metric="${metric%% *}"
  rm -rf "$tmp_dir"
  if [[ ! "$metric" =~ ^[0-9]+$ ]] || (( metric > max_pixels )); then
    echo "Reader Back did not restore $format page 1 within the ${max_pixels}-pixel body tolerance ($metric)." >&2
    exit 1
  fi
  printf '%s,%s,%s\n' "reader_${format}_page1" "reader_${format}_page_back_body" "$metric" \
    >> "$OUTPUT_DIR/screenshot-comparisons.csv"
  printf 'PASS %s Back restored page 1 (%s/%s body pixels differ)\n' \
    "$format" "$metric" "$max_pixels" >> "$ASSERTIONS"
}


wait_for_cbz_page_ready() {
  local page="$1" previous_count="$2" count attempt
  for attempt in $(seq 1 100); do
    count="$(grep -F -c "CBZUI] page_ready page=$page " "$OUTPUT_DIR/simulator.log" || true)"
    if (( count > previous_count )); then
      # Let the activity leave its input gate after the completed foreground
      # render before sending the next navigation action.
      sleep 0.12
      return 0
    fi
    sleep 0.05
  done
  echo "Timed out waiting for CBZ page $page to finish rendering." >&2
  tail -n 40 "$OUTPUT_DIR/simulator.log" >&2
  exit 1
}

reader_render_count() {
  grep -F -c 'Rendered page in ' "$OUTPUT_DIR/simulator.log" || true
}

reader_settings_invalidation_count() {
  grep -F -c 'settings_relayout_invalidated' "$OUTPUT_DIR/simulator.log" || true
}

wait_for_reader_render() {
  local previous_count="$1" label="$2" count attempt
  for attempt in $(seq 1 200); do
    count="$(reader_render_count)"
    if (( count > previous_count )); then
      printf 'PASS Reader page render completed after %s (render=%s)\n' "$label" "$count" >> "$ASSERTIONS"
      return 0
    fi
    sleep 0.05
  done
  echo "Timed out waiting for a completed Reader page render after $label." >&2
  tail -n 50 "$OUTPUT_DIR/simulator.log" >&2
  exit 1
}

select_library_fixture() {
  local format="$1" expected_row="$2" attempt stage screenshot selected
  # The Library preserves its selected row across Reader returns, while detail
  # metadata can refer to the last opened book. Read the focused-row pattern
  # directly from the blank right gutter instead of inferring it from OCR text.
  for ((attempt = 0; attempt < 6; ++attempt)); do
    stage="library_selection_${format}_${attempt}"
    capture "$stage"
    screenshot="$OUTPUT_DIR/$PROFILE-$stage.png"
    selected="$("${PYTHON:-python}" "$ROOT/scripts/cloud/detect_simulator_library_selection.py" "$screenshot")"
    if [[ "$selected" == "$expected_row" ]]; then
      printf 'PASS Library selected fixture %s (%s) after %s Down events\n' \
        "$format" "$expected_row" "$attempt" >> "$ASSERTIONS"
      return 0
    fi
    if (( attempt < 5 )); then
      press Down "library_find_${format}_$((attempt + 1))"
    fi
  done
  echo "Could not select synthetic $format fixture (expected Library row $expected_row)." >&2
  echo "Last selection signal: $selected" >&2
  exit 1
}

exercise_epub_reader_controls() {
  local previous_render_count previous_invalidation_count
  # The virtual settings profile maps a held Confirm to the real shared Reader
  # drawer, then checks font size, polarity, and each status edge independently.
  press_hold Return epub_open_reader_drawer
  capture reader_EPUB_drawer_open
  assert_changed reader_EPUB_page1 reader_EPUB_drawer_open
  if touch_profile; then
    assert_ocr_text reader_EPUB_drawer_open 14PT
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-reader_EPUB_drawer_open.png" Size epub_drawer_select_font_size_touch
    capture reader_EPUB_font_size_row_selected
    assert_changed reader_EPUB_drawer_open reader_EPUB_font_size_row_selected
    previous_render_count="$(reader_render_count)"
    previous_invalidation_count="$(reader_settings_invalidation_count)"
    # The selected row is white-on-black and this simulator's plain OCR pass
    # drops its value. Reuse the unselected capture for the stable row y, then
    # tap the actual increase zone with touch_ocr_value.
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_drawer_open.png" 14 \
      epub_drawer_increase_font_size_touch increase
    if ! grep -Fq 'settings_relayout_scheduled row=1 font_index=2 font_pt=16' "$OUTPUT_DIR/simulator.log" ||
       ! grep -Fq 'settings_relayout_begin font_index=2 font_pt=16' "$OUTPUT_DIR/simulator.log" ||
       (( $(reader_settings_invalidation_count) <= previous_invalidation_count )); then
      echo "Picco touch value tap did not apply the expected 14 pt to 16 pt Reader setting." >&2
      tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
      exit 1
    fi
  else
    press Down epub_drawer_select_font_size
    previous_render_count="$(reader_render_count)"
    press Right epub_drawer_increase_font_size
  fi
  wait_for_reader_render "$previous_render_count" epub_drawer_increase_font_size
  if touch_profile; then
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-reader_EPUB_font_size_row_selected.png" Family \
      epub_select_family_after_font_size
  fi
  capture reader_EPUB_font_size_changed
  assert_changed reader_EPUB_drawer_open reader_EPUB_font_size_changed
  if touch_profile; then assert_ocr_text reader_EPUB_font_size_changed 16PT; fi
  previous_render_count="$(reader_render_count)"
  if touch_profile; then
    previous_invalidation_count="$(reader_settings_invalidation_count)"
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_font_size_changed.png" 16 \
      epub_drawer_restore_font_size_touch decrease
    if ! grep -Fq 'settings_relayout_scheduled row=1 font_index=1 font_pt=14' "$OUTPUT_DIR/simulator.log" ||
       ! grep -Fq 'settings_relayout_begin font_index=1 font_pt=14' "$OUTPUT_DIR/simulator.log" ||
       (( $(reader_settings_invalidation_count) <= previous_invalidation_count )); then
      echo "Picco touch value tap did not restore the Reader font size to 14 pt." >&2
      tail -n 80 "$OUTPUT_DIR/simulator.log" >&2
      exit 1
    fi
  else
    press Left epub_drawer_restore_font_size
  fi
  wait_for_reader_render "$previous_render_count" epub_drawer_restore_font_size
  if touch_profile; then
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-reader_EPUB_font_size_row_selected.png" Family \
      epub_select_family_after_restore
  fi
  capture reader_EPUB_font_size_restored
  assert_changed reader_EPUB_font_size_changed reader_EPUB_font_size_restored
  if touch_profile; then assert_ocr_text reader_EPUB_font_size_restored 14PT; fi

  if touch_profile; then
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-reader_EPUB_font_size_restored.png" Display epub_open_display_settings_touch
    capture reader_EPUB_display_settings
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_display_settings.png" Dark \
      epub_drawer_enable_dark_mode_touch increase
  else
    for _ in 1 2 3 4 5 6 7; do press Down epub_drawer_select_next_control; done
    press Right epub_drawer_enable_dark_mode
  fi
  capture reader_EPUB_dark_mode_on
  assert_changed reader_EPUB_font_size_restored reader_EPUB_dark_mode_on
  if touch_profile; then
    # Tapping a value selects the row; use the pre-toggle unselected screen to
    # derive the row y because contrast/theme changes can defeat plain OCR.
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_display_settings.png" Dark \
      epub_drawer_restore_light_mode_touch decrease
  else
    press Right epub_drawer_restore_light_mode
  fi
  capture reader_EPUB_dark_mode_off
  assert_changed reader_EPUB_dark_mode_on reader_EPUB_dark_mode_off

  if touch_profile; then
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_display_settings.png" Top \
      epub_drawer_enable_top_status_touch increase
  else
    press Down epub_drawer_select_top_status
    press Right epub_drawer_enable_top_status
  fi
  capture reader_EPUB_top_status_on
  assert_changed reader_EPUB_dark_mode_off reader_EPUB_top_status_on
  if touch_profile; then
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_display_settings.png" Top \
      epub_drawer_restore_top_status_touch decrease
  else
    press Right epub_drawer_restore_top_status
  fi
  capture reader_EPUB_top_status_off
  assert_changed reader_EPUB_top_status_on reader_EPUB_top_status_off

  if touch_profile; then
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_top_status_off.png" Bottom \
      epub_drawer_hide_bottom_status_touch decrease
  else
    press Down epub_drawer_select_bottom_status
    press Right epub_drawer_hide_bottom_status
  fi
  capture reader_EPUB_bottom_status_off
  assert_changed reader_EPUB_top_status_off reader_EPUB_bottom_status_off
  if touch_profile; then
    touch_ocr_value "$OUTPUT_DIR/$PROFILE-reader_EPUB_display_settings.png" Bottom \
      epub_drawer_restore_bottom_status_touch increase
  else
    press Right epub_drawer_restore_bottom_status
  fi
  capture reader_EPUB_bottom_status_on
  assert_changed reader_EPUB_bottom_status_off reader_EPUB_bottom_status_on

  if touch_profile; then
    local width height
    read -r width height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/$PROFILE-reader_EPUB_bottom_status_on.png")"
    # The touch drawer closes from the unused area above its panel. Escape is
    # the button route and leaves the touch-owned drawer open in this profile.
    touch_tap "$((width / 2))" "$((height / 8))" epub_close_reader_drawer_touch_outside
  else
    press Escape epub_close_reader_drawer
  fi
  capture reader_EPUB_after_drawer
  if touch_profile; then
    local normalized
    normalized="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/$PROFILE-reader_EPUB_after_drawer.txt" | tr '[:lower:]' '[:upper:]')"
    if [[ "$normalized" != *PAGE1* ]]; then
      echo "Picco touch did not restore EPUB page 1 after closing the Reader drawer." >&2
      cat "$OUTPUT_DIR/$PROFILE-reader_EPUB_after_drawer.txt" >&2
      exit 1
    fi
    if [[ "$normalized" == *READEROPTIONS* ]]; then
      echo "Picco touch Reader drawer remained open after the outside tap." >&2
      cat "$OUTPUT_DIR/$PROFILE-reader_EPUB_after_drawer.txt" >&2
      exit 1
    fi
    printf 'PASS Picco touch closed the Reader drawer and restored EPUB page 1\n' >> "$ASSERTIONS"
  fi
}

capture home
# The Nooir bookshelf's left front button opens the Library directly, including
# the empty-first-boot case.
open_library
sleep 0.7
capture library
press Down library_move_next
capture library_next
assert_changed library library_next
press Up library_move_previous
capture library_previous
assert_changed library_next library_previous

formats=(EPUB TXT CBZ XTC XTCH)
for index in "${!formats[@]}"; do
  format="${formats[$index]}"
  if (( index > 0 )); then
    # Reader Back returns to the Nooir bookshelf; its left front button opens
    # the Library regardless of the recent-book selection.
    open_library
    sleep 0.7
    capture "library_before_$format"
    assert_changed "home_after_${formats[$((index - 1))]}" "library_before_$format"
  fi
  select_library_fixture "$format" "$((index + 1))"
  open_selected_book "$format" "$((index + 1))"
  sleep 1.4
  capture "reader_${format}_page1"
  assert_reader_text "reader_${format}_page1" "$format"
  assert_reader_page_marker "$format" "reader_${format}_page1" 1
  if [[ "$format" == "EPUB" ]]; then
    exercise_epub_reader_controls
    if [[ "$PROFILE" == simulator_x4classic ]]; then
      # Reuse the X4-family SDL2 screen and physical-button path with the
      # Classic capability define. This is host UI evidence, not firmware QEMU.
      classic_menu_stage=""
      for attempt in 1 2 3; do
        stage="classic_reader_menu_attempt_$attempt"
        press Return "classic_reader_open_menu_$attempt"
        capture "$stage"
        normalized="$(tr -cd '[:alnum:]' < "$OUTPUT_DIR/$PROFILE-$stage.txt" | tr '[:lower:]' '[:upper:]')"
        if [[ "$normalized" == *SELECTCHAPTER* || "$normalized" == *READEROPTIONS* ]]; then
          classic_menu_stage="$stage"
          break
        fi
      done
      if [[ -z "$classic_menu_stage" ]]; then
        echo "Classic Reader menu did not open after three Confirm attempts." >&2
        exit 1
      fi
      for step in $(seq 1 12); do press Down "classic_reader_select_nearby_$step"; done
      capture classic_reader_nearby_selected
      assert_ocr_text classic_reader_nearby_selected NEARBY
      press Return classic_reader_open_nearby
      sleep 0.35
      capture nearby_simulator_status
      assert_ocr_text nearby_simulator_status SIMULATOR
      press Escape classic_reader_close_nearby
      capture classic_reader_after_nearby
      assert_ocr_text classic_reader_after_nearby PAGE1
    fi
    if [[ "$PROFILE" == simulator_x3 ]]; then
      # A/D inject raw synthetic gyro impulses through the X3 simulator HAL;
      # page movement must still be produced by ReaderUtils via HalTiltSensor.
      press_hold d x3_tilt_page_forward
      capture reader_EPUB_x3_tilt_forward
      assert_changed reader_EPUB_after_drawer reader_EPUB_x3_tilt_forward
      press_hold a x3_tilt_page_back
      capture reader_EPUB_x3_tilt_back
      assert_changed reader_EPUB_x3_tilt_forward reader_EPUB_x3_tilt_back
      printf 'PASS X3 synthetic tilt inputs navigate through the simulator HAL\n' >> "$ASSERTIONS"
    fi
  fi
  if [[ "$format" == "CBZ" ]]; then
    previous_page_ready_count="$(grep -F -c 'CBZUI] page_ready page=2 ' "$OUTPUT_DIR/simulator.log" || true)"
    if touch_profile; then touch_page_turn next "$format"; else press Down "reader_${format}_next_page"; fi
    wait_for_cbz_page_ready 2 "$previous_page_ready_count"
  else
    if touch_profile; then touch_page_turn next "$format"; else press Down "reader_${format}_next_page"; fi
  fi
  capture "reader_${format}_page2"
  assert_changed "reader_${format}_page1" "reader_${format}_page2"
  assert_reader_page_marker "$format" "reader_${format}_page2" 2
  if [[ "$format" == "CBZ" ]]; then
    # CBZ page rendering is asynchronous. Wait for its completion before
    # testing Back so the input is evaluated by the idle reader state.
    previous_page_ready_count="$(grep -F -c 'CBZUI] page_ready page=1 ' "$OUTPUT_DIR/simulator.log" || true)"
    if touch_profile; then touch_page_turn previous "$format"; else press Up "reader_${format}_previous_page"; fi
    wait_for_cbz_page_ready 1 "$previous_page_ready_count"
  else
    if touch_profile; then touch_page_turn previous "$format"; else press Up "reader_${format}_previous_page"; fi
  fi
  capture "reader_${format}_page_back"
  assert_changed "reader_${format}_page2" "reader_${format}_page_back"
  assert_reader_page_marker "$format" "reader_${format}_page_back" back
  assert_reader_page_restored "$format"
  return_home "$format"
  sleep 0.45
  capture "home_after_${format}"
  assert_changed "reader_${format}_page_back" "home_after_${format}"
  if [[ "$format" == "EPUB" ]]; then
    capture home_bookish_shelf
    assert_changed home home_bookish_shelf
    printf 'PASS recent bookshelf renders a synthetic book with the Bookish spine profile\n' >> "$ASSERTIONS"
  fi
done

if [[ "$PROFILE" == simulator_x4classic ]]; then
  # The calendar/journal fixture is disposable and UTC matches the simulator
  # HalClock compatibility layer. Keep these captures on the button-only path.
  press Escape classic_open_home_menu_for_stats
  for step in $(seq 1 4); do press Down "classic_select_reading_stats_$step"; done
  press Return classic_open_reading_stats
  sleep 0.45
  capture classic_reading_stats_overview
  assert_ocr_text classic_reading_stats_overview READING
  press Right classic_select_calendar
  capture classic_reading_calendar
  assert_ocr_text classic_reading_calendar "${today:0:6}"
  press Return classic_open_calendar_actions
  capture classic_calendar_actions
  assert_ocr_text classic_calendar_actions EDITJOURNAL
  press_once Down classic_select_edit_journal
  capture classic_journal_option_selected
  assert_changed classic_calendar_actions classic_journal_option_selected
  press_once Return classic_open_journal_editor
  sleep 0.35
  capture classic_reading_journal
  assert_ocr_text classic_reading_journal READINGJOURNAL
  # Use one key pulse here. A 0.8 s hold can produce Escape key-repeat events
  # in SDL2 and close both KeyboardEntry and ReadingStats before the state
  # assertion below has a chance to observe the intermediate Stats screen.
  press_once Escape classic_cancel_journal_editor
  sleep 0.25
  capture classic_journal_closed
  assert_ocr_text classic_journal_closed STATISTICS
  press_once Escape classic_return_home_from_stats
  sleep 0.25
  capture classic_stats_closed
  assert_ocr_text classic_stats_closed LIBRARY
fi

# Open Settings through the bookshelf's real menu and then navigate its Reader
# tab and accordion section using device-mapped side-button input.
if touch_profile; then
  local_width="$(identify -format '%w' "$OUTPUT_DIR/$PROFILE-home.png")"
  local_height="$(identify -format '%h' "$OUTPUT_DIR/$PROFILE-home.png")"
  # Folio Shelf opens its menu from the shared Back gesture: right swipe
  # starting in the left 25%. The bottom-edge Home gesture only returns from
  # child activities and does not open Settings from the shelf.
  touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
    "$((local_height / 2))" home_open_actions_menu_touch
  capture home_actions_menu_touch
  assert_changed home home_actions_menu_touch
  assert_ocr_text home_actions_menu_touch SETTINGS
  touch_ocr_text "$OUTPUT_DIR/$PROFILE-home_actions_menu_touch.png" SETTINGS home_open_settings_touch
else
  press Escape home_settings_menu
  press Down home_menu_transfer_to_settings
  press Return open_settings
fi
sleep 0.45
capture settings
assert_changed home settings
assert_ocr_text settings SETTING
if touch_profile; then
  touch_ocr_text "$OUTPUT_DIR/$PROFILE-settings.png" Reader settings_select_reader_tab_touch
else
  press Down settings_select_reader_tab
fi
capture settings_reader_tab
assert_changed settings settings_reader_tab
if touch_profile; then
  # The TSV locator matches individual words, so target the unique first word
  # of the section label instead of passing a phrase that OCR splits in two.
  touch_ocr_text "$OUTPUT_DIR/$PROFILE-settings_reader_tab.png" Text \
    settings_expand_reader_section_touch
else
  press Return settings_expand_reader_section
fi
capture settings_reader_section
assert_changed settings_reader_tab settings_reader_section
assert_ocr_text settings_reader_section TEXTSETTINGS
printf 'PASS Home -> Library -> all reader formats -> Bookish shelf -> Reader settings\n' >> "$ASSERTIONS"

# Return from the Text Settings child activity before switching the parent
# Settings tab to System.
if touch_profile; then
  read -r local_width local_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/$PROFILE-settings_reader_section.png")"
  touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
    "$((local_height / 2))" settings_return_from_text_settings_touch_back
else
  press Escape settings_return_from_text_settings
fi
capture settings_returned_from_text_settings
assert_ocr_text settings_returned_from_text_settings SETTINGS
assert_ocr_text settings_returned_from_text_settings DISPLAY
press Down settings_tab_controls_for_plugin_hub
press Down settings_tab_system_for_plugin_hub
capture settings_system_tab_for_plugin_hub
assert_ocr_text settings_system_tab_for_plugin_hub SYSTEM
if [[ "$PROFILE" == simulator_x4classic ]]; then
  press Return settings_expand_connectivity_for_sync_v1
  capture settings_connectivity_expanded_for_sync_v1
  assert_ocr_text settings_connectivity_expanded_for_sync_v1 CONNECTIVITY
  sync_selected=0
  for attempt in $(seq 0 7); do
    capture settings_sync_v1_action_selected
    if "${PYTHON:-python}" "$ROOT/scripts/cloud/detect_simulator_selected_settings_row.py" \
        "$OUTPUT_DIR/$PROFILE-settings_sync_v1_action_selected.png" "Sync & Nearby relay"; then
      sync_selected=1
      break
    fi
    if (( attempt < 7 )); then press Right "settings_move_to_sync_v1_$((attempt + 1))"; fi
  done
  if (( sync_selected == 0 )); then
    echo "Sync V1 row was not visibly selected; refusing to activate." >&2
    exit 1
  fi
  press Return settings_open_sync_v1
  sleep 0.45
  capture sync_v1_unprovisioned
  assert_ocr_text sync_v1_unprovisioned NOAPPROVEDRELAYISENROLLED
  press Escape sync_v1_return_to_settings
  press Escape sync_v1_collapse_connectivity
  press Right settings_select_library_for_plugin_hub
  press Right settings_select_system_for_plugin_hub
  press Return settings_expand_system_section_for_plugin_hub
elif touch_profile; then
  touch_ocr_text_last "$OUTPUT_DIR/$PROFILE-settings_system_tab_for_plugin_hub.png" System \
    settings_expand_system_section_touch
else
  press Right settings_select_library_section_for_plugin_hub
  press Right settings_select_system_section_for_plugin_hub
  press Return settings_expand_system_section_for_plugin_hub
fi
capture settings_system_section_expanded_for_plugin_hub
assert_ocr_text settings_system_section_expanded_for_plugin_hub PLUGINHUB
# Settings maps Up/Down to tabs and Right to rows.
if touch_profile; then
  touch_ocr_text "$OUTPUT_DIR/$PROFILE-settings_system_section_expanded_for_plugin_hub.png" Plugin \
    settings_open_plugin_hub_touch
else
  plugin_hub_selected=0
  for attempt in $(seq 0 7); do
    capture settings_plugin_hub_action_selected
    assert_ocr_text settings_plugin_hub_action_selected PLUGINHUB
    if "${PYTHON:-python}" "$ROOT/scripts/cloud/detect_simulator_selected_settings_row.py" \
        "$OUTPUT_DIR/$PROFILE-settings_plugin_hub_action_selected.png" "Plugin Hub"; then
      plugin_hub_selected=1
      break
    fi
    if (( attempt < 7 )); then press Right "settings_move_to_plugin_hub_row_$((attempt + 1))"; fi
  done
  if (( plugin_hub_selected == 0 )); then
    echo "Plugin Hub row was not visibly selected; refusing to activate." >&2
    exit 1
  fi
  press Return settings_open_plugin_hub
fi
sleep 0.6
capture settings_plugin_hub_read_only
assert_ocr_text settings_plugin_hub_read_only PLUGINHUB
assert_ocr_text settings_plugin_hub_read_only UNVERIFIED
# The stock build explains the install gate here. Match the prefix visible
# on the smaller screen, where the last word may be truncated.
assert_ocr_text settings_plugin_hub_read_only INSTALLANDUPDATEREQUIREATRUSTED

if [[ -n "${NOOIR_SIM_RESOURCE_FIXTURES:-}" ]] && { [[ "$PROFILE" == simulator_x3 ]] || touch_profile; }; then
  open_resource_row() {
    local label="$1" stage="$2"
    if touch_profile; then
      capture "${stage}_row"
      touch_ocr_text "$OUTPUT_DIR/$PROFILE-${stage}_row.png" "${label%% *}" "${stage}_open_touch"
      return
    fi
    for attempt in $(seq 0 24); do
      capture "${stage}_row"
      if "${PYTHON:-python}" "$ROOT/scripts/cloud/detect_simulator_selected_settings_row.py" \
        "$OUTPUT_DIR/$PROFILE-${stage}_row.png" "$label"; then
        press Return "${stage}_open"
        return
      fi
      press Right "${stage}_move_$attempt"
    done
    echo "Resource settings row was not selected: $label" >&2
    return 1
  }
  wait_resource_commit() {
    local category="$1"
    for attempt in $(seq 1 40); do
      if grep -Fq "Committed $category" "$OUTPUT_DIR/simulator.log"; then
        printf 'PASS signed %s published through its category installer\n' "$category" >> "$ASSERTIONS"
        return
      fi
      sleep 0.25
    done
    echo "Signed $category did not publish" >&2
    tail -80 "$OUTPUT_DIR/simulator.log" >&2
    return 1
  }

  if touch_profile; then
    read -r local_width local_height <<<"$(identify -format '%w %h' \
      "$OUTPUT_DIR/$PROFILE-settings_plugin_hub_read_only.png")"
    touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
      "$((local_height / 2))" resource_leave_plugin_hub_touch_back
  else
    press Escape resource_leave_plugin_hub
  fi
  open_resource_row 'Language' resource_language
  capture resource_language_available
  assert_ocr_text resource_language_available LANGUAGE
  if touch_profile; then
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-resource_language_available.png" Fran resource_language_install_touch
  else
    press Up resource_language_select_download
    press Return resource_language_install
  fi
  wait_resource_commit language
  capture resource_language_installed
  "${PYTHON:-python}" -c 'import json,sys; s=json.load(open(sys.argv[1])); assert s["language"] == "FR" and s["languageCacheGeneration"] > 0' \
    "$SD_ROOT/books/.crosspoint/settings.json"
  if touch_profile; then
    read -r local_width local_height <<<"$(identify -format '%w %h' \
      "$OUTPUT_DIR/$PROFILE-resource_language_installed.png")"
    touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
      "$((local_height / 2))" resource_language_back_touch
    capture resource_settings_after_language
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-resource_settings_after_language.png" Reader resource_reader_tab_touch
  else
    press Escape resource_language_back
    press Up resource_previous_tab
    press Up resource_reader_tab
  fi
  capture resource_reader_settings
  assert_ocr_text resource_reader_settings SETTINGS
  open_resource_row 'Prepare Dictionary Indexes' resource_dictionary
  capture resource_dictionary_available
  if touch_profile; then
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-resource_dictionary_available.png" English \
      resource_dictionary_install_touch
  else
    press Return resource_dictionary_install
  fi
  wait_resource_commit dictionary
  capture resource_dictionary_installed
  test -n "$(find "$SD_ROOT/books" -path '*/english-basic/*.ifo' -print -quit)"
  if touch_profile; then
    read -r local_width local_height <<<"$(identify -format '%w %h' \
      "$OUTPUT_DIR/$PROFILE-resource_dictionary_installed.png")"
    touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
      "$((local_height / 2))" resource_dictionary_dismiss_result_touch_back
    read -r local_width local_height <<<"$(identify -format '%w %h' \
      "$OUTPUT_DIR/$PROFILE-resource_dictionary_row.png")"
    touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
      "$((local_height / 2))" resource_dictionary_back_touch
  else
    press Escape resource_dictionary_dismiss_result
    press Escape resource_dictionary_back
  fi

  open_resource_row 'Manage Fonts' resource_font
  capture resource_font_available
  if touch_profile; then
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-resource_font_available.png" Lexend resource_font_select_family_touch
    capture resource_font_size_options
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-resource_font_size_options.png" available \
      resource_font_install_touch
  else
    # Skip Download All and select the signed family and its size picker.
    press Down resource_font_skip_download_all
    press Return resource_font_select_family
    press Return resource_font_install
  fi
  wait_resource_commit bitmap-font
  capture resource_font_installed
  cmp "$NOOIR_SIM_RESOURCE_FIXTURES/packages/lexenddeca-8.cpfont" \
    "$(find "$SD_ROOT/books" -name 'LexendDeca_8.cpfont' -print -quit)"
  if touch_profile; then
    read -r local_width local_height <<<"$(identify -format '%w %h' \
      "$OUTPUT_DIR/$PROFILE-resource_font_installed.png")"
    touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
      "$((local_height / 2))" resource_font_dismiss_result_touch_back
    read -r local_width local_height <<<"$(identify -format '%w %h' \
      "$OUTPUT_DIR/$PROFILE-resource_font_row.png")"
    touch_swipe_horizontal "$((local_width / 12))" "$((local_width / 2))" \
      "$((local_height / 2))" resource_font_back_touch
  else
    press Escape resource_font_dismiss_result
    press Escape resource_font_back
  fi

  open_resource_row 'Hyphenation Packs' resource_hyphenation
  capture resource_hyphenation_available
  if touch_profile; then
    touch_ocr_text "$OUTPUT_DIR/$PROFILE-resource_hyphenation_available.png" Fr \
      resource_hyphenation_install_touch
  else
    press Down resource_hyphenation_select_french
    press Return resource_hyphenation_install
  fi
  wait_resource_commit hyphenation
  # The activity restarts to map the newly committed bank. Keep this category last.
  test -s "$SD_ROOT/asset-flash.bin"

  if [[ "$PROFILE" == simulator_x3 ]]; then
    # The installed StarDict fixture contains an exact "apple" entry. Return
    # through the real Settings and Library routes, then invoke Reader Lookup
    # from the normal menu and resolve that word through the installed index.
    press Escape resource_leave_hyphenation_manager
    press Escape resource_leave_settings_for_lookup
    capture home_before_dictionary_lookup
    assert_ocr_text home_before_dictionary_lookup NOOIR
    open_library
    sleep 0.5
    capture library_before_dictionary_lookup
    select_library_fixture EPUB 1
    open_selected_book EPUB 1
    sleep 1.2
    capture reader_before_dictionary_lookup
    assert_reader_text reader_before_dictionary_lookup EPUB
    press Return dictionary_open_reader_menu
    capture dictionary_reader_menu
    assert_ocr_text dictionary_reader_menu LOOKUP
    for step in 1 2 3; do press Down "dictionary_select_lookup_$step"; done
    press Return dictionary_open_word_selector
    sleep 0.4
    capture dictionary_word_selector
    assert_ocr_text dictionary_word_selector APPLE
    for step in $(seq 1 24); do press Up "dictionary_select_first_reader_row_$step"; done
    for step in $(seq 1 16); do press Left "dictionary_select_first_word_$step"; done
    capture dictionary_apple_selected
    press Return dictionary_lookup_apple
    sleep 0.45
    capture dictionary_apple_definition
    assert_ocr_text dictionary_apple_definition APPLE
    printf 'PASS installed English dictionary lookup for EPUB word Apple\n' >> "$ASSERTIONS"
  fi
fi

sample_rss
cat > "$OUTPUT_DIR/report.txt" <<EOF
profile=$PROFILE
simulation=native SDL2 host HAL; not device firmware emulation
startup_to_window_ms=$STARTUP_MS
peak_process_rss_kb=$PEAK_RSS_KB
fixture_formats=EPUB,TXT,CBZ,XTC,XTCH
visual_settings=font-size,dark-mode,independent-top-bottom-status-bars,bookish-shelf,touch-settings
navigation_events=$(($(wc -l < "$OUTPUT_DIR/input-events.csv") - 1))
screenshots=$(find "$OUTPUT_DIR" -maxdepth 1 -type f -name '*.png' | wc -l)
assertions=$(grep -c '^PASS ' "$ASSERTIONS")
EOF
(
  cd "$OUTPUT_DIR"
  sha256sum -- ./*.png > screenshots.sha256
  sha256sum --check screenshots.sha256 >/dev/null
)
cleanup
trap - EXIT INT TERM

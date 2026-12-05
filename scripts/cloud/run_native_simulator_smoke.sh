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
for tool in xdotool xwd convert identify compare tesseract; do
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
  tilt_setting=',"tiltPageTurn":1'
fi
printf '{"fontFamily":0,"fontSize":1,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":4,"recentBookLayout":4,"finishedBookLayout":4,"spineDecorationStyle":3,"readerDarkMode":0,"readerStatusBarTop":0,"readerStatusBarBottom":1%s}\n' \
  "$tilt_setting" > "$SD_ROOT/books/.crosspoint/settings.json"

START_NS="$(date +%s%N)"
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
    echo "Simulator exited before creating its SDL window." >&2
    cat "$OUTPUT_DIR/simulator.log" >&2
    exit 1
  fi
  WINDOW_LIST="$(xdotool search --onlyvisible --pid "$SIM_PID" 2>/dev/null || true)"
  if [[ -z "$WINDOW_LIST" ]]; then
    WINDOW_LIST="$(xdotool search --onlyvisible --name "^${WINDOW_TITLE}$" 2>/dev/null || true)"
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

assert_reader_drawer_visual() {
  local stage="$1" image="$OUTPUT_DIR/$PROFILE-$1.png" text_file="$OUTPUT_DIR/$PROFILE-$1.txt"
  local width height sample_x sample_y selected_sample_y panel_sample selected_sample header_sample footer_sample normalized inverted_text
  width="$(identify -format '%w' "$image")"
  height="$(identify -format '%h' "$image")"
  sample_x="$((width / 2))"
  sample_y="$((height - 65))"
  panel_sample="$(convert "$image" -crop "1x1+${sample_x}+${sample_y}" -format '%[fx:mean]' info:)"
  local expected_polarity="light"
  local dark_mode_scan=0
  if [[ "$stage" == *"dark_mode_on"* ]]; then
    expected_polarity="dark"
    dark_mode_scan=1
  fi
  # Find the middle of the longest selected-color run through the drawer's
  # empty center column. This follows the real row geometry across panel
  # heights and scroll positions instead of assuming a single Y coordinate.
  selected_sample_y="$(convert "$image" -crop "1x${height}+${sample_x}+0" -depth 8 txt:- | awk \
    -v dark="$dark_mode_scan" -v height="$height" '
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
        if (selected) {
          if (run == 0) start = y
          run++
        } else {
          if (run > best) { best = run; best_start = start }
          run = 0
        }
      }
      END {
        if (run > best) { best = run; best_start = start }
        if (best < 12) exit 1
        printf "%d", best_start + int(best / 2)
      }')" || {
    echo "Reader drawer selected row is not visible in $stage." >&2
    exit 1
  }
  selected_sample="$(convert "$image" -crop "1x1+${sample_x}+${selected_sample_y}" -format '%[fx:mean]' info:)"
  header_sample="$(convert "$image" -crop '1x1+12+10' -format '%[fx:mean]' info:)"
  footer_sample="$(convert "$image" -crop "1x1+12+$((height - 10))" -format '%[fx:mean]' info:)"
  if [[ "$expected_polarity" == "dark" ]]; then
    if ! awk -v sample="$panel_sample" 'BEGIN { exit !(sample < 0.12) }'; then
      echo "Dark Reader drawer surface is not dark at $sample_x,$sample_y ($panel_sample)." >&2
      exit 1
    fi
    if ! awk -v selected="$selected_sample" -v header="$header_sample" -v footer="$footer_sample" \
      'BEGIN { exit !(selected > 0.88 && header < 0.12 && footer < 0.12) }'; then
      echo "Dark Reader drawer selection/header/footer contrast is incorrect: $selected_sample/$header_sample/$footer_sample." >&2
      exit 1
    fi
  elif ! awk -v sample="$panel_sample" 'BEGIN { exit !(sample > 0.88) }'; then
    echo "Light Reader drawer surface is not light at $sample_x,$sample_y ($panel_sample)." >&2
    exit 1
  elif ! awk -v selected="$selected_sample" -v header="$header_sample" -v footer="$footer_sample" \
    'BEGIN { exit !(selected < 0.12 && header > 0.88 && footer > 0.88) }'; then
    echo "Light Reader drawer selection/header/footer contrast is incorrect: $selected_sample/$header_sample/$footer_sample." >&2
    exit 1
  fi
  normalized="$(tr -cd '[:alnum:]' < "$text_file" | tr '[:lower:]' '[:upper:]')"
  convert "$image" -negate "$OUTPUT_DIR/$PROFILE-$stage-inverted.png"
  tesseract "$OUTPUT_DIR/$PROFILE-$stage-inverted.png" "$OUTPUT_DIR/$PROFILE-$stage-inverted" --psm 6 2>/dev/null
  inverted_text="$OUTPUT_DIR/$PROFILE-$stage-inverted.txt"
  normalized+="$(tr -cd '[:alnum:]' < "$inverted_text" | tr '[:lower:]' '[:upper:]')"
  local expected_rows=()
  if [[ "$stage" == "reader_EPUB_drawer_open" ]]; then
    expected_rows+=(READERFONT FONTSIZE LINESPACING SCREENMARGIN)
  else
    expected_rows+=(TEXTDARKNESS HYPHENATION DARKMODE)
  fi
  for token in "${expected_rows[@]}"; do
    if [[ "$normalized" != *"$token"* ]]; then
      echo "Reader drawer visual OCR missed $token in $stage." >&2
      exit 1
    fi
  done
  if [[ "$normalized" != *"CHANGE"* || ( "$normalized" != *"UPDOWN"* && "$normalized" != *"SWIPE"* ) ]]; then
    echo "Reader drawer navigation hint is clipped or unreadable in $stage." >&2
    exit 1
  fi
  if [[ "$normalized" != *"READEROPTIONS"* ]]; then
    echo "Reader drawer title is not readable in $stage." >&2
    exit 1
  fi
  printf 'PASS drawer visual: %s rows, selected/header/footer contrast, reverse-video OCR, %s surface=%s\n' \
    "$stage" "$expected_polarity" "$panel_sample" >> "$ASSERTIONS"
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
  # The virtual settings profile maps a held Confirm to the real shared Reader
  # drawer, then checks font size, polarity, and each status edge independently.
  press_hold Return epub_open_reader_drawer
  capture reader_EPUB_drawer_open
  assert_reader_drawer_visual reader_EPUB_drawer_open
  assert_changed reader_EPUB_page1 reader_EPUB_drawer_open
  press Down epub_drawer_select_font_size
  press Right epub_drawer_increase_font_size
  capture reader_EPUB_font_size_changed
  assert_changed reader_EPUB_drawer_open reader_EPUB_font_size_changed
  press Left epub_drawer_restore_font_size
  capture reader_EPUB_font_size_restored
  assert_changed reader_EPUB_font_size_changed reader_EPUB_font_size_restored

  for _ in 1 2 3 4 5 6 7; do press Down epub_drawer_select_next_control; done
  press Right epub_drawer_enable_dark_mode
  capture reader_EPUB_dark_mode_on
  assert_reader_drawer_visual reader_EPUB_dark_mode_on
  assert_changed reader_EPUB_font_size_restored reader_EPUB_dark_mode_on
  press Right epub_drawer_restore_light_mode
  capture reader_EPUB_dark_mode_off
  assert_changed reader_EPUB_dark_mode_on reader_EPUB_dark_mode_off

  press Down epub_drawer_select_top_status
  press Right epub_drawer_enable_top_status
  capture reader_EPUB_top_status_on
  assert_changed reader_EPUB_dark_mode_off reader_EPUB_top_status_on
  press Right epub_drawer_restore_top_status
  capture reader_EPUB_top_status_off
  assert_changed reader_EPUB_top_status_on reader_EPUB_top_status_off

  press Down epub_drawer_select_bottom_status
  press Right epub_drawer_hide_bottom_status
  capture reader_EPUB_bottom_status_off
  assert_changed reader_EPUB_top_status_off reader_EPUB_bottom_status_off
  press Right epub_drawer_restore_bottom_status
  capture reader_EPUB_bottom_status_on
  assert_changed reader_EPUB_bottom_status_off reader_EPUB_bottom_status_on

  press Escape epub_close_reader_drawer
  capture reader_EPUB_after_drawer
}

capture home
# The Nooir bookshelf's left front button opens the Library directly, including
# the empty-first-boot case.
press Left home_open_library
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
    press Left "home_open_library_for_$format"
    sleep 0.7
    capture "library_before_$format"
    assert_changed "home_after_${formats[$((index - 1))]}" "library_before_$format"
  fi
  select_library_fixture "$format" "$((index + 1))"
  press Return "open_$format"
  sleep 1.4
  capture "reader_${format}_page1"
  assert_reader_text "reader_${format}_page1" "$format"
  assert_reader_page_marker "$format" "reader_${format}_page1" 1
  if [[ "$format" == "EPUB" ]]; then
    exercise_epub_reader_controls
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
    press Down "reader_${format}_next_page"
    wait_for_cbz_page_ready 2 "$previous_page_ready_count"
  else
    press Down "reader_${format}_next_page"
  fi
  capture "reader_${format}_page2"
  assert_changed "reader_${format}_page1" "reader_${format}_page2"
  assert_reader_page_marker "$format" "reader_${format}_page2" 2
  if [[ "$format" == "CBZ" ]]; then
    # CBZ page rendering is asynchronous. Wait for its completion before
    # testing Back so the input is evaluated by the idle reader state.
    previous_page_ready_count="$(grep -F -c 'CBZUI] page_ready page=1 ' "$OUTPUT_DIR/simulator.log" || true)"
    press Up "reader_${format}_previous_page"
    wait_for_cbz_page_ready 1 "$previous_page_ready_count"
  else
    press Up "reader_${format}_previous_page"
  fi
  capture "reader_${format}_page_back"
  assert_changed "reader_${format}_page2" "reader_${format}_page_back"
  assert_reader_page_marker "$format" "reader_${format}_page_back" back
  assert_reader_page_restored "$format"
  press Escape "reader_${format}_return_home"
  sleep 0.45
  capture "home_after_${format}"
  assert_changed "reader_${format}_page_back" "home_after_${format}"
  if [[ "$format" == "EPUB" ]]; then
    capture home_bookish_shelf
    assert_changed home home_bookish_shelf
    printf 'PASS recent bookshelf renders a synthetic book with the Bookish spine profile\n' >> "$ASSERTIONS"
  fi
done

# Open Settings through the bookshelf's real menu and then navigate its Reader
# tab and accordion section using device-mapped side-button input.
press Escape home_settings_menu
press Down home_menu_transfer_to_settings
press Return open_settings
sleep 0.45
capture settings
assert_changed home settings
assert_ocr_text settings SETTING
press Down settings_select_reader_tab
capture settings_reader_tab
assert_changed settings settings_reader_tab
press Return settings_expand_reader_section
capture settings_reader_section
assert_changed settings_reader_tab settings_reader_section
assert_ocr_text settings_reader_section TEXTSETTINGS
printf 'PASS Home -> Library -> all reader formats -> Bookish shelf -> Reader settings\n' >> "$ASSERTIONS"

sample_rss
cat > "$OUTPUT_DIR/report.txt" <<EOF
profile=$PROFILE
simulation=native SDL2 host HAL; not ESP32-C3 firmware emulation
startup_to_window_ms=$STARTUP_MS
peak_process_rss_kb=$PEAK_RSS_KB
fixture_formats=EPUB,TXT,CBZ,XTC,XTCH
visual_settings=font-size,dark-mode,independent-top-bottom-status-bars,bookish-shelf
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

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
DENSE_BOOK_COUNT="${NOOIR_SMOKE_DENSE_BOOK_COUNT:-0}"
if [[ ! "$DENSE_BOOK_COUNT" =~ ^[0-9]+$ ]] || (( DENSE_BOOK_COUNT > 200 )); then echo "Dense book count must be 0-200." >&2; exit 2; fi
if (( DENSE_BOOK_COUNT > 0 )); then
  fixture="$SD_ROOT/books/01 Nooir Cloud Smoke EPUB.epub"
  for ((index = 1; index <= DENSE_BOOK_COUNT; ++index)); do
    printf -v title '%02d' "$((5 + index))"
    cp "$fixture" "$SD_ROOT/books/$title Nooir Dense Fixture $index.epub"
  done
fi
# Use a fully valid minimal settings document so each run opens the shared
# Recent/Finished bookshelf, Bookish spine layout, and format Reader options.
# Keep it inside this run's disposable virtual SD fixture.
mkdir -p "$SD_ROOT/books/.crosspoint"
UI_THEME="${NOOIR_SMOKE_UI_THEME:-4}"
if [[ "$UI_THEME" != "4" && "$UI_THEME" != "5" ]]; then echo "NOOIR_SMOKE_UI_THEME must be 4 or 5." >&2; exit 2; fi
PAGE_REPEAT="${NOOIR_SMOKE_PAGE_REPEAT:-0}"
if [[ ! "$PAGE_REPEAT" =~ ^[0-9]+$ ]] || (( PAGE_REPEAT > 50 )); then echo "Page repeat must be 0-50." >&2; exit 2; fi
tilt_setting=""
if [[ "$PROFILE" == simulator_x3 ]]; then
  tilt_setting=',"tiltPageTurn":1'
fi
printf '{"fontFamily":0,"fontSize":1,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":%s,"recentBookLayout":4,"finishedBookLayout":4,"spineDecorationStyle":3,"readerDarkMode":0,"readerStatusBarTop":0,"readerStatusBarBottom":1%s}\n' \
  "$UI_THEME" "$tilt_setting" > "$SD_ROOT/books/.crosspoint/settings.json"
# Start the benchmark/navigation workload at its requested screen. A fresh
# disposable 1.6.8 fixture must acknowledge What's New so the notice cannot
# intercept simulator input or distort the matched workload.
printf '{"whatsNewVersion":168}\n' > "$SD_ROOT/books/.crosspoint/state.json"

START_NS="$(date +%s%N)"
CROSSPOINT_SIM_SD="$SD_ROOT/books" CROSSINK_LANGUAGE_FLASH="$SD_ROOT/asset-flash.bin" \
  "$PROGRAM" >"$OUTPUT_DIR/simulator.log" 2>&1 &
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
printf 'event,latency_ms,changed_pixels\n' > "$OUTPUT_DIR/visible-response-ms.csv"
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
measure_visible_change() {
  local key="$1" label="$2" reference="$3" start_ns end_ns metric attempt raw image
  raw="$OUTPUT_DIR/$PROFILE-measure-$label.xwd"
  image="$OUTPUT_DIR/$PROFILE-measure-$label.png"
  start_ns="$(date +%s%N)"
  xdotool key --clearmodifiers --delay 8 "$key"
  printf '%s,%s\n' "$(date -u +%Y-%m-%dT%H:%M:%SZ)" "$label" >> "$OUTPUT_DIR/input-events.csv"
  for attempt in $(seq 1 160); do
    xwd -silent -id "$WINDOW" -out "$raw"
    convert "$raw" "$image"
    metric="$(compare -metric AE "$reference" "$image" null: 2>&1 || true)"
    metric="${metric%% *}"
    if [[ "$metric" =~ ^[0-9]+$ ]] && (( metric > 0 )); then
      end_ns="$(date +%s%N)"
      printf '%s,%s,%s\n' "$label" "$(( (end_ns - start_ns) / 1000000 ))" "$metric" >> "$OUTPUT_DIR/visible-response-ms.csv"
      rm -f "$raw"
      MEASURED_SCREEN="$image"
      sample_rss
      return 0
    fi
    sleep 0.05
  done
  echo "No visible screen response within 8 seconds for $label." >&2
  return 1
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
measure_visible_change Down library_move_next "$OUTPUT_DIR/$PROFILE-library.png"
capture library_next
assert_changed library library_next
measure_visible_change Up library_move_previous "$OUTPUT_DIR/$PROFILE-library_next.png"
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
  if [[ "$format" == "EPUB" ]]; then
    capture benchmark_epub_open_before
    measure_visible_change Return reader_open_to_visible "$OUTPUT_DIR/$PROFILE-benchmark_epub_open_before.png"
  else
    press Return "open_$format"
  fi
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
    if [[ "$format" == "EPUB" ]]; then
      measure_visible_change Down reader_page_forward "$OUTPUT_DIR/$PROFILE-reader_${format}_page1.png"
    else
      press Down "reader_${format}_next_page"
    fi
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
    if [[ "$format" == "EPUB" ]]; then
      measure_visible_change Up reader_page_back "$OUTPUT_DIR/$PROFILE-reader_${format}_page2.png"
    else
      press Up "reader_${format}_previous_page"
    fi
  fi
  capture "reader_${format}_page_back"
  assert_changed "reader_${format}_page2" "reader_${format}_page_back"
  assert_reader_page_marker "$format" "reader_${format}_page_back" back
  assert_reader_page_restored "$format"
  if [[ "$format" == "EPUB" ]] && (( PAGE_REPEAT > 0 )); then
    MEASURED_SCREEN="$OUTPUT_DIR/$PROFILE-reader_${format}_page_back.png"
    for iteration in $(seq 1 "$PAGE_REPEAT"); do
      measure_visible_change Down "benchmark_reader_forward_$iteration" "$MEASURED_SCREEN"
      previous_screen="$MEASURED_SCREEN"
      measure_visible_change Up "benchmark_reader_back_$iteration" "$previous_screen"
    done
  fi
  if [[ "$format" == "EPUB" ]]; then
    measure_visible_change Escape reader_exit_to_visible "$MEASURED_SCREEN"
  else
    press Escape "reader_${format}_return_home"
  fi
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

if [[ "${NOOIR_SMOKE_SKIP_SYSTEM_SETTINGS:-0}" != "1" ]]; then
# Return from the Text Settings child activity before switching the parent
# Settings tab to System.
press Escape settings_return_from_text_settings
capture settings_returned_from_text_settings
assert_ocr_text settings_returned_from_text_settings SETTINGS
assert_ocr_text settings_returned_from_text_settings DISPLAY
press Down settings_tab_controls_for_plugin_hub
press Down settings_tab_system_for_plugin_hub
capture settings_system_tab_for_plugin_hub
assert_ocr_text settings_system_tab_for_plugin_hub SYSTEM
press Right settings_select_library_section_for_plugin_hub
press Right settings_select_system_section_for_plugin_hub
capture settings_system_section_selected_for_plugin_hub
assert_ocr_text settings_system_section_selected_for_plugin_hub SYSTEM
press Return settings_expand_system_section_for_plugin_hub
capture settings_system_section_expanded_for_plugin_hub
assert_ocr_text settings_system_section_expanded_for_plugin_hub PLUGINHUB
# Settings maps Up/Down to tabs and Right to rows.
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
sleep 0.6
capture settings_plugin_hub_read_only
assert_ocr_text settings_plugin_hub_read_only PLUGINHUB
assert_ocr_text settings_plugin_hub_read_only UNVERIFIED
# The stock build explains the install gate here. Match the prefix visible
# on the smaller screen, where the last word may be truncated.
assert_ocr_text settings_plugin_hub_read_only INSTALLANDUPDATEREQUIREATRUSTED

if [[ -n "${NOOIR_SIM_RESOURCE_FIXTURES:-}" && "$PROFILE" == simulator_x3 ]]; then
  open_resource_row() {
    local label="$1" stage="$2"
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

  press Escape resource_leave_plugin_hub
  open_resource_row 'Language' resource_language
  press Up resource_language_select_download
  capture resource_language_available
  assert_ocr_text resource_language_available LANGUAGE
  press Return resource_language_install
  wait_resource_commit language
  capture resource_language_installed
  "${PYTHON:-python}" -c 'import json,sys; s=json.load(open(sys.argv[1])); assert s["language"] == "FR" and s["languageCacheGeneration"] > 0' \
    "$SD_ROOT/books/.crosspoint/settings.json"
  press Escape resource_language_back

  press Up resource_previous_tab
  press Up resource_reader_tab
  capture resource_reader_settings
  assert_ocr_text resource_reader_settings SETTINGS
  open_resource_row 'Prepare Dictionary Indexes' resource_dictionary
  capture resource_dictionary_available
  press Return resource_dictionary_install
  wait_resource_commit dictionary
  capture resource_dictionary_installed
  test -n "$(find "$SD_ROOT/books" -path '*/english-basic/*.ifo' -print -quit)"
  press Escape resource_dictionary_dismiss_result
  press Escape resource_dictionary_back

  open_resource_row 'Manage Fonts' resource_font
  capture resource_font_available
  # Skip Download All and select the signed family and its size picker.
  press Down resource_font_skip_download_all
  press Return resource_font_select_family
  press Return resource_font_install
  wait_resource_commit bitmap-font
  capture resource_font_installed
  cmp "$NOOIR_SIM_RESOURCE_FIXTURES/packages/lexenddeca-8.cpfont" \
    "$(find "$SD_ROOT/books" -name 'LexendDeca_8.cpfont' -print -quit)"
  press Escape resource_font_dismiss_result
  press Escape resource_font_back

  open_resource_row 'Hyphenation Packs' resource_hyphenation
  capture resource_hyphenation_available
  press Down resource_hyphenation_select_french
  press Return resource_hyphenation_install
  wait_resource_commit hyphenation
  # The activity restarts to map the newly committed bank. Keep this category last.
  test -s "$SD_ROOT/asset-flash.bin"
fi

fi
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

#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-}"
OUTPUT_DIR="${2:-}"
case "$PROFILE" in
  simulator_x4pro_touch|simulator_picco_touch) ;;
  *) echo "usage: run_touch_simulator_smoke.sh simulator_x4pro_touch|simulator_picco_touch OUTPUT_DIR" >&2; exit 2 ;;
esac
if [[ -z "$OUTPUT_DIR" ]]; then
  echo "An isolated output directory is required." >&2
  exit 2
fi
for tool in convert identify compare tesseract; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Missing touch simulator smoke tool: $tool" >&2
    exit 2
  fi
done

PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
UI_SCALE="${NOOIR_SIM_UI_SCALE:-100}"
if [[ ! "$UI_SCALE" =~ ^(80|90|100|110|120)$ ]]; then
  echo "NOOIR_SIM_UI_SCALE must be one of 80, 90, 100, 110, or 120." >&2
  exit 2
fi
if [[ ! -x "$PROGRAM" ]]; then
  echo "Simulator binary not found: $PROGRAM" >&2
  exit 2
fi
mkdir -p "$OUTPUT_DIR"
if [[ -n "$(find "$OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)" ]]; then
  echo "Refusing to overwrite touch simulator output: $OUTPUT_DIR" >&2
  exit 2
fi

ASSERTIONS="$OUTPUT_DIR/assertions.txt"
printf 'profile=%s\ninput=simulator-scripted-capacitive-touch\n' "$PROFILE" > "$ASSERTIONS"

write_settings() {
  local state_dir="$1" dark_mode=0
  if [[ "$#" -gt 1 ]]; then dark_mode="$2"; fi
  mkdir -p "$state_dir"
  printf '{"fontFamily":0,"fontSize":1,"uiScalePercent":%s,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":4,"uiDarkMode":%s,"recentBookLayout":4,"finishedBookLayout":4,"spineDecorationStyle":3,"readerDarkMode":0,"readerStatusBarTop":0,"readerStatusBarBottom":1,"touchReaderControls":1,"readerSwipeDownFrontlight":1,"readerSwipeUpMenu":1}\n' \
    "$UI_SCALE" "$dark_mode" \
    > "$state_dir/settings.json"
}

run_simulator_script() {
  local sd_books="$1" input_script="$2" log_path="$3"
  CROSSPOINT_SIM_SD="$sd_books" CROSSPOINT_SIM_SCREEN_TEXT=1 CROSSPOINT_SIM_INPUT_SCRIPT="$input_script" \
    "$PROGRAM" >"$log_path" 2>&1
}

for dark_mode in 0 1; do
  theme=light
  if [[ "$dark_mode" == 1 ]]; then theme=dark; fi
  for count in 1 5 10 20; do
    suffix=""
    if [[ "$dark_mode" == 1 ]]; then suffix="-dark"; fi
    count_dir="$OUTPUT_DIR/bookish$suffix-$count"
    fixture_root="$count_dir/virtual-sd"
    mkdir -p "$count_dir" "$fixture_root"
    python "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$fixture_root" \
      >"$count_dir/fixture.log" 2>&1
    python "$ROOT/scripts/cloud/seed_bookish_simulator.py" "$fixture_root/books" --count "$count" \
      >>"$count_dir/fixture.log" 2>&1
    write_settings "$fixture_root/books/.crosspoint" "$dark_mode"
    fixture_count="$(python -c 'import json,sys; print(len(json.load(open(sys.argv[1], encoding="utf-8"))["books"]))' \
      "$fixture_root/books/.crosspoint/recent.json")"
    if [[ "$fixture_count" != "$count" ]]; then
      echo "Expected $count seeded Bookish identities, found $fixture_count." >&2
      exit 1
    fi
    shot="$count_dir/bookish-$theme-$count.bmp"
    input_script="0:WAIT:Entering activity: RecentBooks;100:SHOT:$shot;500:QUIT"
    run_simulator_script "$fixture_root/books" "$input_script" "$count_dir/simulator.log"
    test -s "$shot"
    convert "$shot" "$count_dir/bookish-$theme-$count.png"
    identify "$count_dir/bookish-$theme-$count.png" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
    tesseract "$count_dir/bookish-$theme-$count.png" "$count_dir/bookish-$theme-$count" --psm 6 2>/dev/null
    printf 'PASS Bookish %s shelf screenshot generated with %s seeded identities\n' "$theme" "$count" >> "$ASSERTIONS"
  done
done
# A separate long-press fixture keeps the context-menu release from changing
# the EPUB's completion state before the direct-tap Reader smoke tour.
LONGPRESS_DIR="$OUTPUT_DIR/library-long-press"
LONGPRESS_FIXTURE="$LONGPRESS_DIR/virtual-sd"
mkdir -p "$LONGPRESS_DIR" "$LONGPRESS_FIXTURE"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$LONGPRESS_FIXTURE" \
  >"$LONGPRESS_DIR/fixture.log" 2>&1
"${PYTHON:-python}" "$ROOT/scripts/cloud/seed_bookish_simulator.py" "$LONGPRESS_FIXTURE/books" --count 20 \
  >>"$LONGPRESS_DIR/fixture.log" 2>&1
write_settings "$LONGPRESS_FIXTURE/books/.crosspoint"
longpress_script="0:WAIT:Entering activity: RecentBooks;100:TAP:80,35;200:WAIT:Entering activity: FolioLibrary;100:SHOT:$LONGPRESS_DIR/library.bmp;350:TAP:210,325,800;1200:SHOT:$LONGPRESS_DIR/book-actions.bmp;1600:QUIT"
run_simulator_script "$LONGPRESS_FIXTURE/books" "$longpress_script" "$LONGPRESS_DIR/simulator.log"
for name in library book-actions; do
  convert "$LONGPRESS_DIR/$name.bmp" "$LONGPRESS_DIR/$name.png"
  identify "$LONGPRESS_DIR/$name.png" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
  tesseract "$LONGPRESS_DIR/$name.png" "$LONGPRESS_DIR/$name" --psm 6 2>/dev/null
done
if ! grep -Fqi 'BOOK ACTIONS' "$LONGPRESS_DIR/book-actions.txt" ||
   ! grep -Fqi 'OPEN' "$LONGPRESS_DIR/book-actions.txt"; then
  echo "Touch long-press did not show the Book Actions menu." >&2
  exit 1
fi
longpress_metric="$(compare -metric AE "$LONGPRESS_DIR/library.png" "$LONGPRESS_DIR/book-actions.png" null: 2>&1 || true)"
longpress_metric="${longpress_metric%% *}"
if [[ ! "$longpress_metric" =~ ^[0-9]+$ ]] || (( longpress_metric == 0 )); then
  echo "Touch long-press did not change the Library screen ($longpress_metric pixels)." >&2
  exit 1
fi
printf 'PASS touch long-press opened Book Actions (%s changed pixels)\n' "$longpress_metric" >> "$ASSERTIONS"

# Test the swipe-down shortcut separately so the touch Reader tour does not
# depend on a simulator-specific physical Back key to close this panel.
FRONTLIGHT_DIR="$OUTPUT_DIR/frontlight-shortcut"
FRONTLIGHT_FIXTURE="$FRONTLIGHT_DIR/virtual-sd"
mkdir -p "$FRONTLIGHT_DIR" "$FRONTLIGHT_FIXTURE"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$FRONTLIGHT_FIXTURE" \
  >"$FRONTLIGHT_DIR/fixture.log" 2>&1
write_settings "$FRONTLIGHT_FIXTURE/books/.crosspoint"
frontlight_script="0:WAIT:Entering activity: RecentBooks;100:TAP:80,35;200:WAIT:Entering activity: FolioLibrary;100:TAP:210,325;1800:WAIT:Entering activity: EpubReader;100:SHOT:$FRONTLIGHT_DIR/reader-page.bmp;350:SWIPE:240,300,240,500,250;3100:WAIT:Entering activity: FrontlightPanel;200:SHOT:$FRONTLIGHT_DIR/frontlight-panel.bmp;400:QUIT"
run_simulator_script "$FRONTLIGHT_FIXTURE/books" "$frontlight_script" "$FRONTLIGHT_DIR/simulator.log"
for name in reader-page frontlight-panel; do
  convert "$FRONTLIGHT_DIR/$name.bmp" "$FRONTLIGHT_DIR/$name.png"
  identify "$FRONTLIGHT_DIR/$name.png" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
  tesseract "$FRONTLIGHT_DIR/$name.png" "$FRONTLIGHT_DIR/$name" --psm 6 2>/dev/null
done
if ! grep -Fq 'Entering activity: FrontlightPanel' "$FRONTLIGHT_DIR/simulator.log" ||
   ! grep -Fqi 'Frontlight' "$FRONTLIGHT_DIR/frontlight-panel.txt"; then
  echo "Swipe-down did not show the shared frontlight panel." >&2
  exit 1
fi
frontlight_metric="$(compare -metric AE "$FRONTLIGHT_DIR/reader-page.png" "$FRONTLIGHT_DIR/frontlight-panel.png" null: 2>&1 || true)"
frontlight_metric="${frontlight_metric%% *}"
if [[ ! "$frontlight_metric" =~ ^[0-9]+$ ]] || (( frontlight_metric == 0 )); then
  echo "Swipe-down did not change the Reader screen ($frontlight_metric pixels)." >&2
  exit 1
fi
printf 'PASS touch swipe-down opened FrontlightPanel (%s changed pixels)\n' "$frontlight_metric" >> "$ASSERTIONS"

# A fresh 20-book fixture exercises paginated shelf swipes, direct-touch
# Reader entry, page taps, and the shared frontlight/menu gestures.
TOUR_DIR="$OUTPUT_DIR/touch-tour"
FIXTURE_ROOT="$TOUR_DIR/virtual-sd"
mkdir -p "$TOUR_DIR" "$FIXTURE_ROOT"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$FIXTURE_ROOT" \
  >"$TOUR_DIR/fixture.log" 2>&1
"${PYTHON:-python}" "$ROOT/scripts/cloud/seed_bookish_simulator.py" "$FIXTURE_ROOT/books" --count 20 \
  >>"$TOUR_DIR/fixture.log" 2>&1
write_settings "$FIXTURE_ROOT/books/.crosspoint"

# The first Library list row starts at logical y≈305 on both touch profiles;
# use a short tap so the tour checks direct entry into the synthetic EPUB.
DISPLAY_TAB_Y="$((475 - ((UI_SCALE - 80) * 45 + 20) / 40))"
input_script="0:WAIT:Entering activity: RecentBooks;100:SHOT:$TOUR_DIR/home-touch.bmp;300:SWIPE:240,650,240,240,250;700:SHOT:$TOUR_DIR/home-page2-touch.bmp;1000:TAP:80,35;1100:WAIT:Entering activity: FolioLibrary;100:SHOT:$TOUR_DIR/library-touch.bmp;350:TAP:210,325;1800:WAIT:Entering activity: EpubReader;1200:SHOT:$TOUR_DIR/reader-page1-touch.bmp;1450:TAP:390,420;2600:SHOT:$TOUR_DIR/reader-page2-touch.bmp;2900:SWIPE:240,520,240,300,250;3100:WAIT:Entering activity: EpubReaderMenu;100:SHOT:$TOUR_DIR/reader-main-menu-touch.bmp;250:DOWN;450:ENTER;600:WAIT:Exiting activity: EpubReaderMenu;200:SHOT:$TOUR_DIR/reader-menu-touch.bmp;450:SWIPE:240,670,240,340,250;700:SHOT:$TOUR_DIR/reader-menu-scroll-touch.bmp;900:TAP:240,$DISPLAY_TAB_Y;1050:TAP:80,600;1200:SHOT:$TOUR_DIR/reader-menu-display-touch.bmp;1400:TAP:430,620;1600:SHOT:$TOUR_DIR/reader-menu-dark-touch.bmp;2000:QUIT"
run_simulator_script "$FIXTURE_ROOT/books" "$input_script" "$TOUR_DIR/simulator.log"

for bmp in "$TOUR_DIR"/*.bmp; do
  [[ -e "$bmp" ]] || continue
  png="${bmp%.bmp}.png"
  convert "$bmp" "$png"
  identify "$png" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
  tesseract "$png" "${png%.png}" --psm 6 2>/dev/null
done

assert_changed() {
  local before="$1" after="$2" metric
  metric="$(compare -metric AE "$TOUR_DIR/$before.png" "$TOUR_DIR/$after.png" null: 2>&1 || true)"
  metric="${metric%% *}"
  if [[ ! "$metric" =~ ^[0-9]+$ ]] || (( metric == 0 )); then
    echo "Touch interaction did not change the simulator screen: $before -> $after ($metric pixels)." >&2
    exit 1
  fi
  printf 'PASS touch screen changed: %s -> %s (%s pixels)\n' "$before" "$after" "$metric" >> "$ASSERTIONS"
}

assert_changed home-touch home-page2-touch
assert_changed reader-page1-touch reader-page2-touch
assert_changed reader-main-menu-touch reader-menu-touch
assert_changed reader-menu-touch reader-menu-scroll-touch
assert_changed reader-menu-display-touch reader-menu-dark-touch

assert_reader_drawer_surface() {
  local image="$TOUR_DIR/$1.png" expected="$2" sample
  sample="$(convert "$image" -crop "1x1+3+740" -format '%[fx:mean]' info:)"
  if [[ "$expected" == "dark" ]]; then
    if ! awk -v sample="$sample" 'BEGIN { exit !(sample < 0.12) }'; then
      echo "Dark touch Reader sheet has a light patch at the blank margin ($sample)." >&2
      exit 1
    fi
  elif ! awk -v sample="$sample" 'BEGIN { exit !(sample > 0.88) }'; then
    echo "Light touch Reader sheet has an unexpected dark patch at the blank margin ($sample)." >&2
    exit 1
  fi
  printf 'PASS Reader sheet %s polarity sample=%s\n' "$expected" "$sample" >> "$ASSERTIONS"
}

assert_touch_screenshot_resolution() {
  local name="$1" image="$TOUR_DIR/$1.png" dimensions
  dimensions="$(identify -format '%wx%h' "$image")"
  if [[ "$dimensions" != '480x800' ]]; then
    echo "Unexpected touch Reader screenshot dimensions for $name: $dimensions." >&2
    exit 1
  fi
  printf 'PASS touch Reader screenshot geometry %s=%s\n' "$name" "$dimensions" >> "$ASSERTIONS"
}

assert_reader_drawer_surface reader-menu-display-touch light
assert_reader_drawer_surface reader-menu-dark-touch dark
assert_touch_screenshot_resolution reader-menu-touch
assert_touch_screenshot_resolution reader-menu-display-touch
assert_touch_screenshot_resolution reader-menu-dark-touch

# OCR the actual sheet in a contrast-normalized crop. In the normal screenshot
# path the display category's black selected row and dark-mode white lettering
# are reverse-video; OCR on the full e-ink frame alone often drops their text.
normalize_sheet_ocr() {
  local name="$1" image="$TOUR_DIR/$1.png" normalized="$TOUR_DIR/$1-ocr.png"
  convert "$image" -crop 480x400+0+400 -colorspace Gray -resize 200% -contrast-stretch 2%x2% "$normalized"
  tesseract "$normalized" "$TOUR_DIR/$name-ocr" --psm 6 2>/dev/null
  rm -f "$normalized"
}

normalize_sheet_ocr reader-menu-touch
normalize_sheet_ocr reader-menu-display-touch
normalize_sheet_ocr reader-menu-dark-touch
if ! grep -Fqi 'OPTIONS' "$TOUR_DIR/reader-menu-touch-ocr.txt" ||
   ! grep -Fqi 'OPTIONS' "$TOUR_DIR/reader-menu-display-touch-ocr.txt" ||
   ! grep -Fqi 'OPTIONS' "$TOUR_DIR/reader-menu-dark-touch-ocr.txt" ||
   ! grep -Fqi 'FONT SIZE' "$TOUR_DIR/reader-menu-touch-ocr.txt" ||
   ! grep -Fqi 'SCREEN MARGIN' "$TOUR_DIR/reader-menu-display-touch-ocr.txt" ||
   ! grep -Fqi 'SCREEN MARGIN' "$TOUR_DIR/reader-menu-dark-touch-ocr.txt"; then
  echo "Normalized touch sheet OCR could not read its title or representative category rows." >&2
  exit 1
fi
if ! grep -Fqi 'READER OPTIONS' "$TOUR_DIR/reader-main-menu-touch.txt" ||
   ! grep -Fqi 'TAP ROW TO SELECT' "$TOUR_DIR/reader-menu-display-touch-ocr.txt" ||
   ! grep -Fqi 'SWIPE TO SCROLL' "$TOUR_DIR/reader-menu-dark-touch-ocr.txt"; then
  echo "Touch menu or sheet navigation hints were not readable." >&2
  exit 1
fi
printf 'PASS normalized sheet OCR: title, Reader/Display rows, and touch hints\n' >> "$ASSERTIONS"

assert_full_width_rule() {
  local image="$TOUR_DIR/$1.png" expected="$2" region_top="$3" region_height="$4" rule_y
  rule_y="$(convert "$image" -colorspace Gray -crop "464x${region_height}+8+${region_top}" -depth 8 txt:- |
    awk -v expected="$expected" -v offset="$region_top" -v region_height="$region_height" -v required=408 '
      NR == 1 { next }
      {
        split($1, point, ",")
        y = point[2] + offset
        value = $NF
        sub(/^.*gray\(/, "", value)
        sub(/\).*$/, "", value)
        if ((expected == "light" && value + 0 < 40) || (expected == "dark" && value + 0 > 215)) count[y]++
      }
      END {
        for (y = offset; y < offset + region_height; ++y) {
          if (count[y] >= required) { print y; exit 0 }
        }
        exit 1
      }')" || {
    echo "Reader sheet $expected header/footer rule is missing from $image." >&2
    exit 1
  }
  printf 'PASS Reader sheet %s rule at y=%s\n' "$1" "$rule_y" >> "$ASSERTIONS"
}

assert_selected_row_band() {
  local image="$TOUR_DIR/$1.png" expected="$2" width height x best
  width="$(identify -format '%w' "$image")"
  height="$(identify -format '%h' "$image")"
  x="$((width / 2))"
  best="$(convert "$image" -colorspace Gray -crop "1x${height}+${x}+0" -depth 8 txt:- |
    awk -v expected="$expected" '
      NR == 1 { next }
      {
        split($1, point, ",")
        y = point[2] + 0
        value = $NF
        sub(/^.*gray\(/, "", value)
        sub(/\).*$/, "", value)
        selected = (expected == "light") ? value + 0 < 32 : value + 0 > 223
        if (selected && y > 400 && y < 740) { if (run == 0) start = y; run++ }
        else { if (run > best) best = run; run = 0 }
      }
      END { if (run > best) best = run; if (best < 32 || best > 65) exit 1; print best }')" || {
    echo "Reader sheet selected row does not occupy one bounded row in $image." >&2
    exit 1
  }
  printf 'PASS Reader sheet %s selected row height=%s px\n' "$expected" "$best" >> "$ASSERTIONS"
}

assert_full_width_rule reader-menu-display-touch light 500 100
assert_full_width_rule reader-menu-display-touch light 700 90
assert_selected_row_band reader-menu-display-touch light
assert_full_width_rule reader-menu-dark-touch dark 500 100
assert_full_width_rule reader-menu-dark-touch dark 700 90
assert_selected_row_band reader-menu-dark-touch dark
if ! grep -Fqi 'Reader Font' "$TOUR_DIR/reader-menu-touch.txt"; then
  echo "Touch UI screenshot set did not show the Reader Font row." >&2
  exit 1
fi
printf 'PASS X4 Pro/Picco touch navigation: shelf paging, Library tap, long-press, Reader page, frontlight swipe, Reader menu swipe\n' \
  >> "$ASSERTIONS"

cat > "$OUTPUT_DIR/report.txt" <<EOF
profile=$PROFILE
native_touch_simulation=yes
hardware_source=upstream BoardConfig touch-capability profile
ui_scale_percent=$UI_SCALE
screenshots_bookish_counts=1,5,10,20
screenshots_bookish_themes=light,dark
touch_tour=Home,Bookshelf,Library,long-press actions,Reader page,frontlight shortcut,Reader menu
physical_acceptance=not performed
assertions=$(grep -c '^PASS ' "$ASSERTIONS")
EOF
find "$OUTPUT_DIR" -type f -name '*.bmp' -delete
(
  cd "$OUTPUT_DIR"
  find . -type f -name '*.png' -print0 | sort -z | xargs -0 sha256sum > screenshots.sha256
  sha256sum --check screenshots.sha256 >/dev/null
)

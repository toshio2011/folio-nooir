#!/usr/bin/env bash
set -eo pipefail
ROOT="$(cd -- "$(dirname -- "$0")/../.." && pwd)"
PROFILE="$1"
OUTPUT_DIR="$2"
case "$PROFILE" in
  simulator_x4|simulator_x3) ;;
  *) echo "usage: run_bookish_gallery_smoke.sh simulator_x4|simulator_x3 OUTPUT_DIR" >&2; exit 2 ;;
esac
if [[ -z "$OUTPUT_DIR" ]]; then
  echo "An isolated output directory is required." >&2
  exit 2
fi
for tool in convert identify tesseract; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Missing Bookish gallery tool: $tool" >&2
    exit 2
  fi
done
PROGRAM="$NOOIR_SIMULATOR_PROGRAM"
if [[ -z "$PROGRAM" ]]; then PROGRAM="$ROOT/.pio/build/$PROFILE/program"; fi
if [[ ! -x "$PROGRAM" ]]; then
  echo "Simulator binary not found: $PROGRAM" >&2
  exit 2
fi
mkdir -p "$OUTPUT_DIR"
if [[ -n "$(find "$OUTPUT_DIR" -mindepth 1 -maxdepth 1 -print -quit)" ]]; then
  echo "Refusing to overwrite Bookish gallery output: $OUTPUT_DIR" >&2
  exit 2
fi

REPORT="$OUTPUT_DIR/bookish-gallery.txt"
printf 'profile=%s\nthemes=light,dark\ncounts=1,5,10,20\n' "$PROFILE" > "$REPORT"
for dark_mode in 0 1; do
  theme=light
  if [[ "$dark_mode" == 1 ]]; then theme=dark; fi
  for count in 1 5 10 20; do
    directory="$OUTPUT_DIR/$theme-$count"
    fixture_root="$directory/virtual-sd"
    mkdir -p "$directory" "$fixture_root"
    python "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$fixture_root" \
      >"$directory/fixture.log" 2>&1
    python "$ROOT/scripts/cloud/seed_bookish_simulator.py" "$fixture_root/books" --count "$count" \
      >>"$directory/fixture.log" 2>&1
    state_dir="$fixture_root/books/.crosspoint"
    mkdir -p "$state_dir"
    printf '{"fontFamily":0,"fontSize":1,"uiScalePercent":100,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":4,"uiDarkMode":%s,"recentBookLayout":4,"finishedBookLayout":4,"spineDecorationStyle":3,"readerDarkMode":0,"readerStatusBarTop":0,"readerStatusBarBottom":1}\n' \
      "$dark_mode" > "$state_dir/settings.json"
    fixture_count="$(python -c 'import json,sys; print(len(json.load(open(sys.argv[1], encoding="utf-8"))["books"]))' \
      "$state_dir/recent.json")"
    if [[ "$fixture_count" != "$count" ]]; then
      echo "Expected $count seeded Bookish identities, found $fixture_count." >&2
      exit 1
    fi
    shot="$directory/bookish-$theme-$count.bmp"
    input_script="0:WAIT:Entering activity: RecentBooks;100:SHOT:$shot;500:QUIT"
    CROSSPOINT_SIM_SD="$fixture_root/books" CROSSPOINT_SIM_SCREEN_TEXT=1 CROSSPOINT_SIM_INPUT_SCRIPT="$input_script" \
      "$PROGRAM" >"$directory/simulator.log" 2>&1
    test -s "$shot"
    convert "$shot" "$directory/bookish-$theme-$count.png"
    dimensions="$(identify -format '%wx%h' "$directory/bookish-$theme-$count.png")"
    if [[ ! "$dimensions" =~ ^[0-9]+x[0-9]+$ ]]; then
      echo "Unexpected screenshot dimensions for $PROFILE $theme $count: $dimensions." >&2
      exit 1
    fi
    tesseract "$directory/bookish-$theme-$count.png" "$directory/bookish-$theme-$count" --psm 6 2>/dev/null
    printf '%s,%s,%s\n' "$theme" "$count" "$dimensions" >> "$REPORT"
    printf 'PASS Bookish %s shelf screenshot on %s with %s seeded identities (%s)\n' \
      "$theme" "$PROFILE" "$count" "$dimensions" >> "$REPORT"
  done
done
find "$OUTPUT_DIR" -type f -name '*.bmp' -delete
screenshot_count="$(find "$OUTPUT_DIR" -type f -name '*.png' | wc -l | tr -d '[:space:]')"
if [[ "$screenshot_count" != 8 ]]; then
  echo "Expected eight Bookish screenshots, found $screenshot_count." >&2
  exit 1
fi
(
  cd "$OUTPUT_DIR"
  find . -type f -name '*.png' -print0 | sort -z | xargs -0 sha256sum > screenshots.sha256
  sha256sum --check screenshots.sha256 >/dev/null
)

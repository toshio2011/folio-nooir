#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-}"
OUTPUT_DIR="${2:-}"
case "$PROFILE" in simulator_x4|simulator_x3) ;; *) echo "usage: run_spine_visual_matrix.sh simulator_x4|simulator_x3 OUTPUT_DIR" >&2; exit 2;; esac
if [[ -z "$OUTPUT_DIR" || -e "$OUTPUT_DIR" ]]; then echo "Provide a new output directory." >&2; exit 2; fi
for tool in xdotool xwd convert identify; do command -v "$tool" >/dev/null; done

PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
TITLE="Simulator - XTEINK X4"
[[ "$PROFILE" != simulator_x3 ]] || TITLE="Simulator - XTEINK X3"
mkdir -p "$OUTPUT_DIR"
SD="$OUTPUT_DIR/virtual-sd"
mkdir -p "$SD/books/.crosspoint"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$SD" >"$OUTPUT_DIR/fixtures.log" 2>&1
cp "$SD/books/01 Nooir Cloud Smoke EPUB.epub" "$SD/books/visual-seed.epub"
for index in $(seq -w 1 20); do cp "$SD/books/visual-seed.epub" "$SD/books/Visual Book $index.epub"; done

write_settings() {
  local decoration="$1" finish="$2" dark="$3" theme="$4"
  printf '{"fontFamily":0,"fontSize":1,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":%s,"recentBookLayout":4,"finishedBookLayout":4,"spineDecorationStyle":%s,"spineFinish":%s,"spineAppearanceMode":0,"uiDarkMode":%s,"readerDarkMode":0}\n' \
    "$theme" "$decoration" "$finish" "$dark" > "$SD/books/.crosspoint/settings.json"
}

write_recent() {
  local count="$1"
  "${PYTHON:-python}" - "$SD/books/.crosspoint/recent.json" "$count" <<'PY'
import json, sys
path, count = sys.argv[1], int(sys.argv[2])
books = [{"path": f"/books/Visual Book {i:02}.epub", "title": f"Visual Book {i:02}", "author": "Nooir Visual Fixture"}
         for i in range(1, count + 1)]
with open(path, "w", encoding="utf-8") as f:
    json.dump({"books": books}, f, separators=(",", ":"))
PY
}

capture_case() {
  local label="$1" decoration="$2" finish="$3" dark="$4" theme="$5" count="$6"
  write_settings "$decoration" "$finish" "$dark" "$theme"
  write_recent "$count"
  local log="$OUTPUT_DIR/$label.log" pid window raw png
  CROSSPOINT_SIM_SD="$SD/books" "$PROGRAM" >"$log" 2>&1 & pid=$!
  window=""
  for _ in $(seq 1 100); do
    window="$(xdotool search --onlyvisible --pid "$pid" 2>/dev/null | head -n1 || true)"
    [[ -n "$window" ]] && break
    kill -0 "$pid" 2>/dev/null || { cat "$log" >&2; return 1; }
    sleep 0.1
  done
  if [[ -z "$window" ]]; then kill -TERM "$pid" 2>/dev/null || true; echo "Timed out starting $label" >&2; return 1; fi
  xdotool windowfocus --sync "$window"
  sleep 0.35
  raw="$OUTPUT_DIR/$label.xwd"; png="$OUTPUT_DIR/$label.png"
  xwd -silent -id "$window" -out "$raw"
  convert "$raw" "$png"; rm -f "$raw"
  identify "$png" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
  test -s "$png"
  kill -TERM "$pid" 2>/dev/null || true
  wait "$pid" 2>/dev/null || true
}

printf 'profile=%s\n' "$PROFILE" > "$OUTPUT_DIR/report.txt"
for dark in 0 1; do
  for decoration in 0 1 2 3; do
    for finish in 0 1 2; do
      capture_case "spine-d${decoration}-f${finish}-dark${dark}-theme4-books5" "$decoration" "$finish" "$dark" 4 5
    done
  done
done
for dark in 0 1; do
  for count in 1 10 20; do
    capture_case "shelf-count${count}-dark${dark}-bookish-shaded-theme4" 3 1 "$dark" 4 "$count"
  done
  for theme in 0 1 2 3 4 5; do
    capture_case "theme${theme}-dark${dark}-bookish-shaded-books5" 3 1 "$dark" "$theme" 5
  done
done
{
  screenshots="$(find "$OUTPUT_DIR" -maxdepth 1 -name '*.png' | wc -l)"
  test "$screenshots" -eq 42
  echo 'decoration_finish_matrix=4x3x2'
  echo 'book_counts=1,5,10,20'
  echo 'themes=Classic,Lyra,Lyra Extended,RoundedRaff,Folio Nooir,Folio Nooir Lite'
  echo 'dark_modes=Light,Dark'
  echo "screenshots=$screenshots"
} >> "$OUTPUT_DIR/report.txt"
(
  cd "$OUTPUT_DIR"
  sha256sum -- ./*.png > screenshots.sha256
  sha256sum --check screenshots.sha256 >/dev/null
)

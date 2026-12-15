#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
PROFILE="${1:-}"
OUTPUT_DIR="${2:-}"
case "$PROFILE" in
  simulator_x4|simulator_x3) ;;
  *) echo "usage: run_spine_visual_matrix.sh simulator_x4|simulator_x3 OUTPUT_DIR" >&2; exit 2 ;;
esac
if [[ -z "$OUTPUT_DIR" || -e "$OUTPUT_DIR" ]]; then
  echo "Provide a new output directory." >&2
  exit 2
fi
for tool in xdotool xwd convert identify tesseract; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Missing screenshot tool: $tool" >&2; exit 2; }
done

PROGRAM="${NOOIR_SIMULATOR_PROGRAM:-$ROOT/.pio/build/$PROFILE/program}"
TITLE="Simulator - XTEINK X4"
[[ "$PROFILE" != simulator_x3 ]] || TITLE="Simulator - XTEINK X3"
[[ -x "$PROGRAM" ]] || { echo "Simulator binary not found: $PROGRAM" >&2; exit 2; }

mkdir -p "$OUTPUT_DIR"
SD="$OUTPUT_DIR/virtual-sd"
mkdir -p "$SD/books/.crosspoint"
"${PYTHON:-python}" "$ROOT/scripts/cloud/create_simulator_fixtures.py" "$SD" \
  >"$OUTPUT_DIR/fixtures.log" 2>&1
cp "$SD/books/01 Nooir Cloud Smoke EPUB.epub" "$SD/books/visual-seed.epub"
for index in $(seq -w 1 20); do cp "$SD/books/visual-seed.epub" "$SD/books/Visual Book $index.epub"; done

# Original procedural grayscale cover illustrations for the cached-BMP path.
# Mix detailed generated artwork with explicit coverless books for fallback coverage.
for index in $(seq -w 1 20); do
  kind=$((10#$index % 4))
  cover="$SD/books/Visual Cover $index.bmp"
  case "$kind" in
    0)
      convert -size 120x180 xc:white -fill '#d4d4d4' -draw 'rectangle 0,0 119,24' \
        -fill '#969696' -draw 'circle 62,92 62,54' -fill '#555555' \
        -draw 'polygon 8,150 50,78 112,150' -fill '#b0b0b0' \
        -draw 'rectangle 8,158 112,171' -font DejaVu-Sans -fill '#222222' -pointsize 10 \
        -gravity center -annotate +0+3 'IN THE DARK' "BMP3:$cover" ;;
    1)
      convert -size 120x180 xc:'#eeeeee' -fill '#aaaaaa' -draw 'rectangle 0,0 119,18' \
        -fill '#777777' -draw 'rectangle 17,44 102,124' -fill '#d0d0d0' \
        -draw 'circle 60,84 60,56' -fill '#4f4f4f' -draw 'polygon 22,128 60,96 98,128' \
        -fill '#b8b8b8' -draw 'rectangle 8,151 112,168' -font DejaVu-Sans -fill '#111111' \
        -pointsize 10 -gravity center -annotate +0+0 'STARS\nOVER\nWATER' "BMP3:$cover" ;;
    2)
      convert -size 120x180 xc:'#dcdcdc' -fill '#888888' -draw 'rectangle 0,0 119,30' \
        -fill '#b8b8b8' -draw 'circle 44,83 44,53' -fill '#656565' \
        -draw 'circle 81,94 81,65' -fill '#ededed' -draw 'polygon 6,144 38,103 71,144' \
        -fill '#999999' -draw 'polygon 52,144 88,88 116,144' -font DejaVu-Sans -fill '#222222' \
        -pointsize 10 -gravity center -annotate +0+0 'THE\nLAST\nFOREST' "BMP3:$cover" ;;
    3)
      convert -size 120x180 xc:'#f2f2f2' -fill '#b0b0b0' -draw 'rectangle 12,12 108,168' \
        -fill '#626262' -draw 'polygon 20,123 61,49 100,123' -fill '#d8d8d8' \
        -draw 'circle 60,79 60,67' -fill '#8a8a8a' -draw 'rectangle 22,138 98,154' \
        -font DejaVu-Sans -fill '#111111' -pointsize 10 -gravity south -annotate +0+24 'THE QUIET SEA' \
        "BMP3:$cover" ;;
  esac
done

# Add deterministic original linework. Each ImageMagick 6 draw option contains
# one primitive because its MVG parser rejects adjacent "line" definitions.
for index in $(seq -w 1 20); do
  kind=$((10#$index % 4))
  cover="$SD/books/Visual Cover $index.bmp"
  detail="$SD/books/Visual Cover $index.detail.bmp"
  case "$kind" in
    0)
      convert "$cover" -stroke '#303030' -strokewidth 1 \
        -draw 'line 18,42 42,26' -draw 'line 36,34 42,26' -draw 'line 42,26 47,38' \
        -draw 'line 78,28 101,42' -draw 'line 95,41 101,42' -draw 'line 91,48 101,42' \
        -draw 'line 8,122 34,94' -draw 'line 34,94 53,113' -draw 'line 53,113 76,77' \
        -draw 'line 76,77 113,128' -draw 'line 13,140 39,112' -draw 'line 56,126 78,92' \
        -draw 'line 84,105 106,132' -draw 'line 7,18 112,18' -draw 'line 7,18 7,32' \
        -draw 'line 112,18 112,32' "BMP3:$detail" ;;
    1)
      convert "$cover" -stroke '#3a3a3a' -strokewidth 1 \
        -draw 'line 10,42 110,42' -draw 'line 13,48 107,48' -draw 'line 17,54 103,54' \
        -draw 'line 6,137 22,132' -draw 'line 22,132 38,138' -draw 'line 38,138 54,132' \
        -draw 'line 54,132 70,138' -draw 'line 70,138 86,132' -draw 'line 86,132 112,138' \
        -draw 'line 6,145 22,140' -draw 'line 22,140 38,146' -draw 'line 38,146 54,140' \
        -draw 'line 54,140 70,146' -draw 'line 70,146 86,140' -draw 'line 86,140 112,146' \
        -draw 'line 6,153 22,148' -draw 'line 22,148 38,154' -draw 'line 38,154 54,148' \
        -draw 'line 54,148 70,154' -draw 'line 70,154 86,148' -draw 'line 86,148 112,154' \
        -draw 'line 12,22 60,22' -draw 'line 60,22 108,22' "BMP3:$detail" ;;
    2)
      convert "$cover" -stroke '#282828' -strokewidth 1 \
        -draw 'line 58,28 58,142' -draw 'line 58,48 35,38' -draw 'line 58,63 84,49' \
        -draw 'line 58,76 30,69' -draw 'line 58,93 91,76' -draw 'line 58,108 24,92' \
        -draw 'line 58,122 98,106' -draw 'line 22,130 36,102' -draw 'line 36,102 48,130' \
        -draw 'line 70,132 86,95' -draw 'line 86,95 104,132' \
        -draw 'point 15,31' -draw 'point 29,25' -draw 'point 93,31' \
        -draw 'point 104,59' -draw 'point 15,72' -draw 'point 109,83' \
        -draw 'line 12,153 108,153' -draw 'line 18,158 102,158' "BMP3:$detail" ;;
    3)
      convert "$cover" -stroke '#292929' -strokewidth 1 \
        -draw 'line 7,101 24,96' -draw 'line 24,96 41,101' -draw 'line 41,101 58,96' \
        -draw 'line 58,96 75,101' -draw 'line 75,101 92,96' -draw 'line 92,96 113,101' \
        -draw 'line 7,111 24,106' -draw 'line 24,106 41,111' -draw 'line 41,111 58,106' \
        -draw 'line 58,106 75,111' -draw 'line 75,111 92,106' -draw 'line 92,106 113,111' \
        -draw 'line 7,121 24,116' -draw 'line 24,116 41,121' -draw 'line 41,121 58,116' \
        -draw 'line 58,116 75,121' -draw 'line 75,121 92,116' -draw 'line 92,116 113,121' \
        -draw 'line 5,137 22,132' -draw 'line 22,132 39,137' -draw 'line 39,137 56,132' \
        -draw 'line 56,132 73,137' -draw 'line 73,137 90,132' -draw 'line 90,132 115,137' \
        -draw 'line 13,28 30,23' -draw 'line 30,23 47,28' -draw 'line 73,29 90,24' \
        -draw 'line 90,24 107,29' -draw 'line 15,165 105,165' "BMP3:$detail" ;;
  esac
  mv "$detail" "$cover"
done

write_settings() {
  local decoration="$1" finish="$2" dark="$3" theme="$4" appearance="$5"
  printf '{"fontFamily":0,"fontSize":1,"sleepScreen":0,"sleepTimeoutMinutes":10,"orientation":0,"fadingFix":0,"sideButtonLayout":0,"longPressMenuFunction":5,"uiTheme":%s,"recentBookLayout":4,"finishedBookLayout":4,"liteRecentBookLayout":2,"liteFinishedBookLayout":2,"spineDecorationStyle":%s,"spineFinishStyle":%s,"spineAppearanceMode":%s,"uiDarkMode":%s,"readerDarkMode":0}\n' \
    "$theme" "$decoration" "$finish" "$appearance" "$dark" > "$SD/books/.crosspoint/settings.json"
  printf '{"whatsNewVersion":168}\n' > "$SD/books/.crosspoint/state.json"
}

write_recent() {
  local count="$1" tab="$2" covers="$3"
  "${PYTHON:-python}" - "$SD/books/.crosspoint/recent.json" "$count" "$tab" "$covers" <<'PY'
import json, sys
path, count, tab, covers = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4]
finished = tab == "finished"
books = []
for index in range(1, count + 1):
    book = {
        "path": f"/books/Visual Book {index:02}.epub",
        "title": f"Visual Book {index:02}",
        "author": "Nooir Visual Fixture",
        "progressPercent": 100 if finished else 42,
        "synopsis": "Visual synopsis for paired Light and Dark review.",
    }
    if covers == "all" or (covers == "mixed" and index % 3 != 0):
        # The simulator mounts the books directory as the SD root. Keep the
        # SD-absolute path without the production /books prefix.
        book["coverBmpPath"] = f"/Visual Cover {index:02}.bmp"
    books.append(book)
with open(path, "w", encoding="utf-8") as stream:
    json.dump({"books": books}, stream, separators=(",", ":"))
PY
}

capture_case() {
  local label="$1" decoration="$2" finish="$3" dark="$4" theme="$5" count="$6" tab="$7"
  local appearance="${8:-0}"
  local covers="${9:-mixed}"
  local expected_label="${10:-$tab}"
  local started_ns="$(date +%s%N)"
  local startup_ms=0 peak_rss_kb=0 current_rss
  write_settings "$decoration" "$finish" "$dark" "$theme" "$appearance"
  write_recent "$count" "$tab" "$covers"
  local log="$OUTPUT_DIR/$label.log" pid window png
  CROSSPOINT_SIM_SD="$SD/books" "$PROGRAM" >"$log" 2>&1 & pid=$!
  local assertion_status=0
  window=""
  for _ in $(seq 1 100); do
    window="$(xdotool search --onlyvisible --pid "$pid" 2>/dev/null | head -n1 || true)"
    [[ -n "$window" ]] && break
    kill -0 "$pid" 2>/dev/null || { cat "$log" >&2; return 1; }
    sleep 0.1
  done
  if [[ -z "$window" ]]; then
    kill -TERM "$pid" 2>/dev/null || true
    echo "Timed out starting $label" >&2
    return 1
  fi
  startup_ms="$(( ($(date +%s%N) - started_ns) / 1000000 ))"
  xdotool windowfocus --sync "$window"
  local render_ready=0
  for _ in $(seq 1 100); do
    if (( theme == 4 || theme == 5 )); then
      if grep -Fq "[SHELF] render_ready " "$log"; then
        render_ready=1
        break
      fi
    elif awk '
      /\[ACT\] Entering activity: Home/ { home=1 }
      home && /\[GFX\] Time = .*clearScreen to displayBuffer/ { ready=1; exit }
      END { exit !ready }
    ' "$log"; then
      render_ready=1
      break
    fi
    kill -0 "$pid" 2>/dev/null || { cat "$log" >&2; return 1; }
    sleep 0.05
  done
  if [[ "$render_ready" != "1" ]]; then
    kill -TERM "$pid" 2>/dev/null || true
    echo "Timed out waiting for the completed shelf render: $label" >&2
    return 1
  fi
  sleep 0.35
  if [[ "$tab" == "finished" ]]; then
    xdotool key --clearmodifiers --delay 8 Right
    sleep 0.35
  fi
  png="$OUTPUT_DIR/$label.png"
  xwd -silent -id "$window" -out "$OUTPUT_DIR/$label.xwd"
  convert "$OUTPUT_DIR/$label.xwd" "$png"
  rm -f "$OUTPUT_DIR/$label.xwd"
  identify "$png" >> "$OUTPUT_DIR/screenshot-dimensions.txt"
  local ocr_input="$png"
  if [[ "$dark" == "1" ]]; then
    ocr_input="$OUTPUT_DIR/$label-ocr.png"
    convert "$png" -colorspace Gray -negate "$ocr_input"
  fi
  tesseract "$ocr_input" "$OUTPUT_DIR/$label" --psm 6 2>/dev/null
  [[ "$ocr_input" == "$png" ]] || rm -f "$ocr_input"
  current_rss="$(ps -o rss= -p "$pid" 2>/dev/null | tr -d ' ' || true)"
  if [[ "$current_rss" =~ ^[0-9]+$ ]]; then peak_rss_kb="$current_rss"; fi
  printf '%s,%s,%s\n' "$label" "$startup_ms" "$peak_rss_kb" >> "$OUTPUT_DIR/performance.csv"
  grep -Fqi "$expected_label" "$OUTPUT_DIR/$label.txt" || {
    echo "$label lacks the expected navigation label: $expected_label" >&2
    assertion_status=1
  }
  read -r image_width image_height <<<"$(identify -format '%w %h' "$png")"
  detail_x=0
  detail_y="$((image_height * 8 / 100))"
  detail_width="$image_width"
  detail_height="$((image_height * 45 / 100))"
  if (( theme == 4 )); then
    detail_x="$((image_width / 3))"
    detail_width="$((image_width - detail_x))"
    detail_height="$((image_height * 32 / 100))"
  elif (( theme == 5 )); then
    # Lite places title and author at the top, then the synopsis below the shelf.
    detail_x=0
    detail_width="$image_width"
    detail_height="$((image_height * 70 / 100))"
  fi
  detail_crop="$OUTPUT_DIR/$label-featured.png"
  convert "$png" -crop "${detail_width}x${detail_height}+${detail_x}+${detail_y}" +repage -resize 200% "$detail_crop"
  local featured_ocr_input="$detail_crop"
  if [[ "$dark" == "1" ]]; then
    featured_ocr_input="$OUTPUT_DIR/$label-featured-ocr.png"
    convert "$detail_crop" -colorspace Gray -negate "$featured_ocr_input"
  fi
  tesseract "$featured_ocr_input" "$OUTPUT_DIR/$label-featured" --psm 6 2>/dev/null
  [[ "$featured_ocr_input" == "$detail_crop" ]] || rm -f "$featured_ocr_input"
  rm -f "$detail_crop"
  if (( theme >= 4 )); then
    # Folio Main/Lite expose featured title, author, and synopsis. Keep all
    # three checks on the same featured-region OCR used by the focused run.
    grep -Fqi "Visual Book" "$OUTPUT_DIR/$label-featured.txt" || {
      echo "$label lacks a readable featured book title" >&2
      assertion_status=1
    }
    grep -Fqi "Nooir Visual Fixture" "$OUTPUT_DIR/$label-featured.txt" || {
      echo "$label lacks the featured author" >&2
      assertion_status=1
    }
    grep -Fqi "Visual synopsis" "$OUTPUT_DIR/$label-featured.txt" || {
      echo "$label lacks the featured synopsis" >&2
      assertion_status=1
    }
  else
    # Legacy layouts show a recent-list/continue-reading title or cover title;
    # they do not implement Folio's featured synopsis/author block.
    case "$theme" in
      0|1) expected_feature_title="Visual Book 01" ;;
      2) expected_feature_title="Visual Book 03" ;;
      3) expected_feature_title="Visual Book 01" ;;
    esac
    grep -Fqi "$expected_feature_title" "$OUTPUT_DIR/$label.txt" || {
      echo "$label lacks the legacy visible title: $expected_feature_title" >&2
      assertion_status=1
    }
    if (( theme == 0 || theme == 1 )); then
      grep -Fqi "Nooir Visual Fixture" "$OUTPUT_DIR/$label.txt" || {
        echo "$label lacks the visible recent-list author" >&2
        assertion_status=1
      }
    fi
  fi
  kill -TERM "$pid" 2>/dev/null || true
  wait "$pid" 2>/dev/null || true
  return "$assertion_status"
}

matrix_status=0
record_case() {
  if ! capture_case "$@"; then
    matrix_status=1
    echo "failed_case=$1" >> "$OUTPUT_DIR/failures.txt"
  fi
}

printf 'profile=%s\nsource_commit=%s\n' "$PROFILE" "$(git -C "$ROOT" rev-parse HEAD)" \
  > "$OUTPUT_DIR/report.txt"
printf 'case,startup_ms,peak_process_rss_kb\n' > "$OUTPUT_DIR/performance.csv"
if [[ "${NOOIR_SPINE_FOCUSED_ONLY:-0}" == "1" ]]; then
  record_case "focused-bookish-white-reference-light" 3 0 0 4 8 recent 0 all
  record_case "focused-realistic-white-light" 4 0 0 4 8 recent 0 all
  record_case "focused-realistic-shaded-light" 4 1 0 4 8 recent 0 all
  record_case "focused-realistic-cover-art-light" 4 2 0 4 8 recent 0 all
  record_case "focused-realistic-mixed-light" 4 3 0 4 8 recent 0 mixed
  record_case "focused-realistic-white-dark" 4 0 1 4 8 recent 0 all
  record_case "focused-realistic-cover-art-dark" 4 2 1 4 8 recent 0 mixed
  record_case "focused-realistic-cover-proof-light" 4 2 0 4 8 recent 0 all
  record_case "focused-realistic-coverless-light" 4 2 0 4 8 recent 0 none
  record_case "focused-realistic-cover-proof-dark" 4 2 1 4 8 recent 0 all
  record_case "focused-realistic-coverless-dark" 4 2 1 4 8 recent 0 none
  for dark in 0 1; do
    with_covers="$OUTPUT_DIR/focused-realistic-cover-proof-$( [[ "$dark" == "1" ]] && echo dark || echo light ).png"
    coverless="$OUTPUT_DIR/focused-realistic-coverless-$( [[ "$dark" == "1" ]] && echo dark || echo light ).png"
    proof_crop_a="$OUTPUT_DIR/focused-realistic-cover-proof-crop.png"
    proof_crop_b="$OUTPUT_DIR/focused-realistic-coverless-crop.png"
    read -r image_width image_height <<<"$(identify -format '%w %h' "$with_covers")"
    shelf_top="$((image_height * 18 / 100))"
    shelf_height="$((image_height * 70 / 100))"
    convert "$with_covers" -crop "${image_width}x${shelf_height}+0+${shelf_top}" +repage "$proof_crop_a"
    convert "$coverless" -crop "${image_width}x${shelf_height}+0+${shelf_top}" +repage "$proof_crop_b"
    difference="$(compare -metric AE "$proof_crop_a" "$proof_crop_b" null: 2>&1 || true)"
    [[ "$difference" =~ ^[0-9]+$ ]] && (( difference > 1000 )) || {
      echo "Realistic Cover Art pixels did not change with cover artwork (Dark=$dark)." >&2
      matrix_status=1
      echo "failed_case=focused-realistic-cover-art-pixel-diff-dark${dark}" >> "$OUTPUT_DIR/failures.txt"
    }
    echo "realistic_cover_art_pixel_difference_dark${dark}=${difference}" >> "$OUTPUT_DIR/report.txt"
  done
  rm -f "$OUTPUT_DIR/focused-realistic-cover-proof-crop.png" "$OUTPUT_DIR/focused-realistic-coverless-crop.png"
  read -r cap_width cap_height <<<"$(identify -format '%w %h' "$OUTPUT_DIR/focused-realistic-white-dark.png")"
  cap_band_left="$((cap_width * 5 / 100))"
  cap_band_top="$((cap_height * 44 / 100))"
  cap_band_width="$((cap_width * 90 / 100))"
  cap_band_height="$((cap_height * 7 / 100))"
  page_cap_white_fraction="$(convert "$OUTPUT_DIR/focused-realistic-white-dark.png" \
    -crop "${cap_band_width}x${cap_band_height}+${cap_band_left}+${cap_band_top}" \
    -colorspace Gray -threshold 50% -format "%[fx:mean]" info:)"
  printf 'realistic_page_cap_band_white_fraction=%s\n' "$page_cap_white_fraction" >> "$OUTPUT_DIR/report.txt"
  if ! awk -v value="$page_cap_white_fraction" 'BEGIN { exit !(value >= 0.20) }'; then
    echo "Realistic Dark Mode page cap is not visibly filled in the rendered spine pixels." >&2
    matrix_status=1
  fi
  focused_pngs=()
  for png in "$OUTPUT_DIR"/focused-*.png; do
    [[ "$png" == *-ocr.png ]] || focused_pngs+=("$png")
  done
  screenshots="${#focused_pngs[@]}"
  test "$screenshots" -eq 11
  montage "${focused_pngs[@]}" -set label '%t' -font DejaVu-Sans -pointsize 12 \
    -tile 5x2 -geometry 240x400+6+6 "$OUTPUT_DIR/focused-reference-comparison.png"
  echo "focused_reference_comparison=Bookish,Realistic(White,Shaded,Cover Art,Mixed),Dark Mode" \
    >> "$OUTPUT_DIR/report.txt"
  echo "screenshots=$screenshots" >> "$OUTPUT_DIR/report.txt"
  echo "contact_sheet=focused-reference-comparison.png" >> "$OUTPUT_DIR/report.txt"
  (
    cd "$OUTPUT_DIR"
    sha256sum -- ./*.png > screenshots.sha256
    sha256sum --check screenshots.sha256 >/dev/null
  )
  if (( matrix_status != 0 )); then
    echo "focused_visual_assertions=failed" >> "$OUTPUT_DIR/report.txt"
    exit "$matrix_status"
  fi
  echo "focused_visual_assertions=passed" >> "$OUTPUT_DIR/report.txt"
  exit 0
fi
for dark in 0 1; do
  for decoration in 0 1 2 3 4; do
    for finish in 0 1 2 3; do
      record_case "spine-d${decoration}-f${finish}-dark${dark}-theme4-books5-recent" \
        "$decoration" "$finish" "$dark" 4 5 recent
    done
  done
done
for dark in 0 1; do
  for count in 1 10 20; do
    record_case "shelf-count${count}-dark${dark}-bookish-shaded-theme4-recent" 3 1 "$dark" 4 "$count" recent
  done
  for theme in 0 1 2 3 4 5; do
    case "$theme" in
      1|2) expected_label="Recent Books" ;;
      0|3) expected_label="Continue Reading" ;;
      *) expected_label="Recent" ;;
    esac
    record_case "theme${theme}-dark${dark}-bookish-shaded-books5-recent" \
      3 1 "$dark" "$theme" 5 recent 0 mixed "$expected_label"
  done
  for count in 1 5 20; do
    record_case "shelf-count${count}-dark${dark}-bookish-illustrated-theme4-finished" 3 2 "$dark" 4 "$count" finished
  done
  for appearance in 1 2; do
    record_case "appearance${appearance}-dark${dark}-bookish-illustrated-theme4-books5-recent" \
      3 2 "$dark" 4 5 recent "$appearance"
  done
done
for dark in 0 1; do
  record_case "cover-proof-dark${dark}-illustrated-theme4-all-covers" 3 2 "$dark" 4 5 recent 0 all
  record_case "cover-proof-dark${dark}-illustrated-theme4-coverless" 3 2 "$dark" 4 5 recent 0 none
  with_covers="$OUTPUT_DIR/cover-proof-dark${dark}-illustrated-theme4-all-covers.png"
  coverless="$OUTPUT_DIR/cover-proof-dark${dark}-illustrated-theme4-coverless.png"
  proof_crop_a="$OUTPUT_DIR/cover-proof-dark${dark}-with-covers-crop.png"
  proof_crop_b="$OUTPUT_DIR/cover-proof-dark${dark}-coverless-crop.png"
  read -r image_width image_height <<<"$(identify -format '%w %h' "$with_covers")"
  shelf_top="$((image_height * 18 / 100))"
  shelf_height="$((image_height * 70 / 100))"
  convert "$with_covers" -crop "${image_width}x${shelf_height}+0+${shelf_top}" +repage "$proof_crop_a"
  convert "$coverless" -crop "${image_width}x${shelf_height}+0+${shelf_top}" +repage "$proof_crop_b"
  difference="$(compare -metric AE "$proof_crop_a" "$proof_crop_b" null: 2>&1 || true)"
  [[ "$difference" =~ ^[0-9]+$ ]] && (( difference > 1000 )) || {
    echo "Cover Art spine pixels did not change when cover artwork was available (Dark=$dark)." >&2
    matrix_status=1
    echo "failed_case=cover_art_pixel_difference_dark${dark}" >> "$OUTPUT_DIR/failures.txt"
  }
  echo "cover_art_pixel_difference_dark${dark}=${difference}" >> "$OUTPUT_DIR/report.txt"
  rm -f "$proof_crop_a" "$proof_crop_b"
done
{
  screenshots="$(find "$OUTPUT_DIR" -maxdepth 1 -name '*.png' | wc -l)"
  test "$screenshots" -eq 72
  echo 'decoration_finish_matrix=5x4x2'
  echo 'book_counts=1,5,10,20'
  echo 'themes=Classic,Lyra,Lyra Extended,RoundedRaff,Folio Nooir,Folio Nooir Lite'
  echo 'tabs=Recent,Finished'
  echo 'dark_modes=Light,Dark'
  echo 'appearances=All Spines,Spines and Covers,Covers Only'
  echo 'cover_art=deterministic_grayscale_bmp_with_coverless_fallback_and_pixel_diff_assertion'
  echo "sdk_commit=$(git -C "$ROOT/freeink-sdk" rev-parse HEAD)"
  echo "simulator_commit=$(git -C "$ROOT/.pio/libdeps/$PROFILE/simulator" rev-parse HEAD)"
  echo "screenshots=$screenshots"
} >> "$OUTPUT_DIR/report.txt"
(
  cd "$OUTPUT_DIR"
  sha256sum -- ./*.png > screenshots.sha256
  sha256sum --check screenshots.sha256 >/dev/null
)
if (( matrix_status != 0 )); then
  echo "visual_assertions=failed; all independent captures continued" >> "$OUTPUT_DIR/report.txt"
  exit "$matrix_status"
fi

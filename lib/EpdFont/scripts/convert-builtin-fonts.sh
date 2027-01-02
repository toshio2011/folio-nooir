#!/bin/bash

set -e

cd "$(dirname "$0")"

# S3's current bitmap path still uses Noto Serif until its native-font change
# is integrated. Generate those checked-in source headers for that profile.
# C3's offline Reader fallback instead uses the reviewed Lexend Deca source.
# The candidate is OFL-1.1 licensed; its original styles are upright Regular
# and Bold only. Noto Serif is the secondary glyph source so the merged
# fallback retains existing multilingual coverage. Keep four established
# Reader sizes; full available sizes/styles remain in external CPFONT packs.
LEXEND_FONT_STYLES=("regular" "bold")
LEXEND_FONT_SIZES=(12 14 16 18)
LEXEND_FONT_SOURCE="../../../resources/fonts/native/LexendDeca"
NOTOSERIF_FONT_SOURCE="../builtinFonts/source/NotoSerif"

for size in ${LEXEND_FONT_SIZES[@]}; do
  for style in ${LEXEND_FONT_STYLES[@]}; do
    font_name="lexenddeca_${size}_${style}"
    font_path="${LEXEND_FONT_SOURCE}/lexenddeca_${style}.ttf"
    fallback_path="${NOTOSERIF_FONT_SOURCE}/NotoSerif-${style^}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    {
      echo "// Lexend Deca and Noto Serif glyph fallback: OFL-1.1; see resources/fonts/native/LexendDeca/OFL.txt and lib/EpdFont/builtinFonts/source/NotoSerif/OFL.txt."
      python fontconvert.py "$font_name" "$size" "$font_path" "$fallback_path" --2bit --compress --pnum
    } > "$output_path"
    echo "Generated $output_path"
  done
done

READER_FONT_STYLES=("Regular" "Italic" "Bold" "BoldItalic")
NOTOSERIF_FONT_SIZES=(12 14 16 18)
for size in ${NOTOSERIF_FONT_SIZES[@]}; do
  for style in ${READER_FONT_STYLES[@]}; do
    font_name="notoserif_${size}_$(echo "$style" | tr '[:upper:]' '[:lower:]')"
    font_path="../builtinFonts/source/NotoSerif/NotoSerif-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py "$font_name" "$size" "$font_path" --2bit --compress --pnum > "$output_path"
    echo "Generated $output_path"
  done
done

# Arabic reader fallback.  This is a glyph-level companion to the normal
# Noto Serif reader font, not a second whole-text reader font. Keep the
# Arabic face first for coverage and the matching Noto Serif face last so the
# generated line metrics remain compatible with the primary reader fonts.
ARABIC_READER_FONT_STYLES=("Regular" "Bold")
ARABIC_FONT_SIZES=(12 14 16 18)
ARABIC_READER_INTERVALS=(
  --additional-intervals 0x0600,0x06FF  # Arabic
  --additional-intervals 0x0750,0x077F  # Arabic Supplement
  --additional-intervals 0x0870,0x08FF  # Arabic Extended
  --additional-intervals 0x10EC0,0x10EFF  # Arabic Extended-C
  --additional-intervals 0x1EE00,0x1EEFF  # Arabic Mathematical Alphabetic Symbols
  --additional-intervals 0xFB50,0xFDFF  # Arabic Presentation Forms-A
  --additional-intervals 0xFE70,0xFEFF  # Arabic Presentation Forms-B
  --additional-intervals 0xFFFD,0xFFFD  # replacement glyph
)

for size in ${ARABIC_FONT_SIZES[@]}; do
  for style in ${ARABIC_READER_FONT_STYLES[@]}; do
    font_name="arabic_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    arabic_path="../builtinFonts/source/NotoSansArabic/NotoSansArabic-${style}.ttf"
    metrics_path="../builtinFonts/source/NotoSerif/NotoSerif-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py $font_name $size $arabic_path $metrics_path --only-additional-intervals \
      --2bit --compress --pnum --group-max-uncompressed-bytes 32768 "${ARABIC_READER_INTERVALS[@]}" > $output_path
    echo "Generated $output_path"
  done
done

UI_FONT_SIZES=(10 12)
UI_FONT_STYLES=("Regular" "Bold")

# Arabic glyphs for UI text (menus, file browser titles). The built-in fonts
# must cover the *output* of MiniBidi's do_shape() — contextual presentation
# forms — not base letters, or shaped UI text silently drops glyphs.
# Curated for firmware-size budget: core Arabic (Presentation Forms-B,
# incl. the Lam-Alef ligature forms) plus the Farsi/Urdu extra letters'
# Presentation Forms-A blocks, the few characters shaping leaves at their
# base codepoint, Arabic punctuation, and both digit sets. No harakat and
# no Sindhi/Pashto/Kurdish forms — book text gets those from SD-card fonts.
ARABIC_INTERVALS=(
  --additional-intervals 0x060C,0x060C  # Arabic comma
  --additional-intervals 0x061B,0x061B  # Arabic semicolon
  --additional-intervals 0x061F,0x061F  # Arabic question mark
  --additional-intervals 0x0621,0x0621  # hamza (non-joining, never shaped)
  --additional-intervals 0x0640,0x0640  # tatweel
  --additional-intervals 0x0660,0x0669  # Arabic-Indic digits
  --additional-intervals 0x06BA,0x06BA  # noon ghunna base (initial/medial keep base cp)
  --additional-intervals 0x06D4,0x06D4  # Urdu full stop
  --additional-intervals 0x06F0,0x06F9  # extended Arabic-Indic digits (Farsi/Urdu)
  --additional-intervals 0xFB56,0xFB59  # peh (Farsi)
  --additional-intervals 0xFB66,0xFB69  # tteh (Urdu)
  --additional-intervals 0xFB7A,0xFB7D  # tcheh (Farsi)
  --additional-intervals 0xFB88,0xFB95  # ddal, jeh, rreh (Urdu), keheh, gaf (Farsi/Urdu)
  --additional-intervals 0xFB9E,0xFB9F  # noon ghunna isolated/final (Urdu)
  --additional-intervals 0xFBA6,0xFBB1  # heh goal, heh doachashmee, yeh barree(+hamza) (Urdu)
  --additional-intervals 0xFBFC,0xFBFF  # farsi yeh (Farsi/Urdu)
  --additional-intervals 0xFE80,0xFEFC  # Presentation Forms-B: core Arabic + Lam-Alef
)

for size in ${UI_FONT_SIZES[@]}; do
  for style in ${UI_FONT_STYLES[@]}; do
    font_name="ubuntu_${size}_$(echo $style | tr '[:upper:]' '[:lower:]')"
    font_path="../builtinFonts/source/Ubuntu/Ubuntu-${style}.ttf"
    hebrew_path="../builtinFonts/source/NotoSansHebrew/NotoSansHebrew-${style}.ttf"
    arabic_path="../builtinFonts/source/NotoSansArabic/NotoSansArabic-${style}.ttf"
    # Ubuntu lacks the Latin Extended Additional block (U+1EA0-U+1EF9) used for
    # Vietnamese tone marks. Append a Vietnamese-only Ubuntu cut so those glyphs
    # are filled from it while every glyph Ubuntu already has stays unchanged
    # (fontstack is ordered by descending priority).
    viet_path="../builtinFonts/source/Ubuntu/Ubuntu-Vietnamese-${style}.ttf"
    output_path="../builtinFonts/${font_name}.h"
    python fontconvert.py $font_name $size $font_path $hebrew_path $arabic_path $viet_path \
      --additional-intervals 0x05D0,0x05EA "${ARABIC_INTERVALS[@]}" > $output_path
    echo "Generated $output_path"
  done
done

python fontconvert.py notosans_8_regular 8 \
  ../builtinFonts/source/NotoSans/NotoSans-Regular.ttf \
  ../builtinFonts/source/NotoSansHebrew/NotoSansHebrew-Regular.ttf \
  ../builtinFonts/source/NotoSansArabic/NotoSansArabic-Regular.ttf \
  --additional-intervals 0x05D0,0x05EA "${ARABIC_INTERVALS[@]}" > ../builtinFonts/notosans_8_regular.h

echo ""
echo "Running compression verification..."
python verify_compression.py ../builtinFonts/

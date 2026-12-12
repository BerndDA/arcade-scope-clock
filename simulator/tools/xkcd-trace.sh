#!/usr/bin/env bash
# xkcd-trace.sh — fetch an xkcd comic and trace it to single-stroke SVG for a scope clock.
#
# Usage:
#   xkcd-trace.sh <comic-number> [crop] [blank...]
#     crop   ImageMagick geometry on the 2x image, e.g. 573x522+0+250   (optional, "" = whole)
#     blank  rectangles to paint white (relative to the crop), e.g. "200,20 560,235"
#
# Example (the text-free Light-Day scene):
#   xkcd-trace.sh 3325 573x522+0+250 "200,20 560,235"
#
# Needs: curl, python3, ImageMagick (magick), autotrace   (brew install imagemagick autotrace)
set -euo pipefail

NUM=${1:?comic number}
CROP=${2:-}
shift $(( $# >= 2 ? 2 : $# ))

SCALE=${SCALE:-200%}          # upscale before tracing: smoother centerlines
THRESH=${THRESH:-55%}         # black/white cut-off
DESPECKLE=${DESPECKLE:-6}     # drop specks/strokes smaller than this (1..20)

OUT="xkcd-$NUM"; mkdir -p "$OUT/dl"

# 1. Get image URL from the JSON API; prefer the 2x version if it exists
IMG=$(curl -fsS "https://xkcd.com/$NUM/info.0.json" | python3 -c 'import json,sys; print(json.load(sys.stdin)["img"])')
IMG2=${IMG%.png}_2x.png
if curl -fsS -o "$OUT/dl/comic.png" "$IMG2"; then echo "using $IMG2"; else curl -fsS -o "$OUT/dl/comic.png" "$IMG"; echo "using $IMG"; fi

# 2. Pre-process: crop, white out text boxes, upscale, threshold to pure 1-bit
ARGS=()
[ -n "$CROP" ] && ARGS+=(-crop "$CROP" +repage)
for r in "$@"; do ARGS+=(-fill white -draw "rectangle $r"); done
magick "$OUT/dl/comic.png" ${ARGS[@]+"${ARGS[@]}"} -filter Lanczos -resize "$SCALE" -threshold "$THRESH" "$OUT/trace.pbm"

# 3. Centerline trace -> SVG with one path per stroke
autotrace --centerline --despeckle-level "$DESPECKLE" \
  --output-format svg --output-file "$OUT/trace.svg" "$OUT/trace.pbm"

# 4. Preview: green on black like a scope
sed -e 's/<svg /<svg style="background:#000" /' \
    -e 's/style="[^"]*"/style="stroke:#33ff66; stroke-width:2; fill:none;"/g' \
    "$OUT/trace.svg" > "$OUT/preview.svg"
magick -background black "$OUT/preview.svg" "$OUT/preview.png"

echo "strokes: $(grep -o 'M' "$OUT/trace.svg" | wc -l | tr -d ' ')"
echo "-> $OUT/trace.svg  $OUT/preview.png"

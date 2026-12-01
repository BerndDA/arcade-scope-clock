#!/bin/sh
# Render pictures of a board:
#   <board>.png          the schematic
#   <board>-top.png      3D render of the board, top side
#   <board>-bottom.png   3D render of the board, bottom side
#
#   hardware/tools/render_png.sh hardware/<board> [dpi]   (schematic dpi, default 200)
#
# ZOOM=<n> sets the 3D render zoom (default 1.0: whole board).
# Needs KiCad (kicad-cli) and poppler (pdftoppm: brew install poppler).
set -e
cd "${1:?usage: render_png.sh <board folder> [dpi]}"
N=$(basename "$(pwd)")
DPI=${2:-200}
CLI=${KICAD_CLI:-/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli}
command -v pdftoppm >/dev/null || { echo "pdftoppm missing: brew install poppler" >&2; exit 1; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
"$CLI" sch export pdf -o "$TMP/sch.pdf" $N.kicad_sch >/dev/null 2>&1
pdftoppm -r "$DPI" -png -singlefile "$TMP/sch.pdf" $N
echo "$N.png ($DPI dpi)"

if [ -f $N.kicad_pcb ]; then
  for side in top bottom; do
    "$CLI" pcb render --side $side --width 2400 --height 1000 --zoom ${ZOOM:-1.0} --quality high \
      -o "$N-$side.png" $N.kicad_pcb >/dev/null 2>&1
    echo "$N-$side.png"
  done
fi

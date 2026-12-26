#!/bin/sh
# Case files for ordering and printing, into case/<tube>/export/ (see ../ORDERING.md):
#   laser-black-5mm.svg               acrylic base and saddles, black 5 mm: blue = cut, black = engrave (one file)
#   laser-black-5mm-cut.dxf/.svg      ... the same as separate cut and engrave files
#   laser-black-5mm-engrave.dxf/.svg
#   laser-clear-3mm.dxf / .svg        top plate + HV cap panels, 3 mm clear acrylic (SVG: blue = cut)
#   base-printed.stl                  the printed base instead (BASE_TYPE=printed), DG7-32 only: the
#                                     others, 355 mm deep and more, fit no common printer bed
#   assembly.png (acrylic base), assembly-printed.png, laser-*.png   previews
# One folder per tube (TUBE in the .scad): dg7-32, dg7-74a, d13-621gh, d14-362. TUBE=... writes only that one.
# And into case/, the same for all: logo-engrave.svg (the front logo alone, as engraved: black),
# logo-engrave-chess.svg (with the chessboard, LOGO_CHESS=true, not used).
# First regenerates case_layout.scad from the KiCad boards (needs KiCad), then runs OpenSCAD.
set -e
cd "$(dirname "$0")/../.."
KPY=${KPY:-/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
"$KPY" hardware/tools/connectors_json.py "$WORK/conn.json" hardware/controller hardware/circle-generator hardware/power hardware/tube-board hardware/tube-board-74a hardware/tube-board-d13-621gh hardware/tube-board-d14-362 hardware/sid 2>/dev/null
python3 case/tools/case_layout.py "$WORK/conn.json" > case/case_layout.scad

cd case
SCAD=arcade_scope_clock_case.scad
# export <TUBE> <dir>
export_tube() {
  T=$1 OUT=$2
  mkdir -p "$OUT"
  run() { openscad --backend=manifold -D "TUBE=\"$T\"" "$@" 2>&1 | grep -i -E "^(error|warning)" || true; }
  [ "$T" = DG7-32 ] && run -o $OUT/base-printed.stl -D 'part="base"' -D 'BASE_TYPE="printed"' $SCAD
  for p in cut engrave; do
    part=laser_black; [ $p = engrave ] && part=laser_black_engrave
    for ext in dxf svg; do run -o $OUT/laser-black-5mm-$p.$ext -D "part=\"$part\"" $SCAD; done
  done
  python3 tools/laser_svg.py $OUT/laser-black-5mm.svg --cut $OUT/laser-black-5mm-cut.svg --engrave $OUT/laser-black-5mm-engrave.svg
  python3 tools/laser_svg.py $OUT/laser-black-5mm-cut.svg --cut $OUT/laser-black-5mm-cut.svg
  python3 tools/laser_svg.py $OUT/laser-black-5mm-engrave.svg --engrave $OUT/laser-black-5mm-engrave.svg --frame $OUT/laser-black-5mm-cut.svg
  for t in 3mm; do
    for ext in dxf svg; do run -o $OUT/laser-clear-$t.$ext -D "part=\"laser_$t\"" $SCAD; done
    python3 tools/laser_svg.py $OUT/laser-clear-$t.svg --cut $OUT/laser-clear-$t.svg
  done
  PNG="--imgsize=1400,1000 --viewall --autocenter --projection=o --colorscheme=Tomorrow"
  for p in laser_black:laser-black-5mm laser_3mm:laser-clear-3mm; do
    run -o $OUT/${p#*:}.png $PNG --camera=0,0,0,0,0,0,500 -D "part=\"${p%%:*}\"" $SCAD
  done
  VIEW="--imgsize=1600,1100 --camera=60,20,60,62,0,35,900 --viewall --autocenter --colorscheme=Tomorrow"
  run -o $OUT/assembly.png $VIEW $SCAD
  [ "$T" = DG7-32 ] && run -o $OUT/assembly-printed.png $VIEW -D 'BASE_TYPE="printed"' $SCAD
  true
}
for t in ${TUBE:-DG7-32 DG7-74A D13-621GH D14-362}; do
  export_tube $t "$(echo $t | tr A-Z a-z)/export"
done
# the logo is the same for all tubes
run() { openscad --backend=manifold "$@" 2>&1 | grep -i -E "^(error|warning)" || true; }
run -o logo-engrave.svg -D 'part="logo"' $SCAD                                    # the front logo alone
python3 tools/laser_svg.py logo-engrave.svg --engrave logo-engrave.svg
run -o logo-engrave-chess.svg -D 'part="logo"' -D 'LOGO_CHESS=true' $SCAD              # ... with the chessboard
python3 tools/laser_svg.py logo-engrave-chess.svg --engrave logo-engrave-chess.svg
ls */export

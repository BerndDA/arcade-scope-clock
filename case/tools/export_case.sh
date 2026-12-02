#!/bin/sh
# Case files for ordering and printing, into case/export/:
#   base.stl                    3D print
#   laser-3mm.dxf / .svg        top plate + HV cap panels, 3 mm clear acrylic
#   laser-6mm.dxf / .svg        the two tube saddles, 6 mm clear acrylic
#   assembly.png, base.png, laser-3mm.png, laser-6mm.png   previews
# First regenerates case_layout.scad from the KiCad boards (needs KiCad), then runs OpenSCAD.
set -e
cd "$(dirname "$0")/../.."
KPY=${KPY:-/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
"$KPY" hardware/tools/connectors_json.py "$WORK/conn.json" hardware/controller hardware/circle-generator hardware/power 2>/dev/null
python3 case/tools/case_layout.py "$WORK/conn.json" > case/case_layout.scad

cd case
mkdir -p export
SCAD=arcade_scope_clock_case.scad
run() { openscad --backend=manifold "$@" 2>&1 | grep -i -E "^(error|warning)" || true; }
run -o export/base.stl -D 'part="base"' $SCAD
for t in 3mm 6mm; do
  for ext in dxf svg; do run -o export/laser-$t.$ext -D "part=\"laser_$t\"" $SCAD; done
  run -o export/laser-$t.png --imgsize=1400,1000 --viewall --autocenter --projection=o --colorscheme=Tomorrow -D "part=\"laser_$t\"" $SCAD
done
run -o export/assembly.png --imgsize=1600,1100 --camera=60,20,60,62,0,35,900 --viewall --autocenter --colorscheme=Tomorrow -D 'part="assembly"' $SCAD
run -o export/base.png --imgsize=1400,1000 --camera=0,115,0,55,0,25,700 --colorscheme=Tomorrow -D 'part="base"' $SCAD
ls export

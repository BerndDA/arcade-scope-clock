#!/bin/sh
# Concept B (tube on top, boards in a base) as Cycles renders, two views per variant:
#   case/tools/concept_b.sh    -> case/concepts/concept-b[-inside].png       (wide base, tube across it)
#                                 case/concepts/concept-b-long[-inside].png  (narrow base, tube along it)
# VARIANT=wide|long for one variant, VIEW=front|inside for one view, SAMPLES=64 for a quick look.
#   case/tools/concept_b.sh glb -> case/concepts/concept-b-long.glb (3D model for hardware/pcb-viewer.html;
#                                 VARIANT=wide for the other one)
# Needs KiCad and Blender.
set -e
cd "$(dirname "$0")/../.."
KICAD_CLI=${KICAD_CLI:-/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli}
KPY=${KPY:-/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3}
BLENDER=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

"$KPY" hardware/tools/connectors_json.py "$WORK/conn.json" hardware/controller hardware/circle-generator hardware/power hardware/tube-board hardware/tube-board-74a hardware/tube-board-d13-621gh hardware/tube-board-d14-362 hardware/sid 2>/dev/null
for b in controller circle-generator power tube-board tube-board-74a tube-board-d13-621gh tube-board-d14-362 sid; do
  origin=$(python3 -c "import json; o=json.load(open('$WORK/conn.json'))['$b']['origin']; print(f'{o[0]}x{o[1]}mm')")
  "$KICAD_CLI" pcb export glb -f --no-dnp --include-pads --include-silkscreen --include-soldermask \
    --user-origin "$origin" -o "$WORK/$b.glb" "hardware/$b/$b.kicad_pcb" >/dev/null 2>&1
done
if [ "$1" = "film" ]; then          # the D14-362's film: called by film.sh through render_case.sh
  "$BLENDER" -b -P case/tools/film.py -- "$WORK" "$PWD/case" 2>&1 | grep -E "^wrote|Error|Traceback|line [0-9]" || true
  exit
fi
if [ "$1" = "glb" ]; then
  export GLB=1
  VARIANT=${VARIANT:-long}
fi
for v in ${VARIANT:-wide long}; do
  VARIANT=$v "$BLENDER" -b -P case/tools/concept_b.py -- "$WORK" "$PWD/case" 2>&1 | grep -E "^wrote|Error|Traceback|line [0-9]" || true
done

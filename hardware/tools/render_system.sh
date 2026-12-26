#!/bin/sh
# The whole system as one 3D model: the five boards, the cables between them, an
# oscilloscope in XY mode and the DG7-74A tube on the tube board.
#   hardware/tools/render_system.sh          -> hardware/arcade-scope-clock.glb
#   hardware/tools/render_system.sh png OUT  -> a quick preview still (EEVEE) instead
# Open the GLB in hardware/pcb-viewer.html (drop it on the page) or any glTF viewer.
# Needs KiCad and Blender. Run from anywhere.
set -e
cd "$(dirname "$0")/../.."
KICAD_CLI=${KICAD_CLI:-/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli}
KPY=${KPY:-/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3}
BLENDER=${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
BOARDS="controller circle-generator power tube-board-74a sid"

"$KPY" hardware/tools/connectors_json.py "$WORK/conn.json" hardware/controller hardware/circle-generator hardware/power hardware/tube-board-74a hardware/sid 2>/dev/null
# copper tracks only in the GLB: Blender's preview draws it through the mask in patches
COPPER="--include-tracks"           # no pours: under the see-through mask they wash the board out
[ "$1" = "png" ] && COPPER=""
for b in $BOARDS; do
  origin=$(python3 -c "import json,sys; o=json.load(open('$WORK/conn.json'))['$b']['origin']; print(f'{o[0]}x{o[1]}mm')")
  "$KICAD_CLI" pcb export glb -f --no-dnp $COPPER --include-pads \
    --include-silkscreen --include-soldermask --user-origin "$origin" \
    -o "$WORK/$b.glb" "hardware/$b/$b.kicad_pcb" >/dev/null 2>&1
done

if [ "$1" = "png" ]; then
  "$BLENDER" -b -P hardware/tools/render_system.py -- "$WORK" "$2" png 2>&1 | grep -E "^wrote|Error|Traceback|line [0-9]" || true
else
  "$BLENDER" -b -P hardware/tools/render_system.py -- "$WORK" "$PWD/hardware/arcade-scope-clock.glb" glb 2>&1 | grep -E "^wrote|Error|Traceback|line [0-9]" || true
fi

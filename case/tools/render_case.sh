#!/bin/sh
# The case as it will be built (arcade_scope_clock_case.scad, acrylic base), rendered with the real
# boards, the DG7-32 and the cables (Blender Cycles), next to the concept renders:
#   case/tools/render_case.sh       -> case/acrylic-case.png, case/acrylic-case-inside.png (top plate off)
#   case/tools/render_case.sh glb   -> case/acrylic-case.glb (3D model for hardware/pcb-viewer.html)
#                                      and case/acrylic-case-only.glb (the case alone)
# VIEW=front|inside for one picture, SAMPLES=64 for a quick look. Needs KiCad, OpenSCAD and Blender.
# The laser-cut parts come from OpenSCAD in their assembled positions (part="asm_*"), one STL per
# material; tools/concept_b.py (VARIANT=acrylic) adds everything else.
set -e
cd "$(dirname "$0")/../.."
export STL_DIR=$(mktemp -d)
trap 'rm -rf "$STL_DIR"' EXIT
for p in black:base engrave:labels plate:top_plate saddles:saddles cap:hv_cap; do
  openscad --backend=manifold -o "$STL_DIR/asm_${p#*:}.stl" -D "part=\"asm_${p%%:*}\"" case/arcade_scope_clock_case.scad 2>&1 \
    | grep -i -E "^(error|warning)" || true
done
if [ "$1" = "glb" ]; then           # the full model, then the case alone (acrylic-case-only.glb)
  VARIANT=acrylic sh case/tools/concept_b.sh glb
  CASE_ONLY=1 VARIANT=acrylic exec sh case/tools/concept_b.sh glb
fi
VARIANT=acrylic exec sh case/tools/concept_b.sh "$@"

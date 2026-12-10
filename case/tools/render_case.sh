#!/bin/sh
# The case as it will be built (arcade_scope_clock_case.scad, acrylic base), rendered with the real
# boards, the DG7-32 and the cables (Blender Cycles), next to the concept renders:
#   case/tools/render_case.sh       -> case/acrylic-case.png, case/acrylic-case-inside.png (top plate off)
#   case/tools/render_case.sh glb   -> case/acrylic-case.glb (3D model for hardware/pcb-viewer.html)
#                                      and case/acrylic-case-only.glb (the case alone)
# VIEW=front|inside (|right for the DG7-74A) for one picture, SAMPLES=64 for a quick look. Needs KiCad, OpenSCAD and Blender.
# TUBE=DG7-74A: the case drawn for the Telefunken DG7-74A, as acrylic-case-dg7-74a[-inside].png,
# acrylic-case-dg7-74a-right.png (the right wall), acrylic-case-dg7-74a.glb and acrylic-case-dg7-74a-only.glb.
# The laser-cut parts come from OpenSCAD in their assembled positions (part="asm_*"), one STL per
# material; tools/concept_b.py (VARIANT=acrylic) adds everything else.
set -e
cd "$(dirname "$0")/../.."
TUBE=${TUBE:-DG7-32}
V=acrylic; [ "$TUBE" = DG7-74A ] && V=acrylic-dg7-74a
export STL_DIR=$(mktemp -d)
trap 'rm -rf "$STL_DIR"' EXIT
for p in black:base engrave:labels plate:top_plate saddles:saddles cap:hv_cap; do
  openscad --backend=manifold -o "$STL_DIR/asm_${p#*:}.stl" -D "part=\"asm_${p%%:*}\"" -D "TUBE=\"$TUBE\"" case/arcade_scope_clock_case.scad 2>&1 \
    | grep -i -E "^(error|warning)" || true
done
if [ "$1" = "glb" ]; then           # the full model, then the case alone (acrylic-case-only.glb)
  VARIANT=$V sh case/tools/concept_b.sh glb
  CASE_ONLY=1 VARIANT=$V exec sh case/tools/concept_b.sh glb
fi
VARIANT=$V exec sh case/tools/concept_b.sh "$@"

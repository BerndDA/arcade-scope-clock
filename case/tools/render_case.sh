#!/bin/sh
# The case as it will be built (arcade_scope_clock_case.scad, acrylic base), rendered with the real
# boards, the tube and the cables (Blender Cycles), into the tube's folder (TUBE=DG7-32, the default,
# DG7-74A, D13-621GH or D14-362: case/dg7-32, ...):
#   case/tools/render_case.sh       -> acrylic-case.png, acrylic-case-inside.png (top plate off) and,
#                                      but for the DG7-32, acrylic-case-right.png (the right wall)
#   case/tools/render_case.sh glb   -> acrylic-case.glb (3D model for hardware/pcb-viewer.html)
#                                      and acrylic-case-only.glb (the case alone)
# The D14-362 gets every picture twice, with its optional mask and without (acrylic-case*-no-mask.png);
# MASK=with|without for one set.
# VIEW=front|inside|right for one picture, SAMPLES=64 for a quick look. Needs KiCad, OpenSCAD and Blender.
# The laser-cut parts come from OpenSCAD in their assembled positions (part="asm_*"), one STL per
# material; tools/concept_b.py (VARIANT=acrylic) adds everything else.
set -e
cd "$(dirname "$0")/../.."
TUBE=${TUBE:-DG7-32}
V=acrylic; [ "$TUBE" != DG7-32 ] && V=acrylic-$(echo "$TUBE" | tr A-Z a-z)
export STL_DIR=$(mktemp -d)
trap 'rm -rf "$STL_DIR"' EXIT
BEZEL=; [ "$TUBE" = D14-362 ] && BEZEL=bezel:mask      # the mask in front of its face, a part of its own
for p in black:base engrave:labels plate:top_plate saddles:saddles cap:hv_cap $BEZEL; do
  openscad --backend=manifold -o "$STL_DIR/asm_${p#*:}.stl" -D "part=\"asm_${p%%:*}\"" -D "TUBE=\"$TUBE\"" case/arcade_scope_clock_case.scad 2>&1 \
    | grep -i -E "^(error|warning)" || true
done
if [ "$1" = "glb" ]; then           # the full model, then the case alone (acrylic-case-only.glb)
  VARIANT=$V sh case/tools/concept_b.sh glb
  CASE_ONLY=1 VARIANT=$V exec sh case/tools/concept_b.sh glb
fi
VARIANT=$V exec sh case/tools/concept_b.sh "$@"

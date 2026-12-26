"""Concept B in more detail: the CRT on clear saddles above a low base that holds all the boards.

    case/tools/concept_b.sh        (exports the board models from KiCad, then runs this in Blender)

Inputs in the work folder given after `--`: conn.json (hardware/tools/connectors_json.py) and
<board>.glb (KiCad 3D export, origin at the origin at the board's lower-left corner), then the output folder (case/).
Writes <name>.png (3/4 front view) and <name>-inside.png (top plate off), where <name> is
concepts/concept-b (VARIANT=wide, the default), concepts/concept-b-long (VARIANT=long),
dg7-32/acrylic-case (VARIANT=acrylic), or the same case drawn for the Telefunken tubes (TUBE in the
.scad): dg7-74a/acrylic-case (VARIANT=acrylic-dg7-74a) and d13-621gh/acrylic-case
(VARIANT=acrylic-d13-621gh), deeper at the front, and for the Philips D14-362 with its rectangular
face in the latter's base: d14-362/acrylic-case (VARIANT=acrylic-d14-362).

VARIANT=acrylic is the case as it will be built (case/arcade_scope_clock_case.scad): the long
layout with the laser-cut parts imported from OpenSCAD (asm_*.stl in $STL_DIR, see
tools/render_case.sh): glossy black 5 mm base with finger joints and engraved labels, clear
top plate, saddles and HV cap with their tabs, an O-ring over the funnel on two nylon screws
through the front saddle.

The boards are the real KiCad models. In the long variant all five (with the SID sound board) are placed as in
case/case_layout.scad (tube board and power board side by side behind the circle generator,
both turned so their USB-C sockets go through the back wall); the
wide variant still has a 120 x 90 mm tube board stand-in. The CRT has the DG7-32's datasheet
sizes (71 mm face, 159 mm long) and shows the vector game from the system model; the Bluetooth
gamepad lies on the table in front. Scene units are mm, x right, y back, z up.
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
WORK, OUTDIR = args[0], args[1]
CONN = json.load(open(os.path.join(WORK, "conn.json")))

# Two variants (VARIANT=wide|long). Boards: lower-left corner of the (turned) board in scene mm,
# and the turn in degrees (counter-clockwise seen from above).
#   wide: the tube across the short side of a wide base; boards as in the system model
#   long: the tube along the long side of a narrow, deep base; the controller turned 90 degrees
VARIANT = os.environ.get("VARIANT", "wide")
V = {
    "wide": dict(place={"controller": (-119.0, 3.0, 0), "power": (-119.0, 80.0, 0), "circle-generator": (-22.0, 0.0, 0)},
                 x0=-126.0, y0=-8.0, y1=189.0, tb=(-58.0, 92.0, 0, (108.0, 10.0), 0.0), face_y=-30.0,
                 enc_x=-62.0, led_x=-100.0, name_x=72.0, out="concepts/concept-b",
                 front=((-430, -560, 330), (5, 55, 35), 60), inside=((-200, -330, 640), (0, 85, 5), 58)),
    "long": dict(place={"controller": (-101.0, 4.0, -90), "power": (-63.1, 173.0, -90), "circle-generator": (-37.0, 2.0, 0),
                        "tube-board": (-20.0, 105.0, -90), "sid": (-104.5, 98.0, 180)},   # as in case_layout.py
                 x0=None, y0=-6.0, y1=241.0, tb=(-20.0, 105.0, 90, (16.0, 6.0), 8.0), face_y=-12.0,
                 enc_x=-73.0, led_x=-90.0, sw_y=200.0, name_x=64.0, out="concepts/concept-b-long",
                 front=((-470, -520, 340), (-5, 80, 30), 60), inside=((-230, -300, 680), (0, 112, 5), 56)),
}
# acrylic: "floor" is the floor's top (5 mm floor, 3 mm above the walls' bottom edges)
# 8 mm rubber feet under the floor (3 mm up): the table at z = -5
V["acrylic"] = dict(V["long"], out="dg7-32/acrylic-case", floor=8.0, wall=5.0, base_h=56.0, front_z=31.5, table_z=-5.0)
# the DG7-74A: as case/arcade_scope_clock_case.scad with TUBE="DG7-74A" (its BASE_Y0, TUBE_FACE_Y,
# GROMMET, TS_Y) and the boards as case_layout.py places them for it (PLACE_74A): the front boards
# 18 mm behind the front wall, the tube board across the back and the power board behind the circle
# generator, both USB-C through the right wall; the power switch on the front (SW_X), mirroring the
# encoder. The cameras follow the base's middle forward
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from case_layout import D13_X, TUBES, TUBE_BOARD_X1   # noqa: E402
V["acrylic-dg7-74a"] = dict(V["acrylic"], out="dg7-74a/acrylic-case", tube="DG7-74A", y0=-114.0, face_y=-120.0,
                            place=dict(TUBES["DG7-74A"][1]), source=TUBES["DG7-74A"][2],
                            right=((600, -420, 330), (0, 70, 30), 60),     # the right wall: BNCs and both USB-C
                            sw_x=73.0, grommet=(-4.0, 205.0), ts_y=(-54.0, 24.33, 102.67, 181.0),
                            front=((-560, -640, 380), (-5, 30, 30), 60), inside=((-300, -420, 860), (0, 80, 20), 56))
# the D13-621GH: the same with its numbers from the case (HV cap's width and neck hole, TS_X, speaker),
# wider and turned round (mirror): the board side with the BNCs on the left wall
V["acrylic-d13-621gh"] = dict(V["acrylic-dg7-74a"], out="d13-621gh/acrylic-case", tube="D13-621GH", y0=-129.0, face_y=-135.0,
                              place=dict(TUBES["D13-621GH"][1]), source=TUBES["D13-621GH"][2], speaker=TUBES["D13-621GH"][3],
                              x0=-D13_X, x1=D13_X, mirror=True, enc_x=93.0, led_x=-110.0, sw_x=-93.0,
                              grommet=(-4.0, 205.0), ts_y=(-69.0, 14.33, 97.67, 181.0), ts_x=(-90.0, 90.0),
                              cap_w=84.0, cap_hole=67.0, lift=8.0,
                              right=((700, -500, 400), (0, 50, 50), 58),
                              front=((-660, -720, 440), (-5, 22, 50), 58), inside=((-330, -470, 1010), (0, 60, 35), 56))
# the D14-362: the same base and boards but the tube board; the tube (RECT_* in the case), its axis, the HV cap's
# neck hole and the grommet differ
V["acrylic-d14-362"] = dict(V["acrylic-d13-621gh"], out="d14-362/acrylic-case", tube="D14-362",
                            place=dict(TUBES["D14-362"][1]), source=TUBES["D14-362"][2], grommet=(-4.0, 198.0), cap_hole=58.5,
                            front=((-660, -720, 420), (-5, 22, 38), 58))
V = V[VARIANT]
if "sw_x" in V:                     # the switch on the front instead of the right wall
    V.pop("sw_y", None)
ACR = VARIANT.startswith("acrylic")
PLACE = V["place"]
SOURCE = V.get("source", {})        # layout name -> KiCad board, where it differs (DG7-74A: tube-board-74a)
for n_, b_ in SOURCE.items():
    CONN[n_] = CONN[b_]
for n_, (x_, y_, t_) in PLACE.items():   # x None: right edge at TUBE_BOARD_X1, as case_layout.py
    if x_ is None:
        PLACE[n_] = (TUBE_BOARD_X1 - CONN[n_]["w"], y_, t_)
FLOOR = V.get("floor", 3.0)         # base floor thickness (acrylic: 5 mm black)
STANDOFF = 6.0                      # standoffs (nylon; brass in the concepts) under every board
BOARD_Z = FLOOR + STANDOFF
BASE_H = V.get("base_h", 55.0)      # base height, top plate flush (acrylic: floor + 45 mm walls + 3 mm plate)
WALL = V.get("wall", 3.0)
FRONT_Z = V.get("front_z", 30.0)    # encoder and LED height
BASE_Y0, BASE_Y1 = V["y0"], V["y1"]
# tube board (120 x 90 mm): lower-left corner of the (turned) board, turn, its 2x5 input header
# and how far the bulk caps move back to make room for it (both in the board's own frame)
TB = V["tb"]
TUBE_X, TUBE_FACE_Y = 0.0, V["face_y"]
REAL_TB = "tube-board" in PLACE          # long: the routed tube board; wide: the old stand-in
# the tube, as the case's TUBE_* values (datasheet maxima)
T74, T13 = V.get("tube") == "DG7-74A", V.get("tube") == "D13-621GH"
T14 = V.get("tube") == "D14-362"          # rectangular bulb: FACE_R is half its height
WIDE = T13 or T14
BASE_L = 18.0                             # the tube's base
if T13:   # D13-621GH: face 135 mm, rim 60, funnel 117, neck 52 mm x 126, its rounded glass end 17
    FACE_R, NECK_R, RIM_L, FUNNEL_L, NECK_L, BASE_L = 67.5, 26.0, 60.0, 117.0, 126.0, 17.0
    FRONT_D, REAR_D, A2_D = 20.0, 60.0, 0.0
elif T14:   # D14-362: face 119 x 99 mm, cone from 12 to 178 mm, neck 52.5 mm x 119, its tapered glass end 17
    FACE_R, NECK_R, RIM_L, FUNNEL_L, NECK_L, BASE_L = 49.5, 26.25, 12.0, 166.0, 119.0, 17.0
    FRONT_D, REAR_D, A2_D = 20.0, 59.0, 0.0
elif T74:   # DG7-74A: face 78 mm, rim 45, funnel 80, neck 40 mm x 162, base 18; a2 contact 41 mm behind the face
    FACE_R, NECK_R, RIM_L, FUNNEL_L, NECK_L = 39.0, 20.0, 45.0, 80.0, 162.0
    FRONT_D, REAR_D, A2_D = 20.0, 60.0, 41.0
else:     # DG7-32: face 71 mm, rim 10, funnel 55, neck 38 mm x 76, base 18
    FACE_R, NECK_R, RIM_L, FUNNEL_L, NECK_L = 35.5, 19.0, 10.0, 55.0, 76.0
    FRONT_D, REAR_D, A2_D = 18.0, 32.0, 0.0   # the rim is only 10 mm: the front saddle holds the funnel
TUBE_Z = BASE_H + V.get("lift", 14.0) + FACE_R          # tube axis: plate + saddle + face radius
GROMMET_XY = V.get("grommet", (-4.0, 167.0))   # case/case_layout.scad (long variant)
CAP_X = V.get("cap_w", 60.0) / 2           # the HV cap's half width and its neck hole (CAP_W, CAP_NECK_HOLE)
CAP_HOLE = V.get("cap_hole", 2 * (NECK_R + 3))
SPEAKER = V.get("speaker", (-83.0, 201.0, 36.0))            # case_layout.py: SID speaker under the top plate, [x, y, cone diameter]
TABLE_Z = V.get("table_z", -4.0)          # the table under the feet
PAD_AT, PAD_TURN = (-75.0, BASE_Y0 - 72.0, TABLE_Z), -22.0  # gamepad on the table

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


# ---------------------------------------------------------------- materials
def mat(name, color, metal=0.0, rough=0.5, emit=None, strength=1.0, trans=0.0, ior=1.5, alpha=1.0, coat=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    p.inputs["Transmission Weight"].default_value = trans
    p.inputs["IOR"].default_value = ior
    p.inputs["Alpha"].default_value = alpha
    p.inputs["Coat Weight"].default_value = coat
    if emit:
        p.inputs["Emission Color"].default_value = (*emit, 1)
        p.inputs["Emission Strength"].default_value = strength
    return m


M = {
    "pla": mat("pla", (0.045, 0.047, 0.052), rough=0.62),
    "acrylic": mat("acrylic", (0.93, 0.97, 1.0), rough=0.03, trans=1.0, ior=1.49),
    "edge": mat("acrylic_edge", (0.55, 0.85, 0.95), rough=0.05, trans=0.85, ior=1.49),
    "glass": mat("glass", (0.95, 0.98, 0.97), rough=0.02, trans=1.0, ior=1.5),
    "faceglass": mat("face_glass", (0.85, 0.95, 0.9), rough=0.02, trans=1.0, ior=1.5),
    "aquadag": mat("aquadag", (0.012, 0.012, 0.013), rough=0.35, coat=0.6),
    "glassedge": mat("glass_edge", (0.16, 0.24, 0.21), rough=0.35),
    "cone": mat("cone_glass", (0.014, 0.014, 0.015), rough=0.42, coat=0.25),
    "phosphor": mat("phosphor", (0.06, 0.08, 0.07), rough=0.6),
    "trace": mat("trace", (0.35, 1.0, 0.45), emit=(0.3, 1.0, 0.4), strength=14.0),
    "bakelite": mat("bakelite", (0.03, 0.025, 0.02), rough=0.35),
    "pin": mat("pin", (0.85, 0.82, 0.7), metal=1.0, rough=0.2),
    "nickel": mat("nickel", (0.8, 0.8, 0.78), metal=1.0, rough=0.22),
    "steel": mat("steel", (0.55, 0.56, 0.58), metal=1.0, rough=0.35),
    "brass": mat("brass", (0.83, 0.65, 0.32), metal=1.0, rough=0.3),
    "alu": mat("alu", (0.82, 0.83, 0.85), metal=1.0, rough=0.28),
    "mica": mat("mica", (0.85, 0.8, 0.65), rough=0.4, trans=0.5),
    "rubber": mat("rubber", (0.02, 0.02, 0.02), rough=0.8),
    "ribbon": mat("ribbon", (0.62, 0.63, 0.66), rough=0.55),
    "stripe": mat("ribbon_stripe", (0.75, 0.05, 0.05), rough=0.55),
    "plug": mat("plug", (0.06, 0.06, 0.07), rough=0.45),
    "jst": mat("jst", (0.93, 0.92, 0.86), rough=0.5),
    "red": mat("wire_red", (0.75, 0.04, 0.03), rough=0.45),
    "black": mat("wire_black", (0.03, 0.03, 0.03), rough=0.45),
    "blue": mat("wire_blue", (0.04, 0.18, 0.75), rough=0.45),
    "yellow": mat("wire_yellow", (0.9, 0.7, 0.05), rough=0.45),
    "white": mat("wire_white", (0.85, 0.85, 0.82), rough=0.45),
    "green": mat("wire_green", (0.05, 0.5, 0.15), rough=0.45),
    "orange": mat("wire_orange", (0.95, 0.42, 0.04), rough=0.45),
    "hvmask": mat("hv_mask", (0.32, 0.02, 0.02), rough=0.45, coat=0.3),
    "fr4": mat("fr4", (0.55, 0.5, 0.3), rough=0.6),
    "ferrite": mat("ferrite", (0.13, 0.13, 0.14), rough=0.6),
    "tape": mat("tape", (0.95, 0.75, 0.1), rough=0.45),
    "cap": mat("ecap", (0.04, 0.06, 0.25), rough=0.35),
    "disc": mat("disc_cap", (0.1, 0.25, 0.6), rough=0.4),
    "ic": mat("ic", (0.03, 0.03, 0.03), rough=0.45),
    "trim": mat("trimmer", (0.1, 0.3, 0.75), rough=0.4),
    "silk": mat("silk", (0.95, 0.95, 0.92), rough=0.6),
    "warn": mat("warn", (0.98, 0.78, 0.05), rough=0.5),
    "led": mat("led", (0.2, 1.0, 0.3), emit=(0.2, 1.0, 0.3), strength=6.0),
    "floor": mat("floor", (0.62, 0.6, 0.57), rough=0.55),
    "felt": mat("felt", (0.02, 0.02, 0.02), rough=0.95),
    "blackacr": mat("black_acrylic", (0.008, 0.008, 0.009), rough=0.06, coat=1.0),
    "engrave": mat("engraved", (0.42, 0.42, 0.42), rough=0.9),
    "nylon": mat("nylon", (0.02, 0.02, 0.022), rough=0.5),
    "nylonw": mat("nylon_natural", (0.85, 0.84, 0.78), rough=0.45),
    "rubber": mat("rubber", (0.012, 0.012, 0.012), rough=0.7),
}


# ---------------------------------------------------------------- helpers
def done(o, material, smooth=False):
    if material:
        o.data.materials.append(material)
    if smooth:
        for poly in o.data.polygons:
            poly.use_smooth = len(poly.vertices) == 4      # sides only: flat caps stay flat
    return o


def box(x0, y0, z0, x1, y1, z1, material, bevel=0.0, name="box"):
    bpy.ops.mesh.primitive_cube_add(size=1, location=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    o = bpy.context.object
    o.name = name
    o.scale = (abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))
    bpy.ops.object.transform_apply(scale=True)
    if bevel:
        b = o.modifiers.new("bevel", "BEVEL")
        b.width, b.segments = bevel, 4
        b.limit_method = "ANGLE"
    return done(o, material)


def cyl(p0, p1, r, material, r2=None, verts=48, cap=True, name="cyl"):
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    fill = "NGON" if cap else "NOTHING"
    if r2 is None:
        bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=d.length, location=(p0 + p1) / 2, end_fill_type=fill)
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r, radius2=r2, depth=d.length, location=(p0 + p1) / 2, end_fill_type=fill)
    o = bpy.context.object
    o.name = name
    o.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
    return done(o, material, smooth=True)


def shell(o, thick):
    s = o.modifiers.new("shell", "SOLIDIFY")
    s.thickness = thick
    return o


def cut(target, cutter):
    """Boolean difference; the cutter stays as a hidden helper."""
    b = target.modifiers.new("cut", "BOOLEAN")
    b.operation, b.object, b.solver = "DIFFERENCE", cutter, "EXACT"
    if cutter not in CUTTERS:
        CUTTERS.append(cutter)
    cutter.hide_render = True
    cutter.hide_viewport = True
    return target


def curve_obj(name, splines, r, material, closed=False, bezier=False):
    """Round wire(s) along polylines or Bezier segments (start, handle, handle, end)."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = r
    cu.bevel_resolution = 3
    cu.resolution_u = 24
    cu.use_fill_caps = True
    for pts in splines:
        if bezier:
            sp = cu.splines.new("BEZIER")
            sp.bezier_points.add(1)
            a, b = sp.bezier_points
            a.co, a.handle_right, b.handle_left, b.co = [Vector(p) for p in pts]
            a.handle_left = a.co - (a.handle_right - a.co)
            b.handle_right = b.co + (b.co - b.handle_left)
        else:
            sp = cu.splines.new("POLY")
            sp.points.add(len(pts) - 1)
            for p, q in zip(sp.points, pts):
                p.co = (*q, 1)
            sp.use_cyclic_u = closed
    o = bpy.data.objects.new(name, cu)
    scene.collection.objects.link(o)
    o.data.materials.append(material)
    return o


def bez(pts, t):
    p0, p1, p2, p3 = [Vector(p) for p in pts]
    u = 1 - t
    return u ** 3 * p0 + 3 * u * u * t * p1 + 3 * u * t * t * p2 + t ** 3 * p3


def strip(name, pts, width, thick, across, material, offset=0.0, n=80, across1=None):
    """A flat ribbon along a Bezier path; `across` is the width direction."""
    verts, faces = [], []
    for i in range(n + 1):
        t = i / n
        c = bez(pts, t)
        tan = (bez(pts, min(t + 1e-3, 1)) - bez(pts, max(t - 1e-3, 0))).normalized()
        a = across if across1 is None else (across * (1 - t) + across1 * t)
        a = (a - a.dot(tan) * tan).normalized()
        nrm = tan.cross(a).normalized()
        c = c + offset * a
        for sa, sn in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            verts.append(c + sa * width / 2 * a + sn * thick / 2 * nrm)
        if i:
            b0, b1 = 4 * (i - 1), 4 * i
            for k in range(4):
                faces.append((b0 + k, b0 + (k + 1) % 4, b1 + (k + 1) % 4, b1 + k))
    faces += [(3, 2, 1, 0), (4 * n, 4 * n + 1, 4 * n + 2, 4 * n + 3)]
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    o = bpy.data.objects.new(name, me)
    scene.collection.objects.link(o)
    return done(o, material)


def ribbon(name, pts, wires, across, across1=None):
    pitch = 1.27
    strip(name, pts, wires * pitch, 0.9, across, M["ribbon"], across1=across1)
    strip(name + "_stripe", pts, pitch, 0.95, across, M["stripe"], offset=-(wires - 1) * pitch / 2, across1=across1)


FONT = "/System/Library/Fonts/Supplemental/Arial.ttf"


def text(body, loc, size, material, rot=(math.radians(90), 0, 0), bold=False, depth=0.3):
    bpy.ops.object.text_add(location=loc, rotation=rot)
    o = bpy.context.object
    o.data.body = body
    o.data.size = size
    o.data.align_x, o.data.align_y = "CENTER", "CENTER"
    o.data.extrude = depth
    path = FONT.replace("Arial.ttf", "Arial Bold.ttf") if bold else FONT
    if os.path.exists(path):
        o.data.font = bpy.data.fonts.load(path)
    o.data.materials.append(material)
    return o


# ---------------------------------------------------------------- groups for the GLB
# Everything made between two grab() calls goes into one named group: one row in the viewer's
# part list (hardware/pcb-viewer.html reads the viewer_label extra).
GROUPS, CUTTERS = [], []
_mark = set(bpy.data.objects)
# groups that belong to the case (viewer_set "case": the viewer's "Case only" button; CASE_ONLY=1
# exports only these), by the start of their label
CASE_PARTS = ("Base", "Top plate", "Floor screws", "Feet", "Standoffs", "Saddles", "Mask", "HV cap")


def grab(label):
    global _mark
    new = [o for o in bpy.data.objects if o not in _mark and o.parent is None and o.type not in ("CAMERA", "LIGHT")]
    if label and new:
        g = bpy.data.objects.new(label.split(" (")[0].lower().replace(" ", "_").replace(",", ""), None)
        scene.collection.objects.link(g)
        g["viewer_label"] = label
        if label.startswith(CASE_PARTS):
            g["viewer_set"] = "case"
        for o in new:
            o.parent = g
        GROUPS.append(g)
    _mark = set(bpy.data.objects)


# ---------------------------------------------------------------- the three real boards
def at(board, xy):
    """Board coordinates (mm from the left edge, y down from the top edge) to scene."""
    wx, wy, turn = PLACE[board]
    w_, h_ = CONN[board]["w"], CONN[board]["h"]
    u, v = xy[0], h_ - xy[1]
    x, y = {0: (wx + u, wy + v), 180: (wx + w_ - u, wy + h_ - v), 90: (wx + h_ - v, wy + u), -90: (wx + v, wy + w_ - u)}[turn]
    return Vector((x, y, BOARD_Z))


def pad(board, ref, num):
    return at(board, CONN[board]["connectors"][ref]["pads"][num])


def part(board, ref):
    return at(board, CONN[board]["parts"][ref])


def usb_receptacle(board, ref="J1"):
    """KiCad has no model for the HRO TYPE-C-31-M-12 (J1, on the SID board J6): its shell,
    8.94 x 3.26 mm, 7.35 deep, the mouth 1 mm past the board edge it faces."""
    if ref not in CONN[board]["parts"]:
        return
    pads_ = CONN[board].get("connectors", {}).get(ref, {}).get("pads")
    c = sum((at(board, p) for p in pads_.values()), Vector()) / len(pads_) if pads_ else part(board, ref)
    wx, wy, turn = PLACE[board]
    dx, dy = (CONN[board]["w"], CONN[board]["h"]) if turn in (0, 180) else (CONN[board]["h"], CONN[board]["w"])
    edge = min((c.x - wx, "left"), (wx + dx - c.x, "right"), (c.y - wy, "front"), (wy + dy - c.y, "back"))[1]
    z0, z1, hw, d = BOARD_Z + 1.6, BOARD_Z + 1.6 + 3.26, 4.47, 7.35
    if edge in ("back", "front"):
        e = wy + dy + 1.0 if edge == "back" else wy - 1.0
        ya, yb = (e - d, e) if edge == "back" else (e, e + d)
        box(c.x - hw, ya, z0, c.x + hw, yb, z1, M["nickel"], bevel=0.8, name="usb_c_receptacle")
    else:
        e = wx + dx + 1.0 if edge == "right" else wx - 1.0
        xa, xb = (e - d, e) if edge == "right" else (e, e + d)
        box(xa, c.y - hw, z0, xb, c.y + hw, z1, M["nickel"], bevel=0.8, name="usb_c_receptacle")


verts = {}
for name, (wx, wy, turn) in PLACE.items():
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(WORK, SOURCE.get(name, name) + ".glb"), merge_vertices=True)
    parts = [o for o in bpy.data.objects if o not in before]
    for m in {s.material for o in parts for s in getattr(o, "material_slots", []) if s.material}:
        p = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None) if m.use_nodes else None
        if p is None or p.inputs["Alpha"].is_linked:
            continue
        r, g, b, _ = p.inputs["Base Color"].default_value
        if p.inputs["Alpha"].default_value >= 1.0:
            if abs(r - 0.42) < 0.04 and abs(g - 0.45) < 0.04 and abs(b - 0.29) < 0.04:
                p.inputs["Base Color"].default_value = (0.01, 0.05, 0.02, 1.0)
            continue
        if min(r, g, b) > 0.9:
            p.inputs["Alpha"].default_value = 1.0
            p.inputs["Roughness"].default_value = 0.7
        elif g > r and g > b:
            p.inputs["Base Color"].default_value = (0.006, 0.07, 0.022, 1.0)
            p.inputs["Alpha"].default_value = 1.0
            p.inputs["Roughness"].default_value = 0.45
    holder = bpy.data.objects.new(name + "_board", None)
    scene.collection.objects.link(holder)
    for o in parts:
        if o.parent is None:
            o.parent = holder
    holder.scale = (1000, 1000, 1000)
    w_, h_ = CONN[name]["w"], CONN[name]["h"]
    holder.location = {0: (wx, wy, BOARD_Z), 180: (wx + w_, wy + h_, BOARD_Z), 90: (wx + h_, wy, BOARD_Z), -90: (wx, wy + w_, BOARD_Z)}[turn]
    holder.rotation_euler = (0, 0, math.radians(turn))
    if name in ("power", "tube-board"):
        usb_receptacle(name)
    if name == "sid":
        usb_receptacle(name, "J6")
    grab({"controller": "Controller", "power": "Power board", "circle-generator": "Circle generator",
          "tube-board": "Tube board", "sid": "SID sound board"}[name])
    bpy.context.view_layer.update()
    chunks = []
    for o in parts:
        if o.type == "MESH" and len(o.data.vertices):
            co = np.empty(len(o.data.vertices) * 3)
            o.data.vertices.foreach_get("co", co)
            mw = np.array(o.matrix_world)
            chunks.append(co.reshape(-1, 3) @ mw[:3, :3].T + mw[:3, 3])
    verts[name] = np.vstack(chunks)


def top(board, xy, r=3.0):
    v = verts[board]
    sel = v[(abs(v[:, 0] - xy.x) < r) & (abs(v[:, 1] - xy.y) < r)]
    return float(sel[:, 2].max()) if len(sel) else BOARD_Z + 1.6


# standoffs under the mounting holes
for name in PLACE:
    for h in ("H1", "H2", "H3", "H4"):
        if h in CONN[name]["parts"]:
            c = part(name, h)
            cyl((c.x, c.y, FLOOR), (c.x, c.y, BOARD_Z), 2.6, M["nylonw" if ACR else "brass"], verts=6)
            cyl((c.x, c.y, BOARD_Z + 1.6), (c.x, c.y, BOARD_Z + 3.2), 2.8, M["nickel"], verts=6)

# BNC barrels: where they leave the circle generator, for the side wall and the nuts
cg = verts["circle-generator"]
cg_edge = PLACE["circle-generator"][0] + CONN["circle-generator"]["w"]
bnc = []
BNC_S = -1 if V.get("mirror") else 1             # the wall they go through: 1 right, -1 left
for ref in ("J3", "J4", "J5"):
    y = pad("circle-generator", ref, "1").y
    sel = cg[(cg[:, 0] < PLACE["circle-generator"][0] - 2 if BNC_S < 0 else cg[:, 0] > cg_edge + 2) & (abs(cg[:, 1] - y) < 8)]
    bnc.append((y, float((sel[:, 2].min() + sel[:, 2].max()) / 2), float(sel[:, 0].max())))
BASE_X1 = V["x1"] if "x1" in V else cg_edge + 2.0 + WALL                   # right wall just past the board edge, barrels poke through
BASE_X0 = V["x0"] if V["x0"] is not None else -BASE_X1

grab("Standoffs")

# ---------------------------------------------------------------- base
def stl(name, material, label=None):
    """One of the case parts exported from OpenSCAD (asm_<name>.stl, mm, already in place)."""
    bpy.ops.wm.stl_import(filepath=os.path.join(os.environ.get("STL_DIR", WORK), "asm_%s.stl" % name))
    o = bpy.context.object
    o.name = name
    for poly in o.data.polygons:
        poly.use_smooth = False
    return done(o, material)


plate_screws = []
if ACR:
    # the laser-cut case as drawn in case/arcade_scope_clock_case.scad
    stl("base", M["blackacr"])
    stl("labels", M["engrave"])
    grab("Base (black acrylic, engraved)")
    plate = stl("top_plate", M["acrylic"])
    ix0, ix1, iy0, iy1 = BASE_X0 + WALL, BASE_X1 - WALL, BASE_Y0 + WALL, BASE_Y1 - WALL
    for x in (ix0 + 5, ix1 - 5):                   # clear M4 x 6 into the stacked corner blocks (10 mm)
        for y in (iy0 + 5, iy1 - 5):
            plate_screws.append(cyl((x, y, BASE_H), (x, y, BASE_H + 2.4), 3.5, M["acrylic"]))
    grab("Top plate (clear acrylic)")
    zs = FLOOR - 2.5                               # T-slot screws (6 x 1 mm head) through the walls
    for x in (V["enc_x"], 0.0, -V["enc_x"]):     # front: under the encoder, the logo and the switch (TS_X_FRONT)
        cyl((x, BASE_Y0, zs), (x, BASE_Y0 - 1.0, zs), 3.0, M["steel"])
    for x in V.get("ts_x", (-77.0, 0.0, 77.0)):                 # back (TS_X)
        cyl((x, BASE_Y1, zs), (x, BASE_Y1 + 1.0, zs), 3.0, M["steel"])
    for y in V.get("ts_y", (25.0, 117.5, 210.0)):
        cyl((BASE_X0, y, zs), (BASE_X0 - 1.0, y, zs), 3.0, M["steel"])
        cyl((BASE_X1, y, zs), (BASE_X1 + 1.0, y, zs), 3.0, M["steel"])
    grab("Floor screws (M3 x 15, extra-thin head, through the walls)")
    for x in (BASE_X0 + WALL + 14, BASE_X1 - WALL - 14):   # 8 x 8 mm bumpers, M3 studs in the floor (FEET)
        for y in (BASE_Y0 + WALL + 14, BASE_Y1 - WALL - 14):
            cyl((x, y, FLOOR - 5.0), (x, y, TABLE_Z), 4.0, M["rubber"])
    grab("Feet")
else:
    outer = box(BASE_X0, BASE_Y0, 0, BASE_X1, BASE_Y1, BASE_H, M["pla"], bevel=4.0, name="base")
    inner = box(BASE_X0 + WALL, BASE_Y0 + WALL, FLOOR, BASE_X1 - WALL, BASE_Y1 - WALL, BASE_H + 20, None, name="base_inner")
    cut(outer, inner)
    # ledge and clear top plate, flush with the rim
    for x0, x1, y0, y1 in ((BASE_X0 + WALL, BASE_X1 - WALL, BASE_Y0 + WALL, BASE_Y0 + WALL + 2),
                           (BASE_X0 + WALL, BASE_X1 - WALL, BASE_Y1 - WALL - 2, BASE_Y1 - WALL)):
        box(x0, y0, BASE_H - 5, x1, y1, BASE_H - 3, M["pla"])
    grab("Base (3D printed)")
    plate = box(BASE_X0 + WALL + 0.3, BASE_Y0 + WALL + 0.3, BASE_H - 3, BASE_X1 - WALL - 0.3, BASE_Y1 - WALL - 0.3, BASE_H, M["acrylic"], bevel=0.6, name="top_plate")
    plate_screws = []
    for x in (BASE_X0 + 9, BASE_X1 - 9):
        for y in (BASE_Y0 + 9, BASE_Y1 - 9):
            plate_screws.append(cyl((x, y, BASE_H), (x, y, BASE_H + 1.2), 2.6, M["steel"]))
    grab("Top plate (acrylic)")
    for x in (BASE_X0 + 18, BASE_X1 - 18):
        for y in (BASE_Y0 + 18, BASE_Y1 - 18):
            cyl((x, y, -0.01), (x, y, TABLE_Z), 7, M["rubber"])
    grab("Feet")
floor = box(-2000, -2000, TABLE_Z - 0.02, 2000, 2000, TABLE_Z, M["floor"])
grab(None)

# BNC nuts and washers on the outside of the wall
for y, z, tip in bnc:
    xw = BASE_X1 if BNC_S > 0 else BASE_X0
    cyl((xw, y, z), (xw + BNC_S * 0.8, y, z), 7.5, M["nickel"])
    cyl((xw + BNC_S * 0.8, y, z), (xw + BNC_S * 3.0, y, z), 7.6, M["nickel"], verts=6)
for (y, z, _), lbl in zip(bnc, ("X", "Y", "Z")) if not ACR else ():      # acrylic: engraved, in asm_labels
    text(lbl, (BASE_X1 + 0.05, y, z + 13), 5, M["silk"], rot=(math.radians(90), 0, math.radians(90)), bold=True, depth=0.15)

# USB-C sockets: power board J1 (5 V) and, in the long variant, tube board J1 (15 V PD), each
# through the wall its board edge faces
def usb_socket(board, label):
    """A USB-C socket and its label on whichever wall (left, right, back) the board's J1 is next to."""
    c = part(board, "J1")
    z = BOARD_Z + 1.6 + 1.6
    wall = min((c.x - BASE_X0, "left"), (BASE_X1 - c.x, "right"), (BASE_Y1 - c.y, "back"))[1]
    if wall == "back":
        box(c.x - 6, BASE_Y1 - 0.5, z - 2.8, c.x + 6, BASE_Y1 + 0.3, z + 2.8, M["plug"], bevel=1.4)
        box(c.x - 4.3, BASE_Y1 - 0.5, z - 1.5, c.x + 4.3, BASE_Y1 + 0.4, z + 1.5, M["nickel"], bevel=1.0)
        text(label, (c.x, BASE_Y1 + 0.05, z + 10), 4.5, M["silk"], rot=(math.radians(90), 0, math.radians(180)), bold=True, depth=0.15)
        return
    right = wall == "right"
    xw = BASE_X1 if right else BASE_X0
    sgn = 1 if right else -1
    box(xw - sgn * 0.5, c.y - 6, z - 2.8, xw + sgn * 0.3, c.y + 6, z + 2.8, M["plug"], bevel=1.4)
    box(xw - sgn * 0.5, c.y - 4.3, z - 1.5, xw + sgn * 0.4, c.y + 4.3, z + 1.5, M["nickel"], bevel=1.0)
    text(label, (xw + sgn * 0.05, c.y, z + 10), 4.5, M["silk"], rot=(math.radians(90), 0, math.radians(90 if right else -90)), bold=True, depth=0.15)


# acrylic: the openings are cut in the walls and the sockets sit on the boards behind them
if not ACR:
    usb_socket("power", "5V")
if REAL_TB and not ACR:
    usb_socket("tube-board", "15V")
# the Pico's micro-USB (for firmware), where it ends up next to the left wall
pico_usb = at("controller", (18.89, 61.5))
# its top: the receptacle's flat top has only corner vertices, so look in a window as wide as the plug
_v = verts["controller"]
_sel = _v[(abs(_v[:, 0] - pico_usb.x) < 6) & (abs(_v[:, 1] - pico_usb.y) < 6)]
pico_usb_z = float(_sel[:, 2].max()) - 1.35          # centre: half the receptacle's 2.7 mm below its top
print(f"wrote check: Pico micro-USB centre {pico_usb_z - BOARD_Z:.2f} mm above the controller's underside "
      f"(case_layout.py PICO_USB_AXIS: the case hole)")
if "sid" in PLACE:
    # KiCad has no model for the SID board's PJ-320D jack (J3): its body, 12 x 6 x 5 mm, from the
    # board edge it faces (the left wall) inwards, the plug axis on the footprint's origin
    j = part("sid", "J3")
    sj = BNC_S                              # inwards: +x from the left wall, -x from the right one
    x0 = PLACE["sid"][0] if sj > 0 else PLACE["sid"][0] + CONN["sid"]["w"]
    box(min(x0, x0 + sj * 12), j.y - 3, BOARD_Z + 1.6, max(x0, x0 + sj * 12), j.y + 3, BOARD_Z + 6.6, M["plug"], bevel=0.3, name="jack_pj320d")
    cyl((x0 + sj * 0.5, j.y, BOARD_Z + 4.1), (x0 - sj * 0.05, j.y, BOARD_Z + 4.1), 2.2, M["nickel"], name="jack_ring")
    cyl((x0 + sj * 0.5, j.y, BOARD_Z + 4.1), (x0 - sj * 0.1, j.y, BOARD_Z + 4.1), 1.8, M["black"], name="jack_mouth")
    # nor for its ZIF socket (U1): a Reichelt TEX 28 (Textool type, 50.4 x 22.9 mm), its lever end
    # towards the board's top edge, the lever closed along one side; a 6581 in it
    zb = BOARD_Z + 1.6
    M["zif"] = mat("zif_socket", (0.075, 0.075, 0.08), rough=0.55)
    M["sidchip"] = mat("sid_chip", (0.035, 0.033, 0.032), rough=0.65)
    M["marking"] = mat("chip_marking", (0.62, 0.62, 0.6), rough=0.7)

    def sbox(u0, v0, u1, v1, z0, z1, m, bevel=0.0, name="box"):
        """A box given in SID board coordinates (mm from the left edge, down from the top)."""
        a, b = at("sid", (u0, v0)), at("sid", (u1, v1))
        return box(min(a.x, b.x), min(a.y, b.y), z0, max(a.x, b.x), max(a.y, b.y), z1, m, bevel=bevel, name=name)

    PX, PY0, ROW = 28.0, 25.0, 15.24                    # pin 1; rows 15.24 mm apart, 2.54 mm pitch
    cx, last = PX + ROW / 2, PY0 + 13 * 2.54
    v0, v1 = last + 3.5 - 50.4, last + 3.5              # lever end 3.5 + 13.8 mm block past the pins
    ZH = 7.5                                            # body height
    sbox(cx - 11.45, v0 + 13.0, cx + 11.45, v1, zb, zb + ZH, M["zif"], bevel=0.5, name="zif_body")
    sbox(cx - 11.45, v0, cx + 11.45, v0 + 13.2, zb, zb + ZH - 1.0, M["zif"], bevel=0.5, name="zif_lever_block")
    sbox(cx - 9.6, v0 + 13.6, cx + 9.6, v1 - 0.6, zb + ZH - 0.2, zb + ZH + 0.35, M["zif"], bevel=0.3, name="zif_slide")
    for k in range(14):                                 # contact slots, beside the chip's legs
        v = PY0 + k * 2.54
        for u in (PX, PX + ROW):
            sbox(u - 0.9, v - 0.55, u + 0.9, v + 0.55, zb + ZH + 0.3, zb + ZH + 0.4, M["black"], name="zif_slot")
    for v in (v0 + 6.5, v1 - 2.2):                      # the two screws
        c = at("sid", (cx, v))
        cyl((c.x, c.y, zb + ZH - (1.0 if v < PY0 else 0) + 0.35), (c.x, c.y, zb + ZH - (1.0 if v < PY0 else 0) - 0.3), 1.3, M["nickel"], name="zif_screw")
    # the lever: pivot in the block, closed along the top edge beside the pin-15..28 row
    zl = zb + ZH + 0.9
    p0, p1 = at("sid", (cx + 10.55, v0 + 5.0)), at("sid", (cx + 10.55, v1 - 7.0))
    cyl((p0.x, p0.y, zl), (p1.x, p1.y, zl), 0.7, M["steel"], name="zif_lever")
    cyl((p0.x, p0.y, zb + ZH - 1.0), (p0.x, p0.y, zl + 0.8), 1.5, M["zif"], name="zif_pivot")
    d = (p1 - p0).normalized()
    cyl((p1.x, p1.y, zl), (p1.x + d.x * 6.5, p1.y + d.y * 6.5, zl), 1.7, M["plug"], name="zif_knob")
    # the SID: DIP-28, 600 mil, 36.8 x 13.6 x 3.6 mm, legs into the socket, notch at pin 1
    zc = zb + ZH + 0.5
    sbox(cx - 6.8, PY0 - 1.9, cx + 6.8, last + 1.9, zc + 0.6, zc + 4.2, M["sidchip"], bevel=0.35, name="sid_chip")
    for k in range(14):
        v = PY0 + k * 2.54
        for u, s_ in ((PX, 1), (PX + ROW, -1)):
            sbox(u - 0.15 if s_ > 0 else u - 0.15, v - 0.25, u + 0.15, v + 0.25, zb + ZH, zc + 2.0, M["pin"], name="sid_leg")
            sbox(min(u, cx - s_ * 6.8), v - 0.25, max(u, cx - s_ * 6.8), v + 0.25, zc + 1.6, zc + 2.0, M["pin"], name="sid_leg")
    n = at("sid", (cx, PY0 - 1.9))
    cyl((n.x, n.y, zc + 4.25), (n.x, n.y, zc + 3.6), 1.2, M["black"], name="sid_notch")
    dot = at("sid", (PX + 1.6, PY0 + 0.6))
    cyl((dot.x, dot.y, zc + 4.25), (dot.x, dot.y, zc + 3.9), 0.6, M["black"], name="sid_pin1_dot")
    mid = at("sid", (cx, PY0 + 16.5))
    for txt, off, size in (("6581 R4", 1.6, 2.4), ("2984", -1.9, 1.7)):
        text(txt, (mid.x + off, mid.y, zc + 4.2), size, M["marking"], rot=(0, 0, math.radians(90)), depth=0.03)
    grab("SID chip in its ZIF socket, line-out jack (no KiCad models)")
if pico_usb.x - BASE_X0 < 12 and not ACR:
    pz = pico_usb_z
    box(BASE_X0 - 0.3, pico_usb.y - 5.5, pz - 2.6, BASE_X0 + 0.5, pico_usb.y + 5.5, pz + 2.6, M["plug"], bevel=1.2)
    box(BASE_X0 - 0.4, pico_usb.y - 4.0, pz - 1.4, BASE_X0 + 0.5, pico_usb.y + 4.0, pz + 1.4, M["nickel"], bevel=0.6)
    text("USB", (BASE_X0 - 0.05, pico_usb.y, pz + 9), 4.0, M["silk"], rot=(math.radians(90), 0, math.radians(-90)), bold=True, depth=0.15)

# front: encoder (on a cable to the controller's J2), power LED, name
# Encoder: ALPS EC11E type with push switch (datasheet drawing): an 11.7 x 12 x 6.3 mm body against the
# wall's inside, its M7 x 0.75 bushing 7 mm long (2 mm out of the 5 mm wall: the nut, no washer), the
# Ø6 shaft 20 mm from the mounting face. Pins out of the back, 3.5 mm: A, C, B in a row below, the
# switch's two above; the cable is soldered to them
enc = Vector((V["enc_x"], BASE_Y0, FRONT_Z))
box(enc.x - 5.85, enc.y + WALL, enc.z - 6.0, enc.x + 5.85, enc.y + WALL + 6.3, enc.z + 6.0, M["plug"], bevel=0.3, name="encoder_body")
box(enc.x - 6.0, enc.y + WALL, enc.z - 6.2, enc.x + 6.0, enc.y + WALL + 0.8, enc.z + 6.2, M["steel"], name="encoder_frame")
ENC_PINS = {"A": (-2.5, -7.0), "C": (0.0, -7.0), "B": (2.5, -7.0), "S1": (-2.5, 7.0), "S2": (2.5, 7.0)}
for dx, dz in ENC_PINS.values():
    box(enc.x + dx - 0.4, enc.y + WALL + 1.0, enc.z + dz - 0.15, enc.x + dx + 0.4, enc.y + WALL + 9.8, enc.z + dz + 0.15, M["pin"])
cyl(enc + Vector((0, 0.01, 0)), enc + Vector((0, -2, 0)), 5.5, M["nickel"], verts=6)             # nut, on the 2 mm of thread
# knob: aluminium, diamond knurl, 17 mm across and 16 mm long, 6 mm bore with a set screw. Its back is
# a recess over the encoder's nut, so it sits 1 mm off the wall: a plain 2.5 mm rim (Ø16), the knurled
# band, a plain 2.5 mm band at the front and a flat front face. No pointer line
K = lambda t: enc + Vector((0, -1.0 - t, 0))          # t: mm from the knob's back towards the front
cyl(K(0), K(2.5), 8.0, M["alu"], verts=64, name="knob_rim")
knob = cyl(K(2.5), K(13.5), 8.2, M["alu"], verts=64, name="knob_core")
cyl(K(13.5), K(16), 8.5, M["alu"], verts=64, name="knob_front")
knurl = []                                             # crossing helices: the diamond pattern
for k in range(28):
    for hand in (-1, 1):
        a0 = k * 2 * math.pi / 28
        knurl.append([tuple(K(2.6 + 10.8 * j / 16) + Vector((8.25 * math.cos(a0 + hand * 1.3 * j / 16), 0,
                                                             8.25 * math.sin(a0 + hand * 1.3 * j / 16))))
                      for j in range(17)])
curve_obj("knob_knurl", knurl, 0.3, M["alu"])
sc = K(11.0) + Vector((-8.25, 0, 0))                   # set screw (hex socket), on the left side
cyl(sc + Vector((0.15, 0, 0)), sc + Vector((-0.35, 0, 0)), 1.6, M["steel"], verts=32, name="knob_screw")
cyl(sc + Vector((-0.3, 0, 0)), sc + Vector((-0.4, 0, 0)), 0.75, M["black"], verts=6, name="knob_screw_hex")
# power LED in a Signal-Construct SMQ1089 holder (datasheet): a chrome bezel, Ø9.5 mm and 2.5 mm high
# on the wall, its top a cone with the outside reflector cut into it, the 5 mm LED's dome inside; behind
# the wall the M8 x 0.75 thread (7 mm under the collar) with its nut (no washer: only 2 mm of thread are
# left), then a Ø6 mm sleeve, 11 mm from the collar, and the LED's leads
M["chrome"] = mat("chrome", (0.92, 0.92, 0.93), metal=1.0, rough=0.07)
led = Vector((V["led_x"], BASE_Y0, FRONT_Z))
Y = lambda dy: led + Vector((0, dy, 0))          # dy > 0: into the case, dy < 0: out of the front
refl = cyl(Y(0.6), Y(-2.7), 2.5, None, r2=3.4, verts=48, name="led_reflector_cut")
collar = cyl(Y(0.01), Y(-0.9), 4.75, M["chrome"], verts=64, name="led_collar")
cone = cyl(Y(-0.9), Y(-2.5), 4.75, M["chrome"], r2=3.6, verts=64, name="led_bezel")
cut(collar, refl)
cut(cone, refl)
cyl(Y(WALL - 0.5), Y(-0.9), 2.5, M["led"], name="led_body")                        # 5 mm LED
cyl(Y(-0.9), Y(-1.9), 2.5, M["led"], r2=1.4, name="led_dome")
cyl(Y(WALL), Y(WALL + 2.0), 5.77, M["nickel"], verts=6, name="led_nut")             # M8, 10 mm across the flats
cyl(Y(WALL + 2.0), Y(WALL + 6.0), 3.0, M["chrome"], name="led_sleeve")
for dx in (-1.27, 1.27):
    cyl(led + Vector((dx, WALL + 6.0, 0)), led + Vector((dx, WALL + 20.0, 0)), 0.25, M["pin"], verts=12, name="led_lead")
SW_Z = sum(z for _, z, _ in bnc) / len(bnc)    # power switch: in line with the BNCs (SW_Z in the case file)
if not ACR:
    text("ARCADE SCOPE CLOCK", (V["name_x"], BASE_Y0 - 0.05, 32), 5.2, M["silk"], bold=True, depth=0.15)
    text("SET", (enc.x, BASE_Y0 - 0.05, enc.z - 17), 3.5, M["silk"], depth=0.15)
    if "sw_y" in V:
        text("POWER", (BASE_X1 + 0.05, V["sw_y"], SW_Z + 11), 3.5, M["silk"], rot=(math.radians(90), 0, math.radians(90)), depth=0.15)
    else:
        text("POWER", (led.x, BASE_Y0 - 0.05, led.z - 9), 3.0, M["silk"], depth=0.15)
# power switch (long layout): a 2-pole miniature toggle with an M6 bushing and a lever (up = on), in
# the right wall's rear part. A stand-in of the usual size: 13 x 13 x 10 mm body inside the wall (behind
# the inner nut), six solder lugs, two wire pairs to the power board's J3 and the tube board's J5
if "sw_y" in V:
    sw = Vector((BASE_X1, V["sw_y"], SW_Z))
    box(sw.x - WALL - 11.5, sw.y - 6.5, sw.z - 6.5, sw.x - WALL - 1.5, sw.y + 6.5, sw.z + 6.5, M["bakelite"], bevel=0.6)
    for dy in (-2.5, 2.5):
        for dz in (-4.7, 0.0, 4.7):
            box(sw.x - WALL - 16.5, sw.y + dy - 1.0, sw.z + dz - 0.25, sw.x - WALL - 11.5, sw.y + dy + 1.0, sw.z + dz + 0.25, M["brass"])
    cyl(sw + Vector((-WALL - 1.5, 0, 0)), sw + Vector((4, 0, 0)), 3.0, M["nickel"], verts=40)        # bushing
    cyl(sw + Vector((-0.01, 0, 0)), sw + Vector((0.5, 0, 0)), 5.0, M["nickel"], verts=40)            # washer
    cyl(sw + Vector((0.5, 0, 0)), sw + Vector((2.5, 0, 0)), 4.6, M["nickel"], verts=6)               # hex nut (8 mm)
    tip = sw + Vector((4, 0, 0))
    end = tip + Vector((11 * math.cos(math.radians(18)), 0, 11 * math.sin(math.radians(18))))
    cyl(tip, end, 1.2, M["nickel"], r2=1.6, verts=32)                                               # lever
    cyl(end, end + (end - tip).normalized() * 0.8, 1.6, M["nickel"], r2=1.0, verts=32)

if "sw_x" in V:                    # the same switch on the front, lever up (on) and out
    sw = Vector((V["sw_x"], BASE_Y0, FRONT_Z))
    box(sw.x - 6.5, sw.y + WALL + 1.5, sw.z - 6.5, sw.x + 6.5, sw.y + WALL + 11.5, sw.z + 6.5, M["bakelite"], bevel=0.6)
    for dx in (-2.5, 2.5):
        for dz in (-4.7, 0.0, 4.7):
            box(sw.x + dx - 1.0, sw.y + WALL + 11.5, sw.z + dz - 0.25, sw.x + dx + 1.0, sw.y + WALL + 16.5, sw.z + dz + 0.25, M["brass"])
    cyl(sw + Vector((0, WALL + 1.5, 0)), sw + Vector((0, -4, 0)), 3.0, M["nickel"], verts=40)         # bushing
    cyl(sw + Vector((0, 0.01, 0)), sw + Vector((0, -0.5, 0)), 5.0, M["nickel"], verts=40)             # washer
    cyl(sw + Vector((0, -0.5, 0)), sw + Vector((0, -2.5, 0)), 4.6, M["nickel"], verts=6)              # hex nut (8 mm)
    tip = sw + Vector((0, -4, 0))
    end = tip + Vector((0, -11 * math.cos(math.radians(18)), 11 * math.sin(math.radians(18))))
    cyl(tip, end, 1.2, M["nickel"], r2=1.6, verts=32)                                                # lever
    cyl(end, end + (end - tip).normalized() * 0.8, 1.6, M["nickel"], r2=1.0, verts=32)

grab("Front and side panel parts")

# ---------------------------------------------------------------- tube board (stand-in, wide variant)
if REAL_TB:
    s = BOARD_Z + 1.6
else:
    # built in its own frame (lower-left corner at 0, 0), then placed and turned as a group
    tx, ty, tw, td = 0.0, 0.0, 120.0, 90.0
    TB_TURN, TB_HDR, CAPS_DY = TB[2], TB[3], TB[4]
    tz = BOARD_Z
    box(tx, ty, tz, tx + tw, ty + td, tz + 1.6, M["hvmask"], bevel=0.3, name="tube_board")
    for x in (tx + 4, tx + tw - 4):
        for y in (ty + 4, ty + td - 4):
            cyl((x, y, FLOOR), (x, y, tz), 2.6, M["brass"], verts=6)
            cyl((x, y, tz + 1.6), (x, y, tz + 3.2), 2.8, M["nickel"], verts=6)
    s = tz + 1.6
    # HV corner fence (silk) under the socket
    for x0, y0, x1, y1 in ((tx + 40, ty + 50, tx + 116, ty + 50.8), (tx + 40, ty + 50, tx + 40.8, ty + 86)):
        box(x0, y0, s, x1, y1, s + 0.05, M["warn"])
    text("HV", (tx + 108, ty + 56, s + 0.05), 5, M["warn"], rot=(0, 0, 0), bold=True, depth=0.05)
    # HV transformer (ferrite E core, taped bobbin)
    cx, cy = tx + 72, ty + 70
    box(cx - 13, cy - 10, s, cx + 13, cy + 10, s + 22, M["tape"], bevel=1.0)
    box(cx - 15, cy - 4, s, cx + 15, cy + 4, s + 26, M["ferrite"], bevel=0.4)
    box(cx - 15, cy - 11, s + 22, cx + 15, cy + 11, s + 26, M["ferrite"], bevel=0.4)
    box(cx - 15, cy - 11, s, cx + 15, cy + 11, s + 3, M["ferrite"], bevel=0.4)
    # multiplier: disc caps and diodes along the back
    for i in range(6):
        x = tx + 50 + i * 10.5
        o = cyl((x, ty + 82, s + 9), (x, ty + 84.5, s + 9), 5.5, M["disc"])
        cyl((x - 1, ty + 83, s), (x - 1, ty + 83, s + 4), 0.3, M["pin"])
        cyl((x + 1, ty + 83, s), (x + 1, ty + 83, s + 4), 0.3, M["pin"])
        cyl((x + 3, ty + 77, s + 3), (x + 8, ty + 77, s + 3), 1.4, M["black"])
        box(x + 4.6, ty + 75.5, s + 1.6, x + 5.2, ty + 78.5, s + 4.4, M["silk"])
    # bulk caps, regulators on a heatsink, HV resistor chain, deflection amps, trimmers
    for i, (x, y, r, h) in enumerate(((tx + 10, ty + 14 + CAPS_DY, 6.3, 20), (tx + 24, ty + 14 + CAPS_DY, 6.3, 20),
                                       (tx + 10, ty + 30 + CAPS_DY, 5, 14), (tx + 22, ty + 30 + CAPS_DY, 5, 14))):
        cyl((x, y, s), (x, y, s + h), r, M["cap"])
        cyl((x, y, s + h), (x, y, s + h + 0.3), r - 0.4, M["alu"])
    box(tx + 40, ty + 30, s, tx + 66, ty + 34, s + 24, M["alu"], bevel=0.4)
    for k in range(7):
        box(tx + 40 + k * 4.2, ty + 34, s, tx + 41.4 + k * 4.2, ty + 44, s + 24, M["alu"])
    for x in (tx + 46, tx + 59):
        box(x - 5, ty + 26.5, s + 4, x + 5, ty + 30, s + 19, M["ic"])
    for i in range(8):
        x = tx + 10 + i * 4
        cyl((x, ty + 48, s + 3), (x, ty + 62, s + 3), 1.3, M["disc"] if i % 2 else M["tape"])
    for x, y in ((tx + 76, ty + 14), (tx + 76, ty + 30), (tx + 96, ty + 14), (tx + 96, ty + 30)):
        box(x - 5, y - 3.5, s, x + 5, y + 3.5, s + 3.5, M["ic"], bevel=0.3)
        for k in range(4):
            for side in (-1, 1):
                box(x - 4 + k * 2.54, y + side * 3.5, s, x - 3.4 + k * 2.54, y + side * 4.3, s + 2.5, M["pin"])
    for x in (tx + 86, tx + 106):
        box(x - 4.7, ty + 40 - 4.7, s, x + 4.7, ty + 40 + 4.7, s + 5, M["trim"], bevel=0.5)
        cyl((x, ty + 40, s + 5), (x, ty + 40, s + 6.2), 2.4, M["white"])
    box(TB_HDR[0] - 10.2, TB_HDR[1] - 4.5, s, TB_HDR[0] + 10.2, TB_HDR[1] + 4.5, s + 9, M["plug"])

    grab("Tube board (stand-in)")
    tb_group = GROUPS[-1]
    tb_group.location = {0: (TB[0], TB[1], 0), 90: (TB[0] + td, TB[1], 0)}[TB_TURN]
    tb_group.rotation_euler = (0, 0, math.radians(TB_TURN))
    bpy.context.view_layer.update()


    def tbw(u, v, z):
        """A point on the tube board (its own frame) in scene coordinates."""
        return tb_group.matrix_world @ Vector((u, v, z))


    tb_hdr = tbw(TB_HDR[0], TB_HDR[1], s)
    tb_across = (tb_group.matrix_world.to_3x3() @ Vector((1, 0, 0))).normalized()

# ---------------------------------------------------------------- the CRT
fy, tz_ = TUBE_FACE_Y, TUBE_Z
X = TUBE_X


def P(y, dx=0.0, dz=0.0):
    return (X + dx, y, tz_ + dz)


CV = 192 if WIDE else 48                                # facets round the bulb
y_fun, y_neck = fy + RIM_L, fy + RIM_L + FUNNEL_L


def rect_at(d):
    """The D14-362's section d mm behind the face, as the case's rect_at: half width, half height, corner radius."""
    t = max(0.0, min(1.0, (d - 12.0) / 109.0))
    return tuple(a + (b - a) * t for a, b in zip((59.5, 49.5, 10.0), (42.0, 42.0, 42.0)))


def rect_pts(q, grow=0.0, n=24):
    """A rounded rectangle's outline in (x, z), counter-clockwise from the right side; grow: outwards."""
    hw, hh, rc = q
    c = [(hw - rc, hh - rc, 0), (rc - hw, hh - rc, 90), (rc - hw, rc - hh, 180), (hw - rc, rc - hh, 270)]
    return [(X + cx + (rc + grow) * math.cos(math.radians(a0 + 90 * k / n)), tz_ + cz + (rc + grow) * math.sin(math.radians(a0 + 90 * k / n)))
            for cx, cz, a0 in c for k in range(n + 1)]


def loft(sections, material, caps=False, name="loft"):
    """Skin over outlines [(y, points)], all with as many points."""
    vs = [(x, y, z) for y, ps in sections for x, z in ps]
    n = len(sections[0][1])
    fs = [(i * n + k, i * n + (k + 1) % n, (i + 1) * n + (k + 1) % n, (i + 1) * n + k)
          for i in range(len(sections) - 1) for k in range(n)]
    if caps:
        fs += [tuple(range(n)), tuple(range(len(vs) - 1, len(vs) - n - 1, -1))]
    me = bpy.data.meshes.new(name)
    me.from_pydata(vs, [], fs)
    o = bpy.data.objects.new(name, me)
    scene.collection.objects.link(o)
    return done(o, material)


if T14:   # faceplate, the frit seam, the cone (aquadag inside, so it reads black; matt, or its flat sides are mirrors), the rotation coil on it, neck
    f_ = (59.0, 49.0, 10.0)
    loft([(fy, rect_pts(f_)), (fy + 6, rect_pts(f_))], M["faceglass"], caps=True, name="faceplate")
    loft([(fy + 0.1, rect_pts(f_, 0.05)), (fy + 5.95, rect_pts(f_, 0.05))], M["glassedge"], name="faceplate_edge")   # ground: else it looks like a gap
    loft([(fy + 6.05, rect_pts((51.0, 41.0, 4.0))), (fy + 6.3, rect_pts((51.0, 41.0, 4.0)))], M["phosphor"], caps=True, name="phosphor")
    loft([(fy + 6.0, rect_pts(f_)), (fy + 7.5, rect_pts((61.0, 51.0, 12.0))), (fy + 10.5, rect_pts((61.0, 51.0, 12.0))),
          (fy + 12.0, rect_pts(f_))], M["mica"], name="frit_seam")
    cone = [(fy + d, rect_pts(rect_at(d), -0.1)) for d in np.linspace(12.0, 121.0, 24)]
    loft([(fy + 6.4, rect_pts((58.0, 48.0, 9.0)))] + cone, M["cone"], name="funnel")
    cyl(P(fy + 121), P(y_neck), 41.4, M["cone"], r2=NECK_R - 0.6, cap=False, verts=CV)
    cyl(P(fy + 127), P(fy + 142), 42.5, M["rubber"], r2=37.0, verts=CV, name="rotation_coil")
    cyl(P(fy + 142), P(fy + 165), 37.0, M["rubber"], verts=CV, name="rotation_coil")
    shell(cyl(P(y_neck), P(y_neck + NECK_L), NECK_R, M["glass"], cap=False, verts=CV, name="neck"), 1.2)
else:
    # front: flat face plate, short cylinder, funnel (aquadag inside, so it reads black), neck
    cyl(P(fy), P(fy + 2.4), FACE_R - 1.2, M["faceglass"], verts=CV, name="faceplate")
    cyl(P(fy + 3.6), P(fy + 4.0), FACE_R - 2.5, M["phosphor"], verts=CV, name="phosphor")
    shell(cyl(P(fy), P(y_fun), FACE_R, M["glass"], cap=False, verts=CV, name="face_wall"), 2.0)
    cyl(P(fy + 4), P(y_fun), FACE_R - 2.2, M["aquadag"], cap=False, verts=CV)
    cyl(P(y_fun), P(y_neck), FACE_R, M["aquadag"], r2=NECK_R, cap=False, verts=CV, name="funnel")
    shell(cyl(P(y_fun), P(y_neck), FACE_R + 0.6, M["glass"], r2=NECK_R + 0.6, cap=False, verts=CV), 0.6)
    shell(cyl(P(y_neck), P(y_neck + NECK_L), NECK_R, M["glass"], cap=False, verts=CV, name="neck"), 1.2)
# electron gun inside the neck: cathode, G1, anodes, then Y and X deflection plates
gy = y_neck + NECK_L
G = 0.62 if NECK_L < 100 else 1.0                      # the gun, shortened to the DG7-32's 76 mm neck
GR_ = 1.3 if WIDE else 1.0                              # and wider in the D13-621GH's
for y0, y1, r, m in ((gy - 4, gy - 16, 4.0, M["nickel"]), (gy - 17, gy - 21, 5.5, M["nickel"]), (gy - 23, gy - 38, 6.0, M["steel"]),
                     (gy - 40, gy - 44, 6.5, M["nickel"]), (gy - 46, gy - 60, 6.0, M["steel"]), (gy - 62, gy - 66, 6.5, M["nickel"])):
    cyl(P(gy - G * (gy - y0)), P(gy - G * (gy - y1)), r * GR_, m)
for y in (gy - 13, gy - 39, gy - 61):
    cyl(P(gy - G * (gy - y)), P(gy - G * (gy - y) - 0.4), 12.8 * GR_, M["mica"])
for side in (-1, 1):                                   # Y plates (horizontal), then X plates (vertical), flared
    box(X - 5, gy - G * 88, tz_ + side * 3.5 - 0.3, X + 5, gy - G * 70, tz_ + side * 3.5 + 0.3, M["nickel"])
    box(X + side * 4 - 0.3, gy - G * 108, tz_ - 6, X + side * 4 + 0.3, gy - G * 92, tz_ + 6, M["nickel"])
for k in range(3):                                     # support rods
    a = math.radians(90 + k * 120)
    cyl(P(gy - 2, 9.5 * math.cos(a), 9.5 * math.sin(a)), P(gy - G * 105, 9.5 * math.cos(a), 9.5 * math.sin(a)), 0.9, M["glass"])
# getter spot near the base, base (bakelite) with key, pins
cyl(P(gy - 2), P(gy + 1), NECK_R - 1.5, M["steel"])
if T14:                                                # no shell: the neck tapers to the 12-pin glass base
    shell(cyl(P(gy), P(gy + 14), NECK_R, M["glass"], r2=13.0, name="tube_base"), 1.2)
    PINS, PIN_R, PIN_Y, SOCK_R = 14, 10.0, 14, 22.5    # 14 places, 8 and 10 empty
elif T13:                                              # no shell: the glass end, 14 pins; a protective band before it
    shell(cyl(P(gy), P(gy + 14), NECK_R, M["glass"], r2=NECK_R - 6, name="tube_base"), 1.2)
    cyl(P(gy - 30), P(gy), 30.5, M["plug"], cap=False, name="band")
    PINS, PIN_R, PIN_Y, SOCK_R = 14, 14.0, 14, 26.0
else:
    cyl(P(gy), P(gy + 16), NECK_R, M["bakelite"], name="tube_base")
    box(X - 1.2, gy + 16, tz_ - 1.2, X + 1.2, gy + 21, tz_ + 1.2, M["bakelite"])
    PINS, PIN_R, PIN_Y, SOCK_R = 12, 9.0, 16, NECK_R + 3
for k in range(PINS):
    if T14 and k in (7, 9):
        continue
    a = k * 2 * math.pi / PINS
    cyl(P(gy + PIN_Y, PIN_R * math.cos(a), PIN_R * math.sin(a)), P(gy + PIN_Y + 5, PIN_R * math.cos(a), PIN_R * math.sin(a)), 0.7, M["pin"], verts=12)
# socket on the back of the tube, with solder lugs and the wires down to the tube board
sock = gy + PIN_Y + 5
cyl(P(sock), P(sock + 9), SOCK_R, M["bakelite"], name="socket")
grab("CRT")
wires = []
if REAL_TB:                               # to J3 (h, h/k, k, g1, g3) and J4 (D1, D1', a, D2, D2')
    grommet = Vector((*GROMMET_XY, 0))
    TB_CONN = CONN["tube-board"]["connectors"]        # the wide ones: J3 (g1, k, h, k), J6 (focus), J4 (six)
    WIRED = {j: sorted(TB_CONN[j]["pads"], key=int) for j in (("J3", "J6", "J4") if WIDE else ("J3", "J4"))}
    wire_ends = [pad("tube-board", j, n) for j, ns in WIRED.items() for n in ns]
    wire_ends = [Vector((e.x, e.y, top("tube-board", e, 1.5) + 1.0)) for e in wire_ends]
else:
    grommet = tbw(62, 74, 0)              # in the top plate, right above the wire ends
    wire_ends = [tbw(62 + (k - 4.5) * 2.2, 76 - (k % 2) * 3, s + 1) for k in range(10)]
cols = ("red", "white", "blue", "yellow", "green", "orange", "black", "red", "white", "blue", "yellow")
for k in range(len(wire_ends)):
    a = k * 2 * math.pi / PINS + math.pi
    lug = Vector(P(sock + 11, PIN_R * math.cos(a), PIN_R * math.sin(a)))
    box(lug.x - 0.8, lug.y - 2, lug.z - 0.3, lug.x + 0.8, lug.y + 2, lug.z + 0.3, M["pin"])
    end = wire_ends[k]
    mid = Vector((grommet.x + (k - 4.5) * 1.3, grommet.y, BASE_H + 2))
    curve_obj("hvwire%d" % k, [(lug, lug + Vector((0, 8, 0)), mid + Vector((0, 0, 12)), mid)], 0.55, M[cols[k]], bezier=True)
    curve_obj("hvwire%db" % k, [(mid, mid + Vector((0, 0, -12)), end + Vector((0, 0, 18)), end)], 0.55, M[cols[k]], bezier=True)
cyl((grommet.x, grommet.y, BASE_H - 3.5), (grommet.x, grommet.y, BASE_H + 1.5), 8, M["rubber"])      # grommet
if WIDE:
    cyl((grommet.x, grommet.y, BASE_H - 3.5), (grommet.x, grommet.y, BASE_H + 1.5), 10, M["rubber"])  # 16 mm hole
if REAL_TB:                               # JST housings on the tube board
    for j in ("J3", "J4"):
        ps = [pad("tube-board", j, n) for n in WIRED[j]]
        zt = max(top("tube-board", q, 1.5) for q in ps)
        xs, ys = [q.x for q in ps], [q.y for q in ps]
        box(min(xs) - 2.9, min(ys) - 2.5, zt - 3.0, max(xs) + 2.9, max(ys) + 2.5, zt + 1.0, M["white"], bevel=0.3)

if A2_D:                                  # DG7-74A: the a2 contact (~+760 V) under a red silicone boot, on the
    ya2 = fy + A2_D                       # right. Its lead (3 mm silicone HV wire) bends back out of the boot
    boot = Vector(P(ya2, FACE_R))         # and runs along the tube's right side, 18 mm below the axis (the case's
    cyl(boot + Vector((-1, 0, 0)), boot + Vector((5, 0, 0)), 7.0, M["red"], name="a2_boot")   # A2_LEAD_DZ),
    cyl(boot + Vector((5, 0, 0)), boot + Vector((9, 0, 0)), 7.0, M["red"], r2=2.5)            # through the rear
    LDZ, LX = -18.0, 22.0                 # saddle (a cable tie each side) and the HV cap's front panel
    rear_y_ = fy + RIM_L + FUNNEL_L + REAR_D   # (A2_LEAD_DZ, A2_LEAD_X), in a straight line
    cap_hole_y = gy - 18 + 1.5            # case: the front panel at CAP_Y0

    def tube_r_(y):
        return FACE_R - (FACE_R - NECK_R) * min(1.0, max(0.0, y - fy - RIM_L) / FUNNEL_L)

    def lead_x(y):                        # beside the glass, at least at the saddle's hole (A2_LEAD_X)
        return X + max(math.sqrt(max(tube_r_(y) ** 2 - LDZ ** 2, 0.0)) + 4.5, LX)
    tip = boot + Vector((9, 0, 0))
    y1 = ya2 + 24
    p1 = Vector((lead_x(y1), y1, tz_ + LDZ))
    curve_obj("a2_lead_a", [(tip, tip + Vector((6, 2, 0)), p1 + Vector((4, -12, 0)), p1)], 1.4, M["red"], bezier=True)
    lead = [Vector((lead_x(y), y, tz_ + LDZ)) for y in np.linspace(y1, cap_hole_y + 6, 60)]   # through the front
    curve_obj("a2_lead", [lead], 1.4, M["red"])
    for dy in (-4.5, 4.5):                # cable ties either side of the rear saddle: the saddle takes a pull
        c = Vector((X + LX, rear_y_ + dy, tz_ + LDZ))
        ring = [tuple(c + Vector((2.0 * math.cos(t), 0, 2.0 * math.sin(t)))) for t in np.linspace(0, 2 * math.pi, 25)]
        curve_obj("a2_tie", [ring], 0.5, M["black"], closed=True)
        box(c.x - 1.6, c.y - 1.2, c.z + 1.6, c.x + 1.6, c.y + 1.2, c.z + 4.0, M["black"], bevel=0.3)
    mid = Vector((grommet.x + 7.0, grommet.y, BASE_H + 2))
    if REAL_TB and "J6" in CONN["tube-board"]["connectors"]:   # soldered into J6 (tube-board-74a)
        j6 = pad("tube-board", "J6", "1")
        end = Vector((j6.x, j6.y, top("tube-board", j6, 1.5) + 1.0))
    elif REAL_TB:                         # beside J4 (a board without an a2 pad)
        j1, j5 = pad("tube-board", "J4", "1"), pad("tube-board", "J4", "5")
        end = Vector((*(j5 + (j5 - j1).normalized() * 8).xy, top("tube-board", j5, 1.5) + 1.0))
    else:
        end = wire_ends[-1] + Vector((6, 0, 0))
    curve_obj("a2_lead_b", [(lead[-1], lead[-1] + Vector((-10, 6, 0)), mid + Vector((0, 0, 14)), mid)], 1.4, M["red"], bezier=True)
    curve_obj("a2_lead_c", [(mid, mid + Vector((0, 0, -12)), end + Vector((0, 0, 18)), end)], 1.4, M["red"], bezier=True)
    cyl((grommet.x, grommet.y, BASE_H - 3.5), (grommet.x, grommet.y, BASE_H + 1.5), 10, M["rubber"])  # 16 mm grommet
grab("Tube socket wires")
if T14:                                   # the rotation coil's two leads, back through the rear saddle, then down to J8
    hx, hy, lz = -26.0, 116.0, BASE_H + 14.0   # through the rear saddle (COIL_LEAD), then down the plate's hole
    ys = fy + RIM_L + FUNNEL_L + REAR_D        # the saddle
    for k, m in ((1, "red"), (2, "black")):
        q = pad("tube-board", "J8", str(k))
        end = Vector((q.x, q.y, top("tube-board", q, 1.5) + 1.0))
        dx = (k - 1.5) * 1.5
        a0 = Vector(P(fy + 165, -21.0 + dx, -31.0))
        s0, s1 = Vector((hx + dx, ys - 8, lz)), Vector((hx + dx, ys + 5, lz))
        mid = Vector((hx + dx, hy, BASE_H + 1))
        curve_obj("coil%d" % k, [(a0, a0 + Vector((0, 22, 0)), s0 + Vector((0, -25, 0)), s0), (s0, s0.lerp(s1, 1 / 3), s0.lerp(s1, 2 / 3), s1),
                                 (s1, s1 + Vector((0, 8, 0)), mid + Vector((0, 0, 9)), mid)], 0.6, M[m], bezier=True)
        curve_obj("coil%db" % k, [(mid, mid + Vector((0, 0, -14)), end + Vector((0, 0, 14)), end)], 0.6, M[m], bezier=True)
    for y in (ys - 4.5, ys + 4.5):             # cable ties either side of the saddle
        ring = [(hx + 2.0 * math.cos(t), y, lz + 1.3 * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 25)]
        curve_obj("coil_tie", [ring], 0.6, M["black"], closed=True)
        box(hx - 1.6, y - 1.2, lz + 1.2, hx + 1.6, y + 1.2, lz + 3.6, M["black"], bevel=0.3)
    cyl((hx, hy, BASE_H - 3.5), (hx, hy, BASE_H + 1.5), 5.5, M["rubber"])
    grab("Rotation coil leads")

# a vector game on the phosphor, slightly in front of the screen layer: the scene on the scope in
# the system model (hardware/tools/render_system.py), scaled into the round face. Rings (orbits),
# lines and short arcs, as the circle generator draws them: a ship firing at drifting rings,
# sparks where one was hit, the score and the ships left.
SY = fy + (5.7 if T14 else 3.1)                        # D14-362: behind the 6 mm faceplate
GK = 0.76 if T14 else 0.42 * FACE_R / 35.5                              # scope screen mm -> tube face mm


def pt(u, v):
    return (X + GK * u, SY, tz_ + GK * v)


def ring(u, v, rad, n=48):
    return [pt(u + rad * math.cos(2 * math.pi * k / n), v + rad * math.sin(2 * math.pi * k / n)) for k in range(n + 1)]


def rot(pts, a, du, dv, k=1.0):
    c, s_ = math.cos(a), math.sin(a)
    return [(du + k * (x * c - y * s_), dv + k * (x * s_ + y * c)) for x, y in pts]


SHIP = [(0, 6), (-4, -4), (0, -1.5), (4, -4), (0, 6)]
traces = [[pt(*q) for q in rot(SHIP, math.radians(-35), -30, -18)]]
traces += [ring(u, v, rad) for u, v, rad in ((24, 16, 10), (40, -18, 6), (-38, 22, 5), (8, -32, 4), (47, 30, 3), (24, 16, 4))]
for t in (0.25, 0.45, 0.65):                           # shots from the ship towards the big ring
    traces.append(ring(-26 + t * 44, -13 + t * 25, 0.9, n=12))
for k in range(8):                                     # sparks: a ring just hit
    a = 2 * math.pi * k / 8 + 0.3
    traces.append([pt(-8 + 3.5 * math.cos(a), 34 + 3.5 * math.sin(a)), pt(-8 + 7 * math.cos(a), 34 + 7 * math.sin(a))])
for i in range(3):                                     # ships left
    traces.append([pt(*q) for q in rot(SHIP, 0, 30 + 8 * i, 44, 0.6)])
traces.append([pt(u, v) for u, v in ((-62, -40), (-40, -37), (-25, -40), (-5, -36), (15, -39), (35, -36), (62, -39))])
curve_obj("vector_game", traces, 0.3, M["trace"])
text("0420", pt(-24, 44), 3.4, M["trace"], depth=0.05)
glow = bpy.data.lights.new("phosphor_glow", "POINT")
glow.color, glow.energy, glow.shadow_soft_size = (0.35, 1.0, 0.45), 6000, 20
gl = bpy.data.objects.new("phosphor_glow", glow)
scene.collection.objects.link(gl)
gl.location = P(fy - 10)

grab("Vector game on the screen")

# ---------------------------------------------------------------- saddles, strap, HV cap


def saddle(y, r, name):
    z_cut = tz_
    o = box(X - r - 14, y - 3, BASE_H, X + r + 14, y + 3, z_cut - r * 0.15, M["acrylic"], bevel=0.8, name=name)
    c = cyl((X, y - 6, z_cut), (X, y + 6, z_cut), r + 2.0, None, verts=96)
    cut(o, c)
    o2 = box(X - r - 18, y - 8, BASE_H, X + r + 18, y + 8, BASE_H + 2.5, M["acrylic"], bevel=0.6)   # foot
    for side in (-1, 1):
        cyl((X + side * (r + 13), y, BASE_H + 2.5), (X + side * (r + 13), y, BASE_H + 4), 2.4, M["steel"])
    # felt lining
    arc = [(X + (r + 1.0) * math.cos(a), y, z_cut + (r + 1.0) * math.sin(a))
           for a in np.linspace(math.radians(200), math.radians(340), 40)]
    curve_obj(name + "_felt", [arc], 1.0, M["felt"])
    return o


front_hh = rect_at(FRONT_D)[1] if T14 else None        # D14-362: front_r is half the width there
front_r = rect_at(FRONT_D)[0] if T14 else FACE_R - (FACE_R - NECK_R) * max(0.0, FRONT_D - RIM_L) / FUNNEL_L   # on the funnel or the rim
if ACR:
    # 5 mm black saddles (tabs through the top plate), 2 mm felt in the cut-outs; an O-ring over
    # the funnel behind the front saddle, hooked on two M3 nylon screws through it
    stl("saddles", M["blackacr"])
    rear_y = fy + RIM_L + FUNNEL_L + REAR_D

    def band(name, pts, y, width, thick, material):
        """A flat band along a polyline in the x-z plane (pts: (x, z)), width along y, thickness
        outwards for a clockwise arc (seen with x right, z up)."""
        vs, fs = [], []
        for i, (x, z) in enumerate(pts):
            x0, z0 = pts[max(i - 1, 0)]
            x1, z1 = pts[min(i + 1, len(pts) - 1)]
            t = Vector((x1 - x0, 0, z1 - z0)).normalized()
            n = Vector((-t.z, 0, t.x))
            c = Vector((x, y, z))
            for sy, sn in ((-1, 0), (1, 0), (1, 1), (-1, 1)):
                vs.append(c + Vector((0, sy * width / 2, 0)) + sn * thick * n)
            if i:
                b0, b1 = 4 * (i - 1), 4 * i
                fs += [(b0 + k, b0 + (k + 1) % 4, b1 + (k + 1) % 4, b1 + k) for k in range(4)]
        k = 4 * (len(pts) - 1)
        fs += [(3, 2, 1, 0), (k, k + 1, k + 2, k + 3)]
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(v) for v in vs], [], fs)
        o = bpy.data.objects.new(name, me)
        scene.collection.objects.link(o)
        return done(o, material)

    if T14:                                        # felt, 2 mm, in the flat front cut-out: clockwise from its right end
        top_z = tz_ - front_hh * 0.15
        q_ = [(x, z) for x, z in rect_pts(rect_at(FRONT_D)) if z < top_z]
        q_ = sorted(q_, key=lambda p: -math.atan2(p[1] - tz_, p[0] - X))
        q_ = [(q_[0][0], top_z)] + q_ + [(q_[-1][0], top_z)]
        band("felt", q_, fy + FRONT_D, 6.0, 2.0, M["felt"])
    for y, r in ((fy + FRONT_D, front_r), (rear_y, NECK_R))[T14:]:   # felt, 2 mm, in the round cut-outs
        band("felt", [(X + r * math.cos(a), tz_ + r * math.sin(a)) for a in np.linspace(math.radians(-15), math.radians(-165), 40)],
             y, 6.0, 2.0, M["felt"])
    # O-ring posts: M3 x 20 nylon screws from the front (case: saddle_posts), a nut on the back face,
    # the O-ring (63 x 4 mm, DG7-74A 75 x 4, D13-621GH 130 x 4, D14-362 115 x 4, two strands side by side), a washer and a nut at the end
    yf, yb = fy + FRONT_D - 2.5, fy + FRONT_D + 2.5
    pz = tz_ - (front_hh or front_r) * 0.35
    yc = yb + 6.6                                  # between the strands
    for sx in (-1, 1):
        px = X + sx * (front_r + 7)
        cyl((px, yf - 2.6, pz), (px, yf, pz), 2.75, M["nylon"], verts=32)        # head
        cyl((px, yf, pz), (px, yf + 20, pz), 1.5, M["nylon"], verts=24)          # shaft
        cyl((px, yb, pz), (px, yb + 2.4, pz), 3.18, M["nylon"], verts=6)         # nut
        cyl((px, yb + 10.8, pz), (px, yb + 11.3, pz), 3.5, M["nylon"], verts=32)  # washer
        cyl((px, yb + 11.3, pz), (px, yb + 13.7, pz), 3.18, M["nylon"], verts=6)  # nut

    def tube_r(d):                                 # tube radius d mm behind the face
        return FACE_R - (FACE_R - NECK_R) * min(1.0, max(0.0, d - RIM_L) / FUNNEL_L)

    # The O-ring hooks over each post and wraps its outer side; both strands are tangent to the post
    # and to the funnel and lie side by side on it: the outer strand (A, nearer the saddle) on the
    # common tangent with the post and the tube on one side, the inner strand (B) on the one that
    # passes between them. Seen from the front, B stays inside A, so they don't cross.
    cord = 4.0
    pa = 1.5 + cord / 2                            # cord centre round the post
    C = Vector((X, tz_))

    def post_c(sx):
        return Vector((X + sx * (front_r + 7), pz))

    def normal(sx, cos_):
        """Angle of the tangent line's outward normal (pointing up and away from the tube's axis)."""
        dv = C - post_c(sx)
        return math.atan2(dv.y, dv.x) - sx * math.acos(cos_ / dv.length)

    def on(c, r, a):
        return c + r * Vector((math.cos(a), math.sin(a)))

    ya, yb2 = yc - cord / 2 - 0.1, yc + cord / 2 + 0.1
    ba, bb = tube_r(ya - fy) + cord / 2, tube_r(yb2 - fy) + cord / 2
    na = {sx: normal(sx, pa - ba) for sx in (-1, 1)}          # A: post point at na, tube point at na
    nb = {sx: normal(sx, -(pa + bb)) for sx in (-1, 1)}       # B: post point at nb + pi, tube point at nb

    if T14:                                        # round the rectangle: the tangents' normals found by search
        def reach(y, a):                           # how far the cord's centre line stands out in direction a
            u = Vector((math.cos(a), math.sin(a)))
            return max((Vector(p) - C).dot(u) for p in rect_pts(rect_at(y - fy), cord / 2))

        def tangent(y, sx, side):                  # side -1: outside the post, 1: between it and the tube
            f = lambda a: (post_c(sx) - C).dot(Vector((math.cos(a), math.sin(a)))) - side * pa - reach(y, a)
            up = math.pi / 2                       # f < 0 pointing up; the first change towards the post's side
            prev = up
            for i in range(1, 3000):
                a = up - sx * i * math.pi / 3000
                if f(a) > 0:
                    lo, hi = prev, a
                    for _ in range(40):
                        m_ = (lo + hi) / 2
                        lo, hi = (lo, m_) if f(m_) > 0 else (m_, hi)
                    return lo
                prev = a
            raise SystemExit("O-ring: no tangent")
        na = {sx: tangent(ya, sx, -1) for sx in (-1, 1)}
        nb = {sx: tangent(yb2, sx, 1) for sx in (-1, 1)}

    def strand(y, b, n, post_ang):
        if T14:                                    # over the top: the outline's points between the two tangents
            mid_ = [Vector(p) for p in rect_pts(rect_at(y - fy), cord / 2)]
            hw, hh, rc = rect_at(y - fy)
            keep = []
            for i, p in enumerate(mid_):           # each point's normal: 25 per corner, 90 degrees each
                a = math.radians(90 * (i // 25) + 90 * (i % 25) / 24)
                if n[1] <= a <= n[-1]:
                    keep.append(p)
            pts = [on(post_c(-1), pa, post_ang[-1])] + keep[::-1] + [on(post_c(1), pa, post_ang[1])]
            return [(p.x, y, p.y) for p in pts]
        pts = [on(post_c(-1), pa, post_ang[-1])]
        pts += [on(C, b, t) for t in np.linspace(n[-1], n[1], 60)]
        pts += [on(post_c(1), pa, post_ang[1])]
        return [(p.x, y, p.y) for p in pts]

    def wrap(sx, a0, a1, y0, y1, k=32):
        """Round the post from angle a0 to a1 (the outer side), y from y0 to y1, ends excluded."""
        return [(on(post_c(sx), pa, a0 + (a1 - a0) * i / k).x, y0 + (y1 - y0) * i / k,
                 on(post_c(sx), pa, a0 + (a1 - a0) * i / k).y) for i in range(1, k)]

    pb = {sx: nb[sx] + math.pi for sx in (-1, 1)}
    # right post: clockwise from A's point to B's; left post: counter-clockwise from B's to A's
    r_end = pb[1] - 2 * math.pi if pb[1] > na[1] else pb[1]
    l_start = pb[-1] + 2 * math.pi if pb[-1] < na[-1] else pb[-1]
    loop = strand(ya, ba, na, {-1: na[-1], 1: na[1]})
    loop += wrap(1, na[1], r_end, ya, yb2)
    loop += list(reversed(strand(yb2, bb, nb, pb)))
    loop += wrap(-1, l_start, na[-1], yb2, ya)
    length = sum((Vector(p) - Vector(q)).length for p, q in zip(loop, loop[1:] + loop[:1]))
    print("wrote check: O-ring's path %.0f mm along the cord's centre" % length)
    curve_obj("o_ring", [loop], cord / 2, M["rubber"], closed=True)
    grab("Saddles (black acrylic) and O-ring")
    if T14:                                        # optional: a group of its own, to switch off in the viewer
        mask = stl("mask", M["blackacr"])
        grab("Mask (optional, black acrylic)")
else:
    saddle(fy + FRONT_D, front_r, "front_saddle")
    saddle(y_neck + 30, NECK_R, "rear_saddle")
    # strap over the front saddle
    arc = [(X + (front_r + 1.4) * math.cos(a), fy + FRONT_D, tz_ + (front_r + 1.4) * math.sin(a)) for a in np.linspace(math.radians(-20), math.radians(200), 80)]
    curve_obj("strap", [arc], 0.8, M["alu"])
    for side in (-1, 1):
        a = math.radians(-20 if side > 0 else 200)
        p = Vector((X + (front_r + 1.4) * math.cos(a), fy + FRONT_D, tz_ + (front_r + 1.4) * math.sin(a)))
        cyl(p + Vector((0, -4, 0)), p + Vector((0, 4, 0)), 1.6, M["steel"])
    grab("Saddles and strap")
# clear cap over the socket end (the HV lives here)
cap_y0 = gy - 18
# as the case's CAP_Y1: just long enough for the socket and its wires, not the whole base
cap_y1 = min(BASE_Y1 - 4, max(gy + BASE_L + 20 + 30, GROMMET_XY[1] + 15)) if REAL_TB else BASE_Y1 - 4
if ACR:                                   # 3 mm box on eight connector cubes, screwed; edge trim in the neck hole
    stl("hv_cap", M["acrylic"])
    # clear M4 x 6 screws into the eight 10 mm connector cubes (the case's BRK, CAP_H): through the sides,
    # the front, the back and the lid, 5 mm from each corner edge
    ci, ax = CAP_X - 3, tz_ - BASE_H                       # the case's CAP_IN, CAP_AXIS
    cap_top = BASE_H + max(ax + CAP_HOLE / 2 + 6 + 3, ax + max(NECK_R, 26 if T13 else 22.5 if T14 else 21) + 8,
                           3 + 10 + ax + math.sqrt(max(0.0, (3 + CAP_HOLE / 2) ** 2 - (ci - 10) ** 2)))
    for z in (BASE_H + 5, cap_top - 3 - 5):
        for sx in (-1, 1):
            for y in (cap_y0 + 8, cap_y1 - 8):
                cyl((X + sx * CAP_X, y, z), (X + sx * (CAP_X + 2.4), y, z), 3.5, M["acrylic"], name="cap_screw")
            for y, d in ((cap_y0, -2.4), (cap_y1, 2.4)):
                cyl((X + sx * (ci - 5), y, z), (X + sx * (ci - 5), y + d, z), 3.5, M["acrylic"], name="cap_screw")
    for sx in (-1, 1):
        for y in (cap_y0 + 8, cap_y1 - 8):
            cyl((X + sx * (ci - 5), y, cap_top), (X + sx * (ci - 5), y, cap_top + 2.4), 3.5, M["acrylic"], name="cap_screw")
    trim = cyl((X, cap_y0 - 0.8, tz_), (X, cap_y0 + 3.8, tz_), CAP_HOLE / 2 + 0.2, M["rubber"], cap=False)
    shell(trim, 2.4)
else:
    hvcap = box(X - 30, cap_y0, BASE_H, X + 30, cap_y1, tz_ + 30, M["acrylic"], bevel=6.0, name="hv_cap")
    hvcap_in = box(X - 27, cap_y0 + 3, BASE_H - 1, X + 27, cap_y1 - 3, tz_ + 27, None, name="hv_cap_in")
    cut(hvcap, hvcap_in)
    neck_hole = cyl((X, cap_y0 - 2, tz_), (X, cap_y0 + 5, tz_), NECK_R + 1.5, None)
    cut(hvcap, neck_hole)
    cyl((X, cap_y0 - 0.5, tz_), (X, cap_y0 + 3.5, tz_), NECK_R + 2.5, M["rubber"], cap=False)
    for x in (X - 26, X + 26):
        for y in (cap_y0 + 5, cap_y1 - 5):
            cyl((x, y, BASE_H), (x, y, BASE_H + 4), 2.2, M["steel"])
# warning label on the cap's side
lab_x = X + CAP_X + 0.05
verts_tri = [(lab_x, cap_y0 + 30 + 9 * math.cos(math.radians(90 + k * 120)), tz_ + 4 + 9 * math.sin(math.radians(90 + k * 120))) for k in range(3)]
me = bpy.data.meshes.new("warn")
me.from_pydata(verts_tri, [], [(0, 1, 2)])
w = bpy.data.objects.new("warn", me)
scene.collection.objects.link(w)
w.data.materials.append(M["warn"])
s_ = w.modifiers.new("t", "SOLIDIFY")
s_.thickness = 0.3
text("!", (lab_x + 0.4, cap_y0 + 30, tz_ + 3), 8, M["black"], rot=(math.radians(90), 0, math.radians(90)), bold=True, depth=0.1)
text("HIGH VOLTAGE", (lab_x + 0.2, cap_y0 + 30, tz_ - 10), 3.4, M["silk"], rot=(math.radians(90), 0, math.radians(90)), bold=True, depth=0.1)

grab("HV cap")

# ---------------------------------------------------------------- cables between the boards
def header(board, ref):
    """Centre, long-axis direction and the plug box of a pin header, from its pads."""
    ps = [at(board, p) for p in CONN[board]["connectors"][ref]["pads"].values()]
    xs, ys = [p.x for p in ps], [p.y for p in ps]
    c = Vector(((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, BOARD_Z))
    axis = Vector((1, 0, 0)) if max(xs) - min(xs) > max(ys) - min(ys) else Vector((0, 1, 0))
    return c, axis, (min(xs) - 2.5, min(ys) - 2.5, max(xs) + 2.5, max(ys) + 2.5)


def plug(bb, z):
    box(bb[0], bb[1], z - 1.0, bb[2], bb[3], z + 4.0, M["plug"])


# controller J1 -> circle generator J2 (20-way ribbon)
a, ax_a, bb_a = header("controller", "J1")
b, ax_b, bb_b = header("circle-generator", "J2")
za = top("controller", a) + 1.0
zb = top("circle-generator", b) + 1.0
ribbon("ribbon_ctl_cg", [a + Vector((0, 0, za - a.z)), a + Vector((0, 0, za - a.z + 14)), b + Vector((0, 0, zb - b.z + 14)), b + Vector((0, 0, zb - b.z))], 20, ax_a, ax_b)
plug(bb_a, za)
plug(bb_b, zb)
# circle generator J6 (2x5 interface) -> tube board, the same signals as the BNCs
grab("Ribbon controller - circle generator (2x10)")
a, ax_a, bb_a = header("circle-generator", "J6")
za = top("circle-generator", a) + 1.0
if REAL_TB:
    b, ax_b, bb_b = header("tube-board", "J2")
    zb = top("tube-board", b) + 1.0
    b = b + Vector((0, 0, zb - b.z))
    ribbon("ribbon_cg_tb", [a + Vector((0, 0, za - a.z)), a + Vector((0, 0, za - a.z + 18)), b + Vector((0, 0, 22)), b], 10, ax_a, ax_b)
    plug(bb_b, zb)
else:
    b = Vector((tb_hdr.x, tb_hdr.y, s + 9.5))
    ribbon("ribbon_cg_tb", [a + Vector((0, 0, za - a.z)), a + Vector((0, 0, za - a.z + 18)), b + Vector((0, -20, 22)), b], 10, ax_a, tb_across)
plug(bb_a, za)
# power J2 -> circle generator J1 (5 wires in JST-XH housings)
grab("Ribbon circle generator - tube board (2x5)")
pa = [pad("power", "J2", str(k)) for k in range(1, 6)]
pb = [pad("circle-generator", "J1", str(k)) for k in range(1, 6)]
for k, (p, q) in enumerate(zip(pa, pb)):
    zp, zq = top("power", p, 1.5) + 0.5, top("circle-generator", q, 1.5) + 0.5
    m = M[("red", "black", "black", "black", "blue")[k]]
    curve_obj("pwr%d" % k, [(p + Vector((0, 0, zp - p.z)), p + Vector((0, 0, zp - p.z + 20)), q + Vector((0, 0, zq - q.z + 20)), q + Vector((0, 0, zq - q.z)))], 0.7, m, bezier=True)
for ps in (pa, pb):
    c = sum(ps, Vector()) / 5
    lo, hi = min(p.y for p in ps), max(p.y for p in ps)
    lx, hx = min(p.x for p in ps), max(p.x for p in ps)
    box(lx - 2.5, lo - 2.5, BOARD_Z + 1.6, hx + 2.5, hi + 2.5, BOARD_Z + 1.6 + 9.5, M["jst"])
# encoder -> controller J2 (4 wires)
grab("Power cable (JST XH)")
for k, pin in enumerate(("A", "B", "S2", "C")):     # A, B, switch, GND (C and the switch's other pin)
    p = pad("controller", "J2", str(k + 1))
    zp = top("controller", p, 1.5) + 0.5
    e = enc + Vector((ENC_PINS[pin][0], WALL + 9.8, ENC_PINS[pin][1]))
    curve_obj("enc%d" % k, [(e, e + Vector((0, 12, 0)), p + Vector((0, 0, zp - p.z + 20)), p + Vector((0, 0, zp - p.z)))], 0.55,
              M[("yellow", "green", "white", "black")[k]], bezier=True)

grab("Encoder cable")
if REAL_TB and "J7" in CONN["tube-board"]["connectors"]:      # tube board J7 -> controller J3 (GND, 3.3 V, SDA, SCL), along the left
    for k, m in enumerate(("black", "red", "blue", "yellow")):
        p, q = pad("controller", "J3", str(k + 1)), pad("tube-board", "J7", str(k + 1))
        zp, zq = top("controller", p, 1.5) + 0.5, top("tube-board", q, 1.5) + 0.5
        curve_obj("i2c%d" % k, [(p + Vector((0, 0, zp - p.z)), p + Vector((0, 60, 20)), q + Vector((0, -60, 24)), q + Vector((0, 0, zq - q.z)))],
                  0.55, M[m], bezier=True)
    grab("I2C cable controller - tube board (brightness)")

if "sid" in PLACE:
    # controller J4 -> SID board J1 (16-way ribbon, pin 1 to pin 1)
    a, ax_a, bb_a = header("controller", "J4")
    b, ax_b, bb_b = header("sid", "J1")
    za, zb = top("controller", a) + 1.0, top("sid", b) + 1.0
    ribbon("ribbon_ctl_sid", [a + Vector((0, 0, za - a.z)), a + Vector((0, 0, za - a.z + 16)), b + Vector((0, 0, zb - b.z + 16)), b + Vector((0, 0, zb - b.z))], 16, ax_a, ax_b)
    plug(bb_a, za)
    plug(bb_b, zb)
    grab("Ribbon controller - SID board (2x8)")
    # +5 V and GND: soldered under the power board's J2 pins 1 and 2, to the SID board's J2 (JST XH)
    for k, m in ((1, "red"), (2, "black")):
        p, q = pad("power", "J2", str(k)), pad("sid", "J2", str(k))
        zq = top("sid", q, 1.5) + 0.5
        u = Vector((p.x, p.y, BOARD_Z - 0.6))
        t = q + Vector((0, 0, zq - q.z))
        h = Vector((t.x - u.x, t.y - u.y, 0)).normalized()
        mid = (u + t) / 2 + Vector((0, 0, 34 - (u.z + t.z) / 2))      # over the SID chip in its socket
        curve_obj("sid5v%d" % k, [(u, u + Vector((-8, -10, 0)), mid - h * 25, mid),
                                  (mid, mid + h * 25, t + Vector((0, 0, 22)), t)], 0.6, M[m], bezier=True)
    ps = [pad("sid", "J2", n) for n in ("1", "2")]
    box(min(p.x for p in ps) - 2.5, min(p.y for p in ps) - 2.5, BOARD_Z + 1.6, max(p.x for p in ps) + 2.5, max(p.y for p in ps) + 2.5, BOARD_Z + 1.6 + 9.5, M["jst"])
    grab("SID power (from under the power board's J2)")
    # speaker: under the top plate in the left rear corner, cone up, magnet down
    # Visaton FRWS 4 ND: 41 mm square black frame with a 39 mm opening, rubber surround, black cone,
    # 22 mm magnet 21 mm deep, 4 M3 on 32.2 mm (screw heads go with the top plate in the inside view)
    sx, sy, sd = SPEAKER
    zt = BASE_H - 3.0                                   # underside of the plate
    frame = box(sx - 20.5, sy - 20.5, zt - 1.5, sx + 20.5, sy + 20.5, zt, M["plug"], bevel=0.8, name="speaker_frame")
    cut(frame, cyl((sx, sy, zt + 1), (sx, sy, zt - 3), 19.5, None, name="speaker_opening"))
    cyl((sx, sy, zt - 0.6), (sx, sy, zt - 12.0), 19.0, M["plug"], r2=12.5, cap=False, name="speaker_basket")
    curve_obj("speaker_surround", [[Vector((sx + 18.2 * math.cos(t), sy + 18.2 * math.sin(t), zt - 1.6))
                                    for t in (i * 2 * math.pi / 64 for i in range(64))]], 1.1, M["rubber"], closed=True)
    cyl((sx, sy, zt - 1.8), (sx, sy, zt - 7.5), 17.0, M["rubber"], r2=6.5, cap=False, name="speaker_cone")
    cyl((sx, sy, zt - 4.6), (sx, sy, zt - 5.6), 6.6, M["plug"], name="speaker_dustcap")
    cyl((sx, sy, zt - 12.0), (sx, sy, zt - 21.0), 11.0, M["steel"], name="speaker_magnet")
    for ex in (-16.1, 16.1):                            # M3 x 10 from above, nuts under the frame
        for ey in (-16.1, 16.1):
            plate_screws.append(cyl((sx + ex, sy + ey, BASE_H), (sx + ex, sy + ey, BASE_H + 1.65), 2.85, M["steel"]))
            cyl((sx + ex, sy + ey, zt - 1.5), (sx + ex, sy + ey, zt - 3.9), 3.1, M["steel"], verts=6)
    grab("Speaker (Visaton FRWS 4 ND, 8 ohm, under the top plate)")
    # twisted pair from the SID board's J4, back to the speaker behind it
    q = [pad("sid", "J4", n) for n in ("1", "2")]
    for k, (pq, m) in enumerate(zip(q, ("red", "black"))):
        zq = top("sid", pq, 1.5) + 0.5
        e = Vector((sx + 8 + 2 * k, sy - 8, zt - 12))
        curve_obj("spk%d" % k, [(pq + Vector((0, 0, zq - pq.z)), pq + Vector((0, 0, zq - pq.z + 25)), e + Vector((10, -25, 4)), e)], 0.45, M[m], bezier=True)
    box(min(p.x for p in q) - 2.5, min(p.y for p in q) - 2.5, BOARD_Z + 1.6, max(p.x for p in q) + 2.5, max(p.y for p in q) + 2.5, BOARD_Z + 1.6 + 9.5, M["jst"])
    grab("Speaker cable")

# ---------------------------------------------------------------- Bluetooth gamepad (not wired)
# as in the system model: on the table in front of the case, turned a little towards the viewer
M["pad"] = mat("gamepad", (0.13, 0.13, 0.15), rough=0.45)
M["dpad"] = mat("dpad", (0.05, 0.05, 0.06), rough=0.4)
M["btn_a"] = mat("button_a", (0.75, 0.08, 0.06), rough=0.3)
M["btn_b"] = mat("button_b", (0.08, 0.2, 0.75), rough=0.3)
GX, GY, GR = 36.0, -2.0, 22.0                          # grip centres (x = +-GX) and radius
box(-GX, -22, 0, GX, 22, 14, M["pad"], bevel=6, name="pad_body")
for gx in (-GX, GX):
    cyl((gx, GY, 0.5), (gx, GY, 13.5), GR, M["pad"], name="pad_grip")
box(-GX - 12, GY - 4, 14, -GX + 12, GY + 4, 17, M["dpad"], bevel=0.8, name="dpad_h")      # cross centred on the left grip
box(-GX - 4, GY - 12, 14, -GX + 4, GY + 12, 17, M["dpad"], bevel=0.8, name="dpad_v")
cyl((GX - 5.5, GY - 5.5, 13), (GX - 5.5, GY - 5.5, 17), 5.0, M["btn_a"], name="button_a")  # A and B centred on the right grip
cyl((GX + 5.5, GY + 5.5, 13), (GX + 5.5, GY + 5.5, 17), 5.0, M["btn_b"], name="button_b")
cyl((0, 12, 14), (0, 12, 14.6), 1.6, M["led"], verts=16, name="pad_led")
grab("Bluetooth gamepad")
pad_group = GROUPS[-1]
pad_group.location = PAD_AT
pad_group.rotation_euler = (0, 0, math.radians(PAD_TURN))
bpy.context.view_layer.update()

# ---------------------------------------------------------------- GLB (GLB=1): the model for the viewer
if os.environ.get("GLB"):
    # modifiers (booleans, bevels, shells), curves and text become plain meshes, then the
    # boolean cutters and the floor go
    bpy.ops.object.select_all(action="DESELECT")
    for o in scene.objects:
        if o.type in ("MESH", "CURVE", "FONT") and o not in CUTTERS:
            o.select_set(True)
    bpy.context.view_layer.objects.active = next(o for o in scene.objects if o.select_get())
    bpy.ops.object.convert(target="MESH")
    for o in CUTTERS + [floor]:
        bpy.data.objects.remove(o)
    # the viewer's three.js draws glTF transmission as opaque white: see-through by alpha instead
    for m in bpy.data.materials:
        p = m.node_tree.nodes.get("Principled BSDF") if m.use_nodes else None
        if p is not None and p.inputs["Transmission Weight"].default_value > 0:
            p.inputs["Transmission Weight"].default_value = 0.0
            p.inputs["Alpha"].default_value = 0.35 if m.name == "mica" else 0.16
            p.inputs["Roughness"].default_value = 0.1
            for attr, val in (("surface_render_method", "BLENDED"), ("blend_method", "BLEND")):
                try:
                    setattr(m, attr, val)
                except Exception:
                    pass
    case_only = bool(os.environ.get("CASE_ONLY"))
    if case_only:                                   # only the case: drop every other group
        drop = [g for g in GROUPS if g.get("viewer_set") != "case"]
        GROUPS[:] = [g for g in GROUPS if g not in drop]
        for g in drop:
            for o in list(g.children_recursive) + [g]:
                bpy.data.objects.remove(o)
    name = V["out"] + ("-only" if case_only else "")
    root = bpy.data.objects.new("arcade_scope_clock_" + name.replace("-", "_").replace("/", "_"), None)
    scene.collection.objects.link(root)
    for g in GROUPS:
        g.parent = root
    root.scale = (0.001, 0.001, 0.001)              # glTF works in metres
    out = os.path.join(OUTDIR, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=out, export_format="GLB", export_apply=True, export_yup=True,
                              export_extras=True, export_draco_mesh_compression_enable=True,
                              export_draco_mesh_compression_level=6, export_draco_position_quantization=16,
                              export_draco_normal_quantization=10)
    print("wrote", out)
    sys.exit(0)

# ---------------------------------------------------------------- lights, cameras, render
target = Vector((0, 70, 60))


def area(name, loc, energy, size, color=(1, 1, 1)):
    l = bpy.data.lights.new(name, "AREA")
    l.size, l.energy, l.color = size, energy, color
    o = bpy.data.objects.new(name, l)
    scene.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (target - Vector(loc)).to_track_quat("-Z", "Y").to_euler()


area("key", (-450, -500, 650), 3.2e6, 500)
area("fill", (600, -300, 300), 9e5, 600, (0.85, 0.9, 1.0))
area("rim", (150, 700, 450), 1.6e6, 400)
w = bpy.data.worlds.new("w")
scene.world = w
w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.75, 0.76, 0.78, 1)
w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25

scene.render.engine = "CYCLES"
prefs = bpy.context.preferences.addons["cycles"].preferences
try:
    prefs.compute_device_type = "METAL"
    prefs.get_devices()
    for d in prefs.devices:
        d.use = True
    scene.cycles.device = "GPU"
except Exception:
    pass
scene.cycles.samples = int(os.environ.get("SAMPLES", "256"))
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 16
scene.cycles.transmission_bounces = 16
scene.cycles.transparent_max_bounces = 16
scene.render.resolution_x, scene.render.resolution_y = 2000, 1300
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"


def shoot(fname, loc, look_at, lens, hide=()):
    cam = bpy.data.cameras.new(fname)
    cam.lens, cam.clip_end = lens, 20000
    cam.dof.use_dof = True
    cam.dof.aperture_fstop = 11
    co = bpy.data.objects.new(fname, cam)
    scene.collection.objects.link(co)
    co.location = loc
    co.rotation_euler = (Vector(look_at) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    cam.dof.focus_distance = (Vector(look_at) - Vector(loc)).length
    scene.camera = co
    for o in hide:
        o.hide_render = True
    scene.render.filepath = os.path.join(OUTDIR, fname + ".png")
    bpy.ops.render.render(write_still=True)
    for o in hide:
        o.hide_render = False
    print("wrote", scene.render.filepath)


def shoot_both(fname, loc, look_at, lens, hide=()):
    """The D14-362: each picture with its optional mask and without (<name>-no-mask); MASK=with|without for one."""
    which = os.environ.get("MASK", "both") if T14 else "with"
    if which != "without":
        shoot(fname, loc, look_at, lens, hide)
    if which != "with":
        shoot(fname + "-no-mask", loc, look_at, lens, list(hide) + [mask])


only = os.environ.get("VIEW", "")
if only in ("", "front"):
    shoot_both(V["out"], *V["front"])
if os.environ.get("CAM"):            # CAM="x,y,z,tx,ty,tz,lens": one picture from there, <out>-cam.png (for checks)
    c = [float(v) for v in os.environ["CAM"].split(",")]
    shoot(V["out"] + "-cam", c[0:3], c[3:6], c[6])
    sys.exit(0)
if "right" in V and only in ("", "right"):
    shoot_both(V["out"] + "-right", *V["right"])
if only in ("", "inside"):
    shoot_both(V["out"] + "-inside", *V["inside"], hide=[plate] + plate_screws + list(pad_group.children))   # the pad would only show its edge

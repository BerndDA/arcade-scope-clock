"""The Arcade Scope Clock as one 3D scene (Blender): the three boards, the cables between
them and an oscilloscope in XY mode showing the clock.

    hardware/tools/render_system.sh            (exports the inputs, then runs this in Blender)

Inputs in the work folder given after `--`: conn.json (connectors_json.py: board sizes and
connector pads) and <board>.glb (KiCad 3D export, origin at the board's lower-left corner).
Modes: "glb" writes the scene as a glTF model (for hardware/pcb-viewer.html), "png" renders
a quick preview still.

Scene units are mm, x right, y away from the viewer, z up. The boards lie side by side:
controller left, power board behind it, circle generator in the middle, the scope behind
them. Cable ends follow the connector pads; connector heights and the BNC barrels are read
from the KiCad models. The scope is a generic stand-in (no real model or brand).
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

args = sys.argv[sys.argv.index("--") + 1:]
WORK, OUT = args[0], args[1]
MODE = args[2] if len(args) > 2 else "glb"
CONN = json.load(open(os.path.join(WORK, "conn.json")))

# board placement: lower-left corner in scene mm
PLACE = {"circle-generator": (0.0, 0.0), "controller": (-97.0, 3.0), "power": (-97.0, 80.0)}
SCOPE_X0, SCOPE_X1, SCOPE_Y0, SCOPE_DEPTH, SCOPE_H = 10.0, 350.0, 165.0, 200.0, 190.0
FEET = 10.0
SCOPE_INPUTS = {"J3": (240.0, "X  CH1"), "J4": (280.0, "Y  CH2"), "J5": (320.0, "Z IN")}
INPUT_Z = FEET + 32.0

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


# ---------------------------------------------------------------- helpers
def mat(name, color, metal=0.0, rough=0.5, emit=None, strength=1.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if emit:
        p.inputs["Emission Color"].default_value = (*emit, 1)
        p.inputs["Emission Strength"].default_value = strength
    return m


M = {
    "scope": mat("scope_case", (0.72, 0.71, 0.67), rough=0.6),
    "panel": mat("scope_panel", (0.16, 0.17, 0.18), rough=0.5),
    "bezel": mat("bezel", (0.03, 0.03, 0.03), rough=0.4),
    "screen": mat("screen", (0.01, 0.03, 0.02), rough=0.15),
    "grat": mat("graticule", (0.05, 0.16, 0.09), emit=(0.05, 0.25, 0.12), strength=0.6),
    "trace": mat("trace", (0.3, 1.0, 0.45), emit=(0.3, 1.0, 0.45), strength=4.0),
    "knob": mat("knob", (0.08, 0.08, 0.09), rough=0.35),
    "cap": mat("knob_cap", (0.55, 0.56, 0.58), metal=0.8, rough=0.3),
    "metal": mat("nickel", (0.8, 0.8, 0.78), metal=1.0, rough=0.25),
    "label": mat("label", (0.92, 0.92, 0.9), rough=0.6),
    "rubber": mat("rubber", (0.03, 0.03, 0.035), rough=0.6),
    "ribbon": mat("ribbon", (0.62, 0.63, 0.66), rough=0.55),
    "stripe": mat("ribbon_stripe", (0.75, 0.05, 0.05), rough=0.55),
    "plug": mat("plug", (0.1, 0.1, 0.11), rough=0.45),
    "jst": mat("jst_housing", (0.93, 0.92, 0.86), rough=0.5),
    "red": mat("wire_red", (0.8, 0.05, 0.04), rough=0.45),
    "black": mat("wire_black", (0.04, 0.04, 0.04), rough=0.45),
    "orange": mat("wire_orange", (0.95, 0.42, 0.04), rough=0.45),
    "blue": mat("wire_blue", (0.05, 0.2, 0.8), rough=0.45),
    "led": mat("power_led", (0.2, 1.0, 0.3), emit=(0.2, 1.0, 0.3), strength=3.0),
}


def link(o, parent):
    if o.name not in scene.collection.objects and not o.users_collection:
        scene.collection.objects.link(o)
    o.parent = parent
    return o


def group(name, parent=None):
    o = bpy.data.objects.new(name, None)
    scene.collection.objects.link(o)
    o.parent = parent
    return o


def box(name, x0, y0, z0, x1, y1, z1, material, parent, bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    o = bpy.context.object
    o.name = name
    o.scale = (abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))
    bpy.ops.object.transform_apply(scale=True)
    if bevel:
        b = o.modifiers.new("bevel", "BEVEL")
        b.width = bevel
        b.segments = 3
    o.data.materials.append(material)
    o.parent = parent
    return o


def cyl(name, p0, p1, r, material, parent, verts=32):
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=d.length, location=(p0 + p1) / 2)
    o = bpy.context.object
    o.name = name
    o.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
    bpy.ops.object.shade_smooth()
    o.data.materials.append(material)
    o.parent = parent
    return o


def tube(name, pts, r, material, parent):
    """A round cable along one cubic Bezier segment (start, handle, handle, end), as a mesh."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = r
    cu.bevel_resolution = 3
    cu.resolution_u = 24
    cu.use_fill_caps = True
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(1)
    a, b = sp.bezier_points
    a.co, a.handle_right, b.handle_left, b.co = [Vector(p) for p in pts]
    a.handle_left = a.co - (a.handle_right - a.co)
    b.handle_right = b.co + (b.co - b.handle_left)
    o = bpy.data.objects.new(name, cu)
    scene.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    for s in bpy.context.selected_objects:
        s.select_set(False)
    o.select_set(True)
    bpy.ops.object.convert(target="MESH")
    o = bpy.context.object
    o.data.materials.append(material)
    bpy.ops.object.shade_smooth()
    o.parent = parent
    return o


def bezier(pts, t):
    p0, p1, p2, p3 = [Vector(p) for p in pts]
    u = 1 - t
    return u ** 3 * p0 + 3 * u * u * t * p1 + 3 * u * t * t * p2 + t ** 3 * p3


def strip(name, pts, width, thick, across, twist, material, parent, offset=0.0, n=96):
    """A flat strip (ribbon cable) along a Bezier path. `across` is the width direction at the
    start; it turns by `twist` radians about the path on the way. `offset` shifts the strip
    sideways (the red stripe on wire 1)."""
    verts, faces = [], []
    for i in range(n + 1):
        t = i / n
        c = bezier(pts, t)
        tan = (bezier(pts, min(t + 1e-3, 1)) - bezier(pts, max(t - 1e-3, 0))).normalized()
        a0 = (across - across.dot(tan) * tan).normalized()
        th = twist * t
        a = (math.cos(th) * a0 + math.sin(th) * tan.cross(a0)).normalized()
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
    me.update()
    o = bpy.data.objects.new(name, me)
    scene.collection.objects.link(o)
    o.data.materials.append(material)
    o.parent = parent
    return o


FONT = "/System/Library/Fonts/Supplemental/Arial.ttf"


def text(name, body, x, y, z, size, material, parent, face="front", depth=0.2, bold=False):
    """Raised text as a mesh; face "front" reads from -y (the scope panel)."""
    bpy.ops.object.text_add(location=(x, y, z))
    o = bpy.context.object
    o.name = name
    o.data.body = body
    o.data.size = size
    o.data.align_x = "CENTER"
    o.data.align_y = "CENTER"
    o.data.extrude = depth
    o.data.resolution_u = 4
    f = FONT.replace("Arial.ttf", "Arial Bold.ttf") if bold else FONT
    if os.path.exists(f):
        o.data.font = bpy.data.fonts.load(f, check_existing=True)
    if face == "front":
        o.rotation_euler = (math.pi / 2, 0, 0)
    bpy.ops.object.convert(target="MESH")
    o.data.materials.append(material)
    o.parent = parent
    return o


root = group("arcade_scope_clock")

# ---------------------------------------------------------------- boards (KiCad models)
boards = {}
for name, (wx, wy) in PLACE.items():
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=os.path.join(WORK, name + ".glb"), merge_vertices=True)
    parts = [o for o in bpy.data.objects if o not in before]
    # As in matter_bridge's render_case.py: silkscreen opaque white, solder mask darker and
    # denser, so tracks and pours still show a little through it
    for m in {s.material for o in parts for s in getattr(o, "material_slots", []) if s.material}:
        p = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None) if m.use_nodes else None
        if p is None or p.inputs["Alpha"].is_linked:
            continue
        r, g, b, _ = p.inputs["Base Color"].default_value
        if p.inputs["Alpha"].default_value >= 1.0:
            # the FR4 body (KiCad's pale olive) shows through the mask where both meet: same green
            if abs(r - 0.42) < 0.04 and abs(g - 0.45) < 0.04 and abs(b - 0.29) < 0.04:
                p.inputs["Base Color"].default_value = (0.01, 0.05, 0.02, 1.0)   # dark: copper stands out
            continue
        if min(r, g, b) > 0.9:
            p.inputs["Alpha"].default_value = 1.0
            p.inputs["Roughness"].default_value = 0.7
        elif g > r and g > b:
            p.inputs["Base Color"].default_value = (0.004, 0.05, 0.016, 1.0)
            # see-through in the GLB, so the copper shows; EEVEE (png preview) sorts it badly: opaque there
            p.inputs["Alpha"].default_value = 0.62 if MODE == "glb" else 1.0
            p.inputs["Roughness"].default_value = 0.55       # less glare from above
    # the board layers (copper of both sides, mask, silkscreen) are the big meshes, with many
    # coplanar triangles: merging those keeps every outline (parts' models are far smaller)
    for o in parts:
        if o.type == "MESH" and len(o.data.vertices) > 20000:
            d = o.modifiers.new("planar", "DECIMATE")
            d.decimate_type = "DISSOLVE"
            d.angle_limit = math.radians(1)
    g = group(name.replace("-", "_"), root)
    holder = group(name.replace("-", "_") + "_board", g)
    for o in parts:
        if o.parent is None:
            o.parent = holder
    holder.scale = (1000, 1000, 1000)
    holder.location = (wx, wy, 0)
    boards[name] = {"group": g, "parts": parts}
bpy.context.view_layer.update()

# all vertices of each board in scene coordinates, for connector heights and BNC barrels
for name, b in boards.items():
    chunks = []
    for o in b["parts"]:
        if o.type != "MESH" or not len(o.data.vertices):
            continue
        co = np.empty(len(o.data.vertices) * 3)
        o.data.vertices.foreach_get("co", co)
        co = co.reshape(-1, 3)
        mw = np.array(o.matrix_world)
        chunks.append(co @ mw[:3, :3].T + mw[:3, 3])
    b["verts"] = np.vstack(chunks)


def pad(board, ref, num):
    """Pad position in scene coordinates (x, y)."""
    wx, wy = PLACE[board]
    px, py = CONN[board]["connectors"][ref]["pads"][num]
    return Vector((wx + px, wy + CONN[board]["h"] - py, 0))


def pads(board, ref):
    ps = CONN[board]["connectors"][ref]["pads"]
    return [pad(board, ref, n) for n in sorted(ps, key=lambda k: (len(k), k))]


def region(board, x0, x1, y0, y1):
    v = boards[board]["verts"]
    return v[(v[:, 0] >= x0) & (v[:, 0] <= x1) & (v[:, 1] >= y0) & (v[:, 1] <= y1)]


def top_of(board, ref, margin=1.5):
    ps = pads(board, ref)
    xs, ys = [p.x for p in ps], [p.y for p in ps]
    return float(region(board, min(xs) - margin, max(xs) + margin, min(ys) - margin, max(ys) + margin)[:, 2].max())


cables = group("cables", root)

# ---------------------------------------------------------------- ribbon: controller J1 -> generator J2
def idc_end(board, ref):
    ps = pads(board, ref)
    odd = [p for i, p in enumerate(ps) if i % 2 == 0]       # pins 1, 3, 5 ...
    center = sum(ps, Vector()) / len(ps)
    row = (odd[-1] - odd[0]).normalized()                   # from pin 1 along the row
    length = (odd[-1] - odd[0]).length + 2.54 + 5.0
    top = top_of(board, ref)
    return center, row, length, top


ribbon = group("ribbon_cable", cables)
ends = []
for board, ref in (("controller", "J1"), ("circle-generator", "J2")):
    c, row, length, top = idc_end(board, ref)
    across = Vector((-row.y, row.x, 0))
    plug_z0, plug_z1 = top - 3.0, top + 6.0
    o = box(f"idc_plug_{board}", -length / 2, -3.3, plug_z0, length / 2, 3.3, plug_z1, M["plug"], ribbon, bevel=0.4)
    o.matrix_world = Matrix.Translation((c.x, c.y, 0)) @ row.to_track_quat("X", "Z").to_matrix().to_4x4()
    ends.append((Vector((c.x, c.y, plug_z1)), row))
(s, row_s), (e, row_e) = ends
rise = 32.0
path = (s, s + Vector((0, 0, rise)), e + Vector((0, 0, rise)), e)
# wire 1 (red stripe) sits at pin 1 on both plugs: the cable turns by the angle between the rows
twist = math.atan2(row_s.cross(row_e).z, row_s.dot(row_e))
strip("ribbon", path, 25.4, 0.9, -row_s, twist, M["ribbon"], ribbon)
strip("ribbon_wire1", path, 1.27, 0.95, -row_s, twist, M["stripe"], ribbon, offset=12.7 - 0.635)

# ---------------------------------------------------------------- power: JST XH 5 wires
power_cable = group("power_cable", cables)
WIRE_COLORS = ["red", "black", "orange", "black", "blue"]      # +5V, GND, +15V, GND, -15V
starts = pads("power", "J2")
stops = pads("circle-generator", "J1")
for board, ref, ps in (("power", "J2", starts), ("circle-generator", "J1", stops)):
    top = top_of(board, ref)
    row = (ps[-1] - ps[0]).normalized()
    c = sum(ps, Vector()) / len(ps)
    o = box(f"xh_plug_{board}", -8.0, -2.9, top - 2.5, 8.0, 2.9, top + 3.5, M["jst"], power_cable, bevel=0.3)
    o.matrix_world = Matrix.Translation((c.x, c.y, 0)) @ row.to_track_quat("X", "Z").to_matrix().to_4x4()
    for p in ps:
        p.z = top + 3.5
for i, (a, b) in enumerate(zip(starts, stops)):
    tube(f"wire{i + 1}", (a, a + Vector((0, 0, 28)), b + Vector((0, 0, 28)), b), 0.8, M[WIRE_COLORS[i]], power_cable)

# ---------------------------------------------------------------- USB-C into the power board
usb = group("usb_cable", cables)
# KiCad has no 3D model for the HRO TYPE-C-31-M-12: a stand-in shell (8.94 x 3.26 mm, its
# mouth 1 mm past the board edge), then the plug in it
usb_pads = pads("power", "J1")
yc = sum(p.y for p in usb_pads) / len(usb_pads)
mouth, zc = PLACE["power"][0] - 1.0, 1.6 + 1.63
box("usb_c_receptacle", mouth, yc - 4.47, 1.6, mouth + 7.35, yc + 4.47, 1.6 + 3.26, M["metal"], boards["power"]["group"], bevel=0.8)
box("usb_c_plug", mouth - 21, yc - 6.1, zc - 3.2, mouth - 0.6, yc + 6.1, zc + 3.2, M["plug"], usb, bevel=1.2)
p0 = Vector((mouth - 21, yc, zc))
tube("usb_c_cable", (p0, p0 + Vector((-45, 0, 0)), Vector((-260, yc + 60, 2)), Vector((-300, yc + 90, 2))), 2.0, M["rubber"], usb)

# ---------------------------------------------------------------- oscilloscope
scope = group("oscilloscope", root)
X0, X1, Y0, Y1, Z1 = SCOPE_X0, SCOPE_X1, SCOPE_Y0, SCOPE_Y0 + SCOPE_DEPTH, FEET + SCOPE_H
box("case", X0, Y0, FEET, X1, Y1, Z1, M["scope"], scope, bevel=4.0)
box("front_panel", X0 + 4, Y0 - 1.2, FEET + 4, X1 - 4, Y0 + 1, Z1 - 4, M["panel"], scope, bevel=1.0)
for fx in (X0 + 25, X1 - 25):
    for fy in (Y0 + 25, Y1 - 25):
        box("foot", fx - 12, fy - 8, 0, fx + 12, fy + 8, FEET, M["rubber"], scope, bevel=1.5)
# handle along the top
for hx in (X0 + 60, X1 - 60):
    box("handle_post", hx - 6, Y0 + 40, Z1, hx + 6, Y0 + 60, Z1 + 18, M["panel"], scope, bevel=2)
box("handle_bar", X0 + 54, Y0 + 44, Z1 + 12, X1 - 54, Y0 + 56, Z1 + 22, M["panel"], scope, bevel=3)

# screen: 10 x 8 divisions of 12 mm, clock trace on it
SW, SH = 120.0, 96.0
scx, scz = X0 + 105, FEET + 110
yf = Y0 - 1.2
box("bezel", scx - SW / 2 - 10, yf - 5, scz - SH / 2 - 10, scx + SW / 2 + 10, yf, scz + SH / 2 + 10, M["bezel"], scope, bevel=2.5)
box("screen", scx - SW / 2, yf - 5.6, scz - SH / 2, scx + SW / 2, yf - 4.6, scz + SH / 2, M["screen"], scope, bevel=1.5)
ys = yf - 5.7
for i in range(11):
    x = scx - SW / 2 + i * SW / 10
    box("grat_v", x - 0.2, ys - 0.1, scz - SH / 2, x + 0.2, ys, scz + SH / 2, M["grat"], scope)
for i in range(9):
    z = scz - SH / 2 + i * SH / 8
    box("grat_h", scx - SW / 2, ys - 0.1, z - 0.2, scx + SW / 2, ys, z + 0.2, M["grat"], scope)
text("clock_trace", "12:34", scx, ys - 0.3, scz - 2, 30, M["trace"], scope, depth=0.1)
# a ring around the digits, drawn like the circle generator would: one orbit
ring = bpy.data.curves.new("ring", "CURVE")
ring.dimensions = "3D"
ring.bevel_depth = 0.45
ring.resolution_u = 64
sp = ring.splines.new("POLY")
sp.points.add(127)
for i, pt in enumerate(sp.points):
    a = 2 * math.pi * i / 128
    pt.co = (scx + 50 * math.cos(a), ys - 0.3, scz + 40 * math.sin(a), 1)
sp.use_cyclic_u = True
ro = bpy.data.objects.new("orbit_trace", ring)
scene.collection.objects.link(ro)
for s in bpy.context.selected_objects:
    s.select_set(False)
bpy.context.view_layer.objects.active = ro
ro.select_set(True)
bpy.ops.object.convert(target="MESH")
ro = bpy.context.object
ro.data.materials.append(M["trace"])
ro.parent = scope

# controls: knobs right of the screen, inputs below them, power switch and LED left
yk = Y0 - 1.2
for row_z, r, xs in ((FEET + 150, 9.0, (205, 245, 285, 325)), (FEET + 110, 7.0, (205, 245, 285, 325)),
                     (FEET + 75, 5.5, (205, 235, 265, 295, 325))):
    for x in xs:
        cyl("knob", (X0 + x - 10, yk, row_z), (X0 + x - 10, yk - 12, row_z), r, M["knob"], scope)
        cyl("knob_cap", (X0 + x - 10, yk - 12, row_z), (X0 + x - 10, yk - 12.6, row_z), r * 0.55, M["cap"], scope)
inputs = {}
for ref, (x, label) in SCOPE_INPUTS.items():
    cyl("bnc_in", (x, yk, INPUT_Z), (x, yk - 9, INPUT_Z), 5.0, M["metal"], scope)
    text("input_label", label, x, yk - 0.2, INPUT_Z + 11, 4.2, M["label"], scope)
    inputs[ref] = Vector((x, yk - 9, INPUT_Z))
text("mode_label", "X-Y", X0 + 285, yk - 0.2, FEET + 92, 4.2, M["label"], scope)
box("power_switch", X0 + 18, yk - 6, FEET + 22, X0 + 38, yk, FEET + 34, M["knob"], scope, bevel=1)
cyl("power_led", (X0 + 50, yk, FEET + 28), (X0 + 50, yk - 1.5, FEET + 28), 2.0, M["led"], scope, verts=16)

# ---------------------------------------------------------------- coax: BNC X, Y, Z -> scope
coax = group("coax_cables", cables)
for ref, end in inputs.items():
    y = pad("circle-generator", ref, "1").y
    v = region("circle-generator", 141, 200, y - 7, y + 7)
    tip = float(v[:, 0].max())
    zc = float((v[:, 2].min() + v[:, 2].max()) / 2)
    yb = float((v[:, 1].min() + v[:, 1].max()) / 2)
    cyl("bnc_plug", (tip - 9, yb, zc), (tip + 12, yb, zc), 6.6, M["metal"], coax)
    cyl("strain_relief", (tip + 12, yb, zc), (tip + 26, yb, zc), 3.8, M["rubber"], coax)
    cyl("bnc_plug", (end.x, end.y + 3, end.z), (end.x, end.y - 18, end.z), 6.6, M["metal"], coax)
    cyl("strain_relief", (end.x, end.y - 18, end.z), (end.x, end.y - 32, end.z), 3.8, M["rubber"], coax)
    a = Vector((tip + 26, yb, zc))
    b = Vector((end.x, end.y - 32, end.z))
    tube(f"coax_{ref}", (a, a + Vector((55, 0, 0)), b + Vector((0, -70, 0)), b), 2.7, M["rubber"], coax)

# ---------------------------------------------------------------- labels for pcb-viewer.html
# Empty nodes with glTF extras: viewer_note (title), viewer_note_text (shown on click),
# viewer_note_lift (mm above the part where the label sits). They hide with their group.
def part_xy(board, ref):
    wx, wy = PLACE[board]
    px, py = CONN[board]["parts"][ref]
    return Vector((wx + px, wy + CONN[board]["h"] - py, 0))


def note(parent, title, body, pos, lift=25.0):
    e = bpy.data.objects.new("note_" + title.replace(" ", "_"), None)
    scene.collection.objects.link(e)
    e.parent = parent
    e.matrix_world = Matrix.Translation(pos)
    e["viewer_note"] = title
    e["viewer_note_text"] = body
    e["viewer_note_lift"] = lift
    return e


def part_note(board, refs, title, body, lift=25.0):
    ps = [part_xy(board, r) for r in refs]
    c = sum(ps, Vector()) / len(ps)
    top = max(float(region(board, p.x - 2.5, p.x + 2.5, p.y - 2.5, p.y + 2.5)[:, 2].max()) for p in ps)
    note(boards[board]["group"], title, body, (c.x, c.y, top + 0.5), lift)


CG, CT, PW = "circle-generator", "controller", "power"
part_note(CT, ["U1"], "Pico 2 W", "Raspberry Pi Pico 2 W in sockets. PIO state machines time every orbit "
          "(square waves, SYNC, DAC latch) and blank octants to draw arcs. Wi-Fi sets the time by NTP; "
          "Bluetooth LE takes a gamepad for the arcade games.", 30)
part_note(CT, ["U2", "U3"], "74HCT541 buffers", "3.3 V GPIO to 5 V logic for the circle generator. The "
          "timing-critical signals share U2 so their delays match; 33 ohm resistors damp ringing on the ribbon.", 22)
part_note(CT, ["J4"], "Expansion header", "Every free GPIO (GP0, 1, 9, 13, 20-22, 26-28; the last three analog), "
          "2x 3V3, 4x GND: room for more encoders, buttons or a pot.", 18)
part_note(CT, ["J2"], "Encoder", "Rotary encoder with push switch, on a cable to the front panel. RC-debounced.", 18)
part_note(CG, ["U7", "RV1"], "Sine filter", "Turns the controller's square wave into a clean sine: multiple-feedback "
          "bandpass at 31.25 kHz, Q about 20 (OPA1655, C0G capacitors). RV1 tunes it.", 34)
part_note(CG, ["U18", "RV2"], "Cosine filter", "The same filter for the square wave 90 degrees later: the cosine. "
          "RV2 tunes it so sine and cosine stay exactly 90 degrees apart (round circles).", 34)
part_note(CG, ["U9"], "Shape mux", "DG409: picks what each orbit draws (circle, line or dot), switched by the "
          "controller between orbits.", 26)
part_note(CG, ["U10", "U11"], "Size DAC", "DAC8812: multiplies sine and cosine by a 16-bit size, X and Y separately "
          "(circles, ellipses, arcs). The OPA1678 turns its output current into a voltage.", 40)
part_note(CG, ["U12"], "Position DAC", "MCP4922, 12 bit: moves each shape to its place on the screen.", 22)
part_note(CG, ["U5"], "2.5 V reference", "REF5025: the reference for the position DAC and the -2.5 V offset.", 18)
part_note(CG, ["U13"], "Output summers", "Size + position -> the X and Y outputs, +-2.5 V. 0.1 % resistors keep "
          "shapes where they belong.", 24)
part_note(CG, ["U15", "U16", "U17"], "Spot killer", "Blanks the beam when the orbit stops (retriggerable one-shot), "
          "so a still dot can't burn into the phosphor. JP1 sets the Z polarity.", 22)
part_note(CG, ["J3", "J4", "J5"], "X / Y / Z out", "BNC outputs to the scope: X and Y for XY mode, Z blanks the beam "
          "between shapes.", 28)
part_note(CG, ["U1", "U2"], "+-12 V regulators", "L78L12 / L79L12: quiet +-12 V for the analog stages, from the "
          "power board's +-14.5 V.", 22)
part_note(PW, ["J1"], "USB-C in", "5 V from any USB-C charger (5.1k on CC asks for plain 5 V), through a "
          "polyfuse and TVS diode.", 20)
part_note(PW, ["U1"], "TPS65131", "Boost and inverting converter: +14.5 V and -14.5 V from 5 V, power save off "
          "so it switches steadily at 1.25 MHz.", 26)
part_note(PW, ["L3", "L4"], "LC filters", "10 uH + 22 uF + 47 uF per rail: the switching ripple drops by about "
          "70 dB before the cable.", 22)
note(ribbon, "Controller link", "2x10 ribbon: 11 signals with a GND wire beside every fast one, and +5 V that "
     "also powers the Pico.", tuple(bezier(path, 0.5)), 12)
note(power_cable, "Power cable", "JST XH: +5 V, GND, +15 V, GND, -15 V from the power board.",
     tuple(bezier((starts[2], starts[2] + Vector((0, 0, 28)), stops[2] + Vector((0, 0, 28)), stops[2]), 0.5)), 10)
note(scope, "Oscilloscope in XY mode", "CH1 = X, CH2 = Y, Z input = blanking. Every digit and arc is one orbit "
     "of the sine/cosine pair, scaled and moved by the DACs.", (scx, yf - 6, scz + SH / 2 + 10), 20)

# ---------------------------------------------------------------- output
for o, label, hidden in [(boards["controller"]["group"], "Controller", False),
                         (boards["circle-generator"]["group"], "Circle generator", False),
                         (boards["power"]["group"], "Power board", False),
                         (ribbon, "Ribbon cable (2x10)", False), (power_cable, "Power cable (JST XH)", False),
                         (usb, "USB-C cable", False), (coax, "Coax cables X / Y / Z", False),
                         (scope, "Oscilloscope", False)]:
    o["viewer_label"] = label
    o["viewer_hidden"] = hidden
usb["viewer_noframe"] = True
for o in (ribbon, power_cable, usb, coax):          # flat list for the viewer: cables directly under root
    mw = o.matrix_world.copy()
    o.parent = root
    o.matrix_world = mw
bpy.data.objects.remove(cables)                      # now empty: keep it out of the viewer's list

if MODE == "glb":
    root.scale = (0.001, 0.001, 0.001)              # glTF works in metres
    # Draco: the copper makes the plain GLB ~45 MB; pcb-viewer.html has the decoder inline
    bpy.ops.export_scene.gltf(filepath=OUT, export_format="GLB", export_apply=True, export_yup=True,
                              export_extras=True, export_draco_mesh_compression_enable=True,
                              export_draco_mesh_compression_level=6, export_draco_position_quantization=16,
                              export_draco_normal_quantization=10)
    print("wrote", OUT)
    sys.exit(0)

# preview still
world = bpy.data.worlds.new("world")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.8, 0.82, 0.86, 1)
world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.6
box("table", -420, -200, -2, 520, 700, 0, mat("table", (0.42, 0.33, 0.24), rough=0.6), root)
target = Vector((90, 160, 40))
for name, loc, power in (("key", (300, -500, 700), 3.5e6), ("fill", (-600, -300, 400), 1.5e6)):
    l = bpy.data.lights.new(name, "AREA")
    l.size = 400
    l.energy = power
    lo = bpy.data.objects.new(name, l)
    scene.collection.objects.link(lo)
    lo.location = loc
    lo.rotation_euler = (target - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
cam = bpy.data.cameras.new("cam")
cam.lens = 32
cam.clip_end = 10000
co = bpy.data.objects.new("cam", cam)
scene.collection.objects.link(co)
co.location = (-330, -430, 420)
co.rotation_euler = (target - co.location).to_track_quat("-Z", "Y").to_euler()
scene.camera = co
scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_x, scene.render.resolution_y = 1600, 1000
scene.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("wrote", OUT)

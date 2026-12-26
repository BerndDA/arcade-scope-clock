"""The Arcade Scope Clock as one 3D scene (Blender): the five boards, the cables between
them, the SID board's speaker, an oscilloscope in XY mode showing a game, and the DG7-74A tube on its tube board.

    hardware/tools/render_system.sh            (exports the inputs, then runs this in Blender)

Inputs in the work folder given after `--`: conn.json (connectors_json.py: board sizes and
connector pads) and <board>.glb (KiCad 3D export, origin at the board's lower-left corner).
Modes: "glb" writes the scene as a glTF model (for hardware/pcb-viewer.html), "png" renders
a quick preview still.

Scene units are mm, x right, y away from the viewer, z up. The boards lie side by side:
controller left, power board behind it, the SID board left of the controller (turned 180°,
as in the case), circle generator in the middle, the scope behind
them, the tube board in front with the tube lying beside it. Cable ends follow the connector pads; connector heights and the BNC barrels are read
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
PLACE = {"circle-generator": (0.0, 0.0), "controller": (-97.0, 3.0), "power": (-97.0, 80.0),
         "tube-board-74a": (10.0, -110.0), "sid": (-190.0, 3.0)}
ROT = {"sid": 180}                     # boards turned about their centre (degrees)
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
    "yellow": mat("wire_yellow", (0.9, 0.75, 0.05), rough=0.45),
    "white": mat("wire_white", (0.9, 0.9, 0.88), rough=0.45),
    "glass": mat("tube_glass", (0.1, 0.11, 0.12), metal=0.3, rough=0.12),
    "phosphor": mat("phosphor", (0.03, 0.09, 0.05), rough=0.1, emit=(0.02, 0.12, 0.05), strength=0.6),
    "bakelite": mat("bakelite", (0.06, 0.04, 0.03), rough=0.5),
    "saddle": mat("saddle", (0.15, 0.15, 0.16), rough=0.5),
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


def cable(name, pts, r, material, parent):
    """A round cable through all the points, smoothly, as a mesh."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = r
    cu.bevel_resolution = 2
    cu.resolution_u = 12
    cu.use_fill_caps = True
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(len(pts) - 1)
    pts = [Vector(p) for p in pts]
    for i, (b, p) in enumerate(zip(sp.bezier_points, pts)):
        before, after = pts[max(i - 1, 0)], pts[min(i + 1, len(pts) - 1)]
        d = (after - before).normalized()
        b.handle_left_type = b.handle_right_type = "FREE"
        b.co = p
        b.handle_left, b.handle_right = p - d * (p - before).length / 3, p + d * (after - p).length / 3
        for h in (b.handle_left, b.handle_right):
            h.z = max(h.z, r)                    # never through the table
    o = bpy.data.objects.new(name, cu)
    scene.collection.objects.link(o)
    for q in bpy.context.selected_objects:
        q.select_set(False)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.convert(target="MESH")
    o = bpy.context.object
    o.data.materials.append(material)
    bpy.ops.object.shade_smooth()
    o.parent = parent
    return o


def cone(name, p0, p1, r0, r1, material, parent, verts=48):
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r0, radius2=r1, depth=d.length, location=(p0 + p1) / 2)
    o = bpy.context.object
    o.name = name
    o.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
    bpy.ops.object.shade_smooth()
    o.data.materials.append(material)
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


def ribbon_strip(name, pts, width, thick, a_start, a_end, material, parent, offset=0.0, n=120):
    """Like strip(), for any path: the width direction is carried along the path without
    spinning (rotation-minimising frame), plus an even twist so it ends along a_end."""
    cs = [bezier(pts, i / n) for i in range(n + 1)]
    tans = [(bezier(pts, min(i / n + 1e-3, 1)) - bezier(pts, max(i / n - 1e-3, 0))).normalized() for i in range(n + 1)]
    frames, a = [], Vector(a_start)
    for t in tans:
        a = (a - a.dot(t) * t).normalized()
        frames.append(a.copy())
    tn, af = tans[-1], frames[-1]
    ae = (Vector(a_end) - Vector(a_end).dot(tn) * tn).normalized()
    tw = math.atan2(tn.dot(af.cross(ae)), af.dot(ae))
    verts, faces = [], []
    for i, (c, t, a0) in enumerate(zip(cs, tans, frames)):
        th = tw * i / n
        a = (math.cos(th) * a0 + math.sin(th) * t.cross(a0)).normalized()
        nrm = t.cross(a).normalized()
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
    if ROT.get(name) == 180:
        holder.rotation_euler = (0, 0, math.pi)
        holder.location = (wx + CONN[name]["w"], wy + CONN[name]["h"], 0)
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


def loc(board, px, py, z=0.0):
    """Board coordinates (mm from the left edge, y down from the top edge) in the scene."""
    wx, wy = PLACE[board]
    if ROT.get(board) == 180:
        return Vector((wx + CONN[board]["w"] - px, wy + py, z))
    return Vector((wx + px, wy + CONN[board]["h"] - py, z))


def lbox(name, board, px0, py0, px1, py1, z0, z1, material, parent, bevel=0.0):
    """box() given in board coordinates."""
    a, b = loc(board, px0, py0), loc(board, px1, py1)
    return box(name, min(a.x, b.x), min(a.y, b.y), z0, max(a.x, b.x), max(a.y, b.y), z1, material, parent, bevel)


def pad(board, ref, num):
    """Pad position in scene coordinates (x, y)."""
    return loc(board, *CONN[board]["connectors"][ref]["pads"][num])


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
# an IDC cable lies across the top of each plug: from the far side of the controller's plug,
# in a low arc, over the generator's plug. Both headers have pin 1 at the same end, so the
# ribbon runs flat; if they didn't, it would need a half twist (twist = angle between rows).
sx = Vector((1 if e.x > s.x else -1, 0, 0))
s, e = s - 3.6 * sx, e + 3.6 * sx
path = (s, s + 22 * sx + Vector((0, 0, 12)), e - 22 * sx + Vector((0, 0, 12)), e)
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
tube("usb_c_cable", (p0, p0 + Vector((-45, 0, 0)), Vector((-300, yc + 60, 2)), Vector((-480, yc + 90, 2))), 2.0, M["rubber"], usb)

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
# the screen shows a vector game, drawn from what the circle generator makes: rings (orbits),
# lines and short arcs. An original scene: a ship firing at drifting rings, sparks, a score.
TRACE_Y = ys - 0.3


def trace_poly(name, pts, closed=False, r=0.35):
    """A glowing polyline on the screen; pts in screen mm from its centre (u right, v up)."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = r
    cu.bevel_resolution = 2
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts) - 1)
    for pt, (u, v) in zip(sp.points, pts):
        pt.co = (scx + u, TRACE_Y, scz + v, 1)
    sp.use_cyclic_u = closed
    o = bpy.data.objects.new(name, cu)
    scene.collection.objects.link(o)
    for x in bpy.context.selected_objects:
        x.select_set(False)
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    bpy.ops.object.convert(target="MESH")
    o = bpy.context.object
    o.data.materials.append(M["trace"])
    o.parent = scope
    return o


def trace_ring(name, u, v, rad, n=64, r=0.35):
    return trace_poly(name, [(u + rad * math.cos(2 * math.pi * k / n), v + rad * math.sin(2 * math.pi * k / n))
                             for k in range(n)], closed=True, r=r)


def rot(pts, a, du, dv, k=1.0):
    c, s_ = math.cos(a), math.sin(a)
    return [(du + k * (x * c - y * s_), dv + k * (x * s_ + y * c)) for x, y in pts]


SHIP = [(0, 6), (-4, -4), (0, -1.5), (4, -4)]
trace_poly("ship", rot(SHIP, math.radians(-35), -30, -18), closed=True)
for i, (u, v, rad) in enumerate([(24, 16, 10), (40, -18, 6), (-38, 22, 5), (8, -32, 4), (47, 30, 3)]):
    trace_ring(f"orb{i}", u, v, rad)
trace_ring("orb_core", 24, 16, 4)                       # a ring inside a ring: the big one
for i, t in enumerate((0.25, 0.45, 0.65)):               # shots from the ship towards the big ring
    trace_ring(f"shot{i}", -26 + t * 44, -13 + t * 25, 0.7, n=12, r=0.45)
for k in range(8):                                       # sparks: a ring just hit
    a = 2 * math.pi * k / 8 + 0.3
    trace_poly(f"spark{k}", [(-8 + 3.5 * math.cos(a), 34 + 3.5 * math.sin(a)), (-8 + 7 * math.cos(a), 34 + 7 * math.sin(a))])
text("score", "0420", scx - 42, TRACE_Y, scz + 40, 8, M["trace"], scope, depth=0.1)
for i in range(3):                                       # ships left
    trace_poly(f"life{i}", rot(SHIP, 0, 36 + 8 * i, 40, 0.6), closed=True, r=0.3)
trace_poly("ground", [(-60, -44), (-40, -41), (-25, -44), (-5, -40), (15, -43), (35, -40), (60, -43)])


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

# ---------------------------------------------------------------- tube board: 2x5 ribbon, USB-C 15 V, I2C, tube wires
TB = "tube-board-74a"
CG, CT, PW = "circle-generator", "controller", "power"
tlink = group("tube_ribbon", cables)
ends = []
for board, ref in (("circle-generator", "J6"), (TB, "J2")):
    c, row, length, top = idc_end(board, ref)
    o = box(f"idc_plug_{board}", -length / 2, -3.3, top - 3.0, length / 2, 3.3, top + 6.0, M["plug"], tlink, bevel=0.4)
    o.matrix_world = Matrix.Translation((c.x, c.y, 0)) @ row.to_track_quat("X", "Z").to_matrix().to_4x4()
    ends.append((Vector((c.x, c.y, top + 6.0)), row))
(s6, row6), (e2, row2) = ends
# the ribbon leaves each plug across its pin rows (both rows run front to back), over the generator's edge
tpath = (s6 - Vector((3.6, 0, 0)), s6 + Vector((-30, 0, 16)), e2 + Vector((30, 0, 16)), e2 + Vector((3.6, 0, 0)))
ribbon_strip("ribbon_2x5", tpath, 12.7, 0.9, -row6, -row2, M["ribbon"], tlink)
ribbon_strip("ribbon_2x5_wire1", tpath, 1.27, 0.95, -row6, -row2, M["stripe"], tlink, offset=6.35 - 0.635)

tusb = group("tube_usb_cable", cables)
tb_usb = [p for p in pads(TB, "J1")]
yc = sum(p.y for p in tb_usb) / len(tb_usb)
mouth, zc = PLACE[TB][0] - 1.0, 1.6 + 1.63
box("usb_c_receptacle", mouth, yc - 4.47, 1.6, mouth + 7.35, yc + 4.47, 1.6 + 3.26, M["metal"], boards[TB]["group"], bevel=0.8)
box("usb_c_plug", mouth - 21, yc - 6.1, zc - 3.2, mouth - 0.6, yc + 6.1, zc + 3.2, M["plug"], tusb, bevel=1.2)
p0 = Vector((mouth - 21, yc, zc))
tube("usb_c_cable_15v", (p0, p0 + Vector((-45, 0, 0)), Vector((-180, yc - 90, 2)), Vector((-420, yc - 270, 2))), 2.0, M["rubber"], tusb)

# PS1 has no 3D model: a stand-in for the EVISUN module (SIP, 19.7 x 7 mm as its footprint, about 12 mm high), from pin 1
_px, _py = CONN[TB]["parts"]["PS1"]
lbox("isolated_supply", TB, _px - 2.21, _py - 0.9, _px + 17.44, _py + 6.1, 1.6, 13.6, M["plug"], boards[TB]["group"], bevel=0.4)

# I2C for the brightness: controller J3 to the tube board's J7, pin 1 to pin 1 (GND, 3.3 V, SDA, SCL).
# Along the table: down the gap between controller and generator, under their ribbon, over the 15 V
# USB-C cable and round the tube board's left front corner.
i2c = group("i2c_cable", cables)
for board, ref in ((CT, "J3"), (TB, "J7")):
    ps = pads(board, ref)
    c, top = sum(ps, Vector()) / len(ps), top_of(board, ref)
    box(f"dupont_{board}", c.x - 5.1, c.y - 1.3, top - 6.0, c.x + 5.1, c.y + 1.3, top + 8.0, M["plug"], i2c, bevel=0.2)
i2c_mid = Vector((-7.5, -4.0, 2.0))
for k, col in enumerate(("black", "red", "blue", "yellow")):
    p, q = pad(CT, "J3", str(k + 1)), pad(TB, "J7", str(k + 1))
    zp, zq = top_of(CT, "J3") + 8.0, top_of(TB, "J7") + 8.0
    d = (1.5 - k) * 1.4                     # pin 1's wire is on the left all the way
    cable(f"i2c_wire_{k + 1}", [(p.x, p.y, zp), (p.x + 4, p.y + 3, zp + 12), (-17 + d, 62 + d, 19), (-7.5 + d, 46, 4), (-7.5 + d, 26, 1.5),
                                (i2c_mid.x + d, i2c_mid.y, 1.5), (-20 + d, -24, 6), (-26 + d, -37, 9), (-22 + d, -54, 5), (-6 + d, -90, 1.5), (14, -118 + d, 1.5),
                                (45, -124 + d, 1.5), (74, -123 + d, 2.5), (q.x - 3, q.y - 10, zq + 7), (q.x, q.y, zq)], 0.65, M[col], i2c)

# the DG7-74A lying beside the board, face to the front, in two saddles (the case's sizes: datasheet maxima)
crt = group("dg7_74a", root)
TX, TZ, SOCK_Y = 250.0, 48.0, -10.0
y_base1 = SOCK_Y - 14                     # socket 14 mm
y_neck1 = y_base1 - 18                    # Duodecal base 18 mm
y_fun1 = y_neck1 - 162                    # neck 162 mm, 40 mm across
y_cyl1 = y_fun1 - 80                      # funnel 80 mm
y_face = y_cyl1 - 45                      # rim 45 mm, face 78 mm across
cyl("socket", (TX, SOCK_Y, TZ), (TX, y_base1, TZ), 23.0, M["bakelite"], crt)
cyl("tube_base", (TX, y_base1, TZ), (TX, y_neck1, TZ), 20.0, M["bakelite"], crt)
cyl("neck", (TX, y_neck1, TZ), (TX, y_fun1, TZ), 20.0, M["glass"], crt)
cone("funnel", (TX, y_fun1, TZ), (TX, y_cyl1, TZ), 20.0, 39.0, M["glass"], crt)
cyl("rim", (TX, y_cyl1, TZ), (TX, y_face, TZ), 39.0, M["glass"], crt, verts=64)
cyl("face", (TX, y_face + 0.4, TZ), (TX, y_face - 0.3, TZ), 34.0, M["phosphor"], crt, verts=64)
for rr, zoff in ((22.0, 0.0), (5.5, 10.0)):              # a lit ring and a small one: the clock's orbits
    bpy.ops.mesh.primitive_torus_add(major_radius=rr, minor_radius=0.35, major_segments=96, minor_segments=8,
                                     location=(TX, y_face - 0.5, TZ + zoff), rotation=(math.pi / 2, 0, 0))
    o = bpy.context.object
    o.name = "trace_ring"
    o.data.materials.append(M["trace"])
    o.parent = crt
box("saddle_front", TX - 30, y_cyl1 + 8, 0, TX + 30, y_cyl1 + 16, TZ - 34.0, M["saddle"], crt, bevel=1.0)
box("saddle_back", TX - 16, y_fun1 + 120, 0, TX + 16, y_fun1 + 128, TZ - 19.0, M["saddle"], crt, bevel=1.0)

twires = group("tube_wires", cables)
# (wire colour, socket pin): the DG7-74A's Duodecal pins, as in hardware/tube-board-74a/README.md
TUBE_WIRES = {"J3": [("blue", 2), ("black", 3), ("red", 1), ("black", 12), ("orange", 4)],     # g1, k, h, h/k, g3
              "J4": [("yellow", 9), ("yellow", 10), ("red", 8), ("white", 7), ("white", 6)]}  # D3, D4, a1, D1, D2
for ref, wires in TUBE_WIRES.items():
    ps = pads(TB, ref)
    top = top_of(TB, ref)
    row = (ps[-1] - ps[0]).normalized()
    c = sum(ps, Vector()) / len(ps)
    hl, hw = (ps[-1] - ps[0]).length / 2 + 2.0, 4.0 if ref == "J3" else 2.9      # J3 is a JST VH, J4 an XH
    o = box(f"jst_plug_{ref}", -hl, -hw, top - 2.5, hl, hw, top + 3.5, M["jst"], twires, bevel=0.3)
    o.matrix_world = Matrix.Translation((c.x, c.y, 0)) @ row.to_track_quat("X", "Z").to_matrix().to_4x4()
    for p, (col, pin) in zip(ps, wires):
        a = Vector((p.x, p.y, top + 3.5))
        ang = math.radians(pin * 30)                    # around the socket's back
        b = Vector((TX + 12 * math.cos(ang), SOCK_Y, TZ + 12 * math.sin(ang)))
        tube(f"tube_wire_{ref}_{pin}", (a, a + Vector((0, 0, 45)), b + Vector((0, 45, 0)), b), 0.7, M[col], twires)

# a2: from the solder pad J6 to the bulb's side contact, 41 mm behind the face, under a silicone boot. It is on
# the right seen from the front (D3 at the top, as in the case): the lead runs under the funnel
a2wire = group("a2_wire", cables)
boot = Vector((TX + 39.0, y_face + 41, TZ))
cyl("a2_boot", boot - Vector((1, 0, 0)), boot + Vector((5, 0, 0)), 7.0, M["red"], a2wire)
cone("a2_boot_tip", boot + Vector((5, 0, 0)), boot + Vector((9, 0, 0)), 7.0, 2.5, M["red"], a2wire)
j6 = pad(TB, "J6", "1")
A2_MID = Vector((192.0, -165.0, 1.6))
cable("a2_lead", [(j6.x, j6.y, 1.6), (j6.x + 2, j6.y - 2, 24), (132, -108, 34), (172, -146, 14), A2_MID, (TX, -218, 1.6), (TX + 38, -252, 8),
                  (TX + 54, boot.y + 8, TZ - 14), boot + Vector((8, 0, 0))], 1.4, M["red"], a2wire)

# ---------------------------------------------------------------- SID board: ribbon, 5 V wires, stand-ins, speaker
SD = "sid"
M["zif"] = mat("zif_socket", (0.07, 0.11, 0.24), rough=0.45)
M["chip"] = mat("chip", (0.04, 0.04, 0.045), rough=0.35)
M["magnet"] = mat("magnet", (0.22, 0.22, 0.24), metal=0.8, rough=0.35)
M["cone"] = mat("speaker_cone", (0.05, 0.05, 0.055), rough=0.8)
sb = boards[SD]["group"]
# KiCad has no 3D models for the ZIF socket, the HRO USB-C or the PJ320D jack: stand-ins.
# ZIF (3M 228-1277): 25 mm wide, its cam end 23 mm past pin 1 towards the top edge, lever down.
zx = (28.05 + 43.29) / 2                   # between the pin rows
lbox("zif_body", SD, zx - 12.5, 2.0, zx + 12.5, 65.0, 1.6, 10.6, M["zif"], sb, bevel=0.6)
lbox("zif_cam", SD, zx - 12.5, 2.0, zx + 12.5, 9.0, 10.6, 12.0, M["zif"], sb, bevel=0.6)
cyl("zif_lever", loc(SD, zx + 11.0, 5.0, 12.2), loc(SD, zx + 11.0, 60.0, 12.2), 1.1, M["metal"], sb, verts=16)
cyl("zif_lever_knob", loc(SD, zx + 11.0, 58.0, 12.2), loc(SD, zx + 11.0, 64.0, 12.2), 2.0, M["plug"], sb, verts=16)
# the SID in it: DIP-28, 600 mil, 36.8 x 13.7 mm, pin 1 towards the cam end
cy = (25.05 + 58.07) / 2
lbox("sid_chip", SD, zx - 6.85, cy - 18.4, zx + 6.85, cy + 18.4, 11.0, 14.6, M["chip"], sb, bevel=0.4)
cyl("sid_pin1_notch", loc(SD, zx, cy - 17.6, 14.4), loc(SD, zx, cy - 17.6, 14.7), 1.4, M["magnet"], sb, verts=16)
for i, line in enumerate(("MOS", "6581")):
    c = loc(SD, zx + 2.5 - 5.0 * i, cy, 14.7)
    t = text("sid_label", line, c.x, c.y, c.z, 3.2, M["label"], sb, face="top", depth=0.08, bold=True)
    t.rotation_euler = (0, 0, math.pi / 2)        # along the chip, read from the front
ys = [p[1] for p in CONN[SD]["connectors"]["J6"]["pads"].values()]
yc = (min(ys) + max(ys)) / 2
edge = CONN[SD]["w"]
lbox("usb_c_receptacle", SD, edge + 1.0 - 7.35, yc - 4.47, edge + 1.0, yc + 4.47, 1.6, 1.6 + 3.26, M["metal"], sb, bevel=0.8)
ys = [p[1] for p in CONN[SD]["connectors"]["J3"]["pads"].values()]
yc = (min(ys) + max(ys)) / 2
lbox("jack_body", SD, edge - 12.0, yc - 3.0, edge, yc + 3.0, 1.6, 6.6, M["plug"], sb, bevel=0.3)
cyl("jack_barrel", loc(SD, edge, yc, 4.1), loc(SD, edge + 2.0, yc, 4.1), 2.5, M["plug"], sb, verts=24)

# 16-way ribbon: controller J4 (a plain 2x8 pin header) to the SID board's J1, pin 1 to pin 1
sribbon = group("sid_ribbon", cables)
ends = []
for board, ref in ((CT, "J4"), (SD, "J1")):
    c, row, length, top = idc_end(board, ref)
    o = box(f"idc_plug_{board}", -length / 2, -3.3, top - 3.0, length / 2, 3.3, top + 6.0, M["plug"], sribbon, bevel=0.4)
    o.matrix_world = Matrix.Translation((c.x, c.y, 0)) @ row.to_track_quat("X", "Z").to_matrix().to_4x4()
    ends.append((Vector((c.x, c.y, top + 6.0)), row))
(s4, row4), (e1, row1) = ends
# off the front of the controller, in an arc to the SID board's plug, which takes it from the right
spath = (s4 - Vector((0, 3.6, 0)), s4 + Vector((0, -35, 16)), e1 + Vector((16, 0, 16)), e1 + Vector((3.6, 0, 0)))
ribbon_strip("ribbon_2x8", spath, 20.32, 0.9, -row4, -row1, M["ribbon"], sribbon)
ribbon_strip("ribbon_2x8_wire1", spath, 1.27, 0.95, -row4, -row1, M["stripe"], sribbon, offset=10.16 - 0.635)

# +5 V: two wires soldered under the power board's J2 (pins 1, 2) to a JST XH plug on the SID board's J2
swires = group("sid_power_wires", cables)
sp = pads(SD, "J2")
top = top_of(SD, "J2")
row = (sp[-1] - sp[0]).normalized()
c = sum(sp, Vector()) / len(sp)
o = box("xh_plug_sid_J2", -3.7, -2.9, top - 2.5, 3.7, 2.9, top + 3.5, M["jst"], swires, bevel=0.3)
o.matrix_world = Matrix.Translation((c.x, c.y, 0)) @ row.to_track_quat("X", "Z").to_matrix().to_4x4()
pw_edge = PLACE[PW][0] + CONN[PW]["w"]
for num, col in (("1", "red"), ("2", "black")):
    a = pad(PW, "J2", num)
    a.z = -0.4
    m = Vector((pw_edge + 8.0, a.y, 14.0))
    b = pad(SD, "J2", num)
    b.z = top + 3.5
    tube(f"sid_5v_{num}a", (a, a + Vector((10, 0, 0)), m - Vector((0, 0, 10)), m), 0.8, M[col], swires)
    tube(f"sid_5v_{num}b", (m, m + Vector((0, 0, 45)), b + Vector((0, 0, 50)), b), 0.8, M[col], swires)
wpath = (m, m + Vector((0, 0, 45)), b + Vector((0, 0, 50)), b)

# speaker: 40 mm, 8 ohm, behind the SID board (in the case: under the top plate's left rear corner)
spk = group("speaker", root)
SPK = Vector((-155.0, 148.0, 0))
cyl("spk_magnet", SPK, SPK + Vector((0, 0, 9)), 11.0, M["magnet"], spk)
cone("spk_frame", SPK + Vector((0, 0, 9)), SPK + Vector((0, 0, 17)), 12.0, 20.0, M["magnet"], spk)
cyl("spk_rim", SPK + Vector((0, 0, 17)), SPK + Vector((0, 0, 18)), 20.0, M["magnet"], spk, verts=48)
cyl("spk_cone", SPK + Vector((0, 0, 17.5)), SPK + Vector((0, 0, 18.2)), 18.0, M["cone"], spk, verts=48)
cyl("spk_dustcap", SPK + Vector((0, 0, 18.2)), SPK + Vector((0, 0, 19.5)), 6.0, M["cone"], spk, verts=32)
kp = pads(SD, "J4")
top = top_of(SD, "J4")
row = (kp[-1] - kp[0]).normalized()
c = sum(kp, Vector()) / len(kp)
o = box("xh_plug_sid_J4", -3.7, -2.9, top - 2.5, 3.7, 2.9, top + 3.5, M["jst"], spk, bevel=0.3)
o.matrix_world = Matrix.Translation((c.x, c.y, 0)) @ row.to_track_quat("X", "Z").to_matrix().to_4x4()
for i, (p, col) in enumerate(zip(kp, ("red", "black"))):
    tx = SPK.x - 2.5 + 5.0 * i
    box("spk_terminal", tx - 1.2, SPK.y - 21.5, 14.0, tx + 1.2, SPK.y - 19.0, 15.5, M["metal"], spk)
    a = Vector((p.x, p.y, top + 3.5))
    b = Vector((tx, SPK.y - 21.0, 15.5))
    tube(f"spk_wire_{i + 1}", (a, a + Vector((0, 0, 25)), b + Vector((0, -25, 8)), b), 0.6, M[col], spk)

# ---------------------------------------------------------------- Bluetooth gamepad (not wired)
pad = group("gamepad", root)
M["pad"] = mat("gamepad", (0.13, 0.13, 0.15), rough=0.45)
M["dpad"] = mat("dpad", (0.05, 0.05, 0.06), rough=0.4)
M["btn_a"] = mat("button_a", (0.75, 0.08, 0.06), rough=0.3)
M["btn_b"] = mat("button_b", (0.08, 0.2, 0.75), rough=0.3)
box("pad_body", -45, -24, 0, 45, 24, 14, M["pad"], pad, bevel=6)
for gx in (-46, 46):
    cyl("pad_grip", (gx, -4, 0.5), (gx, -4, 13.5), 23, M["pad"], pad, verts=48)
box("dpad_h", -50, -4, 14, -26, 4, 17, M["dpad"], pad, bevel=0.8)
box("dpad_v", -42, -12, 14, -34, 12, 17, M["dpad"], pad, bevel=0.8)
cyl("button_a", (36, -8, 13), (36, -8, 17), 5.5, M["btn_a"], pad)
cyl("button_b", (49, 4, 13), (49, 4, 17), 5.5, M["btn_b"], pad)
cyl("pad_led", (0, 14, 14), (0, 14, 14.6), 1.6, M["led"], pad, verts=16)
pad.location = (-70.0, -185.0, 0.0)
pad.rotation_euler = (0, 0, math.radians(12))
bpy.context.view_layer.update()

# ---------------------------------------------------------------- labels for pcb-viewer.html
# Empty nodes with glTF extras: viewer_note (title), viewer_note_text (one line, shown first),
# viewer_note_more (paragraphs, blank-line separated, in the side panel on click),
# viewer_note_lift (mm above the part where the label sits). They hide with their group.
def part_xy(board, ref):
    return loc(board, *CONN[board]["parts"][ref])


def note(parent, title, body, pos, lift=25.0, more=""):
    e = bpy.data.objects.new("note_" + title.replace(" ", "_"), None)
    scene.collection.objects.link(e)
    e.parent = parent
    e.matrix_world = Matrix.Translation(pos)
    e["viewer_note"] = title
    e["viewer_note_text"] = body
    e["viewer_note_more"] = more.strip()
    e["viewer_note_lift"] = lift
    return e


def part_note(board, refs, title, body, lift=25.0, more=""):
    ps = [part_xy(board, r) for r in refs]
    c = sum(ps, Vector()) / len(ps)
    zs = [region(board, p.x - 2.5, p.x + 2.5, p.y - 2.5, p.y + 2.5)[:, 2] for p in ps]
    top = max([float(z.max()) for z in zs if len(z)] + [1.6])      # parts without a 3D model: board top
    note(boards[board]["group"], title, body, (c.x, c.y, top + 0.5), lift, more)



# ---- controller
part_note(CT, ["U1"], "Pico 2 W", "Raspberry Pi Pico 2 W: orbit timing, drawing, Wi-Fi time and Bluetooth gamepads.", 30, """
Two PIO state machines do the hard timing. The first runs the orbit: 8 steps per orbit at 31.25 kHz (32 µs), producing the two square waves 90° apart, a SYNC pulse and the DAC latch strobe (LDAC) at every orbit boundary. The second takes an 8-bit octant mask per orbit and switches BLANK octant by octant: that is how arcs and partial circles are drawn.

Core 0 walks the display list: for every shape it sends size and position over SPI and sets the two mux lines, so they take effect at the next orbit boundary. Core 1 does the rest: NTP time over Wi-Fi, the encoder and buttons, a slow drift of the whole picture against burn-in, and Bluetooth LE gamepads for the games.

The Pico is soldered flat on its pin headers and runs from the circle generator's +5 V through a diode. Its own USB port stays free for flashing and can be plugged in while the clock runs.""")
part_note(CT, ["U2", "U3"], "74HCT541 buffers", "3.3 V GPIO to 5 V logic for the circle generator.", 22, """
The circle generator's DACs and logic run from 5 V, and the MCP4922 needs 3.5 V for a logic high, so the Pico's 3.3 V outputs go through two 74HCT541 buffers (HCT inputs accept 3.3 V levels).

U2 carries the timing-critical signals: both square waves, SYNC, BLANK and LDAC. Sharing one package keeps their delays matched to a few nanoseconds. U3 carries SPI, the chip selects and the mux lines. Every output has a 33 Ω series resistor that damps reflections on the ribbon cable.

A 10k pull-down keeps BLANK low (beam dark) while the Pico boots or is held in reset.""")
part_note(CT, ["J4"], "Expansion header", "Every free GPIO, on a 16-way ribbon to the SID sound board.", 18, """
Pinout: 1 +3V3, 2 GND, 3 GP0, 4 GP1, 5 GP9, 6 GP13, 7 GP20, 8 GP21, 9 GP22, 10 GND, 11 GP26, 12 GP27, 13 GP28, 14 GND, 15 +3V3, 16 GND.

The SID board uses GP20-22 and GP26-28 and passes GP0, GP1, GP9 and GP13 out again on its J5, for buttons. No pull-ups or debouncing on the board: the firmware enables the Pico's internal pull-ups and debounces. GP26-28 also read analog voltages (a pot, an LDR for night dimming); GP0/GP1 double as a debug UART.

For many more inputs, an I/O expander (for example an MCP23017) fits on the I2C header J3, beside the tube board's brightness, without using any more Pico pins.""")
part_note(CT, ["J3"], "I2C header", "To the tube board: the clock sets the tube's brightness over it.", 18, """
1 GND, 2 +3V3, 3 SDA (GP14), 4 SCL (GP15), with 4.7k pull-ups on the board; pin 1 to pin 1 of the tube board's J7.

I2C is a bus: a light sensor or an I/O expander can share the two wires, at another address than the tube board's 0x60.""")
part_note(CT, ["J2"], "Encoder", "Rotary encoder with push switch, on a cable to the front panel.", 18, """
4-wire cable: A, B, push switch and common. 10k pull-ups and 10 nF to ground give about 100 µs of debouncing; the firmware decodes the quadrature.""")

# ---- circle generator
part_note(CG, ["U7", "RV1"], "Sine filter", "Bandpass that turns the controller's square wave into a clean sine.", 34, """
A square wave is a sine at its own frequency plus odd harmonics. This multiple-feedback bandpass at 31.25 kHz keeps the fundamental and pushes the third harmonic down by about 44 dB, leaving a clean sine of about ±6 V.

The square wave is regenerated first: a 74LVC2G04 powered from the 2.5 V reference makes it exactly 2.5 V peak to peak, so noise on the logic supply doesn't change the circle size.

Values: 12k input, 59 Ω shunt, two 2.2 nF C0G 1 % capacitors, 82k plus a 20k 25-turn trimmer in the feedback, OPA1655 op-amp. Centre 31.3 kHz, Q about 20. Based on the analog card of Oscilloscope Clock II.

Why a trimmer: with Q about 20 the phase changes quickly near the centre frequency. A 1 % difference between the two filters shifts the phase by about 20°, and circles turn into tilted ellipses. RV1 tunes this filter, about 10° per turn.""")
part_note(CG, ["U18", "RV2"], "Cosine filter", "The same filter for the second square wave, a quarter period later: the cosine.", 34, """
An identical copy of the sine filter. Both channels are laid out as exact copies on the board, so even their stray capacitances match.

Calibration: draw a circle and turn the trimmers until it is round, not a tilted ellipse; then sine and cosine are exactly 90° apart. The amplitudes of the two channels, the size and the centre are matched in firmware, not with trimmers.""")
part_note(CG, ["U9"], "Shape mux", "DG409: picks the shape of each orbit, circle or line.", 26, """
Every shape is one orbit of the sine/cosine pair. X always gets the sine; the DG409 picks what Y gets:
- cosine: a circle (an ellipse or arc with other sizes and blanking)
- sine: a rising diagonal line
- minus sine: a falling diagonal line
- 0 V: a horizontal line
With different X and Y sizes from the size DAC, the lines can point in any direction; with X at zero, a vertical line.

X also runs through the mux, although it never switches: X and Y then see the same switch resistance and delay. The controller changes the selection (MUX_A0, MUX_A1) between orbits.""")
part_note(CG, ["U10", "U11"], "Size DAC", "DAC8812: scales sine and cosine with 16-bit codes, X and Y separately.", 40, """
The DAC8812 is a multiplying DAC: its reference input takes the analog signal itself (sine or cosine, ±6 V), and the 16-bit code scales it. X_SHAPE = -X_REF x D / 65536, the same for Y. This sets the size of every shape, X and Y independently, so circles become ellipses and lines any length.

Its outputs are currents; the OPA1678 dual op-amp (U11) turns them into voltages through the DAC's own feedback resistors, with 6.8 pF C0G across each for stability (0.3° of phase at 31 kHz).

New codes arrive over SPI during an orbit and take effect together with the position DAC when LDAC goes low at the orbit boundary, so a shape never changes halfway round.""")
part_note(CG, ["U12"], "Position DAC", "MCP4922: puts each shape in its place on the screen.", 22, """
Two 12-bit voltage DACs on the 2.5 V reference: 0 to 2.5 V per axis, the centre of each shape, in 4096 steps across the screen.

It shares SPI and LDAC with the size DAC, so size and position change together at the orbit boundary.""")
part_note(CG, ["U5"], "2.5 V reference", "REF5025: the precision 2.5 V everything is measured against.", 18, """
Precision 2.5 V from the +12 V rail. It powers the square-wave gate (so the filters get an exact amplitude) and is the reference of the position DAC. An op-amp inverts it to -2.5 V, which the summers use to centre the position range around 0 V.""")
part_note(CG, ["U13"], "Output summers", "Adds size and position into the X and Y outputs.", 24, """
One inverting summer per axis (OPA1678): X_DRV = -(0.4 x X_SHAPE + 2 x (X_POS - 1.25 V)), the same for Y. Full range ±2.5 V; the largest circle is ±2.44 V.

0.1 % resistors keep the X and Y gains equal, so circles stay round and shapes land where the firmware puts them. 100 Ω in series protect the outputs from the cable.""")
part_note(CG, ["U15", "U16", "U17"], "Spot killer", "Darkens the beam if the orbit stops, so the phosphor can't burn.", 22, """
A CRT beam that stops moving burns a spot into the phosphor within seconds. The controller sends a SYNC pulse every orbit; a retriggerable one-shot (74LVC1G123) stays high only while these pulses keep coming. If they stop for about 100 µs (three orbits), the beam is blanked, whatever the controller says.

The chain: SYNC and BLANK come in through a 74LVC2G17 with pull-downs (an unplugged controller means dark), then BLANK AND alive (74LVC1G08), then an XOR (74LVC1G86) with jumper JP1 to match the Z polarity of the scope or tube board.""")
part_note(CG, ["J3", "J4", "J5"], "X / Y / Z out", "BNC outputs to the scope: X, Y and Z (blanking).", 28, """
X and Y (±2.5 V) go to the scope's inputs in XY mode. Z goes to its intensity (Z-axis) input and darkens the beam between shapes and in the gaps of arcs.

The same signals plus SYNC are also on the 2x5 header J6, for the tube board.""")
part_note(CG, ["U1", "U2"], "±12 V regulators", "Quiet ±12 V for the analog stages, from the power board's ±14.5 V.", 22, """
L78L12 and L79L12 make ±12 V for the op-amps, the mux and the reference, right next to them on the board. They also remove what's left of the switching ripple from the power board.

The DACs get their own +5 V (+5VA) behind a ferrite bead; an XC6206 makes 3.3 V for the blanking logic.""")

# ---- power board
part_note(PW, ["J1"], "USB-C in", "5 V from any USB-C charger, power bank or laptop.", 20, """
Plain 5 V, no USB Power Delivery: the 5.1k resistors on CC1 and CC2 ask any USB-C source for 5 V. A resettable 1.1 A polyfuse and an SMF5.0A TVS diode protect against shorts and spikes.

The 5 V goes on unchanged to the circle generator and from there to the controller.""")
part_note(PW, ["U1"], "TPS65131", "One chip, two converters: +14.5 V and -14.5 V from 5 V.", 26, """
A boost converter makes +14.5 V, an inverting converter -14.5 V. Feedback dividers 330k/30k (+14.56 V) and 470k/39k (-14.62 V); B5819W Schottky diodes and 4.7 µH inductors; about 50 mA per rail.

Power-save mode is off, so both converters switch continuously at about 1.25 MHz. In power-save mode they would burst at light load, at frequencies that could land near the orbit frequency and show up as wobble on the circles.""")
part_note(PW, ["L3", "L4"], "LC filters", "Remove the switching ripple before the cable.", 22, """
Each rail gets 10 µH, a 22 µF ceramic and a 47 µF electrolytic, whose resistance damps the LC resonance around 10 kHz. Together they cut the 1.25 MHz ripple by about 70 dB; the regulators on the circle generator clean up the rest.""")

# ---- tube board
part_note(TB, ["J1", "U1"], "USB-C 15 V in", "Its own USB-C: the CH224D asks a PD charger for 15 V.", 22, """
A second USB-C cable, separate from the 5 V one: a charger with two ports (one 15 V PD-capable) runs the whole clock. The CH224D negotiates 15 V (Rset 56k); a 1.1 A polyfuse and an SMF15A TVS protect the input, an L78L12 makes +12 V for the deflection op-amps.

Without PD (a plain 5 V port) the CH224D gets no 15 V and the high voltage stays off.""")
part_note(TB, ["U3", "Q2", "L1"], "HT boost +252 V", "UCC28C53 with a 600 V MOSFET: +252 V for the deflection amplifiers.", 26, """
No mains, no custom transformer. A UCC28C53 current-mode controller switches an STD7N60M2 at about 96 kHz through a 120 µH, 400 V coil; 2 x 1M / 20k feedback gives 252 V. Half of it (2 x 100k) is the anode a1, about +126 V.

The MOSFET's drain swings between 0 and about 252 V: that square wave also drives the charge pumps, the negative and the positive ones.""")
part_note(TB, ["D4", "D9"], "Negative pumps", "Three charge-pump stages, down to about -750 V.", 30, """
Each stage is a 100 nF / 1 kV capacitor and two US1M diodes (fast ones: slow diodes would eat the boost's power); the holding capacitors are stacked, so each sees one stage's voltage. The cathode (K) comes from the second stage through 4.7k: about -490 V. A 120 V zener from K, fed from the third stage, makes the grid rail, about -610 V.

There is no GND copper in this area, and up to 750 V: power off and discharge before touching.""")
part_note(TB, ["D11", "D14"], "Positive pumps", "Two more stages on the 252 V: about +750 V, for the anode a2.", 34, """
Two 62 V zeners in series, 4 x 100k and 100 nF bring it down to about +630 V on J6. The zeners hold a2 at about 1.8 times a1 (both counted from the cathode); the tube allows 2. With one of them shorted it is still 1.9.

Between the positive and the negative rails are up to about 1500 V, so the two pump blocks sit well apart, with a strip without copper between them.""")
part_note(TB, ["J6"], "a2 output", "About +630 V, a soldered wire to the contact on the side of the bulb.", 18, """
Post-deflection acceleration: the plates bend a slow beam, which is easy to steer, and a2 then speeds it up on its way to the screen, for a brighter picture. No plug: the HV wire is soldered into the pad.""")
part_note(TB, ["PS1"], "Isolated supply", "EVISUN B1509S-3WR2: 15 V in, 9 V out at cathode potential (1500 V isolation).", 26, """
The heater and the grid driver sit at the cathode, about -490 V. This 3 W isolated module makes 9 V there; a TPS54202H buck turns it into the 6.1 V / 0.3 A heater supply and an HT7550 into +5 V.

The board slot under the module separates the ground side from the cathode side. The module is hand-fitted (SIP, LCSC C22388247).""")
part_note(TB, ["U9", "U10"], "Brightness over I2C", "The clock sets the tube's brightness: an isolator and a DAC at the cathode.", 24, """
The controller's I2C comes in on J7. The ISO1640 (U9) carries it across the slot to the cathode side, about -490 V, where an MCP4725 DAC (U10, address 0x60) sets the level the grid rises to while the beam is on.

The trimmer RV1 is the maximum: no value over I2C can make the beam brighter than that. The DAC keeps the setting in its own EEPROM, so it also holds with the power off, in every program on the Pico, and without the cable.""")
part_note(TB, ["U6", "Q4"], "Blanking", "6N137 opto: BLANK crosses into the cathode side and switches the grid.", 22, """
BLANK high (beam on) lights the 6N137's LED. On the cathode side a push-pull driver lifts the grid to the brightness level, -36 V (dimmest) to -5 V (brightest) from the cathode, and pulls it down to -120 V for beam off, far below the tube's cut-off. Its edges take about 0.1 to 0.2 µs at every brightness.

Cable unplugged or controller off: LED off, beam off. RV2 sets the focus.""")
part_note(TB, ["U7", "U8"], "Deflection amplifiers", "Long-tailed pairs of 300 V PZTA42: ±2.5 V in, plates moving around +126 V.", 26, """
One pair per axis, each emitter on a 2.5 mA current sink (MMBT3904), the gain set by the resistor between the emitters: X 25.6 (3.9k), Y 14.7 (6.8k), because the tube's X plates are less sensitive. 50k collector loads from +252 V keep the plates centred at the anode a1's voltage.

An OPA1678 per axis feeds the bases. Emitter followers (MMBTA42) drive the plates, so a jump to the next shape settles in 1 to 2 µs.""")
note(crt, "DG7-74A tube", "7 cm electrostatic CRT with post-deflection acceleration, driven by the tube board.", (TX, (y_face + y_cyl1) / 2, TZ + 39), 24, """
Telefunken DG7-74A: 78 mm bulb, 68 mm of usable screen, about 31 cm long, Duodecal base, heater 6.3 V / 0.3 A. Cathode at about -490 V, a1 at +126 V and a2, the contact on the side of the bulb, at about +630 V: 1120 V in all.

The older board for the smaller DG7-32 (hardware/tube-board) has no a2 and is not built. In the case the tube lies on top, and the wires come down through a grommet to the tube board.""")
note(i2c, "I2C cable", "Four wires from the controller's J3 to the tube board's J7: the brightness.", tuple(i2c_mid), 12, """
1 GND, 2 +3V3, 3 SDA, 4 SCL, pin 1 to pin 1. The tube also works without it, at the brightness stored last.""")
note(a2wire, "a2 wire", "About +630 V, from the tube board's J6 to the side of the bulb.", tuple(A2_MID), 12, """
Silicone high-voltage wire, soldered at the board, under a silicone boot at the tube. It stays charged for a while after switching off: discharge it before touching.""")
note(tlink, "Tube link", "2x5 ribbon from the circle generator's J6: X, Y, BLANK and SYNC.", tuple(bezier(tpath, 0.5)), 12, """
Pinout: 1 X, 3 Y, 5 BLANK, 7 SYNC; 2, 4, 6, 8, 9 GND; 10 free. The same signals as the BNC outputs, so the scope and the tube can run at the same time.""")

# ---- SID board
part_note(SD, ["U1"], "SID chip", "A C64 SID (MOS 6581 or 8580) in a ZIF socket: chimes, game sounds and music.", 30, """
Lift the lever, drop the chip in, lower the lever: swapping a 6581 for an 8580 or a replacement (ARMSID, SwinSID, FPGASID) bends no pins. The socket's 1.0 mm holes also take a plain DIP-28 socket.

The Pico clocks it at 1 MHz (PHI2, a PWM slice). R/W is tied low, so the SID never drives its data bus and no 5 V can reach the Pico. Playing real .sid tunes takes a small 6502 emulator on the Pico, because those files are 6502 programs.""")
part_note(SD, ["U2", "U3"], "Shift registers", "Two 74HC595 at 3.3 V: the Pico writes SID registers over SPI.", 22, """
16 bits per write, MSB first: SPARE, AMP_EN, RES#, A4-A0, D7-D0. A latch pulse, then CS# low for about 2 µs: that spans a full PHI2 cycle, and the SID stores the value on its falling edge.

Until the Pico drives OE# low, the 595 outputs float and pull-downs keep the SID in reset and the amplifier off, so nothing sounds while it boots.""")
part_note(SD, ["U4", "L1"], "SID supply", "MT3608 boost to 14.7 V, then 12 V (6581) or 9 V (8580), picked with JP1.", 22, """
An LC filter after the boost, then an L78L12 and a 78L09. JP1 on 1-2 gives 12 V for a 6581, on 2-3 9 V for an 8580: 12 V destroys an 8580. JP2 and JP3 add 22 nF to the filter capacitors for an 8580.

+5 V comes from the power board (J2, two wires) or the board's own USB-C (J6), picked with JP4: never both.""")
part_note(SD, ["U7", "RV1"], "Speaker amplifier", "PAM8302 class-D, about 1 W into 8 Ω; RV1 sets the maximum level.", 22, """
The SID's output goes through a 1 kΩ source resistor and 10 µF to the amplifier and to the 3.5 mm line out (J3, mono on both channels). The firmware sets the volume with the SID's master volume (register $18) and switches the amplifier on 10 ms after power-up, against a pop.""")
note(sribbon, "SID link", "16-way ribbon from the controller's J4 to the SID board's J1, pin 1 to pin 1.", tuple(bezier(spath, 0.5)), 12, """
Used: 7 PHI2 (GP20), 8 CS# (GP21), 9 OE# (GP22), 11 SCK (GP26), 12 SER (GP27), 13 RCLK (GP28), plus +3V3 and GND. GP0, GP1, GP9 and GP13 pass through to the SID board's J5.

The controller's J4 is a plain pin header with no key: line up the socket's pin 1 marker with pin 1 on the board.""")
note(swires, "SID 5 V", "Two wires from the underside of the power board's J2 to the SID board's J2.", tuple(bezier(wpath, 0.5)), 10, """
Pin 1 +5 V (red), pin 2 GND (black), soldered under the power board's J2, the end nearest the board edge; a JST XH plug on the SID board. About 0.5 A at full volume, on top of the rest on the power board's 1.1 A polyfuse.

Not from the controller: that current would flow through the circle generator, whose DACs share the +5 V.""")
note(spk, "Speaker", "8 Ω, 1-2 W, about 40 mm, on the SID board's J4.", tuple(SPK + Vector((0, 0, 19.5))), 18, """
Its magnet bends the tube's beam, so it sits far from the tube: in the case flat under the top plate's left rear corner, playing up through a hole pattern. Never put it directly under the tube.

If the picture still moves, a bucking magnet glued to the back (like poles facing) or a steel cup over the magnet helps. The two wires are twisted; neither is GND (bridged output).""")

# ---- cables and scope
note(ribbon, "Controller link", "2x10 ribbon: all signals from the controller, and +5 V back to it.", tuple(bezier(path, 0.5)), 12, """
Pinout: 1 GND, 2 SIN_SQ, 3 GND, 4 COS_SQ, 5 GND, 6 SYNC, 7 GND, 8 BLANK, 9 GND, 10 LDAC, 11 GND, 12 SCK, 13 MOSI, 14 GND, 15 CS_SIZE, 16 CS_POS, 17 MUX_A0, 18 MUX_A1, 19 and 20 +5V.

On a ribbon cable the wire order is the pin order, so every fast signal has a ground wire right next to it: little crosstalk and ringing.""")
note(power_cable, "Power cable", "JST XH: +5 V and ±15 V from the power board.",
     tuple(bezier((starts[2], starts[2] + Vector((0, 0, 28)), stops[2] + Vector((0, 0, 28)), stops[2]), 0.5)), 10, """
Pin 1 +5 V, 2 GND, 3 +15 V, 4 GND, 5 -15 V (the ±14.5 V rails). JST XH, 2.5 mm pitch, keyed so it can't go in the wrong way round.""")
note(pad, "Bluetooth gamepad", "Not wired: pairs with the Pico 2 W over Bluetooth LE.", tuple(pad.matrix_world @ Vector((0, 0, 17))), 22, """
The Pico 2 W's radio does Bluetooth LE as well as Wi-Fi. A gamepad library such as Bluepad32 on top of the Pico SDK's BTstack pairs common controllers; this stand-in has just what the games need: a direction pad and two buttons.

No extra hardware on the boards. Wi-Fi for the clock's NTP time and Bluetooth share the radio without trouble.""")
note(scope, "Oscilloscope in XY mode", "Any analog scope with XY mode, here running a game: CH1 = X, CH2 = Y, Z = blanking.", (scx, yf - 6, scz + SH / 2 + 10), 20, """
In XY mode CH1 moves the beam horizontally and CH2 vertically. The Z (intensity) input, often on the back panel, blanks the beam between shapes; without it, faint lines connect the shapes.

Everything is drawn from orbits: each digit of the clock, each ring, line and spark of a game is one orbit of 32 µs. At 50 frames per second that is about 600 shapes per frame. The scene on the screen here is a game: a ship firing at drifting rings.

The tube board in front drives a bare DG7-74A from the same X, Y and Z signals; scope and tube can run side by side.""")

# ---------------------------------------------------------------- output
for o, label, hidden in [(boards["controller"]["group"], "Controller", False),
                         (boards["circle-generator"]["group"], "Circle generator", False),
                         (boards["power"]["group"], "Power board", False),
                         (boards[TB]["group"], "Tube board", False), (crt, "DG7-74A tube", False),
                         (boards[SD]["group"], "SID board", False), (spk, "Speaker", False),
                         (sribbon, "Ribbon cable (2x8)", False), (swires, "SID 5 V wires", False),
                         (tlink, "Ribbon cable (2x5)", False), (twires, "Tube wires", False),
                         (a2wire, "a2 wire (HV)", False), (i2c, "I2C cable (brightness)", False),
                         (tusb, "USB-C cable 15 V", False),
                         (ribbon, "Ribbon cable (2x10)", False), (power_cable, "Power cable (JST XH)", False),
                         (usb, "USB-C cable", False), (coax, "Coax cables X / Y / Z", False),
                         (scope, "Oscilloscope", False), (pad, "Bluetooth gamepad", False)]:
    o["viewer_label"] = label
    o["viewer_hidden"] = hidden
usb["viewer_noframe"] = True
tusb["viewer_noframe"] = True
for o in (ribbon, power_cable, usb, coax, tlink, twires, a2wire, i2c, tusb, sribbon, swires):          # flat list for the viewer: cables directly under root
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
box("table", -800, -800, -2, 900, 700, 0, mat("table", (0.42, 0.33, 0.24), rough=0.6), root)
target = Vector((110, 20, 40))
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
co.location = (-250, -620, 470)
co.rotation_euler = (target - co.location).to_track_quat("-Z", "Y").to_euler()
scene.camera = co
scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_x, scene.render.resolution_y = 1600, 1000
scene.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("wrote", OUT)

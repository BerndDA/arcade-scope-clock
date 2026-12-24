"""Rough case layouts for the 4-board scope clock with a 3-inch CRT: three concepts side by side.

    /Applications/Blender.app/Contents/MacOS/Blender -b -P case/tools/layout_concepts.py -- "$PWD/case/concepts/layout-concepts.png"
"""
import math, sys, bpy
from mathutils import Vector
OUT = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

def mat(name, col, alpha=1.0, emit=None, rough=0.5, metal=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*col, 1); p.inputs["Roughness"].default_value = rough
    p.inputs["Metallic"].default_value = metal
    if alpha < 1:
        p.inputs["Alpha"].default_value = alpha
        for attr, val in (("surface_render_method", "BLENDED"), ("blend_method", "BLEND")):
            try: setattr(m, attr, val)
            except Exception: pass
    if emit:
        p.inputs["Emission Color"].default_value = (*emit, 1); p.inputs["Emission Strength"].default_value = 3
    return m

M = dict(cg=mat("cg", (0.05, 0.35, 0.12)), ctl=mat("ctl", (0.1, 0.25, 0.6)), pwr=mat("pwr", (0.6, 0.35, 0.05)),
         hv=mat("hv", (0.65, 0.08, 0.06)), glass=mat("glass", (0.6, 0.75, 0.9), alpha=0.06, rough=0.05), edge=mat("edge", (0.25, 0.3, 0.38)),
         tube=mat("tube", (0.12, 0.12, 0.13), rough=0.3), face=mat("face", (0.05, 0.2, 0.08), emit=(0.2, 0.9, 0.35)),
         base=mat("base", (0.2, 0.2, 0.22)), metal=mat("metal", (0.7, 0.7, 0.72), metal=1, rough=0.3),
         text=mat("text", (0.05, 0.05, 0.05)), floor=mat("floor", (0.85, 0.84, 0.82)))

def box(x0, y0, z0, x1, y1, z1, m, off):
    bpy.ops.mesh.primitive_cube_add(size=1, location=((x0 + x1) / 2 + off, (y0 + y1) / 2, (z0 + z1) / 2))
    o = bpy.context.object; o.scale = (x1 - x0, y1 - y0, z1 - z0); o.data.materials.append(m); return o

def case(x0, y0, z0, x1, y1, z1, off, t=1.5):
    box(x0, y0, z0, x1, y1, z1, M["glass"], off)
    for (a, b) in (((x0, y0), (x1, y0)), ((x0, y1), (x1, y1))):
        for z in (z0, z1):
            box(a[0], a[1] - t / 2, z - t / 2, b[0], a[1] + t / 2, z + t / 2, M["edge"], off)
    for x in (x0, x1):
        for z in (z0, z1):
            box(x - t / 2, y0, z - t / 2, x + t / 2, y1, z + t / 2, M["edge"], off)
        for y in (y0, y1):
            box(x - t / 2, y - t / 2, z0, x + t / 2, y + t / 2, z1, M["edge"], off)


def cyl(p0, p1, r, m, off, r2=None):
    p0, p1 = Vector(p0) + Vector((off, 0, 0)), Vector(p1) + Vector((off, 0, 0)); d = p1 - p0
    if r2 is None:
        bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=r, depth=d.length, location=(p0 + p1) / 2)
    else:
        bpy.ops.mesh.primitive_cone_add(vertices=48, radius1=r, radius2=r2, depth=d.length, location=(p0 + p1) / 2)
    o = bpy.context.object; o.rotation_euler = d.to_track_quat("Z", "Y").to_euler(); o.data.materials.append(m)
    bpy.ops.object.shade_smooth(); return o

def board(x0, y0, z, w, d, m, off, vertical=None):
    """A board with a few part blocks on it; vertical='yz' stands it on edge."""
    if vertical:
        box(x0, y0, z, x0 + 1.6, y0 + w, z + d, m, off); return
    box(x0, y0, z, x0 + w, y0 + d, z + 1.6, m, off)

def tube(face_y, x, z, off, length=200, face_r=38):
    """Generic 3" CRT along +y: face at face_y, then funnel, neck, socket."""
    cyl((x, face_y - 4, z), (x, face_y, z), face_r, M["face"], off)
    cyl((x, face_y, z), (x, face_y + 25, z), face_r, M["tube"], off)
    cyl((x, face_y + 25, z), (x, face_y + 85, z), face_r, M["tube"], off, r2=15)
    cyl((x, face_y + 85, z), (x, face_y + length - 20, z), 15, M["tube"], off)
    cyl((x, face_y + length - 20, z), (x, face_y + length, z), 18, M["base"], off)

def label(txt, x, y, z, off, size=14):
    bpy.ops.object.text_add(location=(x + off, y, z)); o = bpy.context.object
    o.data.body = txt; o.data.size = size; o.data.align_x = "CENTER"; o.rotation_euler = (math.radians(70), 0, 0)
    o.data.materials.append(M["text"])

# ---- A: everything inside one clear box, tube lying on top of the boards
o = 0
case(-95, -10, 0, 95, 225, 200, o)
tube(-6, 0, 140, o)
board(-70, 20, 12, 140, 88, M["cg"], o)               # circle generator, front, bottom
board(-80, 125, 12, 60, 40, M["pwr"], o)              # power, back left
board(-8, 125, 12, 82, 62, M["ctl"], o)               # controller, back right
box(-60, 208, 70, 60, 210, 180, M["hv"], o)           # tube board upright behind the socket
for x in (-70, 70):
    for y in (20, 108):
        cyl((x, y, 0), (x, y, 12), 2, M["metal"], o)
label("A  all in one clear box", 0, -40, 230, o)
label("190 x 235 x 200 mm", 0, -40, 212, o, 10)

# ---- B: tube on top in a cradle, boards in a low base
o = 330
case(-115, 0, 0, 115, 175, 75, o)                      # base (clear or smoked)
board(-105, 10, 8, 140, 88, M["cg"], o)
board(45, 10, 8, 60, 40, M["pwr"], o)
board(-105, 80, 42, 120, 90, M["hv"], o)              # tube board, mezzanine under the socket end
board(25, 105, 42, 82, 62, M["ctl"], o)
for y in (40, 140):
    box(-45, y - 4, 75, 45, y + 4, 100, M["glass"], o)  # acrylic saddles
tube(-25, 0, 125, o)
case(-25, 150, 100, 25, 190, 150, o)                   # clear cap over the socket (HV!)
label("B  tube on top, boards in a base", 0, -40, 230, o)
label("230 x 200 x 165 mm", 0, -40, 212, o, 10)

# ---- C: like a real scope: tube left, boards on edge in a card cage right
o = 690
case(-130, -10, 0, 130, 225, 140, o)
tube(-6, -70, 70, o)
for i, (m, w, d) in enumerate(((M["cg"], 140, 88), (M["hv"], 120, 90), (M["ctl"], 82, 62), (M["pwr"], 60, 40))):
    x = 0 + i * 30
    box(x, 30, 8, x + 1.6, 30 + w, 8 + d, m, o)        # standing on edge, slots front to back
box(-10, 25, 4, 120, 180, 8, M["base"], o)             # backplane / slot rail
label("C  scope style: tube left, card cage right", 0, -40, 230, o)
label("260 x 235 x 140 mm", 0, -40, 212, o, 10)

box(-300, -300, -2, 1100, 600, 0, M["floor"], 0)
target = Vector((345, 100, 80))
cam = bpy.data.cameras.new("cam"); cam.lens = 40; cam.clip_end = 10000
co = bpy.data.objects.new("cam", cam); scene.collection.objects.link(co)
co.location = (345, -1250, 430); co.rotation_euler = (target - co.location).to_track_quat("-Z", "Y").to_euler()
scene.camera = co
for name, loc, e in (("key", (500, -700, 900), 1.2e6), ("fill", (-400, -300, 500), 4e5)):
    l = bpy.data.lights.new(name, "AREA"); l.size = 600; l.energy = e
    lo = bpy.data.objects.new(name, l); scene.collection.objects.link(lo); lo.location = loc
    lo.rotation_euler = (target - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
w = bpy.data.worlds.new("w"); scene.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.9, 0.9, 0.92, 1)
w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.35
scene.render.engine = "BLENDER_EEVEE"
scene.render.resolution_x, scene.render.resolution_y = 2400, 1000
scene.view_settings.view_transform = "Standard"
scene.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("wrote", OUT)

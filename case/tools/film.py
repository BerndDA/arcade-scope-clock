"""The film of the D14-362's case (case/d14-362/film.mp4): concept_b.py builds the scene, this moves it
and renders the frames. Started by case/tools/film.sh (Blender's Python).
  FILM=folder      where the frames go; those already there are skipped, so a stopped run goes on
  ONLY=99,200      just these frames, anew; FROM=, TO= a range
  SIZE=1280x720  SAMPLES=32  LIGHT=1.7 (lamps)  AMB=0.2 (light from all around)
"""
import os, sys, math, random
REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.environ.update(VIEW="none", VARIANT="acrylic-d14-362"); os.environ.pop("GLB", None); os.environ.pop("CAM", None)
src = os.path.join(REPO, "case/tools/concept_b.py")
__file__ = src
exec(compile(open(src).read(), src, "exec"))
FILM = os.environ["FILM"]
FPS, N = 24, 528
G_ = {g["viewer_label"].split(" (")[0]: g for g in GROUPS}
scene.frame_start, scene.frame_end = 1, N
scene.render.fps = FPS

def ease(t):
    t = max(0.0, min(1.0, t)); return t * t * t * (t * (6 * t - 15) + 10)
def ramp(f, a, b): return ease((f - a) / (b - a))
def key(o, path, f, val=None):
    if val is not None: setattr(o, path, val)
    o.keyframe_insert(path, frame=f)
def linear(o):
    ad = o.animation_data
    try: curves = ad.action.layers[0].strips[0].channelbags[0].fcurves
    except Exception: curves = ad.action.fcurves
    for c in curves:
        for k in c.keyframe_points: k.interpolation = "LINEAR"

# ---------------------------------------------------------------- the screen: a game that plays itself, then the clock
old = G_["Vector game on the screen"]
for o in old.children: o.hide_render = True
gl.parent = old
def draw(name, splines, closed=False, r=0.34):
    """strokes in screen units round the origin"""
    o = curve_obj(name, [[(GK * u, 0, GK * v) for u, v in s] for s in splines], r, M["trace"], closed=closed)
    o.parent = old; o.location = pt(0, 0); return o
def circle(r, n=40): return [(r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n)) for k in range(n + 1)]
def show(o, a, b):
    o.hide_render = True; o.keyframe_insert("hide_render", frame=0)
    o.hide_render = False; o.keyframe_insert("hide_render", frame=a)
    o.hide_render = True; o.keyframe_insert("hide_render", frame=b)
def place(o, f, u, v, rot=None):
    o.location = pt(u, v); o.keyframe_insert("location", frame=f)
    if rot is not None: o.rotation_euler = (0, -rot, 0); o.keyframe_insert("rotation_euler", frame=f)
random.seed(7)
T0, T1 = 22, 448                                   # the game, before it a dot that grows to a frame, after it the clock
dot = draw("dot", [circle(0.7, 16)], r=0.6); show(dot, 6, T0)
hill = [(-62, -40), (-40, -37), (-25, -40), (-5, -36), (15, -39), (35, -36), (62, -39)]
ground = draw("ground", [hill]); show(ground, T0, T1)
ground.data.bevel_factor_mapping_end = "SPLINE"
ground.data.bevel_factor_end = 0.0; ground.data.keyframe_insert("bevel_factor_end", frame=T0)
ground.data.bevel_factor_end = 1.0; ground.data.keyframe_insert("bevel_factor_end", frame=T0 + 22)
ship = draw("ship", [SHIP]); show(ship, T0 + 12, T1)
rocks = []
def rock(f, r, u=None):
    a = random.uniform(0, 2 * math.pi)
    if u is None:
        u = random.choice((-1, 1)) * random.uniform(30, 52), random.uniform(-14, 34)
    v = random.uniform(0.35, 0.6)
    o = draw("rock", [circle(r)] + ([circle(r * 0.45)] if r > 7 else []))
    rocks.append(dict(o=o, r=r, p=list(u), v=(v * math.cos(a), v * math.sin(a)), born=f, dead=T1))
for r, u in ((9, (34, 18)), (5, (-40, 22)), (6, (44, -12)), (4, (-8, 32)), (7, (-46, -8))): rock(T0 + 14, r, u)
shots, ang, score, last, hits = [], 0.0, 0, 0, []
SP = [2.0, -10.0]
for f in range(T0 + 12, T1):
    SP = [10 * math.sin(f / 60), -14 + 5 * math.sin(f / 41)]
    live = [q for q in rocks if q["dead"] > f and q["born"] <= f]
    for q in live:
        for i, lim in ((0, 60), (1, 0)):
            q["p"][i] += q["v"][i]
        lo, hi = -30 + q["r"], 44 - q["r"]
        v = list(q["v"])
        if abs(q["p"][0]) > 60 - q["r"]: v[0] = -math.copysign(abs(v[0]), q["p"][0])
        if q["p"][1] < lo: v[1] = abs(v[1])
        if q["p"][1] > hi: v[1] = -abs(v[1])
        q["v"] = tuple(v); place(q["o"], f, *q["p"])
    if live:                                       # aim ahead of the nearest one, turn at a limited speed
        q = min(live, key=lambda q: math.dist(q["p"], SP)); d = math.dist(q["p"], SP) / 3.2
        w = math.atan2(q["p"][1] + q["v"][1] * d - SP[1], q["p"][0] + q["v"][0] * d - SP[0]) - math.pi / 2
        da = (w - ang + math.pi) % (2 * math.pi) - math.pi
        ang += max(-0.16, min(0.16, da))
        if abs(da) < 0.12 and f - last > 15 and f < T1 - 20:
            last = f; c = (-math.sin(ang), math.cos(ang))
            s_ = dict(o=draw("shot", [[(-1.6 * c[0], -1.6 * c[1]), (1.6 * c[0], 1.6 * c[1])]], r=0.45), p=[SP[0] + 6 * c[0], SP[1] + 6 * c[1]], c=c, a=f, on=True)
            shots.append(s_)
    place(ship, f, *SP, rot=ang)
    for s_ in shots:
        if not s_["on"]: continue
        s_["p"][0] += 3.2 * s_["c"][0]; s_["p"][1] += 3.2 * s_["c"][1]; place(s_["o"], f, *s_["p"])
        hit = next((q for q in live if q["dead"] > f and math.dist(q["p"], s_["p"]) < q["r"] + 1), None)
        if hit:
            s_["on"] = False; hit["dead"] = f; score += 20; hits.append((f, score))
            for k in range(9):                     # sparks
                a = 2 * math.pi * k / 9 + 0.2; z = draw("spark", [[(0, 0), (3 * math.cos(a), 3 * math.sin(a))]])
                place(z, f, *hit["p"]); place(z, f + 14, hit["p"][0] + 11 * math.cos(a), hit["p"][1] + 11 * math.sin(a)); linear(z); show(z, f, f + 14)
            if hit["r"] >= 6 and len(live) < 6:
                for _ in range(2): rock(f + 1, hit["r"] * 0.6, tuple(hit["p"]))
            elif len(live) < 6: rock(f + 20, random.choice((6, 8, 9)))
        if abs(s_["p"][0]) > 60 or s_["p"][1] > 46 or s_["p"][1] < -34: s_["on"] = False
        if not s_["on"]: show(s_["o"], s_["a"], f)
for s_ in shots:
    if s_["on"]: show(s_["o"], s_["a"], T1)
for q in rocks: show(q["o"], q["born"], q["dead"])
for o in [ship] + [q["o"] for q in rocks] + [s["o"] for s in shots]:
    if o.animation_data and o.animation_data.action: linear(o)
for (a, sc), (b, _) in zip([(T0 + 12, 0)] + hits, hits + [(T1, 0)]):
    t = text("%04d" % sc, pt(-48, 41), 5.2, M["trace"], depth=0.05); t.parent = old; show(t, a, max(b, a + 1))
for i in range(3):
    o = draw("life", [rot(SHIP, 0, 38 + 8 * i, 42, 0.6)]); show(o, T0 + 12 + 4 * i, T1)
# the clock: the ring draws itself, the ticks follow, the hands sweep to 10:08
C0 = T1 + 4
face = draw("face", [[(48 * math.sin(2 * math.pi * k / 90), 48 * math.cos(2 * math.pi * k / 90)) for k in range(91)]], r=0.42); show(face, C0, N + 1)
face.data.bevel_factor_end = 0.0; face.data.keyframe_insert("bevel_factor_end", frame=C0)
face.data.bevel_factor_end = 1.0; face.data.keyframe_insert("bevel_factor_end", frame=C0 + 22)
for h in range(12):
    a = math.radians(30 * h); L = 9 if h % 3 == 0 else 5
    o = draw("tick", [[((48 - L) * math.sin(a), (48 - L) * math.cos(a)), (45.5 * math.sin(a), 45.5 * math.cos(a))]], r=0.42); show(o, C0 + 2 + int(20 * h / 12), N + 1)
for name, L, turns, target, r in (("hour", 24, 1, 304, 0.6), ("minute", 36, 2, 48, 0.42), ("second", 40, 0, 0, 0.22)):
    o = draw(name, [[(0, -5 if name != "hour" else 0), (0, L)]], r=r); show(o, C0 + 8, N + 1)
    for f in range(C0 + 8, N + 1):
        a = target + 360 * turns * (ease((f - C0 - 8) / 40) - 1) if name != "second" else 6 * ((f - C0) // 24 + 30)
        o.rotation_euler = (0, math.radians(a), 0); o.keyframe_insert("rotation_euler", frame=f)
    linear(o)
    o.location = pt(0, 0)
o = draw("hub", [circle(1.6, 20)]); show(o, C0 + 8, N + 1)
gl.data.energy = 0; gl.data.keyframe_insert("energy", frame=5)
gl.data.energy = 9000; gl.data.keyframe_insert("energy", frame=40)

# ---------------------------------------------------------------- the case comes apart and together again
A, B, C, D = 292, 340, 372, 420
def part_moves(names, off, d0=0, first=None):
    for n in names:
        g = G_[n]; base = Vector(g.location)
        for f in range(A, D + 1):
            t = ease((f - A - d0) / (B - A - d0)) * (1 - ease((f - C) / (D - C - d0)))
            if first is not None:                  # leaves in y first, then in z, and back
                lin = max(0.0, min(1.0, (f - A - d0) / (B - A - d0))) if f < C else 1 - max(0.0, min(1.0, (f - C) / (D - C - d0)))
                v = Vector((0, first * ease(lin / 0.55), off[2] * ease((lin - 0.35) / 0.65)))
            else: v = Vector(off) * t
            g.location = base + v; g.keyframe_insert("location", frame=f)
        linear(g)
part_moves(["Top plate", "Speaker"], (0, 0, 62), 8)
part_moves(["CRT", "Vector game on the screen", "Saddles"], (0, 0, 118), 4)
part_moves(["Mask"], (0, -62, 118), 4)
part_moves(["HV cap"], (0, 0, 175), 0, first=105)
for n in ("Tube socket wires", "Rotation coil leads", "Speaker cable"):      # they'd hang in the air: off while it's open
    for o in G_[n].children_recursive:
        for f, h in ((1, False), (A + 5, True), (D - 5, False)):
            o.hide_render = h; o.keyframe_insert("hide_render", frame=f)

# ---------------------------------------------------------------- light and camera
for o in scene.objects:
    if o.type == "LIGHT": o.visible_camera = False
floor.scale = (6, 6, 1)
for o in (bpy.data.objects["key"], bpy.data.objects["rim"], gl):    # no white patch of a lamp on the clear plate
    o.visible_glossy = o.visible_transmission = False
nt = scene.world.node_tree; b1 = nt.nodes["Background"]; b2 = nt.nodes.new("ShaderNodeBackground"); mx = nt.nodes.new("ShaderNodeMixShader"); lp = nt.nodes.new("ShaderNodeLightPath")
b2.inputs["Color"].default_value = (0.02, 0.023, 0.03, 1); b2.inputs["Strength"].default_value = 0.12
outn = next(n for n in nt.nodes if n.type == "OUTPUT_WORLD")
nt.links.new(lp.outputs["Is Camera Ray"], mx.inputs[0]); nt.links.new(b1.outputs[0], mx.inputs[1]); nt.links.new(b2.outputs[0], mx.inputs[2]); nt.links.new(mx.outputs[0], outn.inputs["Surface"])
for n_, loc in (("key", (-1000, -1300, 1500)), ("fill", (1500, -700, 900)), ("rim", (350, 1700, 1300))):   # far off: no hard edge on the floor
    o = bpy.data.objects[n_]; o.location = loc; o.data.size *= 1.8
    o.rotation_euler = (Vector((0, 60, 60)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
bg = scene.world.node_tree.nodes["Background"].inputs["Strength"]
bg.default_value = 0.004; bg.keyframe_insert("default_value", frame=30)
bg.default_value = float(os.environ.get("AMB", 0.2)); bg.keyframe_insert("default_value", frame=95)
LIGHT = float(os.environ.get("LIGHT", 1.7))
for g in ("Top plate", "HV cap"):                  # clear: the light goes straight through
    for o in G_[g].children_recursive: o.visible_shadow = False
bpy.data.lights["fill"].size *= 3                  # a soft, dim reflection instead of a hard one
for n, k in (("key", 5.0), ("fill", 7.0), ("rim", 9.0)):
    l = bpy.data.lights[n]; e = l.energy
    l.energy = e * 0.004; l.keyframe_insert("energy", frame=30)
    l.energy = e * k * LIGHT; l.keyframe_insert("energy", frame=100)
M["floor"].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.10, 0.11, 0.13, 1)
M["floor"].node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.32
pad_group.scale = (1, 1, 1)
# the floor fades into the background far away: no hard horizon
ft = M["floor"].node_tree; fo = next(n for n in ft.nodes if n.type == "OUTPUT_MATERIAL")
fs = fo.inputs["Surface"].links[0].from_socket
ge = ft.nodes.new("ShaderNodeNewGeometry"); ln = ft.nodes.new("ShaderNodeVectorMath"); ln.operation = "LENGTH"
mr = ft.nodes.new("ShaderNodeMapRange"); mr.interpolation_type = "SMOOTHERSTEP"
mr.inputs["From Min"].default_value, mr.inputs["From Max"].default_value = 700, 3000
em = ft.nodes.new("ShaderNodeEmission"); em.inputs["Color"].default_value = (0.02, 0.023, 0.03, 1); em.inputs["Strength"].default_value = 0.12
ms = ft.nodes.new("ShaderNodeMixShader")
ft.links.new(ge.outputs["Position"], ln.inputs[0]); ft.links.new(ln.outputs["Value"], mr.inputs["Value"])
ft.links.new(mr.outputs["Result"], ms.inputs[0]); ft.links.new(fs, ms.inputs[1]); ft.links.new(em.outputs[0], ms.inputs[2])
ft.links.new(ms.outputs[0], fo.inputs["Surface"])

cam = bpy.data.cameras.new("film"); cam.clip_end = 30000; cam.lens = 42
co = bpy.data.objects.new("film", cam); scene.collection.objects.link(co); scene.camera = co
cam.dof.use_dof = True; cam.dof.aperture_fstop = 5.6
def mix(a, b, t): return a + (b - a) * t
face_c = Vector((0, TUBE_FACE_Y, TUBE_Z)); mid_c = Vector((0, 45, 62))
for f in range(1, N + 1):
    out = ramp(f, 40, 130)                         # away from the screen
    back = ramp(f, 408, 500)                       # and back to it, for the clock
    far = out * (1 - back)
    spin = 2 * math.pi * ease((f - 52) / (455 - 52)) * 1.0
    a = -math.pi / 2 - 0.30 * (1 - back) - spin
    openup = ramp(f, A - 6, B) * (1 - ramp(f, C, D))
    dist = mix(mix(235, 330, back), 690, far) + 290 * openup
    h = mix(mix(18, 14, back), 285 + 40 * math.sin(f / 70), far) + 190 * openup
    tgt = face_c.lerp(mid_c + Vector((0, 0, 92 * openup)), far)
    co.location = tgt + Vector((dist * math.cos(a), dist * math.sin(a), h))
    co.rotation_euler = (tgt - co.location).to_track_quat("-Z", "Y").to_euler("XYZ", co.rotation_euler)
    co.keyframe_insert("location", frame=f); co.keyframe_insert("rotation_euler", frame=f)
    cam.dof.focus_distance = (tgt - co.location).length - 40 * far; cam.dof.keyframe_insert("focus_distance", frame=f)

scene.render.resolution_x, scene.render.resolution_y = [int(v) for v in os.environ.get("SIZE", "1280x720").split("x")]
scene.cycles.samples = int(os.environ.get("SAMPLES", "32"))
scene.cycles.max_bounces = 12; scene.cycles.transmission_bounces = 10; scene.cycles.transparent_max_bounces = 10
scene.render.use_persistent_data = True
scene.render.image_settings.file_format = "PNG"
print("wrote check: score", score, "hits", len(hits), "objects", len(scene.objects))
import time
for f in ([int(v) for v in os.environ["ONLY"].split(",")] if os.environ.get("ONLY") else range(int(os.environ.get("FROM", 1)), int(os.environ.get("TO", N)) + 1)):
    p = os.path.join(FILM, "%04d.png" % f)
    if os.path.exists(p) and not os.environ.get("ONLY"): continue
    t = time.time(); scene.frame_set(f); scene.render.filepath = p; bpy.ops.render.render(write_still=True); print("wrote frame", f, "%.1f s" % (time.time() - t), flush=True)

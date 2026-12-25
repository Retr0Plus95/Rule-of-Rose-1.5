"""Our own hands for Jennifer, made in Blender from MakeHuman's free body (CC0) with the add-on MPFB.

    flatpak run --command=blender org.blender.Blender --background --python art/hands/make_hands.py -- OUT_FOLDER [--look]

Writes hand.blend, skin.png and hand.rh15, the file the game reads (mods/ror15/hand.rh15): the right hand, open, seen from the
wrist, in the game's centimetres: x to the fingertips, y out of the palm, z to the thumb; every point with up to four joints. The left
one is its mirror image. The skin is painted here, by numbers. --look renders four pictures of it.
"""
import json
import struct
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

OUT = Path(sys.argv[sys.argv.index("--") + 1])
LOOK = "--look" in sys.argv
LONG = 17.6                                             # cm from the wrist to the tip of the middle finger, as her old one
UP_THE_ARM = 3.2                                        # cm of the wrist that go on under the cuff
FINGERS = ("thumb", "index", "middle", "ring", "pinky")


def service(name):
    import importlib
    return getattr(importlib.import_module(f"bl_ext.user_default.mpfb.services.{name.lower()}"), name)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.preferences.addon_enable(module="bl_ext.user_default.mpfb")
Human = service("HumanService")
body = Human.create_human(mask_helpers=False, detailed_helpers=True, extra_vertex_groups=True, feet_on_ground=False, scale=0.1, macro_detail_dict={
    "gender": 0.05, "age": 0.42, "muscle": 0.42, "weight": 0.40, "proportions": 0.7, "height": 0.5, "cupsize": 0.5, "firmness": 0.5,
    "race": {"asian": 0.0, "caucasian": 1.0, "african": 0.0}})
service("TargetService").bake_targets(body)              # first the shape, then the skeleton that is fitted to it (by the
                                                         # detailed helpers: without them it takes a default body's joints)
rig = Human.add_builtin_rig(body, "game_engine")
bpy.context.view_layer.update()                          # both were moved: only now their places are true
print("OURS body", len(body.data.vertices), "keys", len(body.data.shape_keys.key_blocks) if body.data.shape_keys else 0, "scale", body.scale[:], rig.scale[:])
print("OURS groups", [g.name for g in body.vertex_groups if "nail" in g.name.lower() or "hand" in g.name.lower() or g.name.endswith("_r")])

# the shape as it is now, without shape keys
view = bpy.context.evaluated_depsgraph_get()
bones = {b.name: (rig.matrix_world @ b.head_local, rig.matrix_world @ b.tail_local) for b in rig.data.bones}
mesh = bpy.data.meshes.new_from_object(body.evaluated_get(view), preserve_all_data_layers=True, depsgraph=view)
places = [body.matrix_world @ v.co for v in mesh.vertices]
names = {g.index: g.name for g in body.vertex_groups}
weights = [{names[g.group]: g.weight for g in v.groups if g.group in names} for v in mesh.vertices]
wrist, knuckle = bones["hand_r"][0], bones["middle_01_r"][0]
tip = bones["middle_03_r"][1]
along = (tip - wrist).normalized()
side = (bones["index_01_r"][0] - bones["pinky_01_r"][0]).normalized()
palm = along.cross(side).normalized()
if (bones["thumb_03_r"][1] - knuckle).dot(palm) < 0:     # the thumb stands a little out of the palm
    palm = -palm
side = along.cross(palm).normalized()                    # the thumb of the right hand is at +z, as in the game
turn = Matrix((along, palm, side))                      # x to the fingertips, y out of the palm, z to the thumb
size = LONG / (tip - wrist).length
seen = lambda p: turn @ (p - wrist) * size
of_hand = {n for n in bones if n.endswith("_r") and (n == "hand_r" or n.split("_")[0] in FINGERS)}
keep = []
for i, w in enumerate(weights):
    p = seen(places[i])
    mine = sum(v for n, v in w.items() if n in of_hand)
    if "body" in w and p.x > -UP_THE_ARM and mine + w.get("lowerarm_r", 0.0) > 0.5 and p.length < 30:
        keep.append(i)
new = {old: k for k, old in enumerate(keep)}
faces = [[new[v] for v in f.vertices] for f in mesh.polygons if all(v in new for v in f.vertices)]
print("OURS groups", sorted({n for w in weights for n in w if not n.endswith(("_l", "_r"))})[:60])
nails = [new[i] for i in keep if "fingernails" in weights[i]]
hand = bpy.data.meshes.new("hand")
hand.from_pydata([seen(places[i]) for i in keep], [], faces)
if sum(f.normal.dot(f.center - Vector((8, 0, 0))) for f in hand.polygons) < 0:
    hand.flip_normals()
thing = bpy.data.objects.new("hand", hand)
bpy.context.scene.collection.objects.link(thing)
for name in sorted(of_hand):
    group = thing.vertex_groups.new(name=name)
    for i in keep:
        w = weights[i].get(name, 0.0) + (weights[i].get("lowerarm_r", 0.0) if name == "hand_r" else 0.0)
        if w > 0.001:
            group.add([new[i]], w, "REPLACE")
print("OURS nails", len(nails))
print("OURS hand", len(hand.vertices), "points", len(hand.polygons), "faces, size", [round(max(v.co[a] for v in hand.vertices) - min(v.co[a] for v in hand.vertices), 1) for a in range(3)])
joints = {n: [list(seen(bones[n][0])), list(seen(bones[n][1]))] for n in sorted(of_hand)}
for n, (a, b) in joints.items():
    print("OURS joint", n, [round(v, 1) for v in a], [round(v, 1) for v in b])

# --- the picture of the skin -------------------------------------------------------------------------------------------------------------
WIDE, HIGH = 768, 768
flat = mesh.uv_layers.active.data
corners = {}                                            # (point, u, v) -> our point; a seam doubles it
tri = []
ours = [f for f in mesh.polygons if all(v in new for v in f.vertices)]
corner = lambda l: (round(flat[l].uv[0], 5), round(flat[l].uv[1], 5))
boss = {}                                               # the pieces the skin is cut into: what hangs together in MakeHuman's picture


def top(c):
    while boss.setdefault(c, c) != c:
        boss[c] = boss[boss[c]]
        c = boss[c]
    return c


for f in ours:
    for l in f.loop_indices[1:]:
        boss[top(corner(l))] = top(corner(f.loop_indices[0]))
pieces = {}
for c in list(boss):
    pieces.setdefault(top(c), []).append(c)
pieces = sorted(((np.min(v, axis=0), np.max(v, axis=0), k) for k, v in pieces.items()), key=lambda e: -np.prod(e[1] - e[0]))
big = pieces[0][1] - pieces[0][0]
lying = big[0] >= big[1]                                # the big piece fills the width, the others stand in the strip that is left
size = 0.98 / max(big)
strip = 0.98 - min(big) * size
put_at, x = {pieces[0][2]: (pieces[0][0], size, np.array((0.01, 0.01)))}, 0.01
for low, high, k in pieces[1:]:
    box = high - low
    fit = min(size, (strip - 0.02) / max(box[1 if lying else 0], 1e-6), (0.99 - x) / max(box[0 if lying else 1], 1e-6))
    at = np.array((x, 0.02 + min(big) * size)) if lying else np.array((0.02 + min(big) * size, x))
    put_at[k] = (low, fit, at)
    x += box[0 if lying else 1] * fit + 0.01
print("OURS pieces", [(np.round(h - l, 3).tolist(), round(put_at[k][1], 2)) for l, h, k in pieces])


def lies(l):                                            # where a corner lies in our picture
    low, fit, at = put_at[top(corner(l))]
    return (np.array(corner(l)) - low) * fit + at


for f in mesh.polygons:
    if not all(v in new for v in f.vertices):
        continue
    ring = []
    for v, l in zip(f.vertices, f.loop_indices):
        u = lies(l)
        key = (new[v], round(float(u[0]), 5), round(float(u[1]), 5))
        ring.append(corners.setdefault(key, len(corners)))
    for k in range(1, len(ring) - 1):
        tri.append((ring[0], ring[k], ring[k + 1]))
keys = list(corners)
spot = np.array([hand.vertices[k[0]].co[:] for k in keys])
up = np.array([hand.vertices[k[0]].normal[:] for k in keys])
uv = np.array([(k[1], k[2]) for k in keys])
a, b, c = (spot[[t[i] for t in tri]] for i in range(3))
if (np.einsum("ij,ij->i", np.cross(b - a, c - a), up[[t[0] for t in tri]]).sum()) < 0:
    tri = [(t[0], t[2], t[1]) for t in tri]
is_nail = np.zeros(len(keys)); nailed = set(nails)
for i, k in enumerate(keys):
    is_nail[i] = k[0] in nailed
print("OURS file", len(keys), "points", len(tri), "triangles")

where = np.zeros((HIGH, WIDE, 3)); facing = np.zeros((HIGH, WIDE, 3)); nail = np.zeros((HIGH, WIDE)); full = np.zeros((HIGH, WIDE), bool)
for t in tri:
    q = uv[list(t)] * (WIDE, HIGH)
    x0, y0 = np.floor(q.min(0)).astype(int) - 1
    x1, y1 = np.ceil(q.max(0)).astype(int) + 2
    x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, WIDE), min(y1, HIGH)
    gx, gy = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
    area = (q[1, 0] - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (q[1, 1] - q[0, 1])
    if abs(area) < 1e-9:
        continue
    w1 = ((gx - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (gy - q[0, 1])) / area
    w2 = ((q[1, 0] - q[0, 0]) * (gy - q[0, 1]) - (gx - q[0, 0]) * (q[1, 1] - q[0, 1])) / area
    w0 = 1 - w1 - w2
    slack = 1.5 / max(1.0, abs(area) ** 0.5)            # a little over the edge, so no seam shows
    inside = (w0 >= -slack) & (w1 >= -slack) & (w2 >= -slack)
    sure = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
    put = inside & (sure | ~full[y0:y1, x0:x1])
    w = np.stack([w0, w1, w2], -1)[put]
    where[y0:y1, x0:x1][put] = w @ spot[list(t)]
    facing[y0:y1, x0:x1][put] = w @ up[list(t)]
    nail[y0:y1, x0:x1][put] = w @ is_nail[list(t)]
    full[y0:y1, x0:x1] |= sure


def noise(p, size, seed):                               # soft spots, 0..1, the same in every run
    q = p / size
    i = np.floor(q).astype(np.int64)
    f = q - i
    f = f * f * (3 - 2 * f)
    total = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                n = (i[..., 0] + dx) * 374761393 + (i[..., 1] + dy) * 668265263 + (i[..., 2] + dz) * 2147483647 + seed * 144665
                n = (n ^ (n >> 13)) * 1274126177 & 0x7FFFFFFF
                share = (f[..., 0] if dx else 1 - f[..., 0]) * (f[..., 1] if dy else 1 - f[..., 1]) * (f[..., 2] if dz else 1 - f[..., 2])
                total = total + share * ((n ^ (n >> 16)) % 65536) / 65536
    return total


def off_line(p, line):                                  # how far from a line of points
    best = np.full(p.shape[:-1], 99.0)
    for a, b in zip(line, line[1:]):
        a, b = np.array(a, float), np.array(b, float)
        t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
        best = np.minimum(best, np.linalg.norm(p - (a + t[..., None] * (b - a)), axis=-1))
    return best


bell = lambda d, wide: np.exp(-(d / wide) ** 2)
mix = lambda colour, other, share: colour + (np.array(other, float) - colour) * share[..., None]
palmar = np.clip(facing[..., 1] * 1.4 + 0.5, 0, 1)      # 1 in the palm, 0 on the back
colour = np.ones((HIGH, WIDE, 3)) * (186, 142, 122)     # near her own, a pale girl's
colour = mix(colour, (198, 146, 126), palmar * 0.8)
colour = mix(colour, (170, 118, 100), 0.35 * noise(where, 1.6, 1))
colour = mix(colour, (208, 168, 148), 0.30 * noise(where, 0.7, 2))
colour *= 1 + 0.05 * (noise(where, 0.09, 3)[..., None] - 0.5) + 0.05 * (noise(where, 0.045, 4)[..., None] - 0.5)
P = {n: (np.array(a), np.array(b)) for n, (a, b) in joints.items()}
for finger in FINGERS:
    one, two, three = (P[f"{finger}_0{k}_r"] for k in (1, 2, 3))
    tip = three[1]
    colour = mix(colour, (204, 112, 98), 0.42 * bell(np.linalg.norm(where - tip, axis=-1), 1.25))
    for (at, end), red, wide in ((one, 0.34, 0.95), (two, 0.30, 0.75), (three, 0.20, 0.55)):
        way = (end - at) / np.linalg.norm(end - at)
        along_it = (where - at) @ way
        near = bell(np.linalg.norm(where - at, axis=-1), 1.25)
        colour = mix(colour, (188, 88, 74), 1.35 * red * bell(np.linalg.norm(where - at, axis=-1), wide) * (1 - 0.6 * palmar))
        if at is one[0] and finger != "thumb":          # where the fingers begin, one fold in the palm
            fold = bell(along_it - 1.5, 0.07) * palmar * (np.linalg.norm(where - at - way * 1.5, axis=-1) < 1.4)
            colour = mix(colour, (138, 78, 66), 0.55 * fold)
            continue
        shake = 0.05 * (noise(where, 0.35, 7) - 0.5)
        folds = bell(along_it + shake, 0.055) + 0.6 * bell(along_it + shake + 0.22, 0.045)
        colour = mix(colour, (134, 76, 64), 0.60 * folds * near * palmar)
        lines = bell(along_it, 0.42) * (0.5 + 0.5 * np.cos((along_it + 2 * shake) * 2 * np.pi / 0.21)) ** 3
        colour = mix(colour, (138, 86, 72), 0.42 * lines * near * (1 - palmar))
    if finger != "thumb":                               # sinews and a vein on the back
        root = one[0] - np.array((0, 0.7, 0))
        colour = mix(colour, (216, 176, 156), 0.22 * bell(off_line(where, [(1.5, -1.4, root[2] * 0.35), root]), 0.28) * (1 - palmar))
        colour = mix(colour, (134, 122, 124), 0.20 * bell(off_line(where, [(0.5, -1.4, root[2] * 0.2 + 0.7), (4.5, -1.8, root[2] * 0.6 + 0.9), root + (0.4, 0, 0.9)]), 0.16) * (1 - palmar))
flatly = where * (1, 0, 1)
for line, dark, wide in (([(8.6, 0, 3.0), (7.6, 0, 1.2), (7.2, 0, -1.0), (7.6, 0, -3.2)], 0.45, 0.075), ([(7.6, 0, 3.3), (6.6, 0, 1.6), (5.6, 0, -0.6), (4.6, 0, -2.6)], 0.42, 0.07),
                         ([(7.4, 0, 3.2), (6.0, 0, 1.7), (4.0, 0, 0.8), (1.6, 0, 0.7)], 0.50, 0.08), ([(0.3, 0, 2.2), (0.1, 0, 0), (0.3, 0, -2.2)], 0.35, 0.07), ([(-0.3, 0, 2.2), (-0.5, 0, 0), (-0.3, 0, -2.2)], 0.22, 0.06)):
    colour = mix(colour, (142, 80, 68), dark * bell(off_line(flatly, line) + 0.03 * noise(where, 0.4, 9), wide) * np.clip(palmar * 2 - 1, 0, 1))
nail_in = np.clip((nail - 0.55) / 0.3, 0, 1)
colour = mix(colour, (120, 66, 58), 0.55 * np.clip(1 - np.abs(nail - 0.45) / 0.35, 0, 1))
colour = mix(colour, (218, 164, 150), 0.85 * nail_in)
for finger in FINGERS:
    a, b = P[f"{finger}_03_r"]
    colour = mix(colour, (232, 214, 200), 0.75 * nail_in * bell(np.linalg.norm(where - b, axis=-1), 0.22))
# painted shadows, as the disc's pictures have them: along the sides of the fingers, in the hollow of the hand, at the wrist
on_finger = np.clip((where[..., 0] - 7.8) / 2.0, 0, 1)
sideways = np.abs(facing[..., 2]) ** 1.5
shadow = 0.42 * sideways * on_finger + 0.22 * sideways * (1 - on_finger)
shadow += 0.20 * bell(np.linalg.norm((where - np.array((6.5, 0.5, -0.3))) * (0.6, 1.0, 0.8), axis=-1), 2.2) * palmar
shadow += 0.25 * np.clip((0.6 - where[..., 0]) / 2.5, 0, 1)
colour = mix(colour, (92, 48, 42), np.clip(shadow, 0, 0.7))
colour = np.clip(colour * 0.90, 0, 255)                 # as dark as her own skin in the same light
for _ in range(6):                                      # the empty part takes the colour next to it
    for axis, step in ((0, 1), (0, -1), (1, 1), (1, -1)):
        near, had = np.roll(colour, step, axis), np.roll(full, step, axis)
        take = had & ~full
        colour[take] = near[take]
        full = full | take
colour[~full] = (186, 142, 122)
pixels = np.round(colour).astype(np.uint8)
image = bpy.data.images.new("skin", WIDE, HIGH, alpha=False)
image.pixels.foreach_set(np.concatenate([pixels / 255.0, np.ones((HIGH, WIDE, 1))], -1).astype(np.float32).ravel())
image.filepath_raw = str(OUT / "skin.png")
image.file_format = "PNG"
image.save()

# --- the file for the game ---------------------------------------------------------------------------------------------------------------
chain = ["hand_r"] + [f"{f}_0{k}_r" for f in FINGERS for k in (1, 2, 3)]
data = struct.pack("<4s6I", b"RH15", 1, len(keys), len(tri), len(chain), WIDE, HIGH)
for i, n in enumerate(chain):
    parent = -1 if i == 0 else 0 if n.endswith("1_r") else i - 1
    data += struct.pack("<i6f", parent, *joints[n][0], *joints[n][1])
for i, k in enumerate(keys):
    held = sorted(((g.weight, chain.index(thing.vertex_groups[g.group].name)) for g in hand.vertices[k[0]].groups), reverse=True)[:4]
    total = sum(w for w, _ in held) or 1.0
    held = [(w / total, j) for w, j in held] + [(0.0, 0)] * (4 - len(held))
    data += struct.pack("<8f4f4B", *spot[i], *up[i], uv[i][0], uv[i][1], *(w for w, _ in held), *(j for _, j in held))
data += np.array(tri, np.uint16).tobytes() + pixels.tobytes()
(OUT / "hand.rh15").write_bytes(data)
print("OURS written", len(data) >> 10, "kB")
for other in (body, rig):
    bpy.data.objects.remove(other, do_unlink=True)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / "hand.blend"))

if LOOK:
    for f in hand.polygons:
        f.use_smooth = True
    smooth = thing.modifiers.new("smooth", "SUBSURF")
    smooth.levels = smooth.render_levels = 1
    skin = bpy.data.materials.new("skin")
    skin.use_nodes = True
    layer = hand.uv_layers.new(name="skin")
    for new_face, old_face in zip(hand.polygons, ours):
        there = {new[v]: lies(l) for v, l in zip(old_face.vertices, old_face.loop_indices)}
        for l in new_face.loop_indices:
            layer.data[l].uv = there[hand.loops[l].vertex_index]
    paint = skin.node_tree.nodes.new("ShaderNodeTexImage"); paint.image = image
    skin.node_tree.links.new(paint.outputs["Color"], skin.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    skin.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.55
    hand.materials.append(skin)
    scene = bpy.context.scene
    world = bpy.data.worlds.new("w"); scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.06, 0.08, 1)
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); sun.data.energy = 3.5; sun.rotation_euler = (0.7, 0.5, 0.3)
    scene.collection.objects.link(sun)
    eye = bpy.data.objects.new("eye", bpy.data.cameras.new("eye")); eye.data.type = "ORTHO"; eye.data.ortho_scale = 26
    scene.collection.objects.link(eye); scene.camera = eye
    scene.render.engine = "CYCLES"; scene.cycles.samples = 8; scene.cycles.device = "CPU"
    scene.render.resolution_x = scene.render.resolution_y = 480
    scene.render.threads_mode = "FIXED"; scene.render.threads = 3
    for name, way in (("palm", (0, 1, 0)), ("back", (0, -1, 0))):
        way = Vector(way).normalized()
        eye.location = Vector((7, 0, 0)) + way * 60
        up = Vector((0, 0, 1)) if abs(way.z) < 0.9 else Vector((0, 1, 0))
        right = up.cross(way).normalized()
        eye.matrix_world = Matrix.Translation(eye.location) @ Matrix((right, way.cross(right), way)).transposed().to_4x4()
        sun.rotation_euler = (way + Vector((0.5, 0.3, 0.5))).to_track_quat("Z", "Y").to_euler()
        scene.render.filepath = str(OUT / f"look-{name}.png")
        bpy.ops.render.render(write_still=True)

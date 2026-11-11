"""Cinematic origami v2: 3 folds, wide ribbon, white cover, v2 star.

A visual-effects sequence.  It intentionally uses staged model handoffs, but
matches the width and center of the folded strip and covers the ribbon-to-
pentagon change with a white paper flap.
"""
import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "cinematic_origami_v2.blend")
PREVIEW = os.path.join(ROOT, "previews_cinematic_v2")
TEX = os.path.join(ROOT, "assets", "uv_test_grid.png")
STAR_BLEND = os.path.join(ROOT, "blender", "lucky_star_v2.blend")

W, H = 12.0, 6.75
BAND = H / 8.0
STRIP_CENTER = -H / 2 + BAND / 2.0
STRIP_W = BAND
R = 3.0
FRAMES = 156


def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def look_at(obj, target=Vector((0, 0, 0))):
    obj.rotation_euler = (target - obj.location).to_track_quat("-Z", "Y").to_euler()


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)


def material(name, color, image=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    p.inputs["Roughness"].default_value = 0.78
    p.inputs["Metallic"].default_value = 0.0
    if image:
        t = m.node_tree.nodes.new("ShaderNodeTexImage")
        t.image = image
        m.node_tree.links.new(t.outputs["Color"], p.inputs["Base Color"])
    else:
        p.inputs["Base Color"].default_value = color
        if "Emission Color" in p.inputs:
            p.inputs["Emission Color"].default_value = color
            p.inputs["Emission Strength"].default_value = 0.32
    return m


def make_sheet(front, back):
    nx, ny = 8, 48
    verts, faces, uvs = [], [], []
    for j in range(ny + 1):
        v = j / ny
        for i in range(nx + 1):
            u = i / nx
            verts.append((-W / 2 + u * W, -H / 2 + v * H, 0.0))
            uvs.append((u, v))
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            faces.append((a, a + 1, a + nx + 2, a + nx + 1))
    mesh = bpy.data.meshes.new("PaperSheetV2Mesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("PaperSheetV2", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(front)
    obj.data.materials.append(back)
    uv = mesh.uv_layers.new(name="PaperUV")
    for poly in mesh.polygons:
        for li in poly.loop_indices:
            uv.data[li].uv = uvs[mesh.loops[li].vertex_index]
    solid = obj.modifiers.new("SheetThickness", "SOLIDIFY")
    solid.thickness = 0.008
    solid.offset = 0.0
    solid.material_offset = 1
    solid.use_even_offset = False
    return obj


def apply_folds(y, a1, a2, a3):
    """Cumulative horizontal folds around y=0, -H/4, -3H/8."""
    z = 0.0
    for hinge, angle in ((0.0, a1), (-H / 4, a2), (-3 * H / 8, a3)):
        if angle <= 1e-7 or y <= hinge:
            continue
        dy, dz = y - hinge, z
        c, s = math.cos(angle), math.sin(angle)
        y, z = hinge + dy * c - dz * s, dy * s + dz * c
    return y, z


def add_sheet_keys(obj):
    obj.shape_key_add(name="Basis", from_mix=False)
    stages = []
    for fold in range(3):
        for deg in (30, 60, 90, 120, 150, 180):
            angles = [0.0, 0.0, 0.0]
            for k in range(fold):
                angles[k] = math.pi
            angles[fold] = math.radians(deg)
            stages.append((f"F{fold + 1}_{deg}", angles))
    for name, angles in stages:
        key = obj.shape_key_add(name=name, from_mix=False)
        for i, v in enumerate(obj.data.vertices):
            y, z = apply_folds(v.co.y, *angles)
            key.data[i].co = (v.co.x, y, z + (0.002 * len(stages)))
    return [s[0] for s in stages]


def key_shape(obj, name, frame, value):
    k = obj.data.shape_keys.key_blocks[name]
    k.value = value
    k.keyframe_insert(data_path="value", frame=frame)


def animate_sheet(obj, names):
    for n in names:
        key_shape(obj, n, 1, 0.0)
        key_shape(obj, n, 10, 0.0)
    frame = 10
    prev = None
    for n in names:
        if prev:
            for other in names:
                key_shape(obj, other, frame, 1.0 if other == prev else 0.0)
            frame += 2
            for other in names:
                key_shape(obj, other, frame, 1.0 if other == n else 0.0)
        else:
            for other in names:
                key_shape(obj, other, frame, 1.0 if other == n else 0.0)
        prev = n
        frame += 2
    for other in names:
        key_shape(obj, other, frame, 1.0 if other == names[-1] else 0.0)
    return frame


def make_ribbon(back):
    count, across = 110, 4
    mesh = bpy.data.meshes.new("WideRibbonMesh")
    verts, faces = [], []
    for j in range(across + 1):
        for i in range(count + 1):
            s = i / count
            u = j / across - 0.5
            verts.append((-W / 2 + s * W, STRIP_CENTER + u * STRIP_W, 0.035))
    for j in range(across):
        for i in range(count):
            a = j * (count + 1) + i
            faces.append((a, a + 1, a + count + 2, a + count + 1))
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("WideRibbon", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(back)
    solid = obj.modifiers.new("RibbonThickness", "SOLIDIFY")
    solid.thickness = 0.008
    solid.offset = 0.0
    solid.material_offset = 0
    solid.use_even_offset = False
    obj.shape_key_add(name="Basis", from_mix=False)
    curl = obj.shape_key_add(name="Curl", from_mix=False)
    coin = obj.shape_key_add(name="Coin", from_mix=False)

    def set_shape(key, mode):
        for j in range(across + 1):
            for i in range(count + 1):
                idx = j * (count + 1) + i
                s = i / count
                u = j / across - 0.5
                if mode == "coin":
                    ang = -math.pi / 2 + s * math.pi * 2 * 1.12
                    r = 1.55
                    width = .78
                    z = 0.04 + 0.028 * j
                else:
                    ang = -math.pi / 2 + s * math.pi * 2 * 1.25
                    r = 2.55 * (1.0 - 0.08 * s)
                    width = lerp(STRIP_W, 1.15, smooth(s))
                    z = 0.04 + 0.12 * math.sin(s * math.pi * 2)
                x = math.cos(ang) * r
                y = math.sin(ang) * r
                nx, ny = -y, x
                nl = math.hypot(nx, ny) or 1.0
                key.data[idx].co = (x + nx / nl * u * width,
                                    y + ny / nl * u * width, z)

    def lerp(a, b, t):
        return a + (b - a) * t

    set_shape(curl, "curl")
    set_shape(coin, "coin")
    return obj, curl, coin


def make_cover_pentagon(back):
    verts = []
    for i in range(5):
        a = math.radians(54 + 72 * i)
        verts.append((math.cos(a) * R, math.sin(a) * R, 0.0))
    mesh = bpy.data.meshes.new("WhiteCoverPentagonMesh")
    mesh.from_pydata(verts, [], [(0, 1, 2, 3, 4)])
    mesh.update()
    obj = bpy.data.objects.new("WhiteCoverPentagon", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(back)
    solid = obj.modifiers.new("CoverThickness", "SOLIDIFY")
    solid.thickness = 0.06
    solid.offset = 0.0
    solid.material_offset = 0
    return obj


def append_star():
    with bpy.data.libraries.load(STAR_BLEND, link=False) as (src, dst):
        dst.objects = ["LuckyPaperStar"]
    star = dst.objects[0]
    bpy.context.collection.objects.link(star)
    for mat in star.data.materials:
        if mat and mat.use_nodes:
            p = mat.node_tree.nodes.get("Principled BSDF")
            if p:
                p.inputs["Base Color"].default_value = (1.0, 0.98, 0.94, 1.0)
                p.inputs["Roughness"].default_value = 0.78
                if "Emission Strength" in p.inputs:
                    p.inputs["Emission Strength"].default_value = 0.35
    return star


def setup():
    scene = bpy.context.scene
    scene.frame_start = 1
    scene.frame_end = FRAMES
    scene.render.fps = 24
    scene.render.resolution_x = 1200
    scene.render.resolution_y = 900
    scene.render.resolution_percentage = 100
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.film_transparent = False
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.0, 0.0, 0.0, 1.0)
    bg.inputs["Strength"].default_value = 0.30
    for name, loc, energy, size in (
        ("Key", (-6, -9, 12), 1500, 11),
        ("Fill", (8, -6, 9), 900, 10),
        ("Back", (0, 7, -10), 1000, 9),
    ):
        bpy.ops.object.light_add(type="AREA", location=loc)
        obj = bpy.context.object
        obj.name = name
        obj.data.energy = energy
        obj.data.size = size
        look_at(obj)
    bpy.ops.object.camera_add(location=(0, 0, 18))
    cam = bpy.context.object
    cam.name = "CinematicV2Front"
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 14.5
    cam.rotation_euler = (0, 0, 0)
    scene.camera = cam
    bpy.ops.object.camera_add(location=(-7, -11, 8))
    side = bpy.context.object
    side.name = "CinematicV2_34"
    look_at(side)
    side.data.type = "PERSP"
    side.data.lens = 55
    return cam, side


def set_visibility(obj, start, end):
    obj.hide_render = True
    obj.hide_viewport = True
    obj.keyframe_insert(data_path="hide_render", frame=1)
    obj.keyframe_insert(data_path="hide_viewport", frame=1)
    obj.hide_render = False
    obj.hide_viewport = False
    obj.keyframe_insert(data_path="hide_render", frame=start)
    obj.keyframe_insert(data_path="hide_viewport", frame=start)
    obj.hide_render = True
    obj.hide_viewport = True
    obj.keyframe_insert(data_path="hide_render", frame=end)
    obj.keyframe_insert(data_path="hide_viewport", frame=end)


def main():
    clear()
    image = bpy.data.images.load(TEX, check_existing=True)
    front = material("PaperFront", (0, 0, 0, 1), image)
    back = material("PaperBack", (0.98, 0.97, 0.93, 1))
    sheet = make_sheet(front, back)
    names = add_sheet_keys(sheet)
    sheet_end = animate_sheet(sheet, names)
    handoff = sheet_end + 4
    # Show the sheet from frame 1 and hide it at the handoff.
    sheet.hide_render = False
    sheet.hide_viewport = False
    sheet.keyframe_insert(data_path="hide_render", frame=1)
    sheet.keyframe_insert(data_path="hide_viewport", frame=1)
    sheet.hide_render = True
    sheet.hide_viewport = True
    sheet.keyframe_insert(data_path="hide_render", frame=handoff)
    sheet.keyframe_insert(data_path="hide_viewport", frame=handoff)

    ribbon, curl, coin = make_ribbon(back)
    set_visibility(ribbon, handoff, 118)
    for k, frames in ((curl, (handoff + 4, 78)), (coin, (78, 94))):
        k.value = 0.0
        k.keyframe_insert(data_path="value", frame=1)
        k.value = 1.0
        k.keyframe_insert(data_path="value", frame=frames[1])
    # Keep Flat visible at handoff.
    curl.value = 0.0
    curl.keyframe_insert(data_path="value", frame=handoff)
    curl.value = 1.0
    curl.keyframe_insert(data_path="value", frame=86)
    coin.value = 0.0
    coin.keyframe_insert(data_path="value", frame=86)
    coin.value = 1.0
    coin.keyframe_insert(data_path="value", frame=100)

    cover = make_cover_pentagon(back)
    cover.hide_render = True
    cover.hide_viewport = True
    cover.scale = (0.02, 0.02, 0.02)
    cover.keyframe_insert(data_path="hide_render", frame=1)
    cover.keyframe_insert(data_path="hide_viewport", frame=1)
    cover.keyframe_insert(data_path="scale", frame=1)
    cover.hide_render = False
    cover.hide_viewport = False
    cover.keyframe_insert(data_path="hide_render", frame=96)
    cover.keyframe_insert(data_path="hide_viewport", frame=96)
    cover.scale = (1, 1, 1)
    cover.keyframe_insert(data_path="scale", frame=108)
    cover.hide_render = True
    cover.hide_viewport = True
    cover.keyframe_insert(data_path="hide_render", frame=108)
    cover.keyframe_insert(data_path="hide_viewport", frame=108)

    star = append_star()
    star.scale = (1, 1, 1)
    star.hide_render = True
    star.hide_viewport = True
    star.keyframe_insert(data_path="hide_render", frame=1)
    star.keyframe_insert(data_path="hide_viewport", frame=1)
    star.hide_render = False
    star.hide_viewport = False
    star.keyframe_insert(data_path="hide_render", frame=108)
    star.keyframe_insert(data_path="hide_viewport", frame=108)
    star.scale = (1, 1, 1)
    star.keyframe_insert(data_path="scale", frame=132)
    star.scale = (0.001, 0.001, 0.001)
    star.keyframe_insert(data_path="scale", frame=148)
    for k in ("HalfInflated", "FullyInflated"):
        star.data.shape_keys.key_blocks[k].value = 0.0
        star.data.shape_keys.key_blocks[k].keyframe_insert(
            data_path="value", frame=108)
    star.data.shape_keys.key_blocks["HalfInflated"].value = 1.0
    star.data.shape_keys.key_blocks["HalfInflated"].keyframe_insert(
        data_path="value", frame=120)
    star.data.shape_keys.key_blocks["FullyInflated"].value = 1.0
    star.data.shape_keys.key_blocks["FullyInflated"].keyframe_insert(
        data_path="value", frame=132)

    cams = setup()
    os.makedirs(PREVIEW, exist_ok=True)
    for f in (1, 16, 28, 40, 52, 64, 76, 88, 96, 102, 108, 116, 124, 134, 146):
        bpy.context.scene.frame_set(f)
        for cam in cams:
            bpy.context.scene.camera = cam
            bpy.context.scene.render.filepath = os.path.join(
                PREVIEW, f"v2_f{f:03d}_{cam.name}.png")
            bpy.ops.render.render(write_still=True)
    bpy.context.scene.camera = cams[0]
    bpy.context.scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)
    print("SAVED", BLEND, "handoff", handoff, "sheet_end", sheet_end)


if __name__ == "__main__":
    main()

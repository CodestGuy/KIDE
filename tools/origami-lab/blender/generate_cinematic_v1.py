"""Cinematic origami prototype: fold, curl, pentagon, v2 star.

This is a visual-effects prototype, not a physical fold simulator.  The four
representations overlap only at matched silhouettes:
  folded sheet -> curled ribbon -> pentagon pack -> existing v2 star.
"""
import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "cinematic_origami_v1.blend")
PREVIEW = os.path.join(ROOT, "previews_cinematic_v1")
TEX = os.path.join(ROOT, "assets", "uv_test_grid.png")
STAR_BLEND = os.path.join(ROOT, "blender", "lucky_star_v2.blend")

W, H = 12.0, 6.75
R = 3.0
FRAMES = 144


def look_at(obj, target=Vector((0, 0, 0))):
    obj.rotation_euler = (target - obj.location).to_track_quat("-Z", "Y").to_euler()


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)


def mat(name, color, image=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    p.inputs["Roughness"].default_value = 0.82
    p.inputs["Metallic"].default_value = 0.0
    if image:
        t = m.node_tree.nodes.new("ShaderNodeTexImage")
        t.image = image
        m.node_tree.links.new(t.outputs["Color"], p.inputs["Base Color"])
    else:
        p.inputs["Base Color"].default_value = color
    return m


def plane_half(name, y0, y1, v0, v1, image, front, back):
    mesh = bpy.data.meshes.new(name + "Mesh")
    verts = [(-W / 2, y0, 0.0), (W / 2, y0, 0.0),
             (W / 2, y1, 0.0), (-W / 2, y1, 0.0)]
    mesh.from_pydata(verts, [], [(0, 1, 2, 3)])
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(front)
    obj.data.materials.append(back)
    uv = mesh.uv_layers.new(name="UVMap")
    uvs = [(0, v0), (1, v0), (1, v1), (0, v1)]
    for i, li in enumerate(mesh.polygons[0].loop_indices):
        uv.data[li].uv = uvs[i]
    solid = obj.modifiers.new("Thickness", "SOLIDIFY")
    solid.thickness = 0.012
    solid.offset = 0.0
    solid.material_offset = 1
    return obj


def key_visibility(obj, start, end):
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


def ribbon(back):
    count, across = 96, 3
    mesh = bpy.data.meshes.new("CurledRibbonMesh")
    verts, faces = [], []
    for j in range(across + 1):
        for i in range(count + 1):
            s = i / count
            v = j / across
            x = -W / 2 + s * W
            y = (v - 0.5) * 0.65
            verts.append((x, y, 0.04))
    for j in range(across):
        for i in range(count):
            a = j * (count + 1) + i
            faces.append((a, a + 1, a + count + 2, a + count + 1))
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("CurledRibbon", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(back)
    solid = obj.modifiers.new("RibbonThickness", "SOLIDIFY")
    solid.thickness = 0.006
    solid.offset = 0.0
    solid.material_offset = 0
    for p in mesh.polygons:
        p.use_smooth = False
    obj.shape_key_add(name="Basis", from_mix=False)
    curl = obj.shape_key_add(name="Curl", from_mix=False)
    coin = obj.shape_key_add(name="Coin", from_mix=False)

    def set_shape(key, mode):
        for j in range(across + 1):
            for i in range(count + 1):
                idx = j * (count + 1) + i
                s = i / count
                v = j / across - 0.5
                if mode == "coin":
                    ang = -math.pi / 2 + s * math.pi * 2 * 1.15
                    r = lerp(2.5, 1.35, smooth(s)) if False else 1.45
                    x, y = math.cos(ang) * r, math.sin(ang) * r
                    width = 0.75
                    z = 0.04 + 0.025 * j
                else:
                    ang = -math.pi / 2 + s * math.pi * 2 * 1.35
                    r = 2.7 * (1.0 - 0.12 * s)
                    x, y = math.cos(ang) * r, math.sin(ang) * r
                    width = lerp(0.65, 1.1, smooth(s))
                    z = 0.04 + 0.08 * math.sin(s * math.pi * 2)
                # width orthogonal to the local loop, enough for a paper ribbon
                nx, ny = -y, x
                nl = math.hypot(nx, ny) or 1
                key.data[idx].co = (x + nx / nl * v * width,
                                    y + ny / nl * v * width, z)

    def lerp(a, b, t):
        return a + (b - a) * t

    def smooth(t):
        t = max(0.0, min(1.0, t))
        return t * t * (3 - 2 * t)

    set_shape(curl, "curl")
    set_shape(coin, "coin")
    obj.hide_render = True
    obj.hide_viewport = True
    obj.keyframe_insert(data_path="hide_render", frame=1)
    obj.keyframe_insert(data_path="hide_viewport", frame=1)
    return obj, curl, coin


def make_pentagon(back):
    verts = []
    for i in range(5):
        a = math.radians(54 + 72 * i)
        verts.append((math.cos(a) * R, math.sin(a) * R, 0.0))
    mesh = bpy.data.meshes.new("FlatPentagonMesh")
    mesh.from_pydata(verts, [], [(0, 1, 2, 3, 4)])
    mesh.update()
    obj = bpy.data.objects.new("FlatPentagon", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(back)
    solid = obj.modifiers.new("PentagonThickness", "SOLIDIFY")
    solid.thickness = 0.08
    solid.offset = 0.0
    solid.material_offset = 0
    return obj


def append_star():
    with bpy.data.libraries.load(STAR_BLEND, link=False) as (src, dst):
        dst.objects = ["LuckyPaperStar"]
    star = dst.objects[0]
    bpy.context.collection.objects.link(star)
    star.hide_render = True
    star.hide_viewport = True
    star.keyframe_insert(data_path="hide_render", frame=1)
    star.keyframe_insert(data_path="hide_viewport", frame=1)
    return star


def setup():
    scene = bpy.context.scene
    scene.frame_start = 1
    scene.frame_end = FRAMES
    scene.render.fps = 24
    scene.render.resolution_x = 1200
    scene.render.resolution_y = 900
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = False
    scene.render.engine = "BLENDER_EEVEE"
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.0, 0.0, 0.0, 1.0)
    bg.inputs["Strength"].default_value = 0.18

    for name, loc, energy, size in (
        ("Key", (-6, -8, 12), 1300, 10),
        ("Fill", (8, -5, 8), 750, 9),
        ("Rim", (0, 7, 10), 900, 8),
        ("Back", (0, 1, -9), 800, 8),
    ):
        bpy.ops.object.light_add(type="AREA", location=loc)
        obj = bpy.context.object
        obj.name = name
        obj.data.energy = energy
        obj.data.size = size
        look_at(obj)

    bpy.ops.object.camera_add(location=(0, 0, 18))
    cam = bpy.context.object
    cam.name = "CinematicFront"
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 14.5
    cam.rotation_euler = (0, 0, 0)
    scene.camera = cam

    bpy.ops.object.camera_add(location=(-6, -10, 8))
    cam2 = bpy.context.object
    cam2.name = "Cinematic34"
    look_at(cam2)
    cam2.data.type = "PERSP"
    cam2.data.lens = 55
    return cam, cam2


def key_shape(obj, name, frame, value):
    block = obj.data.shape_keys.key_blocks[name]
    block.value = value
    block.keyframe_insert(data_path="value", frame=frame)


def main():
    clear()
    image = bpy.data.images.load(TEX, check_existing=True)
    front = mat("Front", (0, 0, 0, 1), image)
    back = mat("Back", (0.96, 0.96, 0.93, 1))
    top = plane_half("PaperTop", 0.0, H / 2, 0.5, 1.0, image, front, back)
    bottom = plane_half("PaperBottom", -H / 2, 0.0, 0.0, 0.5, image, front, back)
    # Fold the top half over the stationary bottom half.  This produces a real
    # 180-degree paper fold, a white backside and a half-height stack.
    top.rotation_euler[0] = 0.0
    top.keyframe_insert(data_path="rotation_euler", frame=12)
    top.rotation_euler[0] = math.pi
    top.keyframe_insert(data_path="rotation_euler", frame=36)
    top.keyframe_insert(data_path="rotation_euler", frame=46)
    for obj in (top, bottom):
        obj.hide_render = False
        obj.hide_viewport = False
        obj.keyframe_insert(data_path="hide_render", frame=1)
        obj.keyframe_insert(data_path="hide_viewport", frame=1)
        obj.location.y = 0.0
        obj.keyframe_insert(data_path="location", frame=36)
        obj.location.y = H / 4
        obj.keyframe_insert(data_path="location", frame=48)
        obj.hide_render = True
        obj.hide_viewport = True
        obj.keyframe_insert(data_path="hide_render", frame=48)
        obj.keyframe_insert(data_path="hide_viewport", frame=48)

    ribbon_obj, curl, coin = ribbon(back)
    key_visibility(ribbon_obj, 44, 100)
    for block, frames in ((curl, (56, 84)), (coin, (84, 96))):
        block.value = 0.0
        block.keyframe_insert(data_path="value", frame=1)
        block.value = 1.0
        block.keyframe_insert(data_path="value", frame=frames[1])
    # Curl is the only active ribbon shape from 56 to 84; then Coin takes over.
    curl.value = 0.0
    curl.keyframe_insert(data_path="value", frame=56)
    curl.value = 1.0
    curl.keyframe_insert(data_path="value", frame=84)
    coin.value = 0.0
    coin.keyframe_insert(data_path="value", frame=84)
    coin.value = 1.0
    coin.keyframe_insert(data_path="value", frame=96)

    penta = make_pentagon(back)
    penta.hide_render = True
    penta.hide_viewport = True
    penta.scale = (0.01, 0.01, 0.01)
    penta.keyframe_insert(data_path="hide_render", frame=1)
    penta.keyframe_insert(data_path="hide_viewport", frame=1)
    penta.keyframe_insert(data_path="scale", frame=1)
    penta.hide_render = False
    penta.hide_viewport = False
    penta.keyframe_insert(data_path="hide_render", frame=92)
    penta.keyframe_insert(data_path="hide_viewport", frame=92)
    penta.scale = (1, 1, 1)
    penta.keyframe_insert(data_path="scale", frame=100)
    penta.hide_render = True
    penta.hide_viewport = True
    penta.keyframe_insert(data_path="hide_render", frame=100)
    penta.keyframe_insert(data_path="hide_viewport", frame=100)

    star = append_star()
    star.scale = (1, 1, 1)
    star.hide_render = False
    star.hide_viewport = False
    star.keyframe_insert(data_path="hide_render", frame=100)
    star.keyframe_insert(data_path="hide_viewport", frame=100)
    star.hide_render = True
    star.hide_viewport = True
    star.keyframe_insert(data_path="hide_render", frame=FRAMES)
    star.keyframe_insert(data_path="hide_viewport", frame=FRAMES)
    for key in ("HalfInflated", "FullyInflated"):
        star.data.shape_keys.key_blocks[key].value = 0.0
        star.data.shape_keys.key_blocks[key].keyframe_insert(
            data_path="value", frame=100)
    star.data.shape_keys.key_blocks["HalfInflated"].value = 1.0
    star.data.shape_keys.key_blocks["HalfInflated"].keyframe_insert(
        data_path="value", frame=112)
    star.data.shape_keys.key_blocks["FullyInflated"].value = 1.0
    star.data.shape_keys.key_blocks["FullyInflated"].keyframe_insert(
        data_path="value", frame=124)
    star.scale = (0.001, 0.001, 0.001)
    star.keyframe_insert(data_path="scale", frame=138)
    star.scale = (1, 1, 1)
    star.keyframe_insert(data_path="scale", frame=128)

    cams = setup()
    os.makedirs(PREVIEW, exist_ok=True)
    scene = bpy.context.scene
    for frame in (1, 18, 30, 42, 54, 66, 78, 88, 96, 104, 114, 124, 136, 142):
        scene.frame_set(frame)
        for cam in cams:
            scene.camera = cam
            scene.render.filepath = os.path.join(
                PREVIEW, f"cinematic_f{frame:03d}_{cam.name}.png")
            bpy.ops.render.render(write_still=True)
    scene.camera = cams[0]
    scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)
    print("SAVED", BLEND)


if __name__ == "__main__":
    main()

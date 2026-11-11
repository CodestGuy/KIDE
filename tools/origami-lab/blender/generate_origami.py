"""Generate the KIDE origami star lab scene.

Run with:
  blender.exe --background --factory-startup --python generate_origami.py

The scene is deliberately a real Blender project first.  Qt integration is a
later gate; this file only produces editable geometry, materials, animation,
and review renders.
"""

import math
import os
import sys

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND_PATH = os.path.join(ROOT, "blender", "origami_star.blend")
PREVIEW_DIR = os.path.join(ROOT, "previews")
TEXTURE_PATH = os.path.join(ROOT, "assets", "uv_test_grid.png")

W = 19.2
H = 10.8
BAND_H = H / 8.0
STRIP_W = BAND_H
FPS = 24
FRAME_END = 168


def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for block in list(bpy.data.meshes):
        if block.users == 0:
            bpy.data.meshes.remove(block)


def make_test_image():
    os.makedirs(os.path.dirname(TEXTURE_PATH), exist_ok=True)
    width, height = 512, 288
    image = bpy.data.images.new("IDE_UV_TestGrid", width, height, alpha=True)
    pixels = [0.0] * (width * height * 4)
    for y in range(height):
        for x in range(width):
            i = (y * width + x) * 4
            gx = x // 32
            gy = y // 32
            checker = ((gx + gy) % 2) == 0
            base = (0.12, 0.20, 0.29) if checker else (0.18, 0.31, 0.42)
            # numbered-looking colour bands and a bright UV grid
            if gy in (1, 4):
                base = (0.78, 0.30, 0.20)
            if gy == 6:
                base = (0.20, 0.55, 0.38)
            if x % 64 < 2 or y % 48 < 2:
                base = (0.90, 0.92, 0.95)
            if x < 10 or x > width - 11 or y < 8 or y > height - 9:
                base = (0.86, 0.72, 0.28)
            pixels[i:i + 4] = [base[0], base[1], base[2], 1.0]
    image.pixels.foreach_set(pixels)
    image.filepath_raw = TEXTURE_PATH
    image.file_format = "PNG"
    image.save()
    image.pack()
    return image


def make_materials(image):
    front = bpy.data.materials.new("PaperFrontMaterial")
    front.use_nodes = True
    nodes = front.node_tree.nodes
    links = front.node_tree.links
    principled = nodes.get("Principled BSDF")
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = image
    tex.interpolation = "Linear"
    links.new(tex.outputs["Color"], principled.inputs["Base Color"])
    principled.inputs["Roughness"].default_value = 0.82
    principled.inputs["Metallic"].default_value = 0.0

    back = bpy.data.materials.new("PaperBackMaterial")
    back.use_nodes = True
    p = back.node_tree.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (0.98, 0.98, 0.96, 1.0)
    p.inputs["Roughness"].default_value = 0.88
    p.inputs["Metallic"].default_value = 0.0
    if "Emission Color" in p.inputs:
        p.inputs["Emission Color"].default_value = (1.0, 1.0, 0.98, 1.0)
        p.inputs["Emission Strength"].default_value = 0.72
    return front, back


def make_sheet(front, back):
    nx, ny = 16, 48
    verts = []
    faces = []
    uvs = []
    for j in range(ny + 1):
        v = j / ny
        for i in range(nx + 1):
            u = i / nx
            verts.append((-W / 2 + u * W, -H / 2 + v * H, 0.0))
            uvs.append((u, v))
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            b = a + 1
            c = a + nx + 2
            d = a + nx + 1
            faces.append((a, b, c, d))
    mesh = bpy.data.meshes.new("PaperSheetMesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("PaperSheet", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(front)
    obj.data.materials.append(back)
    uv_layer = mesh.uv_layers.new(name="UVMap")
    for poly in mesh.polygons:
        for loop_index in poly.loop_indices:
            uv_layer.data[loop_index].uv = uvs[mesh.loops[loop_index].vertex_index]
    solid = obj.modifiers.new("PaperThickness", "SOLIDIFY")
    solid.thickness = 0.006
    solid.offset = 0.0
    solid.material_offset = 1
    solid.use_even_offset = False
    for p in mesh.polygons:
        p.use_smooth = False
    return obj


def apply_folds(y, a1, a2, a3):
    """Cumulative horizontal folds; return (y,z) for a point originally on y."""
    z = 0.0
    if a1 > 1e-8 and y > 0.0:
        c, s = math.cos(a1), math.sin(a1)
        y, z = y * c - z * s, y * s + z * c
    if a2 > 1e-8 and y > -H / 4:
        hinge = -H / 4
        yy, zz = y - hinge, z
        c, s = math.cos(a2), math.sin(a2)
        y, z = hinge + yy * c - zz * s, yy * s + zz * c
    if a3 > 1e-8 and y > -3 * H / 8:
        hinge = -3 * H / 8
        yy, zz = y - hinge, z
        c, s = math.cos(a3), math.sin(a3)
        y, z = hinge + yy * c - zz * s, yy * s + zz * c
    return y, z


def add_sheet_keys(obj):
    mesh = obj.data
    obj.shape_key_add(name="Basis", from_mix=False)
    stages = []
    for fold in range(3):
        for angle in (45, 90, 135, 180):
            angles = [0.0, 0.0, 0.0]
            for k in range(fold):
                angles[k] = math.pi
            angles[fold] = math.radians(angle)
            stages.append((f"Fold{fold + 1}_{angle}", angles))
    for name, angles in stages:
        key = obj.shape_key_add(name=name, from_mix=False)
        for i, v in enumerate(mesh.vertices):
            y, z = apply_folds(v.co.y, *angles)
            key.data[i].co = (v.co.x, y, z)
    return [s[0] for s in stages]


def make_path(kind, count=72):
    """Return a smooth strip centerline in the local XY plane."""
    pts = []
    if kind == "flat":
        for i in range(count + 1):
            s = i / count
            pts.append((-(W / 2) + s * W, -4.725, 0.02))
        return pts
    if kind == "loop":
        for i in range(count + 1):
            s = i / count
            angle = -math.pi / 2 + s * math.pi * 2 * 1.10
            r = 3.35
            pts.append((math.cos(angle) * r, math.sin(angle) * r, 0.10))
        return pts
    if kind in ("knot", "wrap"):
        turns = 1.20 if kind == "knot" else 1.65
        for i in range(count + 1):
            s = i / count
            angle = -math.pi / 2 + s * math.pi * 2 * turns
            r = (3.45 if kind == "knot" else 3.15) * (1.0 - 0.10 * s)
            z = 0.06 + 0.045 * round(s * (7 if kind == "wrap" else 3))
            pts.append((math.cos(angle) * r, math.sin(angle) * r, z))
        return pts
    if kind == "tail":
        for i in range(count + 1):
            s = i / count
            angle = -math.pi / 2 + s * math.pi * 2 * 1.8
            shrink = max(0.02, 1.0 - max(0.0, s - 0.76) / 0.24)
            r = 2.8 * shrink
            z = 0.04 + 0.06 * s
            pts.append((math.cos(angle) * r, math.sin(angle) * r, z))
        return pts
    raise ValueError(kind)


def strip_frame(points, i):
    n = len(points) - 1
    j0 = max(0, i - 1)
    j1 = min(n, i + 1)
    tx = points[j1][0] - points[j0][0]
    ty = points[j1][1] - points[j0][1]
    tl = math.hypot(tx, ty) or 1.0
    nx, ny = -ty / tl, tx / tl
    return nx, ny


def make_strip(front, back):
    count, across = 96, 4
    mesh = bpy.data.meshes.new("PaperStripMesh")
    verts = []
    faces = []
    uv_map = []
    for j in range(across + 1):
        for i in range(count + 1):
            s = i / count
            v = j / across
            x = -W / 2 + s * W
            y = -4.725 + (v - 0.5) * STRIP_W
            verts.append((x, y, 0.02))
            uv_map.append((s, 1.0 - v))
    for j in range(across):
        for i in range(count):
            a = j * (count + 1) + i
            b = a + 1
            c = a + count + 2
            d = a + count + 1
            faces.append((a, b, c, d))
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("PaperStrip", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(front)
    obj.data.materials.append(back)
    uv_layer = mesh.uv_layers.new(name="UVMap")
    for poly in mesh.polygons:
        for loop_index in poly.loop_indices:
            uv_layer.data[loop_index].uv = uv_map[mesh.loops[loop_index].vertex_index]
    solid = obj.modifiers.new("PaperThickness", "SOLIDIFY")
    solid.thickness = 0.008
    solid.offset = 0.0
    solid.material_offset = 1
    solid.use_even_offset = False
    for p in mesh.polygons:
        p.use_smooth = False
    obj.hide_render = True
    obj.hide_viewport = True
    return obj, count, across


def set_strip_shape(obj, count, across, points):
    # shape key vertices use the same vertex order as make_strip
    for j in range(across + 1):
        for i in range(count + 1):
            idx = j * (count + 1) + i
            nx, ny = strip_frame(points, i)
            v = j / across
            x = points[i][0] + nx * (v - 0.5) * STRIP_W
            y = points[i][1] + ny * (v - 0.5) * STRIP_W
            z = points[i][2]
            obj.data.shape_keys.key_blocks[-1].data[idx].co = (x, y, z)


def add_strip_keys(obj, count, across):
    obj.shape_key_add(name="Basis", from_mix=False)
    for kind in ("flat", "loop", "knot", "wrap", "tail"):
        obj.shape_key_add(name=kind.title(), from_mix=False)
        set_strip_shape(obj, count, across, make_path(kind, count))
    return ["Flat", "Loop", "Knot", "Wrap", "Tail"]


def make_star(back):
    # Ten boundary points, a front/back center and one intermediate ring.
    boundary = []
    for i in range(10):
        angle = -math.pi / 2 + i * math.pi / 5
        boundary.append((math.cos(angle), math.sin(angle)))
    verts = []
    for sx, sy in boundary:
        verts.append((sx * 3.2, sy * 3.2, 0.0))
    front_center = len(verts)
    verts.append((0.0, 0.0, 0.0))
    back_center = len(verts)
    verts.append((0.0, 0.0, -0.06))
    faces = []
    for i in range(10):
        faces.append((front_center, i, (i + 1) % 10))
        faces.append((back_center, (i + 1) % 10, i))
    mesh = bpy.data.meshes.new("LuckyStarMesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("LuckyStar", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(back)
    # side/back solidify gives a clean white paper thickness
    solid = obj.modifiers.new("StarThickness", "SOLIDIFY")
    solid.thickness = 0.10
    solid.offset = 0.0
    solid.material_offset = 0
    solid.use_even_offset = False
    for p in mesh.polygons:
        p.use_smooth = False
    obj.hide_render = True
    obj.hide_viewport = True
    return obj, boundary, front_center, back_center


def add_star_keys(obj, boundary, front_center, back_center):
    obj.shape_key_add(name="Basis", from_mix=False)
    obj.shape_key_add(name="StarFlat", from_mix=False)
    obj.shape_key_add(name="StarInflated", from_mix=False)
    for mode, name in ((0.58, "StarFlat"), (0.58, "StarInflated")):
        key = obj.data.shape_keys.key_blocks[name]
        for i, (sx, sy) in enumerate(boundary):
            # interpolate pentagon-like boundary -> star silhouette
            outer = 3.2
            inner = outer * (0.96 if name == "StarFlat" else 0.58)
            r = outer if i % 2 == 0 else inner
            key.data[i].co = (sx * r, sy * r, 0.0)
        bulge = 0.0 if name == "StarFlat" else 0.58
        key.data[front_center].co = (0.0, 0.0, bulge)
        key.data[back_center].co = (0.0, 0.0, -bulge)
    return ["StarFlat", "StarInflated"]


def key_shape(obj, name, frame, value):
    obj.data.shape_keys.key_blocks[name].value = value
    obj.data.shape_keys.key_blocks[name].keyframe_insert(
        data_path="value", frame=frame)


def animate_sheet(obj, names):
    for name in names:
        obj.data.shape_keys.key_blocks[name].value = 0.0
    obj.data.shape_keys.key_blocks["Basis"].value = 1.0
    for name in names:
        key_shape(obj, name, 1, 0.0)
    for name in names:
        key_shape(obj, name, 10, 0.0)
    frame = 10
    previous = None
    for name in names:
        if previous:
            for other in names:
                key_shape(obj, other, frame, 1.0 if other == previous else 0.0)
            frame += 4
            for other in names:
                key_shape(obj, other, frame, 1.0 if other == name else 0.0)
        else:
            for other in names:
                key_shape(obj, other, frame, 1.0 if other == name else 0.0)
        previous = name
        frame += 4
    for other in names:
        key_shape(obj, other, frame, 1.0 if other == names[-1] else 0.0)
    return frame


def animate_strip(obj, names, start):
    obj.hide_render = True
    obj.hide_viewport = True
    obj.keyframe_insert(data_path="hide_render", frame=1)
    obj.keyframe_insert(data_path="hide_viewport", frame=1)
    for name in names:
        obj.data.shape_keys.key_blocks[name].value = 0.0
    obj.data.shape_keys.key_blocks["Basis"].value = 1.0
    frames = [start, start + 8, start + 16, start + 24, start + 32]
    for i, name in enumerate(names):
        if i == 0:
            key_shape(obj, name, frames[i], 1.0)
        else:
            key_shape(obj, names[i - 1], frames[i], 1.0)
            key_shape(obj, name, frames[i], 0.0)
            key_shape(obj, names[i - 1], frames[i] + 4, 0.0)
            key_shape(obj, name, frames[i] + 4, 1.0)
    return frames[-1] + 4


def animate_visibility(obj, visible_from, visible_to):
    obj.hide_render = True
    obj.hide_viewport = True
    obj.keyframe_insert(data_path="hide_render", frame=1)
    obj.keyframe_insert(data_path="hide_viewport", frame=1)
    obj.hide_render = False
    obj.hide_viewport = False
    obj.keyframe_insert(data_path="hide_render", frame=visible_from)
    obj.keyframe_insert(data_path="hide_viewport", frame=visible_from)
    obj.hide_render = True
    obj.hide_viewport = True
    obj.keyframe_insert(data_path="hide_render", frame=visible_to)
    obj.keyframe_insert(data_path="hide_viewport", frame=visible_to)


def setup_scene():
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.frame_start = 1
    scene.frame_end = FRAME_END
    scene.render.resolution_x = 960
    scene.render.resolution_y = 540
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    try:
        scene.render.engine = "BLENDER_EEVEE_NEXT"
    except Exception:
        scene.render.engine = "BLENDER_EEVEE"
    scene.render.film_transparent = False
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.0, 0.0, 0.0, 1.0)
    bg.inputs["Strength"].default_value = 0.05

    bpy.ops.object.light_add(type="AREA", location=(-7, 8, 14))
    key = bpy.context.object
    key.data.energy = 1000
    key.data.shape = "DISK"
    key.data.size = 9
    key.rotation_euler = (math.radians(26), 0, math.radians(-20))

    bpy.ops.object.light_add(type="AREA", location=(8, 5, 10))
    fill = bpy.context.object
    fill.data.energy = 700
    fill.data.size = 8
    fill.rotation_euler = (math.radians(35), 0, math.radians(35))

    bpy.ops.object.camera_add(location=(0, -1, 22))
    cam = bpy.context.object
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 23
    cam.rotation_euler = (0, 0, 0)
    scene.camera = cam

    bpy.ops.object.camera_add(location=(10, -13, 12))
    side = bpy.context.object
    side.name = "Camera_Side"
    side.data.type = "PERSP"
    side.data.lens = 52
    direction = Vector((0.0, 0.0, 0.0)) - side.location
    side.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def save_and_render(sheet, strip, star, star_frame):
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
    scene = bpy.context.scene
    scene.camera = bpy.data.objects.get("Camera")
    frames = [1, 18, 36, 54, 72, 90, 108, 116, 124, 132, 140,
              star_frame, star_frame + 16, FRAME_END - 8]
    names = ["01_flat", "02_fold1", "03_fold2", "04_fold3",
             "05_sheet_stack", "06_sheet_strip", "07_strip",
             "08_loop", "09_knot", "10_wrap", "11_tail",
             "12_star_flat", "13_star_inflate", "14_star_hold"]
    for frame, name in zip(frames, names):
        scene.frame_set(frame)
        scene.render.filepath = os.path.join(PREVIEW_DIR, name + ".png")
        bpy.ops.render.render(write_still=True)
    # Side view of the final star.
    scene.camera = bpy.data.objects.get("Camera_Side")
    scene.frame_set(150)
    scene.render.filepath = os.path.join(PREVIEW_DIR, "15_star_side.png")
    bpy.ops.render.render(write_still=True)
    scene.camera = bpy.data.objects.get("Camera")
    scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)


def main():
    clear_scene()
    image = make_test_image()
    front, back = make_materials(image)
    sheet = make_sheet(front, back)
    sheet_names = add_sheet_keys(sheet)
    sheet_end = animate_sheet(sheet, sheet_names)
    sheet.hide_render = False
    sheet.hide_viewport = False
    sheet.keyframe_insert(data_path="hide_render", frame=1)
    sheet.keyframe_insert(data_path="hide_viewport", frame=1)
    sheet.hide_render = True
    sheet.hide_viewport = True
    sheet.keyframe_insert(data_path="hide_render", frame=sheet_end + 6)
    sheet.keyframe_insert(data_path="hide_viewport", frame=sheet_end + 6)
    strip, count, across = make_strip(front, back)
    strip_names = add_strip_keys(strip, count, across)
    strip_end = animate_strip(strip, strip_names, sheet_end + 6)
    # The strip takes over exactly when the sheet has become a narrow strip.
    strip.hide_render = False
    strip.hide_viewport = False
    strip.keyframe_insert(data_path="hide_render", frame=sheet_end + 6)
    strip.keyframe_insert(data_path="hide_viewport", frame=sheet_end + 6)
    star, boundary, fc, bc = make_star(back)
    star_names = add_star_keys(star, boundary, fc, bc)
    star_start = strip_end + 2
    # Star starts where the wrapped strip ends.
    animate_visibility(star, star_start, FRAME_END)
    # Hide the strip once the flat star appears.
    strip.hide_render = True
    strip.hide_viewport = True
    strip.keyframe_insert(data_path="hide_render", frame=star_start)
    strip.keyframe_insert(data_path="hide_viewport", frame=star_start)
    # Animate star flatten -> inflation.
    star.data.shape_keys.key_blocks["Basis"].value = 1.0
    star.data.shape_keys.key_blocks["StarFlat"].value = 1.0
    star.data.shape_keys.key_blocks["StarInflated"].value = 0.0
    star.data.shape_keys.key_blocks["StarFlat"].keyframe_insert(
        data_path="value", frame=star_start)
    star.data.shape_keys.key_blocks["StarInflated"].keyframe_insert(
        data_path="value", frame=star_start)
    star.data.shape_keys.key_blocks["StarFlat"].value = 0.0
    star.data.shape_keys.key_blocks["StarInflated"].value = 1.0
    star.data.shape_keys.key_blocks["StarFlat"].keyframe_insert(
        data_path="value", frame=star_start + 16)
    star.data.shape_keys.key_blocks["StarInflated"].keyframe_insert(
        data_path="value", frame=star_start + 16)
    setup_scene()
    save_and_render(sheet, strip, star, star_start)


if __name__ == "__main__":
    main()

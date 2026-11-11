"""Five continuous accordion folds of one strip over a pentagon.

This is a motion/continuity experiment.  It deliberately does NOT claim to be
the real lucky-star perimeter wrap: it uses alternating pentagon edges.
"""
import math
import os
import json

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "pentagon_wrap_v4.blend")
PLAN = os.path.join(ROOT, "blender", "fold_plan_v4.json")
PREVIEW = os.path.join(ROOT, "previews_wrap_v4")
TEX = os.path.join(ROOT, "assets", "uv_test_grid.png")

R = 3.0
HINGE_TOP = R * math.cos(math.radians(36.0))   # 2.427
HINGE_BOTTOM = -HINGE_TOP
SEGMENT = 2.0 * HINGE_TOP                      # 4.854
STRIP_W = 1.4
STRIP_LEN = 29.0
FOLD_COUNT = 5
FRAMES = 72


def look_at(obj, target=Vector((0, 0, 0))):
    obj.rotation_euler = (target - obj.location).to_track_quat("-Z", "Y").to_euler()


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)


def material(name, color, image=None):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    p = mat.node_tree.nodes.get("Principled BSDF")
    p.inputs["Roughness"].default_value = 0.82
    p.inputs["Metallic"].default_value = 0.0
    if image:
        tex = mat.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = image
        mat.node_tree.links.new(tex.outputs["Color"], p.inputs["Base Color"])
    else:
        p.inputs["Base Color"].default_value = color
    return mat


def make_core(back):
    verts = []
    for i in range(5):
        angle = math.radians(54 + 72 * i)
        verts.append((math.cos(angle) * R, math.sin(angle) * R, 0.0))
    mesh = bpy.data.meshes.new("PentagonCoreMesh")
    mesh.from_pydata(verts, [], [(0, 1, 2, 3, 4)])
    mesh.update()
    obj = bpy.data.objects.new("PentagonCore", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(back)
    solid = obj.modifiers.new("CoreThickness", "SOLIDIFY")
    solid.thickness = 0.05
    solid.offset = 0.0
    solid.material_offset = 0
    return obj


def make_strip(front, back):
    nx, ny = 4, 160
    verts, faces, uvs = [], [], []
    for j in range(ny + 1):
        v = j / ny
        for i in range(nx + 1):
            u = i / nx
            verts.append((-STRIP_W / 2 + u * STRIP_W,
                          HINGE_TOP + v * STRIP_LEN, 0.04))
            uvs.append((u, 1.0 - v))
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            faces.append((a, a + 1, a + nx + 2, a + nx + 1))
    mesh = bpy.data.meshes.new("ContinuousStripV4Mesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("ContinuousStripV4", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(front)
    obj.data.materials.append(back)
    uv = mesh.uv_layers.new(name="MaterialUV")
    for poly in mesh.polygons:
        for li in poly.loop_indices:
            uv.data[li].uv = uvs[mesh.loops[li].vertex_index]
    solid = obj.modifiers.new("StripThickness", "SOLIDIFY")
    solid.thickness = 0.008
    solid.offset = 0.0
    solid.material_offset = 1
    for p in mesh.polygons:
        p.use_smooth = False
    return obj


def rotate_yz(y, z, hinge, angle):
    dy, dz = y - hinge, z - 0.04
    c, s = math.cos(angle), math.sin(angle)
    return (hinge + dy * c - dz * s, 0.04 + dy * s + dz * c)


def pose_for(mesh, fold_index):
    """Return absolute positions with completed 180 folds and current angle.

    fold_index is -1 for flat; otherwise (fold number, angle degrees).
    """
    if fold_index == -1:
        return [tuple(v.co) for v in mesh.vertices]
    current, degree = fold_index
    angle = math.radians(degree)
    out = []
    for v in mesh.vertices:
        s = v.co.y - HINGE_TOP
        y, z = v.co.y, v.co.z
        for j in range(FOLD_COUNT):
            if s <= (j + 1) * SEGMENT:
                continue
            hinge = HINGE_TOP if j % 2 == 0 else HINGE_BOTTOM
            a = math.pi if j < current else (angle if j == current else 0.0)
            if a > 0.0:
                y, z = rotate_yz(y, z, hinge, a)
                z += 0.004 * (j + 1)
        out.append((v.co.x, y, z))
    return out


def add_keys(obj):
    obj.shape_key_add(name="Basis", from_mix=False)
    names = []
    for fold in range(FOLD_COUNT):
        for degree in (30, 60, 90, 120, 150, 180):
            name = f"Fold{fold + 1}_{degree}"
            key = obj.shape_key_add(name=name, from_mix=False)
            for i, co in enumerate(pose_for(obj.data, (fold, degree))):
                key.data[i].co = co
            names.append(name)
    return names


def animate(obj, names):
    scene = bpy.context.scene
    scene.frame_start = 1
    scene.frame_end = FRAMES
    scene.render.fps = 24
    for name in names:
        k = obj.data.shape_keys.key_blocks[name]
        k.value = 0.0
        k.keyframe_insert(data_path="value", frame=1)
    frame = 8
    prev = None
    for name in names:
        if prev:
            a = obj.data.shape_keys.key_blocks[prev]
            b = obj.data.shape_keys.key_blocks[name]
            a.value, b.value = 1.0, 0.0
            a.keyframe_insert(data_path="value", frame=frame)
            b.keyframe_insert(data_path="value", frame=frame)
            frame += 3
            a.value, b.value = 0.0, 1.0
            a.keyframe_insert(data_path="value", frame=frame)
            b.keyframe_insert(data_path="value", frame=frame)
        else:
            obj.data.shape_keys.key_blocks[name].value = 1.0
            obj.data.shape_keys.key_blocks[name].keyframe_insert(
                data_path="value", frame=frame)
        prev = name
        frame += 3


def setup_render():
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1200
    scene.render.resolution_y = 900
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = False
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.018, 0.020, 0.026, 1.0)
    bg.inputs["Strength"].default_value = 0.25

    for name, loc, energy, size in (
        ("Key", (-7, -8, 13), 1200, 10),
        ("Fill", (8, -5, 9), 700, 9),
        ("BackFill", (0, 6, -10), 900, 9),
    ):
        bpy.ops.object.light_add(type="AREA", location=loc)
        obj = bpy.context.object
        obj.name = name
        obj.data.energy = energy
        obj.data.size = size
        look_at(obj)

    def cam(name, loc, ortho=None, lens=58):
        bpy.ops.object.camera_add(location=loc)
        obj = bpy.context.object
        obj.name = name
        look_at(obj)
        if ortho:
            obj.data.type = "ORTHO"
            obj.data.ortho_scale = ortho
        else:
            obj.data.type = "PERSP"
            obj.data.lens = lens
        return obj

    front = cam("WrapV4Cam_Front", (0, 0, 18), ortho=12.5)
    side = cam("WrapV4Cam_Left34", (-8, -12, 9), lens=55)
    scene.camera = front
    return front, side


def render(cameras):
    os.makedirs(PREVIEW, exist_ok=True)
    scene = bpy.context.scene
    frames = [1, 10, 16, 22, 28, 34, 40, 46, 52, 58, 64, 70]
    for f in frames:
        scene.frame_set(f)
        for cam in cameras:
            scene.camera = cam
            scene.render.filepath = os.path.join(
                PREVIEW, f"v4_f{f:02d}_{cam.name}.png")
            bpy.ops.render.render(write_still=True)
    scene.camera = cameras[0]
    scene.frame_set(FRAMES)


def write_plan():
    steps = []
    for i in range(FOLD_COUNT):
        steps.append({
            "index": i + 1,
            "crease_material_start": (i + 1) * SEGMENT,
            "crease_material_end": (i + 1) * SEGMENT,
            "target_edge": "top" if i % 2 == 0 else "bottom",
            "target_face": "front" if i % 2 == 0 else "back",
            "hinge_world_y": HINGE_TOP if i % 2 == 0 else HINGE_BOTTOM,
            "rotation_axis": "X",
            "rotation_angle": 180,
            "layer_index": i,
            "remaining_material_length": round(STRIP_LEN - (i + 1) * SEGMENT, 4),
        })
    data = {
        "note": "Five continuous accordion folds over alternating pentagon edges. "
                "Not yet the real perimeter wrap.",
        "pentagon_radius": R,
        "pentagon_edge": round(2 * R * math.sin(math.radians(36)), 4),
        "strip_width": STRIP_W,
        "strip_length": STRIP_LEN,
        "segment_length": round(SEGMENT, 4),
        "folds": steps,
    }
    with open(PLAN, "w", encoding="utf-8") as fh:
        json.dump(data, fh, indent=2)


def main():
    clear()
    image = bpy.data.images.load(TEX, check_existing=True)
    front = material("PaperFrontMaterial", (0, 0, 0, 1), image)
    back = material("PaperBackMaterial", (0.96, 0.96, 0.93, 1))
    make_core(back)
    strip = make_strip(front, back)
    names = add_keys(strip)
    animate(strip, names)
    cams = setup_render()
    render(cams)
    write_plan()
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)
    print("SAVED", BLEND)


if __name__ == "__main__":
    main()

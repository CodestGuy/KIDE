"""Build one rigid pentagon-edge wrap from a continuous strip.

This is a checkpoint scene, not a claim that the five-wrap sequence is done.
The strip is one mesh; the crease row is shared, and every key pose is a rigid
rotation of the free tail about the same pentagon edge.
"""

import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "pentagon_wrap_v3.blend")
PREVIEW = os.path.join(ROOT, "previews_wrap_v3")
TEX = os.path.join(ROOT, "assets", "uv_test_grid.png")

R = 2.5
EDGE_Y = R * math.cos(math.radians(36.0))
HINGE = EDGE_Y
STRIP_W = 1.0
STRIP_LEN = 8.0
FRAMES = 64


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


def make_core(front, back):
    verts = []
    for i in range(5):
        angle = math.radians(54 + 72 * i)
        verts.append((math.cos(angle) * R, math.sin(angle) * R, 0.0))
    mesh = bpy.data.meshes.new("PentagonCoreMesh")
    mesh.from_pydata(verts, [], [(0, 1, 2, 3, 4)])
    mesh.update()
    obj = bpy.data.objects.new("PentagonCore", mesh)
    bpy.context.collection.objects.link(obj)
    # The pentagon pack is the white paper base; its edge will later be the
    # target for the colored strip.
    obj.data.materials.append(back)
    solid = obj.modifiers.new("CoreThickness", "SOLIDIFY")
    solid.thickness = 0.05
    solid.offset = 0.0
    solid.material_offset = 0
    # Core face becomes visible immediately.
    return obj


def make_strip(front, back):
    nx, ny = 4, 96
    verts, faces, uvs = [], [], []
    for j in range(ny + 1):
        v = j / ny
        for i in range(nx + 1):
            u = i / nx
            x = -STRIP_W / 2 + u * STRIP_W
            y = HINGE + v * STRIP_LEN
            verts.append((x, y, 0.04))
            uvs.append((u, 1.0 - v))
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            faces.append((a, a + 1, a + nx + 2, a + nx + 1))
    mesh = bpy.data.meshes.new("ContinuousStripMesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("ContinuousStrip", mesh)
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


def rotate_about_x(y, z, angle):
    hy, hz = HINGE, 0.04
    dy, dz = y - hy, z - hz
    c, s = math.cos(angle), math.sin(angle)
    return (hy + dy * c - dz * s, hz + dy * s + dz * c)


def build_pose(mesh, angle):
    positions = []
    for v in mesh.vertices:
        if v.co.y > HINGE + 1e-6:
            y, z = rotate_about_x(v.co.y, v.co.z, angle)
            positions.append((v.co.x, y, z))
        else:
            positions.append(tuple(v.co))
    return positions


def add_keys(obj):
    obj.shape_key_add(name="Basis", from_mix=False)
    names = []
    for deg in (30, 60, 90, 120, 150, 180):
        name = f"Fold_{deg}"
        key = obj.shape_key_add(name=name, from_mix=False)
        for i, co in enumerate(build_pose(obj.data, math.radians(deg))):
            key.data[i].co = co
        names.append(name)
    return names


def animate(obj, names):
    bpy.context.scene.frame_start = 1
    bpy.context.scene.frame_end = FRAMES
    bpy.context.scene.render.fps = 24
    for name in names:
        obj.data.shape_keys.key_blocks[name].value = 0.0
        obj.data.shape_keys.key_blocks[name].keyframe_insert(
            data_path="value", frame=1)
    frame = 8
    prev = None
    for name in names:
        if prev:
            key_prev = obj.data.shape_keys.key_blocks[prev]
            key_next = obj.data.shape_keys.key_blocks[name]
            key_prev.value = 1.0
            key_next.value = 0.0
            key_prev.keyframe_insert(data_path="value", frame=frame)
            key_next.keyframe_insert(data_path="value", frame=frame)
            frame += 4
            key_prev.value = 0.0
            key_next.value = 1.0
            key_prev.keyframe_insert(data_path="value", frame=frame)
            key_next.keyframe_insert(data_path="value", frame=frame)
        else:
            key = obj.data.shape_keys.key_blocks[name]
            key.value = 1.0
            key.keyframe_insert(data_path="value", frame=frame)
        prev = name
        frame += 4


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
        ("Key", (-6, -7, 11), 1000, 9),
        ("Fill", (7, -5, 8), 650, 8),
        ("BackFill", (0, 5, -9), 850, 8),
    ):
        bpy.ops.object.light_add(type="AREA", location=loc)
        light = bpy.context.object
        light.name = name
        light.data.energy = energy
        light.data.size = size
        look_at(light)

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

    front = cam("WrapCam_Front", (0, 0, 15), ortho=10.5)
    side = cam("WrapCam_Left34", (-7, -10, 8), lens=55)
    top = cam("WrapCam_Top", (0, 0, 16), ortho=10.5)
    scene.camera = front
    return front, side, top


def render(cameras):
    os.makedirs(PREVIEW, exist_ok=True)
    scene = bpy.context.scene
    frames = [1, 12, 20, 28, 36, 44, 52, 60]
    for f in frames:
        scene.frame_set(f)
        for cam in cameras:
            scene.camera = cam
            scene.render.filepath = os.path.join(
                PREVIEW, f"wrap_f{f:02d}_{cam.name}.png")
            bpy.ops.render.render(write_still=True)
    scene.camera = cameras[0]


def main():
    clear()
    image = bpy.data.images.load(TEX, check_existing=True)
    front = material("PaperFrontMaterial", (0, 0, 0, 1), image)
    back = material("PaperBackMaterial", (0.96, 0.96, 0.93, 1))
    make_core(front, back)
    strip = make_strip(front, back)
    names = add_keys(strip)
    animate(strip, names)
    cams = setup_render()
    render(cams)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)
    print("SAVED", BLEND)


if __name__ == "__main__":
    main()

"""Build a closed, inflated paper lucky star (geometry gate, v2).

Run with:
  blender.exe --background --factory-startup --python generate_star_v2.py
"""

import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BLEND = os.path.join(ROOT, "blender", "lucky_star_v2.blend")
PREVIEW = os.path.join(ROOT, "previews_v2")

R_OUTER = 3.0
RINGS = 4
BOUNDARY = 10
FPS = 24


def look_at(obj, target=Vector((0, 0, 0))):
    direction = target - obj.location
    obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)


def point(i, s, inner, height):
    angle = -math.pi / 2 + i * math.pi / 5
    r = (R_OUTER if i % 2 == 0 else inner) * s
    if s >= 1.0:
        z = height * 0.06
    else:
        base = height * (1.0 - s ** 1.65)
        crease = height * 0.11 * (1.0 - s) * math.cos(5.0 * angle + math.pi / 2)
        z = base + crease
    return (math.cos(angle) * r, math.sin(angle) * r, z)


def make_star_mesh():
    verts = []
    faces = []
    # front center, then RINGS * BOUNDARY front vertices
    front_center = len(verts)
    verts.append((0.0, 0.0, 0.0))
    front_start = len(verts)
    for ring in range(1, RINGS + 1):
        s = ring / RINGS
        for i in range(BOUNDARY):
            verts.append(point(i, s, 1.0, 0.0))
    back_center = len(verts)
    verts.append((0.0, 0.0, 0.0))
    back_start = len(verts)
    for ring in range(1, RINGS + 1):
        s = ring / RINGS
        for i in range(BOUNDARY):
            verts.append(point(i, s, 1.0, 0.0))

    def fi(ring, i):
        return front_start + (ring - 1) * BOUNDARY + (i % BOUNDARY)

    def bi(ring, i):
        return back_start + (ring - 1) * BOUNDARY + (i % BOUNDARY)

    # center fans
    for i in range(BOUNDARY):
        faces.append((front_center, fi(1, i), fi(1, i + 1)))
        faces.append((back_center, bi(1, i + 1), bi(1, i)))
    # annular front/back surfaces
    for ring in range(1, RINGS):
        for i in range(BOUNDARY):
            faces.append((fi(ring, i), fi(ring + 1, i),
                          fi(ring + 1, i + 1), fi(ring, i + 1)))
            faces.append((bi(ring, i + 1), bi(ring + 1, i + 1),
                          bi(ring + 1, i), bi(ring, i)))
    # closed edge, connecting front and back boundary rings
    for i in range(BOUNDARY):
        faces.append((fi(RINGS, i), fi(RINGS, i + 1),
                      bi(RINGS, i + 1), bi(RINGS, i)))
    return verts, faces, (front_center, back_center)


def build_shape(verts, inner, height):
    out = []
    fc, bc = 0, 1 + RINGS * BOUNDARY
    out.append((0.0, 0.0, height))
    for ring in range(1, RINGS + 1):
        s = ring / RINGS
        for i in range(BOUNDARY):
            out.append(point(i, s, inner, height))
    out.append((0.0, 0.0, -height))
    for ring in range(1, RINGS + 1):
        s = ring / RINGS
        for i in range(BOUNDARY):
            p = point(i, s, inner, height)
            out.append((p[0], p[1], -p[2]))
    return out


def make_material():
    mat = bpy.data.materials.new("LuckyPaperWhite")
    mat.use_nodes = True
    nt = mat.node_tree
    p = nt.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (0.94, 0.92, 0.87, 1.0)
    p.inputs["Roughness"].default_value = 0.76
    p.inputs["Metallic"].default_value = 0.0
    p.inputs["Specular IOR Level"].default_value = 0.28
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 14.0
    noise.inputs["Detail"].default_value = 3.0
    noise.inputs["Roughness"].default_value = 0.65
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.075
    bump.inputs["Distance"].default_value = 0.015
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], p.inputs["Normal"])
    return mat


def make_star():
    verts, faces, centers = make_star_mesh()
    mesh = bpy.data.meshes.new("LuckyPaperStarMesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("LuckyPaperStar", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(make_material())
    for poly in mesh.polygons:
        poly.use_smooth = False

    flat = build_shape(verts, R_OUTER * 0.94, 0.02)
    half = build_shape(verts, R_OUTER * 0.76, 0.55)
    full = build_shape(verts, R_OUTER * 0.58, 1.15)

    basis = obj.shape_key_add(name="Basis", from_mix=False)
    for i, co in enumerate(flat):
        basis.data[i].co = co
    key_half = obj.shape_key_add(name="HalfInflated", from_mix=False)
    key_full = obj.shape_key_add(name="FullyInflated", from_mix=False)
    for i, co in enumerate(half):
        key_half.data[i].co = co
    for i, co in enumerate(full):
        key_full.data[i].co = co

    uv = mesh.uv_layers.new(name="StarUV")
    for loop in mesh.loops:
        co = mesh.vertices[loop.vertex_index].co
        uv.data[loop.index].uv = (co.x / (2 * R_OUTER) + 0.5,
                                  co.y / (2 * R_OUTER) + 0.5)
    return obj


def animate(obj):
    bpy.context.scene.frame_start = 1
    bpy.context.scene.frame_end = 72
    bpy.context.scene.render.fps = FPS
    half = obj.data.shape_keys.key_blocks["HalfInflated"]
    full = obj.data.shape_keys.key_blocks["FullyInflated"]
    for key in (half, full):
        key.value = 0.0
        key.keyframe_insert(data_path="value", frame=1)
    half.value = 1.0
    half.keyframe_insert(data_path="value", frame=20)
    full.value = 0.0
    full.keyframe_insert(data_path="value", frame=20)
    half.value = 0.0
    half.keyframe_insert(data_path="value", frame=42)
    full.value = 1.0
    full.keyframe_insert(data_path="value", frame=42)
    full.keyframe_insert(data_path="value", frame=72)


def setup_scene():
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 1200
    scene.render.resolution_y = 900
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.film_transparent = False
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.020, 0.023, 0.030, 1.0)
    bg.inputs["Strength"].default_value = 0.28

    for name, loc, energy, size in (
        ("Key", (-6.0, -7.0, 11.0), 1100, 9.0),
        ("Fill", (7.0, -4.0, 7.0), 700, 8.0),
        ("Rim", (0.0, 7.0, 9.0), 900, 7.0),
        ("BackFill", (0.0, 2.0, -10.0), 900, 8.0),
        ("SideFill", (-10.0, 0.0, -2.0), 500, 7.0),
    ):
        bpy.ops.object.light_add(type="AREA", location=loc)
        light = bpy.context.object
        light.name = name
        light.data.energy = energy
        light.data.shape = "DISK"
        light.data.size = size
        look_at(light)

    def camera(name, loc, ortho=None, lens=58):
        bpy.ops.object.camera_add(location=loc)
        cam = bpy.context.object
        cam.name = name
        look_at(cam)
        if ortho:
            cam.data.type = "ORTHO"
            cam.data.ortho_scale = ortho
        else:
            cam.data.type = "PERSP"
            cam.data.lens = lens
        return cam

    front = camera("Cam_Front", (0.0, 0.0, 15.0), ortho=10.4)
    left = camera("Cam_Left34", (-7.5, -12.5, 8.0), lens=54)
    right = camera("Cam_Right34", (7.5, -12.5, 8.0), lens=54)
    side = camera("Cam_Side", (14.0, 0.0, 0.0), ortho=10.4)
    back = camera("Cam_Back", (0.0, 0.0, -15.0), ortho=10.4)
    scene.camera = front
    return front, left, right, side, back


def render_views(cameras):
    os.makedirs(PREVIEW, exist_ok=True)
    scene = bpy.context.scene
    frames = [1, 20, 42, 72]
    for frame in frames:
        scene.frame_set(frame)
        for cam in cameras:
            scene.camera = cam
            scene.render.filepath = os.path.join(
                PREVIEW, f"f{frame:02d}_{cam.name}.png")
            bpy.ops.render.render(write_still=True)
    scene.camera = cameras[0]
    scene.frame_set(72)


def main():
    clear()
    star = make_star()
    animate(star)
    cams = setup_scene()
    render_views(cams)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)
    # Validation summary is printed for the lab log.
    deps = bpy.context.evaluated_depsgraph_get()
    scene = bpy.context.scene
    for frame in (1, 20, 42, 72):
        scene.frame_set(frame)
        ob = star.evaluated_get(deps)
        me = ob.to_mesh()
        zs = [v.co.z for v in me.vertices]
        print("VALIDATE", frame, "verts", len(me.vertices),
              "zmin", round(min(zs), 4), "zmax", round(max(zs), 4))
        ob.to_mesh_clear()


if __name__ == "__main__":
    main()

"""Render three studio-lit lucky-star art candidates in Blender 5.3.

This is a static-asset renderer only.  It does not replace the runtime overlay
or any AC logic.
"""
import math
import os

import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "raw")
BLEND = os.path.join(HERE, "ac_star_art.blend")
os.makedirs(OUT, exist_ok=True)

R_OUT = 3.0
R_IN = 1.54
T = 0.10


def look_at(obj, target=Vector((0, 0, 0))):
    obj.rotation_euler = (target - obj.location).to_track_quat("-Z", "Y").to_euler()


def clear():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for datablocks in (bpy.data.meshes, bpy.data.materials, bpy.data.cameras,
                       bpy.data.lights):
        for block in list(datablocks):
            if block.users == 0:
                datablocks.remove(block)


def rounded_boundary(round_outer, round_inner, samples=5):
    pts = []
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5
        r = R_OUT if i % 2 == 0 else R_IN
        pts.append((math.cos(a) * r, math.sin(a) * r))
    n = len(pts)
    out = []
    for i, p in enumerate(pts):
        prev = pts[(i - 1) % n]
        nxt = pts[(i + 1) % n]
        def unit(x, y):
            l = math.hypot(x, y) or 1.0
            return x / l, y / l
        u0 = unit(prev[0] - p[0], prev[1] - p[1])
        u1 = unit(nxt[0] - p[0], nxt[1] - p[1])
        cut = (round_outer if i % 2 == 0 else round_inner)
        cut = min(cut, 0.35 * math.dist(p, prev), 0.35 * math.dist(p, nxt))
        a = (p[0] + u0[0] * cut, p[1] + u0[1] * cut)
        b = (p[0] + u1[0] * cut, p[1] + u1[1] * cut)
        for j in range(samples + 1):
            t = j / samples
            # Quadratic rounded corner through the original point.
            x = (1 - t) ** 2 * a[0] + 2 * (1 - t) * t * p[0] + t ** 2 * b[0]
            y = (1 - t) ** 2 * a[1] + 2 * (1 - t) * t * p[1] + t ** 2 * b[1]
            out.append((x, y))
    # Drop duplicated joining points.
    clean = []
    for p in out:
        if not clean or math.dist(p, clean[-1]) > 1e-6:
            clean.append(p)
    return clean


def make_star(round_outer, round_inner, height, facet, crease, thickness=T):
    boundary = rounded_boundary(round_outer, round_inner, samples=5)
    n = len(boundary)
    rings = 32
    verts = []
    faces = []

    # front/back centers
    front_center = len(verts)
    verts.append((0.0, 0.0, thickness + height))
    front_start = len(verts)
    for ring in range(1, rings + 1):
        rho = ring / rings
        for x, y in boundary:
            theta = math.atan2(y, x)
            bump = (0.78 * math.exp(-(rho / 0.60) ** 2) + 0.22) * (1.0 - rho * rho)
            arm = facet * height * math.cos(5.0 * theta + math.pi / 2) * (rho ** 1.7) * (1.0 - rho)
            # Fold valleys run from center toward the concave inner corners.
            best = 9.9
            for k in range(5):
                ia = -math.pi / 2 + (2 * k + 1) * math.pi / 5
                d = abs((theta - ia + math.pi) % (2 * math.pi) - math.pi)
                best = min(best, d)
            fold = -crease * height * math.exp(-(best / 0.15) ** 2) * (rho ** 1.35) * (1.0 - rho)
            dout = 9.9
            for k in range(5):
                oa = -math.pi / 2 + 2 * k * math.pi / 5
                d = abs((theta - oa + math.pi) % (2 * math.pi) - math.pi)
                dout = min(dout, d)
            arm_lift = 0.035 * height * math.exp(-(dout / 0.44) ** 2) * rho * (1.0 - rho) ** 0.8
            z = thickness + height * bump + arm + fold + arm_lift
            verts.append((x * rho, y * rho, z))
    back_center = len(verts)
    verts.append((0.0, 0.0, -thickness - height))
    back_start = len(verts)
    for ring in range(1, rings + 1):
        rho = ring / rings
        for x, y in boundary:
            theta = math.atan2(y, x)
            bump = (0.78 * math.exp(-(rho / 0.60) ** 2) + 0.22) * (1.0 - rho * rho)
            arm = facet * height * math.cos(5.0 * theta + math.pi / 2) * (rho ** 1.7) * (1.0 - rho)
            best = 9.9
            for k in range(5):
                ia = -math.pi / 2 + (2 * k + 1) * math.pi / 5
                d = abs((theta - ia + math.pi) % (2 * math.pi) - math.pi)
                best = min(best, d)
            fold = -crease * height * math.exp(-(best / 0.15) ** 2) * (rho ** 1.35) * (1.0 - rho)
            dout = 9.9
            for k in range(5):
                oa = -math.pi / 2 + 2 * k * math.pi / 5
                d = abs((theta - oa + math.pi) % (2 * math.pi) - math.pi)
                dout = min(dout, d)
            arm_lift = 0.035 * height * math.exp(-(dout / 0.44) ** 2) * rho * (1.0 - rho) ** 0.8
            z = -(thickness + height * bump + arm + fold + arm_lift)
            verts.append((x * rho, y * rho, z))

    def fi(ring, i):
        return front_start + (ring - 1) * n + (i % n)

    def bi(ring, i):
        return back_start + (ring - 1) * n + (i % n)

    for i in range(n):
        faces.append((front_center, fi(1, i), fi(1, i + 1)))
        faces.append((back_center, bi(1, i + 1), bi(1, i)))
    for ring in range(1, rings):
        for i in range(n):
            faces.append((fi(ring, i), fi(ring + 1, i),
                          fi(ring + 1, i + 1), fi(ring, i + 1)))
            faces.append((bi(ring, i + 1), bi(ring + 1, i + 1),
                          bi(ring + 1, i), bi(ring, i)))
    for i in range(n):
        faces.append((fi(rings, i), fi(rings, i + 1),
                      bi(rings, i + 1), bi(rings, i)))

    mesh = bpy.data.meshes.new("LuckyStarArtMesh")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("LuckyStarArt", mesh)
    bpy.context.collection.objects.link(obj)
    for p in mesh.polygons:
        p.use_smooth = True
    bevel = obj.modifiers.new("SoftPaperEdge", "BEVEL")
    bevel.width = 0.035
    bevel.segments = 3
    bevel.limit_method = "ANGLE"
    bevel.angle_limit = math.radians(38)
    bevel.harden_normals = True
    subsurf = obj.modifiers.new("PillowSmooth", "SUBSURF")
    subsurf.levels = 2
    subsurf.render_levels = 2
    relax = obj.modifiers.new("PaperRelax", "SMOOTH")
    relax.factor = 0.6
    relax.iterations = 6
    return obj


def make_material(hex_color, roughness, sheen=0.0):
    h = hex_color.lstrip("#")
    rgb = tuple(int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    m = bpy.data.materials.new("LuckyStarPaper")
    m.use_nodes = True
    nt = m.node_tree
    p = nt.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (*rgb, 1.0)
    p.inputs["Metallic"].default_value = 0.0
    p.inputs["Roughness"].default_value = roughness
    p.inputs["Specular IOR Level"].default_value = 0.28
    if "Sheen Weight" in p.inputs:
        p.inputs["Sheen Weight"].default_value = sheen
        p.inputs["Sheen Roughness"].default_value = 0.65
    # Fine paper tooth; not a texture image and not visible as a pattern.
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 42.0
    noise.inputs["Detail"].default_value = 2.0
    noise.inputs["Roughness"].default_value = 0.55
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.035
    bump.inputs["Distance"].default_value = 0.006
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], p.inputs["Normal"])
    return m


def add_lights(style):
    if style == "soft":
        specs = [( -9, -6, 7, 1900, 6.0), (8, -4, 4, 450, 6.0),
                 (0, 7, 7, 900, 5.0), (0, 1, -9, 250, 6.0)]
    elif style == "semi":
        specs = [( -10, -7, 8, 2600, 5.0), (8, -3, 4, 500, 5.0),
                 (0, 8, 7, 1200, 4.0), (0, 1, -9, 250, 6.0)]
    else:
        specs = [( -9, -7, 8, 2200, 5.5), (8, -3, 4, 650, 5.0),
                 (0, 8, 7, 950, 5.0), (0, 1, -9, 220, 6.0)]
    for i, (x, y, z, energy, size) in enumerate(specs):
        bpy.ops.object.light_add(type="AREA", location=(x, y, z))
        l = bpy.context.object
        l.name = f"Studio_{style}_{i}"
        l.data.energy = energy
        l.data.shape = "DISK"
        l.data.size = size
        look_at(l)
    bpy.ops.object.light_add(type="SUN", location=(-8, -8, 12))
    sun = bpy.context.object
    sun.name = f"StudioSun_{style}"
    sun.data.energy = 0.55 if style == "semi" else 0.45
    sun.data.angle = math.radians(7.0)
    look_at(sun, Vector((0, 0, 0)))


def setup(style):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.eevee.taa_render_samples = 32
    scene.render.resolution_x = 1024
    scene.render.resolution_y = 1024
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = -0.55
    scene.world.use_nodes = True
    bg = scene.world.node_tree.nodes.get("Background")
    bg.inputs["Color"].default_value = (0.06, 0.065, 0.08, 1.0)
    bg.inputs["Strength"].default_value = 0.18
    add_lights(style)
    bpy.ops.object.camera_add(location=(0, -4.5, 18.0))
    cam = bpy.context.object
    cam.name = "ArtCamera"
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 7.6
    look_at(cam, Vector((0, 0, 0)))
    scene.camera = cam


def render_one(name, style, color, round_outer, round_inner, height,
               facet, crease, roughness, sheen=0.0):
    obj = make_star(round_outer, round_inner, height, facet, crease)
    obj.data.materials.append(make_material(color, roughness, sheen))
    setup(style)
    bpy.context.scene.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)
    print("RENDERED", name)
    # keep only the most recent object in this scene; next render clears below
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)


def main():
    clear()
    # Three genuinely different paper directions.  The same yellow is used so
    # shape, fold depth, edge rounding and studio light can be compared.
    # A: soft, plump, low-contrast paper
    render_one("candidate_A_soft", "soft", "#F1C40F",
               0.42, 0.22, 1.20, 0.075, 0.045, 0.82, 0.08)
    # B: fuller semi-realistic paper with sharper tips and deeper folds
    render_one("candidate_B_semi", "semi", "#F1C40F",
               0.36, 0.18, 1.30, 0.025, 0.008, 0.80, 0.06)
    # C: cleaner UI illustration, shallow but very readable folds
    render_one("candidate_C_ui", "ui", "#F1C40F",
               0.39, 0.20, 1.35, 0.09, 0.055, 0.76, 0.04)
    bpy.ops.wm.save_as_mainfile(filepath=BLEND)
    print("SAVED", BLEND)


if __name__ == "__main__":
    main()











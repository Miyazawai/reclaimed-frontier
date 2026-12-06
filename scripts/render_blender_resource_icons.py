"""Render 9 AAA resource/tool item icons in Blender 5.3 headless with transparent studio background."""

import math
import os
import sys
from pathlib import Path

import bpy
import bmesh
from mathutils import Vector, Euler

OUT_DIR = Path(r"D:\ReclaimedFrontier\.scratch\RawAssets\UI_And_VFX")
OUT_DIR.mkdir(parents=True, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def setup_studio(engine="BLENDER_EEVEE_NEXT", samples=32):
    scene = bpy.context.scene
    # Fallback cleanly between BLENDER_EEVEE_NEXT and CYCLES
    try:
        scene.render.engine = engine
    except Exception:
        scene.render.engine = "CYCLES"

    if scene.render.engine == "CYCLES":
        scene.cycles.samples = 48
        scene.cycles.use_denoising = True
    else:
        if hasattr(scene, "eevee"):
            scene.eevee.taa_render_samples = samples

    scene.render.resolution_x = 512
    scene.render.resolution_y = 512
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.image_settings.color_depth = "8"

    # AgX / Filmic color management for studio AAA contrast
    try:
        scene.view_settings.view_transform = "AgX"
        scene.view_settings.look = "AgX - Medium High Contrast"
    except Exception:
        scene.view_settings.view_transform = "Filmic"
    scene.view_settings.exposure = 0.2

    # Dark subtle world ambient
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if bg:
        bg.inputs["Color"].default_value = (0.04, 0.045, 0.04, 1.0)
        bg.inputs["Strength"].default_value = 0.65

    # Camera looking at origin at 3/4 isometric studio angle
    cam_data = bpy.data.cameras.new("StudioCam")
    cam_data.lens = 68.0
    cam = bpy.data.objects.new("StudioCam", cam_data)
    scene.collection.objects.link(cam)
    cam.location = Vector((1.75, -1.85, 1.38))
    direction = Vector((0.0, 0.0, 0.04)) - cam.location
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam

    # 3-point warm amber + crisp cool studio rim lighting matching AI icon batches
    def add_area(name, loc, energy, size, color):
        ldata = bpy.data.lights.new(name, type="AREA")
        ldata.energy = energy
        ldata.size = size
        ldata.color = color
        lobj = bpy.data.objects.new(name, ldata)
        scene.collection.objects.link(lobj)
        lobj.location = Vector(loc)
        d = Vector((0.0, 0.0, 0.0)) - lobj.location
        lobj.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
        return lobj

    add_area("KeyLight", (2.4, -2.0, 3.0), 320.0, 1.8, (1.0, 0.90, 0.78))
    add_area("FillLight", (-2.6, -1.2, 1.4), 115.0, 2.5, (0.74, 0.85, 1.0))
    add_area("RimLight", (-1.1, 2.6, 2.2), 260.0, 1.2, (1.0, 0.76, 0.45))


def make_pbr_mat(name, base_col, dark_col, rough=0.65, metal=0.0, noise_scale=12.0, bump_dist=0.012, emission=None):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Metallic"].default_value = metal

    texcoord = nt.nodes.new("ShaderNodeTexCoord")
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = noise_scale
    noise.inputs["Detail"].default_value = 8.0
    noise.inputs["Roughness"].default_value = 0.65

    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.25
    ramp.color_ramp.elements[0].color = (*dark_col, 1.0)
    ramp.color_ramp.elements[1].position = 0.78
    ramp.color_ramp.elements[1].color = (*base_col, 1.0)

    rramp = nt.nodes.new("ShaderNodeMapRange")
    rramp.inputs["To Min"].default_value = max(0.05, rough - 0.14)
    rramp.inputs["To Max"].default_value = min(0.98, rough + 0.14)

    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.55
    bump.inputs["Distance"].default_value = bump_dist

    nt.links.new(texcoord.outputs["Object"], noise.inputs["Vector"])
    nt.links.new(noise.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(noise.outputs["Fac"], rramp.inputs["Value"])
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    nt.links.new(rramp.outputs["Result"], bsdf.inputs["Roughness"])
    nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])

    if emission is not None:
        if "Emission Color" in bsdf.inputs:
            bsdf.inputs["Emission Color"].default_value = (*emission[0], 1.0)
            bsdf.inputs["Emission Strength"].default_value = emission[1]

    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def add_displaced_rock(name, radius, loc, mat, seed=1, detail=4):
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.location = Vector(loc)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=detail, radius=radius)
    for v in bm.verts:
        p = v.co
        n = (
            0.22 * math.sin(p.x * 5.2 + seed * 1.7) * math.cos(p.y * 4.7 - seed)
            + 0.14 * math.sin(p.z * 7.5 + p.x * 3.1 + seed * 2.3)
            + 0.08 * math.cos(p.y * 11.0 - p.z * 9.0)
        )
        # Angular fracture facet feel
        v.co = p * (1.0 + n)
        if v.co.x > radius * 0.25:
            v.co.x *= 0.86
    bm.to_mesh(mesh)
    bm.free()
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = False
    return obj


def build_stone():
    rock_mat = make_pbr_mat("Granite", (0.34, 0.36, 0.34), (0.14, 0.15, 0.14), rough=0.78, noise_scale=16.0, bump_dist=0.025)
    moss_mat = make_pbr_mat("RockMoss", (0.16, 0.25, 0.12), (0.07, 0.11, 0.05), rough=0.88, noise_scale=22.0)
    r1 = add_displaced_rock("StoneMain", 0.56, (0.04, 0.0, 0.02), rock_mat, seed=3, detail=4)
    r1.scale = (1.18, 0.92, 0.78)
    r1.rotation_euler = (0.2, -0.18, 0.4)
    r2 = add_displaced_rock("StoneChipA", 0.30, (-0.42, -0.26, -0.22), rock_mat, seed=9, detail=3)
    r2.scale = (1.1, 0.85, 0.65)
    r3 = add_displaced_rock("StoneChipB", 0.22, (0.38, -0.34, -0.28), rock_mat, seed=15, detail=3)
    # Small moss patch accent
    m = add_displaced_rock("MossSpot", 0.18, (-0.08, 0.16, 0.28), moss_mat, seed=21, detail=2)
    m.scale = (1.2, 1.0, 0.32)


def make_curve_tube(name, points, radius, mat, bevel_res=6):
    curve_data = bpy.data.curves.new(name, type="CURVE")
    curve_data.dimensions = "3D"
    curve_data.bevel_depth = radius
    curve_data.bevel_resolution = bevel_res
    spline = curve_data.splines.new("NURBS")
    spline.points.add(len(points) - 1)
    for i, pt in enumerate(points):
        spline.points[i].co = (pt[0], pt[1], pt[2], 1.0)
    spline.use_endpoint_u = True
    obj = bpy.data.objects.new(name, curve_data)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def build_vine():
    vine_mat = make_pbr_mat("ForestVine", (0.20, 0.34, 0.12), (0.08, 0.14, 0.05), rough=0.72, noise_scale=18.0)
    leaf_mat = make_pbr_mat("VineLeaf", (0.26, 0.44, 0.14), (0.11, 0.22, 0.07), rough=0.58, noise_scale=24.0)
    # Coiled forest vine bundle (3 intertwined loops + trailing ends + small leaves)
    for k, (phase, rad_off, z_off) in enumerate([(0.0, 0.0, 0.0), (0.4, 0.05, 0.03), (0.9, -0.04, -0.02)]):
        pts = []
        steps = 44
        for i in range(steps):
            t = i / (steps - 1) * math.pi * 4.2
            r = 0.44 + rad_off + 0.04 * math.sin(t * 2.5 + phase)
            x = r * math.cos(t)
            y = r * math.sin(t) * 0.85
            z = z_off + 0.06 * math.sin(t * 1.5 + phase) - 0.05 + 0.10 * (i / steps)
            pts.append((x, y, z))
        make_curve_tube(f"VineCoil_{k}", pts, 0.048 - k * 0.006, vine_mat)

    # Leaf clusters along vine
    for li, (lx, ly, lz, rz) in enumerate([
        (-0.48, -0.10, 0.12, 0.5), (-0.36, 0.30, 0.16, -0.8),
        (0.40, 0.22, 0.14, 2.2), (0.32, -0.35, 0.08, -2.1),
        (0.02, -0.44, 0.16, 1.3),
    ]):
        bpy.ops.mesh.primitive_grid_add(x_subdivisions=4, y_subdivisions=4, size=0.22, location=(lx, ly, lz))
        leaf = bpy.context.active_object
        leaf.scale = (1.3, 0.7, 1.0)
        leaf.rotation_euler = (0.45, -0.3, rz)
        for v in leaf.data.vertices:
            v.co.z -= 0.04 * (v.co.x ** 2)
        leaf.data.materials.append(leaf_mat)


def build_rope():
    hemp_mat = make_pbr_mat("HempRope", (0.58, 0.45, 0.27), (0.30, 0.21, 0.11), rough=0.88, noise_scale=38.0, bump_dist=0.02)
    # Tightly coiled braided rope stack (4 stacked torus-like spiral turns + center binding wrap)
    pts = []
    turns = 4.5
    steps = 110
    for i in range(steps):
        a = (i / (steps - 1)) * math.pi * 2.0 * turns
        layer = (i / (steps - 1))
        r = 0.43 - 0.05 * math.sin(layer * math.pi)
        x = r * math.cos(a)
        y = r * math.sin(a)
        z = -0.22 + layer * 0.44
        pts.append((x, y, z))
    make_curve_tube("RopeCoil", pts, 0.068, hemp_mat, bevel_res=6)
    # Cross cinch tie holding coil together on front-right side
    tie_pts = [
        (0.28, -0.24, -0.30), (0.48, -0.36, 0.0), (0.30, -0.25, 0.30),
        (0.14, -0.14, 0.04), (0.28, -0.24, -0.30),
    ]
    make_curve_tube("RopeTie", tie_pts, 0.042, hemp_mat)


def build_iron_ore():
    slate_mat = make_pbr_mat("OreHostRock", (0.18, 0.19, 0.21), (0.08, 0.08, 0.09), rough=0.82, noise_scale=18.0, bump_dist=0.025)
    vein_mat = make_pbr_mat("IronVein", (0.64, 0.67, 0.72), (0.32, 0.34, 0.38), rough=0.28, metal=0.92, noise_scale=24.0)
    rust_mat = make_pbr_mat("OreRust", (0.42, 0.18, 0.08), (0.18, 0.07, 0.03), rough=0.76, metal=0.2, noise_scale=20.0)

    chunk = add_displaced_rock("OreBody", 0.56, (0.0, 0.0, 0.0), slate_mat, seed=7, detail=4)
    chunk.scale = (1.15, 0.95, 0.88)
    # Embedded shiny metallic veins & oxidized pockets
    for idx, (vx, vy, vz, rad) in enumerate([
        (0.26, -0.24, 0.22, 0.21), (-0.18, -0.30, 0.10, 0.19),
        (0.05, 0.12, 0.34, 0.20), (-0.30, -0.05, -0.14, 0.18),
    ]):
        v = add_displaced_rock(f"MetallicNugget_{idx}", rad, (vx, vy, vz), vein_mat, seed=30 + idx, detail=2)
        v.scale = (1.3, 0.75, 0.65)
        v.rotation_euler = (idx * 0.6, idx * 0.4, idx * 0.9)
    r = add_displaced_rock("RustCrust", 0.24, (0.10, -0.34, -0.12), rust_mat, seed=44, detail=2)
    r.scale = (1.2, 0.6, 0.5)


def build_iron_ingot():
    ingot_mat = make_pbr_mat("ForgedIngot", (0.58, 0.61, 0.66), (0.28, 0.30, 0.33), rough=0.34, metal=0.96, noise_scale=26.0, bump_dist=0.008)

    def add_ingot(name, loc, rot):
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
        obj = bpy.context.active_object
        obj.name = name
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        for v in bm.verts:
            v.co.x *= 0.84
            v.co.y *= 0.38
            v.co.z *= 0.22
            # Trapezoidal cast bar taper at top
            if v.co.z > 0:
                v.co.x *= 0.84
                v.co.y *= 0.80
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=0.025, segments=2, affect="EDGES")
        bm.to_mesh(obj.data)
        bm.free()
        obj.rotation_euler = rot
        obj.data.materials.append(ingot_mat)
        for p in obj.data.polygons:
            p.use_smooth = True
        return obj

    add_ingot("IngotBottomL", (-0.10, 0.14, -0.18), (0.0, 0.0, 0.25))
    add_ingot("IngotBottomR", (0.12, -0.18, -0.18), (0.0, 0.0, 0.12))
    add_ingot("IngotTop", (0.0, -0.02, 0.05), (0.04, -0.06, -0.35))


def build_leather():
    hide_mat = make_pbr_mat("TannedHide", (0.46, 0.25, 0.12), (0.24, 0.11, 0.05), rough=0.68, noise_scale=24.0, bump_dist=0.012)
    cord_mat = make_pbr_mat("TieCord", (0.55, 0.42, 0.25), (0.30, 0.20, 0.10), rough=0.85, noise_scale=32.0)
    # Rolled leather hide cylinder + draped open flap + tie strap
    bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=0.22, depth=0.92, location=(-0.05, 0.05, 0.05))
    roll = bpy.context.active_object
    roll.rotation_euler = (math.radians(82), math.radians(15), math.radians(-32))
    roll.data.materials.append(hide_mat)
    # Draped tongue underneath
    bpy.ops.mesh.primitive_grid_add(x_subdivisions=12, y_subdivisions=12, size=0.88, location=(0.14, -0.14, -0.14))
    flap = bpy.context.active_object
    flap.scale = (1.05, 0.72, 1.0)
    flap.rotation_euler = (0.08, -0.12, -0.45)
    for v in flap.data.vertices:
        v.co.z += 0.05 * math.sin(v.co.x * 5.0) + 0.03 * math.cos(v.co.y * 6.0)
    mod = flap.modifiers.new("Thick", "SOLIDIFY")
    mod.thickness = 0.028
    flap.data.materials.append(hide_mat)
    # Binding leather strap around roll
    bpy.ops.mesh.primitive_torus_add(major_radius=0.228, minor_radius=0.022, location=(-0.05, 0.05, 0.05))
    strap = bpy.context.active_object
    strap.rotation_euler = roll.rotation_euler
    strap.data.materials.append(cord_mat)


def build_tarp():
    tarp_mat = make_pbr_mat("OliveTarp", (0.20, 0.29, 0.19), (0.09, 0.14, 0.09), rough=0.56, noise_scale=30.0, bump_dist=0.008)
    brass_mat = make_pbr_mat("BrassGrommet", (0.78, 0.62, 0.28), (0.45, 0.34, 0.12), rough=0.28, metal=0.95)
    # Folded waterproof canvas bundle (3 stacked folded cloth layers + brass grommets)
    for i, (dz, sx, sy, rz) in enumerate([( -0.16, 1.0, 0.76, 0.18), (0.0, 0.96, 0.72, 0.22), (0.15, 0.92, 0.68, 0.20)]):
        bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0.0, 0.0, dz))
        layer = bpy.context.active_object
        bm = bmesh.new()
        bm.from_mesh(layer.data)
        bmesh.ops.subdivide_edges(bm, edges=list(bm.edges), cuts=4, use_grid_fill=True)
        for v in bm.verts:
            v.co.x *= 0.94 * sx
            v.co.y *= 0.88 * sy
            v.co.z *= 0.13
            v.co.z += 0.022 * math.sin(v.co.x * 7.0 + i) * math.cos(v.co.y * 5.0)
        bm.to_mesh(layer.data)
        bm.free()
        layer.rotation_euler = (0.06, -0.05, rz)
        layer.data.materials.append(tarp_mat)
        for p in layer.data.polygons:
            p.use_smooth = True

    # Brass eyelets on upper corners
    for gx, gy in [(-0.34, -0.22), (0.34, 0.18), (0.28, -0.28)]:
        bpy.ops.mesh.primitive_torus_add(major_radius=0.042, minor_radius=0.014, location=(gx, gy, 0.22))
        g = bpy.context.active_object
        g.data.materials.append(brass_mat)


def build_bone():
    bone_mat = make_pbr_mat("AnimalBone", (0.78, 0.73, 0.62), (0.48, 0.42, 0.32), rough=0.52, noise_scale=18.0, bump_dist=0.008)

    def make_femur(loc, rot, scale=1.0):
        pts = [
            (-0.48 * scale, 0.0, 0.02 * scale),
            (-0.20 * scale, 0.02 * scale, -0.01 * scale),
            (0.18 * scale, -0.01 * scale, 0.0),
            (0.48 * scale, 0.0, 0.03 * scale),
        ]
        shaft = make_curve_tube("BoneShaft", pts, 0.075 * scale, bone_mat, bevel_res=8)
        shaft.location = Vector(loc)
        shaft.rotation_euler = rot
        for end_x, dy in [(-0.48 * scale, -0.055 * scale), (-0.48 * scale, 0.055 * scale), (0.48 * scale, -0.05 * scale), (0.48 * scale, 0.05 * scale)]:
            bpy.ops.mesh.primitive_uv_sphere_add(radius=0.095 * scale, location=(0, 0, 0))
            knob = bpy.context.active_object
            knob.parent = shaft
            knob.location = Vector((end_x, dy, 0.02 * scale))
            knob.scale = (1.15, 0.9, 0.95)
            knob.data.materials.append(bone_mat)

    make_femur((0.0, -0.06, -0.05), (0.15, -0.1, 0.42), scale=1.05)
    make_femur((0.04, 0.14, 0.10), (-0.2, 0.18, -0.58), scale=0.82)


def build_campfire():
    stone_mat = make_pbr_mat("HearthStone", (0.32, 0.31, 0.29), (0.13, 0.12, 0.11), rough=0.85, noise_scale=16.0, bump_dist=0.02)
    wood_mat = make_pbr_mat("CharredLog", (0.24, 0.14, 0.08), (0.06, 0.04, 0.03), rough=0.88, noise_scale=22.0, bump_dist=0.02)
    ember_mat = make_pbr_mat("Ember", (0.95, 0.32, 0.04), (0.22, 0.05, 0.01), rough=0.70, noise_scale=14.0, emission=((1.0, 0.35, 0.05), 3.6))
    flame_outer = make_pbr_mat("FlameOuter", (1.0, 0.42, 0.06), (0.85, 0.18, 0.02), rough=0.4, emission=((1.0, 0.45, 0.08), 5.0))
    flame_core = make_pbr_mat("FlameCore", (1.0, 0.88, 0.45), (1.0, 0.65, 0.18), rough=0.3, emission=((1.0, 0.90, 0.50), 7.5))

    # Ring of 9 fieldstones
    for i in range(9):
        a = (i / 9.0) * math.pi * 2.0
        r = 0.44
        s = add_displaced_rock(f"RingStone_{i}", 0.14, (r * math.cos(a), r * math.sin(a), -0.16), stone_mat, seed=i + 1, detail=2)
        s.scale = (1.15, 0.88, 0.72)
        s.rotation_euler = (0.0, 0.0, a)

    # Glowing ember bed
    eb = add_displaced_rock("EmberBed", 0.26, (0.0, 0.0, -0.17), ember_mat, seed=88, detail=2)
    eb.scale = (1.1, 1.1, 0.28)

    # 3 stacked logs
    for k, (lx, ly, lz, rx, ry, rz) in enumerate([
        (-0.08, -0.05, -0.05, 0.35, 0.28, 0.6),
        (0.08, 0.04, -0.04, -0.32, 0.35, 2.4),
        (0.0, 0.02, -0.02, 0.25, -0.38, -1.2),
    ]):
        bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=0.058, depth=0.68, location=(lx, ly, lz))
        log = bpy.context.active_object
        log.rotation_euler = (rx, ry, rz)
        log.data.materials.append(wood_mat)

    # Stylized sculpted flame tongues
    for fidx, (fx, fy, fz, rad, h, mat, rz) in enumerate([
        (0.0, 0.0, 0.18, 0.17, 0.52, flame_outer, 0.0),
        (-0.08, -0.06, 0.12, 0.11, 0.36, flame_outer, 0.8),
        (0.09, 0.05, 0.13, 0.10, 0.34, flame_outer, -0.7),
        (0.0, 0.0, 0.11, 0.09, 0.32, flame_core, 0.3),
    ]):
        bpy.ops.mesh.primitive_cone_add(vertices=18, radius1=rad, radius2=0.01, depth=h, location=(fx, fy, fz))
        fl = bpy.context.active_object
        fl.rotation_euler = (0.12 * math.sin(fidx), -0.10 * math.cos(fidx), rz)
        fl.data.materials.append(mat)


ITEMS = [
    ("T_UI_Item_Stone", build_stone),
    ("T_UI_Item_Vine", build_vine),
    ("T_UI_Item_Rope", build_rope),
    ("T_UI_Item_IronOre", build_iron_ore),
    ("T_UI_Item_IronIngot", build_iron_ingot),
    ("T_UI_Item_Leather", build_leather),
    ("T_UI_Item_Tarp", build_tarp),
    ("T_UI_Item_Bone", build_bone),
    ("T_UI_Item_Campfire", build_campfire),
]


def main():
    for name, builder in ITEMS:
        clear_scene()
        setup_studio()
        builder()
        out_path = OUT_DIR / f"{name}.png"
        bpy.context.scene.render.filepath = str(out_path)
        bpy.ops.render.render(write_still=True)
        print(f"Rendered {out_path}")


if __name__ == "__main__":
    main()

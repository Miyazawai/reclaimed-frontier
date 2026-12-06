r"""
High-Detail Hero Overhaul Blender Asset Generator for Reclaimed Frontier (重生荒野).
Run headlessly via:
  "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --python d:\program\荒野\scripts\build_hero_overhaul_blender.py

Outputs 13 multi-material GLB assets into:
  D:\ReclaimedFrontier\.scratch\RawAssets\CustomBlender\

Conventions:
  - Z-up meters, +X forward (except highway bridge spans whose roadway runs along Y
    at X=0, deck top Z=0, matching RiverValleyWorld.cpp placement at Z=434cm, Yaw=0).
  - Wildlife sub-meshes match RiverValleyWorld.cpp BuildWildlifeVisual exact joint pivots:
      Deer: HeadOffset=(0.44, 0, 0.90), LegOffsets=(0.36,+-0.14,0.74) / (-0.36,+-0.15,0.76), Leg tip Z=-0.74
      Wolf: HeadOffset=(0.34, 0, 0.62), LegOffsets=(0.26,+-0.13,0.48) / (-0.30,+-0.13,0.48), Leg tip Z=-0.48
"""

import math
import os
import random
import bpy
import bmesh
from mathutils import Matrix, Vector, Euler

OUT_DIR = r"D:\ReclaimedFrontier\.scratch\RawAssets\CustomBlender"
os.makedirs(OUT_DIR, exist_ok=True)


# ---------------------------------------------------------------------------
# Scene, Material & Geometry Helpers
# ---------------------------------------------------------------------------

def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def get_mat(name, base_color=(0.5, 0.4, 0.3, 1.0), roughness=0.78, metallic=0.0, emission=None):
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name=name)
        mat.use_nodes = True
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        if bsdf:
            bsdf.inputs["Base Color"].default_value = base_color
            bsdf.inputs["Roughness"].default_value = roughness
            bsdf.inputs["Metallic"].default_value = metallic
            if emission is not None and "Emission Color" in bsdf.inputs:
                bsdf.inputs["Emission Color"].default_value = (*emission[:3], 1.0)
                bsdf.inputs["Emission Strength"].default_value = 3.0
    return mat


def palette_materials():
    """Consistent canonical slot names matching import_custom_overhaul.py."""
    return {
        "bridgeasphalt":   get_mat("bridgeasphalt",   (0.13, 0.13, 0.14, 1.0), 0.88),
        "bridgepaint":     get_mat("bridgepaint",     (0.76, 0.56, 0.14, 1.0), 0.78),
        "concretebunker":  get_mat("concretebunker",  (0.42, 0.43, 0.41, 1.0), 0.88),
        "forgediron":      get_mat("forgediron",      (0.12, 0.12, 0.13, 1.0), 0.42, metallic=0.88),
        "rustedsteel":     get_mat("rustedsteel",     (0.28, 0.18, 0.13, 1.0), 0.68, metallic=0.62),
        "stonemasonry":    get_mat("stonemasonry",    (0.33, 0.32, 0.30, 1.0), 0.90),
        "mossystone":      get_mat("mossystone",      (0.24, 0.29, 0.21, 1.0), 0.92),
        "weatheredtimber": get_mat("weatheredtimber", (0.28, 0.19, 0.12, 1.0), 0.84),
        "ropelashing":     get_mat("ropelashing",     (0.52, 0.42, 0.26, 1.0), 0.90),
        "barkthatch":      get_mat("barkthatch",      (0.21, 0.15, 0.09, 1.0), 0.92),
        "canvashide":      get_mat("canvashide",      (0.45, 0.38, 0.29, 1.0), 0.86),
        "deercoat":        get_mat("deercoat",        (0.46, 0.31, 0.18, 1.0), 0.80),
        "antlerbone":      get_mat("antlerbone",      (0.74, 0.68, 0.57, 1.0), 0.70),
        "darkhoof":        get_mat("darkhoof",        (0.09, 0.08, 0.08, 1.0), 0.52),
        "wolffur":         get_mat("wolffur",         (0.27, 0.26, 0.25, 1.0), 0.87),
    }


def merge_bmesh(dst_bm, src_bm, mat_idx=0, smooth=None):
    vert_map = {v: dst_bm.verts.new(v.co) for v in src_bm.verts}
    for f in src_bm.faces:
        try:
            nf = dst_bm.faces.new([vert_map[v] for v in f.verts])
            nf.material_index = mat_idx
            nf.smooth = f.smooth if smooth is None else smooth
        except ValueError:
            pass
    src_bm.free()


def assign_triplanar_uvs(bm, uv_scale=0.55):
    uv_layer = bm.loops.layers.uv.verify()
    for f in bm.faces:
        n = f.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in f.loops:
            v = loop.vert.co
            if az >= ax and az >= ay:
                u, w = v.x * uv_scale, v.y * uv_scale
            elif ax >= ay and ax >= az:
                u, w = v.y * uv_scale, v.z * uv_scale
            else:
                u, w = v.x * uv_scale, v.z * uv_scale
            loop[uv_layer].uv = (u, w)


def add_box(bm, center, size, mat_idx=0, rot_euler=None, bevel_width=0.0, bevel_segs=2, smooth=False):
    b_temp = bmesh.new()
    bmesh.ops.create_cube(b_temp, size=1.0)
    bmesh.ops.transform(b_temp, matrix=Matrix.Diagonal((size[0], size[1], size[2], 1.0)), verts=b_temp.verts)
    if bevel_width > 0.0:
        bmesh.ops.bevel(
            b_temp,
            geom=list(b_temp.edges),
            offset=bevel_width,
            segments=bevel_segs,
            affect='EDGES',
            clamp_overlap=True,
        )
    if rot_euler is not None:
        bmesh.ops.transform(b_temp, matrix=Euler(rot_euler, 'XYZ').to_matrix().to_4x4(), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Matrix.Translation(Vector(center)), verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=smooth)


def add_beam_between(bm, p0, p1, width_x, width_y, mat_idx=0, bevel_width=0.012, smooth=False):
    v0, v1 = Vector(p0), Vector(p1)
    diff = v1 - v0
    length = diff.length
    if length < 1e-4:
        return
    mid = (v0 + v1) * 0.5
    quat = Vector((0, 0, 1)).rotation_difference(diff.normalized())
    b_temp = bmesh.new()
    bmesh.ops.create_cube(b_temp, size=1.0)
    bmesh.ops.transform(b_temp, matrix=Matrix.Diagonal((width_x, width_y, length, 1.0)), verts=b_temp.verts)
    if bevel_width > 0.0:
        bmesh.ops.bevel(b_temp, geom=list(b_temp.edges), offset=bevel_width, segments=1, affect='EDGES', clamp_overlap=True)
    bmesh.ops.transform(b_temp, matrix=quat.to_matrix().to_4x4(), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Matrix.Translation(mid), verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=smooth)


def add_cylinder_between(bm, p0, p1, r0, r1=None, segs=12, mat_idx=0, smooth=True, cap_ends=True):
    if r1 is None:
        r1 = r0
    v0, v1 = Vector(p0), Vector(p1)
    diff = v1 - v0
    length = diff.length
    if length < 1e-4:
        return
    mid = (v0 + v1) * 0.5
    quat = Vector((0, 0, 1)).rotation_difference(diff.normalized())
    b_temp = bmesh.new()
    bmesh.ops.create_cone(
        b_temp,
        cap_ends=cap_ends,
        cap_tris=False,
        segments=segs,
        radius1=r0,
        radius2=r1,
        depth=length,
    )
    bmesh.ops.transform(b_temp, matrix=quat.to_matrix().to_4x4(), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Matrix.Translation(mid), verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=smooth)


def add_ellipsoid(bm, center, radii, rot_euler=(0, 0, 0), segs_u=16, segs_v=10, mat_idx=0, smooth=True):
    b_temp = bmesh.new()
    bmesh.ops.create_uvsphere(b_temp, u_segments=segs_u, v_segments=segs_v, radius=1.0)
    bmesh.ops.transform(b_temp, matrix=Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0)), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Euler(rot_euler, 'XYZ').to_matrix().to_4x4(), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Matrix.Translation(Vector(center)), verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=smooth)


def add_extruded_profile_y(bm, profile_xz, y0, y1, mat_idx=0, cap_ends=True, smooth=False, y_divs=1, xform=None):
    """Extrude a closed 2D (x, z) polygon along Y from y0 to y1."""
    n = len(profile_xz)
    if n < 3 or abs(y1 - y0) < 1e-5:
        return
    b_temp = bmesh.new()
    rings = []
    for s in range(y_divs + 1):
        y = y0 + (y1 - y0) * (s / float(y_divs))
        ring = [b_temp.verts.new((pt[0], y, pt[1])) for pt in profile_xz]
        rings.append(ring)
    for s in range(y_divs):
        r0, r1 = rings[s], rings[s + 1]
        for i in range(n):
            j = (i + 1) % n
            try:
                f = b_temp.faces.new([r0[i], r0[j], r1[j], r1[i]])
                f.smooth = smooth
            except ValueError:
                pass
    if cap_ends:
        try:
            f0 = b_temp.faces.new(list(reversed(rings[0])))
            f0.smooth = False
        except ValueError:
            pass
        try:
            f1 = b_temp.faces.new(rings[-1])
            f1.smooth = False
        except ValueError:
            pass
    bmesh.ops.recalc_face_normals(b_temp, faces=b_temp.faces)
    if xform is not None:
        bmesh.ops.transform(b_temp, matrix=xform, verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=None)


def add_lofted_rings(bm, rings, mat_idx=0, cap_start=True, cap_end=True, smooth=True, xform=None):
    """Loft a sequence of equal-length 3D vertex rings into a watertight organic mesh."""
    if len(rings) < 2:
        return
    n = len(rings[0])
    b_temp = bmesh.new()
    bm_rings = []
    for ring in rings:
        bm_rings.append([b_temp.verts.new(Vector(p)) for p in ring])
    for s in range(len(bm_rings) - 1):
        r0, r1 = bm_rings[s], bm_rings[s + 1]
        for i in range(n):
            j = (i + 1) % n
            try:
                f = b_temp.faces.new([r0[i], r0[j], r1[j], r1[i]])
                f.smooth = smooth
            except ValueError:
                pass
    if cap_start:
        c0 = sum((v.co for v in bm_rings[0]), Vector()) / float(n)
        vc0 = b_temp.verts.new(c0)
        for i in range(n):
            j = (i + 1) % n
            try:
                f = b_temp.faces.new([bm_rings[0][j], bm_rings[0][i], vc0])
                f.smooth = smooth
            except ValueError:
                pass
    if cap_end:
        c1 = sum((v.co for v in bm_rings[-1]), Vector()) / float(n)
        vc1 = b_temp.verts.new(c1)
        for i in range(n):
            j = (i + 1) % n
            try:
                f = b_temp.faces.new([bm_rings[-1][i], bm_rings[-1][j], vc1])
                f.smooth = smooth
            except ValueError:
                pass
    bmesh.ops.recalc_face_normals(b_temp, faces=b_temp.faces)
    if xform is not None:
        bmesh.ops.transform(b_temp, matrix=xform, verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=smooth)


def add_curved_tube(bm, points, radii, segs=10, mat_idx=0, cap_start=True, cap_end=True, smooth=True, xform=None):
    """Loft a smooth circular/elliptical tube along a 3D polyline using parallel transport frames."""
    pts = [Vector(p) for p in points]
    if len(pts) < 2:
        return
    if isinstance(radii, (int, float)):
        radii = [(float(radii), float(radii))] * len(pts)
    else:
        radii = [(r, r) if isinstance(r, (int, float)) else (r[0], r[1]) for r in radii]

    rings = []
    prev_tan = None
    u_vec = None
    for idx, p in enumerate(pts):
        if idx == 0:
            tan = (pts[1] - pts[0]).normalized()
        elif idx == len(pts) - 1:
            tan = (pts[-1] - pts[-2]).normalized()
        else:
            t0 = (pts[idx] - pts[idx - 1]).normalized()
            t1 = (pts[idx + 1] - pts[idx]).normalized()
            tan = (t0 + t1)
            tan = tan.normalized() if tan.length > 1e-5 else t1
        if prev_tan is None:
            ref = Vector((0, 0, 1)) if abs(tan.z) < 0.92 else Vector((1, 0, 0))
            u_vec = tan.cross(ref).normalized()
        else:
            rot = prev_tan.rotation_difference(tan)
            u_vec = (rot @ u_vec).normalized()
        v_vec = tan.cross(u_vec).normalized()
        prev_tan = tan

        rx, ry = radii[idx]
        ring = []
        for s in range(segs):
            ang = 2.0 * math.pi * s / float(segs)
            offset = u_vec * (math.cos(ang) * rx) + v_vec * (math.sin(ang) * ry)
            ring.append(p + offset)
        rings.append(ring)

    add_lofted_rings(bm, rings, mat_idx=mat_idx, cap_start=cap_start, cap_end=cap_end, smooth=smooth, xform=xform)


def add_rope_lashing(bm, center, axis_vec, radius, turns=4, rope_r=0.014, mat_idx=0):
    """Wrap a helical coiled rope lashing around a timber joint."""
    axis = Vector(axis_vec).normalized()
    ref = Vector((0, 0, 1)) if abs(axis.z) < 0.92 else Vector((1, 0, 0))
    u = axis.cross(ref).normalized()
    v = axis.cross(u).normalized()
    c = Vector(center)
    span = turns * rope_r * 2.1
    steps = turns * 10
    pts = []
    for i in range(steps + 1):
        t = i / float(steps)
        ang = t * turns * 2.0 * math.pi
        axial = (t - 0.5) * span
        p = c + axis * axial + (u * math.cos(ang) + v * math.sin(ang)) * (radius + rope_r * 0.72)
        pts.append(p)
    add_curved_tube(bm, pts, rope_r, segs=6, mat_idx=mat_idx, smooth=True)


def add_i_beam(bm, p0, p1, height=0.28, width=0.14, web_t=0.022, flange_t=0.024, mat_idx=0):
    """Build a true structural steel I-beam between p0 and p1 (web vertical in local Z)."""
    v0, v1 = Vector(p0), Vector(p1)
    diff = v1 - v0
    length = diff.length
    if length < 1e-4:
        return
    mid = (v0 + v1) * 0.5
    ux = diff.normalized()
    uz = Vector((0, 0, 1))
    if abs(ux.dot(uz)) > 0.95:
        uz = Vector((1, 0, 0))
    uy = uz.cross(ux).normalized()
    uz = ux.cross(uy).normalized()
    rot_mat = Matrix((ux, uy, uz)).transposed().to_4x4()
    xform = Matrix.Translation(mid) @ rot_mat

    b_temp = bmesh.new()
    # Web
    b_web = bmesh.new()
    bmesh.ops.create_cube(b_web, size=1.0)
    bmesh.ops.transform(b_web, matrix=Matrix.Diagonal((length, web_t, height - 2 * flange_t, 1.0)), verts=b_web.verts)
    merge_bmesh(b_temp, b_web, mat_idx=mat_idx, smooth=False)
    # Top & Bottom flanges
    for sz in (-1, 1):
        b_fl = bmesh.new()
        bmesh.ops.create_cube(b_fl, size=1.0)
        bmesh.ops.transform(b_fl, matrix=Matrix.Diagonal((length, width, flange_t, 1.0)), verts=b_fl.verts)
        bmesh.ops.bevel(b_fl, geom=list(b_fl.edges), offset=0.004, segments=1, affect='EDGES', clamp_overlap=True)
        bmesh.ops.transform(b_fl, matrix=Matrix.Translation((0, 0, sz * (height * 0.5 - flange_t * 0.5))), verts=b_fl.verts)
        merge_bmesh(b_temp, b_fl, mat_idx=mat_idx, smooth=False)

    bmesh.ops.transform(b_temp, matrix=xform, verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=False)


def add_rock_chunk(bm, center, radii, seed=1, mat_idx=0, rot_euler=(0, 0, 0)):
    """Sculpted faceted/beveled stone or concrete chunk."""
    rng = random.Random(seed)
    b_temp = bmesh.new()
    bmesh.ops.create_icosphere(b_temp, subdivisions=2, radius=1.0)
    for v in b_temp.verts:
        jitter = 1.0 + rng.uniform(-0.22, 0.22)
        v.co.x *= radii[0] * jitter
        v.co.y *= radii[1] * jitter
        v.co.z *= radii[2] * jitter
    bmesh.ops.transform(b_temp, matrix=Euler(rot_euler, 'XYZ').to_matrix().to_4x4(), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Matrix.Translation(Vector(center)), verts=b_temp.verts)
    merge_bmesh(bm, b_temp, mat_idx=mat_idx, smooth=False)


def finalize_and_export(name, bm, materials, uv_scale=0.55, edge_split_deg=42.0, subsurf_levels=0):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    assign_triplanar_uvs(bm, uv_scale=uv_scale)

    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    for m in materials:
        obj.data.materials.append(m)

    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)

    if subsurf_levels > 0:
        sub = obj.modifiers.new(name="Subsurf", type='SUBSURF')
        sub.levels = subsurf_levels
        sub.render_levels = subsurf_levels
        bpy.ops.object.modifier_apply(modifier=sub.name)

    if edge_split_deg is not None:
        mod = obj.modifiers.new(name="EdgeSplit", type='EDGE_SPLIT')
        mod.use_edge_angle = True
        mod.split_angle = math.radians(edge_split_deg)
        bpy.ops.object.modifier_apply(modifier=mod.name)

    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj

    out_path = os.path.join(OUT_DIR, f"{name}.glb")
    bpy.ops.export_scene.gltf(
        filepath=out_path,
        export_format='GLB',
        use_selection=True,
        export_yup=True,
        export_apply=True,
        export_normals=True,
        export_texcoords=True,
        export_materials='EXPORT',
    )

    verts = obj.data.vertices
    xs = [v.co.x for v in verts]
    ys = [v.co.y for v in verts]
    zs = [v.co.z for v in verts]
    slots = [m.name for m in obj.data.materials]
    print(
        f"[EXPORTED] {name}.glb | verts={len(verts)} polys={len(obj.data.polygons)} "
        f"| X=[{min(xs):.2f},{max(xs):.2f}] Y=[{min(ys):.2f},{max(ys):.2f}] Z=[{min(zs):.2f},{max(zs):.2f}] "
        f"| mats={slots}"
    )
    return out_path


# ---------------------------------------------------------------------------
# Shared Highway Bridge Profiles (Y=length, X=width 7.8m, Z=0 deck top)
# ---------------------------------------------------------------------------

JERSEY_RIGHT_XZ = [
    (3.48, -0.02),
    (3.90, -0.02),
    (3.90, 0.93),
    (3.86, 0.95),
    (3.69, 0.95),
    (3.66, 0.93),
    (3.64, 0.34),
    (3.52, 0.14),
    (3.48, 0.12),
]

IBEAM_GIRDER_XZ = [
    (-0.26, -1.60),
    (0.26, -1.60),
    (0.26, -1.40),
    (0.12, -1.32),
    (0.12, -0.56),
    (0.24, -0.46),
    (0.24, -0.36),
    (-0.24, -0.36),
    (-0.24, -0.46),
    (-0.12, -0.56),
    (-0.12, -1.32),
    (-0.26, -1.40),
]


def add_jersey_barriers_span(bm, y0, y1, mat_conc, mat_iron, xform=None, scuppers=True, handrails=True):
    length = y1 - y0
    # Split into 4m joints for expansion seams
    joint_len = 4.0
    n_segs = max(1, int(round(length / joint_len)))
    step = length / n_segs
    for s in range(n_segs):
        sy0 = y0 + s * step + 0.015
        sy1 = y0 + (s + 1) * step - 0.015
        for side in (-1, 1):
            prof = JERSEY_RIGHT_XZ if side > 0 else [(-p[0], p[1]) for p in reversed(JERSEY_RIGHT_XZ)]
            add_extruded_profile_y(bm, prof, sy0, sy1, mat_idx=mat_conc, smooth=False, xform=xform)
            if scuppers:
                # Drainage scupper bevel block detail at mid-segment base
                sc_y = 0.5 * (sy0 + sy1)
                b_sc = bmesh.new()
                bmesh.ops.create_cube(b_sc, size=1.0)
                bmesh.ops.transform(b_sc, matrix=Matrix.Diagonal((0.14, 0.28, 0.10, 1.0)), verts=b_sc.verts)
                bmesh.ops.transform(b_sc, matrix=Matrix.Translation((side * 3.49, sc_y, 0.06)), verts=b_sc.verts)
                if xform is not None:
                    bmesh.ops.transform(b_sc, matrix=xform, verts=b_sc.verts)
                merge_bmesh(bm, b_sc, mat_idx=mat_iron, smooth=False)

    if handrails:
        post_spacing = 2.66
        n_posts = max(2, int(round(length / post_spacing)) + 1)
        for side in (-1, 1):
            px = side * 3.775
            post_ys = [y0 + 0.35 + (length - 0.70) * (i / float(n_posts - 1)) for i in range(n_posts)]
            for py in post_ys:
                b_post = bmesh.new()
                # Base flange + vertical I-post + cap
                b_base = bmesh.new()
                bmesh.ops.create_cube(b_base, size=1.0)
                bmesh.ops.transform(b_base, matrix=Matrix.Diagonal((0.18, 0.18, 0.03, 1.0)), verts=b_base.verts)
                bmesh.ops.transform(b_base, matrix=Matrix.Translation((px, py, 0.965)), verts=b_base.verts)
                merge_bmesh(b_post, b_base, mat_idx=mat_iron, smooth=False)

                b_st = bmesh.new()
                bmesh.ops.create_cube(b_st, size=1.0)
                bmesh.ops.transform(b_st, matrix=Matrix.Diagonal((0.065, 0.075, 0.42, 1.0)), verts=b_st.verts)
                bmesh.ops.bevel(b_st, geom=list(b_st.edges), offset=0.008, segments=1, affect='EDGES', clamp_overlap=True)
                bmesh.ops.transform(b_st, matrix=Matrix.Translation((px, py, 1.18)), verts=b_st.verts)
                merge_bmesh(b_post, b_st, mat_idx=mat_iron, smooth=False)
                if xform is not None:
                    bmesh.ops.transform(b_post, matrix=xform, verts=b_post.verts)
                merge_bmesh(bm, b_post, mat_idx=mat_iron, smooth=False)

            for rz in (1.16, 1.37):
                p_start = Vector((px, y0 + 0.08, rz))
                p_end = Vector((px, y1 - 0.08, rz))
                if xform is not None:
                    p_start = xform @ p_start
                    p_end = xform @ p_end
                add_cylinder_between(bm, p_start, p_end, 0.026, 0.026, segs=8, mat_idx=mat_iron, smooth=True)


# ---------------------------------------------------------------------------
# 1. SM_HighwayBridge_Segment.glb (16.0m long along Y, 7.8m wide X, Z=0 top)
# ---------------------------------------------------------------------------

def build_highway_bridge_segment():
    clear_scene()
    pal = palette_materials()
    mats = [pal["bridgeasphalt"], pal["bridgepaint"], pal["concretebunker"], pal["forgediron"]]
    # 0 asphalt, 1 paint, 2 concrete, 3 iron
    bm = bmesh.new()

    y0, y1 = -8.0, 8.0
    # Crowned beveled asphalt carriageway (X = -3.05 .. +3.05, 4m expansion joints)
    asphalt_prof = [
        (-3.04, -0.22),
        (3.04, -0.22),
        (3.04, -0.015),
        (2.98, 0.0),
        (0.0, 0.022),
        (-2.98, 0.0),
        (-3.04, -0.015),
    ]
    for seg in range(4):
        sy0 = y0 + seg * 4.0 + 0.018
        sy1 = y0 + (seg + 1) * 4.0 - 0.018
        add_extruded_profile_y(bm, asphalt_prof, sy0, sy1, mat_idx=0, smooth=False)

    # Faded double-yellow dashed center lines & white shoulder lines
    for dx in (-0.11, 0.11):
        for dash in range(8):
            dy_c = -7.0 + dash * 2.0
            dash_len = 1.25 if (dash % 3 != 1) else 0.98  # weathered patchy dashes
            add_box(bm, (dx, dy_c, 0.023), (0.09, dash_len, 0.008), mat_idx=1, bevel_width=0.002)
    for sx in (-2.80, 2.80):
        for seg in range(4):
            sy_c = -6.0 + seg * 4.0
            add_box(bm, (sx, sy_c, 0.004), (0.10, 3.65, 0.007), mat_idx=1, bevel_width=0.002)

    # Sidewalk curbs (X = +-3.04 .. +-3.50, Z = -0.22 .. +0.13)
    for side in (-1, 1):
        curb_prof = [
            (3.04, -0.22), (3.52, -0.22), (3.52, 0.13), (3.08, 0.13), (3.04, 0.09)
        ] if side > 0 else [
            (-3.52, -0.22), (-3.04, -0.22), (-3.04, 0.09), (-3.08, 0.13), (-3.52, 0.13)
        ]
        for seg in range(8):
            sy0 = y0 + seg * 2.0 + 0.012
            sy1 = y0 + (seg + 1) * 2.0 - 0.012
            add_extruded_profile_y(bm, curb_prof, sy0, sy1, mat_idx=2, smooth=False)

    # Jersey Barriers + Steel Handrail Posts
    add_jersey_barriers_span(bm, y0, y1, mat_conc=2, mat_iron=3)

    # Cantilevered Concrete Bridge Deck Slab Soffit (Z = -0.44 .. -0.21)
    soffit_prof = [
        (-3.55, -0.44),
        (3.55, -0.44),
        (3.88, -0.25),
        (3.88, -0.02),
        (-3.88, -0.02),
        (-3.88, -0.25),
    ]
    add_extruded_profile_y(bm, soffit_prof, y0, y1, mat_idx=2, smooth=False)

    # 4 Longitudinal Concrete I-Beam Girders (Z = -1.60 .. -0.36)
    for gx in (-2.55, -0.85, 0.85, 2.55):
        g_prof = [(p[0] + gx, p[1]) for p in IBEAM_GIRDER_XZ]
        add_extruded_profile_y(bm, g_prof, y0, y1, mat_idx=2, smooth=False)
        # Elastomeric + steel bearing plates at girder ends
        for by in (-7.65, 7.65):
            add_box(bm, (gx, by, -1.62), (0.56, 0.44, 0.05), mat_idx=3, bevel_width=0.008)

    # Transverse Concrete Cross-Diaphragms
    for dy in (-7.65, -2.55, 2.55, 7.65):
        add_box(bm, (0.0, dy, -0.96), (6.50, 0.34, 1.06), mat_idx=2, bevel_width=0.02)

    finalize_and_export("SM_HighwayBridge_Segment", bm, mats, uv_scale=0.35)


# ---------------------------------------------------------------------------
# 2. SM_HighwayBridge_BrokenEnd.glb (8.0m long Y, shattered +Y edge + 18 rebar)
# ---------------------------------------------------------------------------

def build_highway_bridge_broken_end():
    clear_scene()
    pal = palette_materials()
    mats = [
        pal["bridgeasphalt"],
        pal["bridgepaint"],
        pal["concretebunker"],
        pal["forgediron"],
        pal["rustedsteel"],
    ]
    # 0 asphalt, 1 paint, 2 concrete, 3 iron, 4 rustedsteel
    bm = bmesh.new()
    rng = random.Random(2026)

    y0 = -4.0
    # Intact rear half (-4.0 .. +2.0), ragged fracture zone (+2.0 .. +3.95)
    # Build deck & asphalt as 16 longitudinal strips across X with jagged break lengths
    n_strips = 16
    x_min, x_max = -3.04, 3.04
    strip_w = (x_max - x_min) / n_strips
    # Jagged fracture profile: V-notched + stepped edge
    strip_breaks = []
    for i in range(n_strips):
        xc = x_min + (i + 0.5) * strip_w
        # Natural jagged break curve around Y=+3.15
        yb = 3.25 - 0.55 * math.exp(-((xc - 0.35) ** 2) / 2.6) + rng.uniform(-0.38, 0.42)
        yb = max(2.25, min(3.92, yb))
        strip_breaks.append((xc, yb))

        crown_z = 0.022 * (1.0 - abs(xc) / 3.04)
        # Concrete deck slab strip (protrudes slightly past cracked asphalt)
        add_box(bm, (xc, 0.5 * (y0 + yb), -0.32), (strip_w + 0.015, yb - y0, 0.24), mat_idx=2, bevel_width=0.015)
        # Asphalt strip ending slightly earlier & cracked
        ya = yb - rng.uniform(0.08, 0.35)
        add_box(bm, (xc, 0.5 * (y0 + ya), -0.105 + crown_z * 0.5), (strip_w + 0.01, ya - y0, 0.21 + crown_z), mat_idx=0, bevel_width=0.012)

    # Faded paint lines breaking cleanly before fracture
    for dx in (-0.11, 0.11):
        for dy_c, dlen in [(-3.0, 1.25), (-1.0, 1.20), (1.0, 1.15), (2.25, 0.45)]:
            add_box(bm, (dx, dy_c, 0.023), (0.09, dlen, 0.008), mat_idx=1, bevel_width=0.002)
    for sx in (-2.80, 2.80):
        add_box(bm, (sx, -0.5, 0.004), (0.10, 6.4, 0.007), mat_idx=1, bevel_width=0.002)

    # Sidewalk curbs & cantilevered overhang soffits tapering/breaking raggedly
    for side in (-1, 1):
        curb_end = 3.15 if side < 0 else 2.75
        curb_prof = [
            (3.04, -0.22), (3.52, -0.22), (3.52, 0.13), (3.08, 0.13), (3.04, 0.09)
        ] if side > 0 else [
            (-3.52, -0.22), (-3.04, -0.22), (-3.04, 0.09), (-3.08, 0.13), (-3.52, 0.13)
        ]
        add_extruded_profile_y(bm, curb_prof, y0, curb_end, mat_idx=2, smooth=False)

        soff_x = side * 3.68
        add_box(bm, (soff_x, 0.5 * (y0 + curb_end - 0.1), -0.24), (0.42, curb_end - y0 - 0.1, 0.24), mat_idx=2, bevel_width=0.02)

        # Jersey barriers intact up to Y ~ +1.8, then crumbled broken sections
        j_intact_end = 1.95 if side < 0 else 1.55
        prof = JERSEY_RIGHT_XZ if side > 0 else [(-p[0], p[1]) for p in reversed(JERSEY_RIGHT_XZ)]
        add_extruded_profile_y(bm, prof, y0, j_intact_end, mat_idx=2, smooth=False)

        # Crumbled stepped barrier stub
        add_box(bm, (side * 3.69, j_intact_end + 0.45, 0.28), (0.40, 0.92, 0.62), mat_idx=2, rot_euler=(0.06, side * 0.05, 0.03), bevel_width=0.03)
        add_rock_chunk(bm, (side * 3.68, j_intact_end + 1.05, 0.16), (0.24, 0.34, 0.20), seed=50 + side, mat_idx=2)

    # Handrail posts & bent fractured end rails
    add_jersey_barriers_span(bm, y0, 1.55, mat_conc=2, mat_iron=3, scuppers=True, handrails=True)
    # Bent drooping end rail stubs past Y=+1.55
    for side in (-1, 1):
        px = side * 3.775
        add_curved_tube(
            bm,
            [(px, 1.50, 1.37), (px + side * 0.08, 2.25, 1.25), (px + side * 0.18, 2.85, 0.85)],
            0.025, segs=8, mat_idx=3
        )
        add_curved_tube(
            bm,
            [(px, 1.50, 1.16), (px - side * 0.05, 2.10, 0.98), (px - side * 0.12, 2.55, 0.62)],
            0.024, segs=8, mat_idx=3
        )

    # 4 Longitudinal I-Beam Girders snapping off at staggered lengths
    girder_breaks = [2.45, 2.95, 2.65, 2.20]
    for gx, g_end in zip((-2.55, -0.85, 0.85, 2.55), girder_breaks):
        g_prof = [(p[0] + gx, p[1]) for p in IBEAM_GIRDER_XZ]
        add_extruded_profile_y(bm, g_prof, y0, g_end, mat_idx=2, smooth=False)
        # Spalled fractured girder nose chunk
        add_rock_chunk(bm, (gx, g_end + 0.12, -0.95), (0.22, 0.28, 0.56), seed=int(abs(gx * 100)), mat_idx=2)
        add_box(bm, (gx, -3.65, -1.62), (0.56, 0.44, 0.05), mat_idx=3, bevel_width=0.008)

    # Transverse Diaphragm at rear & mid
    for dy in (-3.65, 0.55):
        add_box(bm, (0.0, dy, -0.96), (6.50, 0.34, 1.06), mat_idx=2, bevel_width=0.02)

    # Scattered broken concrete & asphalt rubble chunks resting near the fractured lip
    for k in range(10):
        rx = rng.uniform(-3.3, 3.3)
        ry = rng.uniform(1.6, 3.2)
        add_rock_chunk(bm, (rx, ry, 0.05), (rng.uniform(0.14, 0.32), rng.uniform(0.14, 0.28), rng.uniform(0.06, 0.14)), seed=300 + k, mat_idx=2 if k % 3 else 0)

    # 18 Protruding Bent/Twisted Rusted Steel Rebar Rods sticking 1.0-2.2m past fracture edge!
    rebar_anchors = []
    # 12 deck-slab rebar rods across X
    for idx in range(12):
        rx = -3.35 + idx * (6.70 / 11.0)
        # Find nearest strip break
        best_yb = min(strip_breaks, key=lambda sb: abs(sb[0] - rx))[1]
        rz = -0.14 if (idx % 2 == 0) else -0.34
        rebar_anchors.append((rx, best_yb - 0.15, rz, rng.uniform(1.15, 2.15)))
    # 4 lower girder flange rebar rods
    for gx, g_end in zip((-2.55, -0.85, 0.85, 2.55), girder_breaks):
        rebar_anchors.append((gx + rng.uniform(-0.10, 0.10), g_end - 0.10, -1.48, rng.uniform(1.30, 2.10)))
    # 2 Jersey parapet longitudinal rebar rods
    for side in (-1, 1):
        rebar_anchors.append((side * 3.72, 2.40, 0.52, rng.uniform(1.05, 1.65)))

    for idx, (rx, ry, rz, ext_len) in enumerate(rebar_anchors):
        dx1 = rng.uniform(-0.16, 0.16)
        dx2 = dx1 + rng.uniform(-0.24, 0.24)
        dz1 = rng.uniform(-0.28, 0.08)
        dz2 = dz1 - rng.uniform(0.25, 0.65)
        pts = [
            (rx, ry, rz),
            (rx + dx1 * 0.4, ry + ext_len * 0.38, rz + dz1 * 0.4),
            (rx + dx1, ry + ext_len * 0.72, rz + dz1),
            (rx + dx2, ry + ext_len, rz + dz2),
        ]
        add_curved_tube(bm, pts, rng.uniform(0.017, 0.023), segs=8, mat_idx=4, smooth=True)

    finalize_and_export("SM_HighwayBridge_BrokenEnd", bm, mats, uv_scale=0.35)


# ---------------------------------------------------------------------------
# 3. SM_HighwayBridge_FallenSlab.glb (11.0m fractured collapsed deck slab)
# ---------------------------------------------------------------------------

def build_highway_bridge_fallen_slab():
    clear_scene()
    pal = palette_materials()
    mats = [
        pal["bridgeasphalt"],
        pal["bridgepaint"],
        pal["concretebunker"],
        pal["forgediron"],
        pal["rustedsteel"],
    ]
    # Build in slab-local space first, then transform into dramatic collapsed resting pose
    bm_local = bmesh.new()
    rng = random.Random(404)

    # 11.0m long (-5.5 .. +5.5), 7.6m wide (-3.8 .. +3.8)
    n_strips = 14
    x_min, x_max = -2.95, 2.95
    strip_w = (x_max - x_min) / n_strips
    end_breaks = []
    for i in range(n_strips):
        xc = x_min + (i + 0.5) * strip_w
        y_lo = -5.45 + 0.45 * math.sin(xc * 0.7) + rng.uniform(-0.35, 0.35)
        y_hi = 5.45 - 0.50 * math.cos(xc * 0.6) + rng.uniform(-0.35, 0.35)
        end_breaks.append((xc, y_lo, y_hi))
        add_box(bm_local, (xc, 0.5 * (y_lo + y_hi), -0.32), (strip_w + 0.02, y_hi - y_lo, 0.24), mat_idx=2, bevel_width=0.015)
        # Cracked asphalt patches
        ya0 = y_lo + rng.uniform(0.15, 0.45)
        ya1 = y_hi - rng.uniform(0.15, 0.45)
        add_box(bm_local, (xc, 0.5 * (ya0 + ya1), -0.10), (strip_w + 0.015, ya1 - ya0, 0.20), mat_idx=0, bevel_width=0.012)

    # Broken yellow center stripe & white edge stripe
    for dx in (-0.11, 0.11):
        for dy_c in (-3.6, -1.2, 1.3, 3.4):
            add_box(bm_local, (dx, dy_c, 0.005), (0.09, 1.35, 0.008), mat_idx=1)
    for sx in (-2.75, 2.75):
        add_box(bm_local, (sx, 0.0, 0.004), (0.10, 8.8, 0.007), mat_idx=1)

    # Partial broken Jersey parapets & curbs
    for side in (-1, 1):
        add_box(bm_local, (side * 3.25, 0.1 * side, -0.05), (0.58, 9.6, 0.34), mat_idx=2, bevel_width=0.02)
        prof = JERSEY_RIGHT_XZ if side > 0 else [(-p[0], p[1]) for p in reversed(JERSEY_RIGHT_XZ)]
        if side < 0:
            add_extruded_profile_y(bm_local, prof, -4.4, 3.6, mat_idx=2, smooth=False)
        else:
            add_extruded_profile_y(bm_local, prof, -3.2, 1.4, mat_idx=2, smooth=False)
            add_extruded_profile_y(bm_local, prof, 2.2, 4.5, mat_idx=2, smooth=False)

    # Bent steel guardrail stub on left parapet
    add_jersey_barriers_span(bm_local, -4.0, 2.8, mat_conc=2, mat_iron=3, scuppers=False, handrails=False)
    add_curved_tube(bm_local, [(-3.75, -3.4, 0.95), (-3.85, -3.3, 1.32), (-3.95, -2.5, 1.25), (-4.05, -1.6, 0.85)], 0.025, segs=8, mat_idx=3)

    # 4 Shattered Underside I-Beam Girders + Broken Diaphragm
    for gx in (-2.50, -0.84, 0.84, 2.50):
        gy0 = -5.1 + rng.uniform(0.0, 0.7)
        gy1 = 5.1 - rng.uniform(0.0, 0.7)
        g_prof = [(p[0] + gx, p[1]) for p in IBEAM_GIRDER_XZ]
        add_extruded_profile_y(bm_local, g_prof, gy0, gy1, mat_idx=2, smooth=False)
    add_box(bm_local, (0.0, -0.8, -0.96), (6.2, 0.34, 1.02), mat_idx=2, bevel_width=0.02)

    # 16 Protruding bent steel rebar rods from both fractured ends
    for end_sign in (-1, 1):
        for k in range(8):
            rx = -2.8 + k * (5.6 / 7.0)
            y_base = end_sign * rng.uniform(4.7, 5.3)
            rz = -0.22 if k % 2 == 0 else -1.42
            ext = rng.uniform(0.95, 1.85)
            pts = [
                (rx, y_base, rz),
                (rx + rng.uniform(-0.12, 0.12), y_base + end_sign * ext * 0.45, rz + rng.uniform(-0.18, 0.12)),
                (rx + rng.uniform(-0.26, 0.26), y_base + end_sign * ext, rz + rng.uniform(-0.55, 0.05)),
            ]
            add_curved_tube(bm_local, pts, 0.020, segs=8, mat_idx=4, smooth=True)

    # Tilt into dramatic collapsed resting pose & ground lowest point at Z = -0.15m
    rot_mat = Euler((math.radians(-14.5), math.radians(5.5), math.radians(3.0)), 'XYZ').to_matrix().to_4x4()
    bmesh.ops.transform(bm_local, matrix=rot_mat, verts=bm_local.verts)
    min_z = min(v.co.z for v in bm_local.verts)
    bmesh.ops.transform(bm_local, matrix=Matrix.Translation((0.0, 0.0, -0.15 - min_z)), verts=bm_local.verts)

    finalize_and_export("SM_HighwayBridge_FallenSlab", bm_local, mats, uv_scale=0.35)


# ---------------------------------------------------------------------------
# 4. SM_HighwayBridge_Pier.glb (7.4m wide X, 12.0m tall Z=-12..0 cap top)
# ---------------------------------------------------------------------------

def build_highway_bridge_pier():
    clear_scene()
    pal = palette_materials()
    mats = [pal["concretebunker"], pal["forgediron"], pal["stonemasonry"], pal["mossystone"]]
    # 0 concrete, 1 iron, 2 stone, 3 mossystone
    bm = bmesh.new()

    # Flared Hammerhead Cap Beam (X = -3.70 .. +3.70, Y = -0.92 .. +0.92, Z = -2.25 .. 0.0)
    # Build tapered hammerhead profile across X using lofted rings along X
    cap_x_slices = [
        (-3.70, 0.88, -1.15, 0.0),
        (-3.00, 0.92, -1.55, 0.0),
        (-2.20, 0.94, -2.25, 0.0),
        (2.20,  0.94, -2.25, 0.0),
        (3.00,  0.92, -1.55, 0.0),
        (3.70,  0.88, -1.15, 0.0),
    ]
    cap_rings = []
    for cx, hy, z_bot, z_top in cap_x_slices:
        c = 0.06  # chamfer
        cap_rings.append([
            (cx, -hy + c, z_bot),
            (cx,  hy - c, z_bot),
            (cx,  hy, z_bot + c),
            (cx,  hy, z_top - c),
            (cx,  hy - c, z_top),
            (cx, -hy + c, z_top),
            (cx, -hy, z_top - c),
            (cx, -hy, z_bot + c),
        ])
    add_lofted_rings(bm, cap_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=False)

    # 4 Raised Bearing Pedestals + Steel Elastomeric Bearing Pads on top of cap (Z = 0.0..0.06)
    for gx in (-2.55, -0.85, 0.85, 2.55):
        add_box(bm, (gx, 0.0, 0.01), (0.68, 0.72, 0.08), mat_idx=0, bevel_width=0.015)
        add_box(bm, (gx, 0.0, 0.055), (0.52, 0.54, 0.03), mat_idx=1, bevel_width=0.006)

    # Twin Tapered Chamfered-Octagonal Concrete Columns at X = +-1.85m (Z = -10.4 .. -2.15)
    for cx in (-1.85, 1.85):
        col_rings = []
        for tz, hx, hy in [(-10.40, 0.68, 0.74), (-6.00, 0.61, 0.67), (-2.15, 0.54, 0.60)]:
            ch = 0.16
            col_rings.append([
                (cx - hx + ch, -hy, tz),
                (cx + hx - ch, -hy, tz),
                (cx + hx, -hy + ch, tz),
                (cx + hx,  hy - ch, tz),
                (cx + hx - ch,  hy, tz),
                (cx - hx + ch,  hy, tz),
                (cx - hx,  hy - ch, tz),
                (cx - hx, -hy + ch, tz),
            ])
        add_lofted_rings(bm, col_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=False)

        # Column base pedestal collar
        add_box(bm, (cx, 0.0, -10.25), (1.62, 1.72, 0.45), mat_idx=0, bevel_width=0.04)

    # Seismic Cross-Strut Tie Beam linking twin columns at Z = -5.8m
    add_box(bm, (0.0, 0.0, -5.85), (3.10, 0.88, 0.95), mat_idx=0, bevel_width=0.04)

    # Heavy Stepped Concrete Footing Plinth (Z = -12.0 .. -10.25)
    add_box(bm, (0.0, 0.0, -11.35), (6.50, 2.75, 1.30), mat_idx=0, bevel_width=0.05)
    add_box(bm, (0.0, 0.0, -10.55), (5.80, 2.25, 0.60), mat_idx=0, bevel_width=0.04)

    # Chamfered Stone Rip-Rap Base Collar around Pier Footing (Z = -10.6 .. -9.1m)
    rng = random.Random(77)
    n_rocks = 26
    for i in range(n_rocks):
        ang = (i / float(n_rocks)) * 2.0 * math.pi + rng.uniform(-0.08, 0.08)
        rx = math.cos(ang) * rng.uniform(3.05, 3.65)
        ry = math.sin(ang) * rng.uniform(1.30, 1.75)
        rz = -9.95 + rng.uniform(-0.32, 0.28)
        rad = (rng.uniform(0.42, 0.72), rng.uniform(0.38, 0.65), rng.uniform(0.30, 0.52))
        mat_r = 3 if (i % 3 == 0) else 2
        add_rock_chunk(bm, (rx, ry, rz), rad, seed=900 + i, mat_idx=mat_r, rot_euler=(rng.uniform(-0.3, 0.3), rng.uniform(-0.3, 0.3), ang))

    # Inner concrete scour collar apron
    add_box(bm, (0.0, 0.0, -9.85), (5.55, 2.15, 0.48), mat_idx=2, bevel_width=0.08)

    finalize_and_export("SM_HighwayBridge_Pier", bm, mats, uv_scale=0.32)


# ---------------------------------------------------------------------------
# 5. SM_HighwayBridge_Catwalk.glb (30.2m Y, 2.4m X, Z=0 plank walk surface)
# ---------------------------------------------------------------------------

def build_highway_bridge_catwalk():
    clear_scene()
    pal = palette_materials()
    mats = [pal["weatheredtimber"], pal["ropelashing"], pal["forgediron"]]
    # 0 weatheredtimber, 1 ropelashing, 2 forgediron
    bm = bmesh.new()
    rng = random.Random(505)

    half_len = 15.10  # total 30.2m along Y

    # 3 Long Spliced Cedar Log Stringers underneath (Z ~ -0.18m, subtle mid-span sag ~0.08m)
    def stringer_z(y):
        t = y / half_len
        return -0.18 - 0.07 * (1.0 - t * t)

    for sx, sr in [(-0.82, 0.135), (0.0, 0.105), (0.82, 0.135)]:
        # Build in 3 spliced overlapping log sections for authentic wilderness engineering
        splits = [(-half_len, -4.6), (-5.2, 5.2), (4.6, half_len)]
        for s_idx, (ya, yb) in enumerate(splits):
            n_pts = 9
            pts = []
            for k in range(n_pts):
                yk = ya + (yb - ya) * (k / float(n_pts - 1))
                x_off = (0.035 if s_idx == 1 else -0.02) if abs(sx) > 0.1 else 0.0
                pts.append((sx + x_off, yk, stringer_z(yk) + rng.uniform(-0.008, 0.008)))
            add_curved_tube(bm, pts, sr, segs=10, mat_idx=0, smooth=True)
        # Rope lashing bindings at the scarf splices
        for splice_y in (-4.9, 4.9):
            add_rope_lashing(bm, (sx, splice_y, stringer_z(splice_y)), (0, 1, 0), sr + 0.025, turns=5, rope_r=0.015, mat_idx=1)

    # Steel anchor straps & cleats where stringers seat onto broken highway bridge ends
    for end_y in (-half_len + 0.25, half_len - 0.25):
        add_box(bm, (0.0, end_y, -0.055), (2.25, 0.36, 0.045), mat_idx=2, bevel_width=0.006)
        for sx in (-0.82, 0.82):
            add_box(bm, (sx, end_y, -0.14), (0.28, 0.42, 0.16), mat_idx=2, bevel_width=0.01)

    # Transverse sleeper cross-ties every ~2.96m (matching handrail post stations)
    n_posts = 11
    post_ys = [-14.80 + i * (29.60 / (n_posts - 1)) for i in range(n_posts)]
    for py in post_ys:
        sz = stringer_z(py)
        add_cylinder_between(bm, (-1.22, py, sz - 0.06), (1.22, py, sz - 0.06), 0.085, 0.082, segs=8, mat_idx=0)
        for sx in (-0.82, 0.82):
            add_rope_lashing(bm, (sx, py, sz - 0.03), (0.4, 0.4, 0.8), 0.15, turns=3, rope_r=0.014, mat_idx=1)

    # ~56 Slightly Varied Weathered Cross-Planks (top surface right around Z=0.0!)
    n_planks = 56
    for i in range(n_planks):
        py = -14.85 + i * (29.70 / (n_planks - 1))
        pw = rng.uniform(2.26, 2.38)
        pd = rng.uniform(0.39, 0.46)
        pt = rng.uniform(0.052, 0.065)
        yaw_jit = rng.uniform(-0.032, 0.032)
        roll_jit = rng.uniform(-0.018, 0.018)
        # Subtle catwalk sag follows stringers slightly
        t = py / half_len
        pz = -0.05 * (1.0 - t * t) - pt * 0.5
        add_box(
            bm,
            (rng.uniform(-0.03, 0.03), py, pz),
            (pw, pd, pt),
            mat_idx=0,
            rot_euler=(roll_jit, rng.uniform(-0.01, 0.01), yaw_jit),
            bevel_width=0.007,
        )

    # Handrail Posts every ~3.0m, Diagonal Braces & Catenary Rope Handrails
    for idx, py in enumerate(post_ys):
        t = py / half_len
        base_z = stringer_z(py) - 0.08
        top_z = 1.06 - 0.05 * (1.0 - t * t)
        for side in (-1, 1):
            px = side * 1.12
            # Sturdy vertical timber post
            add_cylinder_between(bm, (px, py, base_z), (px + side * 0.03, py, top_z), 0.068, 0.056, segs=8, mat_idx=0)
            # Diagonal knee brace down to outer stringer / cross-tie
            add_beam_between(bm, (side * 0.82, py, base_z + 0.04), (px, py, 0.48), 0.075, 0.075, mat_idx=0, bevel_width=0.008)
            add_rope_lashing(bm, (px, py, 0.48), (0, 1, 0), 0.07, turns=3, rope_r=0.013, mat_idx=1)
            add_rope_lashing(bm, (px, py, top_z - 0.08), (0, 0, 1), 0.062, turns=3, rope_r=0.014, mat_idx=1)

            # Diagonal timber sway brace every other bay
            if idx < len(post_ys) - 1 and (idx % 2 == 0):
                ny = post_ys[idx + 1]
                nt = ny / half_len
                n_top = 1.06 - 0.05 * (1.0 - nt * nt)
                add_beam_between(bm, (px, py, 0.02), (px, ny, n_top - 0.14), 0.055, 0.055, mat_idx=0, bevel_width=0.006)

    # Catenary Braided Rope Handrails (upper Z~0.98, mid Z~0.50) along all bays
    for side in (-1, 1):
        px = side * 1.13
        for rz_off, sag, r_rope in [(0.98, 0.045, 0.022), (0.50, 0.035, 0.017)]:
            for idx in range(len(post_ys) - 1):
                y_a, y_b = post_ys[idx], post_ys[idx + 1]
                bay_pts = []
                for k in range(7):
                    f = k / 6.0
                    yk = y_a + (y_b - y_a) * f
                    t = yk / half_len
                    z_cat = rz_off - 0.05 * (1.0 - t * t) - sag * 4.0 * f * (1.0 - f)
                    bay_pts.append((px, yk, z_cat))
                add_curved_tube(bm, bay_pts, r_rope, segs=8, mat_idx=1, smooth=True)

    finalize_and_export("SM_HighwayBridge_Catwalk", bm, mats, uv_scale=0.45)


# ---------------------------------------------------------------------------
# 6. SM_CryoVault14_Bunker.glb (9.0m wide Y x 7.5m deep X x 4.4m tall, base Z=-0.5)
# ---------------------------------------------------------------------------

def build_cryovault_bunker():
    clear_scene()
    pal = palette_materials()
    mats = [pal["concretebunker"], pal["mossystone"], pal["rustedsteel"], pal["forgediron"]]
    # 0 concretebunker, 1 mossystone, 2 rustedsteel, 3 forgediron
    bm = bmesh.new()

    # Heavy Stepped Concrete Apron Slab (9.0m wide Y, front apron +X, Z = -0.50..+0.18)
    add_box(bm, (0.25, 0.0, -0.16), (6.6, 8.95, 0.68), mat_idx=0, bevel_width=0.05)
    # Recessed concrete vestibule floor
    add_box(bm, (-0.35, 0.0, 0.21), (3.4, 4.4, 0.14), mat_idx=0, bevel_width=0.02)
    # Threshold steel drainage grate across entry
    add_box(bm, (1.55, 0.0, 0.18), (0.38, 3.10, 0.06), mat_idx=3, bevel_width=0.008)
    for gy in range(-7, 8):
        add_box(bm, (1.55, gy * 0.19, 0.215), (0.34, 0.04, 0.02), mat_idx=2)

    # Rear hillside bunker massing shell (embedded into slope -X = -4.2 .. -0.3)
    add_box(bm, (-2.25, 0.0, 1.75), (3.95, 6.90, 4.50), mat_idx=0, bevel_width=0.09)
    # Thick chamfered left & right portal cheek walls (X = -0.6 .. +1.8)
    for sy in (-1, 1):
        add_box(bm, (0.55, sy * 2.48, 1.72), (2.60, 1.48, 4.10), mat_idx=0, bevel_width=0.07)
        # Vertical brutalist concrete buttress ribs on cheek faces
        add_box(bm, (1.55, sy * 2.95, 1.72), (0.45, 0.55, 3.85), mat_idx=0, bevel_width=0.04)

    # Splayed Angled Retaining Wing-Walls (flaring outward to Y = +-4.5m, X = +3.3m)
    for sy in (-1, 1):
        wing_pts_xz = [
            (-1.4, -0.50), (1.4, -0.50), (1.4, 1.35), (0.0, 2.85), (-1.4, 3.35)
        ]
        # Construct battered wing wall via lofted vertical slices along wing direction
        p_in = Vector((1.15, sy * 2.95, 0.0))
        p_out = Vector((3.25, sy * 4.45, 0.0))
        w_dir = (p_out - p_in).normalized()
        w_perp = Vector((-w_dir.y, w_dir.x, 0.0))
        wing_rings = []
        for f, h_top, half_t in [(0.0, 3.35, 0.42), (0.55, 2.45, 0.36), (1.0, 1.25, 0.30)]:
            base = p_in.lerp(p_out, f)
            ring = [
                base - w_perp * (half_t + 0.14) + Vector((0, 0, -0.50)),
                base + w_perp * (half_t + 0.14) + Vector((0, 0, -0.50)),
                base + w_perp * half_t + Vector((0, 0, h_top)),
                base - w_perp * half_t + Vector((0, 0, h_top)),
            ]
            wing_rings.append(ring)
        add_lofted_rings(bm, wing_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=False)

    # Thick Chamfered Reinforced Overhang Slab (Blast Hood, Z = 3.15 .. 4.15m)
    hood_rings = []
    for hx, zb, zt, hy in [(-1.2, 3.05, 4.10, 3.45), (1.85, 3.18, 4.12, 3.42), (2.75, 3.42, 3.96, 3.36)]:
        c = 0.08
        hood_rings.append([
            (hx, -hy + c, zb), (hx, hy - c, zb),
            (hx, hy, zb + c), (hx, hy, zt - c),
            (hx, hy - c, zt), (hx, -hy + c, zt),
            (hx, -hy, zt - c), (hx, -hy, zb + c),
        ])
    add_lofted_rings(bm, hood_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=False)

    # 3 Heavy Steel I-Beam Lintels supporting the concrete overhang soffit
    for ly in (-1.35, 0.0, 1.35):
        add_i_beam(bm, (-0.20, ly, 3.04), (2.45, ly, 3.24), height=0.26, width=0.16, mat_idx=3)
    # Cross steel header beam across lintel tips
    add_i_beam(bm, (2.35, -1.75, 3.18), (2.35, 1.75, 3.18), height=0.22, width=0.14, mat_idx=3)

    # Mossy Earth Berm Overburden sculpting over rear roof (Z = 3.7 .. 4.42m)
    add_box(bm, (-2.35, 0.0, 4.10), (3.85, 6.75, 0.62), mat_idx=1, rot_euler=(0.0, -0.09, 0.0), bevel_width=0.18)
    for k in range(6):
        add_rock_chunk(bm, (-2.8 + (k % 2) * 1.1, -2.5 + k * 1.0, 4.15), (0.65, 0.72, 0.28), seed=40 + k, mat_idx=1)

    # Deep Recessed Heavy Blast Doorframe with Riveted Steel Framing (at X = -0.35)
    # Heavy perimeter steel frame jambs & header
    add_box(bm, (-0.28, -1.66, 1.66), (0.34, 0.26, 2.86), mat_idx=3, bevel_width=0.02)
    add_box(bm, (-0.28,  1.66, 1.66), (0.34, 0.26, 2.86), mat_idx=3, bevel_width=0.02)
    add_box(bm, (-0.28,  0.0,  2.98), (0.36, 3.58, 0.28), mat_idx=3, bevel_width=0.02)
    # 24 Riveted bolt heads along steel frame jambs & header
    for rz in [0.45, 0.85, 1.25, 1.65, 2.05, 2.45, 2.80]:
        for sy in (-1.66, 1.66):
            add_cylinder_between(bm, (-0.12, sy, rz), (-0.08, sy, rz), 0.032, 0.028, segs=6, mat_idx=3, smooth=False)
    for ry in [-1.2, -0.72, -0.24, 0.24, 0.72, 1.2]:
        add_cylinder_between(bm, (-0.12, ry, 2.98), (-0.08, ry, 2.98), 0.032, 0.028, segs=6, mat_idx=3, smooth=False)

    # Twin Corrugated Steel Blast Door Leaves + Armor Crossbars + Vault Wheel
    for sy in (-1, 1):
        dy = sy * 0.76
        add_box(bm, (-0.38, dy, 1.56), (0.14, 1.48, 2.66), mat_idx=2, bevel_width=0.02)
        # Vertical corrugated steel ribs
        for rib in range(-3, 4):
            add_box(bm, (-0.29, dy + rib * 0.19, 1.56), (0.045, 0.09, 2.44), mat_idx=2, bevel_width=0.008)
        # Horizontal structural armor straps
        for hz in (0.72, 1.56, 2.40):
            add_box(bm, (-0.26, dy, hz), (0.06, 1.42, 0.13), mat_idx=3, bevel_width=0.01)

    # Vault Rotary Locking Wheel & Central Dogging Latch on right door leaf
    wc = (-0.14, 0.42, 1.56)
    add_cylinder_between(bm, (-0.26, 0.42, 1.56), wc, 0.065, 0.065, segs=12, mat_idx=3)
    ring_pts = [(wc[0], wc[1] + math.cos(a) * 0.26, wc[2] + math.sin(a) * 0.26) for a in [i * 2.0 * math.pi / 16.0 for i in range(17)]]
    add_curved_tube(bm, ring_pts, 0.022, segs=8, mat_idx=3, cap_start=False, cap_end=False)
    for sp in range(6):
        ang = sp * math.pi / 3.0
        add_cylinder_between(bm, wc, (wc[0], wc[1] + math.cos(ang) * 0.26, wc[2] + math.sin(ang) * 0.26), 0.016, segs=8, mat_idx=3)

    # Keypad / Intercom Security Box + Armored Conduit Pipes on +Y cheek wall
    add_box(bm, (1.82, 1.98, 1.45), (0.16, 0.34, 0.48), mat_idx=3, bevel_width=0.015)
    add_box(bm, (1.90, 1.98, 1.52), (0.03, 0.18, 0.22), mat_idx=2, bevel_width=0.005)
    # Conduit pipe snaking from keypad up into overhang
    add_curved_tube(bm, [(1.82, 1.98, 1.69), (1.82, 1.98, 2.95), (1.45, 1.98, 3.16), (0.85, 1.98, 3.16)], 0.028, segs=8, mat_idx=2)
    # Left cheek junction box + conduit
    add_box(bm, (1.82, -2.05, 1.38), (0.22, 0.42, 0.58), mat_idx=2, bevel_width=0.02)
    add_curved_tube(bm, [(1.82, -2.05, 1.67), (1.82, -2.05, 3.08)], 0.032, segs=8, mat_idx=3)

    # Rusted Steel Roof Utility Pipes & Flanges across bunker roof
    for py, pr in [(-2.35, 0.09), (-2.10, 0.065)]:
        add_curved_tube(bm, [(-3.8, py, 4.46), (-1.2, py, 4.35), (0.8, py, 4.18), (0.8, py, 3.85)], pr, segs=10, mat_idx=2)
        for fx in (-2.5, -0.5):
            add_cylinder_between(bm, (fx - 0.04, py, 4.40), (fx + 0.04, py, 4.39), pr + 0.035, pr + 0.035, segs=10, mat_idx=3)

    # Rooftop Louvered HVAC Exhaust Vents (twin units with individual angled louvers!)
    for vy in (-0.85, 1.15):
        # Mounting curb & main box
        add_box(bm, (-1.85, vy, 4.42), (1.15, 0.95, 0.26), mat_idx=3, bevel_width=0.02)
        add_box(bm, (-1.85, vy, 4.82), (0.98, 0.82, 0.62), mat_idx=2, bevel_width=0.02)
        # Sloped rain hood cap
        add_box(bm, (-1.80, vy, 5.16), (1.12, 0.94, 0.10), mat_idx=3, rot_euler=(0.0, 0.08, 0.0), bevel_width=0.015)
        # 5 angled louvered slats on +X face
        for sl in range(5):
            sz = 4.62 + sl * 0.10
            add_box(bm, (-1.34, vy, sz), (0.09, 0.68, 0.025), mat_idx=3, rot_euler=(0.0, 0.55, 0.0))

    # Entry Steel Bollards flanking apron
    for by in (-2.6, 2.6):
        add_cylinder_between(bm, (3.15, by, -0.10), (3.15, by, 0.98), 0.11, 0.10, segs=10, mat_idx=3)
        add_ellipsoid(bm, (3.15, by, 0.98), (0.10, 0.10, 0.05), mat_idx=2)

    finalize_and_export("SM_CryoVault14_Bunker", bm, mats, uv_scale=0.35)


# ---------------------------------------------------------------------------
# 7. SM_LeanTo_Shelter.glb (Gnarled cedar poles, rope lashings, bark shingles)
# ---------------------------------------------------------------------------

def build_leanto_shelter():
    clear_scene()
    pal = palette_materials()
    mats = [
        pal["weatheredtimber"],
        pal["ropelashing"],
        pal["barkthatch"],
        pal["canvashide"],
        pal["stonemasonry"],
    ]
    # 0 timber, 1 ropelashing, 2 barkthatch, 3 canvashide, 4 stonemasonry
    bm = bmesh.new()
    rng = random.Random(707)

    # Front Upright Forked Cedar Posts (at X=+0.95, Y=+-1.48) with natural organic bend
    for sy in (-1, 1):
        py = sy * 1.48
        add_curved_tube(
            bm,
            [(0.96, py, -0.15), (0.94, py - sy * 0.02, 0.95), (0.95, py, 1.92), (0.97, py + sy * 0.03, 2.08)],
            [0.085, 0.075, 0.068, 0.055], segs=10, mat_idx=0
        )
        # Forked Y-branch cradling the ridgepole
        add_curved_tube(
            bm,
            [(0.94, py, 1.62), (1.06, py + sy * 0.04, 1.88), (1.10, py + sy * 0.06, 2.04)],
            [0.052, 0.042, 0.032], segs=8, mat_idx=0
        )
        # Diagonal front wind-brace pole
        add_cylinder_between(bm, (0.96, py, 1.32), (0.96, py - sy * 0.45, 1.92), 0.038, 0.034, segs=8, mat_idx=0)
        add_rope_lashing(bm, (0.96, py, 1.92), (0.4, 0.4, 0.8), 0.085, turns=4, rope_r=0.014, mat_idx=1)
        add_rope_lashing(bm, (0.96, py - sy * 0.45, 1.92), (0, 1, 0), 0.075, turns=3, rope_r=0.012, mat_idx=1)

    # Gnarled Horizontal Cedar Ridgepole (Y = -1.86 .. +1.86, Z ~ 1.94m)
    ridge_pts = [
        (0.95, -1.86, 1.92),
        (0.97, -0.95, 1.95),
        (0.94, 0.0, 1.96),
        (0.96, 0.95, 1.94),
        (0.95, 1.86, 1.91),
    ]
    add_curved_tube(bm, ridge_pts, [0.072, 0.078, 0.076, 0.074, 0.066], segs=10, mat_idx=0)

    # Rear Sill Log + Mossy Anchor Stones
    add_curved_tube(bm, [(-1.38, -1.72, 0.06), (-1.36, 0.0, 0.07), (-1.38, 1.72, 0.06)], 0.095, segs=10, mat_idx=0)
    for ry in (-1.35, -0.45, 0.45, 1.35):
        add_rock_chunk(bm, (-1.48, ry, 0.14), (0.24, 0.22, 0.15), seed=600 + int(ry * 10), mat_idx=4)

    # 11 Gnarled Pitched Cedar Rafters + 4 Horizontal Roof Battens + Lashings
    for i in range(11):
        py = -1.56 + i * 0.312
        arch = rng.uniform(-0.025, 0.03)
        p_bot = Vector((-1.44, py, 0.05))
        p_top = Vector((1.04, py + rng.uniform(-0.02, 0.02), 1.98))
        p_mid = p_bot.lerp(p_top, 0.5) + Vector((0, 0, arch))
        add_curved_tube(bm, [p_bot, p_mid, p_top], [0.044, 0.040, 0.035], segs=8, mat_idx=0)
        if i % 2 == 0:
            add_rope_lashing(bm, (0.96, py, 1.94), (0.6, 0.3, 0.6), 0.072, turns=3, rope_r=0.011, mat_idx=1)

    for f in (0.18, 0.44, 0.70, 0.92):
        lx = -1.38 + (0.95 + 1.38) * f
        lz = 0.08 + (1.94 - 0.08) * f
        add_cylinder_between(bm, (lx, -1.66, lz), (lx, 1.66, lz), 0.030, 0.028, segs=8, mat_idx=0)

    # Thick Layered Overlapping Cedar Bark Shingles (5 overlapping courses up roof slope)
    roof_slope_ang = math.atan2(1.94 - 0.06, 0.98 - (-1.42))  # ~38 deg
    for course in range(5):
        f0 = course * 0.19
        f1 = f0 + 0.26
        n_shingles = 7
        for s in range(n_shingles):
            stagger = 0.12 if (course % 2 == 1) else 0.0
            yc = -1.38 + s * 0.45 + stagger * 0.25 + rng.uniform(-0.03, 0.03)
            yc = max(-1.42, min(1.42, yc))
            fm = 0.5 * (f0 + f1)
            sx = -1.42 + (1.02 + 1.42) * fm
            sz = 0.10 + (1.99 - 0.10) * fm + course * 0.012
            sw_x = 0.68
            sw_y = rng.uniform(0.42, 0.50)
            add_box(
                bm,
                (sx, yc, sz),
                (sw_x, sw_y, 0.048),
                mat_idx=2,
                rot_euler=(rng.uniform(-0.04, 0.04), -roof_slope_ang + rng.uniform(-0.04, 0.04), rng.uniform(-0.04, 0.04)),
                bevel_width=0.010,
            )

    # Interior Weatherproofing Canvas/Hide Under-Tarp draped over rafters
    add_box(
        bm,
        (-0.18, 0.0, 0.98),
        (2.35, 2.55, 0.032),
        mat_idx=3,
        rot_euler=(0.0, -roof_slope_ang, 0.0),
        bevel_width=0.012,
    )

    # Raised Log Sleeping Platform (Z = 0.08 .. 0.24m)
    for sx in (-0.92, -0.22, 0.48):
        add_cylinder_between(bm, (sx, -1.18, 0.06), (sx, 1.18, 0.06), 0.065, 0.062, segs=8, mat_idx=0)
    # 10 peeled sapling deck poles running along Y
    for p in range(10):
        px = -0.96 + p * 0.165
        add_cylinder_between(bm, (px, -1.14, 0.16), (px, 1.14, 0.16), 0.052, 0.048, segs=8, mat_idx=0)
    for py in (-1.08, 1.08):
        add_rope_lashing(bm, (-0.92, py, 0.12), (1, 0, 0), 0.075, turns=3, rope_r=0.012, mat_idx=1)
        add_rope_lashing(bm, (0.48, py, 0.12), (1, 0, 0), 0.075, turns=3, rope_r=0.012, mat_idx=1)

    # Unrolled Canvas/Leather Bedroll + Tied Bolster Roll on Platform
    add_box(bm, (-0.22, -0.05, 0.235), (1.32, 1.85, 0.06), mat_idx=3, bevel_width=0.025)
    # Rolled leather blanket bolster at head end (-Y = -0.78)
    add_cylinder_between(bm, (-0.68, -0.78, 0.31), (0.28, -0.78, 0.31), 0.105, 0.10, segs=12, mat_idx=3)
    for bx in (-0.48, 0.08):
        add_rope_lashing(bm, (bx, -0.78, 0.31), (1, 0, 0), 0.105, turns=2, rope_r=0.011, mat_idx=1)

    # Stacked Split Firewood Cord tucked dry under shelter right side (Y = +1.18 .. +1.52)
    for row in range(3):
        count = 4 - row
        for col in range(count):
            fx = -0.75 + col * 0.21 + row * 0.10
            fz = 0.07 + row * 0.13
            mat_f = 2 if (row + col) % 2 == 0 else 0
            add_cylinder_between(bm, (fx, 1.16, fz), (fx, 1.56, fz), 0.072, 0.068, segs=6, mat_idx=mat_f, smooth=False)

    finalize_and_export("SM_LeanTo_Shelter", bm, mats, uv_scale=0.65)


# ---------------------------------------------------------------------------
# Anatomical Organic Lofting Helpers for Deer & Wolf
# ---------------------------------------------------------------------------

def make_oval_ring(center, rx, ry, rz, n=16, pitch=0.0, flatten_bottom=0.0):
    """Create a 3D cross-section ring in the YZ plane (spine along X) rotated by pitch around Y."""
    c = Vector(center)
    cp, sp = math.cos(pitch), math.sin(pitch)
    ring = []
    for i in range(n):
        ang = 2.0 * math.pi * i / float(n)
        ly = math.cos(ang) * ry
        lz = math.sin(ang) * rz
        if flatten_bottom > 0.0 and lz < 0.0:
            lz *= (1.0 - flatten_bottom)
        # Apply pitch in XZ
        px = -lz * sp
        pz = lz * cp
        ring.append(Vector((c.x + px, c.y + ly, c.z + pz)))
    return ring


def make_horizontal_ring(center, rx, ry, n=14, tilt_y=0.0):
    """Create a 3D cross-section ring in the XY plane (limb/neck along Z)."""
    c = Vector(center)
    ct, st = math.cos(tilt_y), math.sin(tilt_y)
    ring = []
    for i in range(n):
        ang = 2.0 * math.pi * i / float(n)
        lx = math.cos(ang) * rx
        ly = math.sin(ang) * ry
        ring.append(Vector((c.x + lx * ct, c.y + ly, c.z - lx * st)))
    return ring


# ---------------------------------------------------------------------------
# 8-10. SM_Deer_Body, SM_Deer_Head, SM_Deer_Leg
# ---------------------------------------------------------------------------

def build_deer_body():
    clear_scene()
    pal = palette_materials()
    mats = [pal["deercoat"], pal["antlerbone"]]
    # 0 deercoat, 1 antlerbone
    bm = bmesh.new()

    # Contoured anatomical torso lofted from rump (-0.56) through haunches, waist, deep chest (+0.34) to neck base (+0.48)
    torso_stations = [
        ((-0.56, 0.0, 0.84), 0.10, 0.12, 0.14),
        ((-0.44, 0.0, 0.85), 0.19, 0.21, 0.10),
        ((-0.30, 0.0, 0.85), 0.21, 0.24, 0.05),
        ((-0.10, 0.0, 0.83), 0.19, 0.21, 0.02),
        (( 0.12, 0.0, 0.83), 0.22, 0.25, -0.04),
        (( 0.34, 0.0, 0.85), 0.21, 0.26, -0.10),
        (( 0.47, 0.0, 0.88), 0.15, 0.18, -0.18),
    ]
    rings = [make_oval_ring(pos, 0.0, ry, rz, n=16, pitch=pitch) for pos, ry, rz, pitch in torso_stations]
    add_lofted_rings(bm, rings, mat_idx=0, cap_start=True, cap_end=True, smooth=True)

    # Shoulder & hip muscular blend bosses covering joint attachment offsets:
    # Front hips: (0.36, +-0.14, 0.74), Rear hips: (-0.36, +-0.15, 0.76)
    for sy in (-1, 1):
        add_ellipsoid(bm, (0.34, sy * 0.13, 0.77), (0.14, 0.095, 0.14), rot_euler=(0, -0.18, 0), segs_u=14, segs_v=10, mat_idx=0)
        add_ellipsoid(bm, (-0.35, sy * 0.14, 0.79), (0.16, 0.105, 0.15), rot_euler=(0, 0.15, 0), segs_u=14, segs_v=10, mat_idx=0)

    # Pale cream underbelly & brisket highlight
    belly_rings = [
        make_oval_ring((-0.32, 0.0, 0.67), 0.0, 0.11, 0.06, n=12),
        make_oval_ring(( 0.00, 0.0, 0.64), 0.0, 0.14, 0.07, n=12),
        make_oval_ring(( 0.32, 0.0, 0.66), 0.0, 0.13, 0.08, n=12),
        make_oval_ring(( 0.46, 0.0, 0.74), 0.0, 0.09, 0.07, n=12),
    ]
    add_lofted_rings(bm, belly_rings, mat_idx=1, cap_start=True, cap_end=True, smooth=True)

    # Sculpted White-Tailed Deer Rump & Tail at (-0.58, 0, 0.88)
    add_curved_tube(bm, [(-0.52, 0.0, 0.88), (-0.61, 0.0, 0.94), (-0.64, 0.0, 0.86)], [0.065, 0.055, 0.025], segs=10, mat_idx=1)
    add_curved_tube(bm, [(-0.54, 0.0, 0.91), (-0.61, 0.0, 0.96), (-0.63, 0.0, 0.89)], [0.050, 0.042, 0.018], segs=8, mat_idx=0)

    finalize_and_export("SM_Deer_Body", bm, mats, uv_scale=1.5, edge_split_deg=None, subsurf_levels=1)


def build_deer_head():
    # Origin (0,0,0) = neck pivot matching HeadOffset = (0.44, 0, 0.90)
    clear_scene()
    pal = palette_materials()
    mats = [pal["deercoat"], pal["antlerbone"], pal["darkhoof"]]
    bm = bmesh.new()

    # Gracefully arched S-curved neck rising from (0,0,0) to skull base (0.21, 0, 0.40)
    neck_rings = [
        make_horizontal_ring((0.00, 0.0, -0.04), 0.16, 0.135, n=14, tilt_y=0.35),
        make_horizontal_ring((0.08, 0.0,  0.12), 0.135, 0.115, n=14, tilt_y=0.42),
        make_horizontal_ring((0.16, 0.0,  0.27), 0.115, 0.098, n=14, tilt_y=0.38),
        make_horizontal_ring((0.21, 0.0,  0.40), 0.105, 0.092, n=14, tilt_y=0.25),
    ]
    add_lofted_rings(bm, neck_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=True)

    # Pale throat/neck front patch
    add_curved_tube(bm, [(0.06, 0.0, 0.02), (0.14, 0.0, 0.18), (0.21, 0.0, 0.34)], [0.075, 0.062, 0.045], segs=10, mat_idx=1)

    # Sculpted Skull -> Forehead -> Tapered Muzzle (0.19, 0, 0.43 -> 0.51, 0, 0.34)
    head_rings = [
        make_oval_ring((0.17, 0.0, 0.43), 0.0, 0.082, 0.088, n=14, pitch=0.15),
        make_oval_ring((0.25, 0.0, 0.43), 0.0, 0.102, 0.105, n=14, pitch=0.22),
        make_oval_ring((0.33, 0.0, 0.41), 0.0, 0.085, 0.088, n=14, pitch=0.28),
        make_oval_ring((0.41, 0.0, 0.38), 0.0, 0.056, 0.060, n=14, pitch=0.25),
        make_oval_ring((0.49, 0.0, 0.35), 0.0, 0.038, 0.040, n=14, pitch=0.20),
    ]
    add_lofted_rings(bm, head_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=True)

    # Pale chin & lower jaw highlight + Dark wet nose pad + Glossy dark eye beads
    add_ellipsoid(bm, (0.44, 0.0, 0.33), (0.055, 0.032, 0.024), rot_euler=(0, 0.2, 0), segs_u=10, segs_v=8, mat_idx=1)
    add_ellipsoid(bm, (0.515, 0.0, 0.345), (0.026, 0.028, 0.024), segs_u=10, segs_v=8, mat_idx=2)
    for sy in (-1, 1):
        add_ellipsoid(bm, (0.31, sy * 0.085, 0.445), (0.022, 0.018, 0.020), segs_u=10, segs_v=8, mat_idx=2)

    # Sculpted Cupped Deer Ears (outer coat + pale inner ear)
    for sy in (-1, 1):
        add_ellipsoid(bm, (0.18, sy * 0.125, 0.53), (0.044, 0.025, 0.115), rot_euler=(sy * -0.45, -0.35, sy * 0.15), segs_u=12, segs_v=8, mat_idx=0)
        add_ellipsoid(bm, (0.19, sy * 0.122, 0.525), (0.028, 0.014, 0.085), rot_euler=(sy * -0.45, -0.35, sy * 0.15), segs_u=10, segs_v=6, mat_idx=1)

    # Multi-Tine Curved 8-Point Stag Antlers (pedicle burrs, curved main beams, brow + G2 + G3 tines)
    for sy in (-1, 1):
        # Pedicle burr
        add_cylinder_between(bm, (0.21, sy * 0.055, 0.50), (0.20, sy * 0.075, 0.53), 0.028, 0.024, segs=10, mat_idx=1)
        # Main sweeping beam
        beam_pts = [
            (0.20, sy * 0.075, 0.53),
            (0.14, sy * 0.16,  0.65),
            (0.16, sy * 0.25,  0.78),
            (0.24, sy * 0.27,  0.88),
            (0.32, sy * 0.22,  0.94),
        ]
        add_curved_tube(bm, beam_pts, [0.021, 0.018, 0.015, 0.012, 0.005], segs=8, mat_idx=1)
        # Brow tine (G1)
        add_curved_tube(bm, [(0.17, sy * 0.11, 0.59), (0.26, sy * 0.12, 0.66), (0.31, sy * 0.10, 0.72)], [0.014, 0.010, 0.004], segs=8, mat_idx=1)
        # Middle tine (G2)
        add_curved_tube(bm, [(0.15, sy * 0.19, 0.69), (0.23, sy * 0.20, 0.80), (0.27, sy * 0.18, 0.88)], [0.013, 0.009, 0.004], segs=8, mat_idx=1)
        # Upper tine (G3)
        add_curved_tube(bm, [(0.19, sy * 0.26, 0.82), (0.25, sy * 0.28, 0.91), (0.27, sy * 0.26, 0.96)], [0.011, 0.008, 0.004], segs=8, mat_idx=1)

    finalize_and_export("SM_Deer_Head", bm, mats, uv_scale=1.5, edge_split_deg=None, subsurf_levels=1)


def build_deer_leg():
    # Origin (0,0,0) = shoulder/hip pivot, extends down to Z = -0.74m hoof sole
    clear_scene()
    pal = palette_materials()
    mats = [pal["deercoat"], pal["darkhoof"]]
    bm = bmesh.new()

    # Anatomical continuous lofted leg: muscular upper limb -> knee/hock -> slender cannon -> fetlock -> pastern
    leg_pts = [
        (0.00, 0.0,  0.04),
        (0.01, 0.0, -0.14),
        (0.03, 0.0, -0.34),  # knee bulge
        (0.02, 0.0, -0.39),
        (0.01, 0.0, -0.58),  # slender cannon
        (0.015, 0.0, -0.65), # fetlock
        (0.030, 0.0, -0.70), # pastern
    ]
    leg_r = [
        (0.088, 0.072),
        (0.068, 0.056),
        (0.046, 0.040),
        (0.038, 0.034),
        (0.029, 0.026),
        (0.032, 0.028),
        (0.028, 0.026),
    ]
    add_curved_tube(bm, leg_pts, leg_r, segs=12, mat_idx=0)

    # Cloven cleft deer hoof (twin symmetrical toe halves grounded cleanly at Z = -0.74m)
    for sy in (-0.016, 0.016):
        add_curved_tube(
            bm,
            [(0.022, sy, -0.695), (0.036, sy * 0.9, -0.722), (0.048, sy * 0.7, -0.740)],
            [0.017, 0.015, 0.009], segs=8, mat_idx=1
        )
    # Sole pad block grounding cleanly at -0.74m
    add_cylinder_between(bm, (0.032, 0.0, -0.740), (0.030, 0.0, -0.702), 0.032, 0.028, segs=10, mat_idx=1)

    finalize_and_export("SM_Deer_Leg", bm, mats, uv_scale=1.5, edge_split_deg=None, subsurf_levels=1)


# ---------------------------------------------------------------------------
# 11-13. SM_Wolf_Body, SM_Wolf_Head, SM_Wolf_Leg
# ---------------------------------------------------------------------------

def build_wolf_body():
    clear_scene()
    pal = palette_materials()
    mats = [pal["wolffur"], pal["antlerbone"], pal["darkhoof"]]
    bm = bmesh.new()

    # Muscular predator torso: deep ruffed shoulders (+0.26), tucked waist (-0.06), haunches (-0.30)
    torso_stations = [
        ((-0.44, 0.0, 0.55), 0.09, 0.11, 0.14),
        ((-0.31, 0.0, 0.56), 0.16, 0.19, 0.06),
        ((-0.14, 0.0, 0.54), 0.14, 0.16, 0.02),
        (( 0.06, 0.0, 0.54), 0.18, 0.21, -0.05),
        (( 0.24, 0.0, 0.57), 0.20, 0.23, -0.10),
        (( 0.36, 0.0, 0.61), 0.17, 0.19, -0.20),
    ]
    rings = [make_oval_ring(pos, 0.0, ry, rz, n=16, pitch=pitch) for pos, ry, rz, pitch in torso_stations]
    add_lofted_rings(bm, rings, mat_idx=0, cap_start=True, cap_end=True, smooth=True)

    # Shoulder & hip muscular attachment bosses (matching LegOffsets (+0.26,+-0.13,0.48) / (-0.30,+-0.13,0.48))
    for sy in (-1, 1):
        add_ellipsoid(bm, (0.25, sy * 0.125, 0.52), (0.13, 0.095, 0.13), rot_euler=(0, -0.15, 0), segs_u=12, segs_v=8, mat_idx=0)
        add_ellipsoid(bm, (-0.29, sy * 0.125, 0.52), (0.14, 0.095, 0.13), rot_euler=(0, 0.15, 0), segs_u=12, segs_v=8, mat_idx=0)

    # Grizzled pale wolf chest ruff & underbelly
    chest_rings = [
        make_oval_ring((-0.10, 0.0, 0.42), 0.0, 0.09, 0.05, n=12),
        make_oval_ring(( 0.16, 0.0, 0.41), 0.0, 0.13, 0.07, n=12),
        make_oval_ring(( 0.34, 0.0, 0.49), 0.0, 0.12, 0.10, n=12),
    ]
    add_lofted_rings(bm, chest_rings, mat_idx=1, cap_start=True, cap_end=True, smooth=True)

    # Curved Bushy Drooping Wolf Tail (-0.42, 0, 0.55 -> -0.82, 0, 0.24)
    tail_pts = [
        (-0.40, 0.0, 0.55),
        (-0.54, 0.0, 0.48),
        (-0.68, 0.0, 0.36),
        (-0.77, 0.0, 0.28),
    ]
    add_curved_tube(bm, tail_pts, [0.055, 0.072, 0.068, 0.048], segs=10, mat_idx=0)
    # Dark tail tip
    add_curved_tube(bm, [(-0.75, 0.0, 0.29), (-0.83, 0.0, 0.24)], [0.048, 0.016], segs=10, mat_idx=2)

    finalize_and_export("SM_Wolf_Body", bm, mats, uv_scale=1.6, edge_split_deg=None, subsurf_levels=1)


def build_wolf_head():
    # Origin (0,0,0) = neck pivot matching HeadOffset = (0.34, 0, 0.62)
    clear_scene()
    pal = palette_materials()
    mats = [pal["wolffur"], pal["antlerbone"], pal["darkhoof"]]
    bm = bmesh.new()

    # Thick ruffed muscular wolf neck from (0,0,0) to (0.18, 0, 0.14)
    neck_rings = [
        make_horizontal_ring((0.00, 0.0, -0.03), 0.155, 0.140, n=14, tilt_y=0.45),
        make_horizontal_ring((0.09, 0.0,  0.06), 0.145, 0.130, n=14, tilt_y=0.55),
        make_horizontal_ring((0.18, 0.0,  0.14), 0.125, 0.115, n=14, tilt_y=0.40),
    ]
    add_lofted_rings(bm, neck_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=True)

    # Broad predatory skull -> cheek jowls -> strong tapered muzzle (0.16..0.46)
    head_rings = [
        make_oval_ring((0.15, 0.0, 0.15), 0.0, 0.105, 0.100, n=14, pitch=0.10),
        make_oval_ring((0.23, 0.0, 0.16), 0.0, 0.125, 0.108, n=14, pitch=0.15),
        make_oval_ring((0.30, 0.0, 0.14), 0.0, 0.082, 0.078, n=14, pitch=0.18),
        make_oval_ring((0.39, 0.0, 0.12), 0.0, 0.056, 0.054, n=14, pitch=0.12),
        make_oval_ring((0.46, 0.0, 0.10), 0.0, 0.038, 0.038, n=14, pitch=0.08),
    ]
    add_lofted_rings(bm, head_rings, mat_idx=0, cap_start=True, cap_end=True, smooth=True)

    # Pale lower jaw / muzzle undersides + Cheek ruff highlights
    add_ellipsoid(bm, (0.37, 0.0, 0.09), (0.095, 0.048, 0.032), rot_euler=(0, 0.12, 0), segs_u=12, segs_v=8, mat_idx=1)
    for sy in (-1, 1):
        add_ellipsoid(bm, (0.20, sy * 0.095, 0.12), (0.065, 0.045, 0.055), segs_u=10, segs_v=8, mat_idx=1)
        # Amber/dark wolf eyes
        add_ellipsoid(bm, (0.285, sy * 0.062, 0.185), (0.018, 0.016, 0.016), segs_u=8, segs_v=6, mat_idx=2)

    # Dark wet nose leather
    add_ellipsoid(bm, (0.472, 0.0, 0.108), (0.024, 0.025, 0.022), segs_u=10, segs_v=8, mat_idx=2)

    # Sharp Upright Triangular Wolf Ears (outer fur + inner light tuft)
    for sy in (-1, 1):
        add_curved_tube(
            bm,
            [(0.17, sy * 0.075, 0.22), (0.18, sy * 0.092, 0.29), (0.19, sy * 0.105, 0.35)],
            [(0.036, 0.026), (0.026, 0.018), (0.008, 0.006)], segs=8, mat_idx=0
        )
        add_ellipsoid(bm, (0.19, sy * 0.088, 0.275), (0.012, 0.015, 0.042), rot_euler=(sy * -0.15, 0.0, 0.0), segs_u=8, segs_v=6, mat_idx=1)

    finalize_and_export("SM_Wolf_Head", bm, mats, uv_scale=1.6, edge_split_deg=None, subsurf_levels=1)


def build_wolf_leg():
    # Origin (0,0,0) = shoulder/hip pivot, extends down to Z = -0.48m paw pads
    clear_scene()
    pal = palette_materials()
    mats = [pal["wolffur"], pal["darkhoof"]]
    bm = bmesh.new()

    leg_pts = [
        (0.00, 0.0,  0.03),
        (0.01, 0.0, -0.11),
        (0.02, 0.0, -0.23),  # elbow / hock
        (0.015, 0.0, -0.27),
        (0.035, 0.0, -0.41),
        (0.055, 0.0, -0.45),
    ]
    leg_r = [
        (0.080, 0.068),
        (0.062, 0.052),
        (0.046, 0.040),
        (0.040, 0.036),
        (0.034, 0.032),
        (0.036, 0.034),
    ]
    add_curved_tube(bm, leg_pts, leg_r, segs=12, mat_idx=0)

    # Sculpted 4-Toed Wolf Paw grounded cleanly at Z = -0.48m
    add_ellipsoid(bm, (0.065, 0.0, -0.456), (0.056, 0.044, 0.024), segs_u=12, segs_v=8, mat_idx=0)
    for toe_y, toe_x in [(-0.026, 0.095), (-0.009, 0.112), (0.009, 0.112), (0.026, 0.095)]:
        add_ellipsoid(bm, (toe_x, toe_y, -0.464), (0.022, 0.012, 0.016), segs_u=8, segs_v=6, mat_idx=0)
        # Claw tip
        add_cylinder_between(bm, (toe_x + 0.012, toe_y, -0.468), (toe_x + 0.028, toe_y, -0.476), 0.006, 0.001, segs=6, mat_idx=1)
    # Dark paw pads touching Z = -0.48m
    add_cylinder_between(bm, (0.062, 0.0, -0.480), (0.062, 0.0, -0.460), 0.040, 0.038, segs=10, mat_idx=1)

    finalize_and_export("SM_Wolf_Leg", bm, mats, uv_scale=1.6, edge_split_deg=None, subsurf_levels=1)


# ---------------------------------------------------------------------------
# Entry Point
# ---------------------------------------------------------------------------

def main():
    builders = [
        build_highway_bridge_segment,
        build_highway_bridge_broken_end,
        build_highway_bridge_fallen_slab,
        build_highway_bridge_pier,
        build_highway_bridge_catwalk,
        build_cryovault_bunker,
        build_leanto_shelter,
        build_deer_body,
        build_deer_head,
        build_deer_leg,
        build_wolf_body,
        build_wolf_head,
        build_wolf_leg,
    ]
    for fn in builders:
        fn()
    print(f"[DONE] Exported {len(builders)} hero overhaul GLBs to {OUT_DIR}")


if __name__ == "__main__":
    main()

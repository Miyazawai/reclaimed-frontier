r"""
Procedural 3D Blender Asset Generator for Reclaimed Frontier (重生荒野).
Run headlessly via:
  blender.exe --background --python d:\program\荒野\scripts\build_blender_assets.py
Outputs 15 clean, beveled, world-UV-mapped GLB assets into:
  D:\ReclaimedFrontier\.scratch\RawAssets\CustomBlender\
All assets are Z-up in meters with base grounded at Z=0 (foundations extend slightly below Z=0 for slope seating).
"""

import math
import os
import sys
import bpy
import bmesh
from mathutils import Matrix, Vector, Euler

OUT_DIR = r"D:\ReclaimedFrontier\.scratch\RawAssets\CustomBlender"
os.makedirs(OUT_DIR, exist_ok=True)


# ---------------------------------------------------------------------------
# Scene & Material Helpers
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
                bsdf.inputs["Emission Strength"].default_value = 3.5
    return mat


def mat_slot_index(obj, mat):
    if mat.name not in obj.data.materials:
        obj.data.materials.append(mat)
    for i, m in enumerate(obj.data.materials):
        if m == mat:
            return i
    return 0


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


def add_box(bm, center, size, mat_idx=0, rot_euler=None, bevel_width=0.0):
    b_temp = bmesh.new()
    bmesh.ops.create_cube(b_temp, size=1.0)
    scale_mat = Matrix.Diagonal((size[0], size[1], size[2], 1.0))
    bmesh.ops.transform(b_temp, matrix=scale_mat, verts=b_temp.verts)
    if bevel_width > 0.0:
        bmesh.ops.bevel(
            b_temp,
            geom=list(b_temp.edges),
            offset=bevel_width,
            segments=2,
            affect='EDGES',
            clamp_overlap=True,
        )
    if rot_euler is not None:
        rmat = Euler(rot_euler, 'XYZ').to_matrix().to_4x4()
        bmesh.ops.transform(b_temp, matrix=rmat, verts=b_temp.verts)
    tmat = Matrix.Translation(Vector(center))
    bmesh.ops.transform(b_temp, matrix=tmat, verts=b_temp.verts)
    for f in b_temp.faces:
        f.material_index = mat_idx

    # Merge into target bm
    vert_map = {}
    for v in b_temp.verts:
        vert_map[v] = bm.verts.new(v.co)
    for f in b_temp.faces:
        try:
            nf = bm.faces.new([vert_map[v] for v in f.verts])
            nf.material_index = mat_idx
            nf.smooth = f.smooth
        except ValueError:
            pass
    b_temp.free()


def add_beam_between(bm, p0, p1, width_x, width_y, mat_idx=0, bevel_width=0.012):
    v0 = Vector(p0)
    v1 = Vector(p1)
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
    vert_map = {v: bm.verts.new(v.co) for v in b_temp.verts}
    for f in b_temp.faces:
        try:
            nf = bm.faces.new([vert_map[v] for v in f.verts])
            nf.material_index = mat_idx
        except ValueError:
            pass
    b_temp.free()


def add_cylinder_between(bm, p0, p1, r0, r1=None, segs=12, mat_idx=0, smooth=True, cap_ends=True):
    if r1 is None:
        r1 = r0
    v0 = Vector(p0)
    v1 = Vector(p1)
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
    vert_map = {v: bm.verts.new(v.co) for v in b_temp.verts}
    for f in b_temp.faces:
        try:
            nf = bm.faces.new([vert_map[v] for v in f.verts])
            nf.material_index = mat_idx
            nf.smooth = smooth
        except ValueError:
            pass
    b_temp.free()


def add_ellipsoid(bm, center, radii, rot_euler=(0, 0, 0), segs_u=16, segs_v=10, mat_idx=0, smooth=True):
    b_temp = bmesh.new()
    bmesh.ops.create_uvsphere(b_temp, u_segments=segs_u, v_segments=segs_v, radius=1.0)
    bmesh.ops.transform(b_temp, matrix=Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0)), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Euler(rot_euler, 'XYZ').to_matrix().to_4x4(), verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Matrix.Translation(Vector(center)), verts=b_temp.verts)
    vert_map = {v: bm.verts.new(v.co) for v in b_temp.verts}
    for f in b_temp.faces:
        try:
            nf = bm.faces.new([vert_map[v] for v in f.verts])
            nf.material_index = mat_idx
            nf.smooth = smooth
        except ValueError:
            pass
    b_temp.free()


def add_wedge_roof_slab(bm, p_tl, p_tr, p_bl, p_br, thickness, mat_idx=0):
    """Add a quad prism roof plane oriented by 4 corner points (tl, tr, bl, br)."""
    center = (Vector(p_tl) + Vector(p_tr) + Vector(p_bl) + Vector(p_br)) * 0.25
    vx = (Vector(p_tr) - Vector(p_tl))
    vy = (Vector(p_tl) - Vector(p_bl))
    lx = vx.length
    ly = vy.length
    ux = vx.normalized()
    uy = vy.normalized()
    uz = ux.cross(uy).normalized()
    rot_mat = Matrix((ux, uy, uz)).transposed().to_4x4()

    b_temp = bmesh.new()
    bmesh.ops.create_cube(b_temp, size=1.0)
    bmesh.ops.transform(b_temp, matrix=Matrix.Diagonal((lx, ly, thickness, 1.0)), verts=b_temp.verts)
    bmesh.ops.bevel(b_temp, geom=list(b_temp.edges), offset=0.015, segments=1, affect='EDGES', clamp_overlap=True)
    bmesh.ops.transform(b_temp, matrix=rot_mat, verts=b_temp.verts)
    bmesh.ops.transform(b_temp, matrix=Matrix.Translation(center), verts=b_temp.verts)
    vert_map = {v: bm.verts.new(v.co) for v in b_temp.verts}
    for f in b_temp.faces:
        try:
            nf = bm.faces.new([vert_map[v] for v in f.verts])
            nf.material_index = mat_idx
        except ValueError:
            pass
    b_temp.free()


def finalize_and_export(name, bm, materials, uv_scale=0.55, edge_split_deg=42.0):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    assign_triplanar_uvs(bm, uv_scale=uv_scale)

    mesh = bpy.data.meshes.new(name + "_Mesh")
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    for m in materials:
        obj.data.materials.append(m)

    if edge_split_deg is not None:
        mod = obj.modifiers.new(name="EdgeSplit", type='EDGE_SPLIT')
        mod.use_edge_angle = True
        mod.split_angle = math.radians(edge_split_deg)
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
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
    print(f"[EXPORTED] {out_path} (verts={len(obj.data.vertices)}, polys={len(obj.data.polygons)})")
    return out_path


# ---------------------------------------------------------------------------
# 1. SM_Watchtower_Complete (deck at Z=10.0m, vertical wooden ladder + cabin)
# ---------------------------------------------------------------------------

def build_watchtower():
    clear_scene()
    m_timber = get_mat("WeatheredTimber", (0.28, 0.19, 0.12, 1.0), 0.84)
    m_bark = get_mat("BarkThatch", (0.20, 0.14, 0.09, 1.0), 0.90)
    m_stone = get_mat("StoneMasonry", (0.32, 0.31, 0.29, 1.0), 0.88)
    m_iron = get_mat("ForgedIron", (0.12, 0.12, 0.13, 1.0), 0.45, metallic=0.85)
    m_shingle = get_mat("RoofShingles", (0.16, 0.13, 0.11, 1.0), 0.82)
    mats = [m_timber, m_bark, m_stone, m_iron, m_shingle]

    bm = bmesh.new()
    # Indices: 0 timber, 1 bark/plank, 2 stone, 3 iron, 4 shingle
    base_half = 1.95
    top_half = 1.62
    deck_z = 10.0

    # 4 heavy concrete/stone pier footings (Z = -0.45..0.55)
    corners = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    for cx, cy in corners:
        add_box(bm, (cx * base_half, cy * base_half, 0.05), (0.62, 0.62, 1.0), mat_idx=2, bevel_width=0.03)
        add_box(bm, (cx * base_half, cy * base_half, 0.58), (0.44, 0.44, 0.14), mat_idx=3, bevel_width=0.015)

    # 4 canted primary corner timber posts
    for cx, cy in corners:
        p0 = (cx * base_half, cy * base_half, 0.35)
        p1 = (cx * top_half, cy * top_half, deck_z + 0.05)
        add_beam_between(bm, p0, p1, 0.24, 0.24, mat_idx=0, bevel_width=0.018)

    # 3 tiers of horizontal girts + X-bracing (leave +X middle gap open enough for ladder clearance)
    tier_zs = [0.65, 3.65, 6.75, 9.82]
    for tz in tier_zs:
        t_alpha = (tz - 0.35) / (deck_z - 0.35)
        h = base_half + (top_half - base_half) * t_alpha
        for i in range(4):
            c0 = corners[i]
            c1 = corners[(i + 1) % 4]
            add_beam_between(bm, (c0[0] * h, c0[1] * h, tz), (c1[0] * h, c1[1] * h, tz), 0.18, 0.20, mat_idx=0)
            # Corner iron gusset bolt plates
            add_box(bm, (c0[0] * h, c0[1] * h, tz), (0.28, 0.28, 0.24), mat_idx=3, bevel_width=0.01)

    for tier_idx in range(3):
        z0 = tier_zs[tier_idx]
        z1 = tier_zs[tier_idx + 1]
        h0 = base_half + (top_half - base_half) * ((z0 - 0.35) / (deck_z - 0.35))
        h1 = base_half + (top_half - base_half) * ((z1 - 0.35) / (deck_z - 0.35))
        for side in range(4):
            c0 = corners[side]
            c1 = corners[(side + 1) % 4]
            # X-bracing
            add_beam_between(bm, (c0[0] * h0, c0[1] * h0, z0), (c1[0] * h1, c1[1] * h1, z1), 0.11, 0.11, mat_idx=0, bevel_width=0.008)
            add_beam_between(bm, (c1[0] * h0, c1[1] * h0, z0), (c0[0] * h1, c0[1] * h1, z1), 0.11, 0.11, mat_idx=0, bevel_width=0.008)

    # Interior cross-tie beams at mid tiers for rock-solid structural realism
    for tz in [3.65, 6.75]:
        h = base_half + (top_half - base_half) * ((tz - 0.35) / (deck_z - 0.35))
        add_beam_between(bm, (-h, 0, tz), (h, 0, tz), 0.15, 0.16, mat_idx=0)
        add_beam_between(bm, (0, -h, tz), (0, h, tz), 0.15, 0.16, mat_idx=0)

    # Main Observation Deck Platform (Z = 9.85..10.0m, 4.5m x 4.5m overhang catwalk)
    deck_half = 2.25
    # Sub-joists under deck
    for jx in [-1.8, -0.9, 0.0, 0.9, 1.8]:
        add_box(bm, (jx, 0.0, deck_z - 0.14), (0.14, 4.45, 0.18), mat_idx=0, bevel_width=0.01)
    # 18 heavy deck planks running along X (leaving clean edge gap only outside +X rail for ladder)
    plank_w = 0.235
    for idx in range(18):
        py = -2.12 + idx * 0.249
        add_box(bm, (0.0, py, deck_z - 0.025), (4.50, plank_w, 0.055), mat_idx=1, bevel_width=0.008)
    # Angled knee brackets supporting overhanging catwalk
    for cx, cy in corners:
        add_beam_between(bm, (cx * 1.62, cy * 1.62, 9.10), (cx * 2.18, cy * 2.18, 9.88), 0.12, 0.12, mat_idx=0)

    # AUTHENTIC VERTICAL FIREWATCH WOODEN LADDER on +X face (facing outward toward player approach)
    # Rises cleanly from ground footing at X=2.45, Z=-0.3m up to grab rails at Z=11.15m
    lad_x_bot = 2.48
    lad_x_top = 2.30
    lad_half_y = 0.30
    for sy in (-lad_half_y, lad_half_y):
        add_beam_between(bm, (lad_x_bot, sy, -0.30), (lad_x_top, sy, deck_z + 1.15), 0.08, 0.09, mat_idx=0, bevel_width=0.01)
    # 33 rungs evenly spaced from Z=0.20m to Z=10.80m
    num_rungs = 33
    for r in range(num_rungs):
        alpha = r / float(num_rungs - 1)
        rz = 0.20 + alpha * (deck_z + 0.72 - 0.20)
        rx = lad_x_bot + (lad_x_top - lad_x_bot) * ((rz + 0.30) / (deck_z + 1.45))
        add_cylinder_between(bm, (rx, -lad_half_y + 0.02, rz), (rx, lad_half_y - 0.02, rz), 0.026, segs=10, mat_idx=0)
        # Iron rung pin caps on outside
        for sy in (-lad_half_y - 0.04, lad_half_y + 0.04):
            add_box(bm, (rx, sy, rz), (0.04, 0.03, 0.04), mat_idx=3)
    # Iron stand-off tie brackets bolting ladder rails to tower frame at tiers + deck
    for tz in [3.65, 6.75, 9.85]:
        alpha_l = (tz + 0.30) / (deck_z + 1.45)
        rx = lad_x_bot + (lad_x_top - lad_x_bot) * alpha_l
        h_frame = base_half + (top_half - base_half) * ((tz - 0.35) / (deck_z - 0.35))
        for sy in (-lad_half_y, lad_half_y):
            add_beam_between(bm, (h_frame, sy, tz), (rx, sy, tz), 0.05, 0.05, mat_idx=3)

    # Catwalk Perimeter Safety Railings (with 0.76m ladder entry gap at +X, Y in [-0.38..+0.38])
    rail_z_top = deck_z + 1.08
    rail_z_mid = deck_z + 0.56
    # Railing corner and intermediate posts
    rail_posts = [
        (-2.18, -2.18), (0.0, -2.18), (2.18, -2.18),
        (-2.18, 2.18), (0.0, 2.18), (2.18, 2.18),
        (-2.18, 0.0),
        (2.18, -0.40), (2.18, 0.40),  # Ladder entry gate posts!
    ]
    for px, py in rail_posts:
        add_box(bm, (px, py, deck_z + 0.55), (0.10, 0.10, 1.10), mat_idx=0, bevel_width=0.01)

    # Railing horizontal bars
    rail_segments = [
        ((-2.18, -2.18), (2.18, -2.18)),
        ((-2.18, 2.18), (2.18, 2.18)),
        ((-2.18, -2.18), (-2.18, 2.18)),
        ((2.18, -2.18), (2.18, -0.40)),
        ((2.18, 0.40), (2.18, 2.18)),
    ]
    for (x0, y0), (x1, y1) in rail_segments:
        add_beam_between(bm, (x0, y0, rail_z_top), (x1, y1, rail_z_top), 0.10, 0.08, mat_idx=0)
        add_beam_between(bm, (x0, y0, rail_z_mid), (x1, y1, rail_z_mid), 0.07, 0.06, mat_idx=0)
        # Balusters every ~0.45m
        seg_len = math.hypot(x1 - x0, y1 - y0)
        steps = max(2, int(seg_len / 0.42))
        for s in range(1, steps):
            f = s / float(steps)
            bx = x0 + (x1 - x0) * f
            by = y0 + (y1 - y0) * f
            add_box(bm, (bx, by, deck_z + 0.52), (0.045, 0.045, 1.02), mat_idx=0)

    # Lookout Cabin House (centered on deck, 2.9m x 2.9m, Z=10.0..12.35m)
    cab = 1.45
    # Corner cabin posts
    for cx, cy in corners:
        add_box(bm, (cx * cab, cy * cab, deck_z + 1.18), (0.14, 0.14, 2.36), mat_idx=0, bevel_width=0.01)
    # Half-height plank wainscot walls (3 full sides + East door side with 0.9m doorway)
    add_box(bm, (0.0, -cab, deck_z + 0.48), (2.90, 0.10, 0.96), mat_idx=1, bevel_width=0.01)
    add_box(bm, (0.0, cab, deck_z + 0.48), (2.90, 0.10, 0.96), mat_idx=1, bevel_width=0.01)
    add_box(bm, (-cab, 0.0, deck_z + 0.48), (0.10, 2.90, 0.96), mat_idx=1, bevel_width=0.01)
    # +X side wainscot left & right of doorway (gap Y in [-0.46, +0.46])
    add_box(bm, (cab, -0.98, deck_z + 0.48), (0.10, 0.96, 0.96), mat_idx=1, bevel_width=0.01)
    add_box(bm, (cab, 0.98, deck_z + 0.48), (0.10, 0.96, 0.96), mat_idx=1, bevel_width=0.01)
    # Doorway frame + header lintel
    add_box(bm, (cab, -0.48, deck_z + 1.05), (0.14, 0.08, 2.10), mat_idx=0)
    add_box(bm, (cab, 0.48, deck_z + 1.05), (0.14, 0.08, 2.10), mat_idx=0)
    # Top wall plates & window frames (open panoramic outlook windows with slender mullions)
    for wside in [((0, -cab), (2.95, 0.12)), ((0, cab), (2.95, 0.12)), ((-cab, 0), (0.12, 2.95)), ((cab, 0), (0.12, 2.95))]:
        add_box(bm, (wside[0][0], wside[0][1], deck_z + 2.24), (wside[1][0], wside[1][1], 0.24), mat_idx=0, bevel_width=0.01)
    # Window sills & vertical mullions
    for sx in (-0.52, 0.52):
        add_box(bm, (sx, -cab, deck_z + 1.56), (0.06, 0.07, 1.15), mat_idx=0)
        add_box(bm, (sx, cab, deck_z + 1.56), (0.06, 0.07, 1.15), mat_idx=0)
        add_box(bm, (-cab, sx, deck_z + 1.56), (0.07, 0.06, 1.15), mat_idx=0)
    # Interior map table & chair
    add_box(bm, (-0.45, 0.0, deck_z + 0.78), (0.85, 1.10, 0.06), mat_idx=1, bevel_width=0.008)
    for lx in (-0.80, -0.10):
        for ly in (-0.45, 0.45):
            add_box(bm, (lx, ly, deck_z + 0.39), (0.06, 0.06, 0.76), mat_idx=0)

    # Pyramidal Hip Roof (eaves 4.6m x 4.6m at Z=12.22m rising to peak Z=13.75m)
    eave_h = 2.32
    eave_z = deck_z + 2.24
    peak = (0.0, 0.0, deck_z + 3.78)
    roof_corners = [(-eave_h, -eave_h, eave_z), (eave_h, -eave_h, eave_z), (eave_h, eave_h, eave_z), (-eave_h, eave_h, eave_z)]
    for i in range(4):
        rc0 = roof_corners[i]
        rc1 = roof_corners[(i + 1) % 4]
        # Hip rafter beams
        add_beam_between(bm, rc0, peak, 0.12, 0.14, mat_idx=0)
        # Stepped overlapping shingle bands (3 concentric tiers up slope for crisp silhouette)
        for band in range(3):
            f0 = band / 3.0
            f1 = (band + 1.05) / 3.0
            b0 = Vector(rc0).lerp(Vector(peak), f0)
            b1 = Vector(rc1).lerp(Vector(peak), f0)
            t0 = Vector(rc0).lerp(Vector(peak), min(1.0, f1))
            t1 = Vector(rc1).lerp(Vector(peak), min(1.0, f1))
            add_wedge_roof_slab(bm, t0, t1, b0, b1, thickness=0.07, mat_idx=4)

    # Roof cap cupola finial & iron lightning rod
    add_box(bm, (0.0, 0.0, deck_z + 3.82), (0.34, 0.34, 0.18), mat_idx=4, bevel_width=0.02)
    add_cylinder_between(bm, (0.0, 0.0, deck_z + 3.90), (0.0, 0.0, deck_z + 4.95), 0.022, 0.008, segs=8, mat_idx=3)

    finalize_and_export("SM_Watchtower_Complete", bm, mats, uv_scale=0.55)


# ---------------------------------------------------------------------------
# 2. SM_CryoVault14_Bunker (Brutalist concrete hillside bunker portal)
# ---------------------------------------------------------------------------

def build_cryovault_bunker():
    clear_scene()
    m_conc = get_mat("ConcreteBunker", (0.42, 0.43, 0.41, 1.0), 0.88)
    m_moss = get_mat("MossyStone", (0.24, 0.29, 0.21, 1.0), 0.92)
    m_steel = get_mat("RustedSteel", (0.28, 0.21, 0.17, 1.0), 0.65, metallic=0.65)
    m_iron = get_mat("ForgedIron", (0.11, 0.11, 0.12, 1.0), 0.42, metallic=0.88)
    mats = [m_conc, m_moss, m_steel, m_iron]

    bm = bmesh.new()
    # Ground apron slab extending out front (+X direction is bunker entrance facing valley/camp)
    add_box(bm, (0.4, 0.0, 0.04), (8.2, 8.6, 0.45), mat_idx=0, bevel_width=0.04)
    # Recessed concrete vestibule floor
    add_box(bm, (-1.2, 0.0, 0.28), (5.0, 5.2, 0.20), mat_idx=0, bevel_width=0.02)

    # Thick slanted monolithic bunker portal walls + side retaining wing walls
    # Back massing shell embedded into slope (-X)
    add_box(bm, (-2.6, 0.0, 2.05), (4.6, 6.2, 4.10), mat_idx=0, bevel_width=0.08)
    # Left & Right forward portal cheeks
    add_box(bm, (0.2, -2.35, 2.0), (3.8, 1.4, 4.0), mat_idx=0, bevel_width=0.06)
    add_box(bm, (0.2, 2.35, 2.0), (3.8, 1.4, 4.0), mat_idx=0, bevel_width=0.06)
    # Heavy chamfered concrete lintel overhang (blast hood)
    add_box(bm, (0.55, 0.0, 3.62), (4.4, 6.4, 1.05), mat_idx=0, rot_euler=(0.0, 0.08, 0.0), bevel_width=0.08)

    # Angled Retaining Wing Walls flaring outward to hug hillside
    for sy in (-1, 1):
        add_box(bm, (2.3, sy * 3.55, 1.25), (3.8, 0.65, 2.7), mat_idx=0, rot_euler=(0.0, -0.18, sy * 0.42), bevel_width=0.05)

    # Mossy earth berm slab & weathering cap over roof
    add_box(bm, (-2.2, 0.0, 4.18), (5.2, 6.5, 0.55), mat_idx=1, rot_euler=(0.0, -0.10, 0.0), bevel_width=0.14)

    # Recessed Armored Steel Airlock Door Assembly (at X = -0.25)
    # Heavy steel frame
    add_box(bm, (-0.15, 0.0, 1.72), (0.35, 3.15, 2.95), mat_idx=3, bevel_width=0.03)
    # Twin recessed armored door leaves
    add_box(bm, (-0.28, -0.70, 1.66), (0.22, 1.32, 2.68), mat_idx=2, bevel_width=0.025)
    add_box(bm, (-0.28, 0.70, 1.66), (0.22, 1.32, 2.68), mat_idx=2, bevel_width=0.025)
    # Structural reinforcement ribs on doors
    for rz in (0.85, 1.66, 2.45):
        add_box(bm, (-0.15, -0.70, rz), (0.08, 1.15, 0.14), mat_idx=3, bevel_width=0.01)
        add_box(bm, (-0.15, 0.70, rz), (0.08, 1.15, 0.14), mat_idx=3, bevel_width=0.01)
    # Vault rotary locking wheel on right door
    wheel_center = (-0.06, 0.42, 1.55)
    for sp in range(6):
        ang = sp * math.pi / 3.0
        dy = math.cos(ang) * 0.24
        dz = math.sin(ang) * 0.24
        add_cylinder_between(bm, wheel_center, (-0.06, 0.42 + dy, 1.55 + dz), 0.018, segs=8, mat_idx=3)
    add_cylinder_between(bm, (-0.15, 0.42, 1.55), (-0.04, 0.42, 1.55), 0.06, segs=12, mat_idx=3)

    # Roof Ventilation Exhaust Cowls & Stovepipe (distinct industrial cryo-shelter silhouette)
    for vy in (-1.4, 1.4):
        add_cylinder_between(bm, (-2.1, vy, 4.10), (-2.1, vy, 5.10), 0.24, 0.24, segs=12, mat_idx=2)
        add_box(bm, (-1.85, vy, 5.15), (0.72, 0.56, 0.34), mat_idx=2, bevel_width=0.02)

    # Side Exterior Warning Conduit Box & Entry Bollards
    add_box(bm, (2.15, -2.55, 1.35), (0.36, 0.52, 0.72), mat_idx=2, bevel_width=0.02)
    for by in (-2.5, 2.5):
        add_cylinder_between(bm, (3.75, by, -0.1), (3.75, by, 1.05), 0.11, 0.10, segs=10, mat_idx=3)

    finalize_and_export("SM_CryoVault14_Bunker", bm, mats, uv_scale=0.38)


# ---------------------------------------------------------------------------
# 3. SM_LeanTo_Shelter (Grounded wilderness A-frame timber & bark lean-to)
# ---------------------------------------------------------------------------

def build_leanto_shelter():
    clear_scene()
    m_timber = get_mat("WeatheredTimber", (0.28, 0.19, 0.12, 1.0), 0.85)
    m_bark = get_mat("BarkThatch", (0.22, 0.16, 0.10, 1.0), 0.92)
    m_canvas = get_mat("CanvasHide", (0.45, 0.39, 0.30, 1.0), 0.88)
    m_stone = get_mat("StoneMasonry", (0.33, 0.32, 0.30, 1.0), 0.88)
    mats = [m_timber, m_bark, m_canvas, m_stone]

    bm = bmesh.new()
    # Front upright Y-posts & horizontal ridgepole at Z=1.88m, rear slope grounded at X=-1.35m
    for sy in (-1.45, 1.45):
        add_cylinder_between(bm, (0.95, sy, -0.12), (0.95, sy, 2.02), 0.08, 0.07, segs=10, mat_idx=0)
    # Main horizontal ridgepole overhanging front posts
    add_cylinder_between(bm, (0.95, -1.78, 1.92), (0.95, 1.78, 1.92), 0.075, 0.072, segs=10, mat_idx=0)
    # Rear ground sill log anchored with stones
    add_cylinder_between(bm, (-1.35, -1.68, 0.05), (-1.35, 1.68, 0.05), 0.09, 0.085, segs=10, mat_idx=0)
    for ry in (-1.3, -0.45, 0.45, 1.3):
        add_ellipsoid(bm, (-1.45, ry, 0.14), (0.24, 0.22, 0.16), mat_idx=3, smooth=True)

    # 11 Pitched rafters sloping from front ridgepole to rear sill
    for i in range(11):
        py = -1.55 + i * 0.31
        add_cylinder_between(bm, (-1.42, py, 0.04), (1.02, py, 1.95), 0.042, 0.036, segs=8, mat_idx=0)
    # Horizontal roof lath battens
    for f in (0.25, 0.55, 0.82):
        lx = -1.35 + (0.95 - (-1.35)) * f
        lz = 0.08 + (1.92 - 0.08) * f
        add_cylinder_between(bm, (lx, -1.62, lz), (lx, 1.62, lz), 0.03, segs=8, mat_idx=0)

    # Bark shingle roof slabs & weathered canvas hide cover
    add_wedge_roof_slab(bm, (1.06, -1.62, 2.01), (1.06, 1.62, 2.01), (-1.42, -1.62, 0.08), (-1.42, 1.62, 0.08), thickness=0.09, mat_idx=1)
    add_wedge_roof_slab(bm, (0.90, -1.35, 1.92), (0.90, 1.35, 1.92), (-1.20, -1.35, 0.32), (-1.20, 1.35, 0.32), thickness=0.05, mat_idx=2)

    # Ground hemlock bough & straw sleeping pallet inside
    add_box(bm, (-0.15, 0.0, 0.06), (1.65, 2.25, 0.12), mat_idx=1, bevel_width=0.04)
    add_box(bm, (-0.55, 0.0, 0.14), (0.45, 1.85, 0.10), mat_idx=2, bevel_width=0.03)

    finalize_and_export("SM_LeanTo_Shelter", bm, mats, uv_scale=0.65)


# ---------------------------------------------------------------------------
# 4. SM_Bloomery_Smelter (Stone & clay iron-smelting bloomery + embers)
# ---------------------------------------------------------------------------

def build_bloomery_smelter():
    clear_scene()
    m_stone = get_mat("StoneMasonry", (0.34, 0.33, 0.31, 1.0), 0.90)
    m_clay = get_mat("FiredClay", (0.48, 0.27, 0.18, 1.0), 0.86)
    m_ember = get_mat("EmissiveEmber", (1.0, 0.32, 0.04, 1.0), 0.45, emission=(1.0, 0.36, 0.05))
    m_timber = get_mat("WeatheredTimber", (0.28, 0.19, 0.12, 1.0), 0.84)
    m_leather = get_mat("CanvasHide", (0.36, 0.25, 0.16, 1.0), 0.80)
    mats = [m_stone, m_clay, m_ember, m_timber, m_leather]

    bm = bmesh.new()
    # Cobblestone circular plinth base
    add_cylinder_between(bm, (0, 0, -0.12), (0, 0, 0.38), 0.82, 0.76, segs=14, mat_idx=0, smooth=False)
    for k in range(10):
        ang = k * (2.0 * math.pi / 10.0)
        add_ellipsoid(bm, (math.cos(ang) * 0.68, math.sin(ang) * 0.68, 0.22), (0.22, 0.19, 0.18), mat_idx=0, smooth=True)

    # Tapering fired-clay bloomery chimney stack (Z=0.35..2.08m)
    add_cylinder_between(bm, (0, 0, 0.35), (0, 0, 1.45), 0.62, 0.44, segs=16, mat_idx=1, smooth=True)
    add_cylinder_between(bm, (0, 0, 1.42), (0, 0, 2.08), 0.44, 0.30, segs=16, mat_idx=1, smooth=True)
    # Stone chimney rim collar
    add_cylinder_between(bm, (0, 0, 2.02), (0, 0, 2.15), 0.34, 0.33, segs=16, mat_idx=0, smooth=False)

    # Front tapping arch surround & glowing charcoal ember core inside opening (+X face)
    add_box(bm, (0.52, -0.24, 0.36), (0.32, 0.14, 0.46), mat_idx=0, bevel_width=0.02)
    add_box(bm, (0.52, 0.24, 0.36), (0.32, 0.14, 0.46), mat_idx=0, bevel_width=0.02)
    add_box(bm, (0.52, 0.0, 0.62), (0.34, 0.62, 0.16), mat_idx=0, bevel_width=0.03)
    # Glowing hearth ember bed
    add_ellipsoid(bm, (0.36, 0.0, 0.26), (0.22, 0.20, 0.14), mat_idx=2, smooth=True)

    # Wooden stand & twin leather bellows feeding side tuyere (-Y side)
    add_box(bm, (0.05, -0.95, 0.34), (0.55, 0.42, 0.08), mat_idx=3, bevel_width=0.01)
    for lx in (-0.15, 0.25):
        add_box(bm, (lx, -0.95, 0.16), (0.07, 0.36, 0.36), mat_idx=3)
    # Bellows nozzle pipe into furnace
    add_cylinder_between(bm, (0.05, -0.78, 0.42), (0.0, -0.45, 0.42), 0.045, 0.035, segs=10, mat_idx=0)
    # Angled leather concertina bellows boards
    add_box(bm, (0.05, -1.05, 0.44), (0.48, 0.52, 0.05), mat_idx=3)
    add_box(bm, (0.05, -1.05, 0.58), (0.48, 0.52, 0.05), mat_idx=3, rot_euler=(0.24, 0.0, 0.0))
    add_ellipsoid(bm, (0.05, -1.08, 0.51), (0.20, 0.24, 0.11), mat_idx=4)

    finalize_and_export("SM_Bloomery_Smelter", bm, mats, uv_scale=0.65)


# ---------------------------------------------------------------------------
# 5. SM_Stone_Forge (Masonry blacksmith hearth + horned anvil + quench tub)
# ---------------------------------------------------------------------------

def build_stone_forge():
    clear_scene()
    m_stone = get_mat("StoneMasonry", (0.35, 0.34, 0.32, 1.0), 0.89)
    m_iron = get_mat("ForgedIron", (0.14, 0.14, 0.15, 1.0), 0.38, metallic=0.88)
    m_ember = get_mat("EmissiveEmber", (1.0, 0.34, 0.05, 1.0), 0.40, emission=(1.0, 0.38, 0.05))
    m_timber = get_mat("WeatheredTimber", (0.29, 0.20, 0.13, 1.0), 0.83)
    m_water = get_mat("DarkWater", (0.07, 0.13, 0.16, 1.0), 0.08)
    mats = [m_stone, m_iron, m_ember, m_timber, m_water]

    bm = bmesh.new()
    # Stone Hearth Block (-0.45, 0, 0..0.92)
    add_box(bm, (-0.45, 0.0, 0.42), (1.35, 1.45, 0.96), mat_idx=0, bevel_width=0.04)
    # Stone chimney back wall & tapered hood rising to Z=2.35m
    add_box(bm, (-0.95, 0.0, 1.32), (0.38, 1.38, 1.05), mat_idx=0, bevel_width=0.03)
    add_cylinder_between(bm, (-0.90, 0.0, 1.78), (-0.90, 0.0, 2.38), 0.56, 0.34, segs=8, mat_idx=0, smooth=False)
    # Glowing firepit coal pile on hearth bed
    add_ellipsoid(bm, (-0.35, 0.0, 0.90), (0.32, 0.34, 0.12), mat_idx=2, smooth=True)

    # Heavy Seasoned Oak Anvil Stump (placed right front at X=+0.78, Y=-0.42)
    add_cylinder_between(bm, (0.78, -0.42, -0.05), (0.78, -0.42, 0.62), 0.30, 0.28, segs=12, mat_idx=3)
    # Forged London-Pattern Horned Anvil on top of stump
    add_box(bm, (0.78, -0.42, 0.66), (0.44, 0.24, 0.08), mat_idx=1, bevel_width=0.015)  # foot
    add_box(bm, (0.78, -0.42, 0.76), (0.28, 0.15, 0.15), mat_idx=1, bevel_width=0.015)  # waist
    add_box(bm, (0.76, -0.42, 0.87), (0.52, 0.19, 0.11), mat_idx=1, bevel_width=0.012)  # face
    add_cylinder_between(bm, (0.98, -0.42, 0.87), (1.28, -0.42, 0.89), 0.075, 0.016, segs=12, mat_idx=1)  # horn!

    # Coopered Wooden Quench Tub at (X=+0.72, Y=+0.62)
    add_cylinder_between(bm, (0.72, 0.62, -0.02), (0.72, 0.62, 0.54), 0.28, 0.32, segs=14, mat_idx=3)
    add_cylinder_between(bm, (0.72, 0.62, 0.12), (0.72, 0.62, 0.16), 0.295, 0.298, segs=14, mat_idx=1)
    add_cylinder_between(bm, (0.72, 0.62, 0.42), (0.72, 0.62, 0.46), 0.318, 0.322, segs=14, mat_idx=1)
    add_cylinder_between(bm, (0.72, 0.62, 0.46), (0.72, 0.62, 0.48), 0.28, 0.28, segs=14, mat_idx=4)

    finalize_and_export("SM_Stone_Forge", bm, mats, uv_scale=0.65)


# ---------------------------------------------------------------------------
# 6. SM_Clay_Kiln (Domed cobblestone beehive kiln + firewood)
# ---------------------------------------------------------------------------

def build_clay_kiln():
    clear_scene()
    m_stone = get_mat("StoneMasonry", (0.34, 0.33, 0.30, 1.0), 0.89)
    m_clay = get_mat("FiredClay", (0.50, 0.31, 0.21, 1.0), 0.85)
    m_ember = get_mat("EmissiveEmber", (1.0, 0.35, 0.05, 1.0), 0.42, emission=(1.0, 0.38, 0.05))
    m_bark = get_mat("BarkThatch", (0.24, 0.16, 0.10, 1.0), 0.91)
    mats = [m_stone, m_clay, m_ember, m_bark]

    bm = bmesh.new()
    # Stone ring footing
    add_cylinder_between(bm, (0, 0, -0.10), (0, 0, 0.32), 0.98, 0.94, segs=16, mat_idx=0, smooth=False)
    # Clay beehive dome shell
    add_ellipsoid(bm, (0.0, 0.0, 0.72), (0.88, 0.88, 0.92), segs_u=18, segs_v=12, mat_idx=1, smooth=True)
    # Chimney crown & stone damper rim
    add_cylinder_between(bm, (0, 0, 1.50), (0, 0, 1.92), 0.26, 0.23, segs=14, mat_idx=1)
    add_cylinder_between(bm, (0, 0, 1.88), (0, 0, 1.98), 0.28, 0.28, segs=14, mat_idx=0, smooth=False)

    # Arched Brick/Cobble Firemouth Tunnel (+X face)
    add_box(bm, (0.82, -0.28, 0.35), (0.48, 0.18, 0.62), mat_idx=0, bevel_width=0.025)
    add_box(bm, (0.82, 0.28, 0.35), (0.48, 0.18, 0.62), mat_idx=0, bevel_width=0.025)
    add_box(bm, (0.82, 0.0, 0.72), (0.52, 0.74, 0.22), mat_idx=0, bevel_width=0.04)
    # Interior glow
    add_ellipsoid(bm, (0.62, 0.0, 0.28), (0.26, 0.20, 0.16), mat_idx=2, smooth=True)

    # Stacked firewood cord beside kiln (-Y side)
    for row in range(3):
        for col in range(3 - (row % 2)):
            lx = -0.35 + col * 0.26 + (0.12 if row % 2 else 0.0)
            lz = 0.09 + row * 0.16
            add_cylinder_between(bm, (lx, -1.25, lz), (lx, -0.92, lz), 0.075, segs=8, mat_idx=3)

    finalize_and_export("SM_Clay_Kiln", bm, mats, uv_scale=0.65)


# ---------------------------------------------------------------------------
# 7. SM_Rain_Collector (Cedar Stave Rain Barrel + V-Trough — ZERO OIL DRUMS!)
# ---------------------------------------------------------------------------

def build_rain_collector():
    clear_scene()
    m_timber = get_mat("WeatheredTimber", (0.30, 0.21, 0.13, 1.0), 0.83)
    m_bark = get_mat("BarkThatch", (0.22, 0.15, 0.09, 1.0), 0.90)
    m_iron = get_mat("ForgedIron", (0.12, 0.12, 0.13, 1.0), 0.42, metallic=0.86)
    m_water = get_mat("DarkWater", (0.06, 0.14, 0.19, 1.0), 0.06)
    mats = [m_timber, m_bark, m_iron, m_water]

    bm = bmesh.new()
    # 4-legged mortised oak trestle stand raising barrel off damp ground (Z=-0.06..0.44m)
    for lx in (-0.34, 0.34):
        for ly in (-0.34, 0.34):
            add_box(bm, (lx, ly, 0.20), (0.10, 0.10, 0.52), mat_idx=0, bevel_width=0.01)
    add_box(bm, (0.0, -0.34, 0.42), (0.82, 0.10, 0.09), mat_idx=0, bevel_width=0.01)
    add_box(bm, (0.0, 0.34, 0.42), (0.82, 0.10, 0.09), mat_idx=0, bevel_width=0.01)
    add_box(bm, (0.0, 0.0, 0.46), (0.78, 0.78, 0.07), mat_idx=0, bevel_width=0.01)

    # Coopered Cedar Barrel made of 18 individual wooden staves (slightly barrel-bulged profile)
    num_staves = 18
    r_mid = 0.44
    r_end = 0.38
    z_bot = 0.49
    z_top = 1.44
    z_mid = (z_bot + z_top) * 0.5
    stave_w = 2.0 * math.pi * r_mid / num_staves * 0.94
    for i in range(num_staves):
        ang = i * (2.0 * math.pi / num_staves)
        ca, sa = math.cos(ang), math.sin(ang)
        # Lower tilted half-stave + upper tilted half-stave meeting at belly for barrel curve
        p_b = (ca * r_end, sa * r_end, z_bot)
        p_m = (ca * r_mid, sa * r_mid, z_mid)
        p_t = (ca * r_end, sa * r_end, z_top)
        add_beam_between(bm, p_b, p_m, 0.042, stave_w, mat_idx=0, bevel_width=0.006)
        add_beam_between(bm, p_m, p_t, 0.042, stave_w, mat_idx=0, bevel_width=0.006)

    # 3 Forged Iron Barrel Hoops
    for hz, hr in [(0.62, 0.41), (0.97, 0.455), (1.32, 0.41)]:
        add_cylinder_between(bm, (0, 0, hz - 0.022), (0, 0, hz + 0.022), hr, hr, segs=18, mat_idx=2)

    # Fresh clear water surface inside barrel + wooden rim lid half-cover
    add_cylinder_between(bm, (0, 0, 1.32), (0, 0, 1.35), 0.36, 0.36, segs=18, mat_idx=3)
    add_box(bm, (-0.18, 0.0, 1.46), (0.40, 0.72, 0.04), mat_idx=1, bevel_width=0.008)

    # Lower Spigot Tap (+X face)
    add_cylinder_between(bm, (0.39, 0.0, 0.64), (0.54, 0.0, 0.64), 0.03, 0.025, segs=8, mat_idx=2)
    add_cylinder_between(bm, (0.52, 0.0, 0.64), (0.52, 0.0, 0.56), 0.022, 0.018, segs=8, mat_idx=2)

    # Timber Frame + Overhead Cedar V-Trough Catchment Funnel (sloping cleanly into barrel)
    add_box(bm, (-0.52, -0.45, 0.92), (0.09, 0.09, 1.98), mat_idx=0, bevel_width=0.01)
    add_box(bm, (-0.52, 0.45, 0.92), (0.09, 0.09, 1.98), mat_idx=0, bevel_width=0.01)
    add_box(bm, (-0.52, 0.0, 1.84), (0.10, 1.02, 0.09), mat_idx=0)
    # Angled catchment V-trough boards draining toward (X=0.05, Z=1.52)
    add_wedge_roof_slab(bm, (-0.85, -0.58, 2.02), (-0.85, 0.0, 1.72), (0.15, -0.58, 1.74), (0.15, 0.0, 1.48), thickness=0.045, mat_idx=1)
    add_wedge_roof_slab(bm, (-0.85, 0.0, 1.72), (-0.85, 0.58, 2.02), (0.15, 0.0, 1.48), (0.15, 0.58, 1.74), thickness=0.045, mat_idx=1)

    finalize_and_export("SM_Rain_Collector", bm, mats, uv_scale=0.80)


# ---------------------------------------------------------------------------
# 8-12. Modular Log Cabin Kit (4.0m x 4.0m grid, peeled cedar logs + stone piers)
# ---------------------------------------------------------------------------

def build_log_cabin_foundation():
    clear_scene()
    m_stone = get_mat("StoneMasonry", (0.34, 0.33, 0.31, 1.0), 0.89)
    m_timber = get_mat("WeatheredTimber", (0.29, 0.20, 0.13, 1.0), 0.84)
    mats = [m_stone, m_timber]
    bm = bmesh.new()
    # 9 stone footing piers extending deep down to Z=-0.45m for hillside terrain tolerance
    for px in (-1.85, 0.0, 1.85):
        for py in (-1.85, 0.0, 1.85):
            add_box(bm, (px, py, -0.05), (0.42, 0.42, 0.82), mat_idx=0, bevel_width=0.03)
    # Heavy perimeter sill beams & joists
    for side_y in (-1.85, 0.0, 1.85):
        add_box(bm, (0.0, side_y, 0.38), (4.04, 0.22, 0.18), mat_idx=1, bevel_width=0.015)
    for side_x in (-1.85, 1.85):
        add_box(bm, (side_x, 0.0, 0.38), (0.22, 4.04, 0.18), mat_idx=1, bevel_width=0.015)
    # 16 rough-sawn floor planks
    for i in range(16):
        py = -1.875 + i * 0.25
        add_box(bm, (0.0, py, 0.48), (4.02, 0.235, 0.06), mat_idx=1, bevel_width=0.008)
    finalize_and_export("SM_LogCabin_Foundation", bm, mats, uv_scale=0.55)


def add_stacked_log_course(bm, x0, x1, z_base, num_courses, log_r=0.135, mat_log=0, mat_trim=1, hole=None):
    """hole = (hx_min, hx_max, hz_min, hz_max)"""
    spacing = log_r * 1.82
    for c in range(num_courses):
        cz = z_base + log_r + c * spacing
        if hole and hole[2] < cz < hole[3]:
            if x0 < hole[0]:
                add_cylinder_between(bm, (x0, 0, cz), (hole[0], 0, cz), log_r, segs=12, mat_idx=mat_log)
            if x1 > hole[1]:
                add_cylinder_between(bm, (hole[1], 0, cz), (x1, 0, cz), log_r, segs=12, mat_idx=mat_log)
        else:
            add_cylinder_between(bm, (x0, 0, cz), (x1, 0, cz), log_r, segs=12, mat_idx=mat_log)
        # Saddle-notch cross log stubs protruding cleanly at both corners
        for end_x in (x0 + 0.18, x1 - 0.18):
            add_cylinder_between(bm, (end_x, -0.34, cz + spacing * 0.5), (end_x, 0.34, cz + spacing * 0.5), log_r * 0.92, segs=10, mat_idx=mat_trim)


def build_log_cabin_wall():
    clear_scene()
    m_bark = get_mat("BarkThatch", (0.26, 0.18, 0.11, 1.0), 0.88)
    m_timber = get_mat("WeatheredTimber", (0.31, 0.22, 0.14, 1.0), 0.82)
    mats = [m_bark, m_timber]
    bm = bmesh.new()
    add_stacked_log_course(bm, -2.18, 2.18, 0.0, 11, log_r=0.135, mat_log=0, mat_trim=1)
    finalize_and_export("SM_LogCabin_Wall", bm, mats, uv_scale=0.60)


def build_log_cabin_window():
    clear_scene()
    m_bark = get_mat("BarkThatch", (0.26, 0.18, 0.11, 1.0), 0.88)
    m_timber = get_mat("WeatheredTimber", (0.31, 0.22, 0.14, 1.0), 0.82)
    mats = [m_bark, m_timber]
    bm = bmesh.new()
    hole = (-0.65, 0.65, 0.92, 2.05)
    add_stacked_log_course(bm, -2.18, 2.18, 0.0, 11, log_r=0.135, mat_log=0, mat_trim=1, hole=hole)
    # Timber window frame & cross muntins
    add_box(bm, (0.0, 0.0, 0.90), (1.36, 0.32, 0.10), mat_idx=1, bevel_width=0.01)
    add_box(bm, (0.0, 0.0, 2.07), (1.36, 0.30, 0.09), mat_idx=1, bevel_width=0.01)
    add_box(bm, (-0.66, 0.0, 1.48), (0.09, 0.28, 1.15), mat_idx=1, bevel_width=0.01)
    add_box(bm, (0.66, 0.0, 1.48), (0.09, 0.28, 1.15), mat_idx=1, bevel_width=0.01)
    add_box(bm, (0.0, 0.0, 1.48), (0.05, 0.05, 1.12), mat_idx=1)
    add_box(bm, (0.0, 0.0, 1.48), (1.26, 0.05, 0.05), mat_idx=1)
    finalize_and_export("SM_LogCabin_Window", bm, mats, uv_scale=0.60)


def build_log_cabin_doorway():
    clear_scene()
    m_bark = get_mat("BarkThatch", (0.26, 0.18, 0.11, 1.0), 0.88)
    m_timber = get_mat("WeatheredTimber", (0.31, 0.22, 0.14, 1.0), 0.82)
    m_iron = get_mat("ForgedIron", (0.12, 0.12, 0.13, 1.0), 0.42, metallic=0.86)
    mats = [m_bark, m_timber, m_iron]
    bm = bmesh.new()
    hole = (-0.56, 0.56, -0.05, 2.15)
    add_stacked_log_course(bm, -2.18, 2.18, 0.0, 11, log_r=0.135, mat_log=0, mat_trim=1, hole=hole)
    # Door jambs & header
    add_box(bm, (-0.57, 0.0, 1.08), (0.10, 0.32, 2.16), mat_idx=1, bevel_width=0.01)
    add_box(bm, (0.57, 0.0, 1.08), (0.10, 0.32, 2.16), mat_idx=1, bevel_width=0.01)
    add_box(bm, (0.0, 0.0, 2.18), (1.26, 0.32, 0.10), mat_idx=1, bevel_width=0.01)
    # Heavy braced plank door swung open ~35 deg inward so player can walk cleanly through
    door_mat = Matrix.Translation((-0.52, 0.0, 0.0)) @ Matrix.Rotation(math.radians(38), 4, 'Z')
    # Build door offset around hinge at (-0.52, 0)
    b_door = bmesh.new()
    bmesh.ops.create_cube(b_door, size=1.0)
    bmesh.ops.transform(b_door, matrix=Matrix.Diagonal((1.02, 0.07, 2.04, 1.0)), verts=b_door.verts)
    bmesh.ops.transform(b_door, matrix=Matrix.Translation((0.51, 0.0, 1.06)), verts=b_door.verts)
    bmesh.ops.transform(b_door, matrix=door_mat, verts=b_door.verts)
    vmap = {v: bm.verts.new(v.co) for v in b_door.verts}
    for f in b_door.faces:
        nf = bm.faces.new([vmap[v] for v in f.verts])
        nf.material_index = 1
    b_door.free()
    # Iron strap hinge near post
    add_box(bm, (-0.48, 0.0, 1.75), (0.18, 0.10, 0.06), mat_idx=2)
    add_box(bm, (-0.48, 0.0, 0.45), (0.18, 0.10, 0.06), mat_idx=2)
    finalize_and_export("SM_LogCabin_Doorway", bm, mats, uv_scale=0.60)


def build_log_cabin_roof():
    clear_scene()
    m_timber = get_mat("WeatheredTimber", (0.29, 0.20, 0.13, 1.0), 0.84)
    m_shingle = get_mat("RoofShingles", (0.17, 0.13, 0.10, 1.0), 0.85)
    mats = [m_timber, m_shingle]
    bm = bmesh.new()
    # Ridgepole along X + 5 purlins + gable tie beams
    add_cylinder_between(bm, (-2.35, 0.0, 1.42), (2.35, 0.0, 1.42), 0.11, segs=10, mat_idx=0)
    for gx in (-1.90, 0.0, 1.90):
        add_box(bm, (gx, 0.0, 0.06), (0.14, 4.10, 0.14), mat_idx=0)
        add_cylinder_between(bm, (gx, -2.30, 0.02), (gx, 0.0, 1.42), 0.08, segs=8, mat_idx=0)
        add_cylinder_between(bm, (gx, 2.30, 0.02), (gx, 0.0, 1.42), 0.08, segs=8, mat_idx=0)
    # 2 pitched cedar-shake roof slopes
    add_wedge_roof_slab(bm, (-2.35, 0.0, 1.50), (2.35, 0.0, 1.50), (-2.35, -2.38, -0.02), (2.35, -2.38, -0.02), thickness=0.11, mat_idx=1)
    add_wedge_roof_slab(bm, (2.35, 0.0, 1.50), (-2.35, 0.0, 1.50), (2.35, 2.38, -0.02), (-2.35, 2.38, -0.02), thickness=0.11, mat_idx=1)
    # Ridge cap plank
    add_box(bm, (0.0, 0.0, 1.54), (4.76, 0.28, 0.09), mat_idx=1, bevel_width=0.015)
    finalize_and_export("SM_LogCabin_Roof", bm, mats, uv_scale=0.55)


# ---------------------------------------------------------------------------
# 13-15. Sculpted Anatomical Wildlife (Facing +X, paws/hooves grounded at Z=0)
# ---------------------------------------------------------------------------

def build_wildlife_deer():
    clear_scene()
    m_coat = get_mat("DeerCoat", (0.48, 0.31, 0.17, 1.0), 0.80)
    m_belly = get_mat("AntlerBone", (0.72, 0.65, 0.54, 1.0), 0.72)
    m_hoof = get_mat("DarkHoof", (0.10, 0.09, 0.08, 1.0), 0.55)
    mats = [m_coat, m_belly, m_hoof]
    bm = bmesh.new()

    # Torso (chest + barrel + muscular haunches)
    add_ellipsoid(bm, (0.05, 0.0, 0.84), (0.62, 0.24, 0.25), mat_idx=0)
    add_ellipsoid(bm, (0.34, 0.0, 0.86), (0.28, 0.23, 0.26), rot_euler=(0, -0.12, 0), mat_idx=0)
    add_ellipsoid(bm, (-0.34, 0.0, 0.85), (0.27, 0.22, 0.25), rot_euler=(0, 0.12, 0), mat_idx=0)
    # Lighter underbelly + white rump tail tuft
    add_ellipsoid(bm, (0.02, 0.0, 0.69), (0.44, 0.16, 0.12), mat_idx=1)
    add_ellipsoid(bm, (-0.58, 0.0, 0.88), (0.11, 0.08, 0.14), rot_euler=(0, 0.35, 0), mat_idx=1)

    # Graceful arched neck + sculpted head + muzzle + ears
    add_cylinder_between(bm, (0.44, 0.0, 0.90), (0.66, 0.0, 1.30), 0.15, 0.10, segs=12, mat_idx=0)
    add_ellipsoid(bm, (0.72, 0.0, 1.33), (0.16, 0.105, 0.11), rot_euler=(0, 0.18, 0), mat_idx=0)
    add_cylinder_between(bm, (0.76, 0.0, 1.31), (0.94, 0.0, 1.24), 0.075, 0.042, segs=10, mat_idx=0)
    add_ellipsoid(bm, (0.95, 0.0, 1.24), (0.03, 0.03, 0.025), mat_idx=2)  # nose
    for sy in (-0.11, 0.11):
        add_ellipsoid(bm, (0.63, sy, 1.43), (0.05, 0.03, 0.11), rot_euler=(sy * -3.5, -0.35, 0), mat_idx=0)

    # 8-point Stag Antlers
    for sy in (-1, 1):
        p_b = (0.66, sy * 0.06, 1.41)
        p_m = (0.60, sy * 0.18, 1.62)
        p_t = (0.68, sy * 0.28, 1.80)
        add_cylinder_between(bm, p_b, p_m, 0.022, 0.017, segs=8, mat_idx=1)
        add_cylinder_between(bm, p_m, p_t, 0.017, 0.010, segs=8, mat_idx=1)
        add_cylinder_between(bm, (0.63, sy * 0.11, 1.50), (0.78, sy * 0.14, 1.63), 0.015, 0.006, segs=8, mat_idx=1)
        add_cylinder_between(bm, p_m, (0.74, sy * 0.24, 1.74), 0.014, 0.006, segs=8, mat_idx=1)

    # 4 Slender Jointed Legs + Hooves grounded at Z=0
    leg_coords = [
        ((0.36, -0.14, 0.74), (0.39, -0.14, 0.38), (0.38, -0.14, 0.02)),
        ((0.36, 0.14, 0.74), (0.39, 0.14, 0.38), (0.38, 0.14, 0.02)),
        ((-0.36, -0.15, 0.76), (-0.44, -0.15, 0.42), (-0.38, -0.15, 0.02)),
        ((-0.36, 0.15, 0.76), (-0.44, 0.15, 0.42), (-0.38, 0.15, 0.02)),
    ]
    for p_hip, p_knee, p_foot in leg_coords:
        add_cylinder_between(bm, p_hip, p_knee, 0.075, 0.042, segs=10, mat_idx=0)
        add_cylinder_between(bm, p_knee, p_foot, 0.038, 0.028, segs=10, mat_idx=0)
        add_cylinder_between(bm, (p_foot[0], p_foot[1], 0.0), (p_foot[0], p_foot[1], 0.05), 0.036, 0.030, segs=10, mat_idx=2)

    finalize_and_export("SM_Wildlife_Deer", bm, mats, uv_scale=1.5, edge_split_deg=None)


def build_wildlife_wolf():
    clear_scene()
    m_fur = get_mat("WolfFur", (0.28, 0.27, 0.25, 1.0), 0.88)
    m_light = get_mat("AntlerBone", (0.56, 0.53, 0.49, 1.0), 0.88)
    m_dark = get_mat("DarkHoof", (0.09, 0.09, 0.09, 1.0), 0.55)
    mats = [m_fur, m_light, m_dark]
    bm = bmesh.new()

    # Muscular deep wolf chest, narrowed waist & haunches
    add_ellipsoid(bm, (0.20, 0.0, 0.56), (0.28, 0.21, 0.22), rot_euler=(0, -0.12, 0), mat_idx=0)
    add_ellipsoid(bm, (-0.18, 0.0, 0.55), (0.30, 0.17, 0.18), mat_idx=0)
    # Shoulder ruff & light chest bib
    add_ellipsoid(bm, (0.34, 0.0, 0.62), (0.20, 0.19, 0.20), mat_idx=0)
    add_ellipsoid(bm, (0.38, 0.0, 0.50), (0.14, 0.13, 0.15), mat_idx=1)
    # Neck, broad skull, tapered snout, pointed ears
    add_cylinder_between(bm, (0.34, 0.0, 0.62), (0.52, 0.0, 0.76), 0.15, 0.12, segs=12, mat_idx=0)
    add_ellipsoid(bm, (0.56, 0.0, 0.78), (0.14, 0.115, 0.11), mat_idx=0)
    add_cylinder_between(bm, (0.60, 0.0, 0.75), (0.80, 0.0, 0.71), 0.075, 0.042, segs=10, mat_idx=1)
    add_ellipsoid(bm, (0.81, 0.0, 0.72), (0.025, 0.025, 0.022), mat_idx=2)
    for sy in (-0.09, 0.09):
        add_cylinder_between(bm, (0.52, sy, 0.84), (0.54, sy * 1.15, 0.96), 0.042, 0.008, segs=8, mat_idx=0)

    # Bushy lowered tail
    add_cylinder_between(bm, (-0.42, 0.0, 0.54), (-0.72, 0.0, 0.34), 0.06, 0.07, segs=10, mat_idx=0)
    add_cylinder_between(bm, (-0.72, 0.0, 0.34), (-0.82, 0.0, 0.24), 0.065, 0.022, segs=10, mat_idx=2)

    # 4 Strong Digitigrade Legs grounded at Z=0
    legs = [
        ((0.26, -0.13, 0.48), (0.28, -0.13, 0.24), (0.31, -0.13, 0.02)),
        ((0.26, 0.13, 0.48), (0.28, 0.13, 0.24), (0.31, 0.13, 0.02)),
        ((-0.30, -0.13, 0.48), (-0.37, -0.13, 0.25), (-0.31, -0.13, 0.02)),
        ((-0.30, 0.13, 0.48), (-0.37, 0.13, 0.25), (-0.31, 0.13, 0.02)),
    ]
    for p0, p1, p2 in legs:
        add_cylinder_between(bm, p0, p1, 0.072, 0.046, segs=10, mat_idx=0)
        add_cylinder_between(bm, p1, p2, 0.042, 0.034, segs=10, mat_idx=0)
        add_ellipsoid(bm, (p2[0] + 0.02, p2[1], 0.03), (0.055, 0.040, 0.032), mat_idx=2)

    finalize_and_export("SM_Wildlife_Wolf", bm, mats, uv_scale=1.6, edge_split_deg=None)


def build_wildlife_rabbit():
    clear_scene()
    m_fur = get_mat("RabbitFur", (0.46, 0.37, 0.28, 1.0), 0.88)
    m_tail = get_mat("AntlerBone", (0.80, 0.77, 0.72, 1.0), 0.90)
    mats = [m_fur, m_tail]
    bm = bmesh.new()

    # Rounded crouched rabbit body & strong haunches
    add_ellipsoid(bm, (-0.04, 0.0, 0.14), (0.16, 0.11, 0.11), rot_euler=(0, -0.25, 0), mat_idx=0)
    add_ellipsoid(bm, (0.08, 0.0, 0.16), (0.10, 0.085, 0.09), mat_idx=0)
    # Head + nose
    add_ellipsoid(bm, (0.17, 0.0, 0.22), (0.075, 0.062, 0.064), mat_idx=0)
    # Long twin upright ears
    for sy in (-0.038, 0.038):
        add_ellipsoid(bm, (0.13, sy, 0.35), (0.024, 0.015, 0.095), rot_euler=(sy * -2.2, -0.22, 0), mat_idx=0)
    # Cottonball tail
    add_ellipsoid(bm, (-0.19, 0.0, 0.12), (0.045, 0.042, 0.042), mat_idx=1)
    # Folded hind legs + tiny forepaws grounded at Z=0
    for sy in (-0.08, 0.08):
        add_ellipsoid(bm, (-0.08, sy, 0.08), (0.08, 0.035, 0.065), mat_idx=0)
        add_ellipsoid(bm, (-0.02, sy, 0.02), (0.075, 0.028, 0.022), mat_idx=0)
        add_cylinder_between(bm, (0.11, sy * 0.65, 0.10), (0.13, sy * 0.65, 0.015), 0.024, 0.018, segs=8, mat_idx=0)

    finalize_and_export("SM_Wildlife_Rabbit", bm, mats, uv_scale=2.2, edge_split_deg=None)


# ---------------------------------------------------------------------------
# 16-24. Articulated Wildlife Sub-Meshes (Joint pivot at 0,0,0 for UE5 gait)
# ---------------------------------------------------------------------------

def build_deer_articulated():
    # Body (hips at (+0.36,+-0.14,0.74) / (-0.36,+-0.15,0.76), neck joint at (+0.44,0,0.90))
    clear_scene()
    m_coat = get_mat("DeerCoat", (0.48, 0.31, 0.17, 1.0), 0.80)
    m_belly = get_mat("AntlerBone", (0.72, 0.65, 0.54, 1.0), 0.72)
    mats = [m_coat, m_belly]
    bm = bmesh.new()
    add_ellipsoid(bm, (0.05, 0.0, 0.84), (0.62, 0.24, 0.25), mat_idx=0)
    add_ellipsoid(bm, (0.34, 0.0, 0.86), (0.28, 0.23, 0.26), rot_euler=(0, -0.12, 0), mat_idx=0)
    add_ellipsoid(bm, (-0.34, 0.0, 0.85), (0.27, 0.22, 0.25), rot_euler=(0, 0.12, 0), mat_idx=0)
    add_ellipsoid(bm, (0.02, 0.0, 0.69), (0.44, 0.16, 0.12), mat_idx=1)
    add_ellipsoid(bm, (-0.58, 0.0, 0.88), (0.11, 0.08, 0.14), rot_euler=(0, 0.35, 0), mat_idx=1)
    finalize_and_export("SM_Deer_Body", bm, mats, uv_scale=1.5, edge_split_deg=None)

    # Head + Neck + Antlers (pivoted at neck base 0,0,0 -> corresponding to (0.44, 0, 0.90))
    clear_scene()
    m_coat = get_mat("DeerCoat", (0.48, 0.31, 0.17, 1.0), 0.80)
    m_belly = get_mat("AntlerBone", (0.72, 0.65, 0.54, 1.0), 0.72)
    m_hoof = get_mat("DarkHoof", (0.10, 0.09, 0.08, 1.0), 0.55)
    mats = [m_coat, m_belly, m_hoof]
    bm = bmesh.new()
    add_cylinder_between(bm, (0.0, 0.0, 0.0), (0.22, 0.0, 0.40), 0.15, 0.10, segs=12, mat_idx=0)
    add_ellipsoid(bm, (0.28, 0.0, 0.43), (0.16, 0.105, 0.11), rot_euler=(0, 0.18, 0), mat_idx=0)
    add_cylinder_between(bm, (0.32, 0.0, 0.41), (0.50, 0.0, 0.34), 0.075, 0.042, segs=10, mat_idx=0)
    add_ellipsoid(bm, (0.51, 0.0, 0.34), (0.03, 0.03, 0.025), mat_idx=2)
    for sy in (-0.11, 0.11):
        add_ellipsoid(bm, (0.19, sy, 0.53), (0.05, 0.03, 0.11), rot_euler=(sy * -3.5, -0.35, 0), mat_idx=0)
    for sy in (-1, 1):
        p_b = (0.22, sy * 0.06, 0.51)
        p_m = (0.16, sy * 0.18, 0.72)
        p_t = (0.24, sy * 0.28, 0.90)
        add_cylinder_between(bm, p_b, p_m, 0.022, 0.017, segs=8, mat_idx=1)
        add_cylinder_between(bm, p_m, p_t, 0.017, 0.010, segs=8, mat_idx=1)
        add_cylinder_between(bm, (0.19, sy * 0.11, 0.60), (0.34, sy * 0.14, 0.73), 0.015, 0.006, segs=8, mat_idx=1)
        add_cylinder_between(bm, p_m, (0.30, sy * 0.24, 0.84), 0.014, 0.006, segs=8, mat_idx=1)
    finalize_and_export("SM_Deer_Head", bm, mats, uv_scale=1.5, edge_split_deg=None)

    # Leg (pivoted at hip 0,0,0 extending down to -0.74m hoof)
    clear_scene()
    m_coat = get_mat("DeerCoat", (0.48, 0.31, 0.17, 1.0), 0.80)
    m_hoof = get_mat("DarkHoof", (0.10, 0.09, 0.08, 1.0), 0.55)
    mats = [m_coat, m_hoof]
    bm = bmesh.new()
    add_cylinder_between(bm, (0.0, 0.0, 0.0), (0.03, 0.0, -0.36), 0.075, 0.042, segs=10, mat_idx=0)
    add_cylinder_between(bm, (0.03, 0.0, -0.36), (0.02, 0.0, -0.70), 0.038, 0.028, segs=10, mat_idx=0)
    add_cylinder_between(bm, (0.02, 0.0, -0.74), (0.02, 0.0, -0.69), 0.036, 0.030, segs=10, mat_idx=1)
    finalize_and_export("SM_Deer_Leg", bm, mats, uv_scale=1.5, edge_split_deg=None)


def build_wolf_articulated():
    clear_scene()
    m_fur = get_mat("WolfFur", (0.28, 0.27, 0.25, 1.0), 0.88)
    m_light = get_mat("AntlerBone", (0.56, 0.53, 0.49, 1.0), 0.88)
    m_dark = get_mat("DarkHoof", (0.09, 0.09, 0.09, 1.0), 0.55)
    mats = [m_fur, m_light, m_dark]
    bm = bmesh.new()
    add_ellipsoid(bm, (0.20, 0.0, 0.56), (0.28, 0.21, 0.22), rot_euler=(0, -0.12, 0), mat_idx=0)
    add_ellipsoid(bm, (-0.18, 0.0, 0.55), (0.30, 0.17, 0.18), mat_idx=0)
    add_ellipsoid(bm, (0.34, 0.0, 0.62), (0.20, 0.19, 0.20), mat_idx=0)
    add_ellipsoid(bm, (0.38, 0.0, 0.50), (0.14, 0.13, 0.15), mat_idx=1)
    add_cylinder_between(bm, (-0.42, 0.0, 0.54), (-0.72, 0.0, 0.34), 0.06, 0.07, segs=10, mat_idx=0)
    add_cylinder_between(bm, (-0.72, 0.0, 0.34), (-0.82, 0.0, 0.24), 0.065, 0.022, segs=10, mat_idx=2)
    finalize_and_export("SM_Wolf_Body", bm, mats, uv_scale=1.6, edge_split_deg=None)

    clear_scene()
    m_fur = get_mat("WolfFur", (0.28, 0.27, 0.25, 1.0), 0.88)
    m_light = get_mat("AntlerBone", (0.56, 0.53, 0.49, 1.0), 0.88)
    m_dark = get_mat("DarkHoof", (0.09, 0.09, 0.09, 1.0), 0.55)
    mats = [m_fur, m_light, m_dark]
    bm = bmesh.new()
    add_cylinder_between(bm, (0.0, 0.0, 0.0), (0.18, 0.0, 0.14), 0.15, 0.12, segs=12, mat_idx=0)
    add_ellipsoid(bm, (0.22, 0.0, 0.16), (0.14, 0.115, 0.11), mat_idx=0)
    add_cylinder_between(bm, (0.26, 0.0, 0.13), (0.46, 0.0, 0.09), 0.075, 0.042, segs=10, mat_idx=1)
    add_ellipsoid(bm, (0.47, 0.0, 0.10), (0.025, 0.025, 0.022), mat_idx=2)
    for sy in (-0.09, 0.09):
        add_cylinder_between(bm, (0.18, sy, 0.22), (0.20, sy * 1.15, 0.34), 0.042, 0.008, segs=8, mat_idx=0)
    finalize_and_export("SM_Wolf_Head", bm, mats, uv_scale=1.6, edge_split_deg=None)

    clear_scene()
    m_fur = get_mat("WolfFur", (0.28, 0.27, 0.25, 1.0), 0.88)
    m_dark = get_mat("DarkHoof", (0.09, 0.09, 0.09, 1.0), 0.55)
    mats = [m_fur, m_dark]
    bm = bmesh.new()
    add_cylinder_between(bm, (0.0, 0.0, 0.0), (0.02, 0.0, -0.24), 0.072, 0.046, segs=10, mat_idx=0)
    add_cylinder_between(bm, (0.02, 0.0, -0.24), (0.05, 0.0, -0.46), 0.042, 0.034, segs=10, mat_idx=0)
    add_ellipsoid(bm, (0.07, 0.0, -0.45), (0.055, 0.040, 0.032), mat_idx=1)
    finalize_and_export("SM_Wolf_Leg", bm, mats, uv_scale=1.6, edge_split_deg=None)


def build_rabbit_articulated():
    clear_scene()
    m_fur = get_mat("RabbitFur", (0.46, 0.37, 0.28, 1.0), 0.88)
    m_tail = get_mat("AntlerBone", (0.80, 0.77, 0.72, 1.0), 0.90)
    mats = [m_fur, m_tail]
    bm = bmesh.new()
    add_ellipsoid(bm, (-0.04, 0.0, 0.14), (0.16, 0.11, 0.11), rot_euler=(0, -0.25, 0), mat_idx=0)
    add_ellipsoid(bm, (0.08, 0.0, 0.16), (0.10, 0.085, 0.09), mat_idx=0)
    add_ellipsoid(bm, (-0.19, 0.0, 0.12), (0.045, 0.042, 0.042), mat_idx=1)
    finalize_and_export("SM_Rabbit_Body", bm, mats, uv_scale=2.2, edge_split_deg=None)

    clear_scene()
    m_fur = get_mat("RabbitFur", (0.46, 0.37, 0.28, 1.0), 0.88)
    mats = [m_fur]
    bm = bmesh.new()
    add_ellipsoid(bm, (0.04, 0.0, 0.04), (0.075, 0.062, 0.064), mat_idx=0)
    for sy in (-0.038, 0.038):
        add_ellipsoid(bm, (0.00, sy, 0.17), (0.024, 0.015, 0.095), rot_euler=(sy * -2.2, -0.22, 0), mat_idx=0)
    finalize_and_export("SM_Rabbit_Head", bm, mats, uv_scale=2.2, edge_split_deg=None)

    clear_scene()
    m_fur = get_mat("RabbitFur", (0.46, 0.37, 0.28, 1.0), 0.88)
    mats = [m_fur]
    bm = bmesh.new()
    add_ellipsoid(bm, (0.0, 0.0, -0.04), (0.055, 0.028, 0.055), mat_idx=0)
    add_ellipsoid(bm, (0.03, 0.0, -0.08), (0.060, 0.025, 0.020), mat_idx=0)
    finalize_and_export("SM_Rabbit_Leg", bm, mats, uv_scale=2.2, edge_split_deg=None)


# ---------------------------------------------------------------------------
# 25-33. Weapons, Roast Rack, First-Person Action Props & Harvest Debris
# ---------------------------------------------------------------------------

def build_weapon_bow():
    clear_scene()
    m_wood = get_mat("WeatheredTimber", (0.34, 0.22, 0.12, 1.0), 0.78)
    m_grip = get_mat("CanvasHide", (0.42, 0.31, 0.20, 1.0), 0.86)
    m_string = get_mat("AntlerBone", (0.78, 0.74, 0.65, 1.0), 0.80)
    mats = [m_wood, m_grip, m_string]
    bm = bmesh.new()
    # Curved vertical D-bow in XY/Z (grip around origin, limbs sweeping -X upward/downward)
    pts = []
    for k in range(13):
        t = (k / 12.0) * 2.0 - 1.0  # -1..+1
        z = t * 0.62
        x = -0.17 * (t * t)
        pts.append((x, 0.0, z))
    for i in range(len(pts) - 1):
        r0 = 0.018 - 0.008 * abs((i - 6) / 6.0)
        r1 = 0.018 - 0.008 * abs((i + 1 - 6) / 6.0)
        add_cylinder_between(bm, pts[i], pts[i + 1], r0, r1, segs=10, mat_idx=0)
    add_cylinder_between(bm, (0.0, 0.0, -0.08), (0.0, 0.0, 0.08), 0.022, 0.022, segs=10, mat_idx=1)
    add_cylinder_between(bm, pts[0], pts[-1], 0.004, 0.004, segs=6, mat_idx=2)
    finalize_and_export("SM_Weapon_Bow", bm, mats, uv_scale=1.5)


def build_weapon_arrow():
    clear_scene()
    m_wood = get_mat("WeatheredTimber", (0.40, 0.28, 0.16, 1.0), 0.75)
    m_bone = get_mat("AntlerBone", (0.85, 0.82, 0.72, 1.0), 0.60)
    m_fletch = get_mat("DeerCoat", (0.65, 0.25, 0.18, 1.0), 0.85)
    mats = [m_wood, m_bone, m_fletch]
    bm = bmesh.new()
    # Pointing along +X from 0 to +0.72m
    add_cylinder_between(bm, (0.0, 0.0, 0.0), (0.64, 0.0, 0.0), 0.006, 0.006, segs=8, mat_idx=0)
    add_cylinder_between(bm, (0.64, 0.0, 0.0), (0.74, 0.0, 0.0), 0.014, 0.001, segs=6, mat_idx=1)
    for ang in (0.0, 2.094, 4.188):
        dy = math.cos(ang) * 0.018
        dz = math.sin(ang) * 0.018
        add_box(bm, (0.06, dy * 0.5, dz * 0.5), (0.09, 0.003 + abs(dy), 0.003 + abs(dz)), mat_idx=2)
    finalize_and_export("SM_Weapon_Arrow", bm, mats, uv_scale=2.0)


def build_weapon_spear():
    clear_scene()
    m_wood = get_mat("WeatheredTimber", (0.32, 0.21, 0.12, 1.0), 0.80)
    m_stone = get_mat("StoneMasonry", (0.28, 0.29, 0.30, 1.0), 0.62)
    m_lash = get_mat("CanvasHide", (0.44, 0.34, 0.22, 1.0), 0.86)
    mats = [m_wood, m_stone, m_lash]
    bm = bmesh.new()
    # Spear along +Z from -0.6 to +1.25m (held vertically/angled cleanly)
    add_cylinder_between(bm, (0.0, 0.0, -0.55), (0.0, 0.0, 1.02), 0.018, 0.015, segs=10, mat_idx=0)
    add_cylinder_between(bm, (0.0, 0.0, 0.96), (0.0, 0.0, 1.06), 0.022, 0.020, segs=10, mat_idx=2)
    add_cylinder_between(bm, (0.0, 0.0, 1.04), (0.0, 0.0, 1.24), 0.026, 0.002, segs=6, mat_idx=1)
    finalize_and_export("SM_Weapon_Spear", bm, mats, uv_scale=1.2)


def build_campfire_roast_rack():
    clear_scene()
    m_bark = get_mat("BarkThatch", (0.25, 0.17, 0.10, 1.0), 0.88)
    m_timber = get_mat("WeatheredTimber", (0.32, 0.22, 0.14, 1.0), 0.84)
    mats = [m_bark, m_timber]
    bm = bmesh.new()
    for sx in (-0.68, 0.68):
        add_cylinder_between(bm, (sx, 0.0, -0.05), (sx, 0.0, 0.72), 0.032, 0.025, segs=8, mat_idx=0)
        add_cylinder_between(bm, (sx, 0.0, 0.56), (sx, 0.10, 0.74), 0.022, 0.016, segs=8, mat_idx=0)
    # Crossbar spit spanning X=-0.78..+0.78 at Z=0.66m
    add_cylinder_between(bm, (-0.78, 0.0, 0.66), (0.78, 0.0, 0.66), 0.018, 0.016, segs=8, mat_idx=1)
    finalize_and_export("SM_Campfire_RoastRack", bm, mats, uv_scale=1.2)


def build_roast_meat():
    clear_scene()
    m_meat = get_mat("CanvasHide", (0.68, 0.24, 0.18, 1.0), 0.58)
    m_bone = get_mat("AntlerBone", (0.85, 0.82, 0.74, 1.0), 0.65)
    mats = [m_meat, m_bone]
    bm = bmesh.new()
    add_ellipsoid(bm, (0.0, 0.0, 0.0), (0.14, 0.085, 0.075), mat_idx=0)
    add_cylinder_between(bm, (-0.18, 0.0, 0.0), (0.18, 0.0, 0.0), 0.012, 0.012, segs=8, mat_idx=1)
    finalize_and_export("SM_RoastMeat", bm, mats, uv_scale=2.0)


def build_water_canteen():
    clear_scene()
    m_hide = get_mat("CanvasHide", (0.38, 0.27, 0.17, 1.0), 0.84)
    m_iron = get_mat("ForgedIron", (0.20, 0.21, 0.23, 1.0), 0.42, metallic=0.80)
    mats = [m_hide, m_iron]
    bm = bmesh.new()
    add_ellipsoid(bm, (0.0, 0.0, 0.0), (0.08, 0.05, 0.10), mat_idx=0)
    add_cylinder_between(bm, (0.0, 0.0, 0.09), (0.0, 0.0, 0.14), 0.022, 0.020, segs=10, mat_idx=1)
    finalize_and_export("SM_WaterCanteen", bm, mats, uv_scale=2.5)


def build_bandage_roll():
    clear_scene()
    m_cloth = get_mat("AntlerBone", (0.88, 0.85, 0.78, 1.0), 0.90)
    mats = [m_cloth]
    bm = bmesh.new()
    add_cylinder_between(bm, (0.0, 0.0, -0.05), (0.0, 0.0, 0.05), 0.045, 0.045, segs=14, mat_idx=0)
    add_box(bm, (0.06, 0.0, 0.0), (0.11, 0.008, 0.09), mat_idx=0)
    finalize_and_export("SM_BandageRoll", bm, mats, uv_scale=2.5)


def build_wood_chip_and_log():
    clear_scene()
    m_timber = get_mat("WeatheredTimber", (0.58, 0.44, 0.26, 1.0), 0.82)
    mats = [m_timber]
    bm = bmesh.new()
    add_box(bm, (0.0, 0.0, 0.0), (0.12, 0.04, 0.015), mat_idx=0)
    finalize_and_export("SM_WoodChip", bm, mats, uv_scale=2.0)

    clear_scene()
    m_bark = get_mat("BarkThatch", (0.24, 0.17, 0.11, 1.0), 0.90)
    m_cut = get_mat("WeatheredTimber", (0.62, 0.46, 0.28, 1.0), 0.78)
    mats = [m_bark, m_cut]
    bm = bmesh.new()
    add_cylinder_between(bm, (-0.75, 0.0, 0.16), (0.75, 0.0, 0.16), 0.16, 0.15, segs=12, mat_idx=0)
    add_cylinder_between(bm, (-0.76, 0.0, 0.16), (-0.74, 0.0, 0.16), 0.145, 0.145, segs=12, mat_idx=1)
    add_cylinder_between(bm, (0.74, 0.0, 0.16), (0.76, 0.0, 0.16), 0.135, 0.135, segs=12, mat_idx=1)
    finalize_and_export("SM_FelledLog", bm, mats, uv_scale=0.9)


# ---------------------------------------------------------------------------
# 34-39. Milestone 2 Wilderness Micro-POI Hero Meshes (4A & 4B)
# ---------------------------------------------------------------------------

def build_poi_hunter_cabin():
    clear_scene()
    m_timber = get_mat("WeatheredTimber", (0.28, 0.20, 0.13, 1.0), 0.86)
    m_bark = get_mat("BarkThatch", (0.22, 0.16, 0.10, 1.0), 0.90)
    m_shingle = get_mat("RoofShingles", (0.16, 0.12, 0.09, 1.0), 0.88)
    m_stone = get_mat("StoneMasonry", (0.34, 0.33, 0.30, 1.0), 0.90)
    mats = [m_timber, m_bark, m_shingle, m_stone]
    bm = bmesh.new()
    # Stone hearth base & chimney on -X end
    add_box(bm, (-2.1, 0.0, 1.4), (1.0, 1.4, 3.2), mat_idx=3, bevel_width=0.05)
    add_box(bm, (-2.2, 0.0, 3.5), (0.7, 0.85, 1.4), mat_idx=3, bevel_width=0.04)
    # Cabin floor & weathered timber sill
    add_box(bm, (0.2, 0.0, 0.16), (4.6, 3.8, 0.34), mat_idx=0, bevel_width=0.02)
    # Side & rear stacked log walls (front +X open doorway porch)
    for sy in (-1.75, 1.75):
        add_box(bm, (0.0, sy, 1.35), (4.2, 0.24, 2.2), mat_idx=1, bevel_width=0.03)
    add_box(bm, (-1.85, 0.0, 1.35), (0.24, 3.5, 2.2), mat_idx=1, bevel_width=0.03)
    add_box(bm, (1.85, -1.15, 1.35), (0.24, 1.3, 2.2), mat_idx=1, bevel_width=0.03)
    add_box(bm, (1.85, 1.15, 1.35), (0.24, 1.3, 2.2), mat_idx=1, bevel_width=0.03)
    # Crooked shingled gable roof overhanging porch
    add_wedge_roof_slab(bm, (-2.2, 0.0, 3.4), (2.4, 0.0, 3.35), (-2.2, -2.15, 2.15), (2.4, -2.15, 2.1), thickness=0.14, mat_idx=2)
    add_wedge_roof_slab(bm, (2.4, 0.0, 3.35), (-2.2, 0.0, 3.4), (2.4, 2.15, 2.1), (-2.2, 2.15, 2.15), thickness=0.14, mat_idx=2)
    for py in (-1.65, 1.65):
        add_cylinder_between(bm, (2.35, py, 0.2), (2.35, py, 2.2), 0.09, 0.08, segs=8, mat_idx=0)
    finalize_and_export("SM_POI_HunterCabin", bm, mats, uv_scale=0.55)


def build_poi_mine_entrance():
    clear_scene()
    m_stone = get_mat("StoneMasonry", (0.30, 0.30, 0.29, 1.0), 0.90)
    m_timber = get_mat("WeatheredTimber", (0.25, 0.17, 0.11, 1.0), 0.88)
    m_iron = get_mat("ForgedIron", (0.18, 0.15, 0.13, 1.0), 0.55, metallic=0.75)
    mats = [m_stone, m_timber, m_iron]
    bm = bmesh.new()
    # Rock mound surround & dark collapsed adit backing
    add_ellipsoid(bm, (-1.6, 0.0, 1.8), (2.6, 3.6, 2.4), mat_idx=0)
    add_box(bm, (-0.5, 0.0, 1.25), (1.8, 2.1, 2.5), mat_idx=2)
    # 3 Heavy timber mine-set portals
    for px in (-0.2, 0.85, 1.85):
        for py in (-1.15, 1.15):
            add_box(bm, (px, py, 1.25), (0.26, 0.26, 2.7), mat_idx=1, bevel_width=0.02)
        add_box(bm, (px, 0.0, 2.55), (0.30, 2.75, 0.28), mat_idx=1, bevel_width=0.02)
        add_beam_between(bm, (px, -1.05, 1.85), (px, -0.45, 2.45), 0.16, 0.16, mat_idx=1)
        add_beam_between(bm, (px, 1.05, 1.85), (px, 0.45, 2.45), 0.16, 0.16, mat_idx=1)
    # Iron ore cart rails emerging out +X
    for ry in (-0.42, 0.42):
        add_box(bm, (2.2, ry, 0.08), (5.5, 0.06, 0.08), mat_idx=2)
    for tx in range(7):
        add_box(bm, (0.0 + tx * 0.78, 0.0, 0.03), (0.14, 1.25, 0.06), mat_idx=1)
    finalize_and_export("SM_POI_MineEntrance", bm, mats, uv_scale=0.55)


def build_poi_downed_pylon():
    clear_scene()
    m_rust = get_mat("RustedSteel", (0.30, 0.20, 0.15, 1.0), 0.72, metallic=0.65)
    m_conc = get_mat("ConcreteBunker", (0.40, 0.41, 0.39, 1.0), 0.90)
    mats = [m_rust, m_conc]
    bm = bmesh.new()
    # Concrete snapped base footing
    for fx in (-1.4, 1.4):
        for fy in (-1.4, 1.4):
            add_box(bm, (fx, fy, 0.15), (0.65, 0.65, 0.8), mat_idx=1, bevel_width=0.03)
    # Fallen tapered steel lattice tower tipped at ~18 deg along +X
    for sy in (-1, 1):
        for sz in (-1, 1):
            p0 = (0.0, sy * 1.15, 0.4 + (sz + 1) * 0.7)
            p1 = (12.5, sy * 0.42, 2.2 + (sz + 1) * 0.32)
            add_beam_between(bm, p0, p1, 0.09, 0.09, mat_idx=0)
    for sec in range(6):
        t = sec / 5.0
        cx = 12.0 * t
        cz = 1.1 + 1.4 * t
        hy = 1.15 * (1.0 - 0.6 * t)
        add_beam_between(bm, (cx, -hy, cz - 0.6), (cx + 1.6, hy, cz + 0.5), 0.05, 0.05, mat_idx=0)
        add_beam_between(bm, (cx, hy, cz - 0.6), (cx + 1.6, -hy, cz + 0.5), 0.05, 0.05, mat_idx=0)
    # Crossarms
    add_box(bm, (9.8, 0.0, 2.4), (0.28, 5.2, 0.24), mat_idx=0)
    add_box(bm, (12.2, 0.0, 2.8), (0.24, 3.8, 0.20), mat_idx=0)
    finalize_and_export("SM_POI_DownedPylon", bm, mats, uv_scale=0.50)


def build_poi_heli_wreck():
    clear_scene()
    m_olive = get_mat("MossyStone", (0.22, 0.25, 0.19, 1.0), 0.62, metallic=0.35)
    m_steel = get_mat("ForgedIron", (0.14, 0.15, 0.16, 1.0), 0.44, metallic=0.82)
    m_rust = get_mat("RustedSteel", (0.34, 0.22, 0.16, 1.0), 0.70, metallic=0.55)
    mats = [m_olive, m_steel, m_rust]
    bm = bmesh.new()
    # Cantilevered wrecked cabin & nose fuselage
    add_ellipsoid(bm, (0.4, 0.0, 1.05), (2.25, 1.18, 1.02), rot_euler=(0.12, -0.10, 0.0), mat_idx=0)
    add_box(bm, (0.8, 0.0, 0.92), (1.8, 1.75, 0.95), rot_euler=(0.12, -0.10, 0.0), mat_idx=2, bevel_width=0.12)
    # Snapped tailboom
    add_cylinder_between(bm, (-1.4, 0.0, 1.35), (-5.2, 0.35, 1.85), 0.42, 0.18, segs=12, mat_idx=0)
    add_box(bm, (-5.1, 0.35, 2.35), (0.55, 0.12, 1.15), rot_euler=(0.2, -0.25, 0.0), mat_idx=2)
    # Landing skids
    for sy in (-1.05, 1.05):
        add_cylinder_between(bm, (-0.8, sy, 0.10), (2.1, sy, 0.08), 0.06, 0.06, segs=8, mat_idx=1)
        add_beam_between(bm, (-0.3, sy, 0.12), (-0.1, sy * 0.75, 0.72), 0.05, 0.05, mat_idx=1)
        add_beam_between(bm, (1.3, sy, 0.10), (1.1, sy * 0.75, 0.72), 0.05, 0.05, mat_idx=1)
    # Bent 4-blade main rotor hub
    add_cylinder_between(bm, (0.2, 0.0, 1.85), (0.2, 0.0, 2.35), 0.16, 0.14, segs=10, mat_idx=1)
    for k in range(4):
        ang = k * (math.pi * 0.5) + 0.3
        droop = -0.35 if (k % 2 == 0) else 0.12
        ex = 0.2 + math.cos(ang) * 3.4
        ey = math.sin(ang) * 3.4
        add_beam_between(bm, (0.2, 0.0, 2.30), (ex, ey, 2.30 + droop), 0.18, 0.03, mat_idx=1)
    finalize_and_export("SM_POI_HeliWreck", bm, mats, uv_scale=0.55)


def build_poi_bone_altar():
    clear_scene()
    m_stone = get_mat("StoneMasonry", (0.28, 0.27, 0.26, 1.0), 0.90)
    m_bone = get_mat("AntlerBone", (0.78, 0.74, 0.64, 1.0), 0.72)
    m_bark = get_mat("BarkThatch", (0.22, 0.15, 0.10, 1.0), 0.88)
    mats = [m_stone, m_bone, m_bark]
    bm = bmesh.new()
    # Cairn stone pedestal
    add_cylinder_between(bm, (0.0, 0.0, -0.08), (0.0, 0.0, 0.78), 0.88, 0.62, segs=10, mat_idx=0, smooth=False)
    add_cylinder_between(bm, (0.0, 0.0, 0.78), (0.0, 0.0, 1.25), 0.52, 0.36, segs=8, mat_idx=0, smooth=False)
    # Central lashed timber totem & stag antler crown
    add_cylinder_between(bm, (0.0, 0.0, 0.9), (0.0, 0.0, 2.65), 0.09, 0.07, segs=10, mat_idx=2)
    add_beam_between(bm, (0.0, -0.95, 2.05), (0.0, 0.95, 2.05), 0.08, 0.08, mat_idx=2)
    add_ellipsoid(bm, (0.14, 0.0, 2.32), (0.22, 0.15, 0.16), mat_idx=1)
    for sy in (-1, 1):
        add_cylinder_between(bm, (0.12, sy * 0.10, 2.40), (0.02, sy * 0.55, 2.95), 0.032, 0.012, segs=8, mat_idx=1)
        add_cylinder_between(bm, (0.06, sy * 0.32, 2.68), (0.28, sy * 0.42, 3.05), 0.022, 0.008, segs=8, mat_idx=1)
    finalize_and_export("SM_POI_BoneAltar", bm, mats, uv_scale=1.1)


def build_poi_radio_console():
    clear_scene()
    m_steel = get_mat("ForgedIron", (0.16, 0.18, 0.17, 1.0), 0.45, metallic=0.80)
    m_amber = get_mat("EmissiveEmber", (0.25, 0.95, 0.52, 1.0), 0.35, emission=(0.25, 0.95, 0.52))
    m_timber = get_mat("WeatheredTimber", (0.28, 0.20, 0.13, 1.0), 0.82)
    mats = [m_steel, m_amber, m_timber]
    bm = bmesh.new()
    # Desk table base
    add_box(bm, (0.0, 0.0, 0.72), (0.68, 1.25, 0.08), mat_idx=2, bevel_width=0.01)
    for lx in (-0.28, 0.28):
        for ly in (-0.54, 0.54):
            add_box(bm, (lx, ly, 0.35), (0.08, 0.08, 0.72), mat_idx=2)
    # VHF field transceiver box & glowing frequency dial
    add_box(bm, (0.0, 0.0, 0.96), (0.42, 0.68, 0.42), mat_idx=0, bevel_width=0.02)
    add_box(bm, (0.22, -0.14, 1.02), (0.03, 0.26, 0.14), mat_idx=1)
    # Tall whip antenna mast
    add_cylinder_between(bm, (-0.12, 0.24, 1.15), (-0.12, 0.24, 2.85), 0.022, 0.006, segs=8, mat_idx=0)
    finalize_and_export("SM_POI_RadioConsole", bm, mats, uv_scale=1.4)


# ---------------------------------------------------------------------------
# Entry Point
# ---------------------------------------------------------------------------

def main():
    builders = [
        build_watchtower,
        build_cryovault_bunker,
        build_leanto_shelter,
        build_bloomery_smelter,
        build_stone_forge,
        build_clay_kiln,
        build_rain_collector,
        build_log_cabin_foundation,
        build_log_cabin_wall,
        build_log_cabin_window,
        build_log_cabin_doorway,
        build_log_cabin_roof,
        build_wildlife_deer,
        build_wildlife_wolf,
        build_wildlife_rabbit,
        build_deer_articulated,
        build_wolf_articulated,
        build_rabbit_articulated,
        build_weapon_bow,
        build_weapon_arrow,
        build_weapon_spear,
        build_campfire_roast_rack,
        build_roast_meat,
        build_water_canteen,
        build_bandage_roll,
        build_wood_chip_and_log,
        build_poi_hunter_cabin,
        build_poi_mine_entrance,
        build_poi_downed_pylon,
        build_poi_heli_wreck,
        build_poi_bone_altar,
        build_poi_radio_console,
    ]
    for fn in builders:
        fn()
    print(f"[DONE] Exported {len(builders)} custom Blender assets to {OUT_DIR}")


if __name__ == "__main__":
    main()

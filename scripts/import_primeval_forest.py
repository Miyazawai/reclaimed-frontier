"""Primeval forest + AAA UI import pass (run inside the AssetBuilder project).

UnrealEditor-Cmd.exe D:\\ReclaimedFrontier\\.scratch\\AssetBuilder\\ReclaimedFrontier.uproject
    -run=pythonscript -script="D:\\ReclaimedFrontier\\scripts\\import_primeval_forest.py"

What it does
1. Imports every not-yet-imported Poly Haven glTF under RawAssets/Meshes.
2. Imports the separate *_alpha opacity maps (Poly Haven glTF leaf diffuse maps are
   JPG without alpha - this is why leaves rendered as bare twigs / solid cards).
3. Imports the generated UI + VFX textures into /Game/Assets/UI and /Game/Assets/Textures.
4. Builds two-sided-foliage leaf masters (masked + solid), points every leaf slot at a
   per-slot instance with diffuse/normal/alpha, and enables Nanite with area preservation.
5. Rebuilds M_FlameEmissive around the soft-edged flame texture.
6. Dumps a mesh catalog (bounds + nanite + slot info) for world-building.
"""
import json
import os

import unreal

RAW = r"D:\ReclaimedFrontier\.scratch\RawAssets"
CATALOG_OUT = r"D:\ReclaimedFrontier\.scratch\AssetBuilder\mesh_catalog.json"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
MAT_DIR = "/Game/Assets/Materials"

# Vegetation asset ids whose leaf / blade slots get the two-sided foliage treatment.
FOLIAGE_MIDS = {
    "fir_tree_01", "fir_sapling", "fir_sapling_medium", "pine_tree_01", "pine_sapling_medium",
    "pine_sapling_small", "island_tree_01", "island_tree_02", "tree_small_02", "jacaranda_tree",
    "shrub_01", "shrub_02", "shrub_03", "shrub_04", "shrub_sorrel_01", "fern_02", "grass_medium_01",
    "grass_medium_02", "grass_bermuda_01", "nettle_plant", "moss_01", "calathea_orbifolia_01",
    "anthurium_botany_01", "weed_plant_02", "celandine_01", "dandelion_01", "periwinkle_plant",
}
PROP_MIDS = {
    "boulder_01", "coast_land_rocks_02", "coast_rocks_01", "rock_moss_set_01", "rock_moss_set_02",
    "rock_07", "rock_09", "tree_stump_01", "tree_stump_02", "pine_roots",
    "root_cluster_01", "root_cluster_02", "dead_tree_trunk", "dead_tree_trunk_02",
    "dry_branches_medium_01", "rock_face_01", "rock_face_02",
}
WOOD_HINTS = ("bark", "trunk", "branch", "stem_wood", "dead")
NANITE_TREE_MIDS = {
    "fir_tree_01", "fir_sapling", "fir_sapling_medium",
    "pine_tree_01", "pine_sapling_medium", "pine_sapling_small",
    "island_tree_01", "island_tree_02", "jacaranda_tree", "tree_small_02",
}


def log(msg):
    unreal.log(f"[RF_PRIMEVAL] {msg}")


def import_files(pairs, dest):
    tasks = []
    for src in pairs:
        t = unreal.AssetImportTask()
        t.filename = src
        t.destination_path = dest
        t.automated = True
        t.save = True
        t.replace_existing = True
        tasks.append(t)
    if tasks:
        asset_tools.import_asset_tasks(tasks)


# ---------------------------------------------------------------------------
def import_meshes():
    root = os.path.join(RAW, "Meshes")
    todo = []
    for mid in sorted(os.listdir(root)):
        mpath = os.path.join(root, mid)
        if not os.path.isdir(mpath):
            continue
        gltfs = [f for f in os.listdir(mpath) if f.lower().endswith((".gltf", ".glb"))]
        if not gltfs:
            continue
        dest = f"/Game/Assets/Meshes/{mid}"
        if any(isinstance(eal.load_asset(a), unreal.StaticMesh) for a in eal.list_assets(dest, recursive=True)):
            continue
        todo.append((mid, os.path.join(mpath, gltfs[0]), dest))
    for mid, src, dest in todo:
        import_files([src], dest)
        log(f"Imported mesh {mid}")


def fix_mesh_normals():
    fixed = 0
    for a in sorted(eal.list_assets("/Game/Assets/Meshes", recursive=True)):
        if "nor" not in a.lower():
            continue
        obj = eal.load_asset(a)
        if isinstance(obj, unreal.Texture2D):
            if not obj.get_editor_property("flip_green_channel") or obj.get_editor_property("srgb"):
                obj.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                obj.set_editor_property("srgb", False)
                obj.set_editor_property("flip_green_channel", True)
                eal.save_asset(a, only_if_is_dirty=False)
                fixed += 1
    log(f"Normalized {fixed} mesh normal maps (TC_NORMALMAP + FlipGreen)")


def import_alpha_maps():
    root = os.path.join(RAW, "Meshes")
    for mid in sorted(os.listdir(root)):
        adir = os.path.join(root, mid, "alpha")
        if not os.path.isdir(adir):
            continue
        dest = f"/Game/Assets/Meshes/{mid}/Alpha"
        files = [os.path.join(adir, f) for f in sorted(os.listdir(adir)) if f.lower().endswith((".png", ".jpg"))]
        new = [f for f in files if not eal.does_asset_exist(f"{dest}/{os.path.splitext(os.path.basename(f))[0]}")]
        import_files(new, dest)
        for f in files:
            p = f"{dest}/{os.path.splitext(os.path.basename(f))[0]}"
            tex = eal.load_asset(p)
            if tex:
                tex.set_editor_property("srgb", False)
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
                tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
                eal.save_asset(p, only_if_is_dirty=False)
        log(f"Alpha maps ready for {mid}: {len(files)}")


def import_ui_and_vfx():
    src_dir = os.path.join(RAW, "UI_And_VFX")
    ui, water, vfx = [], [], []
    for f in sorted(os.listdir(src_dir)):
        if not f.lower().endswith(".png"):
            continue
        full = os.path.join(src_dir, f)
        if f.startswith("T_UI_"):
            ui.append(full)
        elif f.startswith("T_WaterRipple"):
            water.append(full)
        else:
            vfx.append(full)
    import_files(ui, "/Game/Assets/UI")
    import_files(water, "/Game/Assets/Textures/water_ripple")
    import_files(vfx, "/Game/Assets/Textures/VFX")
    for f in ui:
        p = f"/Game/Assets/UI/{os.path.splitext(os.path.basename(f))[0]}"
        tex = eal.load_asset(p)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("srgb", True)
        eal.save_asset(p, only_if_is_dirty=False)
    for f in water:
        p = f"/Game/Assets/Textures/water_ripple/{os.path.splitext(os.path.basename(f))[0]}"
        tex = eal.load_asset(p)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
        eal.save_asset(p, only_if_is_dirty=False)
    for f in vfx:
        p = f"/Game/Assets/Textures/VFX/{os.path.splitext(os.path.basename(f))[0]}"
        tex = eal.load_asset(p)
        tex.set_editor_property("srgb", True)
        eal.save_asset(p, only_if_is_dirty=False)
    log(f"UI textures: {len(ui)}, water: {len(water)}, vfx: {len(vfx)}")


# ---------------------------------------------------------------------------
def fresh_material(name):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew()), path


def any_texture(substr):
    for a in sorted(eal.list_assets("/Game/Assets/Meshes", recursive=True)):
        if substr in a.lower():
            obj = eal.load_asset(a)
            if isinstance(obj, unreal.Texture2D):
                return obj
    return None


def build_leaf_master(name, masked):
    mat, path = fresh_material(name)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED if masked else unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_static_lighting", True)
    try:
        mat.set_editor_property("used_with_nanite", True)
    except Exception:
        pass
    if masked:
        mat.set_editor_property("opacity_mask_clip_value", 0.22)
        try:
            mat.set_editor_property("dithered_lod_transition", True)
        except Exception:
            pass

    diff = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, -300)
    diff.set_editor_property("parameter_name", "DiffTex")
    diff.set_editor_property("texture", any_texture("fern_02_diff"))
    norm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
    norm.set_editor_property("parameter_name", "NormTex")
    norm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    norm.set_editor_property("texture", any_texture("fern_02_nor"))

    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, -520)
    tint.set_editor_property("parameter_name", "TintColor")
    tint.set_editor_property("default_value", unreal.LinearColor(0.76, 0.94, 0.62, 1.0))
    col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, -360)
    mel.connect_material_expressions(diff, "RGB", col, "A")
    mel.connect_material_expressions(tint, "RGB", col, "B")

    # Subsurface: light passing through leaves picks up a warm emerald-gold glow.
    sss_tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, -700)
    sss_tint.set_editor_property("parameter_name", "SubsurfaceTint")
    sss_tint.set_editor_property("default_value", unreal.LinearColor(0.45, 0.68, 0.22, 1.0))
    sss = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, -620)
    mel.connect_material_expressions(diff, "RGB", sss, "A")
    mel.connect_material_expressions(sss_tint, "RGB", sss, "B")

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -380, 200)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.62)
    spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 300)
    spec.set_editor_property("r", 0.35)

    mel.connect_material_property(col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(norm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(sss, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    if masked:
        alpha = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 300)
        alpha.set_editor_property("parameter_name", "AlphaTex")
        alpha.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        default_alpha = None
        for a in sorted(eal.list_assets("/Game/Assets/Meshes", recursive=True)):
            if "/alpha/" in a.lower():
                default_alpha = eal.load_asset(a)
                break
        alpha.set_editor_property("texture", default_alpha)
        # Older imports carry opacity in DiffTex.A ("*_diff-*_alpha"), new ones in a separate map.
        use_da = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 420)
        use_da.set_editor_property("parameter_name", "UseDiffuseAlpha")
        use_da.set_editor_property("default_value", 0.0)
        pick = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -380, 380)
        mel.connect_material_expressions(alpha, "R", pick, "A")
        mel.connect_material_expressions(diff, "A", pick, "B")
        mel.connect_material_expressions(use_da, "", pick, "Alpha")
        mel.connect_material_property(pick, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    log(f"Built {name}")
    return mat


def norm_name(name):
    n = name.lower()
    if n.endswith("_2k"):
        n = n[:-3]
    while n and n[-1].isdigit() and not n.endswith("_01") and not n.endswith("_02"):
        n = n[:-1]
    return n.replace("_2k", "")


def mesh_textures(mid):
    """normalized name -> Texture2D for everything under the mesh folder."""
    out = {}
    for a in sorted(eal.list_assets(f"/Game/Assets/Meshes/{mid}", recursive=True)):
        obj = eal.load_asset(a)
        if isinstance(obj, unreal.Texture2D):
            out.setdefault(norm_name(a.split("/")[-1].split(".")[0]), obj)
    return out


def find_tex(texs, mid, part, role):
    """Returns (texture, diffuse_has_alpha)."""
    stem = f"{mid}_{part}" if part else mid
    if role == "diff":
        combined = [k for k in texs if k.startswith(stem + "_diff-")]
        if combined:
            return texs[combined[0]], True
        return texs.get(stem + "_diff"), False
    if role == "nor":
        return texs.get(stem + "_nor_gl") or texs.get(stem + "_nor_dx"), False
    if role == "alpha":
        return texs.get(stem + "_alpha"), False
    return None, False


def alpha_parts_of(texs, mid):
    parts = set()
    for k in texs:
        if not k.startswith(mid):
            continue
        if "_diff-" in k:
            parts.add(k[len(mid):k.index("_diff-")].strip("_"))
        elif k.endswith("_alpha"):
            parts.add(k[len(mid):-len("_alpha")].strip("_"))
    return sorted(parts, key=len, reverse=True)


def configure_foliage_nanite(sm, mid, has_alpha_cards):
    ns = sm.get_editor_property("nanite_settings")
    tris = 0
    try:
        tris = sm.get_num_triangles(0)
    except Exception:
        pass
    # Keep Nanite ON + shape_preservation=PRESERVE_AREA (UE 5.8 renamed property) on hero trees & solid flora;
    # keep lightweight alpha-card ground plants (<15k tris) on hardware rasterizer for crisp cutouts.
    use_nanite = (mid in NANITE_TREE_MIDS) or (not has_alpha_cards)
    ns.set_editor_property("enabled", use_nanite)
    ns.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
    sm.set_editor_property("nanite_settings", ns)
    verified = ns.get_editor_property("shape_preservation")
    return use_nanite, verified, tris


def repair_foliage(leaf_masked, leaf_solid):
    report = []
    for mid in sorted(FOLIAGE_MIDS):
        folder = f"/Game/Assets/Meshes/{mid}"
        if not eal.does_directory_exist(folder):
            continue
        texs = mesh_textures(mid)
        alpha_parts = alpha_parts_of(texs, mid)
        meshes = [a for a in eal.list_assets(folder, recursive=True) if isinstance(eal.load_asset(a), unreal.StaticMesh)]
        for mpath in meshes:
            sm = eal.load_asset(mpath)
            mats = sm.get_editor_property("static_materials")
            mesh_has_masked = False
            for idx, smat in enumerate(mats):
                slot_name = str(smat.get_editor_property("material_slot_name")).lower()
                mi_old = smat.get_editor_property("material_interface")
                label = slot_name + " " + (mi_old.get_name().lower() if mi_old else "")
                # which material part does this slot belong to?
                part = None
                for p in sorted(alpha_parts, key=len, reverse=True):
                    if p and p in label:
                        part = p
                        break
                if part is None and "" in alpha_parts and not any(h in label for h in WOOD_HINTS):
                    part = ""
                is_wood = any(h in label for h in WOOD_HINTS) and part is None
                if is_wood and mi_old is not None:
                    continue
                if part is None:
                    # derive part from slot name for solid foliage textures
                    guess = slot_name[len(mid):].strip("_") if slot_name.startswith(mid) else ""
                    part = guess if find_tex(texs, mid, guess, "diff")[0] else ""
                diff, diff_alpha = find_tex(texs, mid, part, "diff")
                nor, _ = find_tex(texs, mid, part, "nor")
                alpha, _ = find_tex(texs, mid, part, "alpha")
                if diff is None:
                    report.append(f"{mpath}[{idx}] no diffuse for part '{part}' - left as is")
                    continue
                is_masked = bool(alpha) or diff_alpha
                if is_masked:
                    mesh_has_masked = True
                parent = leaf_masked if is_masked else leaf_solid
                mi_name = f"MI_Leaf_{mid}_{sm.get_name()}_{idx}"
                mi_path = f"{MAT_DIR}/Foliage/{mi_name}"
                if eal.does_asset_exist(mi_path):
                    mi = eal.load_asset(mi_path)
                else:
                    mi = asset_tools.create_asset(mi_name, f"{MAT_DIR}/Foliage", unreal.MaterialInstanceConstant,
                                                  unreal.MaterialInstanceConstantFactoryNew())
                mi.set_editor_property("parent", parent)
                mel.set_material_instance_texture_parameter_value(mi, "DiffTex", diff)
                if nor:
                    mel.set_material_instance_texture_parameter_value(mi, "NormTex", nor)
                if alpha:
                    mel.set_material_instance_texture_parameter_value(mi, "AlphaTex", alpha)
                    mel.set_material_instance_scalar_parameter_value(mi, "UseDiffuseAlpha", 0.0)
                elif diff_alpha:
                    mel.set_material_instance_scalar_parameter_value(mi, "UseDiffuseAlpha", 1.0)
                if mid.startswith(("grass", "moss")):
                    mel.set_material_instance_vector_parameter_value(mi, "TintColor", unreal.LinearColor(0.66, 0.78, 0.48, 1))
                mel.update_material_instance(mi)
                eal.save_asset(mi_path, only_if_is_dirty=False)
                sm.set_material(idx, mi)
                report.append(f"{mpath}[{idx}] '{slot_name}' -> {'MASKED' if is_masked else 'SOLID'} part='{part}' sepAlpha={bool(alpha)}")
            used_nanite, shape_pres, tris = configure_foliage_nanite(sm, mid, mesh_has_masked)
            report.append(f"  nanite={used_nanite} shape={shape_pres} tris={tris} on {mpath}")
            eal.save_asset(mpath, only_if_is_dirty=False)
    for r in report:
        log(r)


def build_instanced_prop_master():
    mat, path = fresh_material("M_Prop_Instanced")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_static_lighting", True)
    mat.set_editor_property("used_with_nanite", True)

    diff = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, -200)
    diff.set_editor_property("parameter_name", "DiffTex")
    diff.set_editor_property("texture", any_texture("boulder_01_diff") or any_texture("fern_02_diff"))
    norm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -600, 100)
    norm.set_editor_property("parameter_name", "NormTex")
    norm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    norm.set_editor_property("texture", any_texture("boulder_01_nor") or any_texture("fern_02_nor"))
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -320, 260)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.80)

    mel.connect_material_property(diff, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(norm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    log("Built M_Prop_Instanced (InstancedStaticMeshes + Nanite)")
    return mat


def repair_instanced_props(prop_master):
    patched = 0
    for mid in sorted(FOLIAGE_MIDS | PROP_MIDS):
        folder = f"/Game/Assets/Meshes/{mid}"
        if not eal.does_directory_exist(folder):
            continue
        texs = mesh_textures(mid)
        meshes = [a for a in eal.list_assets(folder, recursive=True) if isinstance(eal.load_asset(a), unreal.StaticMesh)]
        for mpath in meshes:
            sm = eal.load_asset(mpath)
            mats = sm.get_editor_property("static_materials")
            dirty = False
            for idx, smat in enumerate(mats):
                mi_old = smat.get_editor_property("material_interface")
                if not mi_old:
                    continue
                if isinstance(mi_old, unreal.MaterialInstance):
                    par = mi_old.get_editor_property("parent")
                    if par and par.get_name().startswith(("M_Leaf_", "M_Prop_Instanced")):
                        continue
                slot_name = str(smat.get_editor_property("material_slot_name")).lower()
                diff = None
                nor = None
                if isinstance(mi_old, unreal.MaterialInstance):
                    try:
                        for tp in mi_old.get_editor_property("texture_parameter_values"):
                            pname = str(tp.get_editor_property("parameter_info").get_editor_property("name")).lower()
                            pval = tp.get_editor_property("parameter_value")
                            if not pval:
                                continue
                            if ("base" in pname or "diff" in pname or "albedo" in pname) and diff is None:
                                diff = pval
                            elif "norm" in pname and nor is None:
                                nor = pval
                    except Exception:
                        pass
                if diff is None:
                    guess = slot_name[len(mid):].strip("_") if slot_name.startswith(mid) else ""
                    diff, _ = find_tex(texs, mid, guess, "diff")
                    if nor is None:
                        nor, _ = find_tex(texs, mid, guess, "nor")
                if diff is None:
                    diff, _ = find_tex(texs, mid, "", "diff")
                if diff is None:
                    for k, v in texs.items():
                        if ("_diff" in k or "diff_" in k) and "twig" not in k and "leav" not in k and "-alpha" not in k:
                            diff = v
                            break
                if nor is None:
                    nor, _ = find_tex(texs, mid, "", "nor")
                if nor is None:
                    for k, v in texs.items():
                        if "_nor" in k and "twig" not in k and "leav" not in k:
                            nor = v
                            break
                if diff is None:
                    continue

                mi_name = f"MI_Prop_{mid}_{sm.get_name()}_{idx}"
                mi_path = f"{MAT_DIR}/Props/{mi_name}"
                if eal.does_asset_exist(mi_path):
                    mi = eal.load_asset(mi_path)
                else:
                    mi = asset_tools.create_asset(mi_name, f"{MAT_DIR}/Props", unreal.MaterialInstanceConstant,
                                                  unreal.MaterialInstanceConstantFactoryNew())
                mi.set_editor_property("parent", prop_master)
                mel.set_material_instance_texture_parameter_value(mi, "DiffTex", diff)
                if nor:
                    mel.set_material_instance_texture_parameter_value(mi, "NormTex", nor)
                mel.update_material_instance(mi)
                eal.save_asset(mi_path, only_if_is_dirty=False)
                sm.set_material(idx, mi)
                dirty = True
                patched += 1
            if dirty:
                eal.save_asset(mpath, only_if_is_dirty=False)
    log(f"Patched {patched} instanced bark/rock/prop slots onto M_Prop_Instanced")


def build_flame_material():
    mat, path = fresh_material("M_FlameEmissive")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    tex = eal.load_asset("/Game/Assets/Textures/VFX/T_FireFlame_RGBA")
    tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    # small UV wobble from a panning sine so the flame licks upward
    tm = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -900, 200)
    spd = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -720, 200)
    c7 = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 300)
    c7.set_editor_property("r", 7.0)
    mel.connect_material_expressions(tm, "", spd, "A")
    mel.connect_material_expressions(c7, "", spd, "B")
    sn = mel.create_material_expression(mat, unreal.MaterialExpressionSine, -560, 200)
    mel.connect_material_expressions(spd, "", sn, "")
    amp = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -420, 200)
    c_amp = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -560, 300)
    c_amp.set_editor_property("r", 0.025)
    mel.connect_material_expressions(sn, "", amp, "A")
    mel.connect_material_expressions(c_amp, "", amp, "B")
    uv = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -300, 0)
    mel.connect_material_expressions(tc, "", uv, "A")
    mel.connect_material_expressions(amp, "", uv, "B")
    s = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -150, 0)
    s.set_editor_property("texture", tex)
    mel.connect_material_expressions(uv, "", s, "UVs")
    premul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 60, 0)
    mel.connect_material_expressions(s, "RGB", premul, "A")
    mel.connect_material_expressions(s, "A", premul, "B")
    inten = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, 60, 150)
    inten.set_editor_property("r", 9.0)
    out = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 240, 0)
    mel.connect_material_expressions(premul, "", out, "A")
    mel.connect_material_expressions(inten, "", out, "B")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    log("Built M_FlameEmissive (soft additive flame)")


def dump_catalog():
    catalog = {}
    for a in sorted(eal.list_assets("/Game/Assets/Meshes", recursive=True)):
        obj = eal.load_asset(a)
        if not isinstance(obj, unreal.StaticMesh):
            continue
        b = obj.get_bounds()
        ns = obj.get_editor_property("nanite_settings")
        tris = 0
        try:
            tris = obj.get_num_triangles(0)
        except Exception:
            pass
        catalog[a.split(".")[0]] = {
            "origin": [round(b.origin.x, 1), round(b.origin.y, 1), round(b.origin.z, 1)],
            "extent": [round(b.box_extent.x, 1), round(b.box_extent.y, 1), round(b.box_extent.z, 1)],
            "tris": int(tris),
            "nanite": bool(ns.get_editor_property("enabled")),
            "slots": [str(m.get_editor_property("material_slot_name")) for m in obj.get_editor_property("static_materials")],
        }
    with open(CATALOG_OUT, "w", encoding="utf-8") as f:
        json.dump(catalog, f, indent=1)
    log(f"Catalog: {len(catalog)} meshes -> {CATALOG_OUT}")


def main():
    import_meshes()
    fix_mesh_normals()
    import_alpha_maps()
    import_ui_and_vfx()
    leaf_masked = build_leaf_master("M_Leaf_Masked", True)
    leaf_solid = build_leaf_master("M_Leaf_Solid", False)
    repair_foliage(leaf_masked, leaf_solid)
    prop_master = build_instanced_prop_master()
    repair_instanced_props(prop_master)
    build_flame_material()
    eal.save_directory("/Game/Assets", only_if_is_dirty=True, recursive=True)
    dump_catalog()
    log("RF_PRIMEVAL_COMPLETE")


if __name__ == "__main__":
    main()

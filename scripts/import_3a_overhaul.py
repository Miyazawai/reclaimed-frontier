import glob
import json
import os
import unreal

RAW_ROOT = r"D:\ReclaimedFrontier\.scratch\RawAssets"
CATALOG_OUT = r"D:\ReclaimedFrontier\.scratch\AssetBuilder\mesh_catalog.json"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

NEW_TEXTURES = ["leafy_grass", "forest_floor", "leaves_forest_ground", "mossy_rock", "clean_pebbles"]

FOLIAGE_MASKED_HINTS = ("fern_02", "island_tree", "tree_small", "shrub", "nettle", "grass_bermuda", "grass_medium_02")


def log(msg):
    unreal.log(f"[RF_3A_IMPORT] {msg}")


def has_png_textures(mid):
    gpath = os.path.join(RAW_ROOT, "Meshes", mid, f"{mid}.gltf")
    if not os.path.exists(gpath):
        return False
    try:
        with open(gpath, "r", encoding="utf-8") as f:
            d = json.load(f)
        for img in d.get("images", []):
            if img.get("uri", "").lower().endswith(".png"):
                return True
    except Exception:
        pass
    return False


def import_new_textures():
    for tid in NEW_TEXTURES:
        folder = os.path.join(RAW_ROOT, "Textures", tid)
        if not os.path.isdir(folder):
            continue
        dest_pkg = f"/Game/Assets/Textures/{tid}"
        tasks = []
        file_roles = []
        for fname in sorted(os.listdir(folder)):
            if not fname.lower().endswith((".jpg", ".png")):
                continue
            low = fname.lower()
            asset_name = os.path.splitext(fname)[0]
            obj_path = f"{dest_pkg}/{asset_name}"
            if eal.does_asset_exist(obj_path):
                continue
            t = unreal.AssetImportTask()
            t.filename = os.path.join(folder, fname)
            t.destination_path = dest_pkg
            t.automated = True
            t.save = True
            t.replace_existing = True
            tasks.append(t)
            role = "norm" if "nor" in low else ("arm" if "arm" in low else ("rough" if "rough" in low else "diff"))
            file_roles.append((role, obj_path))
        if tasks:
            asset_tools.import_asset_tasks(tasks)
            for role, obj_path in file_roles:
                tex = eal.load_asset(obj_path)
                if tex:
                    if role == "norm":
                        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                        tex.set_editor_property("srgb", False)
                        tex.set_editor_property("flip_green_channel", True)
                    elif role in ("arm", "rough"):
                        tex.set_editor_property("srgb", False)
                    eal.save_asset(obj_path, only_if_is_dirty=False)
        log(f"Texture set ready: {tid}")


def import_new_meshes():
    meshes_dir = os.path.join(RAW_ROOT, "Meshes")
    tasks = []
    imported_mids = []
    for mid in sorted(os.listdir(meshes_dir)):
        mpath = os.path.join(meshes_dir, mid)
        if not os.path.isdir(mpath):
            continue
        gltfs = [f for f in os.listdir(mpath) if f.lower().endswith((".gltf", ".glb"))]
        if not gltfs:
            continue
        dest_pkg = f"/Game/Assets/Meshes/{mid}"
        existing = [a for a in eal.list_assets(dest_pkg, recursive=True) if isinstance(eal.load_asset(a), unreal.StaticMesh)]
        if existing:
            continue
        t = unreal.AssetImportTask()
        t.filename = os.path.join(mpath, gltfs[0])
        t.destination_path = dest_pkg
        t.automated = True
        t.save = True
        t.replace_existing = True
        tasks.append(t)
        imported_mids.append(mid)

    if tasks:
        log(f"Importing {len(tasks)} new GLTF models via Interchange...")
        # Import in small batches to avoid peak memory spikes
        for i in range(0, len(tasks), 6):
            batch = tasks[i : i + 6]
            batch_names = imported_mids[i : i + 6]
            asset_tools.import_asset_tasks(batch)
            log(f"Imported mesh batch: {batch_names}")

    # Optional CC0 Animal GLBs
    animals_dir = os.path.join(RAW_ROOT, "Animals")
    if os.path.isdir(animals_dir):
        for fname in sorted(os.listdir(animals_dir)):
            if not fname.lower().endswith((".glb", ".gltf")):
                continue
            name = os.path.splitext(fname)[0]
            dest_pkg = f"/Game/Assets/Meshes/Animals/{name}"
            if eal.list_assets(dest_pkg, recursive=True):
                continue
            t = unreal.AssetImportTask()
            t.filename = os.path.join(animals_dir, fname)
            t.destination_path = dest_pkg
            t.automated = True
            t.save = True
            t.replace_existing = True
            asset_tools.import_asset_tasks([t])
            log(f"Imported animal asset: {name}")


def get_opaque_foliage_master():
    path = "/Game/Assets/Materials/M_Foliage_Opaque"
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    mat = asset_tools.create_asset("M_Foliage_Opaque", "/Game/Assets/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_nanite", True)
    tdiff = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, -200)
    tdiff.set_editor_property("parameter_name", "DiffTex")
    tdiff.set_editor_property("texture", pick_tex("leafy_grass", "diff") or pick_tex("aerial_grass_rock", "diff"))
    tnorm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 80)
    tnorm.set_editor_property("parameter_name", "NormTex")
    tnorm.set_editor_property("texture", pick_tex("leafy_grass", "norm") or pick_tex("aerial_grass_rock", "norm"))
    tnorm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    tarm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 340)
    tarm.set_editor_property("parameter_name", "ArmTex")
    tarm.set_editor_property("texture", pick_tex("aerial_grass_rock", "arm"))
    tarm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, -420)
    tint.set_editor_property("parameter_name", "TintColor")
    tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.04, 0.94, 1.0))
    col_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -240)
    mel.connect_material_expressions(tdiff, "RGB", col_mul, "A")
    mel.connect_material_expressions(tint, "RGB", col_mul, "B")
    mel.connect_material_property(col_mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(tnorm, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(tarm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    return mat


def fix_normals_and_foliage_materials():
    # Flip green channel on all imported GL_normal textures under new meshes
    for a in eal.list_assets("/Game/Assets/Meshes", recursive=True):
        if "nor" in a.lower():
            obj = eal.load_asset(a)
            if isinstance(obj, unreal.Texture2D):
                obj.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                obj.set_editor_property("srgb", False)
                obj.set_editor_property("flip_green_channel", True)

    master = get_opaque_foliage_master()
    mesh_assets = sorted([a for a in eal.list_assets("/Game/Assets/Meshes", recursive=True) if isinstance(eal.load_asset(a), unreal.StaticMesh)])

    for mpath in mesh_assets:
        sm = eal.load_asset(mpath)
        parts = mpath.split("/")
        mid = parts[4] if len(parts) > 4 else ""
        uses_png = has_png_textures(mid)

        # Ensure Nanite enabled on solid architecture/rock props, disabled on alpha-card foliage so leaves stay full!
        is_alpha_foliage = uses_png or ("fir_sapling_medium" in mid) or ("grass_" in mid)
        mats = sm.get_editor_property("static_materials")
        changed_mat = False

        for idx, smat in enumerate(mats):
            mat_if = smat.get_editor_property("material_interface")
            if not mat_if:
                continue
            blend = mat_if.get_blend_mode()
            # If GLTF tagged solid .jpg foliage as BLEND_TRANSLUCENT, replace with opaque TwoSided foliage MI
            if blend == unreal.BlendMode.BLEND_TRANSLUCENT and not uses_png:
                mi_name = f"MI_Fix_{mid}_{idx}"
                mi_path = f"/Game/Assets/Materials/{mi_name}"
                if eal.does_asset_exist(mi_path):
                    eal.delete_asset(mi_path)
                mi = asset_tools.create_asset(mi_name, "/Game/Assets/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
                mi.set_editor_property("parent", master)
                # Copy texture params directly from Interchange MI
                try:
                    tparams = mat_if.get_editor_property("texture_parameter_values")
                    for tp in tparams:
                        pname = str(tp.get_editor_property("parameter_info").get_editor_property("name"))
                        pval = tp.get_editor_property("parameter_value")
                        if not pval:
                            continue
                        low_p = pname.lower()
                        if "base" in low_p or "diff" in low_p or "albedo" in low_p:
                            mel.set_material_instance_texture_parameter_value(mi, "DiffTex", pval)
                        elif "norm" in low_p:
                            mel.set_material_instance_texture_parameter_value(mi, "NormTex", pval)
                        elif "rough" in low_p or "arm" in low_p or "metal" in low_p:
                            mel.set_material_instance_texture_parameter_value(mi, "ArmTex", pval)
                except Exception:
                    pass
                mel.set_material_instance_vector_parameter_value(mi, "TintColor", unreal.LinearColor(0.92, 1.05, 0.86, 1.0))
                mel.update_material_instance(mi)
                eal.save_asset(mi_path, only_if_is_dirty=False)
                sm.set_material(idx, mi)
                changed_mat = True
                log(f"Fixed BLEND->OPAQUE slot[{idx}] on {mpath} -> {mi_name}")
            elif blend in (unreal.BlendMode.BLEND_MASKED, unreal.BlendMode.BLEND_TRANSLUCENT):
                is_alpha_foliage = True

        ns = sm.get_editor_property("nanite_settings")
        desired_nanite = not is_alpha_foliage
        if ns.get_editor_property("enabled") != desired_nanite or changed_mat:
            ns.set_editor_property("enabled", desired_nanite)
            sm.set_editor_property("nanite_settings", ns)
            eal.save_asset(mpath, only_if_is_dirty=False)


def pick_tex(tid, role):
    folder = f"/Game/Assets/Textures/{tid}"
    for a in eal.list_assets(folder, recursive=True):
        low = a.lower()
        if role == "diff" and ("diff" in low or "albedo" in low):
            return eal.load_asset(a)
        if role == "norm" and "nor" in low:
            return eal.load_asset(a)
        if role == "arm" and ("arm" in low or "rough" in low):
            return eal.load_asset(a)
    return None


def rebuild_lush_terrain_material():
    mpc = eal.load_asset("/Game/Assets/Materials/MPC_Weather")
    tmat_path = "/Game/Assets/Materials/M_RiverValley_Terrain"
    if eal.does_asset_exist(tmat_path):
        eal.delete_asset(tmat_path)
    tmat = asset_tools.create_asset("M_RiverValley_Terrain", "/Game/Assets/Materials", unreal.Material, unreal.MaterialFactoryNew())

    ttc = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    t_scale = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, 100)
    t_scale.set_editor_property("r", 88.0)
    tuv = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, 20)
    mel.connect_material_expressions(ttc, "", tuv, "A")
    mel.connect_material_expressions(t_scale, "", tuv, "B")

    def sample_layer(tid, y_off):
        sd = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, y_off)
        sd.set_editor_property("texture", pick_tex(tid, "diff"))
        mel.connect_material_expressions(tuv, "", sd, "UVs")
        sn = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, y_off + 200)
        sn.set_editor_property("texture", pick_tex(tid, "norm"))
        sn.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_expressions(tuv, "", sn, "UVs")
        return sd, sn

    g_d, g_n = sample_layer("leafy_grass", -600)
    m_d, m_n = sample_layer("leaves_forest_ground", -150)
    p_d, p_n = sample_layer("clean_pebbles", 300)
    r_d, r_n = sample_layer("mossy_rock", 750)

    # Rich vibrant meadow grass color balance (zero gravel!)
    grass_tint = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -750, -760)
    grass_tint.set_editor_property("constant", unreal.LinearColor(0.76, 0.94, 0.68, 1.0))
    g_tinted = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -520, -640)
    mel.connect_material_expressions(g_d, "RGB", g_tinted, "A")
    mel.connect_material_expressions(grass_tint, "", g_tinted, "B")

    # Gentle low-frequency forest-floor variation (UV * 3.2)
    c_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, -250)
    c_mac.set_editor_property("r", 3.2)
    tuv_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, -250)
    mel.connect_material_expressions(ttc, "", tuv_mac, "A")
    mel.connect_material_expressions(c_mac, "", tuv_mac, "B")
    mac_samp = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, -350)
    mac_samp.set_editor_property("texture", pick_tex("leaves_forest_ground", "diff"))
    mel.connect_material_expressions(tuv_mac, "", mac_samp, "UVs")
    mac_clamp = mel.create_material_expression(tmat, unreal.MaterialExpressionClamp, -520, -350)
    mac_clamp.set_editor_property("min_default", 0.14)
    mac_clamp.set_editor_property("max_default", 0.50)
    mel.connect_material_expressions(mac_samp, "G", mac_clamp, "Input")

    gm_d = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -320, -350)
    mel.connect_material_expressions(g_tinted, "", gm_d, "A")
    mel.connect_material_expressions(m_d, "RGB", gm_d, "B")
    mel.connect_material_expressions(mac_clamp, "", gm_d, "Alpha")

    gm_n = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -320, -150)
    mel.connect_material_expressions(g_n, "RGB", gm_n, "A")
    mel.connect_material_expressions(m_n, "RGB", gm_n, "B")
    mel.connect_material_expressions(mac_clamp, "", gm_n, "Alpha")

    # Creek bed mask (Z < 65cm -> clean_pebbles)
    wp = mel.create_material_expression(tmat, unreal.MaterialExpressionWorldPosition, -950, 450)
    wp_z = mel.create_material_expression(tmat, unreal.MaterialExpressionComponentMask, -760, 450)
    wp_z.set_editor_property("r", False)
    wp_z.set_editor_property("g", False)
    wp_z.set_editor_property("b", True)
    wp_z.set_editor_property("a", False)
    mel.connect_material_expressions(wp, "", wp_z, "")
    c_peb_z = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -760, 560)
    c_peb_z.set_editor_property("r", 65.0)
    p_sub = mel.create_material_expression(tmat, unreal.MaterialExpressionSubtract, -580, 480)
    mel.connect_material_expressions(c_peb_z, "", p_sub, "A")
    mel.connect_material_expressions(wp_z, "", p_sub, "B")
    c_peb_inv = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -580, 600)
    c_peb_inv.set_editor_property("r", 0.012)
    p_mul = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -400, 500)
    mel.connect_material_expressions(p_sub, "", p_mul, "A")
    mel.connect_material_expressions(c_peb_inv, "", p_mul, "B")
    peb_mask = mel.create_material_expression(tmat, unreal.MaterialExpressionClamp, -220, 500)
    mel.connect_material_expressions(p_mul, "", peb_mask, "Input")

    # Steep cliff rock mask (VertexNormalWS.B < 0.85 -> mossy_rock)
    vn = mel.create_material_expression(tmat, unreal.MaterialExpressionVertexNormalWS, -950, 950)
    vn_z = mel.create_material_expression(tmat, unreal.MaterialExpressionComponentMask, -760, 950)
    vn_z.set_editor_property("r", False)
    vn_z.set_editor_property("g", False)
    vn_z.set_editor_property("b", True)
    vn_z.set_editor_property("a", False)
    mel.connect_material_expressions(vn, "", vn_z, "")
    c_slope_hi = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -760, 1060)
    c_slope_hi.set_editor_property("r", 0.85)
    s_sub = mel.create_material_expression(tmat, unreal.MaterialExpressionSubtract, -580, 980)
    mel.connect_material_expressions(c_slope_hi, "", s_sub, "A")
    mel.connect_material_expressions(vn_z, "", s_sub, "B")
    c_slope_gain = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -580, 1100)
    c_slope_gain.set_editor_property("r", 5.5)
    s_mul = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -400, 1000)
    mel.connect_material_expressions(s_sub, "", s_mul, "A")
    mel.connect_material_expressions(c_slope_gain, "", s_mul, "B")
    slope_mask = mel.create_material_expression(tmat, unreal.MaterialExpressionClamp, -220, 1000)
    mel.connect_material_expressions(s_mul, "", slope_mask, "Input")

    gmp_d = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -80, 100)
    mel.connect_material_expressions(gm_d, "", gmp_d, "A")
    mel.connect_material_expressions(p_d, "RGB", gmp_d, "B")
    mel.connect_material_expressions(peb_mask, "", gmp_d, "Alpha")

    gmp_n = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -80, 300)
    mel.connect_material_expressions(gm_n, "", gmp_n, "A")
    mel.connect_material_expressions(p_n, "RGB", gmp_n, "B")
    mel.connect_material_expressions(peb_mask, "", gmp_n, "Alpha")

    final_td = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 160, 200)
    mel.connect_material_expressions(gmp_d, "", final_td, "A")
    mel.connect_material_expressions(r_d, "RGB", final_td, "B")
    mel.connect_material_expressions(slope_mask, "", final_td, "Alpha")

    final_tn = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 160, 420)
    mel.connect_material_expressions(gmp_n, "", final_tn, "A")
    mel.connect_material_expressions(r_n, "RGB", final_tn, "B")
    mel.connect_material_expressions(slope_mask, "", final_tn, "Alpha")

    # Soften terrain normal strength slightly for silky shading
    norm_flat = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, 160, 520)
    norm_flat.set_editor_property("constant", unreal.LinearColor(0.5, 0.5, 1.0, 1.0))
    # Component multiply by (0.65, 0.65, 1.0) via FlattenNormal
    flat_n = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 360, 420)
    c_nflat = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 160, 560)
    c_nflat.set_editor_property("r", 0.35)
    c_vec_up = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, 160, 490)
    c_vec_up.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
    mel.connect_material_expressions(final_tn, "", flat_n, "A")
    mel.connect_material_expressions(c_vec_up, "", flat_n, "B")
    mel.connect_material_expressions(c_nflat, "", flat_n, "Alpha")

    twet = mel.create_material_expression(tmat, unreal.MaterialExpressionCollectionParameter, 160, 660)
    twet.set_editor_property("collection", mpc)
    twet.set_editor_property("parameter_name", "Wetness")

    c_dry_d = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 160, 0)
    c_dry_d.set_editor_property("r", 1.0)
    c_wet_d = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 160, 70)
    c_wet_d.set_editor_property("r", 0.58)
    t_dark_lerp = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 360, 50)
    mel.connect_material_expressions(c_dry_d, "", t_dark_lerp, "A")
    mel.connect_material_expressions(c_wet_d, "", t_dark_lerp, "B")
    mel.connect_material_expressions(twet, "", t_dark_lerp, "Alpha")
    t_col_out = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, 540, 120)
    mel.connect_material_expressions(final_td, "", t_col_out, "A")
    mel.connect_material_expressions(t_dark_lerp, "", t_col_out, "B")

    c_dry_r = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 360, 560)
    c_dry_r.set_editor_property("r", 0.88)
    c_wet_r = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 360, 650)
    c_wet_r.set_editor_property("r", 0.16)
    t_r_lerp = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 540, 580)
    mel.connect_material_expressions(c_dry_r, "", t_r_lerp, "A")
    mel.connect_material_expressions(c_wet_r, "", t_r_lerp, "B")
    mel.connect_material_expressions(twet, "", t_r_lerp, "Alpha")

    mel.connect_material_property(t_col_out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(flat_n, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(t_r_lerp, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(tmat)
    eal.save_asset(tmat_path, only_if_is_dirty=False)
    log("Built emerald leafy_grass/forest_floor/mossy_rock M_RiverValley_Terrain!")


def upgrade_water_material():
    if not hasattr(unreal, "MaterialExpressionSingleLayerWaterMaterialOutput") or not hasattr(unreal.MaterialShadingModel, "MSM_SINGLE_LAYER_WATER"):
        log("SingleLayerWater node unavailable in Python; keeping upgraded Translucent water.")
        return
    wpath = "/Game/Assets/Materials/M_RiverWater_Flowing"
    if eal.does_asset_exist(wpath):
        eal.delete_asset(wpath)
    wmat = asset_tools.create_asset("M_RiverWater_Flowing", "/Game/Assets/Materials", unreal.Material, unreal.MaterialFactoryNew())
    wmat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    wmat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    wmat.set_editor_property("two_sided", True)

    wtc1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 0)
    wtc1.set_editor_property("utiling", 70.0)
    wtc1.set_editor_property("vtiling", 5.5)
    pan1 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 0)
    pan1.set_editor_property("speed_x", 0.055)
    pan1.set_editor_property("speed_y", 0.015)
    mel.connect_material_expressions(wtc1, "", pan1, "Coordinate")
    wn1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -480, 0)
    wn1.set_editor_property("texture", pick_tex("clean_pebbles", "norm") or pick_tex("dry_river_pebbles", "norm"))
    wn1.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(pan1, "", wn1, "UVs")

    wtc2 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 220)
    wtc2.set_editor_property("utiling", 42.0)
    wtc2.set_editor_property("vtiling", 3.4)
    pan2 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 220)
    pan2.set_editor_property("speed_x", -0.025)
    pan2.set_editor_property("speed_y", 0.028)
    mel.connect_material_expressions(wtc2, "", pan2, "Coordinate")
    wn2 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -480, 220)
    wn2.set_editor_property("texture", pick_tex("mossy_rock", "norm") or pick_tex("aerial_rocks_02", "norm"))
    wn2.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(pan2, "", wn2, "UVs")

    c_half = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -480, 420)
    c_half.set_editor_property("r", 0.5)
    wn_blend = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -220, 120)
    mel.connect_material_expressions(wn1, "RGB", wn_blend, "A")
    mel.connect_material_expressions(wn2, "RGB", wn_blend, "B")
    mel.connect_material_expressions(c_half, "", wn_blend, "Alpha")

    c_base = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -220, -180)
    c_base.set_editor_property("constant", unreal.LinearColor(0.02, 0.14, 0.14, 1.0))
    c_wr = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, -80)
    c_wr.set_editor_property("r", 0.04)
    c_ws = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 0)
    c_ws.set_editor_property("r", 0.85)

    slw = mel.create_material_expression(wmat, unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 100, 320)
    c_abs = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -220, 480)
    c_abs.set_editor_property("constant", unreal.LinearColor(0.28, 0.07, 0.05, 1.0))
    c_scat = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -220, 560)
    c_scat.set_editor_property("constant", unreal.LinearColor(0.02, 0.09, 0.10, 1.0))
    mel.connect_material_expressions(c_scat, "", slw, "ScatteringCoefficients")
    mel.connect_material_expressions(c_abs, "", slw, "AbsorptionCoefficients")

    mel.connect_material_property(c_base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(wn_blend, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(c_wr, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(c_ws, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(wmat)
    eal.save_asset(wpath, only_if_is_dirty=False)
    log("Built SingleLayerWater M_RiverWater_Flowing!")


def dump_mesh_catalog():
    catalog = {}
    for a in sorted(eal.list_assets("/Game/Assets/Meshes", recursive=True)):
        obj = eal.load_asset(a)
        if isinstance(obj, unreal.StaticMesh):
            bb = obj.get_bounding_box()
            sz = bb.max - bb.min
            ns = obj.get_editor_property("nanite_settings")
            catalog[a] = {
                "kind": "StaticMesh",
                "min": [round(bb.min.x, 1), round(bb.min.y, 1), round(bb.min.z, 1)],
                "max": [round(bb.max.x, 1), round(bb.max.y, 1), round(bb.max.z, 1)],
                "size": [round(sz.x, 1), round(sz.y, 1), round(sz.z, 1)],
                "nanite": bool(ns.get_editor_property("enabled")),
            }
        elif isinstance(obj, unreal.SkeletalMesh):
            catalog[a] = {"kind": "SkeletalMesh"}
    with open(CATALOG_OUT, "w", encoding="utf-8") as f:
        json.dump(catalog, f, indent=2)
    log(f"Wrote mesh catalog ({len(catalog)} entries) to {CATALOG_OUT}")


def main():
    import_new_textures()
    import_new_meshes()
    fix_normals_and_foliage_materials()
    rebuild_lush_terrain_material()
    upgrade_water_material()
    eal.save_directory("/Game/Assets", only_if_is_dirty=False, recursive=True)
    dump_mesh_catalog()
    log("RF_3A_OVERHAUL_IMPORT_COMPLETE")


if __name__ == "__main__":
    main()

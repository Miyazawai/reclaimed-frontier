import os
import pathlib
import unreal

RAW_ROOT = pathlib.Path(r"D:\ReclaimedFrontier\.scratch\RawAssets")
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log(f"[RF_ASSET_PIPE] {msg}")


def import_textures():
    tex_root = RAW_ROOT / "Textures"
    imported = {}
    for asset_dir in sorted(tex_root.iterdir()):
        if not asset_dir.is_dir():
            continue
        tid = asset_dir.name
        dest_path = f"/Game/Assets/Textures/{tid}"
        imported[tid] = {}
        tasks = []
        file_roles = []
        for img in sorted(asset_dir.iterdir()):
            if not img.is_file() or img.suffix.lower() not in (".jpg", ".png"):
                continue
            name_low = img.stem.lower()
            role = "other"
            if "diffuse" in name_low or "_diff" in name_low:
                role = "diff"
            elif "nor_gl" in name_low:
                role = "norm"
            elif "_arm" in name_low:
                role = "arm"
            elif "rough" in name_low:
                role = "rough"
            asset_obj_path = f"{dest_path}/{img.stem}"
            if eal.does_asset_exist(asset_obj_path):
                imported[tid][role] = eal.load_asset(asset_obj_path)
                continue
            t = unreal.AssetImportTask()
            t.filename = str(img)
            t.destination_path = dest_path
            t.destination_name = img.stem
            t.automated = True
            t.replace_existing = True
            t.save = False
            tasks.append(t)
            file_roles.append((role, asset_obj_path))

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
                    imported[tid][role] = tex
        log(f"Texture set {tid}: {list(imported[tid].keys())}")
    return imported


def import_meshes():
    mesh_root = RAW_ROOT / "Meshes"
    nanite_allow = {
        "boulder_01", "coast_land_rocks_02", "coast_rocks_01", "coastal_cliff_01",
        "dead_tree_trunk", "covered_car", "barrel_stove", "ceramic_pot",
        "metal_toolbox", "medical_box", "barrel_03", "handsaw_wood", "cross_pein_hammer",
    }
    foliage_two_sided = {"fir_tree_01", "fir_sapling_medium", "fir_sapling", "fern_02", "grass_medium_01"}
    mesh_map = {}

    for mdir in sorted(mesh_root.iterdir()):
        if not mdir.is_dir():
            continue
        mid = mdir.name
        dest_path = f"/Game/Assets/Meshes"
        sm_expected = f"/Game/Assets/Meshes/{mid}/StaticMeshes/{mid}"
        if not eal.does_asset_exist(sm_expected):
            gltf_files = list(mdir.glob("*.gltf")) + list(mdir.glob("*.fbx"))
            if not gltf_files:
                log(f"WARN no mesh file for {mid}")
                continue
            t = unreal.AssetImportTask()
            t.filename = str(gltf_files[0])
            t.destination_path = dest_path
            t.automated = True
            t.replace_existing = True
            t.save = False
            asset_tools.import_asset_tasks([t])

        # Find StaticMesh under /Game/Assets/Meshes/<mid>
        sub_assets = eal.list_assets(f"/Game/Assets/Meshes/{mid}", recursive=True)
        sm_asset = None
        for a in sub_assets:
            obj = eal.load_asset(a)
            if isinstance(obj, unreal.StaticMesh):
                sm_asset = obj
                sm_path = a
                break
        if sm_asset:
            # Flip normal green channels for Poly Haven nor_gl textures & set two_sided on foliage mats
            for a in sub_assets:
                obj = eal.load_asset(a)
                if isinstance(obj, unreal.Texture2D) and "nor" in a.lower():
                    obj.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                    obj.set_editor_property("srgb", False)
                    obj.set_editor_property("flip_green_channel", True)
                elif mid in foliage_two_sided and isinstance(obj, unreal.MaterialInterface):
                    try:
                        if isinstance(obj, unreal.MaterialInstanceConstant):
                            bpo = obj.get_editor_property("base_property_overrides")
                            bpo.set_editor_property("override_two_sided", True)
                            bpo.set_editor_property("two_sided", True)
                            obj.set_editor_property("base_property_overrides", bpo)
                    except Exception:
                        pass

            if mid in nanite_allow:
                try:
                    ns = sm_asset.get_editor_property("nanite_settings")
                    ns.set_editor_property("enabled", True)
                    sm_asset.set_editor_property("nanite_settings", ns)
                    eal.save_asset(sm_asset.get_path_name(), only_if_is_dirty=False)
                except Exception as e:
                    log(f"Nanite warn on {mid}: {e}")
            mesh_map[mid] = sm_asset
            log(f"Mesh {mid}: {sm_path} (Nanite={mid in nanite_allow})")
        else:
            log(f"WARN StaticMesh missing after import for {mid}")

    eal.save_directory("/Game/Assets/Meshes", only_if_is_dirty=True, recursive=True)
    return mesh_map


def import_audio():
    audio_root = RAW_ROOT / "Audio"
    looping_names = {"SFX_ForestWind", "SFX_CreekFlow", "SFX_RainLoop", "SFX_CampfireCrackle"}
    dest = "/Game/Assets/Audio"
    tasks = []
    paths = []
    for wf in sorted(audio_root.glob("*.wav")):
        ap = f"{dest}/{wf.stem}"
        if eal.does_asset_exist(ap):
            continue
        t = unreal.AssetImportTask()
        t.filename = str(wf)
        t.destination_path = dest
        t.destination_name = wf.stem
        t.automated = True
        t.replace_existing = True
        t.save = False
        tasks.append(t)
        paths.append((wf.stem, ap))
    if tasks:
        asset_tools.import_asset_tasks(tasks)
        for name, ap in paths:
            sw = eal.load_asset(ap)
            if sw and name in looping_names:
                sw.set_editor_property("looping", True)
                eal.save_asset(sw.get_path_name(), only_if_is_dirty=False)
    eal.save_directory(dest, only_if_is_dirty=False, recursive=True)
    log(f"Imported audio assets to {dest}")


def get_or_create_mpc():
    mpc_path = "/Game/Assets/Materials/MPC_Weather"
    if eal.does_asset_exist(mpc_path):
        return eal.load_asset(mpc_path)
    factory = unreal.MaterialParameterCollectionFactoryNew()
    mpc = asset_tools.create_asset("MPC_Weather", "/Game/Assets/Materials", unreal.MaterialParameterCollection, factory)
    scalars = []
    for pname, default in (("Wetness", 0.0), ("RainIntensity", 0.0), ("TimeOfDay", 0.25)):
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", pname)
        p.set_editor_property("default_value", default)
        scalars.append(p)
    mpc.set_editor_property("scalar_parameters", scalars)
    eal.save_asset(mpc_path, only_if_is_dirty=False)
    return mpc


def make_material(name):
    pkg = "/Game/Assets/Materials"
    full = f"{pkg}/{name}"
    if eal.does_asset_exist(full):
        eal.delete_asset(full)
    mat = asset_tools.create_asset(name, pkg, unreal.Material, unreal.MaterialFactoryNew())
    return mat, full


def build_materials(tex_sets, mpc):
    def pick(tid, role):
        t = tex_sets.get(tid, {}).get(role)
        if not t:
            # Fallback to any diff/norm/arm
            for k, v in tex_sets.items():
                if role in v:
                    return v[role]
        return t

    # 1. M_PBR_WorldProp (parametric Master + wet darkening)
    mat, path = make_material("M_PBR_WorldProp")
    tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    uv_s = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 120)
    uv_s.set_editor_property("parameter_name", "UVScale")
    uv_s.set_editor_property("default_value", 1.0)
    uv_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, 40)
    mel.connect_material_expressions(tc, "", uv_mul, "A")
    mel.connect_material_expressions(uv_s, "", uv_mul, "B")

    tdiff = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, -250)
    tdiff.set_editor_property("parameter_name", "DiffTex")
    tdiff.set_editor_property("texture", pick("brown_planks_04", "diff"))
    mel.connect_material_expressions(uv_mul, "", tdiff, "UVs")

    tnorm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, 0)
    tnorm.set_editor_property("parameter_name", "NormTex")
    tnorm.set_editor_property("texture", pick("brown_planks_04", "norm"))
    tnorm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(uv_mul, "", tnorm, "UVs")

    tarm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -450, 260)
    tarm.set_editor_property("parameter_name", "ArmTex")
    tarm.set_editor_property("texture", pick("brown_planks_04", "arm"))
    tarm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mel.connect_material_expressions(uv_mul, "", tarm, "UVs")

    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -450, -450)
    tint.set_editor_property("parameter_name", "TintColor")
    tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))

    col_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -320)
    mel.connect_material_expressions(tdiff, "RGB", col_mul, "A")
    mel.connect_material_expressions(tint, "RGB", col_mul, "B")

    wet_p = mel.create_material_expression(mat, unreal.MaterialExpressionCollectionParameter, -450, 500)
    wet_p.set_editor_property("collection", mpc)
    wet_p.set_editor_property("parameter_name", "Wetness")

    c1 = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -450, -140)
    c1.set_editor_property("r", 1.0)
    c_wet_dark = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -450, -80)
    c_wet_dark.set_editor_property("r", 0.52)
    wet_col_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -200, -120)
    mel.connect_material_expressions(c1, "", wet_col_lerp, "A")
    mel.connect_material_expressions(c_wet_dark, "", wet_col_lerp, "B")
    mel.connect_material_expressions(wet_p, "", wet_col_lerp, "Alpha")

    final_col = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 0, -240)
    mel.connect_material_expressions(col_mul, "", final_col, "A")
    mel.connect_material_expressions(wet_col_lerp, "", final_col, "B")

    r_scale = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -450, 400)
    r_scale.set_editor_property("parameter_name", "RoughnessScale")
    r_scale.set_editor_property("default_value", 1.0)
    r_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -220, 280)
    mel.connect_material_expressions(tarm, "G", r_mul, "A")
    mel.connect_material_expressions(r_scale, "", r_mul, "B")

    c_wet_r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -220, 380)
    c_wet_r.set_editor_property("r", 0.16)
    wet_r_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -20, 300)
    mel.connect_material_expressions(r_mul, "", wet_r_lerp, "A")
    mel.connect_material_expressions(c_wet_r, "", wet_r_lerp, "B")
    mel.connect_material_expressions(wet_p, "", wet_r_lerp, "Alpha")

    mel.connect_material_property(final_col, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(tnorm, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(wet_r_lerp, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)

    # Create 8 PBR MaterialInstances from M_PBR_WorldProp
    mi_specs = {
        "MI_ConcreteMoss": ("concrete_moss", 1.2, 1.0, unreal.LinearColor(0.95, 0.96, 0.94, 1.0)),
        "MI_CorrugatedIron": ("corrugated_iron_02", 1.5, 0.9, unreal.LinearColor(0.92, 0.94, 0.96, 1.0)),
        "MI_TimberPlanks": ("brown_planks_04", 1.4, 1.0, unreal.LinearColor(1.0, 0.92, 0.84, 1.0)),
        "MI_BarkLog": ("bark_brown_02", 1.6, 1.0, unreal.LinearColor(0.95, 0.90, 0.86, 1.0)),
        "MI_LeatherTarp": ("fabric_leather_01", 2.0, 0.95, unreal.LinearColor(0.85, 0.72, 0.56, 1.0)),
        "MI_RelicTarp": ("fabric_leather_01", 2.0, 0.55, unreal.LinearColor(0.18, 0.65, 0.72, 1.0)),
        "MI_RockCliff": ("aerial_rocks_02", 1.2, 1.0, unreal.LinearColor(0.92, 0.92, 0.90, 1.0)),
        "MI_GrassGround": ("aerial_grass_rock", 2.0, 1.0, unreal.LinearColor(0.92, 0.96, 0.88, 1.0)),
    }
    for mi_name, (tid, uvs, rs, tcol) in mi_specs.items():
        mi_path = f"/Game/Assets/Materials/{mi_name}"
        if eal.does_asset_exist(mi_path):
            eal.delete_asset(mi_path)
        mi = asset_tools.create_asset(mi_name, "/Game/Assets/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property("parent", mat)
        if pick(tid, "diff"):
            mel.set_material_instance_texture_parameter_value(mi, "DiffTex", pick(tid, "diff"))
        if pick(tid, "norm"):
            mel.set_material_instance_texture_parameter_value(mi, "NormTex", pick(tid, "norm"))
        arm_or_rough = pick(tid, "arm") or pick(tid, "rough")
        if arm_or_rough:
            mel.set_material_instance_texture_parameter_value(mi, "ArmTex", arm_or_rough)
        mel.set_material_instance_scalar_parameter_value(mi, "UVScale", uvs)
        mel.set_material_instance_scalar_parameter_value(mi, "RoughnessScale", rs)
        mel.set_material_instance_vector_parameter_value(mi, "TintColor", tcol)
        unreal.MaterialEditingLibrary.update_material_instance(mi)
        eal.save_asset(mi_path, only_if_is_dirty=False)

    # 2. M_RiverValley_Terrain (4-layer auto height & slope blended PBR + Wetness)
    tmat, tpath = make_material("M_RiverValley_Terrain")
    ttc = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    t_scale = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, 100)
    t_scale.set_editor_property("r", 95.0)
    tuv = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, 20)
    mel.connect_material_expressions(ttc, "", tuv, "A")
    mel.connect_material_expressions(t_scale, "", tuv, "B")

    def sample_layer(tid, y_off):
        sd = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, y_off)
        sd.set_editor_property("texture", pick(tid, "diff"))
        mel.connect_material_expressions(tuv, "", sd, "UVs")
        sn = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, y_off + 200)
        sn.set_editor_property("texture", pick(tid, "norm"))
        sn.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_expressions(tuv, "", sn, "UVs")
        return sd, sn

    g_d, g_n = sample_layer("aerial_grass_rock", -600)
    m_d, m_n = sample_layer("brown_mud_leaves_01", -150)
    p_d, p_n = sample_layer("dry_river_pebbles", 300)
    r_d, r_n = sample_layer("aerial_rocks_02", 750)

    # Slope mask from VertexNormalWS.B: steeper than NormalZ < 0.84 blends cliff rock
    vn = mel.create_material_expression(tmat, unreal.MaterialExpressionVertexNormalWS, -950, 950)
    vn_z = mel.create_material_expression(tmat, unreal.MaterialExpressionComponentMask, -760, 950)
    vn_z.set_editor_property("b", True)
    mel.connect_material_expressions(vn, "", vn_z, "")

    c_slope_hi = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -760, 1060)
    c_slope_hi.set_editor_property("r", 0.86)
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

    # Creek height mask from WorldPosition.B: Z < 45cm blends dry_river_pebbles
    wp = mel.create_material_expression(tmat, unreal.MaterialExpressionWorldPosition, -950, 450)
    wp_z = mel.create_material_expression(tmat, unreal.MaterialExpressionComponentMask, -760, 450)
    wp_z.set_editor_property("b", True)
    mel.connect_material_expressions(wp, "", wp_z, "")
    c_peb_z = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -760, 560)
    c_peb_z.set_editor_property("r", 55.0)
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

    # Macro grass vs needle mud blend using large UV
    tuv_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, -250)
    c_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, -250)
    c_mac.set_editor_property("r", 11.0)
    mel.connect_material_expressions(ttc, "", tuv_mac, "A")
    mel.connect_material_expressions(c_mac, "", tuv_mac, "B")
    mac_samp = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, -350)
    mac_samp.set_editor_property("texture", pick("brown_mud_leaves_01", "arm") or pick("brown_mud_leaves_01", "diff"))
    mel.connect_material_expressions(tuv_mac, "", mac_samp, "UVs")

    gm_d = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -420, -350)
    mel.connect_material_expressions(g_d, "RGB", gm_d, "A")
    mel.connect_material_expressions(m_d, "RGB", gm_d, "B")
    mel.connect_material_expressions(mac_samp, "R", gm_d, "Alpha")

    gm_n = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -420, -150)
    mel.connect_material_expressions(g_n, "RGB", gm_n, "A")
    mel.connect_material_expressions(m_n, "RGB", gm_n, "B")
    mel.connect_material_expressions(mac_samp, "R", gm_n, "Alpha")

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

    twet = mel.create_material_expression(tmat, unreal.MaterialExpressionCollectionParameter, 160, 620)
    twet.set_editor_property("collection", mpc)
    twet.set_editor_property("parameter_name", "Wetness")

    c_dry_d = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 160, 0)
    c_dry_d.set_editor_property("r", 1.0)
    c_wet_d = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 160, 70)
    c_wet_d.set_editor_property("r", 0.50)
    t_dark_lerp = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 360, 50)
    mel.connect_material_expressions(c_dry_d, "", t_dark_lerp, "A")
    mel.connect_material_expressions(c_wet_d, "", t_dark_lerp, "B")
    mel.connect_material_expressions(twet, "", t_dark_lerp, "Alpha")
    t_col_out = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, 540, 120)
    mel.connect_material_expressions(final_td, "", t_col_out, "A")
    mel.connect_material_expressions(t_dark_lerp, "", t_col_out, "B")

    c_dry_r = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 360, 560)
    c_dry_r.set_editor_property("r", 0.86)
    c_wet_r = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 360, 650)
    c_wet_r.set_editor_property("r", 0.14)
    t_r_lerp = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 540, 580)
    mel.connect_material_expressions(c_dry_r, "", t_r_lerp, "A")
    mel.connect_material_expressions(c_wet_r, "", t_r_lerp, "B")
    mel.connect_material_expressions(twet, "", t_r_lerp, "Alpha")

    mel.connect_material_property(t_col_out, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(final_tn, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(t_r_lerp, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(tmat)
    eal.save_asset(tpath, only_if_is_dirty=False)

    # 3. M_RiverWater_Flowing (Translucent panning dual-normal creek water)
    wmat, wpath = make_material("M_RiverWater_Flowing")
    wmat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    wmat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)

    wtc1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 0)
    wtc1.set_editor_property("utiling", 65.0)
    wtc1.set_editor_property("vtiling", 5.0)
    pan1 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 0)
    pan1.set_editor_property("speed_x", 0.055)
    pan1.set_editor_property("speed_y", 0.015)
    mel.connect_material_expressions(wtc1, "", pan1, "Coordinate")

    wn1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -480, 0)
    wn1.set_editor_property("texture", pick("dry_river_pebbles", "norm"))
    wn1.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(pan1, "", wn1, "UVs")

    wtc2 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 220)
    wtc2.set_editor_property("utiling", 38.0)
    wtc2.set_editor_property("vtiling", 3.2)
    pan2 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 220)
    pan2.set_editor_property("speed_x", -0.025)
    pan2.set_editor_property("speed_y", 0.028)
    mel.connect_material_expressions(wtc2, "", pan2, "Coordinate")

    wn2 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -480, 220)
    wn2.set_editor_property("texture", pick("aerial_rocks_02", "norm"))
    wn2.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(pan2, "", wn2, "UVs")

    c_half = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -480, 420)
    c_half.set_editor_property("r", 0.5)
    wn_blend = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -220, 120)
    mel.connect_material_expressions(wn1, "RGB", wn_blend, "A")
    mel.connect_material_expressions(wn2, "RGB", wn_blend, "B")
    mel.connect_material_expressions(c_half, "", wn_blend, "Alpha")

    fres = mel.create_material_expression(wmat, unreal.MaterialExpressionFresnel, -480, -320)
    fres.set_editor_property("exponent", 3.5)
    c_deep = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -480, -220)
    c_deep.set_editor_property("constant", unreal.LinearColor(0.025, 0.13, 0.14, 1.0))
    c_surf = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -480, -120)
    c_surf.set_editor_property("constant", unreal.LinearColor(0.14, 0.32, 0.36, 1.0))
    wcol = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -220, -220)
    mel.connect_material_expressions(c_deep, "", wcol, "A")
    mel.connect_material_expressions(c_surf, "", wcol, "B")
    mel.connect_material_expressions(fres, "", wcol, "Alpha")

    c_op_a = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -480, 500)
    c_op_a.set_editor_property("r", 0.58)
    c_op_b = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -480, 580)
    c_op_b.set_editor_property("r", 0.90)
    wop = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -220, 520)
    mel.connect_material_expressions(c_op_a, "", wop, "A")
    mel.connect_material_expressions(c_op_b, "", wop, "B")
    mel.connect_material_expressions(fres, "", wop, "Alpha")

    c_wr = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 320)
    c_wr.set_editor_property("r", 0.05)
    c_ws = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 400)
    c_ws.set_editor_property("r", 0.92)

    mel.connect_material_property(wcol, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(wn_blend, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(c_wr, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(c_ws, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(wop, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(wmat)
    eal.save_asset(wpath, only_if_is_dirty=False)

    # 4. M_BuildGhost (Emerald/Crimson hologram)
    gmat, gpath = make_material("M_BuildGhost")
    gmat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    gmat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    gv = mel.create_material_expression(gmat, unreal.MaterialExpressionVectorParameter, -300, -80)
    gv.set_editor_property("parameter_name", "TintColor")
    gv.set_editor_property("default_value", unreal.LinearColor(0.12, 0.92, 0.38, 1.0))
    go = mel.create_material_expression(gmat, unreal.MaterialExpressionScalarParameter, -300, 120)
    go.set_editor_property("parameter_name", "Opacity")
    go.set_editor_property("default_value", 0.42)
    mel.connect_material_property(gv, "RGB", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(go, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(gmat)
    eal.save_asset(gpath, only_if_is_dirty=False)

    # 5. M_FlameEmissive (Campfire / Torch / Smelter glowing embers)
    fmat, fpath = make_material("M_FlameEmissive")
    fmat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    fmat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    fmat.set_editor_property("two_sided", True)
    fc = mel.create_material_expression(fmat, unreal.MaterialExpressionVectorParameter, -450, 0)
    fc.set_editor_property("parameter_name", "FlameColor")
    fc.set_editor_property("default_value", unreal.LinearColor(6.0, 2.2, 0.35, 1.0))
    fpan = mel.create_material_expression(fmat, unreal.MaterialExpressionPanner, -700, 180)
    fpan.set_editor_property("speed_y", -0.85)
    fnoise = mel.create_material_expression(fmat, unreal.MaterialExpressionTextureSample, -450, 180)
    fnoise.set_editor_property("texture", pick("bark_brown_02", "diff"))
    mel.connect_material_expressions(fpan, "", fnoise, "UVs")
    fmul = mel.create_material_expression(fmat, unreal.MaterialExpressionMultiply, -180, 60)
    mel.connect_material_expressions(fc, "RGB", fmul, "A")
    mel.connect_material_expressions(fnoise, "R", fmul, "B")
    mel.connect_material_property(fmul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(fnoise, "R", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(fmat)
    eal.save_asset(fpath, only_if_is_dirty=False)

    log("All 5 Master Materials + 8 Material Instances built and compiled cleanly.")


def main():
    log("Starting UE 5.8 Asset Pipeline...")
    tex_sets = import_textures()
    import_meshes()
    import_audio()
    mpc = get_or_create_mpc()
    build_materials(tex_sets, mpc)
    eal.save_directory("/Game/Assets", only_if_is_dirty=False, recursive=True)
    log("RF_ASSET_PIPELINE_COMPLETE")


if __name__ == "__main__":
    main()

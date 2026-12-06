import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

def log(msg):
    unreal.log(f"[RF_MAT_FIX] {msg}")


def find_tex(folder, substr):
    for a in eal.list_assets(folder, recursive=True):
        obj = eal.load_asset(a)
        if isinstance(obj, unreal.Texture2D) and substr.lower() in a.lower():
            return obj
    return None


def make_opaque_foliage_master():
    path = "/Game/Assets/Materials/M_Foliage_Opaque"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = asset_tools.create_asset("M_Foliage_Opaque", "/Game/Assets/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("two_sided", True)

    tdiff = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, -200)
    tdiff.set_editor_property("parameter_name", "DiffTex")

    tnorm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 80)
    tnorm.set_editor_property("parameter_name", "NormTex")
    tnorm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)

    tarm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 340)
    tarm.set_editor_property("parameter_name", "ArmTex")
    tarm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)

    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, -420)
    tint.set_editor_property("parameter_name", "TintColor")
    tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.05, 0.94, 1.0))

    col_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -240)
    mel.connect_material_expressions(tdiff, "RGB", col_mul, "A")
    mel.connect_material_expressions(tint, "RGB", col_mul, "B")

    mel.connect_material_property(col_mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(tnorm, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(tarm, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    log("Built M_Foliage_Opaque")
    return mat


def make_foliage_mi(master, mi_name, tex_folder, diff_key, norm_key, arm_key, tint):
    mi_path = f"/Game/Assets/Materials/{mi_name}"
    if eal.does_asset_exist(mi_path):
        eal.delete_asset(mi_path)
    mi = asset_tools.create_asset(mi_name, "/Game/Assets/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", master)
    td = find_tex(tex_folder, diff_key)
    tn = find_tex(tex_folder, norm_key)
    ta = find_tex(tex_folder, arm_key)
    if td:
        mel.set_material_instance_texture_parameter_value(mi, "DiffTex", td)
    if tn:
        mel.set_material_instance_texture_parameter_value(mi, "NormTex", tn)
    if ta:
        mel.set_material_instance_texture_parameter_value(mi, "ArmTex", ta)
    mel.set_material_instance_vector_parameter_value(mi, "TintColor", tint)
    mel.update_material_instance(mi)
    eal.save_asset(mi_path, only_if_is_dirty=False)
    log(f"Built {mi_name}: diff={td is not None} norm={tn is not None} arm={ta is not None}")
    return mi


def patch_mesh_slots(mesh_path, replacements, enable_nanite=True):
    sm = eal.load_asset(mesh_path)
    if not sm:
        log(f"MISSING mesh: {mesh_path}")
        return
    mats = sm.get_editor_property("static_materials")
    for idx, smat in enumerate(mats):
        m = smat.get_editor_property("material_interface")
        slot_name = str(smat.get_editor_property("material_slot_name"))
        m_name = m.get_name() if m else ""
        blend = m.get_blend_mode() if m else None
        log(f"  {mesh_path} slot[{idx}] name={slot_name} mat={m_name} blend={blend}")
        for key, new_mi in replacements.items():
            if key in slot_name.lower() or key in m_name.lower() or blend == unreal.BlendMode.BLEND_TRANSLUCENT:
                sm.set_material(idx, new_mi)
                log(f"    -> Replaced slot[{idx}] with {new_mi.get_name()}")
                break
    ns = sm.get_editor_property("nanite_settings")
    ns.set_editor_property("enabled", enable_nanite)
    sm.set_editor_property("nanite_settings", ns)
    log(f"  Nanite={enable_nanite} on {mesh_path}")
    eal.save_asset(mesh_path, only_if_is_dirty=False)


def rebuild_terrain_material():
    mpc = eal.load_asset("/Game/Assets/Materials/MPC_Weather")
    tmat_path = "/Game/Assets/Materials/M_RiverValley_Terrain"
    if eal.does_asset_exist(tmat_path):
        eal.delete_asset(tmat_path)
    tmat = asset_tools.create_asset("M_RiverValley_Terrain", "/Game/Assets/Materials", unreal.Material, unreal.MaterialFactoryNew())

    def pick_tex(tid, role):
        folder = f"/Game/Assets/Textures/{tid}"
        for a in eal.list_assets(folder, recursive=True):
            low = a.lower()
            if role == "diff" and ("diff" in low or "albedo" in low):
                return eal.load_asset(a)
            if role == "norm" and "nor" in low:
                return eal.load_asset(a)
        return None

    ttc = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    t_scale = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, 100)
    t_scale.set_editor_property("r", 38.0)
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

    g_d, g_n = sample_layer("aerial_grass_rock", -600)
    m_d, m_n = sample_layer("brown_mud_leaves_01", -150)
    p_d, p_n = sample_layer("dry_river_pebbles", 300)
    r_d, r_n = sample_layer("aerial_rocks_02", 750)

    # Smooth forest moss color (rich Pacific NW pine needle & moss carpet without high-freq gravel contrast)
    moss_tint = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -750, -760)
    moss_tint.set_editor_property("constant", unreal.LinearColor(0.26, 0.50, 0.16, 1.0))
    g_tinted = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -580, -640)
    mel.connect_material_expressions(g_d, "RGB", g_tinted, "A")
    mel.connect_material_expressions(moss_tint, "", g_tinted, "B")
    moss_base = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -580, -760)
    moss_base.set_editor_property("constant", unreal.LinearColor(0.11, 0.22, 0.08, 1.0))
    g_soft = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -440, -640)
    mel.connect_material_expressions(g_tinted, "", g_soft, "A")
    mel.connect_material_expressions(moss_base, "", g_soft, "B")
    c_soft = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -580, -520)
    c_soft.set_editor_property("r", 0.58)
    mel.connect_material_expressions(c_soft, "", g_soft, "Alpha")

    # Gentle smooth macro variation
    c_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, -250)
    c_mac.set_editor_property("r", 5.0)
    tuv_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, -250)
    mel.connect_material_expressions(ttc, "", tuv_mac, "A")
    mel.connect_material_expressions(c_mac, "", tuv_mac, "B")
    mac_samp = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, -350)
    mac_samp.set_editor_property("texture", pick_tex("aerial_grass_rock", "diff"))
    mel.connect_material_expressions(tuv_mac, "", mac_samp, "UVs")
    c_mac_gain = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -750, -230)
    c_mac_gain.set_editor_property("r", 0.28)
    mac_mul = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -560, -350)
    mel.connect_material_expressions(mac_samp, "G", mac_mul, "A")
    mel.connect_material_expressions(c_mac_gain, "", mac_mul, "B")
    mac_clamp = mel.create_material_expression(tmat, unreal.MaterialExpressionClamp, -480, -350)
    mac_clamp.set_editor_property("min_default", 0.08)
    mac_clamp.set_editor_property("max_default", 0.30)
    mel.connect_material_expressions(mac_mul, "", mac_clamp, "Input")

    gm_d = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -320, -350)
    mel.connect_material_expressions(g_soft, "", gm_d, "A")
    mel.connect_material_expressions(m_d, "RGB", gm_d, "B")
    mel.connect_material_expressions(mac_clamp, "", gm_d, "Alpha")

    gm_n = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -320, -150)
    mel.connect_material_expressions(g_n, "RGB", gm_n, "A")
    mel.connect_material_expressions(m_n, "RGB", gm_n, "B")
    mel.connect_material_expressions(mac_clamp, "", gm_n, "Alpha")

    # Creek height mask: Z < 55cm blends dry_river_pebbles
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

    # Slope mask: steeper than VertexNormalWS.B < 0.86 blends cliff rock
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
    c_wet_d.set_editor_property("r", 0.55)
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
    mel.connect_material_property(final_tn, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(t_r_lerp, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(tmat)
    eal.save_asset(tmat_path, only_if_is_dirty=False)
    log("Rebuilt smooth lush green M_RiverValley_Terrain")


def main():
    master = make_opaque_foliage_master()
    mi_fir = make_foliage_mi(master, "MI_FirTree_Twigs", "/Game/Assets/Meshes/fir_tree_01", "twig_diff", "twig_nor", "twig_arm", unreal.LinearColor(0.85, 1.08, 0.78, 1.0))
    mi_med = make_foliage_mi(master, "MI_FirMed_Twigs", "/Game/Assets/Meshes/fir_sapling_medium", "twigs_diff", "twigs_nor", "twigs_arm", unreal.LinearColor(0.85, 1.08, 0.78, 1.0))
    mi_grass = make_foliage_mi(master, "MI_Grass_Blades", "/Game/Assets/Meshes/grass_medium_01", "diff", "nor", "arm", unreal.LinearColor(0.88, 1.06, 0.76, 1.0))

    patch_mesh_slots("/Game/Assets/Meshes/fir_tree_01/StaticMeshes/fir_tree_01_a_LOD0", {"twig": mi_fir}, enable_nanite=True)
    patch_mesh_slots("/Game/Assets/Meshes/fir_sapling_medium/StaticMeshes/fir_sapling_medium_a_LOD0", {"twig": mi_med}, enable_nanite=False)
    patch_mesh_slots("/Game/Assets/Meshes/grass_medium_01/StaticMeshes/grass_medium_01_small_a_LOD0", {"grass": mi_grass}, enable_nanite=False)
    patch_mesh_slots("/Game/Assets/Meshes/fir_sapling/StaticMeshes/fir_sapling_a", {}, enable_nanite=True)
    patch_mesh_slots("/Game/Assets/Meshes/fern_02/StaticMeshes/fern_02_b", {}, enable_nanite=True)

    rebuild_terrain_material()

    mi_conc = eal.load_asset("/Game/Assets/Materials/MI_ConcreteMoss")
    if mi_conc:
        mel.set_material_instance_vector_parameter_value(mi_conc, "TintColor", unreal.LinearColor(0.56, 0.58, 0.56, 1.0))
        mel.update_material_instance(mi_conc)
        eal.save_asset("/Game/Assets/Materials/MI_ConcreteMoss", only_if_is_dirty=False)
        log("Updated MI_ConcreteMoss neutral tint")

    wmat = eal.load_asset("/Game/Assets/Materials/M_RiverWater_Flowing")
    if wmat:
        wmat.set_editor_property("two_sided", True)
        mel.recompile_material(wmat)
        eal.save_asset("/Game/Assets/Materials/M_RiverWater_Flowing", only_if_is_dirty=False)
        log("Updated M_RiverWater_Flowing two_sided=True")

    eal.save_directory("/Game/Assets", only_if_is_dirty=False, recursive=True)
    log("RF_MATERIAL_FIX_COMPLETE")


if __name__ == "__main__":
    main()

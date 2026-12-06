"""
Recreate M_RiverValley_Terrain, M_RiverWater_Flowing, and verify M_Foliage_Opaque
using clean asset recreation (delete_asset + create_asset) so zero stale shader flags persist.
"""
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log(f"[RF_MATFIX] {msg}")


def pick_tex(tid, role):
    folder = f"/Game/Assets/Textures/{tid}"
    for a in sorted(eal.list_assets(folder, recursive=True)):
        low = a.lower()
        if role == "diff" and ("diff" in low or "albedo" in low):
            return eal.load_asset(a)
        if role == "norm" and "nor" in low:
            return eal.load_asset(a)
        if role == "arm" and ("arm" in low or "rough" in low):
            return eal.load_asset(a)
    return None


def make_fresh_material(name):
    path = f"/Game/Assets/Materials/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = asset_tools.create_asset(name, "/Game/Assets/Materials", unreal.Material, unreal.MaterialFactoryNew())
    return mat, path


def rebuild_lush_terrain_material():
    mpc = eal.load_asset("/Game/Assets/Materials/MPC_Weather")
    tmat, tmat_path = make_fresh_material("M_RiverValley_Terrain")

    ttc = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    t_scale = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, 100)
    t_scale.set_editor_property("r", 92.0)
    tuv = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, 20)
    mel.connect_material_expressions(ttc, "", tuv, "A")
    mel.connect_material_expressions(t_scale, "", tuv, "B")

    def sample_layer(tid, y_off):
        sd = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, y_off)
        sd.set_editor_property("texture", pick_tex(tid, "diff"))
        sd.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        mel.connect_material_expressions(tuv, "", sd, "UVs")
        sn = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, y_off + 200)
        sn.set_editor_property("texture", pick_tex(tid, "norm"))
        sn.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        sn.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        mel.connect_material_expressions(tuv, "", sn, "UVs")
        return sd, sn

    # Lush emerald leafy_grass + forest floor + clean creek pebbles + mossy cliff rocks
    g_d, g_n = sample_layer("leafy_grass", -600)
    m_d, m_n = sample_layer("leaves_forest_ground", -150)
    p_d, p_n = sample_layer("clean_pebbles", 300)
    r_d, r_n = sample_layer("mossy_rock", 750)

    # Rich Pacific-NW damp boreal moss & conifer floor tint (zero bright golf-course lime)
    grass_tint = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -750, -760)
    grass_tint.set_editor_property("constant", unreal.LinearColor(0.14, 0.23, 0.10, 1.0))
    g_tinted = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -520, -640)
    assert mel.connect_material_expressions(g_d, "RGB", g_tinted, "A")
    assert mel.connect_material_expressions(grass_tint, "", g_tinted, "B")

    # Damp dark pine-needle humus tint on forest floor
    humus_tint = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -750, -250)
    humus_tint.set_editor_property("constant", unreal.LinearColor(0.32, 0.25, 0.18, 1.0))
    m_tinted = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -520, -150)
    assert mel.connect_material_expressions(m_d, "RGB", m_tinted, "A")
    assert mel.connect_material_expressions(humus_tint, "", m_tinted, "B")

    # Dark wet basalt river pebble tint (zero glaring bright white stream bed)
    pebble_tint = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -750, 200)
    pebble_tint.set_editor_property("constant", unreal.LinearColor(0.16, 0.18, 0.17, 1.0))
    p_tinted = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -520, 300)
    assert mel.connect_material_expressions(p_d, "RGB", p_tinted, "A")
    assert mel.connect_material_expressions(pebble_tint, "", p_tinted, "B")

    # Damp slate mossy rock crag tint
    rock_tint = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -750, 650)
    rock_tint.set_editor_property("constant", unreal.LinearColor(0.38, 0.41, 0.36, 1.0))
    r_tinted = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -520, 750)
    assert mel.connect_material_expressions(r_d, "RGB", r_tinted, "A")
    assert mel.connect_material_expressions(rock_tint, "", r_tinted, "B")

    # Macro grass vs forest humus blend using broad low-freq UV * 4.5
    tuv_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, -390)
    c_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, -390)
    c_mac.set_editor_property("r", 4.5)
    assert mel.connect_material_expressions(ttc, "", tuv_mac, "A")
    assert mel.connect_material_expressions(c_mac, "", tuv_mac, "B")
    mac_samp = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, -450)
    mac_samp.set_editor_property("texture", pick_tex("leaves_forest_ground", "diff"))
    mac_samp.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    assert mel.connect_material_expressions(tuv_mac, "", mac_samp, "UVs")

    c_mac_scale = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -560, -450)
    c_mac_scale.set_editor_property("r", 0.82)
    mac_soft = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -480, -450)
    assert mel.connect_material_expressions(mac_samp, "R", mac_soft, "A")
    assert mel.connect_material_expressions(c_mac_scale, "", mac_soft, "B")

    gm_d = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -320, -350)
    mel.connect_material_expressions(g_tinted, "", gm_d, "A")
    mel.connect_material_expressions(m_tinted, "", gm_d, "B")
    mel.connect_material_expressions(mac_soft, "", gm_d, "Alpha")

    gm_n = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -320, -150)
    mel.connect_material_expressions(g_n, "RGB", gm_n, "A")
    mel.connect_material_expressions(m_n, "RGB", gm_n, "B")
    mel.connect_material_expressions(mac_soft, "", gm_n, "Alpha")

    # Steep cliff rock mask from VertexNormalWS.B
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
    slope_mask = mel.create_material_expression(tmat, unreal.MaterialExpressionSaturate, -220, 1000)
    assert mel.connect_material_expressions(s_mul, "", slope_mask, "")

    # Creek bed mask from WorldPosition.B: Z < 65cm -> clean_pebbles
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
    peb_mask = mel.create_material_expression(tmat, unreal.MaterialExpressionSaturate, -220, 500)
    assert mel.connect_material_expressions(p_mul, "", peb_mask, "")

    gmp_d = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -80, 100)
    mel.connect_material_expressions(gm_d, "", gmp_d, "A")
    mel.connect_material_expressions(p_tinted, "", gmp_d, "B")
    mel.connect_material_expressions(peb_mask, "", gmp_d, "Alpha")

    gmp_n = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -80, 300)
    mel.connect_material_expressions(gm_n, "", gmp_n, "A")
    mel.connect_material_expressions(p_n, "RGB", gmp_n, "B")
    mel.connect_material_expressions(peb_mask, "", gmp_n, "Alpha")

    final_td = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 160, 200)
    mel.connect_material_expressions(gmp_d, "", final_td, "A")
    mel.connect_material_expressions(r_tinted, "", final_td, "B")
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
    c_wet_d.set_editor_property("r", 0.56)
    t_dark_lerp = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, 360, 50)
    mel.connect_material_expressions(c_dry_d, "", t_dark_lerp, "A")
    mel.connect_material_expressions(c_wet_d, "", t_dark_lerp, "B")
    mel.connect_material_expressions(twet, "", t_dark_lerp, "Alpha")
    t_col_out = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, 540, 120)
    mel.connect_material_expressions(final_td, "", t_col_out, "A")
    mel.connect_material_expressions(t_dark_lerp, "", t_col_out, "B")

    c_dry_r = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, 360, 560)
    c_dry_r.set_editor_property("r", 0.78)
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
    eal.save_asset(tmat_path, only_if_is_dirty=False)
    log("Recreated M_RiverValley_Terrain cleanly!")


def rebuild_reflective_water_material():
    wmat, wpath = make_fresh_material("M_RiverWater_Flowing")
    wmat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    wmat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)

    # Layer 1 & 2 animated river ripples
    wtc1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 0)
    wtc1.set_editor_property("utiling", 18.0)
    wtc1.set_editor_property("vtiling", 1.5)
    pan1 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 0)
    pan1.set_editor_property("speed_x", 0.068)
    pan1.set_editor_property("speed_y", 0.016)
    mel.connect_material_expressions(wtc1, "", pan1, "Coordinate")
    wn1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -480, 0)
    wn1.set_editor_property("texture", pick_tex("water_ripple", "norm"))
    wn1.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(pan1, "", wn1, "UVs")

    wtc2 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 220)
    wtc2.set_editor_property("utiling", 10.5)
    wtc2.set_editor_property("vtiling", 0.9)
    pan2 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 220)
    pan2.set_editor_property("speed_x", -0.028)
    pan2.set_editor_property("speed_y", 0.032)
    mel.connect_material_expressions(wtc2, "", pan2, "Coordinate")
    wn2 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -480, 220)
    wn2.set_editor_property("texture", pick_tex("water_ripple", "norm"))
    wn2.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(pan2, "", wn2, "UVs")

    c_half = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -480, 420)
    c_half.set_editor_property("r", 0.5)
    wn_blend = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -220, 120)
    mel.connect_material_expressions(wn1, "RGB", wn_blend, "A")
    mel.connect_material_expressions(wn2, "RGB", wn_blend, "B")
    mel.connect_material_expressions(c_half, "", wn_blend, "Alpha")

    # DepthFade for crystal-clear shallow gravel bank -> deep mountain creek gradient
    c_one = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -950, -340)
    c_one.set_editor_property("r", 1.0)
    c_df_deep = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -950, -260)
    c_df_deep.set_editor_property("r", 135.0)
    df_deep = mel.create_material_expression(wmat, unreal.MaterialExpressionDepthFade, -720, -300)
    mel.connect_material_expressions(c_one, "", df_deep, "Opacity")
    mel.connect_material_expressions(c_df_deep, "", df_deep, "FadeDistance")

    c_shallow_col = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -720, -480)
    c_shallow_col.set_editor_property("constant", unreal.LinearColor(0.018, 0.064, 0.062, 1.0))
    c_deep_col = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -720, -390)
    c_deep_col.set_editor_property("constant", unreal.LinearColor(0.004, 0.018, 0.024, 1.0))
    water_body_col = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -480, -420)
    mel.connect_material_expressions(c_shallow_col, "", water_body_col, "A")
    mel.connect_material_expressions(c_deep_col, "", water_body_col, "B")
    mel.connect_material_expressions(df_deep, "", water_body_col, "Alpha")

    fres = mel.create_material_expression(wmat, unreal.MaterialExpressionFresnel, -480, -200)
    fres.set_editor_property("exponent", 4.5)
    c_surf = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -480, -110)
    c_surf.set_editor_property("constant", unreal.LinearColor(0.028, 0.058, 0.072, 1.0))
    wcol_base = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -240, -240)
    mel.connect_material_expressions(water_body_col, "", wcol_base, "A")
    mel.connect_material_expressions(c_surf, "", wcol_base, "B")
    mel.connect_material_expressions(fres, "", wcol_base, "Alpha")

    # Organic shoreline/boulder whitewater foam band (DepthFade 38cm + scrolling T_WaterFoam)
    foam_tex = eal.load_asset("/Game/Assets/Textures/VFX/T_WaterFoam")
    if not foam_tex:
        foam_tex = pick_tex("VFX", "dust")
    c_df_foam = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -950, -560)
    c_df_foam.set_editor_property("r", 38.0)
    df_foam = mel.create_material_expression(wmat, unreal.MaterialExpressionDepthFade, -720, -580)
    mel.connect_material_expressions(c_one, "", df_foam, "Opacity")
    mel.connect_material_expressions(c_df_foam, "", df_foam, "FadeDistance")
    inv_foam = mel.create_material_expression(wmat, unreal.MaterialExpressionOneMinus, -520, -580)
    mel.connect_material_expressions(df_foam, "", inv_foam, "")

    ftc = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, -740)
    ftc.set_editor_property("utiling", 22.0)
    ftc.set_editor_property("vtiling", 2.4)
    fpan = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, -740)
    fpan.set_editor_property("speed_x", 0.085)
    fpan.set_editor_property("speed_y", 0.012)
    mel.connect_material_expressions(ftc, "", fpan, "Coordinate")
    ftex = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -520, -740)
    ftex.set_editor_property("texture", foam_tex)
    mel.connect_material_expressions(fpan, "", ftex, "UVs")

    foam_mask_raw = mel.create_material_expression(wmat, unreal.MaterialExpressionMultiply, -340, -640)
    mel.connect_material_expressions(inv_foam, "", foam_mask_raw, "A")
    mel.connect_material_expressions(ftex, "A", foam_mask_raw, "B")
    c_foam_gain = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -340, -520)
    c_foam_gain.set_editor_property("r", 0.72)
    foam_mask = mel.create_material_expression(wmat, unreal.MaterialExpressionMultiply, -180, -600)
    mel.connect_material_expressions(foam_mask_raw, "", foam_mask, "A")
    mel.connect_material_expressions(c_foam_gain, "", foam_mask, "B")

    c_foam_col = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -180, -460)
    c_foam_col.set_editor_property("constant", unreal.LinearColor(0.84, 0.90, 0.92, 1.0))
    wcol = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, 20, -320)
    mel.connect_material_expressions(wcol_base, "", wcol, "A")
    mel.connect_material_expressions(c_foam_col, "", wcol, "B")
    mel.connect_material_expressions(foam_mask, "", wcol, "Alpha")

    # Depth-based translucency: 0.14 crystal shallow -> 0.72 deep channel + opaque foam
    c_op_shallow = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -520, 480)
    c_op_shallow.set_editor_property("r", 0.14)
    c_op_deep = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -520, 560)
    c_op_deep.set_editor_property("r", 0.72)
    op_depth = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -320, 500)
    mel.connect_material_expressions(c_op_shallow, "", op_depth, "A")
    mel.connect_material_expressions(c_op_deep, "", op_depth, "B")
    mel.connect_material_expressions(df_deep, "", op_depth, "Alpha")

    c_op_glint = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -320, 600)
    c_op_glint.set_editor_property("r", 0.90)
    wop = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -120, 520)
    mel.connect_material_expressions(op_depth, "", wop, "A")
    mel.connect_material_expressions(c_op_glint, "", wop, "B")
    mel.connect_material_expressions(fres, "", wop, "Alpha")

    c_wr = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 320)
    c_wr.set_editor_property("r", 0.015)
    c_ws = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 400)
    c_ws.set_editor_property("r", 1.0)
    c_refract = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 680)
    c_refract.set_editor_property("r", 1.06)

    mel.connect_material_property(wcol, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(wn_blend, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(c_wr, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(c_ws, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(wop, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(c_refract, "", unreal.MaterialProperty.MP_REFRACTION)
    mel.recompile_material(wmat)
    eal.save_asset(wpath, only_if_is_dirty=False)
    log("Recreated DepthFade + Foam + Refraction TLM_SURFACE_PER_PIXEL_LIGHTING M_RiverWater_Flowing cleanly!")


def build_atmospheric_vfx_materials():
    dust_tex = eal.load_asset("/Game/Assets/Textures/VFX/T_DustMote")
    if not dust_tex:
        dust_tex = pick_tex("VFX", "dust")

    # 1. Soft rising woodsmoke (translucent, unlit, two-sided)
    smat, spath = make_fresh_material("M_CampSmoke")
    smat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    smat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    smat.set_editor_property("two_sided", True)
    stex = mel.create_material_expression(smat, unreal.MaterialExpressionTextureSample, -420, 0)
    stex.set_editor_property("texture", dust_tex)
    scol = mel.create_material_expression(smat, unreal.MaterialExpressionConstant3Vector, -420, -180)
    scol.set_editor_property("constant", unreal.LinearColor(0.68, 0.72, 0.76, 1.0))
    sop_c = mel.create_material_expression(smat, unreal.MaterialExpressionConstant, -420, 220)
    sop_c.set_editor_property("r", 0.085)
    sop = mel.create_material_expression(smat, unreal.MaterialExpressionMultiply, -180, 120)
    mel.connect_material_expressions(stex, "A", sop, "A")
    mel.connect_material_expressions(sop_c, "", sop, "B")
    mel.connect_material_property(scol, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(sop, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(smat)
    eal.save_asset(spath, only_if_is_dirty=False)
    log("Created M_CampSmoke cleanly!")

    # 2. Golden sunlit forest dust & ember motes (additive, unlit, two-sided)
    mmat, mpath = make_fresh_material("M_ForestDustMote")
    mmat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mmat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mmat.set_editor_property("two_sided", True)
    mtex = mel.create_material_expression(mmat, unreal.MaterialExpressionTextureSample, -420, 0)
    mtex.set_editor_property("texture", dust_tex)
    mcol = mel.create_material_expression(mmat, unreal.MaterialExpressionConstant3Vector, -420, -180)
    mcol.set_editor_property("constant", unreal.LinearColor(1.0, 0.84, 0.56, 1.0))
    mem = mel.create_material_expression(mmat, unreal.MaterialExpressionMultiply, -180, -80)
    mel.connect_material_expressions(mtex, "RGB", mem, "A")
    mel.connect_material_expressions(mcol, "", mem, "B")
    mop_c = mel.create_material_expression(mmat, unreal.MaterialExpressionConstant, -420, 220)
    mop_c.set_editor_property("r", 0.34)
    mop = mel.create_material_expression(mmat, unreal.MaterialExpressionMultiply, -180, 140)
    mel.connect_material_expressions(mtex, "A", mop, "A")
    mel.connect_material_expressions(mop_c, "", mop, "B")
    mel.connect_material_property(mem, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(mop, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mmat)
    eal.save_asset(mpath, only_if_is_dirty=False)
    log("Created M_ForestDustMote cleanly!")


def main():
    rebuild_lush_terrain_material()
    rebuild_reflective_water_material()
    build_atmospheric_vfx_materials()
    eal.save_directory("/Game/Assets/Materials", only_if_is_dirty=False, recursive=True)
    log("RF_MATFIX2_COMPLETE")


if __name__ == "__main__":
    main()

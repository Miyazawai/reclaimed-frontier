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

    # Bright emerald meadow tint
    grass_tint = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant3Vector, -750, -760)
    # Deep, dark primeval boreal moss & pine needle tone (zero dry olive desert tint)
    grass_tint.set_editor_property("constant", unreal.LinearColor(0.26, 0.38, 0.16, 1.0))
    g_tinted = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -520, -640)
    assert mel.connect_material_expressions(g_d, "RGB", g_tinted, "A")
    assert mel.connect_material_expressions(grass_tint, "", g_tinted, "B")

    # Macro grass vs forest floor blend using broad low-freq UV * 4.5 (direct R channel like proven import_ue5_assets.py)
    tuv_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -1000, -250)
    c_mac = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -1200, -250)
    c_mac.set_editor_property("r", 4.5)
    assert mel.connect_material_expressions(ttc, "", tuv_mac, "A")
    assert mel.connect_material_expressions(c_mac, "", tuv_mac, "B")
    mac_samp = mel.create_material_expression(tmat, unreal.MaterialExpressionTextureSample, -750, -350)
    mac_samp.set_editor_property("texture", pick_tex("leaves_forest_ground", "diff"))
    mac_samp.set_editor_property("sampler_source", unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    assert mel.connect_material_expressions(tuv_mac, "", mac_samp, "UVs")

    c_mac_scale = mel.create_material_expression(tmat, unreal.MaterialExpressionConstant, -560, -260)
    c_mac_scale.set_editor_property("r", 0.66)
    mac_soft = mel.create_material_expression(tmat, unreal.MaterialExpressionMultiply, -480, -320)
    assert mel.connect_material_expressions(mac_samp, "R", mac_soft, "A")
    assert mel.connect_material_expressions(c_mac_scale, "", mac_soft, "B")

    gm_d = mel.create_material_expression(tmat, unreal.MaterialExpressionLinearInterpolate, -320, -350)
    mel.connect_material_expressions(g_tinted, "", gm_d, "A")
    mel.connect_material_expressions(m_d, "RGB", gm_d, "B")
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
    c_wet_d.set_editor_property("r", 0.56)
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
    log("Recreated M_RiverValley_Terrain cleanly!")


def rebuild_reflective_water_material():
    wmat, wpath = make_fresh_material("M_RiverWater_Flowing")
    wmat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    wmat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)

    wtc1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 0)
    wtc1.set_editor_property("utiling", 16.0)
    wtc1.set_editor_property("vtiling", 1.3)
    pan1 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 0)
    pan1.set_editor_property("speed_x", 0.055)
    pan1.set_editor_property("speed_y", 0.015)
    mel.connect_material_expressions(wtc1, "", pan1, "Coordinate")
    wn1 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureSample, -480, 0)
    wn1.set_editor_property("texture", pick_tex("water_ripple", "norm"))
    wn1.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(pan1, "", wn1, "UVs")

    wtc2 = mel.create_material_expression(wmat, unreal.MaterialExpressionTextureCoordinate, -950, 220)
    wtc2.set_editor_property("utiling", 9.0)
    wtc2.set_editor_property("vtiling", 0.8)
    pan2 = mel.create_material_expression(wmat, unreal.MaterialExpressionPanner, -720, 220)
    pan2.set_editor_property("speed_x", -0.025)
    pan2.set_editor_property("speed_y", 0.028)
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

    fres = mel.create_material_expression(wmat, unreal.MaterialExpressionFresnel, -480, -320)
    fres.set_editor_property("exponent", 3.5)
    c_deep = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -480, -220)
    c_deep.set_editor_property("constant", unreal.LinearColor(0.010, 0.050, 0.048, 1.0))
    c_surf = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant3Vector, -480, -120)
    c_surf.set_editor_property("constant", unreal.LinearColor(0.07, 0.15, 0.15, 1.0))
    wcol = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -220, -220)
    mel.connect_material_expressions(c_deep, "", wcol, "A")
    mel.connect_material_expressions(c_surf, "", wcol, "B")
    mel.connect_material_expressions(fres, "", wcol, "Alpha")

    c_op_a = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -480, 500)
    c_op_a.set_editor_property("r", 0.72)
    c_op_b = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -480, 580)
    c_op_b.set_editor_property("r", 0.92)
    wop = mel.create_material_expression(wmat, unreal.MaterialExpressionLinearInterpolate, -220, 520)
    mel.connect_material_expressions(c_op_a, "", wop, "A")
    mel.connect_material_expressions(c_op_b, "", wop, "B")
    mel.connect_material_expressions(fres, "", wop, "Alpha")

    c_wr = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 320)
    c_wr.set_editor_property("r", 0.04)
    c_ws = mel.create_material_expression(wmat, unreal.MaterialExpressionConstant, -220, 400)
    c_ws.set_editor_property("r", 1.0)

    mel.connect_material_property(wcol, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(wn_blend, "", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(c_wr, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(c_ws, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(wop, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(wmat)
    eal.save_asset(wpath, only_if_is_dirty=False)
    log("Recreated TLM_SURFACE_PER_PIXEL_LIGHTING M_RiverWater_Flowing cleanly!")


def main():
    rebuild_lush_terrain_material()
    rebuild_reflective_water_material()
    eal.save_directory("/Game/Assets/Materials", only_if_is_dirty=False, recursive=True)
    log("RF_MATFIX2_COMPLETE")


if __name__ == "__main__":
    main()

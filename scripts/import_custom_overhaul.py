"""Import all 15 custom Blender GLBs, updated UI textures/map, build M_CustomProp_PBR
and M_UI_RadialRing, and patch remaining Nanite material flags (AssetBuilder project).

Run:
UnrealEditor-Cmd.exe D:\ReclaimedFrontier\.scratch\AssetBuilder\ReclaimedFrontier.uproject
    -run=pythonscript -script="D:\ReclaimedFrontier\scripts\import_custom_overhaul.py"
"""
import json
import os
import unreal

RAW_BLENDER = r"D:\ReclaimedFrontier\.scratch\RawAssets\CustomBlender"
RAW_UI = r"D:\ReclaimedFrontier\.scratch\RawAssets\UI_And_VFX"
CATALOG_OUT = r"D:\ReclaimedFrontier\.scratch\AssetBuilder\mesh_catalog.json"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

MAT_DIR = "/Game/Assets/Materials"
CUSTOM_MESH_DIR = "/Game/Assets/Meshes/Custom"
UI_DIR = "/Game/Assets/UI"


def log(msg):
    unreal.log(f"[RF_CUSTOM] {msg}")


TEX_BY_NAME = {}
MAT_BY_NAME = {}


def build_asset_index():
    TEX_BY_NAME.clear()
    MAT_BY_NAME.clear()
    for p in eal.list_assets("/Game/Assets/Textures", recursive=True):
        clean = p.split(".")[0]
        TEX_BY_NAME[clean.rsplit("/", 1)[-1].lower()] = clean
    for p in eal.list_assets("/Game/Assets/Materials", recursive=True):
        clean = p.split(".")[0]
        MAT_BY_NAME[clean.rsplit("/", 1)[-1].lower()] = clean
    log(f"Indexed {len(TEX_BY_NAME)} textures, {len(MAT_BY_NAME)} materials")


def load_tex(name_or_path):
    key = name_or_path.rsplit("/", 1)[-1].lower()
    resolved = TEX_BY_NAME.get(key, name_or_path)
    obj = eal.load_asset(resolved)
    return obj if isinstance(obj, unreal.Texture2D) else None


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
# 1. Import UI & Map Textures
# ---------------------------------------------------------------------------
def import_ui_updates():
    files = [
        "T_UI_ValleyMap_HandDrawn.png",
        "T_UI_CompassBar.png",
        "T_UI_Divider.png",
        "T_UI_CoreBack.png",
        "T_UI_Icon_MapPin.png",
        "T_UI_PanelGradient.png",
        "T_UI_PromptGradient.png",
        "T_UI_TacticalCard.png",
        "T_UI_MinimapFrame.png",
        "T_UI_SlotFrame.png",
        "T_UI_SlotSelected.png",
        # All 27 photorealistic 3A survival item icons
        "T_UI_Item_Arrow.png",
        "T_UI_Item_Bandage.png",
        "T_UI_Item_Berry.png",
        "T_UI_Item_Bone.png",
        "T_UI_Item_Bow.png",
        "T_UI_Item_Campfire.png",
        "T_UI_Item_CookedMeat.png",
        "T_UI_Item_FireDrill.png",
        "T_UI_Item_Herb.png",
        "T_UI_Item_IronAxe.png",
        "T_UI_Item_IronIngot.png",
        "T_UI_Item_IronOre.png",
        "T_UI_Item_Leather.png",
        "T_UI_Item_Log.png",
        "T_UI_Item_Pack.png",
        "T_UI_Item_RawMeat.png",
        "T_UI_Item_Rope.png",
        "T_UI_Item_Spear.png",
        "T_UI_Item_Splint.png",
        "T_UI_Item_Stew.png",
        "T_UI_Item_Stick.png",
        "T_UI_Item_Stone.png",
        "T_UI_Item_StoneAxe.png",
        "T_UI_Item_Tarp.png",
        "T_UI_Item_Torch.png",
        "T_UI_Item_Vine.png",
        "T_UI_Item_Water.png",
    ]
    srcs = [os.path.join(RAW_UI, f) for f in files if os.path.exists(os.path.join(RAW_UI, f))]
    import_files(srcs, UI_DIR)
    for f in files:
        asset_path = f"{UI_DIR}/{os.path.splitext(f)[0]}"
        tex = load_tex(asset_path)
        if tex:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
            tex.set_editor_property("srgb", True)
            eal.save_asset(asset_path, only_if_is_dirty=False)
            log(f"Configured UI texture: {asset_path}")

    # Also import VFX foam + neutral weathered concrete diffuse into /Game/Assets/Textures
    foam_src = os.path.join(RAW_UI, "T_WaterFoam.png")
    if os.path.exists(foam_src):
        import_files([foam_src], "/Game/Assets/Textures/VFX")
        foam_tex = load_tex("/Game/Assets/Textures/VFX/T_WaterFoam")
        if foam_tex:
            foam_tex.set_editor_property("srgb", True)
            eal.save_asset("/Game/Assets/Textures/VFX/T_WaterFoam", only_if_is_dirty=False)
            log("Configured /Game/Assets/Textures/VFX/T_WaterFoam")
    conc_src = os.path.join(RAW_UI, "T_WeatheredConcrete_D.png")
    if os.path.exists(conc_src):
        import_files([conc_src], "/Game/Assets/Textures")
        conc_tex = load_tex("/Game/Assets/Textures/T_WeatheredConcrete_D")
        if conc_tex:
            conc_tex.set_editor_property("srgb", True)
            eal.save_asset("/Game/Assets/Textures/T_WeatheredConcrete_D", only_if_is_dirty=False)
            TEX_BY_NAME["t_weatheredconcrete_d"] = "/Game/Assets/Textures/T_WeatheredConcrete_D"
            log("Configured /Game/Assets/Textures/T_WeatheredConcrete_D")


# ---------------------------------------------------------------------------
# 2. Build Custom PBR Prop Master Material + UI Radial Ring Material
# ---------------------------------------------------------------------------
def fresh_material(name):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    return mat, path


def build_custom_pbr_master():
    mat, path = fresh_material("M_CustomProp_PBR")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_static_lighting", True)
    mat.set_editor_property("used_with_nanite", True)

    diff = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, -250)
    diff.set_editor_property("parameter_name", "DiffTex")
    diff.set_editor_property("texture", load_tex("/Game/Assets/Textures/brown_planks_04_Diffuse"))

    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 0)
    tint.set_editor_property("parameter_name", "TintColor")
    tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))

    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -380, -140)
    mel.connect_material_expressions(diff, "RGB", mul, "A")
    mel.connect_material_expressions(tint, "RGB", mul, "B")

    norm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 220)
    norm.set_editor_property("parameter_name", "NormTex")
    norm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    norm.set_editor_property("texture", load_tex("/Game/Assets/Textures/brown_planks_04_nor_gl"))

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -400, 320)
    rough.set_editor_property("parameter_name", "Roughness")
    rough.set_editor_property("default_value", 0.78)

    metal = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -400, 440)
    metal.set_editor_property("parameter_name", "Metallic")
    metal.set_editor_property("default_value", 0.0)

    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(norm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)

    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    log("Built M_CustomProp_PBR")
    return mat


def make_custom_input(name):
    inp = unreal.CustomInput()
    inp.set_editor_property("input_name", name)
    return inp


def build_ui_radial_ring_material():
    mat, path = fresh_material("M_UI_RadialRing")
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_UI)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -820, -180)
    prog = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -820, -40)
    prog.set_editor_property("parameter_name", "Progress")
    prog.set_editor_property("default_value", 0.85)

    rcol = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -820, 100)
    rcol.set_editor_property("parameter_name", "RingColor")
    rcol.set_editor_property("default_value", unreal.LinearColor(0.92, 0.72, 0.36, 1.0))

    tcol = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -820, 260)
    tcol.set_editor_property("parameter_name", "TrackColor")
    tcol.set_editor_property("default_value", unreal.LinearColor(0.22, 0.22, 0.22, 1.0))

    # Color HLSL node (CMOT_Float3)
    hlsl_col = (
        "float2 p = UV - float2(0.5, 0.5);\n"
        "float ang = atan2(p.x, -p.y);\n"
        "if (ang < 0.0) ang += 6.2831853;\n"
        "float frac_ang = ang / 6.2831853;\n"
        "float active = (Progress >= 0.998) ? 1.0 : ((Progress <= 0.002) ? 0.0 : (1.0 - smoothstep(Progress - 0.012, Progress + 0.004, frac_ang)));\n"
        "return lerp(TrackColor.rgb, RingColor.rgb, active);\n"
    )
    c_col = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -420, -120)
    c_col.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    c_col.set_editor_property("code", hlsl_col)
    c_col.set_editor_property("inputs", [make_custom_input("UV"), make_custom_input("Progress"), make_custom_input("RingColor"), make_custom_input("TrackColor")])
    mel.connect_material_expressions(uv, "", c_col, "UV")
    mel.connect_material_expressions(prog, "", c_col, "Progress")
    mel.connect_material_expressions(rcol, "RGBA", c_col, "RingColor")
    mel.connect_material_expressions(tcol, "RGBA", c_col, "TrackColor")

    # Opacity HLSL node (CMOT_Float1)
    hlsl_op = (
        "float2 p = UV - float2(0.5, 0.5);\n"
        "float r = length(p);\n"
        "float ring_sdf = abs(r - 0.435) - 0.048;\n"
        "float ring_mask = 1.0 - smoothstep(-0.018, 0.014, ring_sdf);\n"
        "float ang = atan2(p.x, -p.y);\n"
        "if (ang < 0.0) ang += 6.2831853;\n"
        "float frac_ang = ang / 6.2831853;\n"
        "float active = (Progress >= 0.998) ? 1.0 : ((Progress <= 0.002) ? 0.0 : (1.0 - smoothstep(Progress - 0.012, Progress + 0.004, frac_ang)));\n"
        "return ring_mask * lerp(0.28, 0.95, active);\n"
    )
    c_op = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -420, 140)
    c_op.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    c_op.set_editor_property("code", hlsl_op)
    c_op.set_editor_property("inputs", [make_custom_input("UV"), make_custom_input("Progress")])
    mel.connect_material_expressions(uv, "", c_op, "UV")
    mel.connect_material_expressions(prog, "", c_op, "Progress")

    mel.connect_material_property(c_col, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(c_op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    log("Built M_UI_RadialRing (MD_UI + BLEND_TRANSLUCENT)")
    return mat


def get_or_make_pbr_mi(name, master, diff_path, nor_path, tint=(1, 1, 1, 1), rough=0.80, metal=0.0):
    folder = f"{MAT_DIR}/Custom"
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        mi = eal.load_asset(path)
    else:
        mi = asset_tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", master)
    if diff_path and load_tex(diff_path):
        mel.set_material_instance_texture_parameter_value(mi, "DiffTex", load_tex(diff_path))
    if nor_path and load_tex(nor_path):
        mel.set_material_instance_texture_parameter_value(mi, "NormTex", load_tex(nor_path))
    mel.set_material_instance_vector_parameter_value(mi, "TintColor", unreal.LinearColor(*tint))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
    mel.update_material_instance(mi)
    eal.save_asset(path, only_if_is_dirty=False)
    return mi


def make_slot_palette(master):
    flame_path = MAT_BY_NAME.get("m_flameemissive", "/Game/Assets/Materials/M_FlameEmissive")
    water_path = MAT_BY_NAME.get("m_water", MAT_BY_NAME.get("m_creekwater", "/Game/Assets/Materials/M_Water"))
    flame = eal.load_asset(flame_path) if eal.does_asset_exist(flame_path) else None
    water = eal.load_asset(water_path) if eal.does_asset_exist(water_path) else None
    return {
        "weatheredtimber": get_or_make_pbr_mi(
            "MI_Custom_Timber", master,
            "/Game/Assets/Textures/brown_planks_04_Diffuse",
            "/Game/Assets/Textures/brown_planks_04_nor_gl",
            tint=(0.56, 0.46, 0.36, 1.0), rough=0.86, metal=0.0),
        "roofshingles": get_or_make_pbr_mi(
            "MI_Custom_RoofShingles", master,
            "/Game/Assets/Textures/brown_planks_04_Diffuse",
            "/Game/Assets/Textures/brown_planks_04_nor_gl",
            tint=(0.24, 0.20, 0.17, 1.0), rough=0.88, metal=0.0),
        "barkthatch": get_or_make_pbr_mi(
            "MI_Custom_BarkThatch", master,
            "/Game/Assets/Textures/bark_brown_02_Diffuse",
            "/Game/Assets/Textures/bark_brown_02_nor_gl",
            tint=(0.88, 0.78, 0.68, 1.0), rough=0.90, metal=0.0),
        "stonemasonry": get_or_make_pbr_mi(
            "MI_Custom_Stone", master,
            "/Game/Assets/Textures/aerial_rocks_02_Diffuse",
            "/Game/Assets/Textures/aerial_rocks_02_nor_gl",
            tint=(0.86, 0.84, 0.80, 1.0), rough=0.90, metal=0.0),
        "concretebunker": get_or_make_pbr_mi(
            "MI_Custom_ConcreteBunker", master,
            "/Game/Assets/Textures/T_WeatheredConcrete_D",
            "/Game/Assets/Textures/concrete_moss_nor_gl",
            tint=(0.88, 0.89, 0.90, 1.0), rough=0.86, metal=0.0),
        "mossystone": get_or_make_pbr_mi(
            "MI_Custom_MossyStone", master,
            "/Game/Assets/Textures/mossy_rock_diff_2k",
            "/Game/Assets/Textures/mossy_rock_nor_gl_2k",
            tint=(0.85, 0.90, 0.80, 1.0), rough=0.92, metal=0.0),
        "firedclay": get_or_make_pbr_mi(
            "MI_Custom_FiredClay", master,
            "/Game/Assets/Textures/aerial_rocks_02_Diffuse",
            "/Game/Assets/Textures/aerial_rocks_02_nor_gl",
            tint=(0.95, 0.56, 0.38, 1.0), rough=0.86, metal=0.0),
        "forgediron": get_or_make_pbr_mi(
            "MI_Custom_ForgedIron", master,
            "/Game/Assets/Textures/corrugated_iron_02_Diffuse",
            "/Game/Assets/Textures/corrugated_iron_02_nor_gl",
            tint=(0.35, 0.36, 0.38, 1.0), rough=0.45, metal=0.85),
        "rustedsteel": get_or_make_pbr_mi(
            "MI_Custom_RustedSteel", master,
            "/Game/Assets/Textures/corrugated_iron_02_Diffuse",
            "/Game/Assets/Textures/corrugated_iron_02_nor_gl",
            tint=(0.72, 0.54, 0.44, 1.0), rough=0.66, metal=0.62),
        "canvashide": get_or_make_pbr_mi(
            "MI_Custom_CanvasHide", master,
            "/Game/Assets/Textures/fabric_leather_01_Diffuse",
            "/Game/Assets/Textures/fabric_leather_01_nor_gl",
            tint=(0.92, 0.84, 0.70, 1.0), rough=0.86, metal=0.0),
        "deercoat": get_or_make_pbr_mi(
            "MI_Custom_DeerCoat", master,
            "/Game/Assets/Textures/fabric_leather_01_Diffuse",
            "/Game/Assets/Textures/fabric_leather_01_nor_gl",
            tint=(0.95, 0.64, 0.36, 1.0), rough=0.78, metal=0.0),
        "antlerbone": get_or_make_pbr_mi(
            "MI_Custom_AntlerBone", master,
            "/Game/Assets/Textures/fabric_leather_01_Diffuse",
            "/Game/Assets/Textures/fabric_leather_01_nor_gl",
            tint=(1.35, 1.25, 1.08, 1.0), rough=0.68, metal=0.0),
        "wolffur": get_or_make_pbr_mi(
            "MI_Custom_WolfFur", master,
            "/Game/Assets/Textures/fabric_leather_01_Diffuse",
            "/Game/Assets/Textures/fabric_leather_01_nor_gl",
            tint=(0.55, 0.54, 0.52, 1.0), rough=0.85, metal=0.0),
        "rabbitfur": get_or_make_pbr_mi(
            "MI_Custom_RabbitFur", master,
            "/Game/Assets/Textures/fabric_leather_01_Diffuse",
            "/Game/Assets/Textures/fabric_leather_01_nor_gl",
            tint=(0.95, 0.78, 0.60, 1.0), rough=0.86, metal=0.0),
        "darkhoof": get_or_make_pbr_mi(
            "MI_Custom_DarkHoof", master,
            "/Game/Assets/Textures/fabric_leather_01_Diffuse",
            "/Game/Assets/Textures/fabric_leather_01_nor_gl",
            tint=(0.18, 0.16, 0.15, 1.0), rough=0.45, metal=0.0),
        "bridgeasphalt": get_or_make_pbr_mi(
            "MI_Custom_BridgeAsphalt", master,
            "/Game/Assets/Textures/aerial_rocks_02_Diffuse",
            "/Game/Assets/Textures/aerial_rocks_02_nor_gl",
            tint=(0.20, 0.21, 0.22, 1.0), rough=0.84, metal=0.0),
        "bridgepaint": get_or_make_pbr_mi(
            "MI_Custom_BridgePaint", master,
            "/Game/Assets/Textures/aerial_rocks_02_Diffuse",
            "/Game/Assets/Textures/aerial_rocks_02_nor_gl",
            tint=(0.92, 0.68, 0.22, 1.0), rough=0.76, metal=0.0),
        "ropelashing": get_or_make_pbr_mi(
            "MI_Custom_RopeLashing", master,
            "/Game/Assets/Textures/fabric_leather_01_Diffuse",
            "/Game/Assets/Textures/fabric_leather_01_nor_gl",
            tint=(0.64, 0.52, 0.34, 1.0), rough=0.90, metal=0.0),
        "emissiveember": flame if flame else get_or_make_pbr_mi("MI_Custom_EmberFallback", master, None, None, tint=(1.0, 0.35, 0.05, 1.0), rough=0.3),
        "darkwater": water if water else get_or_make_pbr_mi("MI_Custom_DarkWaterFallback", master, None, None, tint=(0.08, 0.16, 0.22, 1.0), rough=0.08),
    }


def make_extra_gameplay_mis(master):
    get_or_make_pbr_mi(
        "MI_MeatRaw", master,
        "/Game/Assets/Textures/fabric_leather_01_Diffuse",
        "/Game/Assets/Textures/fabric_leather_01_nor_gl",
        tint=(0.86, 0.22, 0.18, 1.0), rough=0.45, metal=0.0)
    get_or_make_pbr_mi(
        "MI_MeatCooked", master,
        "/Game/Assets/Textures/fabric_leather_01_Diffuse",
        "/Game/Assets/Textures/fabric_leather_01_nor_gl",
        tint=(0.68, 0.32, 0.14, 1.0), rough=0.52, metal=0.0)
    get_or_make_pbr_mi(
        "MI_MeatBurnt", master,
        "/Game/Assets/Textures/bark_brown_02_Diffuse",
        "/Game/Assets/Textures/bark_brown_02_nor_gl",
        tint=(0.12, 0.10, 0.10, 1.0), rough=0.92, metal=0.0)
    get_or_make_pbr_mi(
        "MI_BloodDrop", master,
        "/Game/Assets/Textures/fabric_leather_01_Diffuse",
        None,
        tint=(0.62, 0.04, 0.04, 1.0), rough=0.22, metal=0.0)


# ---------------------------------------------------------------------------
# 3. Import All 15 Blender GLBs into /Game/Assets/Meshes/Custom/<MeshName>/
# ---------------------------------------------------------------------------
def import_custom_meshes(palette):
    glbs = sorted(f for f in os.listdir(RAW_BLENDER) if f.lower().endswith(".glb"))
    for fname in glbs:
        mname = os.path.splitext(fname)[0]
        dest = f"{CUSTOM_MESH_DIR}/{mname}"
        src = os.path.join(RAW_BLENDER, fname)
        import_files([src], dest)

        # Find imported StaticMesh inside dest and rebind slots + Nanite
        for asset_path in eal.list_assets(dest, recursive=True):
            sm = eal.load_asset(asset_path)
            if not isinstance(sm, unreal.StaticMesh):
                continue
            mats = sm.get_editor_property("static_materials")
            for idx, smat in enumerate(mats):
                slot = str(smat.get_editor_property("material_slot_name")).lower()
                bound = None
                for key, mi in palette.items():
                    if key in slot:
                        bound = mi
                        break
                if bound:
                    sm.set_material(idx, bound)
            ns = sm.get_editor_property("nanite_settings")
            low_name = mname.lower()
            disable_nanite = any(k in low_name for k in (
                "wildlife", "_deer_", "_wolf_", "_rabbit_", "weapon_", "roastrack",
                "roastmeat", "canteen", "bandage", "woodchip", "felledlog",
                "huntercabin", "mineentrance", "downedpylon", "heliwreck", "bonealtar", "radioconsole",
                "highwaybridge", "cryovault", "leanto"
            ))
            ns.set_editor_property("enabled", not disable_nanite)
            if not disable_nanite and hasattr(unreal, "NaniteShapePreservation"):
                ns.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
            sm.set_editor_property("nanite_settings", ns)
            eal.save_asset(asset_path, only_if_is_dirty=False)
            log(f"Imported & bound custom mesh {asset_path} (nanite={not disable_nanite}, slots={len(mats)})")


# ---------------------------------------------------------------------------
# 4. Eliminate Any Remaining "missing usage flag Nanite" Material Warnings
# ---------------------------------------------------------------------------
def fix_remaining_nanite_flags():
    patched = 0
    disabled_small = 0
    # 1. Walk every material/parent inside /Game/Assets and set Nanite+ISM flags
    for search_dir in ("/Game/Assets/Materials", "/Game/Assets/Meshes"):
        if not eal.does_directory_exist(search_dir):
            continue
        for asset_path in eal.list_assets(search_dir, recursive=True):
            obj = eal.load_asset(asset_path)
            base_mat = None
            if isinstance(obj, unreal.Material):
                base_mat = obj
            elif isinstance(obj, unreal.MaterialInstance):
                base_mat = obj.get_base_material()
            if base_mat and base_mat.get_path_name().startswith("/Game/"):
                if base_mat.get_editor_property("material_domain") == unreal.MaterialDomain.MD_SURFACE:
                    if not base_mat.get_editor_property("used_with_nanite") or not base_mat.get_editor_property("used_with_instanced_static_meshes"):
                        base_mat.set_editor_property("used_with_nanite", True)
                        base_mat.set_editor_property("used_with_instanced_static_meshes", True)
                        mel.recompile_material(base_mat)
                        eal.save_asset(base_mat.get_path_name().split(".")[0], only_if_is_dirty=False)
                        patched += 1

    # 2. Keep Nanite OFF on small/interchange props and lightweight ground plants (crisp hardware alpha cards),
    #    while enabling Nanite + PRESERVE_AREA on all 10 hero tree species (r.Nanite.AllowMaskedMaterials=1 keeps needles/leaves intact!).
    SMALL_PROP_HINTS = (
        "power_box", "security_light", "covered_car", "military_crate", "ammo_box",
        "medical_box", "metal_toolbox", "hatchet", "handsaw", "stone_fire_pit",
        "pot_enamel", "woodentable", "cross_pein_hammer", "ceramic_pot", "planter_box",
        "modular_fort", "modular_wooden_pier", "concrete_road_barrier", "roller_shutter", "rollershutter",
    )
    NON_NANITE_FOLIAGE_HINTS = (
        "shrub", "fern", "grass", "nettle", "calathea", "anthurium", "periwinkle", "bush",
    )
    TREE_NANITE_HINTS = (
        "fir_tree", "pine_tree", "fir_sapling", "pine_sapling",
        "island_tree", "tree_small", "jacaranda",
    )
    for asset_path in eal.list_assets("/Game/Assets/Meshes", recursive=True):
        low = asset_path.lower()
        if "/custom/" in low:
            continue
        if any(h in low for h in SMALL_PROP_HINTS) or any(h in low for h in NON_NANITE_FOLIAGE_HINTS):
            sm = eal.load_asset(asset_path)
            if isinstance(sm, unreal.StaticMesh):
                ns = sm.get_editor_property("nanite_settings")
                if ns.get_editor_property("enabled"):
                    ns.set_editor_property("enabled", False)
                    sm.set_editor_property("nanite_settings", ns)
                    eal.save_asset(asset_path, only_if_is_dirty=False)
                    disabled_small += 1
                    if disabled_small % 6 == 0:
                        unreal.SystemLibrary.collect_garbage()
        elif any(h in low for h in TREE_NANITE_HINTS):
            sm = eal.load_asset(asset_path)
            if isinstance(sm, unreal.StaticMesh):
                ns = sm.get_editor_property("nanite_settings")
                if not ns.get_editor_property("enabled"):
                    ns.set_editor_property("enabled", True)
                    if hasattr(unreal, "NaniteShapePreservation"):
                        ns.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
                    sm.set_editor_property("nanite_settings", ns)
                    eal.save_asset(asset_path, only_if_is_dirty=False)
                    disabled_small += 1
                    if disabled_small % 6 == 0:
                        unreal.SystemLibrary.collect_garbage()
    unreal.SystemLibrary.collect_garbage()
    log(f"Patched Nanite+ISM flags on {patched} base materials, disabled Nanite on {disabled_small} small/interchange props")


def dump_catalog():
    out = {}
    idx = 0
    for asset_path in sorted(eal.list_assets("/Game/Assets/Meshes", recursive=True)):
        sm = eal.load_asset(asset_path)
        if not isinstance(sm, unreal.StaticMesh):
            continue
        b = sm.get_bounds()
        out[asset_path] = {
            "origin": [round(float(b.origin.x), 2), round(float(b.origin.y), 2), round(float(b.origin.z), 2)],
            "extent": [round(float(b.box_extent.x), 2), round(float(b.box_extent.y), 2), round(float(b.box_extent.z), 2)],
            "nanite": bool(sm.get_editor_property("nanite_settings").get_editor_property("enabled")),
        }
        idx += 1
        if idx % 15 == 0:
            unreal.SystemLibrary.collect_garbage()
    with open(CATALOG_OUT, "w", encoding="utf-8") as fh:
        json.dump(out, fh, indent=2)
    log(f"Updated catalog with {len(out)} meshes -> {CATALOG_OUT}")


if __name__ == "__main__":
    build_asset_index()
    if os.environ.get("RF_SKIP_REIMPORT") != "1":
        import_ui_updates()
    pbr_master = build_custom_pbr_master()
    build_ui_radial_ring_material()
    palette = make_slot_palette(pbr_master)
    make_extra_gameplay_mis(pbr_master)
    if os.environ.get("RF_SKIP_REIMPORT") != "1" and os.environ.get("RF_SKIP_GLBS") != "1":
        import_custom_meshes(palette)
    fix_remaining_nanite_flags()
    dump_catalog()
    log("=== CUSTOM OVERHAUL IMPORT COMPLETE ===")

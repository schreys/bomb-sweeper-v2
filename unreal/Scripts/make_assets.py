"""Run inside the Unreal editor: imports the textures and creates the materials and the empty map."""
import unreal
from pathlib import Path

tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.MaterialEditingLibrary
SOURCE = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "Textures"


def import_textures():
    for png in sorted(SOURCE.glob("*.png")):
        task = unreal.AssetImportTask()
        task.filename = str(png)
        task.destination_path = "/Game/Textures"
        task.automated = True
        task.replace_existing = True
        task.save = False
        tools.import_asset_tasks([task])
        path = f"/Game/Textures/{png.stem}"
        if png.stem.endswith("_N"):
            texture = unreal.EditorAssetLibrary.load_asset(path)
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            texture.set_editor_property("srgb", False)
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)


def new_material(name):
    path = f"/Game/Materials/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())


def node(material, kind, y, name=None):
    expression = lib.create_material_expression(material, kind, -500, y)
    if name:
        expression.set_editor_property("parameter_name", name)
    return expression


def multiply(material, a, a_pin, b):
    result = lib.create_material_expression(material, unreal.MaterialExpressionMultiply, -250, 0)
    lib.connect_material_expressions(a, a_pin, result, "A")
    lib.connect_material_expressions(b, "", result, "B")
    return result


def finish(material):
    lib.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(material.get_path_name().split(".")[0])


def make_glow():
    material = new_material("M_Glow")
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    color = node(material, unreal.MaterialExpressionVectorParameter, 0, "Color")
    glow = node(material, unreal.MaterialExpressionScalarParameter, 250, "Glow")
    glow.set_editor_property("default_value", 1.0)
    lib.connect_material_property(multiply(material, color, "", glow), "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(material)


def make_surface():
    material = new_material("M_Surface")
    albedo = node(material, unreal.MaterialExpressionTextureSampleParameter2D, -200, "Albedo")
    albedo.set_editor_property("texture", unreal.EditorAssetLibrary.load_asset("/Game/Textures/T_Concrete"))
    normal = node(material, unreal.MaterialExpressionTextureSampleParameter2D, 500, "Normal")
    normal.set_editor_property("texture", unreal.EditorAssetLibrary.load_asset("/Game/Textures/T_Concrete_N"))
    normal.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    color = node(material, unreal.MaterialExpressionVectorParameter, 50, "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    lib.connect_material_property(multiply(material, albedo, "RGB", color), "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(normal, "RGB", unreal.MaterialProperty.MP_NORMAL)
    for name, value, prop, y in (("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC, 250),
                                 ("Roughness", 0.7, unreal.MaterialProperty.MP_ROUGHNESS, 350)):
        scalar = node(material, unreal.MaterialExpressionScalarParameter, y, name)
        scalar.set_editor_property("default_value", value)
        lib.connect_material_property(scalar, "", prop)
    finish(material)


import_textures()
make_glow()
make_surface()
if not unreal.EditorAssetLibrary.does_asset_exist("/Game/Maps/Tunnel"):
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    levels.new_level("/Game/Maps/Tunnel")
    levels.save_current_level()
unreal.log("TunnelRescue assets ready")

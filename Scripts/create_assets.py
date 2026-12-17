"""Creates the materials, default house rules and level for GullCricket.

Run it again to rebuild them from scratch:
  UnrealEditor-Cmd GullCricket.uproject -run=pythonscript -script="<full path to this file>"
"""

import unreal

tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def new_asset(name, folder, asset_class, factory):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    asset = tools.create_asset(name, folder, asset_class, factory)
    if not asset:
        raise RuntimeError(f"could not create {path}")
    return asset


def vector_param(material, name, default, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -700, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def scalar_param(material, name, default, y):
    node = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -700, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", default)
    return node


def make_surface():
    material = new_asset("M_Surface", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    color = vector_param(material, "Color", unreal.LinearColor(0.5, 0.5, 0.5, 1.0), 0)
    glow = scalar_param(material, "Glow", 0.0, 250)
    roughness = scalar_param(material, "Roughness", 0.85, 400)
    emissive = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -350, 200)
    mel.connect_material_expressions(color, "", emissive, "A")
    mel.connect_material_expressions(glow, "", emissive, "B")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    assets.save_loaded_asset(material)


def make_net():
    material = new_asset("M_Net", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)

    color = vector_param(material, "Color", unreal.LinearColor(0.7, 0.8, 0.9, 1.0), 0)
    opacity = scalar_param(material, "Opacity", 0.45, 250)
    fill = scalar_param(material, "Fill", 0.0, 400)
    position = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -950, 550)
    truncate = mel.create_material_expression(material, unreal.MaterialExpressionTruncateLWC, -700, 550)
    normal = mel.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, -700, 700)
    mel.connect_material_expressions(position, "", truncate, "")

    # Square netting every 25 cm on whichever two axes lie in the panel. Lines stay at least a pixel wide.
    grid = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -350, 400)
    grid.set_editor_property("description", "NetGrid")
    grid.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    inputs = []
    for name in ("P", "N", "Opacity", "Fill"):
        item = unreal.CustomInput()
        item.set_editor_property("input_name", name)
        inputs.append(item)
    grid.set_editor_property("inputs", inputs)
    grid.set_editor_property("code", "\n".join([
        "float3 Q = P / 25.0;",
        "float3 D = 0.5 - abs(frac(Q) - 0.5);",
        "float3 W = max(fwidth(Q), 1e-4);",
        "float3 Lines = (1.0 - smoothstep(0.03, 0.03 + W, D)) * saturate(0.06 / W);",
        "float3 InPanel = step(abs(N), 0.5);",
        "float3 L = Lines * InPanel;",
        "return saturate(max(L.x, max(L.y, L.z)) * Opacity + Fill);",
    ]))
    mel.connect_material_expressions(truncate, "", grid, "P")
    mel.connect_material_expressions(normal, "", grid, "N")
    mel.connect_material_expressions(opacity, "", grid, "Opacity")
    mel.connect_material_expressions(fill, "", grid, "Fill")

    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(grid, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(material)
    assets.save_loaded_asset(material)


def make_rules():
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.HouseRulesAsset)
    rules = new_asset("DA_HouseRules_Default", "/Game/Data", unreal.HouseRulesAsset, factory)
    assets.save_loaded_asset(rules)


def make_level():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    path = "/Game/Maps/L_Box"
    if assets.does_asset_exist(path):
        levels.load_level("/Engine/Maps/Entry")
        assets.delete_asset(path)
    if not levels.new_level(path):
        raise RuntimeError("could not create the level")

    def spawn(actor_class, label, location=(0, 0, 0), rotation=(0, 0, 0)):
        actor = actors.spawn_actor_from_class(
            actor_class, unreal.Vector(*location), unreal.Rotator(roll=rotation[0], pitch=rotation[1], yaw=rotation[2]))
        actor.set_actor_label(label)
        return actor

    spawn(unreal.BoxArena, "BoxArena")
    spawn(unreal.PlayerStart, "PlayerStart", (-200, 0, 100))

    sun = spawn(unreal.DirectionalLight, "Sun", (0, 0, 1500), (0, -38, 55))
    light = sun.get_component_by_class(unreal.DirectionalLightComponent)
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_editor_property("intensity", 6.0)
    light.set_editor_property("light_color", unreal.Color(r=255, g=226, b=190, a=255))
    light.set_editor_property("atmosphere_sun_light", True)
    light.set_editor_property("dynamic_shadow_distance_movable_light", 6000.0)

    spawn(unreal.SkyAtmosphere, "SkyAtmosphere")

    sky = spawn(unreal.SkyLight, "SkyLight", (0, 0, 800))
    sky_light = sky.get_component_by_class(unreal.SkyLightComponent)
    sky_light.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_light.set_editor_property("real_time_capture", True)
    sky_light.set_editor_property("intensity", 2.1)

    if not levels.save_current_level():
        raise RuntimeError("could not save the level")


make_surface()
make_net()
make_rules()
make_level()
unreal.log("GullCricket assets created")

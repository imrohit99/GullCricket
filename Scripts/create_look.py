"""Imports the free textures, models and sounds, and builds the materials that use them.

The downloaded files are not kept in the repo. docs/ASSETS.md lists where each one came from.
Run it like create_assets.py, with GULL_RAW set to the folder holding the downloads:
  ambientcg/<name>/*.jpg, megascans/<name>/*.jpg, polyhaven/<name>/*.gltf, models/*.obj, sounds/*.wav
Add --materials-only to rebuild just the materials, or --megascans-only for the Quixel textures and the materials.
It replaces what it made before, so do not run it after editing these assets by hand.
"""

import glob
import os

import unreal

RAW = os.environ["GULL_RAW"]
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def import_file(path, folder, name):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    tools.import_asset_tasks([task])
    return [str(p) for p in task.get_editor_property("imported_object_paths")]


# Each Quixel folder name, and the short name its textures get in the game.
MEGASCANS = {
    "grass_cut_pjxmz0": "GrassCut",
    "thai_packed_clay_road_teemddvk": "PackedClay",
    "cobblestone_thzicgraw": "Cobblestone",
    "brick_wall_worn_sexkaitb": "BrickWorn",
    "brick_wall_thqjdc2g": "BrickPainted",
    "cracked_wall_plaster_ti2ifacfw": "PlasterCracked",
    "damaged_wall_plaster_ubhkefscw": "PlasterDamaged",
}


def import_texture(path, name, short, flip_green=False):
    """short is D for colour, N for a normal map and R for roughness."""
    made = import_file(path, "/Game/Textures", f"T_{name}_{short}")
    if not made:
        raise RuntimeError(f"could not import {path}")
    texture = unreal.load_asset(made[0])
    texture.set_editor_property("srgb", short == "D")
    if short == "N":
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        texture.set_editor_property("flip_green_channel", flip_green)
    elif short == "R":
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    assets.save_loaded_asset(texture)


def import_textures():
    for folder in sorted(glob.glob(f"{RAW}/ambientcg/*")):
        name = os.path.basename(folder)
        for kind, short in (("Color", "D"), ("NormalDX", "N"), ("Roughness", "R")):
            import_texture(f"{folder}/{name}_1K-JPG_{kind}.jpg", name, short)


def import_megascans():
    for folder, name in MEGASCANS.items():
        for kind, short in (("BaseColor", "D"), ("Normal", "N"), ("Roughness", "R")):
            found = glob.glob(f"{RAW}/megascans/{folder}/*_1K_{kind}.jpg")
            if not found:
                raise RuntimeError(f"{folder} has no {kind}")
            # These normal maps have green pointing up, and Unreal expects it pointing down.
            import_texture(found[0], name, short, flip_green=True)


def import_models():
    for path in sorted(glob.glob(f"{RAW}/polyhaven/*/*.gltf")):
        name = os.path.basename(os.path.dirname(path))
        made = import_file(path, f"/Game/Props/{name}", name)
        unreal.log(f"GULL model {name}: {made}")
    for path in sorted(glob.glob(f"{RAW}/models/*.obj")):
        name = os.path.splitext(os.path.basename(path))[0]
        made = import_file(path, "/Game/Meshes", name)
        unreal.log(f"GULL mesh {name}: {made}")


def import_sounds():
    for path in sorted(glob.glob(f"{RAW}/sounds/*.wav")):
        name = os.path.splitext(os.path.basename(path))[0]
        made = import_file(path, "/Game/Sounds", name)
        unreal.log(f"GULL sound {name}: {made}")


class Graph:
    """A short way to write material graphs."""

    def __init__(self, name):
        path = f"/Game/Materials/{name}"
        if assets.does_asset_exist(path):
            assets.delete_asset(path)
        self.material = tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
        self.row = 0

    def node(self, node_class, **settings):
        self.row += 180
        made = mel.create_material_expression(self.material, node_class, -900 + (self.row // 1800) * 250, self.row % 1800)
        for key, value in settings.items():
            made.set_editor_property(key, value)
        return made

    def scalar(self, name, default):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=default)

    def color(self, name, r, g, b):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1.0))

    def custom(self, code, size, **inputs):
        node = self.node(unreal.MaterialExpressionCustom)
        node.set_editor_property("code", code)
        node.set_editor_property("output_type", getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{size}"))
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        node.set_editor_property("inputs", pins)
        for name, source in inputs.items():
            self.link(source, node, name)
        return node

    def link(self, source, target, pin=""):
        output = ""
        if isinstance(source, tuple):
            source, output = source
        if not mel.connect_material_expressions(source, output, target, pin):
            raise RuntimeError(f"could not connect {source.get_name()} to {target.get_name()} {pin}")

    def texture(self, name, default, uv, kind):
        sampler = {
            "D": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
            "N": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
            "R": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
        }[kind]
        node = self.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name,
                         texture=unreal.load_asset(f"/Game/Textures/{default}"), sampler_type=sampler)
        self.link(uv, node, "UVs")
        return node

    def finish(self, **outputs):
        names = {"color": "MP_BASE_COLOR", "normal": "MP_NORMAL", "roughness": "MP_ROUGHNESS", "emissive": "MP_EMISSIVE_COLOR", "specular": "MP_SPECULAR"}
        for key, source in outputs.items():
            output = ""
            if isinstance(source, tuple):
                source, output = source
            if not mel.connect_material_property(source, output, getattr(unreal.MaterialProperty, names[key])):
                raise RuntimeError(f"could not connect {key}")
        mel.recompile_material(self.material)
        assets.save_loaded_asset(self.material)


def box_uv(graph):
    """Texture coordinates in cm for a scaled cube, flat on each face, so nothing stretches."""
    position = graph.node(unreal.MaterialExpressionLocalPosition)
    normal_ws = graph.node(unreal.MaterialExpressionVertexNormalWS)
    normal = graph.node(unreal.MaterialExpressionTransform)
    normal.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
    normal.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    graph.link(normal_ws, normal)
    size = graph.color("SizeCm", 100.0, 100.0, 100.0)
    tile = graph.scalar("TileCm", 200.0)
    aspect = graph.scalar("Aspect", 1.0)
    plane = graph.custom(
        "float3 C = P * S.xyz / 100.0;\n"
        "float3 A = abs(N) * float3(S.y * S.z, S.x * S.z, S.x * S.y);\n"
        "A = abs(normalize(N));\n"
        "if (A.z > 0.6) return C.xy;\n"
        "return A.x > A.y ? float2(C.y, -C.z) : float2(C.x, -C.z);",
        2, P=position, N=normal, S=size)
    uv = graph.custom("return U / (max(T, 1.0) * float2(1.0, A));", 2, U=plane, T=tile, A=aspect)
    return plane, uv, normal, size


def make_surface():
    """Textured version of the plain surface, with a tint, mowing stripes and a glow."""
    graph = Graph("M_Textured")
    plane, uv, _, _ = box_uv(graph)
    diffuse = graph.texture("ColorMap", "T_Concrete034_D", uv, "D")
    bump = graph.texture("NormalMap", "T_Concrete034_N", uv, "N")
    rough = graph.texture("RoughMap", "T_Concrete034_R", uv, "R")
    tint = graph.color("Tint", 1.0, 1.0, 1.0)
    stripe = graph.scalar("StripeCm", 0.0)
    glow = graph.scalar("Glow", 0.0)
    strength = graph.scalar("Bump", 1.0)
    roughness = graph.scalar("RoughScale", 1.0)
    color = graph.custom(
        "float3 R = D * T.rgb;\n"
        "if (W > 1.0) { R *= frac(U.x / (W * 2.0)) < 0.5 ? 1.0 : 0.82; }\n"
        "return R;", 3, D=diffuse, T=tint, W=stripe, U=plane)
    graph.finish(
        color=color,
        normal=graph.custom("return normalize(float3(N.xy * B, max(N.z, 0.2)));", 3, N=bump, B=strength),
        roughness=graph.custom("return saturate(R * S);", 1, R=(rough, "R"), S=roughness),
        emissive=graph.custom("return C * G;", 3, C=color, G=glow))


def make_building():
    """Plaster or brick walls with rows of windows, some of them lit."""
    graph = Graph("M_Building")
    plane, uv, normal, size = box_uv(graph)
    diffuse = graph.texture("ColorMap", "T_PlasterDamaged_D", uv, "D")
    bump = graph.texture("NormalMap", "T_PlasterDamaged_N", uv, "N")
    rough = graph.texture("RoughMap", "T_PlasterDamaged_R", uv, "R")
    tint = graph.color("Tint", 1.0, 1.0, 1.0)
    seed = graph.scalar("Seed", 0.0)
    # x: 1 in glass, y: 1 in a frame or sill, z: how brightly this window is lit.
    window = graph.custom(
        "if (abs(N.z) > 0.6) return float3(0, 0, 0);\n"
        "float2 Cell = float2(260.0, 320.0);\n"
        "float2 Q = float2(U.x, -U.y + S.z * 0.5 - 60.0) / Cell;\n"
        "float2 Id = floor(Q);\n"
        "float2 F = (frac(Q) - 0.5) * Cell;\n"
        "if (Id.y < 0.0) return float3(0, 0, 0);\n"
        "float2 Half = float2(62.0, 78.0);\n"
        "float2 D = abs(F) - Half;\n"
        "float Glass = step(max(D.x, D.y), 0.0) * step(2.5, abs(F.x)) * step(2.5, abs(F.y - 20.0));\n"
        "float Frame = step(max(D.x, D.y), 9.0) * (1.0 - Glass);\n"
        "Frame = max(Frame, step(abs(F.x), 82.0) * step(abs(F.y + 92.0), 6.0));\n"
        "float Rand = frac(sin(dot(Id + Seed, float2(12.9898, 78.233))) * 43758.5453);\n"
        "return float3(Glass, Frame, step(0.7, Rand) * (0.5 + frac(Rand * 37.0)));",
        3, U=plane, N=normal, S=size, Seed=seed)
    graph.finish(
        color=graph.custom(
            "float3 R = D * T.rgb;\n"
            "R = lerp(R, float3(0.62, 0.6, 0.55), W.y);\n"
            "return lerp(R, float3(0.02, 0.03, 0.04), W.x);", 3, D=diffuse, T=tint, W=window),
        normal=graph.custom("return W.x + W.y > 0.5 ? float3(0, 0, 1) : N;", 3, N=bump, W=window),
        roughness=graph.custom("return lerp(R, 0.12, W.x);", 1, R=(rough, "R"), W=window),
        emissive=graph.custom("return float3(1.0, 0.62, 0.25) * W.x * W.z * 0.9;", 3, W=window))


def make_player():
    """A cricket kit painted onto the mannequin by body part, with cloth on the kit and plain skin.

    It works from the unposed body: x is across the arms, y is front to back and z is height, in cm.
    """
    graph = Graph("M_Player")
    graph.material.set_editor_property("used_with_skeletal_mesh", True)
    raw = graph.node(unreal.MaterialExpressionPreSkinnedPosition)
    place = graph.node(unreal.MaterialExpressionVertexInterpolator)
    graph.link(raw, place)
    raw_normal = graph.node(unreal.MaterialExpressionPreSkinnedNormal)
    facing = graph.node(unreal.MaterialExpressionVertexInterpolator)
    graph.link(raw_normal, facing)

    uv = graph.custom(
        "float3 A = abs(N);\n"
        "float2 U = A.z > 0.75 ? P.xy : A.x > A.y ? P.yz : P.xz;\n"
        "return U / 16.0;", 2, P=place, N=facing)
    cloth = graph.texture("ClothColor", "T_Fabric081C_D", uv, "D")
    weave = graph.texture("ClothNormal", "T_Fabric086_N", uv, "N")
    shirt = graph.color("Shirt", 0.04, 0.2, 0.75)
    trim = graph.color("Trim", 0.9, 0.75, 0.1)
    trousers = graph.color("Trousers", 0.03, 0.06, 0.2)
    skin = graph.color("Skin", 0.32, 0.17, 0.09)
    hair = graph.color("Hair", 0.012, 0.009, 0.008)
    pads = graph.scalar("Pads", 0.0)
    gloves = graph.scalar("Gloves", 0.0)

    # r: shirt, g: trousers, b: skin, with shoes, trim, pads and gloves worked out from the same place.
    color = graph.custom(
        "float X = abs(P.x);\n"
        "float Z = P.z;\n"
        "float Arm = X - 18.0;\n"
        "bool IsArm = X > 20.0 && Z > 70.0;\n"
        "float3 C = Cloth * 1.15;\n"
        "if (Z > 152.0) {\n"
        "  bool IsHair = Z > 172.0 || (P.y < -1.0 && Z > 160.0);\n"
        "  return IsHair ? Hair.rgb : Skin.rgb;\n"
        "}\n"
        "if (IsArm) {\n"
        "  if (X > 45.5) return Gloves > 0.5 ? float3(0.8, 0.78, 0.72) : Skin.rgb;\n"
        "  if (X > 38.0) return Skin.rgb;\n"
        "  if (X > 35.5) return C * Trim.rgb;\n"
        "  return C * Shirt.rgb;\n"
        "}\n"
        "if (Z < 9.0) return float3(0.75, 0.75, 0.75);\n"
        "if (Pads > 0.5 && (Z < 48.0 || (Z < 62.0 && P.y > -2.0))) return float3(0.82, 0.81, 0.76) * (frac(X / 3.4) < 0.1 ? 0.6 : 1.0);\n"
        "if (Z < 96.0) return C * (X > 14.5 && Z < 92.0 && abs(P.y) < 2.0 ? Trim.rgb : Trousers.rgb);\n"
        "if (Z > 147.0) return C * Trim.rgb;\n"
        "if (Z > 118.0 && Z < 123.0) return C * Trim.rgb;\n"
        "return C * Shirt.rgb;",
        3, P=place, Cloth=cloth, Shirt=shirt, Trim=trim, Trousers=trousers, Skin=skin, Hair=hair, Pads=pads, Gloves=gloves)
    is_skin = graph.custom(
        "return (P.z > 152.0 || (abs(P.x) > 38.0 && P.z > 70.0)) ? 1.0 : 0.0;", 1, P=place)
    graph.finish(
        color=color,
        normal=graph.custom("return normalize(lerp(float3(N.xy * 0.5, 1.0), float3(0, 0, 1), S));", 3, N=weave, S=is_skin),
        roughness=graph.custom("return lerp(0.85, 0.5, S);", 1, S=is_skin))


def copy_mannequins():
    missing = [p for p in ("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple", "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
               if not assets.does_asset_exist(p)]
    if missing:
        raise RuntimeError(f"copy the mannequins from the engine's templates first: {missing}")


copy_mannequins()
options = unreal.SystemLibrary.get_command_line()
if "--materials-only" not in options:
    import_megascans()
    if "--megascans-only" not in options:
        import_textures()
        import_models()
        import_sounds()
make_surface()
make_building()
make_player()
unreal.log("GULL look created")

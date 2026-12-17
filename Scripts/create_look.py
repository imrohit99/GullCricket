"""Imports the free textures, models and sounds, and builds the materials that use them.

The downloaded files are not kept in the repo. docs/ASSETS.md lists where each one came from.
Run it like create_assets.py, with GULL_RAW set to the folder holding the downloads:
  ambientcg/<name>/*.jpg, megascans/<name>/*.jpg, polyhaven/<name>/*.gltf, models/*.obj, sounds/*.wav
Add --materials-only to rebuild just the materials, --megascans-only for the Quixel textures and the
materials, or --meshes-only for our own models and the materials.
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
    import_meshes()


def import_meshes():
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


def person_texture(graph, name, default, kind):
    """A texture laid out as the person's own clothes or face."""
    node = graph.node(unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name,
                      texture=unreal.load_asset(f"/Game/Characters/Rocketbox/Textures/{default}"),
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if kind == "N" else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    return node


def make_player():
    """Turns a person's own clothes into a cricket kit, keeping their folds and seams and leaving skin and shoes alone.

    It works from the unposed body: x is across the arms, y is front to back and z is height, in cm.
    """
    graph = Graph("M_Player")
    graph.material.set_editor_property("used_with_skeletal_mesh", True)
    raw = graph.node(unreal.MaterialExpressionPreSkinnedPosition)
    place = graph.node(unreal.MaterialExpressionVertexInterpolator)
    graph.link(raw, place)
    diffuse = person_texture(graph, "MapD", "T_Male_Adult_11_body_D", "D")
    bump = person_texture(graph, "MapN", "T_Male_Adult_11_body_N", "N")
    shirt = graph.color("Shirt", 0.04, 0.2, 0.75)
    trim = graph.color("Trim", 0.9, 0.75, 0.1)
    trousers = graph.color("Trousers", 0.03, 0.06, 0.2)
    shirt_light = graph.scalar("ShirtLight", 0.1)
    trouser_light = graph.scalar("TrouserLight", 0.1)
    hem = graph.scalar("Hem", 86.0)
    gloves = graph.scalar("Gloves", 0.0)

    # x is 1 on bare skin, y on a glove, and z on shoes.
    part = graph.custom(
        "float X = abs(P.x);\n"
        "float Along = dot(float2(X - 41.6, P.z - 123.0), normalize(float2(17.2, -18.4)));\n"
        "float Glove = G * step(38.0, X) * step(23.5, Along);\n"
        "float Warm = D.g / max(D.r, 0.001);\n"
        "float Skin = step(D.b, D.g) * step(D.g, D.r) * smoothstep(0.3, 0.36, Warm) * (1.0 - smoothstep(0.78, 0.84, Warm)) * smoothstep(0.05, 0.08, D.r);\n"
        "bool Bare = (X > 22.0 && P.z > 70.0) || P.z > 138.0;\n"
        "return float3(Bare ? Skin : 0.0, Glove, P.z < 9.0 ? 1.0 : 0.0);", 3, P=place, D=diffuse, G=gloves)
    color = graph.custom(
        "float Light = dot(D, float3(0.3, 0.6, 0.1));\n"
        "bool Arm = abs(P.x) > 22.0 && P.z > 70.0;\n"
        "bool Upper = Arm || P.z > H;\n"
        "float Fold = clamp(pow(Light / max(Upper ? SL : TL, 0.001), 0.6), 0.45, 1.35);\n"
        "float3 Kit = Upper ? Shirt.rgb : Trousers.rgb;\n"
        "if (!Arm && P.z > H && P.z < H + 3.0) Kit = Trim.rgb;\n"
        "if (!Arm && P.z > 121.0 && P.z < 126.0) Kit = Trim.rgb;\n"
        "if (!Upper && abs(P.x) > 15.0 && abs(P.y - 0.5) < 1.6) Kit = Trim.rgb;\n"
        "float3 R = lerp(Kit * Fold, D, max(W.x, W.z));\n"
        "return lerp(R, float3(0.78, 0.77, 0.72) * clamp(Light / 0.28, 0.75, 1.1), W.y);",
        3, P=place, D=diffuse, W=part, Shirt=shirt, Trim=trim, Trousers=trousers, SL=shirt_light, TL=trouser_light, H=hem)
    # Gloves are thicker than hands.
    glove_shape = graph.custom(
        "float X = abs(P.x);\n"
        "float Along = dot(float2(X - 41.6, P.z - 123.0), normalize(float2(17.2, -18.4)));\n"
        "return N * G * step(38.0, X) * smoothstep(23.0, 27.0, Along) * 1.1;",
        3, P=raw, N=graph.node(unreal.MaterialExpressionVertexNormalWS), G=gloves)
    if not mel.connect_material_property(glove_shape, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET):
        raise RuntimeError("could not connect the glove shape")
    graph.finish(
        color=color,
        normal=graph.custom("return N;", 3, N=bump),
        roughness=graph.custom("return lerp(0.85, 0.55, W.x);", 1, W=part))


def make_head():
    """A person's face and hair, as they come."""
    graph = Graph("M_Head")
    graph.material.set_editor_property("used_with_skeletal_mesh", True)
    diffuse = person_texture(graph, "MapD", "T_Male_Adult_11_head_D", "D")
    bump = person_texture(graph, "MapN", "T_Male_Adult_11_head_N", "N")
    graph.finish(color=diffuse, normal=bump, roughness=graph.scalar("Roughness", 0.6))


def make_hair():
    """Loose strands of hair and eyelashes, cut out of a flat picture."""
    graph = Graph("M_Hair")
    graph.material.set_editor_property("used_with_skeletal_mesh", True)
    graph.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    graph.material.set_editor_property("two_sided", True)
    diffuse = person_texture(graph, "MapD", "T_Male_Adult_08_opacity_D", "D")
    cut = graph.custom("return A * S;", 1, A=(diffuse, "A"), S=graph.scalar("Shown", 1.0))
    if not mel.connect_material_property(cut, "", unreal.MaterialProperty.MP_OPACITY_MASK):
        raise RuntimeError("could not connect the hair mask")
    graph.finish(color=diffuse, roughness=graph.scalar("Roughness", 0.7))


if not assets.does_asset_exist("/Game/Characters/Rocketbox/SKM_Male_Adult_11"):
    raise RuntimeError("run create_players.py first")
options = unreal.SystemLibrary.get_command_line()
if "--meshes-only" in options:
    import_meshes()
elif "--materials-only" not in options:
    import_megascans()
    if "--megascans-only" not in options:
        import_textures()
        import_models()
        import_sounds()
make_surface()
make_building()
make_player()
make_head()
make_hair()
unreal.log("GULL look created")

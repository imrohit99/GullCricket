"""Brings the batter's bones into Unreal, and builds the rigs that pose them.

Run Scripts/batter_rig_bones.py first, then this like create_look.py, with GULL_RAW set to the folder holding rig/BatterRig.glb.
It makes, in /Game/Characters/BatterRig:
  SKM_BatterRig and SK_BatterRig  the bones, with a diamond on each so they can be seen
  IK_BatterRig                    a full-body IK rig, with goals at the hands and feet, for fitting animations
  CR_BatterRig                    a control rig, with a handle on every bone an animator moves and IK on the arms and legs
Delete that folder before running this again, unless you have changed those assets by hand.
"""

import json
import os

import unreal

RAW = os.environ["GULL_RAW"]
FOLDER = "/Game/Characters/BatterRig"
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
bones = json.load(open(f"{RAW}/rig/bones.json"))


def import_bones():
    if assets.does_asset_exist(f"{FOLDER}/SKM_BatterRig"):
        raise RuntimeError("delete Content/Characters/BatterRig first. The game has it open, so this script cannot replace it")
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", f"{RAW}/rig/BatterRig.glb")
    task.set_editor_property("destination_path", f"{FOLDER}/Import")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    mesh = None
    for path in assets.list_assets(f"{FOLDER}/Import", recursive=True):
        asset = unreal.load_asset(path)
        unreal.log(f"GULL imported {path} {asset.get_class().get_name()}")
        if isinstance(asset, unreal.SkeletalMesh):
            mesh = asset
    if not mesh:
        raise RuntimeError("the bones did not import as a skeletal mesh")
    skeleton = mesh.get_editor_property("skeleton")
    assets.rename_loaded_asset(skeleton, f"{FOLDER}/SK_BatterRig")
    assets.rename_loaded_asset(mesh, f"{FOLDER}/SKM_BatterRig")

    # Every bone must have landed where it was laid out.
    modifier = unreal.SkeletonModifier()
    modifier.set_skeletal_mesh(mesh)
    names = {str(n) for n in modifier.get_all_bone_names()}
    worst = 0.0
    for bone in bones:
        if bone["name"] not in names:
            raise RuntimeError(f"{bone['name']} is missing")
        place = modifier.get_bone_transform(bone["name"], True).translation
        worst = max(worst, max(abs(a - b) for a, b in zip((place.x, place.y, place.z), bone["head"])))
    unreal.log(f"GULL rig has {len(names)} bones, the furthest {worst:.3f} cm from where it belongs")
    if worst > 0.1:
        raise RuntimeError("the bones moved on the way in")
    return mesh


def make_material():
    """Glows in its own colour and darkens towards the edges, so bones look solid with no lights."""
    path = "/Game/Materials/M_Rig"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    material = tools.create_asset("M_Rig", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("used_with_skeletal_mesh", True)
    color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.9, 0.9, 0.9, 1.0))
    normal = mel.create_material_expression(material, unreal.MaterialExpressionPixelNormalWS, -600, 200)
    shade = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -300, 0)
    shade.set_editor_property("code", "float3 L = normalize(float3(0.35, 0.5, 0.8));\nreturn C.rgb * (0.28 + 0.62 * saturate(dot(N, L)) + 0.22 * saturate(dot(N, -L.yxz)));")
    shade.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    pins = []
    for name in ("C", "N"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    shade.set_editor_property("inputs", pins)
    mel.connect_material_expressions(color, "", shade, "C")
    mel.connect_material_expressions(normal, "", shade, "N")
    mel.connect_material_property(shade, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    assets.save_loaded_asset(material)


def make_ik(mesh):
    rig = tools.create_asset("IK_BatterRig", FOLDER, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    control = unreal.IKRigController.get_controller(rig)
    control.set_skeletal_mesh(mesh)
    known = control.apply_auto_generated_retarget_definition()
    solved = control.apply_auto_fbik()
    goals = [str(g.get_editor_property("goal_name")) for g in control.get_all_goals()]
    unreal.log(f"GULL IK rig: body recognised {known}, full-body IK {solved}, {len(control.get_retarget_chains())} chains, goals {goals}")
    assets.save_loaded_asset(rig)


def make_controls(mesh):
    rig = unreal.ControlRigBlueprintFactory.create_new_control_rig_asset(f"{FOLDER}/CR_BatterRig")
    rig.set_preview_mesh(mesh)
    keys = rig.get_hierarchy_controller()
    keys.import_bones_from_skeletal_mesh(mesh, "", True, False, False)
    hierarchy = rig.get_hierarchy()

    def key(kind, name):
        return unreal.RigElementKey(type=kind, name=name)
    BONE, CONTROL, NULL = unreal.RigElementType.BONE, unreal.RigElementType.CONTROL, unreal.RigElementType.NULL
    look = dict(body=((.95, .95, .9), "Circle_Thin", .55), hand=((1, .75, .2), "Circle_Thin", .12), face=((1, .45, .75), "Sphere_Thin", .05), bat=((.85, .6, .3), "Box_Thin", .2), ik=((.65, .4, 1), "Box_Thin", .35))
    skip = ("pole_", "ik_", "grip_", "look_")

    # One handle for each bone an animator moves, in the same tree as the bones. Muscles, twists and kit look after themselves.
    made, order = {}, []
    for bone in bones:
        if bone["group"] not in look or bone["name"].startswith(skip) or "twist" in bone["name"]:
            continue
        parent = bone["parent"]
        while parent and parent not in made:
            parent = next(b["parent"] for b in bones if b["name"] == parent)
        color, shape, size = look[bone["group"]]
        settings = unreal.RigControlSettings()
        settings.set_editor_property("control_type", unreal.RigControlType.EULER_TRANSFORM)
        settings.set_editor_property("shape_name", shape)
        settings.set_editor_property("shape_color", unreal.LinearColor(*color, 1))
        settings.set_editor_property("shape_transform", unreal.Transform(scale=[size] * 3))
        name = f"{bone['name']}_ctrl"
        start = hierarchy.get_global_transform(key(BONE, bone["name"]), True)
        control = keys.add_control(name, made.get(parent, unreal.RigElementKey()), settings, unreal.RigHierarchy.make_control_value_from_euler_transform(unreal.EulerTransform()), False, False)
        hierarchy.set_control_offset_transform(control, start.make_relative(hierarchy.get_global_transform(made[parent], True)) if parent else start, True, True, False)
        made[bone["name"]] = control
        order.append(bone["name"])

    # Hands and feet can also be put in place, and the elbows and knees follow.
    for side in "lr":
        for limb, end, pole in (("arm", f"hand_{side}", f"pole_elbow_{side}"), ("leg", f"foot_{side}", f"pole_knee_{side}")):
            for name, bone, shape, size in ((f"{limb}_ik_{side}_ctrl", end, "Box_Thin", .3), (f"{limb}_pole_{side}_ctrl", pole, "Sphere_Thin", .12)):
                settings = unreal.RigControlSettings()
                settings.set_editor_property("control_type", unreal.RigControlType.EULER_TRANSFORM)
                settings.set_editor_property("shape_name", shape)
                settings.set_editor_property("shape_color", unreal.LinearColor(.65, .4, 1, 1))
                settings.set_editor_property("shape_transform", unreal.Transform(scale=[size] * 3))
                control = keys.add_control(name, made["root"] if "root" in made else unreal.RigElementKey(), settings, unreal.RigHierarchy.make_control_value_from_euler_transform(unreal.EulerTransform()), False, False)
                hierarchy.set_control_offset_transform(control, hierarchy.get_global_transform(key(BONE, bone), True), True, True, False)

    graph = rig.get_controller_by_name("RigVMModel") or rig.get_controller()
    unit = "/Script/ControlRig.RigUnit_"
    start = graph.add_unit_node_from_struct_path(f"{unit}BeginExecution", "Execute", unreal.Vector2D(0, 0), "Begin")
    before = "Begin.ExecutePin" if graph.get_graph().find_pin("Begin.ExecutePin") else "Begin.ExecuteContext"
    missed = []

    def link(a, b):
        if not graph.add_link(a, b):
            missed.append((a, b))

    def value(pin, text):
        if not graph.set_pin_default_value(pin, text, True, False):
            missed.append((pin, text))

    for i, bone in enumerate(order):
        y = 160 * i
        get, put = f"Get_{bone}", f"Set_{bone}"
        graph.add_unit_node_from_struct_path(f"{unit}GetTransform", "Execute", unreal.Vector2D(300, y), get)
        value(f"{get}.Item", f'(Type=Control,Name="{bone}_ctrl")')
        graph.add_unit_node_from_struct_path(f"{unit}SetTransform", "Execute", unreal.Vector2D(700, y), put)
        value(f"{put}.Item", f'(Type=Bone,Name="{bone}")')
        link(f"{get}.Transform", f"{put}.Value")
        pin = "ExecutePin" if graph.get_graph().find_pin(f"{put}.ExecutePin") else "ExecuteContext"
        link(before, f"{put}.{pin}")
        before = f"{put}.{pin}"
    # IK comes last, and starts switched off so it does not fight the handles on the limbs.
    for side in "lr":
        for limb, chain in (("arm", (f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}")), ("leg", (f"thigh_{side}", f"calf_{side}", f"foot_{side}"))):
            solve = f"IK_{limb}_{side}"
            graph.add_unit_node_from_struct_path(f"{unit}TwoBoneIKSimplePerItem", "Execute", unreal.Vector2D(1300, 400 * len(missed)), solve)
            for pin, item in zip(("ItemA", "ItemB", "EffectorItem"), chain):
                value(f"{solve}.{pin}", f'(Type=Bone,Name="{item}")')
            for what, target in (("ik", "Effector"), ("pole", "PoleVector")):
                get = f"Get_{limb}_{what}_{side}"
                graph.add_unit_node_from_struct_path(f"{unit}GetTransform", "Execute", unreal.Vector2D(1000, 0), get)
                value(f"{get}.Item", f'(Type=Control,Name="{limb}_{what}_{side}_ctrl")')
                link(f"{get}.Transform" if what == "ik" else f"{get}.Transform.Translation", f"{solve}.{target}")
            value(f"{solve}.PrimaryAxis", "(X=1,Y=0,Z=0)")
            value(f"{solve}.SecondaryAxis", "(X=0,Y=-1,Z=0)")
            value(f"{solve}.Weight", "0.0")
            pin = "ExecutePin" if graph.get_graph().find_pin(f"{solve}.ExecutePin") else "ExecuteContext"
            link(before, f"{solve}.{pin}")
            before = f"{solve}.{pin}"
    rig.recompile_vm()
    unreal.log(f"GULL control rig: {len(order) + 8} handles, {len(graph.get_graph().get_nodes())} nodes, {len(missed)} links missed {missed[:6]}")
    assets.save_loaded_asset(rig)


mesh = import_bones()
make_material()
for path in (f"{FOLDER}/SK_BatterRig", f"{FOLDER}/SKM_BatterRig"):
    assets.save_asset(path, False)
make_ik(mesh)
make_controls(mesh)
if assets.does_directory_exist(f"{FOLDER}/Import"):
    assets.delete_directory(f"{FOLDER}/Import")
unreal.log("GULL batter rig created")

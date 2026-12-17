"""Imports the Microsoft Rocketbox people, and gives them the mannequin's idle and jog.

The downloads are not kept in the repo. docs/ASSETS.md lists them. Run it like create_look.py, with GULL_RAW set to
the folder holding rocketbox/<name>/<name>.fbx and its textures, shrunk to 1K as <name>_<part>_<kind>.png.
Copy the mannequins from the engine's templates into Content/Characters/Mannequins first. They are only needed here.
It replaces what it made before, so do not run it after editing these assets by hand.
"""

import glob
import os

import unreal

RAW = os.environ["GULL_RAW"]
FOLDER = "/Game/Characters/Rocketbox"
SKELETON = f"{FOLDER}/SK_Rocketbox"
# The skeleton and the animations are fitted to this one.
FIRST = "Male_Adult_11"
MANNEQUIN = "/Game/Characters/Mannequins"
tools = unreal.AssetToolsHelpers.get_asset_tools()
assets = unreal.EditorAssetLibrary


def run(path, folder, name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    if options:
        task.set_editor_property("options", options)
        task.set_editor_property("factory", unreal.FbxFactory())
    tools.import_asset_tasks([task])
    return [str(p) for p in task.get_editor_property("imported_object_paths")]


def import_people():
    skeleton = unreal.load_asset(SKELETON) if assets.does_asset_exist(SKELETON) else None
    folders = sorted(glob.glob(f"{RAW}/rocketbox/*"), key=lambda f: (os.path.basename(f) != FIRST, f))
    for folder in folders:
        name = os.path.basename(folder)
        options = unreal.FbxImportUI()
        options.set_editor_property("import_mesh", True)
        options.set_editor_property("import_as_skeletal", True)
        options.set_editor_property("import_animations", False)
        options.set_editor_property("import_materials", False)
        options.set_editor_property("import_textures", False)
        options.set_editor_property("create_physics_asset", False)
        options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        # Everyone shares one skeleton, so they can share animations.
        if skeleton:
            options.set_editor_property("skeleton", skeleton)
        made = run(f"{folder}/{name}.fbx", FOLDER, f"SKM_{name}", options)
        mesh = unreal.load_asset(f"{FOLDER}/SKM_{name}")
        if not mesh:
            raise RuntimeError(f"could not import {name}: {made}")
        if not skeleton:
            skeleton = mesh.get_editor_property("skeleton")
            assets.rename_loaded_asset(skeleton, SKELETON)
            assets.save_loaded_asset(skeleton, False)
        assets.save_loaded_asset(mesh, False)
        slots = [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("materials")]
        bounds = mesh.get_bounds()
        unreal.log(f"GULL person {name}: {made} slots {slots} box {bounds.box_extent} at {bounds.origin}")
        for path in sorted(glob.glob(f"{folder}/*.png")):
            file = os.path.splitext(os.path.basename(path))[0]
            texture = unreal.load_asset(run(path, f"{FOLDER}/Textures", f"T_{file}")[0])
            if file.endswith("_N"):
                texture.set_editor_property("srgb", False)
                texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            assets.save_loaded_asset(texture)
    return skeleton


def make_rig(name, mesh):
    path = f"{FOLDER}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    rig = tools.create_asset(name, FOLDER, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    control = unreal.IKRigController.get_controller(rig)
    control.set_skeletal_mesh(mesh)
    known = control.apply_auto_generated_retarget_definition()
    if not known:
        # Unreal does not know this skeleton, so name its limbs the way it names the mannequin's.
        modifier = unreal.SkeletonModifier()
        modifier.set_skeletal_mesh(mesh)
        bones = {str(b).replace("-", " ").replace("_", " "): str(b) for b in modifier.get_all_bone_names()}
        for short, full in sorted(bones.items()):
            place = modifier.get_bone_transform(full, True).translation
            unreal.log(f"GULL bone {full} at {place.x:.1f} {place.y:.1f} {place.z:.1f}")

        def bone(short):
            return bones[f"Bip01 {short}"]

        control.set_retarget_root(bone("Pelvis"))
        chains = [("Spine", "Spine", "Spine2"), ("Neck", "Neck", "Neck"), ("Head", "Head", "Head")]
        for side, letter in (("Left", "L"), ("Right", "R")):
            chains += [(f"{side}{part}", f"{letter} {start}", f"{letter} {end}") for part, start, end in (
                ("Leg", "Thigh", "Foot"), ("Foot", "Toe0", "Toe0"), ("Clavicle", "Clavicle", "Clavicle"), ("Arm", "UpperArm", "Hand"),
                ("Thumb", "Finger0", "Finger02"), ("Index", "Finger1", "Finger12"), ("Middle", "Finger2", "Finger22"),
                ("Ring", "Finger3", "Finger32"), ("Pinky", "Finger4", "Finger42"))]
        for chain, start, end in chains:
            control.add_retarget_chain(chain, bone(start), bone(end), "")
    chains = [str(c.get_editor_property("chain_name")) for c in control.get_retarget_chains()]
    unreal.log(f"GULL rig {name}: known {known}, root {control.get_retarget_root()}, chains {chains}")
    return rig


def copy_animations():
    """Fits the mannequin's idle and jog to the Rocketbox skeleton."""
    source = unreal.load_asset(f"{MANNEQUIN}/Meshes/SKM_Manny_Simple")
    target = unreal.load_asset(f"{FOLDER}/SKM_{FIRST}")
    rigs = [make_rig("IK_Manny", source), make_rig("IK_Rocketbox", target)]
    path = f"{FOLDER}/RTG_Rocketbox"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    retargeter = tools.create_asset("RTG_Rocketbox", FOLDER, unreal.IKRetargeter, unreal.IKRetargetFactory())
    control = unreal.IKRetargeterController.get_controller(retargeter)
    sides = (unreal.RetargetSourceOrTarget.SOURCE, unreal.RetargetSourceOrTarget.TARGET)
    for side, rig in zip(sides, rigs):
        control.set_ik_rig(side, rig)
    control.set_preview_mesh(sides[0], source)
    control.set_preview_mesh(sides[1], target)
    control.add_default_ops()
    for side, rig in zip(sides, rigs):
        control.assign_ik_rig_to_all_ops(side, rig)
    control.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
    control.auto_align_all_bones(sides[1])
    for old, new in ((f"{MANNEQUIN}/Anims/Unarmed/MM_Idle", "A_Idle"), (f"{MANNEQUIN}/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd", "A_Jog")):
        data = [assets.find_asset_data(old)]
        made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(data, source, target, retargeter, suffix="_Rocketbox", target_path=FOLDER, include_referenced_assets=False)
        result = made[0].get_asset()
        if assets.does_asset_exist(f"{FOLDER}/{new}"):
            assets.delete_asset(f"{FOLDER}/{new}")
        assets.rename_loaded_asset(result, f"{FOLDER}/{new}")
        assets.save_asset(f"{FOLDER}/{new}")
        unreal.log(f"GULL animation {new}: {assets.does_asset_exist(f'{FOLDER}/{new}')}")


if "--animations-only" not in unreal.SystemLibrary.get_command_line():
    import_people()
copy_animations()
unreal.log("GULL players created")

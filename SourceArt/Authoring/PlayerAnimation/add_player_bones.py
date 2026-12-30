# Adds bones of the Essential Sword & Shield Animation mannequin that the player mesh copy lacks: shield_l, which the
# shield hangs on, and weapon_r, which the sword hangs on. SKEL_DarkKnight already has weapon_r, but the mesh copy
# does not, so the bone was never evaluated and the sword could not follow the clips' weapon angle.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAnimation/add_player_bones.py', encoding='utf-8').read())
#   result = add_player_bones()
# Content/_ThirdParty is read only. The reference pose is read from the pack mannequin, so the bones match the clips.
# A bone the mesh already has is left alone.
import unreal

MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
PACK_MESH = '/Game/_ThirdParty/EssentialAnimation/SwordShield/Demo/Mannequin/UE5_Mannequin/Meshes/SKM_Manny'
BONES = [('shield_l', 'lowerarm_l'), ('weapon_r', 'hand_r')]


def _modifier(mesh):
    modifier = unreal.SkeletonModifier()
    if not modifier.set_skeletal_mesh(mesh):
        raise RuntimeError('could not edit ' + mesh.get_path_name())
    return modifier


def _bone_names(modifier):
    return [str(name) for name in modifier.get_all_bone_names()]


def pack_reference_transform(bone, parent):
    modifier = _modifier(unreal.load_asset(PACK_MESH))
    if str(modifier.get_parent_name(bone)) != parent:
        raise RuntimeError('pack %s is not under %s' % (bone, parent))
    return modifier.get_bone_transform(bone, False)


def add_player_bones():
    mesh = unreal.load_asset(MESH)
    skeleton = unreal.load_asset(SKELETON)
    if mesh.get_editor_property('skeleton') != skeleton:
        raise RuntimeError('%s does not use %s' % (MESH, SKELETON))
    modifier = _modifier(mesh)
    added = []
    for bone, parent in BONES:
        if bone in _bone_names(modifier):
            continue
        if not modifier.add_bone(bone, parent, pack_reference_transform(bone, parent)):
            raise RuntimeError('could not add ' + bone)
        added.append(bone)
    if added:
        if not modifier.commit_skeleton_to_skeletal_mesh():
            raise RuntimeError('could not commit the skeleton of ' + MESH)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
        unreal.EditorAssetLibrary.save_loaded_asset(skeleton, False)

    check = _modifier(mesh)
    result = {'added': added}
    for bone, _ in BONES:
        local = check.get_bone_transform(bone, False)
        result[bone] = {
            'parent': str(check.get_parent_name(bone)),
            'local_translation': [local.translation.x, local.translation.y, local.translation.z],
            'local_rotation': [local.rotation.x, local.rotation.y, local.rotation.z, local.rotation.w],
        }
    return result

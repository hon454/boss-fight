# Adds the guard shield socket shield_l_guard to SK_DarkKnight and duplicates three guard clips for previewing it.
# Method A (user, 2026-12-09): the shield stays on shield_l outside guard. While guarding it blends to this socket's transform.
# The user moves and turns this socket by hand in the skeletal mesh editor. No code reads it yet.
# The value is the one the user set in the mesh editor on 2026-12-09 (read from their details panel; the editor save did
# not reach disk, so it was entered here). It grips the shield's handle with hand_l in Guard_Idle.
# First value, replaced by the user's: the shield_l socket transform composed with the ShieldMesh relative transform fitted
# to the user's drawing (location (16.18, 2.49, -20.38), pitch -90), which gave location (0.7965, -3.3331, -7.3441),
# roll 10.12 pitch -35.48 yaw 162.48 (G:/BossFightShared/Evidence/2026-12-09-guard-flask-stamina-bar/premise-1/shield-first/two-methods/NOTES.md).
# Running this script writes GUARD_SOCKET over the socket: copy any newer hand-tuned value here first.
# The clip duplicates are preview only. Which guard clips the game uses is not decided yet.
# The shield preview mesh is attached by hand in the editor: Python cannot reach the preview attached asset list.
# Run through unreal-mcp execute_python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAnimation/add_guard_shield_socket.py', encoding='utf-8').read())
#   result = await add_guard_shield_socket(call_tool)
import unreal

MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
PACK_ROOT = '/Game/Fab/EssentialAnimation/SwordShield/Animation/UE5/Sequence/SSH'
CLIP_FOLDER = '/Game/_BossFight/Player/Animation'
SOURCE_TAG = 'BFSource'

GUARD_SOCKET = {
    'name': 'shield_l_guard',
    'bone': 'shield_l',
    'location': (6.299695, 1.812488, 0.637938),
    'rotation': {'roll': 0.605039, 'pitch': 3.050015, 'yaw': 177.371917},
}

PREVIEW_CLIPS = [
    ('Guard', 'Guard_Idle'),
    ('Guard', 'Block_04_Loop'),
    ('Walk_Loop', 'Guard_Walk_Loop_F'),
]


def _source(folder, clip):
    return '%s/%s/UE5_SSH_%s_Seq' % (PACK_ROOT, folder, clip)


def _target(clip):
    return '%s/AS_Player_%s' % (CLIP_FOLDER, clip)


async def _add_socket(call_tool, mesh):
    spec = GUARD_SOCKET
    socket = mesh.find_socket(spec['name'])
    if socket and str(socket.bone_name) != spec['bone']:
        raise RuntimeError('%s exists on bone %s' % (spec['name'], socket.bone_name))
    if not socket:
        await call_tool('EditorToolset.SkeletalMeshToolset.AddSocket', mesh={'refPath': mesh.get_path_name()},
                        socketName=spec['name'], boneName=spec['bone'])
        socket = mesh.find_socket(spec['name'])
    socket.set_editor_property('relative_location', unreal.Vector(*spec['location']))
    socket.set_editor_property('relative_rotation', unreal.Rotator(**spec['rotation']))
    socket.set_editor_property('relative_scale', unreal.Vector(1, 1, 1))
    return {
        'owner': socket.get_outer().get_path_name(),
        'bone': str(socket.bone_name),
        'location': str(socket.get_editor_property('relative_location')),
        'rotation': str(socket.get_editor_property('relative_rotation')),
    }


def _duplicate_clips():
    assets = unreal.EditorAssetLibrary
    skeleton = unreal.load_asset(SKELETON)
    out = {}
    for folder, clip in PREVIEW_CLIPS:
        source, target = _source(folder, clip), _target(clip)
        if assets.does_asset_exist(target):
            sequence = unreal.load_asset(target)
            if assets.get_metadata_tag(sequence, SOURCE_TAG) != source:
                raise RuntimeError(target + ' exists and is not a duplicate of ' + source)
        else:
            if not assets.duplicate_asset(source, target):
                raise RuntimeError('could not duplicate ' + source)
            sequence = unreal.load_asset(target)
            assets.set_metadata_tag(sequence, SOURCE_TAG, source)
        if sequence.get_editor_property('skeleton') != skeleton:
            if not unreal.BFAnimationAuthoringLibrary.replace_skeleton(sequence, skeleton):
                raise RuntimeError('could not replace the skeleton of ' + target)
        out[clip] = {'path': target, 'length': round(sequence.get_play_length(), 4)}
    return out


async def add_guard_shield_socket(call_tool, save=True):
    mesh = unreal.load_asset(MESH)
    result = {'socket': await _add_socket(call_tool, mesh), 'clips': _duplicate_clips()}
    mesh.modify()
    if save:
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
        for clip in result['clips'].values():
            unreal.EditorAssetLibrary.save_asset(clip['path'], False)
    return result

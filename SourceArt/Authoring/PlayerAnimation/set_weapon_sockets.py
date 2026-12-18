# Sets the weapon_r socket (SK_DarkKnight mesh socket, weapon_r bone) and the shield_l socket (SK_DarkKnight mesh socket, shield_l bone)
# The weapon_r socket follows the weapon_r bone so the sword takes the clip's own weapon angle. Every clip but Run_01 keeps
# weapon_r at one fixed offset from hand_r; Run_01 pitches it 16.4 degrees, and a socket on hand_r missed that in the dash.
# The value is the confirmed hand_r grip (-8.779, 2.620, 2.200), roll -5.455 pitch 24.653 yaw -9.344, re-expressed on the
# weapon_r bone as PIE evaluates it in Idle at 0.5 seconds. The editor pose evaluation places weapon_r 7.3 cm elsewhere, so
# the offset is read in PIE, not from AnimPoseExtensions.
# The shield_l value is the one the user tuned in the mesh editor on 2026-12-09 for the guard stance (it grips the shield's handle
# with hand_l in Guard_Idle). On 2026-12-11 it replaced the old rest value and the shield_l_guard socket was removed: the shield
# sits on this one socket all the time.
# Run add_player_bones.py first: the sockets sit on the shield_l and weapon_r bones.
# A socket named like a bone hides that bone from get_bone_transform: zero the socket before reading the bone.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAnimation/set_weapon_sockets.py', encoding='utf-8').read())
#   result = await set_weapon_sockets(call_tool)
# The values and how they were found are in docs/references/owned-fab-assets.md, "무기 소켓".
# Python cannot rename or reparent a skeleton socket, so a socket that has to move to another bone is
# removed and created again on the mesh with the SkeletalMeshToolset tool. A mesh socket is found before a
# skeleton socket of the same name.
import unreal

MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'

SOCKETS = {
    'weapon_r': {
        'bone': 'weapon_r',
        'location': (-0.0196, 1.1386, 0.0037),
        'rotation': {'roll': 89.9881, 'pitch': 0.0002, 'yaw': 0.0019},
    },
    'shield_l': {
        'bone': 'shield_l',
        'location': (6.299695, 1.812488, 0.637938),
        'rotation': {'roll': 0.605039, 'pitch': 3.050015, 'yaw': 177.371917},
    },
}


def _rotation(spec):
    if 'axes' in spec:
        x, y = spec['axes']
        return unreal.MathLibrary.make_rot_from_xy(unreal.Vector(*x), unreal.Vector(*y))
    return unreal.Rotator(**spec['rotation'])


async def _socket_on_bone(call_tool, mesh, name, bone):
    socket = mesh.find_socket(name)
    if socket and str(socket.bone_name) == bone:
        return socket
    while mesh.find_socket(name):
        if not unreal.SkeletalMeshEditorSubsystem.remove_socket(mesh, name):
            raise RuntimeError('could not remove socket ' + name)
    await call_tool('EditorToolset.SkeletalMeshToolset.AddSocket', mesh={'refPath': mesh.get_path_name()},
                    socketName=name, boneName=bone)
    return mesh.find_socket(name)


async def set_weapon_sockets(call_tool, save=True):
    mesh = unreal.load_asset(MESH)
    result = {}
    for name, spec in SOCKETS.items():
        socket = await _socket_on_bone(call_tool, mesh, name, spec['bone'])
        socket.set_editor_property('relative_location', unreal.Vector(*spec['location']))
        socket.set_editor_property('relative_rotation', _rotation(spec))
        result[name] = {
            'bone': str(socket.bone_name),
            'owner': socket.get_outer().get_path_name(),
            'location': str(socket.get_editor_property('relative_location')),
            'rotation': str(socket.get_editor_property('relative_rotation')),
        }
    skeleton = mesh.get_editor_property('skeleton')
    skeleton.modify()
    mesh.modify()
    if save:
        unreal.EditorAssetLibrary.save_loaded_asset(skeleton, False)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
    return result

# Duplicates the pack clips the player uses into _BossFight and swaps their skeleton to SKEL_DarkKnight.
# Run through unreal-mcp execute_python:
#   exec(open(r'G:/BossFight/SourceArt/Authoring/PlayerAnimation/duplicate_player_clips.py', encoding='utf-8').read())
#   result = duplicate_player_clips()
#   report = await compare_player_clips(call_tool)
# Content/Fab is read only. An existing duplicate is kept and only its skeleton is checked.
# The pack leaves sync markers off A_RunBack and A_RunBackLeft and puts the L marker of A_WalkBackwards
# on its last frame. Those duplicates take the markers of a sibling clip with the same foot phase.
import asyncio
import math

import unreal

PACK_ROOT = '/Game/Fab/ActionSoulsAnimations/Animation/UE5/Root'
CLIP_FOLDER = '/Game/_BossFight/Player/Animation'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'

CLIPS = [
    ('Idles', 'A_Idle'),
    ('Locomotion', 'A_WalkForward'),
    ('Locomotion', 'A_WalkForwardLeft'),
    ('Locomotion', 'A_WalkForwardRight'),
    ('Locomotion', 'A_WalkLeft'),
    ('Locomotion', 'A_WalkRight'),
    ('Locomotion', 'A_WalkBackLeft'),
    ('Locomotion', 'A_WalkBackRight'),
    ('Locomotion', 'A_WalkBackwards'),
    ('Locomotion', 'A_RunForward'),
    ('Locomotion', 'A_RunForwardLeft'),
    ('Locomotion', 'A_RunForwardRight'),
    ('Locomotion', 'A_RunLeft'),
    ('Locomotion', 'A_RunRight'),
    ('Locomotion', 'A_RunBackLeft'),
    ('Locomotion', 'A_RunBackRight'),
    ('Locomotion', 'A_RunBack'),
    ('Locomotion', 'A_Sprint'),
    ('Dodge', 'A_Roll'),
    ('Dodge', 'A_StepBack'),
]

SYNC_MARKER_TRACK = 'FootSyncMarkers'
SYNC_MARKER_SOURCES = {
    'A_RunBack': 'A_RunBackRight',
    'A_RunBackLeft': 'A_RunBackRight',
    'A_WalkBackwards': 'A_WalkBackLeft',
}

COMPARE_SAMPLES = 5
SAMPLE_RATE = 30.0


def source_path(folder, clip):
    return '%s/%s/%s' % (PACK_ROOT, folder, clip)


def duplicate_path(clip):
    return '%s/AS_Player_%s' % (CLIP_FOLDER, clip[len('A_'):])


def duplicate_player_clips():
    assets = unreal.EditorAssetLibrary
    skeleton = unreal.load_asset(SKELETON)
    if not skeleton:
        raise RuntimeError('missing ' + SKELETON)

    result = {}
    for folder, clip in CLIPS:
        target = duplicate_path(clip)
        created = False
        if not assets.does_asset_exist(target):
            if not assets.duplicate_asset(source_path(folder, clip), target):
                raise RuntimeError('could not duplicate ' + clip)
            created = True
        sequence = unreal.load_asset(target)
        swapped = False
        if sequence.get_editor_property('skeleton') != skeleton:
            if not unreal.BFAnimationAuthoringLibrary.replace_skeleton(sequence, skeleton):
                raise RuntimeError('could not replace the skeleton of ' + target)
            swapped = True
        if created or swapped:
            assets.save_loaded_asset(sequence, False)
        result[target] = {'created': created, 'swapped': swapped, 'skeleton': sequence.get_editor_property('skeleton').get_path_name()}
    result['sync_markers'] = copy_sync_markers()
    return result


def _markers(sequence):
    return [(str(marker.marker_name), marker.time) for marker in unreal.AnimationLibrary.get_animation_sync_markers(sequence)]


def copy_sync_markers():
    anim = unreal.AnimationLibrary
    result = {}
    for clip, source_clip in SYNC_MARKER_SOURCES.items():
        target = unreal.load_asset(duplicate_path(clip))
        source = unreal.load_asset(duplicate_path(source_clip))
        if abs(target.get_play_length() - source.get_play_length()) > 1e-3:
            raise RuntimeError('%s and %s differ in length' % (clip, source_clip))
        wanted = _markers(source)
        if sorted(_markers(target)) != sorted(wanted):
            for name in {name for name, _ in _markers(target)}:
                anim.remove_animation_sync_markers_by_name(target, name)
            if SYNC_MARKER_TRACK not in [str(name) for name in anim.get_animation_notify_track_names(target)]:
                anim.add_animation_notify_track(target, SYNC_MARKER_TRACK)
            for name, time in wanted:
                anim.add_animation_sync_marker(target, name, time, SYNC_MARKER_TRACK)
            unreal.EditorAssetLibrary.save_loaded_asset(target, False)
        result[duplicate_path(clip)] = _markers(target)
    return result


def _sample_times(length):
    last = math.floor(length * SAMPLE_RATE - 1) / SAMPLE_RATE
    return [last * index / (COMPARE_SAMPLES - 1) for index in range(COMPARE_SAMPLES)]


def _rotation_difference_degrees(a, b):
    dot = abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w)
    return math.degrees(2.0 * math.acos(min(1.0, dot)))


async def compare_player_clips(call_tool):
    bones = await call_tool('EditorToolset.SkeletalMeshToolset.GetBoneNames', mesh={'refPath': unreal.load_asset(MESH).get_path_name()})
    names = [unreal.Name(bone) for bone in bones]
    report = {'bones': len(names), 'clips': {}}
    for folder, clip in CLIPS:
        source = unreal.load_asset(source_path(folder, clip))
        duplicate = unreal.load_asset(duplicate_path(clip))
        worst_translation = 0.0
        worst_rotation = 0.0
        worst_scale = 0.0
        times = _sample_times(source.get_play_length())
        for time in times:
            source_pose = unreal.AnimationLibrary.get_bone_poses_for_time(source, names, time, False)
            duplicate_pose = unreal.AnimationLibrary.get_bone_poses_for_time(duplicate, names, time, False)
            for a, b in zip(source_pose, duplicate_pose):
                worst_translation = max(worst_translation, (a.translation - b.translation).length())
                worst_rotation = max(worst_rotation, _rotation_difference_degrees(a.rotation, b.rotation))
                worst_scale = max(worst_scale, (a.scale3d - b.scale3d).length())
            await asyncio.sleep(0)
        report['clips'][clip] = {
            'length': source.get_play_length(),
            'duplicate_length': duplicate.get_play_length(),
            'times': [round(time, 4) for time in times],
            'max_translation_cm': worst_translation,
            'max_rotation_deg': worst_rotation,
            'max_scale': worst_scale,
        }
    return report

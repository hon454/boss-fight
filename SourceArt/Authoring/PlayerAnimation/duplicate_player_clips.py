# Duplicates the Essential Sword & Shield Animation clips the player uses into _BossFight and swaps their
# skeleton to SKEL_DarkKnight. Run add_player_bones.py first so the shield_l and weapon_r tracks survive the swap.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAnimation/duplicate_player_clips.py', encoding='utf-8').read())
#   result = duplicate_player_clips()   # ends by placing the footstep notifies (SourceArt/Authoring/Footstep)
#   removed = remove_retired_clips()   # after build_player_locomotion.py no longer uses them
#   report = await compare_player_clips(call_tool)
# Content/_ThirdParty is read only. An existing duplicate is kept and only its skeleton is checked.
# Each duplicate carries a BFSource metadata tag with its source path. An asset at a target path without
# the tag is an older clip of another pack: references to it move to the new duplicate and it is deleted.
# Guard_Hit_02 moves its root 181.5 cm back with root motion off in the source; its duplicate turns root motion on so the
# guard hit montage carries the capsule. Knockdown_F/B/L/R fling the body about 490 cm with root motion off in the source; their
# duplicates turn it on so the hit grade montages carry the capsule. Guard_Begin, Guard_Idle and Guard_End play in the AnimBP's upper body layer, where a
# clip with root motion on pinned the capsule, so their duplicates keep it off.
# Move loops turn on root motion with Force Root Lock. The capsule still moves on its own (the AnimBP takes root
# motion from montages only), and Stride Warping in Graph mode reads the root speed from the clips.
# Stop clips do the same and get a Distance curve (DistanceCurveModifier) for distance matching in the Stop state.
# Walk_Stop_F and Jog_Stop_F settle in place after the feet stop, so their curve reaches 0 where the root stops.
# Run_Stop_01 slides to its last frame, so its curve reaches 0 at the end. A clip that already has the curve keeps it.
# Distance matching reads the curve with FAnimCurveBufferAccess, which needs the UniformIndexable curve codec, so stop
# clips use CCS_UniformIndexable (Lyra keeps the same kind of asset for its distance matched clips).
# The source of a turn in place turns its root at one rate over the whole 1.333 s, with both steps inside. The game turns the
# capsule in the first part and lets the body settle in the rest, so the root of the duplicate finishes at TURN_CLIPS' time. The
# bones under the root keep their place in the world: a planted foot stays planted while the capsule turns with the root, and
# the body trails the capsule by 20 to 30 degrees at that time and catches up as it settles. The feet are down by then, but for the last
# small step of 180. Force Root Lock holds the root, so the capsule alone turns.
import asyncio
import math

import unreal

PACK_ROOT = '/Game/_ThirdParty/EssentialAnimation/SwordShield/Animation/UE5/Sequence/SSH'
CLIP_FOLDER = '/Game/_BossFight/Player/Animation'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'
SOURCE_TAG = 'BFSource'

CLIPS = [
    ('Idle', 'Idle'),
    ('Walk_Loop', 'Walk_Loop_F'),
    ('Walk_Loop', 'Walk_Loop_B'),
    ('Walk_Loop', 'Walk_Loop_L'),
    ('Walk_Loop', 'Walk_Loop_R'),
    ('Jog_Loop', 'Jog_Loop_F'),
    ('Jog_Loop', 'Jog_Loop_B'),
    ('Jog_Loop', 'Jog_Loop_L'),
    ('Jog_Loop', 'Jog_Loop_R'),
    ('Run', 'Run_01'),
    ('Walk_Stop', 'Walk_Stop_F'),
    ('Jog_Stop', 'Jog_Stop_F'),
    ('Run', 'Run_Stop_01'),
    ('Roll', 'Roll_F'),
    ('Roll', 'Roll_L'),
    ('Roll', 'Roll_R'),
    ('Roll', 'Roll_BL'),
    ('Roll', 'Roll_BR'),
    ('Dodge', 'Dodge_03_B'),
    ('Attack', 'Attack_01'),
    ('Attack', 'Attack_02'),
    ('Attack', 'Attack_03'),
    ('Hurt', 'Hurt_Light_F'),
    ('Hurt', 'Hurt_Light_B'),
    ('Hurt', 'Hurt_Light_L'),
    ('Hurt', 'Hurt_Light_R'),
    ('Hurt', 'Die_01'),
    ('Guard', 'Guard_Begin'),
    ('Guard', 'Guard_Idle'),
    ('Guard', 'Guard_End'),
    ('Guard', 'Guard_Hit_01'),
    ('Guard', 'Guard_Hit_02'),
    ('Guard', 'Guard_Break'),
    ('Hurt', 'Hurt_Heavy'),
    ('Hurt', 'Getup_01'),
    ('Hurt', 'Getup_02'),
    ('Knockdown', 'Knockdown_F'),
    ('Knockdown', 'Knockdown_B'),
    ('Knockdown', 'Knockdown_L'),
    ('Knockdown', 'Knockdown_R'),
    ('Knockdown', 'Knockdown_D'),
    ('Turn-in-place', 'TurnInPlace_90_L'),
    ('Turn-in-place', 'TurnInPlace_90_R'),
    ('Turn-in-place', 'TurnInPlace_180_L'),
    ('Turn-in-place', 'TurnInPlace_180_R'),
]

# The degrees the root turns, and the time in seconds at which the root of the duplicate has finished.
TURN_CLIPS = {'TurnInPlace_90_L': (-90.0, 1.0), 'TurnInPlace_90_R': (90.0, 1.0), 'TurnInPlace_180_L': (-180.0, 1.1), 'TurnInPlace_180_R': (180.0, 1.1)}
TURN_TAG = 'BFTurn'
ROOT = 'root'
ROOT_CHILDREN = ['pelvis', 'ik_foot_root', 'ik_hand_root', 'interaction', 'center_of_mass']

STOP_CLIPS = {'Walk_Stop_F': False, 'Jog_Stop_F': False, 'Run_Stop_01': True}
ROOT_LOCKED_CLIPS = ['%s_Loop_%s' % (gait, direction) for gait in ('Walk', 'Jog') for direction in 'FBLR'] + ['Run_01'] + list(STOP_CLIPS) + list(TURN_CLIPS)
ROOT_MOTION_CLIPS = ['Guard_Hit_02', 'Knockdown_F', 'Knockdown_B', 'Knockdown_L', 'Knockdown_R']
NO_ROOT_MOTION_CLIPS = ['Guard_Begin', 'Guard_Idle', 'Guard_End']
RETIRED_CLIPS = ['Run_02']
DISTANCE_CURVE = 'Distance'
CURVE_COMPRESSION = 'CCS_UniformIndexable'
UNIFORM_INDEXABLE_CODEC = '/Script/Engine.AnimCurveCompressionCodec_UniformIndexable'

SHIELD_COMPARE_CLIPS = ['Idle', 'Jog_Loop_F', 'Roll_F']
SHIELD_CHAIN = ['root', 'pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05',
                'clavicle_l', 'upperarm_l', 'lowerarm_l', 'shield_l']
COMPARE_SAMPLES = 5
SAMPLE_RATE = 30.0


def source_path(folder, clip):
    return '%s/%s/UE5_SSH_%s_Seq' % (PACK_ROOT, folder, clip.replace('TurnInPlace', 'Turn-in-place'))


def duplicate_path(clip):
    return '%s/AS_Player_%s' % (CLIP_FOLDER, clip)


def _is_ours(path, source):
    asset = unreal.load_asset(path)
    return unreal.EditorAssetLibrary.get_metadata_tag(asset, SOURCE_TAG) == source


def _fix_redirector(path):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    folder, name = path.rsplit('/', 1)
    for data in registry.get_assets_by_path(folder, False):
        if str(data.asset_name) == name and data.is_redirector():
            unreal.get_editor_subsystem(unreal.EditorAssetSubsystem).fixup_redirectors([path], True)


def _duplicate(source, target):
    assets = unreal.EditorAssetLibrary
    if not assets.does_asset_exist(target):
        if not assets.duplicate_asset(source, target):
            raise RuntimeError('could not duplicate ' + source)
        return unreal.load_asset(target), True
    if _is_ours(target, source):
        return unreal.load_asset(target), False
    staging = target + '_New'
    if assets.does_asset_exist(staging):
        assets.delete_asset(staging)
    if not assets.duplicate_asset(source, staging):
        raise RuntimeError('could not duplicate ' + source)
    old = unreal.load_asset(target)
    new = unreal.load_asset(staging)
    assets.set_metadata_tag(new, SOURCE_TAG, source)
    if not assets.consolidate_assets(new, [old]):
        raise RuntimeError('could not move references from ' + target)
    _fix_redirector(target)
    if not assets.rename_asset(staging, target):
        raise RuntimeError('could not rename %s to %s' % (staging, target))
    return unreal.load_asset(target), True


def _find_or_create_curve_compression():
    path = CLIP_FOLDER + '/' + CURVE_COMPRESSION
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        settings = unreal.load_asset(path)
    else:
        settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset(CURVE_COMPRESSION, CLIP_FOLDER, unreal.AnimCurveCompressionSettings,
                                                                           unreal.AnimCurveCompressionSettingsFactory())
        if not settings:
            raise RuntimeError('could not create ' + path)
    codec_class = unreal.load_class(None, UNIFORM_INDEXABLE_CODEC)
    if settings.get_editor_property('codec').get_class() != codec_class:
        settings.set_editor_property('codec', unreal.new_object(codec_class, settings))
        unreal.EditorAssetLibrary.save_loaded_asset(settings, False)
    return settings


def _bake_turn(sequence, source, degrees, end_seconds):
    anim = unreal.AnimationLibrary
    keys = anim.get_num_keys(source)
    seconds = [anim.get_time_at_frame(source, key) for key in range(keys)]
    roots = [anim.get_bone_pose_for_frame(source, ROOT, key, False) for key in range(keys)]
    new_roots = []
    for time, root in zip(seconds, roots):
        new = unreal.Transform()
        new.translation = root.translation
        new.rotation = unreal.Rotator(0.0, 0.0, degrees * min(time / end_seconds, 1.0)).quaternion()
        new_roots.append(new)
    tracks = {ROOT: new_roots}
    for bone in ROOT_CHILDREN:
        poses = [anim.get_bone_pose_for_frame(source, bone, key, False) for key in range(keys)]
        tracks[bone] = [unreal.MathLibrary.make_relative_transform(pose * root, new) for pose, root, new in zip(poses, roots, new_roots)]
    for bone, track in tracks.items():
        if not sequence.controller.set_bone_track_keys(bone, [t.translation for t in track], [t.rotation for t in track], [t.scale3d for t in track], True):
            raise RuntimeError('could not write %s of %s' % (bone, sequence.get_path_name()))


def duplicate_player_clips():
    assets = unreal.EditorAssetLibrary
    curve_compression = _find_or_create_curve_compression()
    skeleton = unreal.load_asset(SKELETON)
    if not skeleton:
        raise RuntimeError('missing ' + SKELETON)

    result = {}
    for folder, clip in CLIPS:
        source = source_path(folder, clip)
        target = duplicate_path(clip)
        sequence, created = _duplicate(source, target)
        swapped = False
        if sequence.get_editor_property('skeleton') != skeleton:
            if not unreal.BFAnimationAuthoringLibrary.replace_skeleton(sequence, skeleton):
                raise RuntimeError('could not replace the skeleton of ' + target)
            swapped = True
        if assets.get_metadata_tag(sequence, SOURCE_TAG) != source:
            assets.set_metadata_tag(sequence, SOURCE_TAG, source)
            created = True
        if clip in ROOT_LOCKED_CLIPS and not (sequence.get_editor_property('enable_root_motion') and sequence.get_editor_property('force_root_lock')):
            sequence.set_editor_property('enable_root_motion', True)
            sequence.set_editor_property('force_root_lock', True)
            created = True
        if clip in ROOT_MOTION_CLIPS and not sequence.get_editor_property('enable_root_motion'):
            sequence.set_editor_property('enable_root_motion', True)
            created = True
        if clip in NO_ROOT_MOTION_CLIPS and sequence.get_editor_property('enable_root_motion'):
            sequence.set_editor_property('enable_root_motion', False)
            created = True
        if clip in STOP_CLIPS and not unreal.AnimationLibrary.does_curve_exist(sequence, DISTANCE_CURVE, unreal.RawCurveTrackTypes.RCT_FLOAT):
            modifier = unreal.new_object(unreal.DistanceCurveModifier)
            modifier.set_editor_property('curve_name', DISTANCE_CURVE)
            modifier.set_editor_property('stop_at_end', STOP_CLIPS[clip])
            if not unreal.BFAnimationAuthoringLibrary.apply_animation_modifier(modifier, sequence):
                raise RuntimeError('could not bake the distance curve of ' + target)
            created = True
        if clip in STOP_CLIPS and sequence.get_editor_property('curve_compression_settings') != curve_compression:
            sequence.set_editor_property('curve_compression_settings', curve_compression)
            created = True
        if clip in TURN_CLIPS and assets.get_metadata_tag(sequence, TURN_TAG) != str(TURN_CLIPS[clip]):
            _bake_turn(sequence, unreal.load_asset(source), *TURN_CLIPS[clip])
            assets.set_metadata_tag(sequence, TURN_TAG, str(TURN_CLIPS[clip]))
            created = True
        if created or swapped:
            assets.save_loaded_asset(sequence, False)
        result[target] = {'created': created, 'swapped': swapped,
                          'skeleton': sequence.get_editor_property('skeleton').get_path_name(),
                          'root_motion': sequence.get_editor_property('enable_root_motion'),
                          'root_lock': sequence.get_editor_property('force_root_lock')}
        if clip in STOP_CLIPS:
            result[target]['distance_curve'] = stop_distance_curve(sequence)
            result[target]['curve_compression'] = sequence.get_editor_property('curve_compression_settings').get_name()
    result['footsteps'] = _generate_footsteps()
    return result


def _generate_footsteps():
    script = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Footstep/generate_player_footsteps.py'
    scope = {}
    exec(open(script, encoding='utf-8').read(), scope)
    return scope['generate_player_footsteps']()


def stop_distance_curve(sequence):
    times, values = unreal.AnimationLibrary.get_float_keys(sequence, DISTANCE_CURVE)
    zero = next((t for t, v in zip(times, values) if v >= 0.0), None)
    return {'start_distance': round(-values[0], 1) if values else None, 'zero_time': round(zero, 4) if zero is not None else None,
            'length': round(sequence.get_play_length(), 4), 'keys': len(values)}


def remove_retired_clips():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    options = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
    result = {}
    for clip in RETIRED_CLIPS:
        path = duplicate_path(clip)
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            result[clip] = 'absent'
            continue
        referencers = [str(r) for r in registry.get_referencers(path, options) or [] if str(r) != path and unreal.EditorAssetLibrary.does_asset_exist(str(r))]
        result[clip] = {'referencers': referencers} if referencers else unreal.EditorAssetLibrary.delete_asset(path)
    return result


def _sample_times(length):
    last = math.floor(length * SAMPLE_RATE - 1) / SAMPLE_RATE
    return [last * index / (COMPARE_SAMPLES - 1) for index in range(COMPARE_SAMPLES)]


def _rotation_difference_degrees(a, b):
    dot = abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w)
    return math.degrees(2.0 * math.acos(min(1.0, dot)))


def _component_space(pose):
    transform = unreal.Transform()
    for local in pose:
        transform = local * transform
    return transform


async def compare_player_clips(call_tool):
    bones = await call_tool('EditorToolset.SkeletalMeshToolset.GetBoneNames',
                            mesh={'refPath': unreal.load_asset(MESH).get_path_name()})
    names = [unreal.Name(bone) for bone in bones]
    weapon = names.index(unreal.Name('weapon_r'))
    chain = [unreal.Name(bone) for bone in SHIELD_CHAIN]
    report = {'bones': len(names), 'clips': {}}
    for folder, clip in CLIPS:
        if clip in TURN_CLIPS:
            continue  # baked anew above; its bones under the root are not the source's
        source = unreal.load_asset(source_path(folder, clip))
        duplicate = unreal.load_asset(duplicate_path(clip))
        worst = {'translation_cm': 0.0, 'rotation_deg': 0.0, 'scale': 0.0, 'bone': ''}
        weapon_translation = 0.0
        shield = {'translation_cm': 0.0, 'rotation_deg': 0.0}
        times = _sample_times(source.get_play_length())
        for time in times:
            source_pose = unreal.AnimationLibrary.get_bone_poses_for_time(source, names, time, False)
            duplicate_pose = unreal.AnimationLibrary.get_bone_poses_for_time(duplicate, names, time, False)
            for index, (a, b) in enumerate(zip(source_pose, duplicate_pose)):
                translation = (a.translation - b.translation).length()
                if index == weapon:
                    weapon_translation = max(weapon_translation, translation)
                    continue
                rotation = _rotation_difference_degrees(a.rotation, b.rotation)
                if translation > worst['translation_cm'] or rotation > worst['rotation_deg']:
                    worst['bone'] = str(names[index])
                worst['translation_cm'] = max(worst['translation_cm'], translation)
                worst['rotation_deg'] = max(worst['rotation_deg'], rotation)
                worst['scale'] = max(worst['scale'], (a.scale3d - b.scale3d).length())
            if clip in SHIELD_COMPARE_CLIPS:
                a = _component_space(unreal.AnimationLibrary.get_bone_poses_for_time(source, chain, time, False))
                b = _component_space(unreal.AnimationLibrary.get_bone_poses_for_time(duplicate, chain, time, False))
                shield['translation_cm'] = max(shield['translation_cm'], (a.translation - b.translation).length())
                shield['rotation_deg'] = max(shield['rotation_deg'], _rotation_difference_degrees(a.rotation, b.rotation))
            await asyncio.sleep(0)
        entry = {
            'length': source.get_play_length(),
            'duplicate_length': duplicate.get_play_length(),
            'times': [round(time, 4) for time in times],
            'max_except_weapon_r': worst,
            'weapon_r_translation_cm': weapon_translation,
        }
        if clip in SHIELD_COMPARE_CLIPS:
            entry['shield_l_component_space'] = shield
        report['clips'][clip] = entry
    return report

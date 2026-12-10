# Builds the Flask: the mirrored Potion clip AS_Player_Potion_01, its montage AM_Player_Flask on the upper body slot, the heal
# and charge effects, IA_Flask and its keys, GA_Player_Flask, GE_Player_InitFlask (MaxFlaskCharges), and grants the ability and the
# effect to BP_PlayerCharacter (spec 2026-12-09-flask-stamina-bar AC1 ~ AC6).
# MaxFlaskCharges is set by its own startup effect after GE_Player_InitAttributes. GE_Player_InitAttributes has no build script, and
# writing its six modifiers back through SetProperties fails (EGameplayModEvaluationChannel 0 is refused for added elements).
# Run through unreal-mcp execute_python after build_player_locomotion.py build_player_anim_blueprint (it registers the
# UpperBody slot and puts it on the upper body layer):
#   exec(open(r'G:/BossFight/SourceArt/Authoring/PlayerAbilities/build_player_flask.py', encoding='utf-8').read())
#   result = await build_player_flask(call_tool)
# The source clip drinks with the left (shield) hand. The user chose the right hand (2026-12-09), so the clip
# is copied from the Fab original, moved to SKEL_DarkKnight, and mirrored left to right with a Mirror Data Table that pairs every
# _l bone with its _r bone and maps each bone on the mirror plane (root, pelvis, spine, neck, head) to itself.
# The mirror is baked into the copy; the AnimBP Mirror node is not used. Plain mirroring turns the sword
# 83.9 degrees in the hand (premise check 2026-12-10, premise 1), so after baking the weapon_r track (local to hand_r) is written
# back with the source clip's values. The Fab original is not changed. MirrorDataTableFactory needs a skeleton that Python cannot
# set, so the table is made by UBFAnimationAuthoringLibrary::CreateMirrorDataTable and its rows are written here.
# The skeleton swap stretches the hand bone translations; after mirroring they get the source partner's translations back.
# Potion_01 has no root motion but its root motion flag is on, which stops the capsule; the copy turns it off (AC2).
# The heal is the FlaskHeal montage notify at HEAL_SECONDS. UBFFlaskAbility spends one charge and heals there.
# Windows (BFAnimNotifyState_GrantTag):
#   State.WeaponHidden from 0 to WEAPON_REVEAL_SECONDS: ABFPlayerCharacter hides the sword mesh while it is open (AC3).
#   State.FlaskVisible from FLASK_SHOW_SECONDS to FLASK_HIDE_SECONDS: ABFPlayerCharacter shows the Flask bottle mesh while it
#   is open (AC3, added by the user 2026-12-10). The bottle mesh, socket and materials come from build_player_flask_bottle.py.
#   State.CancelWindow.Flask from HEAL_SECONDS to ACTION_OPEN_SECONDS: a Flask press there chains the next drink (AC5).
#   State.CancelWindow.Attack and .Guard from ACTION_OPEN_SECONDS to the end: attack and guard open (AC4).
#   State.CancelWindow.Move from MOVE_OPEN_SECONDS to the end: a held move input ends the drink and running opens.
# A chained drink plays the montage again from the FlaskHeal time with an inertialization blend in (premise 4).
# The heal is HEAL_MAX_HP_FRACTION of MaxHP, an attribute based magnitude on the target's MaxHP.
# Running it again rebuilds the clip from the Fab original and rewrites the montage, effects and grants.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so the montage is reloaded
# once after it is saved (same as build_player_guard.py).
import json

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
DATA_FOLDER = '/Game/_BossFight/Player/Data'
INPUT_FOLDER = '/Game/_BossFight/Input'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
SOURCE_CLIP = '/Game/Fab/EssentialAnimation/SwordShield/Animation/UE5/Sequence/SSH/Potion/UE5_SSH_Potion_01_Seq'

CLIP = 'AS_Player_Potion_01'
MIRROR_TABLE = 'MDT_Player_DarkKnight'
GRIP_BONE = 'weapon_r'
MIRROR_PLANE_TOLERANCE = 0.5  # cm from the mirror plane in the reference pose that counts as a centre bone
MONTAGE = 'AM_Player_Flask'
UPPER_BODY_SLOT = 'UpperBody'
BLEND_IN_SECONDS = 0.25
# Blend out over BLEND_OUT_SECONDS, started BLEND_OUT_TRIGGER_SECONDS before the clip end (the last frame holds for the rest).
# The trigger keeps the start at 2.25 s so the blend out (which ends the ability and its windows) starts after WEAPON_REVEAL_SECONDS.
# The blend out follows BLEND_OUT_CURVE: alpha(t) = integral of t^RISE (1-t)^SETTLE, normalised. The chest unwinds about 48 deg back
# to the locomotion stance; a symmetric hermite blend (0.5 s) turned every spine joint with the same bell, peaking in the middle,
# which read as a linear return. This curve starts from rest, peaks at RISE / (RISE + SETTLE) of the time and settles slowly
# (impl-5). Built-in out curves (exp, circular) jumped from 20 to 400+ deg/s on the first frame.
BLEND_OUT_SECONDS = 0.9
BLEND_OUT_TRIGGER_SECONDS = 0.25
BLEND_OUT_CURVE = 'Curve_Player_FlaskBlendOut'
BLEND_OUT_CURVE_RISE = 1.5
BLEND_OUT_CURVE_SETTLE = 3.0
BLEND_OUT_CURVE_KEYS = 21
# A move, attack, guard, dodge or hit cancel stops the montage with its own blend (UBFFlaskAbility::CancelBlendOut), unchanged from
# impl-4: a 0.9 s blend would hold the arms in the drink after the cancel.
CANCEL_BLEND_OUT_SECONDS = 0.5

HEAL_NOTIFY = 'FlaskHeal'
HEAL_TRACK = 'FlaskHeal'
HEAL_SECONDS = 1.0
ACTION_OPEN_SECONDS = 1.65
# The sword comes back 0.5 s after the actions open (user request 2026-12-10). An attack or guard cancel at or after
# ACTION_OPEN_SECONDS ends the montage and its windows, so the sword shows at the cancel.
WEAPON_REVEAL_SECONDS = 2.15
# A held move input ends the drink from MOVE_OPEN_SECONDS (user decision 2026-12-10). Until then the drink keeps the walk speed
# and no sprint. At 1.65 s the move cancel cut the upper body with the arm still raised (sword over the head, head turning
# 196 deg/s). Starts at the sword
# time and is tuned apart from it.
MOVE_OPEN_SECONDS = 2.15
# The bottle is in the hand while the sword is away (coordinator brief 2026-12-10). Tuned apart from the sword if needed.
FLASK_SHOW_SECONDS = 0.0
FLASK_HIDE_SECONDS = WEAPON_REVEAL_SECONDS
CHAIN_BLEND_IN_SECONDS = 0.2
WINDOWS = [
    ('WeaponHidden', 'State.WeaponHidden', 0.0, WEAPON_REVEAL_SECONDS),
    ('FlaskVisible', 'State.FlaskVisible', FLASK_SHOW_SECONDS, FLASK_HIDE_SECONDS),
    ('CancelWindowFlask', 'State.CancelWindow.Flask', HEAL_SECONDS, ACTION_OPEN_SECONDS),
    ('CancelWindowAttack', 'State.CancelWindow.Attack', ACTION_OPEN_SECONDS, None),
    ('CancelWindowGuard', 'State.CancelWindow.Guard', ACTION_OPEN_SECONDS, None),
    ('CancelWindowMove', 'State.CancelWindow.Move', MOVE_OPEN_SECONDS, None),
]

HEAL_EFFECT = 'GE_Player_FlaskHeal'
CHARGE_EFFECT = 'GE_Player_FlaskCharge'
INIT_EFFECT = 'GE_Player_InitFlask'
INIT_ATTRIBUTES_EFFECT = 'GE_Player_InitAttributes'
HEAL_MAX_HP_FRACTION = 0.4
MAX_FLASK_CHARGES = 4.0
COMBAT_SET = '/Script/BossFight.BFCombatAttributeSet'
PLAYER_SET = '/Script/BossFight.BFPlayerAttributeSet'

ABILITY = 'GA_Player_Flask'
ACTION = 'IA_Flask'
CONTEXT = INPUT_FOLDER + '/IMC_Player'
CONFIG = INPUT_FOLDER + '/DA_InputConfig'
INPUT_TAG = 'InputTag.Flask'
KEYS = ['R', 'Gamepad_FaceButton_Left']

EAL = unreal.EditorAssetLibrary


def _attribute(owner, name):
    return {'attributeName': name, 'attribute': '%s:%s' % (owner, name), 'attributeOwner': {'refPath': owner}}


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


async def _get(call_tool, path, names):
    return json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': path}, properties=names))


def _cdo(folder, name):
    return '%s/%s.Default__%s_C' % (folder, name, name)


def _class(folder, name):
    return '%s/%s.%s_C' % (folder, name, name)


def _delete(path):
    if EAL.does_asset_exist(path) and not EAL.delete_asset(path):
        raise RuntimeError('could not delete ' + path)


def _mirror_table():
    path = '%s/%s' % (ANIMATION_FOLDER, MIRROR_TABLE)
    table = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if not table:
        table = unreal.BFAnimationAuthoringLibrary.create_mirror_data_table(unreal.load_asset(SKELETON), ANIMATION_FOLDER, MIRROR_TABLE)
        if not table:
            raise RuntimeError('could not create ' + path)
    table.set_editor_property('skeleton', unreal.load_asset(SKELETON))
    return table


def _fill_mirror_rows(table, sequence):
    pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(sequence, 0.0, unreal.AnimPoseEvaluationOptions())
    names = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(pose)]
    rows = []
    for name in names:
        for side, other in (('_l', '_r'), ('_r', '_l')):
            if name.endswith(side) and (name[:-2] + other) in names:
                rows.append({'Name': name, 'MirroredName': name[:-2] + other, 'MirrorEntryType': 'Bone'})
    # A bone with no row is not mirrored at all (FAnimationRuntime::MirrorPose skips INDEX_NONE), so the torso and head kept the
    # source's lean and twist. Bones on the mirror plane map to themselves, as the engine's own table builder does
    # (bOnMirrorPairFindReplaceFailedMapToSelf). Off-centre bones without a partner (shield_l, ik_hand_gun) stay unmapped: a self
    # row would flip their offset to the other side.
    paired = {r['Name'] for r in rows}
    axis = table.get_editor_property('mirror_axis')
    for name in names:
        if name in paired:
            continue
        location = unreal.AnimPoseExtensions.get_ref_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD).translation
        offset = {unreal.AxisType.X: location.x, unreal.AxisType.Y: location.y, unreal.AxisType.Z: location.z}[axis]
        if abs(offset) < MIRROR_PLANE_TOLERANCE:
            rows.append({'Name': name, 'MirroredName': name, 'MirrorEntryType': 'Bone'})
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows), unreal.MirrorTableRow.static_struct()):
        raise RuntimeError('could not fill ' + MIRROR_TABLE)
    table.set_editor_property('skeleton', unreal.load_asset(SKELETON))
    EAL.save_loaded_asset(table, False)
    return {'rows': len(rows), 'self': sorted(r['Name'] for r in rows if r['Name'] == r['MirroredName']),
            'unpaired': [n for n in names if not any(r['Name'] == n for r in rows)]}


def _swap_changed_tracks(sequence):
    # ReplaceSkeleton rewrites the translation keys of the hand tracks (wrist, finger and thumb bones of both hands, 43 tracks,
    # 2026-12-10): middle_01_l goes from 6.10 to 16.59, which stretches the fingers and opens the drinking fist. Rotations, the
    # root and the pelvis are unchanged. The clip copies of duplicate_player_clips.py keep the source lengths (Idle middle_01 6.10).
    # Writing the source keys back before mirroring did not help (2026-12-10: still 16.59 after mirroring), presumably because
    # MirrorModifier reads the clip's compressed data, still built from the stretched keys. So the names are collected here and fixed after mirroring.
    anim = unreal.AnimationLibrary
    source = unreal.load_asset(SOURCE_CLIP)
    keys = anim.get_num_keys(sequence)
    changed = []
    for name in [str(n) for n in anim.get_animation_track_names(sequence)]:
        for f in range(0, keys, 10):
            a = anim.get_bone_pose_for_frame(source, name, f, False).translation
            b = anim.get_bone_pose_for_frame(sequence, name, f, False).translation
            if (a - b).length() > 0.001:
                changed.append(name)
                break
    return changed


def _mirror_partner(name):
    for side, other in (('_l', '_r'), ('_r', '_l')):
        if name.endswith(side):
            return name[:-2] + other
    return name


def _fix_mirrored_translations(sequence, names):
    # On SKEL_DarkKnight the mirror turns a paired bone's local translation into the negated translation of its partner
    # (hand_l 27.25 -> hand_r -27.25). Each swap-changed track gets the negated source translation of its partner and keeps
    # the mirrored rotation. The 2026-12-10 bake checked the result against the source mirrored left to right: fingers 0.0 cm, every bone under 1.7 cm.
    anim = unreal.AnimationLibrary
    source = unreal.load_asset(SOURCE_CLIP)
    keys = anim.get_num_keys(sequence)
    fixed = []
    for name in names:
        if name == GRIP_BONE:
            continue  # written back as the grip in _build_clip
        partner = _mirror_partner(name)
        if partner not in names:
            raise RuntimeError('%s changed in the skeleton swap but its mirror partner %s did not' % (name, partner))
        dst = [anim.get_bone_pose_for_frame(sequence, name, f, False) for f in range(keys)]
        src = [anim.get_bone_pose_for_frame(source, partner, f, False).translation * -1.0 for f in range(keys)]
        sequence.controller.set_bone_track_keys(name, src, [t.rotation for t in dst], [t.scale3d for t in dst], True)
        fixed.append(name)
    return fixed


def _build_clip(report):
    path = '%s/%s' % (ANIMATION_FOLDER, CLIP)
    _delete(path)
    unreal.SystemLibrary.collect_garbage()
    if not EAL.duplicate_asset(SOURCE_CLIP, path):
        raise RuntimeError('could not copy ' + SOURCE_CLIP)
    if not unreal.BFAnimationAuthoringLibrary.replace_skeleton(unreal.load_asset(path), unreal.load_asset(SKELETON)):
        raise RuntimeError('could not move %s to %s' % (CLIP, SKELETON))
    sequence = unreal.load_asset(path)
    sequence.set_editor_property('enable_root_motion', False)
    swap_changed = _swap_changed_tracks(sequence)

    keys = unreal.AnimationLibrary.get_num_keys(sequence)
    grip = [unreal.AnimationLibrary.get_bone_pose_for_frame(sequence, GRIP_BONE, frame, False) for frame in range(keys)]
    if GRIP_BONE in swap_changed:
        source = unreal.load_asset(SOURCE_CLIP)
        for frame, pose in enumerate(grip):
            pose.translation = unreal.AnimationLibrary.get_bone_pose_for_frame(source, GRIP_BONE, frame, False).translation

    table = _mirror_table()
    report[MIRROR_TABLE] = _fill_mirror_rows(table, sequence)
    modifier = unreal.MirrorModifier()
    modifier.set_editor_property('mirror_data_table', table)
    if not unreal.BFAnimationAuthoringLibrary.apply_animation_modifier(modifier, sequence):
        raise RuntimeError('could not mirror ' + CLIP)
    sequence.controller.set_bone_track_keys(GRIP_BONE, [t.translation for t in grip], [t.rotation for t in grip], [t.scale3d for t in grip], True)
    report['translations_fixed'] = _fix_mirrored_translations(sequence, swap_changed)
    EAL.save_loaded_asset(sequence, False)
    sequence = unreal.load_asset(path)
    after = unreal.AnimationLibrary.get_bone_pose_for_frame(sequence, GRIP_BONE, keys // 2, False)
    report[CLIP] = {
        'keys': keys,
        'length': round(sequence.get_play_length(), 4),
        'root_motion': sequence.get_editor_property('enable_root_motion'),
        'skeleton': sequence.get_editor_property('skeleton').get_path_name(),
        'grip_mid_rotation_kept': grip[keys // 2].rotation.is_near_equal(after.rotation, 0.0001) if hasattr(grip[keys // 2].rotation, 'is_near_equal') else str(after.rotation),
    }
    return sequence


def _report_montage(montage):
    anim = unreal.AnimationLibrary
    windows = []
    heals = []
    for event in anim.get_animation_notify_events(montage):
        state = event.get_editor_property('notify_state_class')
        notify = event.get_editor_property('notify')
        start = anim.get_anim_notify_event_trigger_time(event)
        if state and state.get_class() == unreal.BFAnimNotifyState_GrantTag.static_class():
            tag = str(state.get_editor_property('granted_tag').get_editor_property('tag_name'))
            windows.append((tag, round(start, 4), round(start + anim.get_anim_notify_event_duration(event), 4)))
        elif notify and notify.get_class() == unreal.AnimNotify_PlayMontageNotify.static_class():
            heals.append((str(notify.get_editor_property('notify_name')), round(start, 4)))
    return {
        'length': round(montage.get_play_length(), 4),
        'blend': (montage.get_editor_property('blend_in').get_editor_property('blend_time'), montage.get_editor_property('blend_out').get_editor_property('blend_time')),
        'blend_out_trigger': montage.get_editor_property('blend_out_trigger_time'),
        'blend_out_curve': (str(montage.get_editor_property('blend_out').get_editor_property('blend_option')),
                            str(montage.get_editor_property('blend_out').get_editor_property('custom_curve'))),
        'slots': [str(track.get_editor_property('slot_name')) for track in montage.get_editor_property('slot_anim_tracks')],
        'group': str(montage.get_group_name()) if hasattr(montage, 'get_group_name') else None,
        'windows': sorted(windows, key=lambda w: (w[1], w[0])),
        'notifies': heals,
    }


def _blend_out_keys():
    """(time, value, slope) keys of the blend out curve on t = 0..1."""
    n = 2000
    v = [(i / n) ** BLEND_OUT_CURVE_RISE * (1 - i / n) ** BLEND_OUT_CURVE_SETTLE for i in range(n + 1)]
    cum = [0.0]
    for i in range(n):
        cum.append(cum[-1] + (v[i] + v[i + 1]) / 2 / n)
    keys = []
    for k in range(BLEND_OUT_CURVE_KEYS):
        i = round(k / (BLEND_OUT_CURVE_KEYS - 1) * n)
        keys.append((i / n, cum[i] / cum[-1], v[i] / cum[-1]))
    return keys


def _build_blend_out_curve():
    path = '%s/%s' % (ANIMATION_FOLDER, BLEND_OUT_CURVE)
    curve = unreal.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        BLEND_OUT_CURVE, ANIMATION_FOLDER, unreal.CurveFloat, unreal.CurveFloatFactory())
    if not curve:
        raise RuntimeError('could not create ' + path)
    keys = []
    for t, value, slope in _blend_out_keys():
        key = unreal.RichCurveKey()
        key.set_editor_property('time', t)
        key.set_editor_property('value', value)
        key.set_editor_property('interp_mode', unreal.RichCurveInterpMode.RCIM_CUBIC)
        key.set_editor_property('tangent_mode', unreal.RichCurveTangentMode.RCTM_USER)
        key.set_editor_property('arrive_tangent', slope)
        key.set_editor_property('leave_tangent', slope)
        keys.append(key)
    float_curve = curve.get_editor_property('float_curve')
    float_curve.set_keys(keys)
    curve.set_editor_property('float_curve', float_curve)
    EAL.save_loaded_asset(curve, False)
    return curve


async def _build_montage(call_tool, clip, report):
    path = '%s/%s' % (ANIMATION_FOLDER, MONTAGE)
    _delete(path)
    unreal.SystemLibrary.collect_garbage()
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', clip)
    montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(MONTAGE, ANIMATION_FOLDER, unreal.AnimMontage, factory)
    if not montage:
        raise RuntimeError('could not create ' + path)
    tracks = list(montage.get_editor_property('slot_anim_tracks'))
    track = tracks[0]
    track.set_editor_property('slot_name', UPPER_BODY_SLOT)
    tracks[0] = track
    montage.set_editor_property('slot_anim_tracks', tracks)
    for name, seconds in (('blend_in', BLEND_IN_SECONDS), ('blend_out', BLEND_OUT_SECONDS)):
        blend = montage.get_editor_property(name)
        blend.set_editor_property('blend_time', seconds)
        if name == 'blend_out':
            blend.set_editor_property('blend_option', unreal.AlphaBlendOption.CUSTOM)
            blend.set_editor_property('custom_curve', _build_blend_out_curve())
        montage.set_editor_property(name, blend)
    montage.set_editor_property('enable_auto_blend_out', True)
    montage.set_editor_property('blend_out_trigger_time', BLEND_OUT_TRIGGER_SECONDS)

    anim = unreal.AnimationLibrary
    length = clip.get_play_length()
    anim.add_animation_notify_track(montage, HEAL_TRACK)
    notify = anim.add_animation_notify_event(montage, HEAL_TRACK, HEAL_SECONDS, unreal.AnimNotify_PlayMontageNotify)
    if not notify:
        raise RuntimeError('could not add %s to %s' % (HEAL_NOTIFY, MONTAGE))
    notify.set_editor_property('notify_name', HEAL_NOTIFY)
    states = []
    for track, tag, start, end in WINDOWS:
        anim.add_animation_notify_track(montage, track)
        state = anim.add_animation_notify_state_event(montage, track, start, (length if end is None else end) - start, unreal.BFAnimNotifyState_GrantTag)
        if not state:
            raise RuntimeError('could not add %s to %s' % (track, MONTAGE))
        states.append((state, tag))
    for state, tag in states:
        await _set(call_tool, state.get_path_name(), {'GrantedTag': {'tagName': tag}})
    EAL.save_loaded_asset(montage, False)
    unreal.EditorLoadingAndSavingUtils.reload_packages([montage.get_outermost()])
    montage = unreal.load_asset(path)
    EAL.save_loaded_asset(montage, False)
    report[MONTAGE] = _report_montage(montage)
    return montage


def _effect_blueprint(name):
    path = '%s/%s' % (DATA_FOLDER, name)
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.GameplayEffect)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DATA_FOLDER, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


async def _compile_and_save(call_tool, blueprint, saved):
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})
    saved.append(EAL.save_loaded_asset(blueprint, False))


async def _effect(call_tool, name, modifiers, saved):
    blueprint = _effect_blueprint(name)
    await _set(call_tool, _cdo(DATA_FOLDER, name), {'GEComponents': [], 'Modifiers': [], 'DurationPolicy': 'Instant'})
    await _set(call_tool, _cdo(DATA_FOLDER, name), {'Modifiers': modifiers})
    await _compile_and_save(call_tool, blueprint, saved)


async def _build_effects(call_tool, saved, report):
    await _effect(call_tool, HEAL_EFFECT, [{
        'attribute': _attribute(COMBAT_SET, 'HP'),
        'modifierOp': 'AddBase',
        'modifierMagnitude': {'magnitudeCalculationType': 'AttributeBased', 'attributeBasedMagnitude': {
            'coefficient': {'value': HEAL_MAX_HP_FRACTION},
            'backingAttribute': {'attributeToCapture': _attribute(COMBAT_SET, 'MaxHP'), 'attributeSource': 'Target', 'bSnapshot': False},
        }},
    }], saved)
    await _effect(call_tool, CHARGE_EFFECT, [{
        'attribute': _attribute(PLAYER_SET, 'FlaskCharges'),
        'modifierOp': 'AddBase',
        'modifierMagnitude': {'magnitudeCalculationType': 'ScalableFloat', 'scalableFloatMagnitude': {'value': -1.0}},
    }], saved)

    await _effect(call_tool, INIT_EFFECT, [{
        'attribute': _attribute(PLAYER_SET, 'MaxFlaskCharges'),
        'modifierOp': 'Override',
        'modifierMagnitude': {'magnitudeCalculationType': 'ScalableFloat', 'scalableFloatMagnitude': {'value': MAX_FLASK_CHARGES}},
    }], saved)
    for name in (HEAL_EFFECT, CHARGE_EFFECT, INIT_EFFECT):
        report[name] = await _get(call_tool, _cdo(DATA_FOLDER, name), ['DurationPolicy', 'Modifiers'])


def _tag_name(mapping):
    return str(unreal.GameplayTagLibrary.get_tag_name(mapping.get_editor_property('input_tag')))


async def _build_input(call_tool, saved):
    path = '%s/%s' % (INPUT_FOLDER, ACTION)
    action = unreal.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(ACTION, INPUT_FOLDER, unreal.InputAction, unreal.InputAction_Factory())
    action.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)

    context = unreal.load_asset(CONTEXT)
    mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
    for key_name in KEYS:
        users = [m.action.get_name() for m in mappings if str(m.key.get_editor_property('key_name')) == key_name and m.action != action]
        if users:
            raise RuntimeError('%s is already mapped to %s' % (key_name, users))
    mapped = {str(m.key.get_editor_property('key_name')) for m in mappings if m.action == action}
    for key_name in KEYS:
        if key_name not in mapped:
            key = unreal.Key()
            key.set_editor_property('key_name', key_name)
            context.map_key(action, key)
    for m in list(context.get_editor_property('default_key_mappings').get_editor_property('mappings')):
        if m.action == action and str(m.key.get_editor_property('key_name')) not in KEYS:
            context.unmap_key(action, m.key)

    config = unreal.load_asset(CONFIG)
    entries = []
    found = False
    for mapping in config.get_editor_property('ability_input_mappings'):
        mapped_action = mapping.get_editor_property('input_action')
        if mapped_action == action:
            if found:
                continue
            found = True
            tag = INPUT_TAG
        else:
            tag = _tag_name(mapping)
        entries.append({'InputAction': {'refPath': mapped_action.get_path_name()} if mapped_action else None, 'InputTag': {'TagName': tag}})
    if not found:
        entries.append({'InputAction': {'refPath': action.get_path_name()}, 'InputTag': {'TagName': INPUT_TAG}})
    for value in ([], entries):
        await _set(call_tool, config.get_path_name(), {'AbilityInputMappings': value})

    saved.extend(EAL.save_loaded_asset(asset, False) for asset in (action, context, config))
    return {
        'keys': sorted(str(m.key.get_editor_property('key_name')) for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if m.action == action),
        'ability': [(_tag_name(m), m.get_editor_property('input_action').get_name() if m.get_editor_property('input_action') else None)
                    for m in config.get_editor_property('ability_input_mappings')],
    }


async def _build_ability(call_tool, montage, saved, report):
    path = '%s/%s' % (ABILITY_FOLDER, ABILITY)
    if EAL.does_asset_exist(path):
        blueprint = unreal.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.BFFlaskAbility)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ABILITY, ABILITY_FOLDER, unreal.Blueprint, factory)
        if not blueprint:
            raise RuntimeError('could not create ' + path)
    await _set(call_tool, _cdo(ABILITY_FOLDER, ABILITY), {
        'FlaskMontage': {'refPath': montage.get_path_name()},
        'HealNotifyName': HEAL_NOTIFY,
        'HealEffect': {'refPath': _class(DATA_FOLDER, HEAL_EFFECT)},
        'ChargeCostEffect': {'refPath': _class(DATA_FOLDER, CHARGE_EFFECT)},
    })
    cdo = unreal.find_object(None, _cdo(ABILITY_FOLDER, ABILITY))
    blend = cdo.get_editor_property('chain_blend_in')
    alpha = blend.get_editor_property('blend')
    alpha.set_editor_property('blend_time', CHAIN_BLEND_IN_SECONDS)
    blend.set_editor_property('blend', alpha)
    blend.set_editor_property('blend_mode', unreal.MontageBlendMode.INERTIALIZATION)
    cdo.set_editor_property('chain_blend_in', blend)
    cancel = cdo.get_editor_property('cancel_blend_out')
    cancel.set_editor_property('blend_time', CANCEL_BLEND_OUT_SECONDS)
    cancel.set_editor_property('blend_option', unreal.AlphaBlendOption.HERMITE_CUBIC)
    cdo.set_editor_property('cancel_blend_out', cancel)
    await _compile_and_save(call_tool, blueprint, saved)
    cdo = unreal.find_object(None, _cdo(ABILITY_FOLDER, ABILITY))
    report[ABILITY] = {
        'montage': cdo.get_editor_property('flask_montage').get_name(),
        'heal_notify': str(cdo.get_editor_property('heal_notify_name')),
        'heal_effect': cdo.get_editor_property('heal_effect').get_name(),
        'charge_effect': cdo.get_editor_property('charge_cost_effect').get_name(),
        'chain_blend': (str(cdo.get_editor_property('chain_blend_in').get_editor_property('blend_mode')),
                        cdo.get_editor_property('chain_blend_in').get_editor_property('blend').get_editor_property('blend_time')),
        'cancel_blend_out': (str(cdo.get_editor_property('cancel_blend_out').get_editor_property('blend_option')),
                             cdo.get_editor_property('cancel_blend_out').get_editor_property('blend_time')),
    }


async def _grant(call_tool, saved, report):
    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    grant = {'ability': {'refPath': _class(ABILITY_FOLDER, ABILITY)}, 'inputTag': {'tagName': INPUT_TAG}}
    current = (await _get(call_tool, player_cdo, ['StartupAbilities']))['StartupAbilities']
    kept = [g for g in current if g['ability'] and g['ability']['refPath'] != grant['ability']['refPath']]
    await _set(call_tool, player_cdo, {'StartupAbilities': []})
    await _set(call_tool, player_cdo, {'StartupAbilities': kept + [grant]})
    await _compile_and_save(call_tool, unreal.load_asset(PLAYER), saved)
    init_class = _class(DATA_FOLDER, INIT_EFFECT)
    effects = [e for e in (await _get(call_tool, player_cdo, ['StartupEffects']))['StartupEffects'] if e and e.get('refPath') != init_class]
    after = next((i + 1 for i, e in enumerate(effects) if e['refPath'] == _class(DATA_FOLDER, INIT_ATTRIBUTES_EFFECT)), 0)
    effects.insert(after, {'refPath': init_class})
    await _set(call_tool, player_cdo, {'StartupEffects': effects})
    await _compile_and_save(call_tool, unreal.load_asset(PLAYER), saved)
    report['player'] = await _get(call_tool, player_cdo, ['StartupAbilities', 'StartupEffects'])


async def build_player_flask(call_tool):
    saved = []
    report = {}
    clip = _build_clip(report)
    montage = await _build_montage(call_tool, clip, report)
    await _build_effects(call_tool, saved, report)
    report['input'] = await _build_input(call_tool, saved)
    await _build_ability(call_tool, montage, saved, report)
    await _grant(call_tool, saved, report)
    report['upper_body_slot_group'] = str(unreal.BFAnimationAuthoringLibrary.get_slot_group_name(unreal.load_asset(SKELETON), UPPER_BODY_SLOT))
    report['saved'] = saved
    return report

# Builds the Flask: the mirrored Potion clip AS_Player_Potion_01, its montage AM_Player_Flask on the upper body slot, the heal
# and charge effects, IA_Flask and its keys, GA_Player_Flask, GE_Player_InitFlask (MaxFlaskCharges), and grants the ability and the
# effect to BP_PlayerCharacter (spec 2026-12-09-flask-stamina-bar AC1 ~ AC6, reworked by 2026-12-10-flask-draw-drink-stow).
# MaxFlaskCharges is set by its own startup effect after GE_Player_InitAttributes, which has no build script of its own
# (build_player_stamina.py writes only its MaxStamina).
# Run in the editor with Tools\Editor.ps1 python after build_player_locomotion.py build_player_anim_blueprint (it registers the
# UpperBody slot and puts it on the upper body layer):
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_flask.py', encoding='utf-8').read())
#   result = await build_player_flask(call_tool)
# rebuild_mirror_table() rebuilds only the Mirror Data Table. rebuild_flask_montage(call_tool) rebuilds only the montage (its
# notifies and windows) and GA_Player_Flask on the saved clips: use it when a time above the clip changes.
# rebuild_flask_chain_clip() rebuilds only AS_Player_Potion_Chain_01, the motion between chained drinks (Q-080). The upper body changes
# over to it in ABP_Player: run build_player_locomotion.py insert_flask_chain_slot once.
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
#   State.InputWindow.Flask from INPUT_OPEN_SECONDS to WEAPON_REVEAL_SECONDS: a Flask press there is held by the input buffer
#   without expiring (spec 2026-12-10-flask-draw-drink-stow AC5, AC6).
#   The FlaskChainOpen montage notify at CHAIN_OPEN_SECONDS: UBFFlaskAbility takes a press the buffer holds there and chains the
#   drink. A montage notify is a branching point and fires at its position however long the frame is (impl-5: a 0.05 s cancel
#   window pulse let a press inside it chain at once, and a 10 fps frame stepped over it).
#   State.CancelWindow.Flask from WEAPON_REVEAL_SECONDS to the end: a press held from after CHAIN_OPEN_SECONDS runs there and draws the
#   bottle again from 0.
#   State.CancelWindow.Attack and .Guard from ACTION_OPEN_SECONDS to the end: attack and guard open (AC2).
#   State.CancelWindow.Move from MOVE_OPEN_SECONDS to the end: a held move input ends the drink and running opens.
# A chained drink plays the montage again from the FlaskChainRewind notify (CHAIN_REWIND_SECONDS) with an inertialization
# blend in (premise 4) and heals at the FlaskHeal notify, CHAIN_OPEN_SECONDS - CHAIN_REWIND_SECONDS (1.15 s) after the previous heal.
# The heal is HEAL_MAX_HP_FRACTION of MaxHP, an attribute based magnitude on the target's MaxHP.
# The stow (AC3, after START_SECONDS of the key file) is baked into the upper body (the key file's CHAIN_ROOT) after a save, from the played poses of the saved
# clip. A played pose is not a key (the skeleton plays weapon_r at 1/6 of its key), so the translation keys written back are the
# ones this build set. After the second save a guard (_stow_guard) checks the played poses: up to START_SECONDS every track equal
# to the unbaked clip, every bone length and scale unchanged at all times, and the hand bones at the source's lengths. It raises
# if any goes over STOW_GUARD_CM or STOW_GUARD_DEGREES.
# The bottle fit (_fit_bottle, Q-154) comes last: while the bottle is in the hand the right fingers open around it, and while it is
# at the mouth two-bone IK moves the right arm so that the lower edge of its rim comes in front of the lower lip, RIM_GAP from the visor. The poses and their times are in GRIP_KEYS, worked out for
# SM_Player_Flask in the flask_r socket: run build_player_flask_bottle.py first. The chain clip starts from the fitted drink clip.
# Running it again rebuilds the clip from the Fab original and rewrites the montage, effects and grants.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so the montage is reloaded
# once after it is saved (same as build_player_guard.py).
import json
import math

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
MONTAGE_FOLDER = '/Game/_BossFight/Player/Montages'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
DATA_FOLDER = '/Game/_BossFight/Player/Data'
INPUT_FOLDER = '/Game/_BossFight/Input'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
# ADR 0014 key file of the stow path (AC3), relative to the project folder. Baked after the mirror step.
STOW_KEYS = 'SourceArt/Generated/PlayerFlaskStow/stow_keys.py'
SOURCE_CLIP = '/Game/_ThirdParty/EssentialAnimation/SwordShield/Animation/UE5/Sequence/SSH/Potion/UE5_SSH_Potion_01_Seq'
# The hand and arm around the bottle, applied after the stow.
GRIP_KEYS = 'SourceArt/Generated/PlayerFlaskGrip/grip_keys.py'

CLIP = 'AS_Player_Potion_01'
CHAIN_CLIP = 'AS_Player_Potion_Chain_01'
CHAIN_KEYS = 'SourceArt/Generated/PlayerFlaskChain/chain_keys.py'
CHAIN_CHANNELS = ('lower', 'tilt', 'head', 'chest', 'shoulder', 'elbow', 'away')
PLAYER_MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'
MIRROR_TABLE = 'MDT_Player_DarkKnight'
NEUTRAL_CLIP = '/Game/_BossFight/Player/Animation/AS_Player_Idle'
UPPER_BODY_ROOT = 'spine_01'
FLASK_DEFINITION = '/Game/_BossFight/Player/Flask/DA_Player_Flask'
GRIP_BONE = 'weapon_r'
MIRROR_PLANE_TOLERANCE = 0.5  # cm from the mirror plane in the reference pose that counts as a centre bone
MONTAGE = 'AM_Player_Flask'
UPPER_BODY_SLOT = 'UpperBody'
# Not registered on the skeleton: the engine counts an unregistered slot in DefaultGroup.
UPPER_BODY_CHAIN_SLOT = 'UpperBodyChain'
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
HEAL_SECONDS = 1.0
CHAIN_REWIND_NOTIFY = 'FlaskChainRewind'
# A press held before this notify chains; a press after it draws again at WEAPON_REVEAL_SECONDS (spec AC5, AC6).
CHAIN_OPEN_NOTIFY = 'FlaskChainOpen'
# 0.60 ~ 1.75 s is one loop of the chain clip: between drinks the bottle stays near the mouth and the head does the gulp (Q-080, the
# user's choice). The drink clip has the bottle on its way down and up at these times (Q-076). The chain heal interval is 1.15 s.
CHAIN_OPEN_SECONDS = 1.75
CHAIN_REWIND_SECONDS = 0.60
# Their times are in CHAIN_KEYS, with the curves they belong to.
CHAIN_MOTION_JOIN_NOTIFY = 'FlaskChainMotionJoin'
CHAIN_MOTION_LEAVE_NOTIFY = 'FlaskChainMotionLeave'
# A press from here is held until the chain (user 2026-12-10); before it the press expires after the 0.35 s buffer. A chained drink
# starts at CHAIN_REWIND_SECONDS, so the window must not open later than that: a press right after a chain would be lost (Q-076).
INPUT_OPEN_SECONDS = CHAIN_REWIND_SECONDS
# Attack and guard can cancel the drink from here. Apart from CHAIN_OPEN_SECONDS (Q-076).
ACTION_OPEN_SECONDS = 1.65
# The sword comes back 0.5 s after the actions open (user request 2026-12-10). An attack or guard cancel at or after
# ACTION_OPEN_SECONDS ends the montage and its windows, so the sword shows at the cancel.
WEAPON_REVEAL_SECONDS = 2.15
# AC3 guard after the stow bake: the drink up to START_SECONDS stays the unbaked clip, and no arm bone changes length.
STOW_GUARD_CM = 0.01
STOW_GUARD_DEGREES = 0.01
# A held move input ends the drink from MOVE_OPEN_SECONDS (user decision 2026-12-10). Until then the drink keeps the walk speed
# and no sprint. At 1.65 s the move cancel cut the upper body with the arm still raised (sword over the head, head turning
# 196 deg/s). Starts at the sword
# time and is tuned apart from it.
MOVE_OPEN_SECONDS = 2.15
# The bottle shows when the right hand stops behind the right hip (user 2026-12-10, premise 1: 31 ~ 34 cm from thigh_r in PIE).
FLASK_SHOW_SECONDS = 0.27
FLASK_HIDE_SECONDS = WEAPON_REVEAL_SECONDS
CHAIN_BLEND_IN_SECONDS = 0.2
NOTIFIES = [
    (HEAL_NOTIFY, HEAL_SECONDS),
    (CHAIN_REWIND_NOTIFY, CHAIN_REWIND_SECONDS),
    (CHAIN_OPEN_NOTIFY, CHAIN_OPEN_SECONDS),
]
WINDOWS = [
    ('WeaponHidden', 'State.WeaponHidden', 0.0, WEAPON_REVEAL_SECONDS),
    ('FlaskVisible', 'State.FlaskVisible', FLASK_SHOW_SECONDS, FLASK_HIDE_SECONDS),
    ('InputWindowFlask', 'State.InputWindow.Flask', INPUT_OPEN_SECONDS, WEAPON_REVEAL_SECONDS),
    ('CancelWindowFlask', 'State.CancelWindow.Flask', WEAPON_REVEAL_SECONDS, None),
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

# The drink cue on the montage and the height of the heal cue. build_player_flask_cues.py owns their values.
CUES_SCRIPT = 'SourceArt/Authoring/PlayerAbilities/build_player_flask_cues.py'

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


def _cues():
    cues = {}
    exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + CUES_SCRIPT, encoding='utf-8').read(), cues)
    return cues


def _mirror_table():
    # The Skeleton is not set here. In 5.9 a Skeleton change through PostEditChangeProperty calls
    # UMirrorDataTable::InvalidateCachedSkeletonData, which saves a stale skeleton GUID, and every load after that (cook, PIE,
    # tests) warns "MirrorDataTable ... is out of date with its skeleton" (Q-010). The JSON import in _fill_mirror_rows makes the
    # table object again with no GUID, and the engine warns only for a stale GUID, not for an unset one. The only engine call that
    # writes the real GUID (UpdateFromFindReplaceExpressions) would rewrite the rows.
    path = '%s/%s' % (ANIMATION_FOLDER, MIRROR_TABLE)
    table = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if not table:
        table = unreal.BFAnimationAuthoringLibrary.create_mirror_data_table(unreal.load_asset(SKELETON), ANIMATION_FOLDER, MIRROR_TABLE)
        if not table:
            raise RuntimeError('could not create ' + path)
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
    # The JSON import makes the table object again, so its Skeleton is empty after it. The Skeleton is set without notification
    # (see _mirror_table). Setting the mirror axis with notification then refills the table's mirror arrays for the MirrorModifier.
    table.set_editor_property('skeleton', unreal.load_asset(SKELETON), unreal.PropertyAccessChangeNotifyMode.NEVER)
    table.set_editor_property('mirror_axis', axis, unreal.PropertyAccessChangeNotifyMode.ALWAYS)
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
    fixed = {}
    for name in names:
        if name == GRIP_BONE:
            continue  # written back as the grip in _build_clip
        partner = _mirror_partner(name)
        if partner not in names:
            raise RuntimeError('%s changed in the skeleton swap but its mirror partner %s did not' % (name, partner))
        dst = [anim.get_bone_pose_for_frame(sequence, name, f, False) for f in range(keys)]
        src = [anim.get_bone_pose_for_frame(source, partner, f, False).translation * -1.0 for f in range(keys)]
        sequence.controller.set_bone_track_keys(name, src, [t.rotation for t in dst], [t.scale3d for t in dst], True)
        fixed[name] = (src, [t.rotation for t in dst])
    return fixed


def _ease(name, x, keys_file=None):
    if name == 'smooth':
        return x * x * (3.0 - 2.0 * x)
    if name == 'in':
        return x * x
    if name == 'out':
        return 1.0 - (1.0 - x) * (1.0 - x)
    if name == 'settle':
        # Rate 12 x (1 - x)^2: from rest, peak at a third of the way, then a long slowing tail into the end.
        return x * x * (6.0 - 8.0 * x + 3.0 * x * x)
    if name == 'lead':
        # Rate (1 + LEAD) at the start falling to (1 - LEAD) at the end: quick off the start, settling into the end.
        return x + keys_file['LEAD'] * x * (1.0 - x)
    return x


def _curve(keys, t, keys_file=None):
    if t <= keys[0][0]:
        return keys[0][1]
    for (t0, v0, _), (t1, v1, ease) in zip(keys, keys[1:]):
        if t <= t1:
            return v0 + (v1 - v0) * _ease(ease, (t - t0) / (t1 - t0), keys_file)
    return keys[-1][1]


# Plain tuples for the bake: quaternions (x, y, z, w) with the engine's order (a * b applies b first), vectors (x, y, z).
def _qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def _qinv(a):
    return (-a[0], -a[1], -a[2], a[3])


def _qrot(q, v):
    return _qmul(_qmul(q, (v[0], v[1], v[2], 0.0)), _qinv(q))[:3]


def _qnorm(q):
    n = math.sqrt(sum(x * x for x in q))
    return tuple(x / n for x in q)


def _qslerp(a, b, alpha):
    dot = sum(x * y for x, y in zip(a, b))
    if dot < 0.0:
        b, dot = tuple(-x for x in b), -dot
    if dot > 0.9995:
        return _qnorm(tuple(x + (y - x) * alpha for x, y in zip(a, b)))
    theta = math.acos(dot)
    sa, sb = math.sin((1.0 - alpha) * theta) / math.sin(theta), math.sin(alpha * theta) / math.sin(theta)
    return _qnorm(tuple(x * sa + y * sb for x, y in zip(a, b)))


def _vsub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _vadd(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def _vscale(a, k):
    return (a[0] * k, a[1] * k, a[2] * k)


def _vdot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _vcross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _vlen(a):
    return math.sqrt(_vdot(a, a))


def _vnorm(a):
    n = _vlen(a)
    return _vscale(a, 1.0 / n) if n > 1e-9 else (0.0, 0.0, 0.0)


def _vlerp(a, b, alpha):
    return _vadd(a, _vscale(_vsub(b, a), alpha))


def _qbetween(u, v):
    # Shortest arc turning direction u onto direction v.
    u, v = _vnorm(u), _vnorm(v)
    d = _vdot(u, v)
    if d > 0.999999:
        return (0.0, 0.0, 0.0, 1.0)
    c = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    return _qnorm((c[0], c[1], c[2], 1.0 + d))


def _periodic_spline(keys, period):
    keys = sorted(keys)
    n = len(keys)
    ts = [k[0] for k in keys]
    vs = [k[1] for k in keys]
    h = [(ts[(i + 1) % n] - ts[i]) % period for i in range(n)]
    slope = [(vs[(i + 1) % n] - vs[i]) / h[i] for i in range(n)]
    rows = []
    for i in range(n):
        row = [0.0] * (n + 1)
        row[(i - 1) % n] += h[i - 1]
        row[i] += 2.0 * (h[i - 1] + h[i])
        row[(i + 1) % n] += h[i]
        row[n] = 6.0 * (slope[i] - slope[i - 1])
        rows.append(row)
    for i in range(n):
        pivot = max(range(i, n), key=lambda r: abs(rows[r][i]))
        rows[i], rows[pivot] = rows[pivot], rows[i]
        for r in range(n):
            if r != i:
                f = rows[r][i] / rows[i][i]
                rows[r] = [x - f * y for x, y in zip(rows[r], rows[i])]
    m = [rows[i][n] / rows[i][i] for i in range(n)]

    def value(t):
        x = (t - ts[0]) % period
        i = max(k for k in range(n) if ts[k] - ts[0] <= x + 1e-9)
        a, b = x - (ts[i] - ts[0]), h[i] - (x - (ts[i] - ts[0]))
        j = (i + 1) % n
        return (m[i] * b ** 3 + m[j] * a ** 3) / (6.0 * h[i]) + (vs[i] / h[i] - m[i] * h[i] / 6.0) * b + (vs[j] / h[i] - m[j] * h[i] / 6.0) * a
    return value


def _axis_quat(axis, degrees):
    s = math.sin(math.radians(degrees) / 2.0)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(math.radians(degrees) / 2.0))


def _component(local, parents, name):
    t, q = local[name]
    parent = parents.get(name)
    if parent is None or parent not in local:
        return t, q
    pt, pq = _component(local, parents, parent)
    return _vadd(pt, _qrot(pq, t)), _qnorm(_qmul(pq, q))


def _turn_in_component(local, parents, name, turn):
    parent_rot = _component(local, parents, parents[name])[1]
    t, q = local[name]
    local[name] = (t, _qnorm(_qmul(_qinv(parent_rot), _qmul(turn, _qmul(parent_rot, q)))))


def _two_bone_ik(local, parents, upper, lower, hand, target, hand_rot, pole_degrees):
    # The elbow keeps the side it has in the pose, turned by pole_degrees about the line from the shoulder to the target.
    shoulder, upper_rot = _component(local, parents, upper)
    elbow_hint = _component(local, parents, lower)[0]
    l1, l2 = _vlen(local[lower][0]), _vlen(local[hand][0])
    to_target = _vsub(target, shoulder)
    d = min(_vlen(to_target), (l1 + l2) * 0.999)
    n = _vnorm(to_target)
    a = (l1 * l1 - l2 * l2 + d * d) / (2.0 * d)
    pole = _vsub(elbow_hint, shoulder)
    pole = _qrot(_axis_quat(n, pole_degrees), _vnorm(_vsub(pole, _vscale(n, _vdot(pole, n)))))
    elbow = _vadd(shoulder, _vadd(_vscale(n, a), _vscale(pole, math.sqrt(max(l1 * l1 - a * a, 0.0)))))
    upper_rot = _qmul(_qbetween(_vsub(elbow_hint, shoulder), _vsub(elbow, shoulder)), upper_rot)
    lower_rot = _qmul(upper_rot, local[lower][1])
    lower_rot = _qmul(_qbetween(_qrot(lower_rot, local[hand][0]), _vsub(_vadd(shoulder, _vscale(n, d)), elbow)), lower_rot)
    clavicle_rot = _component(local, parents, parents[upper])[1]
    local[upper] = (local[upper][0], _qnorm(_qmul(_qinv(clavicle_rot), upper_rot)))
    local[lower] = (local[lower][0], _qnorm(_qmul(_qinv(upper_rot), lower_rot)))
    local[hand] = (local[hand][0], _qnorm(_qmul(_qinv(lower_rot), hand_rot)))


def _lowering_path(keys_file, frames, fps, parents):
    # The clip's own way down from the mouth (the first part of the stow), read by the distance the hand has gone instead of by time, so
    # the chain can go down and up it at its own speed. frames are the local poses of AS_Player_Potion_01.
    first, last = (int(round(keys_file[name] * fps)) for name in ('PATH_START', 'PATH_END'))
    hands = [_component(frames[f], parents, 'hand_r')[0] for f in range(first, last + 1)]
    gone = [0.0]
    for a, b in zip(hands, hands[1:]):
        gone.append(gone[-1] + _vlen(_vsub(b, a)))

    def pose_at(distance):
        x = min(max(distance, 0.0), gone[-1])
        i = max(k for k in range(len(gone) - 1) if gone[k] <= x)
        alpha = (x - gone[i]) / (gone[i + 1] - gone[i])
        a, b = frames[first + i], frames[first + i + 1]
        # The translations stay the ones of the first frame (bone lengths): the keys written back hold them too.
        return {name: (frames[first][name][0], _qslerp(a[name][1], b[name][1], alpha)) for name in a}
    return pose_at


def _grip_pose(keys_file, local, parents, bottle, t):
    """Local pose of the drink clip at clip time t with the hand fitted to the bottle. local is changed in place.

    bottle is the socket's (translation, rotation) in GRIP_BONE. A pose is the same as in _chain_pose.
    """
    reach = _curve(keys_file['REACH_WEIGHT'], t)
    if reach > 0.0:
        head, head_rot = _component(local, parents, 'head')
        hand, hand_rot = _component(local, parents, 'hand_r')
        grip = _vadd(local[GRIP_BONE][0], _qrot(local[GRIP_BONE][1], bottle[0]))
        bottle_in_hand = _qmul(local[GRIP_BONE][1], bottle[1])
        rim_in_hand = _vadd(grip, _qrot(bottle_in_hand, (0.0, 0.0, keys_file['RIM_Z'])))
        # The bottle turns with the clip, by a constant turn against the head. All of this is in the head bone: x is up, y is forward.
        turned = _qmul(keys_file['BOTTLE_TURN'], _qmul(_qinv(head_rot), hand_rot))
        up = (1.0, 0.0, 0.0)
        level = _vnorm(_vcross(_qrot(_qmul(turned, bottle_in_hand), (0.0, 0.0, 1.0)), up))
        turned = _qmul(_axis_quat(level, keys_file['MOUTH_UP']), turned)
        across = _vcross(level, _qrot(_qmul(turned, bottle_in_hand), (0.0, 0.0, 1.0)))  # from the middle of the rim to its upper edge
        lower_edge = (keys_file['LOWER_EDGE'], keys_file['HELMET_FRONT'] + keys_file['RIM_GAP'], keys_file['RIM_SIDE'])
        rim = _vadd(head, _qrot(head_rot, _vadd(lower_edge, _vscale(across, keys_file['RIM_RADIUS']))))
        turned = _qmul(head_rot, turned)
        target = _vsub(rim, _qrot(turned, rim_in_hand))
        _two_bone_ik(local, parents, 'upperarm_r', 'lowerarm_r', 'hand_r', _vlerp(hand, target, reach), _qslerp(hand_rot, turned, reach), 0.0)
    fingers = _curve(keys_file['FINGER_WEIGHT'], t)
    for name, open_rot in keys_file['FINGERS'].items():
        local[name] = (local[name][0], _qslerp(local[name][1], open_rot, fingers))
    return local


def _chain_pose(keys_file, path, neutral, parents, mouth_in_grip, t):
    """Local pose of the chain clip at clip time t.

    path is _lowering_path of the drink clip. A pose is the local (translation, rotation) by lower case bone name, with the lengths of the
    played mesh. neutral is the locomotion Idle pose in the same form, mouth_in_grip the bottle mouth in GRIP_BONE space.
    """
    start, end = keys_file['CYCLE_START'], keys_file['CYCLE_END']
    channels = keys_file['CURVES']
    read = {name: _periodic_spline(channels[name], end - start)(t) for name in CHAIN_CHANNELS}
    side, forward = (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)

    # Where the drink clip holds the mouth of the bottle, in the head.
    drinking = path(0.0)
    drinking_head = _component(drinking, parents, 'head')
    grip = _component(drinking, parents, GRIP_BONE)
    contact = _qrot(_qinv(drinking_head[1]), _vsub(_vadd(grip[0], _qrot(grip[1], mouth_in_grip)), drinking_head[0]))
    local = path(read['lower'])
    mouth_in_hand = _vadd(local[GRIP_BONE][0], _qrot(local[GRIP_BONE][1], mouth_in_grip))
    for bones, degrees in ((keys_file['CHEST_BONES'], read['chest']), (keys_file['HEAD_BONES'], read['head'])):
        for name, share in bones:
            _turn_in_component(local, parents, name, _axis_quat(side, degrees * share))
    _turn_in_component(local, parents, 'clavicle_r', _axis_quat(forward, read['shoulder']))
    _turn_in_component(local, parents, 'clavicle_l', _axis_quat(forward, -read['shoulder']))

    # At the mouth the bottle mouth stays on the contact point of the helmet; on the way down the hand joins the clip's path.
    at_mouth = 1.0 - _ease('smooth', min(max(read['lower'], 0.0) / keys_file['CONTACT_FADE_CM'], 1.0))
    head = _component(local, parents, 'head')
    hand, hand_rot = _component(local, parents, 'hand_r')
    hand_rot = _qmul(_axis_quat(side, read['tilt']), hand_rot)
    mouth = _vadd(head[0], _qrot(head[1], _vadd(contact, (0.0, read['away'], 0.0))))
    target = _vlerp(hand, _vsub(mouth, _qrot(hand_rot, mouth_in_hand)), at_mouth)
    _two_bone_ik(local, parents, 'upperarm_r', 'lowerarm_r', 'hand_r', target, hand_rot, read['elbow'])

    if t > end:
        weight = _ease('smooth', min((t - end) / keys_file['RELAX_SECONDS'], 1.0))
        local = {name: (v[0], _qslerp(v[1], neutral[name][1], weight) if name in neutral else v[1]) for name, v in local.items()}
    return local


def _parents(sequence):
    # Parent of each bone, read from the clip's pose: the parent is the bone whose component transform composed with the
    # bone's local transform gives the bone's component transform. SK_DarkKnight lacks the 71 corrective bones of the
    # skeleton (wrist_outer_r, upperarm_bicep_r), so the mesh hierarchy cannot be used; Python has no skeleton hierarchy call.
    ape, opt = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions()
    pose = ape.get_anim_pose_at_time(sequence, sequence.get_play_length() * 0.5, opt)
    names = [str(n) for n in ape.get_bone_names(pose)]
    world = {n: ape.get_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD) for n in names}
    local = {n: ape.get_bone_pose(pose, n, unreal.AnimPoseSpaces.LOCAL) for n in names}
    parents = {}
    for name in names:
        best, best_error = None, 0.01
        for candidate in names:
            if candidate == name:
                continue
            composed = local[name] * world[candidate]
            error = (composed.translation - world[name].translation).length() + (1.0 - abs(sum(
                a * b for a, b in zip((composed.rotation.x, composed.rotation.y, composed.rotation.z, composed.rotation.w),
                                      (world[name].rotation.x, world[name].rotation.y, world[name].rotation.z, world[name].rotation.w))))) * 100.0
            if error < best_error:
                best, best_error = candidate, error
        parents[name] = best
    parents[names[0]] = None  # bone index 0 is the root; at the origin it also matches bones that sit there (ik_hand_root)
    return parents


def _is_under(parents, name, root):
    while name and name != root:
        name = parents.get(name)
    return name == root


def _chain_bones(sequence, root):
    # Tracks at or under root in the skeleton hierarchy (not a name filter: spine_04_latissimus_r is not in the arm).
    parents = _parents(sequence)
    chain = []
    for name in [str(n) for n in unreal.AnimationLibrary.get_animation_track_names(sequence)]:
        bone, seen = name, set()
        while bone and bone not in seen:
            if bone == root:
                chain.append(name)
                break
            seen.add(bone)
            bone = parents.get(bone)
    return chain


def _bake_stow(sequence, report, baseline, raw_translations):
    # AC3: the stow path from the ADR 0014 key file, baked after the mirror step so a rebuild gives the same keys.
    # The hand follows the draw's path relative to the right hip backwards (TIME_REMAP), starting from where the drink leaves
    # it and landing on the draw's spot (plus LANDING_OFFSET) at the sword reveal. Two-bone IK on upperarm_r and lowerarm_r puts
    # it there; the elbow keeps the side of a reversed-draw pose. The hand turns in component space from the drink's
    # orientation to the draw's, so the bottle does not tip through an in-between angle. The other bones under CHAIN_ROOT
    # (pass 3: spine_01, so the spine, neck, clavicles, both arms, fingers and weapon_r) blend their local rotations from the clip
    # to the reversed draw, so the chest turns with the arm as it does in the draw.
    # Translations stay the clip's (the arm bone lengths), so the fingers keep their length.
    keys_file = {}
    exec(open(unreal.Paths.project_dir() + STOW_KEYS, encoding='utf-8').read(), keys_file)
    anim = unreal.AnimationLibrary
    count = anim.get_num_keys(sequence)
    fps = (count - 1) / sequence.get_play_length()
    parents = _parents(sequence)
    names = [str(n) for n in anim.get_animation_track_names(sequence)]
    upper, lower, hand, hip = keys_file['IK_UPPER'], keys_file['IK_LOWER'], keys_file['IK_HAND'], keys_file['HIP_BONE']
    chain = _chain_bones(sequence, keys_file['CHAIN_ROOT'])
    for need in (upper, lower, hand):
        if need not in chain:
            raise RuntimeError('stow chain under %s lacks %s: %s' % (keys_file['CHAIN_ROOT'], need, chain))

    # Local poses of the saved, unbaked clip as the engine plays them (tuples). get_bone_pose_for_frame applies the skeleton's
    # translation retargeting (weapon_r plays at 1/6 of its key), so a read translation is not a key: the keys written back are
    # raw_translations where this build knows them, and the guard after the save checks that the played poses did not move.
    local = {name: (baseline[name][0], [_qnorm(q) for q in baseline[name][1]], baseline[name][2]) for name in names}

    def world(frame_local, name, cache):
        if name in cache:
            return cache[name]
        parent = parents.get(name)
        t, q = frame_local(name)
        if parent is None or parent not in local:
            result = (t, q)
        else:
            pt, pq = world(frame_local, parent, cache)
            result = (_vadd(pt, _qrot(pq, t)), _qmul(pq, q))
        cache[name] = result
        return result

    def at_frame(f):
        return lambda name: (local[name][0][f], local[name][1][f])

    def at_time(seconds):
        # Interpolated clip keys at a clip time (the draw).
        x = min(max(seconds * fps, 0.0), count - 1.0)
        lo = int(math.floor(x))
        hi = min(lo + 1, count - 1)
        a = x - lo
        return lambda name: (_vlerp(local[name][0][lo], local[name][0][hi], a), _qslerp(local[name][1][lo], local[name][1][hi], a))

    def rel_hand(frame_local):
        cache = {}
        return _vsub(world(frame_local, hand, cache)[0], world(frame_local, hip, cache)[0])

    # Pass 4: after SETTLE_SECONDS the upper body eases from its pose there into the neutral pose (NEUTRAL_CLIP at NEUTRAL_FRAME)
    # on SETTLE_WEIGHT. The neutral locals are the neutral clip's; CHAIN_ROOT's is set so its component rotation is the neutral
    # clip's on this clip's hips, so every chain bone reaches the neutral clip's component (mesh space) rotation, which is what
    # the upper body layer blends.
    neutral = None
    if keys_file.get('NEUTRAL_CLIP'):
        neutral_clip = unreal.load_asset(keys_file['NEUTRAL_CLIP'])
        nf = keys_file.get('NEUTRAL_FRAME', 0)
        neutral_names = set(str(n) for n in anim.get_animation_track_names(neutral_clip))
        n_local = {}
        for name in names:
            if name in neutral_names:
                r = anim.get_bone_pose_for_frame(neutral_clip, name, nf, False).rotation
                n_local[name] = _qnorm((r.x, r.y, r.z, r.w))
            else:
                n_local[name] = local[name][1][0]

        def n_comp(name):
            parent = parents.get(name)
            q = n_local[name]
            return q if parent is None or parent not in n_local else _qmul(n_comp(parent), q)
        root_name = keys_file['CHAIN_ROOT']
        neutral = {'local': n_local, 'root_comp': n_comp(root_name), 'root': root_name}
    settle_start = keys_file.get('SETTLE_SECONDS')

    start = keys_file['START_SECONDS']
    f0 = int(round(start * fps))
    start_offset = _vsub(rel_hand(at_frame(f0)), rel_hand(at_time(_curve(keys_file['TIME_REMAP'], start))))
    out = {name: ([], []) for name in chain}
    hand_path = []
    for f in range(count):
        t = f / fps
        clip_frame = at_frame(f)
        if t <= start + 1e-6:
            for name in chain:
                out[name][0].append(local[name][0][f])
                out[name][1].append(local[name][1][f])
            continue
        draw_time = _curve(keys_file['TIME_REMAP'], t, keys_file)
        drawn = at_time(draw_time)
        limb = _curve(keys_file['LIMB_WEIGHT'], t, keys_file)
        # Blended locals: clip rotation -> reversed-draw rotation; the clip's translation.
        blend = {}
        for name in chain:
            blend[name] = (local[name][0][f], _qslerp(local[name][1][f], drawn(name)[1], limb))

        def mixed(name):
            return blend[name] if name in blend else clip_frame(name)

        cache = {}
        hip_pos = world(clip_frame, hip, {})[0]
        target = _vadd(hip_pos, _vadd(rel_hand(drawn), _vadd(
            _vscale(start_offset, _curve(keys_file['START_OFFSET_WEIGHT'], t, keys_file)),
            _vscale(tuple(keys_file['LANDING_OFFSET']), _curve(keys_file['LANDING_WEIGHT'], t, keys_file)))))
        draw_cache = {}
        hand_rot = _qslerp(world(clip_frame, hand, {})[1], world(drawn, hand, draw_cache)[1],
                           _curve(keys_file['HAND_ROTATION_WEIGHT'], t, keys_file))
        # Two-bone IK. Shoulder from the blended clavicle; the pole is the blended elbow.
        upper_world = world(mixed, upper, cache)
        lower_world = world(mixed, lower, cache)
        shoulder, elbow_hint = upper_world[0], lower_world[0]
        l1 = _vlen(blend[lower][0])
        l2 = _vlen(blend[hand][0])
        to_target = _vsub(target, shoulder)
        d = min(_vlen(to_target), (l1 + l2) * 0.999)
        n = _vnorm(to_target)
        target = _vadd(shoulder, _vscale(n, d))
        a = (l1 * l1 - l2 * l2 + d * d) / (2.0 * d)
        h = math.sqrt(max(l1 * l1 - a * a, 0.0))
        pole = _vsub(elbow_hint, shoulder)
        pole = _vnorm(_vsub(pole, _vscale(n, _vdot(pole, n))))
        elbow = _vadd(shoulder, _vadd(_vscale(n, a), _vscale(pole, h)))
        upper_rot = _qmul(_qbetween(_vsub(elbow_hint, shoulder), _vsub(elbow, shoulder)), upper_world[1])
        lower_dir_now = _qrot(_qmul(upper_rot, blend[lower][1]), blend[hand][0])
        lower_rot = _qmul(_qbetween(lower_dir_now, _vsub(target, elbow)), _qmul(upper_rot, blend[lower][1]))
        clavicle_rot = world(mixed, parents[upper], cache)[1]
        blend[upper] = (blend[upper][0], _qnorm(_qmul(_qinv(clavicle_rot), upper_rot)))
        blend[lower] = (blend[lower][0], _qnorm(_qmul(_qinv(upper_rot), lower_rot)))
        blend[hand] = (blend[hand][0], _qnorm(_qmul(_qinv(lower_rot), hand_rot)))
        hand_path.append((round(t, 4), [round(x, 2) for x in _vsub(target, hip_pos)]))
        if neutral and settle_start is not None and t > settle_start + 1e-6:
            w = _curve(keys_file['SETTLE_WEIGHT'], t, keys_file)
            root_parent_rot = world(clip_frame, parents[neutral['root']], {})[1]
            for name in chain:
                goal = neutral['local'][name]
                if name == neutral['root']:
                    goal = _qnorm(_qmul(_qinv(root_parent_rot), neutral['root_comp']))
                blend[name] = (blend[name][0], _qnorm(_qslerp(blend[name][1], goal, w)))
        for name in chain:
            out[name][0].append(blend[name][0])
            out[name][1].append(blend[name][1])
    for name in chain:
        keys = raw_translations[name] if name in raw_translations else out[name][0]
        sequence.controller.set_bone_track_keys(name, [unreal.Vector(*v) for v in keys],
                                                [unreal.Quat(*q) for q in out[name][1]], [unreal.Vector(*v) for v in local[name][2]], True)
    report['stow_chain'] = len(chain)
    report['stow_hand_target_at_reveal'] = [p for p in hand_path if abs(p[0] - WEAPON_REVEAL_SECONDS) < 0.5 / fps]


def _snapshot(sequence):
    # Every track's local keys as tuples. Read only after a save: before it the reads return stale keys.
    anim = unreal.AnimationLibrary
    count = anim.get_num_keys(sequence)
    result = {}
    for name in [str(n) for n in anim.get_animation_track_names(sequence)]:
        poses = [anim.get_bone_pose_for_frame(sequence, name, f, False) for f in range(count)]
        result[name] = ([(p.translation.x, p.translation.y, p.translation.z) for p in poses],
                        [(p.rotation.x, p.rotation.y, p.rotation.z, p.rotation.w) for p in poses],
                        [(p.scale3d.x, p.scale3d.y, p.scale3d.z) for p in poses])
    return result


def _stow_guard(sequence, baseline, final, source_bones):
    # AC3: the stow changes only the arm's rotations after START_SECONDS. Played poses compared with the saved unbaked clip: every
    # track's translation, rotation and scale up to START_SECONDS, every track's translation (bone length) and scale at all times,
    # and tracks outside the arm after it. The bones whose translations the mirror fix takes from the Fab source clip (the hand
    # and fingers) are also compared with that clip, which this build never writes, so a stretched baseline is caught too.
    keys_file = {}
    exec(open(unreal.Paths.project_dir() + STOW_KEYS, encoding='utf-8').read(), keys_file)
    anim = unreal.AnimationLibrary
    count = anim.get_num_keys(sequence)
    fps = (count - 1) / sequence.get_play_length()
    last_drink = int(math.floor(keys_file['START_SECONDS'] * fps + 1e-6))
    chain = set(_chain_bones(sequence, keys_file['CHAIN_ROOT']))

    def degrees(a, b):
        dot = min(1.0, abs(sum(x * y for x, y in zip(_qnorm(a), _qnorm(b)))))
        return math.degrees(2.0 * math.acos(dot))

    worst = {'drink_translation_cm': (0.0, ''), 'drink_rotation_degrees': (0.0, ''), 'translation_cm': (0.0, ''),
             'scale': (0.0, ''), 'outside_arm_rotation_degrees': (0.0, ''), 'arm_length_vs_source_cm': (0.0, '')}

    def note(key, value, where):
        if value > worst[key][0]:
            worst[key] = (value, where)

    for name, (tr, rot, scale) in final.items():
        b_tr, b_rot, b_scale = baseline[name]
        for f in range(count):
            dt = _vlen(_vsub(tr[f], b_tr[f]))
            dr = degrees(rot[f], b_rot[f])
            note('translation_cm', dt, '%s@%d' % (name, f))
            note('scale', _vlen(_vsub(scale[f], b_scale[f])), '%s@%d' % (name, f))
            if f <= last_drink:
                note('drink_translation_cm', dt, '%s@%d' % (name, f))
                note('drink_rotation_degrees', dr, '%s@%d' % (name, f))
            elif name not in chain:
                note('outside_arm_rotation_degrees', dr, '%s@%d' % (name, f))
    source = unreal.load_asset(SOURCE_CLIP)
    source_names = set(str(n) for n in anim.get_animation_track_names(source))
    for name in sorted(source_bones):
        partner = _mirror_partner(name)
        if partner not in source_names:
            continue
        for f in range(count):
            length = anim.get_bone_pose_for_frame(source, partner, f, False).translation.length()
            note('arm_length_vs_source_cm', abs(_vlen(final[name][0][f]) - length), '%s@%d' % (name, f))
    limits = {'drink_translation_cm': STOW_GUARD_CM, 'drink_rotation_degrees': STOW_GUARD_DEGREES, 'translation_cm': STOW_GUARD_CM,
              'scale': 1e-4, 'outside_arm_rotation_degrees': STOW_GUARD_DEGREES, 'arm_length_vs_source_cm': STOW_GUARD_CM}
    result = {key: [round(value, 6), where] for key, (value, where) in worst.items()}
    failed = [key for key in limits if worst[key][0] > limits[key]]
    if failed:
        raise RuntimeError('stow guard failed %s: %s' % (failed, result))
    return result


def _played_poses(sequence, frames, fps):
    # Local poses as the player's mesh plays them (its bone lengths, not the skeleton's), by lower case bone name: the pose calls spell the
    # head bone 'Head' and its track 'head'.
    ape, opt = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions()
    opt.set_editor_property('optional_skeletal_mesh', unreal.load_asset(PLAYER_MESH))
    result = []
    for frame in frames:
        pose = ape.get_anim_pose_at_time(sequence, frame / fps, opt)
        local = {}
        for name in ape.get_bone_names(pose):
            bone = ape.get_bone_pose(pose, name, unreal.AnimPoseSpaces.LOCAL)
            t, q = bone.translation, bone.rotation
            local[str(name).lower()] = ((t.x, t.y, t.z), _qnorm((q.x, q.y, q.z, q.w)))
        result.append(local)
    return result


def _bottle_in_grip():
    """The bottle socket in GRIP_BONE, and the height of the mouth above it."""
    flask = unreal.load_asset(FLASK_DEFINITION)
    mesh = flask.get_editor_property('mesh')
    socket = unreal.load_asset(PLAYER_MESH).find_socket(flask.get_editor_property('socket_name'))
    if str(socket.get_editor_property('bone_name')) != GRIP_BONE:
        raise RuntimeError('the bottle socket is not on %s' % GRIP_BONE)
    t = socket.get_editor_property('relative_location')
    q = socket.get_editor_property('relative_rotation').quaternion()
    return ((t.x, t.y, t.z), _qnorm((q.x, q.y, q.z, q.w))), mesh.get_bounding_box().max.z


def _fit_bottle(sequence, report, raw_translations):
    # Writes only rotations, of the right arm, hand and fingers. Read and written after a save, as the stow is.
    keys_file = {}
    exec(open(unreal.Paths.project_dir() + GRIP_KEYS, encoding='utf-8').read(), keys_file)
    anim = unreal.AnimationLibrary
    count = anim.get_num_keys(sequence)
    fps = (count - 1) / sequence.get_play_length()
    parents = {child.lower(): parent.lower() if parent else None for child, parent in _parents(sequence).items()}
    bottle, _ = _bottle_in_grip()
    before = _snapshot(sequence)
    changed = ['upperarm_r', 'lowerarm_r', 'hand_r'] + list(keys_file['FINGERS'])
    poses = [_grip_pose(keys_file, pose, parents, bottle, f / fps) for f, pose in enumerate(_played_poses(sequence, range(count), fps))]
    for name in before:
        if name.lower() in changed:
            sequence.controller.set_bone_track_keys(name, [unreal.Vector(*v) for v in raw_translations.get(name, before[name][0])],
                                                    [unreal.Quat(*pose[name.lower()][1]) for pose in poses], [unreal.Vector(*v) for v in before[name][2]], True)
            changed.remove(name.lower())
    if changed:
        raise RuntimeError('%s has no tracks for %s' % (CLIP, changed))
    EAL.save_loaded_asset(sequence, False)
    sequence = unreal.load_asset(sequence.get_path_name())
    after = _snapshot(sequence)
    # The bones keep their lengths, and the pose outside the times of the fit stays the clip's.
    start = min(keys_file['REACH_WEIGHT'][0][0], keys_file['FINGER_WEIGHT'][0][0])
    end = max(keys_file['REACH_WEIGHT'][-1][0], keys_file['FINGER_WEIGHT'][-1][0])
    moved = max(_vlen(_vsub(a, b)) for name in before for a, b in zip(after[name][0], before[name][0]))
    outside = max(1.0 - abs(sum(x * y for x, y in zip(_qnorm(after[name][1][f]), _qnorm(before[name][1][f]))))
                  for name in before for f in range(count) if not start < f / fps < end)
    report['bottle_fit'] = {'translation_cm': moved, 'outside_degrees': math.degrees(2.0 * math.acos(max(-1.0, 1.0 - outside)))}
    if moved > STOW_GUARD_CM or report['bottle_fit']['outside_degrees'] > 0.05:
        raise RuntimeError('bottle fit guard failed: %s' % report['bottle_fit'])
    return sequence


def _read_chain_keys():
    keys_file = {}
    exec(open(unreal.Paths.project_dir() + CHAIN_KEYS, encoding='utf-8').read(), keys_file)
    return keys_file


def _build_chain_clip(report):
    # Every track holds the drinking pose except the bones the key file moves. The clip has the drink clip's length and rate, so the
    # montage plays both at the same times.
    keys_file = _read_chain_keys()
    if (keys_file['CYCLE_START'], keys_file['CYCLE_END']) != (CHAIN_REWIND_SECONDS, CHAIN_OPEN_SECONDS):
        raise RuntimeError('the loop of %s is not the chain loop of %s' % (CHAIN_KEYS, MONTAGE))
    source = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, CLIP))
    path = '%s/%s' % (ANIMATION_FOLDER, CHAIN_CLIP)
    if not EAL.does_asset_exist(path) and not EAL.duplicate_asset(source.get_path_name(), path):
        raise RuntimeError('could not copy ' + CLIP)
    sequence = unreal.load_asset(path)
    anim = unreal.AnimationLibrary
    count = anim.get_num_keys(source)
    fps = (count - 1) / source.get_play_length()
    tracks = [str(n) for n in anim.get_animation_track_names(source)]
    if anim.get_num_keys(sequence) != count or [str(n) for n in anim.get_animation_track_names(sequence)] != tracks:
        raise RuntimeError('%s does not have the keys of %s; delete it and build again' % (CHAIN_CLIP, CLIP))

    hold = int(round(keys_file['PATH_START'] * fps))
    parents = {child.lower(): parent.lower() if parent else None for child, parent in _parents(source).items()}
    frames = _played_poses(source, range(count), fps)
    drink_path = _lowering_path(keys_file, frames, fps, parents)
    neutral = _played_poses(unreal.load_asset(NEUTRAL_CLIP), [0], fps)[0]
    # The upper body layer blends mesh space rotations, so the spine's root takes the Idle clip's direction on this clip's hips.
    hips = _component(frames[hold], parents, parents[UPPER_BODY_ROOT])[1]
    neutral[UPPER_BODY_ROOT] = (neutral[UPPER_BODY_ROOT][0], _qnorm(_qmul(_qinv(hips), _component(neutral, parents, UPPER_BODY_ROOT)[1])))
    neutral = {name: value for name, value in neutral.items() if _is_under(parents, name, UPPER_BODY_ROOT)}
    (grip_t, grip_q), mouth_z = _bottle_in_grip()
    mouth = _vadd(grip_t, _qrot(grip_q, (0.0, 0.0, mouth_z)))
    poses = [_chain_pose(keys_file, drink_path, neutral, parents, mouth, f / fps) for f in range(count)]

    held = {name: anim.get_bone_pose_for_frame(source, name, hold, False) for name in tracks}

    def write(name, translation):
        bone = held[name]
        own = (bone.rotation.x, bone.rotation.y, bone.rotation.z, bone.rotation.w)
        rotations = [pose[name.lower()][1] if name.lower() in pose else own for pose in poses]
        sequence.controller.set_bone_track_keys(name, [translation] * count, [unreal.Quat(*q) for q in rotations], [bone.scale3d] * count, True)

    for name in tracks:
        write(name, held[name].translation)
    EAL.save_loaded_asset(sequence, False)
    sequence = unreal.load_asset(path)
    # A read translation is not a key where the skeleton scales the translation (weapon_r plays at 1/6 of its key): those are written
    # again so that they play as the drink clip does.
    scaled = {}
    for name in tracks:
        want = held[name].translation
        got = anim.get_bone_pose_for_frame(sequence, name, 0, False).translation
        if (got - want).length() > STOW_GUARD_CM:
            scaled[name] = want.length() / got.length()
            write(name, want * scaled[name])
    if scaled:
        EAL.save_loaded_asset(sequence, False)
        sequence = unreal.load_asset(path)

    first, last = int(round(CHAIN_REWIND_SECONDS * fps)), int(round(CHAIN_OPEN_SECONDS * fps))
    seam, length = (0.0, ''), (0.0, '')
    for name in tracks:
        a, b = (anim.get_bone_pose_for_frame(sequence, name, f, False) for f in (first, last))
        dot = min(1.0, abs(a.rotation.x * b.rotation.x + a.rotation.y * b.rotation.y + a.rotation.z * b.rotation.z + a.rotation.w * b.rotation.w))
        seam = max(seam, (math.degrees(2.0 * math.acos(dot)), name))
        length = max(length, ((a.translation - held[name].translation).length(), name))
    report[CHAIN_CLIP] = {'keys': count, 'scaled_translations': scaled, 'seam_degrees': seam, 'translation_cm': length,
                          'mouth_in_grip': [round(x, 3) for x in mouth]}
    if seam[0] > 0.1 or length[0] > STOW_GUARD_CM:
        raise RuntimeError('chain clip guard failed: %s' % report[CHAIN_CLIP])
    return sequence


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
    written = _fix_mirrored_translations(sequence, swap_changed)
    report['translations_fixed'] = list(written)
    # A read pose is not a key (impl-1: the stow bake wrote read translations back as keys, so weapon_r was scaled again by the
    # skeleton's 1/6 retargeting and the bottle left the mouth, and the right fingers were written stretched). The bake writes
    # the translation keys this build set (the mirror fix and weapon_r) and the guard checks the played poses after the save.
    raw_translations = {name: [(v.x, v.y, v.z) for v in tr] for name, (tr, _) in written.items()}
    raw_translations[GRIP_BONE] = [(t.translation.x, t.translation.y, t.translation.z) for t in grip]
    EAL.save_loaded_asset(sequence, False)
    sequence = unreal.load_asset(path)
    baseline = _snapshot(sequence)
    _bake_stow(sequence, report, baseline, raw_translations)
    EAL.save_loaded_asset(sequence, False)
    sequence = unreal.load_asset(path)
    report['stow_guard'] = _stow_guard(sequence, baseline, _snapshot(sequence), list(written))
    sequence = _fit_bottle(sequence, report, raw_translations)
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
        'slots': [(str(track.get_editor_property('slot_name')), track.get_editor_property('anim_track').get_editor_property('anim_segments')[0].get_editor_property('anim_reference').get_name())
                  for track in montage.get_editor_property('slot_anim_tracks')],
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


def _montage_clip(montage):
    tracks = montage.get_editor_property('slot_anim_tracks')
    segments = tracks[0].get_editor_property('anim_track').get_editor_property('anim_segments') if tracks else []
    return segments[0].get_editor_property('anim_reference') if segments else None


async def _build_montage(call_tool, clip, chain_clip, report):
    path = '%s/%s' % (MONTAGE_FOLDER, MONTAGE)
    # Like build_player_attacks.py, a montage that already plays the clip is edited in place: in a freshly started editor
    # delete_asset can leave the file on disk, and create_asset then finds the old montage and fails (Q-076).
    montage = unreal.load_asset(path) if EAL.does_asset_exist(path) else None
    if montage and _montage_clip(montage) == clip:
        unreal.AnimationLibrary.remove_all_animation_notify_tracks(montage)
    else:
        montage = None
        _delete(path)
        unreal.SystemLibrary.collect_garbage()
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', clip)
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(MONTAGE, MONTAGE_FOLDER, unreal.AnimMontage, factory)
    if not montage:
        raise RuntimeError('could not create ' + path)
    tracks = list(montage.get_editor_property('slot_anim_tracks'))
    track = tracks[0]
    track.set_editor_property('slot_name', UPPER_BODY_SLOT)
    chain_track = track.copy()
    chain_track.set_editor_property('slot_name', UPPER_BODY_CHAIN_SLOT)
    chain_anim_track = chain_track.get_editor_property('anim_track')
    segments = list(chain_anim_track.get_editor_property('anim_segments'))
    segments[0].set_editor_property('anim_reference', chain_clip)
    chain_anim_track.set_editor_property('anim_segments', segments)
    chain_track.set_editor_property('anim_track', chain_anim_track)
    tracks = [track, chain_track]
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
    keys_file = _read_chain_keys()
    for name, seconds in NOTIFIES + [(CHAIN_MOTION_JOIN_NOTIFY, keys_file['JOIN']), (CHAIN_MOTION_LEAVE_NOTIFY, keys_file['LEAVE'])]:
        anim.add_animation_notify_track(montage, name)
        notify = anim.add_animation_notify_event(montage, name, seconds, unreal.AnimNotify_PlayMontageNotify)
        if not notify:
            raise RuntimeError('could not add %s to %s' % (name, MONTAGE))
        notify.set_editor_property('notify_name', name)
    states = []
    for track, tag, start, end in WINDOWS:
        anim.add_animation_notify_track(montage, track)
        state = anim.add_animation_notify_state_event(montage, track, start, (length if end is None else end) - start, unreal.BFAnimNotifyState_GrantTag)
        if not state:
            raise RuntimeError('could not add %s to %s' % (track, MONTAGE))
        states.append((state, tag))
    for state, tag in states:
        await _set(call_tool, state.get_path_name(), {'GrantedTag': {'tagName': tag}})
    _cues()['place_drink_cue'](montage)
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
        'ChainRewindNotifyName': CHAIN_REWIND_NOTIFY,
        'ChainOpenNotifyName': CHAIN_OPEN_NOTIFY,
        'ChainMotionJoinNotifyName': CHAIN_MOTION_JOIN_NOTIFY,
        'ChainMotionLeaveNotifyName': CHAIN_MOTION_LEAVE_NOTIFY,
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
        'chain_rewind_notify': str(cdo.get_editor_property('chain_rewind_notify_name')),
        'chain_open_notify': str(cdo.get_editor_property('chain_open_notify_name')),
        'chain_motion_notifies': [str(cdo.get_editor_property(n)) for n in ('chain_motion_join_notify_name', 'chain_motion_leave_notify_name')],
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


def rebuild_mirror_table():
    # Rebuilds only MIRROR_TABLE, without baking the clip again. The rows come from the skeleton's bone names and reference pose,
    # so the saved clip gives the same rows as the copy the full build mirrors.
    table = _mirror_table()
    return _fill_mirror_rows(table, unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, CLIP)))


async def rebuild_flask_montage(call_tool):
    saved = []
    report = {}
    clip, chain_clip = (unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, name)) for name in (CLIP, CHAIN_CLIP))
    montage = await _build_montage(call_tool, clip, chain_clip, report)
    await _build_ability(call_tool, montage, saved, report)
    report['saved'] = saved
    return report


def rebuild_flask_chain_clip():
    # Run rebuild_flask_montage after it when JOIN or LEAVE changes.
    report = {}
    _build_chain_clip(report)
    return report


async def build_player_flask(call_tool):
    saved = []
    report = {}
    clip = _build_clip(report)
    chain_clip = _build_chain_clip(report)
    montage = await _build_montage(call_tool, clip, chain_clip, report)
    await _build_effects(call_tool, saved, report)
    report['input'] = await _build_input(call_tool, saved)
    await _build_ability(call_tool, montage, saved, report)
    await _grant(call_tool, saved, report)
    report['upper_body_slot_group'] = str(unreal.BFAnimationAuthoringLibrary.get_slot_group_name(unreal.load_asset(SKELETON), UPPER_BODY_SLOT))
    report['saved'] = saved
    return report

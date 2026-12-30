# Builds the dragon combat data for the overnight attack/AI stages.
# After this script has built a montage again, run check() of build_dragon_sounds.py: the sounds of the swings may be at their old times.
# A montage made from nothing blends in over the default 0.25 s: run build() of build_dragon_attack_start.py as well.
# It has no windows for the parts that do not push either: run build() of build_dragon_no_push.py after it.
import functools, importlib, json, os, sys, unreal
HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import turn_curve
importlib.reload(turn_curve)
AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
D = '/Game/_BossFight/Dragon'
# Outputs go to this worktree's context/out/build_dragon_combat/ (gitignored). The project folder is the worktree root.
OUT_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'context', 'out', 'build_dragon_combat')
OUT = os.path.join(OUT_DIR, 'attack_assets.json')
# The reference mult() counts with: a damage fraction is a share of this HP. It is not read from the assets, because then raising the
# player's HP would raise the boss damage with it. Changing one of these changes the damage of every boss attack.
PLAYER_MAX_HP = 671.3333740234375
DRAGON_ATTACK_POWER = 150.0
PLAYER_NEGATION = 0.1
PLAYER_FIRE_NEGATION = 0.05  # What a hit attack with the damage type Fire meets instead of PLAYER_NEGATION.

# What the effects held when the reference was last checked against them: (effect, attribute, value). check_reference() reads them.
PLAYER_INIT, DRAGON_INIT = '/Game/_BossFight/Player/Data/GE_Player_InitAttributes', D + '/Data/GE_Dragon_InitAttributes'
CHECKED = [(PLAYER_INIT, 'MaxHP', 671.3333740234375), (PLAYER_INIT, 'DamageNegationPhysical', 0.1),
           (PLAYER_INIT, 'DamageNegationFire', 0.05), (DRAGON_INIT, 'AttackPower', 150.0)]

_damage_writers = 0  # How many @writes_damage functions are running.

def writes_damage(function):
    # Every function that writes a boss damage carries this, here and in build_dragon_patterns_phase1.py: it runs check_reference() before the
    # function touches an asset. mult() refuses to count outside such a function, so an attack that leaves it out fails when it is run alone.
    @functools.wraps(function)
    def checked(*args, **kwargs):
        global _damage_writers
        if not _damage_writers:
            check_reference()
        _damage_writers += 1
        try:
            return function(*args, **kwargs)
        finally:
            _damage_writers -= 1
    return checked

def mult(frac, damage_type=None):
    # damage_type is the hit attack's own. None is physical, as in a new hit attack.
    if not _damage_writers:
        raise RuntimeError('mult() was called outside a @writes_damage function. Put @writes_damage on the function that builds the attack.')
    negation = PLAYER_FIRE_NEGATION if damage_type == unreal.BFDamageType.FIRE else PLAYER_NEGATION
    return PLAYER_MAX_HP * frac / (DRAGON_ATTACK_POWER * (1.0 - negation))

def init_value(effect, attribute):
    for modifier in unreal.get_default_object(EAL.load_asset(effect).generated_class()).get_editor_property('modifiers'):
        if modifier.get_editor_property('attribute').get_editor_property('attribute_name') == attribute:
            return modifier.get_editor_property('modifier_magnitude').get_editor_property('scalable_float_magnitude').get_editor_property('value')
    raise RuntimeError('%s does not set %s' % (effect, attribute))

def check_reference():
    # writes_damage() calls it: stops before an asset is written.
    held = [(effect, attribute, checked, init_value(effect, attribute)) for effect, attribute, checked in CHECKED]
    changed = ['  %s %s: checked %s, the asset holds %s' % (effect.split('/')[-1], attribute, checked, value)
               for effect, attribute, checked, value in held if abs(value - checked) > 1e-4]
    if changed:
        raise RuntimeError('The stats behind the boss damage changed after the last check. No asset was written.\n' + '\n'.join(changed) + '\n'
                           'To keep the boss damage as it is, set the new value in CHECKED of build_dragon_combat.py and nothing else.\n'
                           'PLAYER_MAX_HP, DRAGON_ATTACK_POWER, PLAYER_NEGATION and PLAYER_FIRE_NEGATION are the reference of the damage. Changing them changes the damage of every boss attack.')

def data_asset(cls, path, name):
    full = path + '/' + name
    if EAL.does_asset_exist(full):
        return EAL.load_asset(full)
    f = unreal.DataAssetFactory()
    f.set_editor_property('data_asset_class', cls)
    return AT.create_asset(name, path, cls, f)

def copy_seq(src, name):
    dst = D + '/Animations/' + name
    if not EAL.does_asset_exist(dst):
        EAL.duplicate_asset(src, dst)
    s = EAL.load_asset(dst)
    s.set_editor_property('enable_root_motion', True)
    return s

def montage(seq, name):
    dst = D + '/Montages/' + name
    if EAL.does_asset_exist(dst):
        return EAL.load_asset(dst)
    f = unreal.AnimMontageFactory()
    f.set_editor_property('source_animation', seq)
    f.set_editor_property('target_skeleton', seq.get_editor_property('skeleton'))
    return AT.create_asset(name, D + '/Montages', unreal.AnimMontage, f)

SKELETON = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon_Skeleton'
# Double tail swipe v35, authored in Blender (SourceArt/Generated/DragonTailSwipeDouble/v35). The FBX stays outside the repository.
# v32 is v30 b with the jump of the second swing made anew (spec Q-155): the weight flies on a parabola, the legs hang, every paw lands once, and the
# tail stays on the floor from the push to after the landing. The first swing passes just above the floor.
# v35 keeps the right hind foot down until the take off and the tail root off the right shank, and every paw leaves the floor before it travels and
# comes down on its place. The second swing of the tail is v32's.
TAIL_SWIPE_FBX = 'G:/BossFightShared/Clips/Dragon/TailSwipeDoubleGround/fbx/AS_Dragon_TailSwipeDouble_v35.fbx'

# Start values the user chose on 2026-12-11 (boss attack spec questions 37, 38, 40, 41). The evidence below is what they
# were chosen from. Earlier evidence: G:/BossFightShared/Archive/Evidence/2026-12-11-boss-attack-minimum/swap-v27/ (outside the repository).
#   windows: first and last contact of each swing with two wide windows (W_wide_first_contact.txt): 1.125-1.930 and 2.368-2.712.
#   v30 b kept them. With wide windows, leaving out targets a shape already overlapped when a window opened, tail_03-07 first
#   touch targets behind the dragon at 1.066-1.929 s and 2.350-2.829 s, and the tail-root shapes at 0.932-2.196 s and
#   2.335-2.787 s (W_wide_contact_by_shape.txt). The Blender ground-skim frames (25-40, 57-66) as windows did not reduce the
#   hits at a window's opening (19 against 18). Evidence:
#   G:/BossFightShared/Archive/Evidence/2026-12-11-boss-attack-minimum/swap-v30b/ (outside the repository).
#   windows (question 41): kept as they were.
#   windows of v35 (spec Q-155), measured on the clip with the shapes below against 72 places from 120 degrees on and 550 to 1,950 cm away.
#   First: 58 places. It opens at 0.98 s, when the mesh of the tail comes down to the head of a standing player 1,150-1,450 cm behind on the right, and
#   closes as the tail leaves the floor. At -165 degrees, 1,550-1,950 cm the tail passes over the player's head as it comes down and hits about 0.3 s later, as it
#   comes back (1.28-1.37 s). Opened at 0.92 s it would hit 1,350-1,550 cm at once, with the mesh still 183-211 cm above the floor (seen.txt;
#   logs/seen_v33_20.txt is of a draft from before the v33 file, with a lower tail).
#   Second: 71 places. The shapes also graze 150 degrees at 550 cm, by 0.6 cm for 10 ms: in the game that place was hit in 3 of 5 runs at 60 fps, so it
#   does not count. The first swing hit it in all 5. Evidence: G:/BossFightShared/Clips/Dragon/TailSwipeDoubleGround/logs/v35/ (outside the repository).
#   It opens at 2.30 s: the coiled tail then touches the places 120-135 degrees, 550-1,150 cm at 6-8 m/s, just before it lets go
#   (76 m/s at 2.40 s). Opened at 2.40 s it missed 120 degrees at 550 cm. The jump carries it over every place by 2.85 s (peak 179 m/s at 2.8 s), and
#   until 3.40 s (73 m/s) it still strikes whoever steps into it.
#   damage (question 40): 15% of the player's max HP for the first swing and 25% for the second, one hit attack per window
#   (WindowHitAttacks). Guard values and weight on the hit attacks are not decided and stay as they are.
#   range, cooldown and weight: the pattern table of build_dragon_statetree.py.
#   aim yaw: standing targets straight behind are hit by both swings at 1,350-1,650 cm (v27 measurement).
#   shapes: carried over from the Skill4 copy and not measured on the mesh.
SWIPE_WINDOWS = [(0.98, 1.95), (2.30, 3.40)]
SWIPE_DAMAGE_FRACTIONS = (0.15, 0.25)  # first swing, second swing
SWIPE_AIM_YAW = 180.0

# Wind-up tracking per attack (boss attack spec, question 36: C). It used to be one shared value on DA_Dragon_Locomotion.
#   claw: 30 deg/s and lock 0.2 s before the first window (morning questions 19 and 20). The slams' is in claw_slam() of
#   build_dragon_patterns_phase1.py, with the rest of their attacks.
#   double tail swipe and turning claws: tracking off. The clip's own root rotation still plays. The lock lead has no effect while the rate is 0.
TRACKING = {'DA_Dragon_Attack_RightClawSwipe': (30.0, 0.2), 'DA_Dragon_Attack_LeftClawSwipe': (30.0, 0.2), 'DA_Dragon_Attack_TailSwipeDouble': (0.0, 0.2),
            'DA_Dragon_Attack_TurnLeftClawSwipe': (0.0, 0.2), 'DA_Dragon_Attack_TurnRightClawSwipe': (0.0, 0.2)}

# Tail shapes of the double tail swipe (question 37: C). tail_03-tail_07 are still the Skill4 copy's values.
# tail_01 and tail_02 are new, measured on the mesh (rest pose of TailSwipeDouble_v27.blend): the larger of the side and
# underside 90th percentiles of each segment's skin, rounded to 5 cm. The radial figure is not used, because the dorsal spikes
# inflate it. Evidence: G:/BossFightShared/Archive/Evidence/2026-12-11-boss-attack-minimum/swing-damage-tracking-root/tail_radius.md
# Tail blade sphere (question 43: (다1) small sphere, user's answer 2026-12-11). The blade (tail_05-tail_07, flat with large
# barbs) gets one sphere on tail_06 and no capsules; the body shapes keep their values. Centre on the spine 34 cm rootward of the
# tail_06 head (rest pose), as an offset in tail_06 bone space. Radius 209 cm is half of the 418 cm sphere that holds 95% of the
# blade's vertices; this one holds 27.5% of them and 11% of the barb vertices. The larger sphere also swelled 418 cm above and
# below the flat blade and hit targets the mesh passed 80-314 cm away from. Evidence:
# G:/BossFightShared/Archive/Evidence/2026-12-11-boss-attack-minimum/swap-v30b/tail-blade/sphere/REPORT.md (outside the repository).
SWIPE_BLADE_SPHERE_OFFSET = (-33.8, 2.4, 0.0)
SWIPE_SHAPES = [('tail_01', 115.0, 'tail_02'), ('tail_02', 105.0, 'tail_03'),
                ('tail_03', 120.0, 'tail_04'), ('tail_04', 100.0, 'tail_05'), ('tail_05', 80.0, 'tail_06'),
                ('tail_06', 60.0, 'tail_07'), ('tail_07', 50.0, 'tail_08'),
                ('tail_06', 209.0, 'None', SWIPE_BLADE_SPHERE_OFFSET)]

def import_tail_swipe_double():
    # Animation only onto the existing dragon skeleton. Nothing on the skeleton or in Content/_ThirdParty is saved.
    # Re-running imports TAIL_SWIPE_FBX over the existing asset, so the montage keeps its reference.
    return import_animation(TAIL_SWIPE_FBX, 'AS_Dragon_TailSwipeDouble')

def import_animation(fbx, name):
    # FBX animation onto SK_Dragon_Skeleton at the exported length, replacing an existing asset of the same name. Root motion on.
    dst = D + '/Animations/' + name
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', False)
    ui.set_editor_property('import_animations', True)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('create_physics_asset', False)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property('skeleton', unreal.load_asset(SKELETON))
    anim = ui.get_editor_property('anim_sequence_import_data')
    anim.set_editor_property('animation_length', unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    anim.set_editor_property('import_bone_tracks', True)
    anim.set_editor_property('import_custom_attribute', False)
    anim.set_editor_property('remove_redundant_keys', False)
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', fbx)
    task.set_editor_property('destination_path', D + '/Animations')
    task.set_editor_property('destination_name', name)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', False)
    task.set_editor_property('options', ui)
    AT.import_asset_tasks([task])
    s = EAL.load_asset(dst)
    s.set_editor_property('enable_root_motion', True)
    return s

def montage_windows(seq, name, windows):
    # Rebuilds the HitWindow track so re-running the script with new provisional windows replaces the old ones.
    m = montage(seq, name)
    cls = unreal.load_class(None, '/Script/BossFight.BFAnimNotifyState_HitWindow')
    if 'HitWindow' in [str(t) for t in unreal.AnimationLibrary.get_animation_notify_track_names(m)]:
        unreal.AnimationLibrary.remove_animation_notify_events_by_track(m, 'HitWindow')
    else:
        unreal.AnimationLibrary.add_animation_notify_track(m, 'HitWindow')
    for start, end in windows:
        unreal.AnimationLibrary.add_animation_notify_state_event(m, 'HitWindow', start, end - start, cls)
    return m

def tail_swipe_montage():
    # Imports the clip and puts it on its montage with the hit windows. A montage keeps the length of the clip it was made from, so it is fitted to this one.
    seq = import_tail_swipe_double()
    m = montage(seq, 'AM_Dragon_TailSwipeDouble')
    tracks = m.get_editor_property('slot_anim_tracks')
    track = tracks[0]
    anim_track = track.get_editor_property('anim_track')
    segment = anim_track.get_editor_property('anim_segments')[0]
    segment.set_editor_property('anim_end_time', seq.get_play_length())
    anim_track.set_editor_property('anim_segments', [segment])
    track.set_editor_property('anim_track', anim_track)
    tracks[0] = track
    m.set_editor_property('slot_anim_tracks', tracks)
    if not unreal.BFAnimationAuthoringLibrary.set_montage_sections(m, [unreal.Name('Default')], [0.0], [unreal.Name('None')]):
        raise RuntimeError('set_montage_sections failed on ' + m.get_path_name())
    return montage_windows(seq, 'AM_Dragon_TailSwipeDouble', SWIPE_WINDOWS)

# Trial (2026-12-11): motion warping scales the 90-degree turn clips to the real angle. Same name as TurnWarpTargetName in
# DA_Dragon_Locomotion. The Scale method clamps each frame to WarpMaxRotationRate x dt, so 0 would stop the turn.
TURN_WARP_TARGET = 'BossTurn'
TURN_WARP_MAX_RATE = 360.0

# 45-degree turn clips (user's decision 2026-12-11 16:18: make 45-degree clips and warp them too; Blender: left v2 approved,
# right v2 chosen). Authored in Blender (SourceArt/Generated/DragonTurn45). The FBX files stay outside the repository.
TURN45_FBX = {'L': 'G:/BossFightShared/Clips/Dragon/DragonTurn45/Turn45L/fbx/AS_Dragon_Turn45L_v2.fbx',
              'R': 'G:/BossFightShared/Clips/Dragon/DragonTurn45/Turn45R/fbx/AS_Dragon_Turn45R_v2.fbx'}
# Which clip a turn plays (DA_Dragon_Locomotion). PROVISIONAL start values, not decided by the user: turns of 30-60 degrees play
# the 45-degree clip, larger ones the 90-degree clip, and a standing boss turns from 30 degrees (it was 45). The Blender warp
# estimate put the 45-degree clips' usable range at 30-61 degrees (left) and 30-57 degrees (right). Measurements:
# G:/BossFightShared/Archive/Evidence/2026-12-09-dragon-setup/turn45/ (outside the repository).
TURN_START_ANGLE = 30.0
TURN_SMALL_MAX_ANGLE = 60.0

def turn_montage(seq, name, like):
    # A montage around seq with the blend settings of the montage `like` (the 90-degree turn of the same side).
    dst = D + '/Montages/' + name
    if EAL.does_asset_exist(dst):
        m = EAL.load_asset(dst)
    else:
        f = unreal.AnimMontageFactory()
        f.set_editor_property('source_animation', seq)
        f.set_editor_property('target_skeleton', seq.get_editor_property('skeleton'))
        m = AT.create_asset(name, D + '/Montages', unreal.AnimMontage, f)
    src = EAL.load_asset(D + '/Montages/' + like)
    for k in ('blend_in', 'blend_out', 'blend_out_trigger_time', 'enable_auto_blend_out'):
        m.set_editor_property(k, src.get_editor_property(k))
    return m

def turn45():
    res = {}
    for side in ('L', 'R'):
        seq = import_animation(TURN45_FBX[side], 'AS_Dragon_Turn45' + side)
        m = turn_montage(seq, 'AM_Dragon_Turn45' + side, 'AM_Dragon_Turn90' + side)
        root = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', seq.get_play_length(), False)
        res[side] = {'length': seq.get_play_length(), 'root_end_yaw': root.rotation.rotator().yaw, 'montage': m.get_path_name()}
    loco = EAL.load_asset(D + '/Data/DA_Dragon_Locomotion')
    loco.set_editor_property('turn_small_left_montage', EAL.load_asset(D + '/Montages/AM_Dragon_Turn45L'))
    loco.set_editor_property('turn_small_right_montage', EAL.load_asset(D + '/Montages/AM_Dragon_Turn45R'))
    loco.set_editor_property('turn_start_angle', TURN_START_ANGLE)
    loco.set_editor_property('turn_small_max_angle', TURN_SMALL_MAX_ANGLE)
    return res

def turn_rotation_end(seq, step=1.0 / 120.0, tolerance=0.05):
    length = seq.get_play_length()
    final = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', length, False).rotation.rotator().yaw
    t = 0.0
    while t < length:
        yaw = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', t, False).rotation.rotator().yaw
        if abs(yaw - final) <= tolerance:
            return t
        t += step
    return length

def turn_warp():
    # One MotionWarping window per turn montage (90 and 45 degrees), from the start to where the clip's root stops rotating.
    res = {}
    for side in ('90L', '90R', '45L', '45R'):
        m = EAL.load_asset(D + '/Montages/AM_Dragon_Turn' + side)
        seq = EAL.load_asset(D + '/Animations/AS_Dragon_Turn' + side)
        end = turn_rotation_end(seq)
        if 'MotionWarping' in [str(t) for t in unreal.AnimationLibrary.get_animation_notify_track_names(m)]:
            unreal.AnimationLibrary.remove_animation_notify_events_by_track(m, 'MotionWarping')
        else:
            unreal.AnimationLibrary.add_animation_notify_track(m, 'MotionWarping')
        state = unreal.AnimationLibrary.add_animation_notify_state_event(m, 'MotionWarping', 0.0, end, unreal.AnimNotifyState_MotionWarping)
        mod = unreal.new_object(unreal.RootMotionModifier_SkewWarp, outer=state)
        mod.set_editor_property('warp_target_name', TURN_WARP_TARGET)
        mod.set_editor_property('warp_translation', False)
        mod.set_editor_property('warp_rotation', True)
        mod.set_editor_property('rotation_type', unreal.MotionWarpRotationType.DEFAULT)
        mod.set_editor_property('rotation_method', unreal.MotionWarpRotationMethod.SCALE)
        mod.set_editor_property('warp_max_rotation_rate', TURN_WARP_MAX_RATE)
        mod.set_editor_property('subtract_remaining_root_motion', True)
        state.set_editor_property('root_motion_modifier', mod)
        res[side] = {'window': [0.0, end], 'modifier': {k: str(mod.get_editor_property(k)) for k in ('warp_target_name', 'warp_translation', 'warp_rotation', 'rotation_type',
                                                                                    'rotation_method', 'warp_max_rotation_rate', 'subtract_remaining_root_motion')}}
    loco = EAL.load_asset(D + '/Data/DA_Dragon_Locomotion')
    loco.set_editor_property('turn_warp_target_name', TURN_WARP_TARGET)
    loco.set_editor_property('turn_warp_max_angle', 180.0)
    return res

def set_tracking(attack, name):
    # An attack that turns gathers the turn where its forepaws swing. Returns those stretches.
    rate, lead = TRACKING[name]
    attack.set_editor_property('tracking_rate', rate)
    attack.set_editor_property('facing_lock_lead', lead)
    return turn_curve.set_turn_curve(attack) if rate > 0.0 else []

def tracking():
    # Sets each attack's wind-up tracking and the double tail swipe's shapes. Returns what the assets hold afterwards.
    res = {}
    for name in TRACKING:
        a = EAL.load_asset(D + '/Data/' + name)
        gathered = set_tracking(a, name)
        res[name] = {'tracking_rate': a.get_editor_property('tracking_rate'), 'facing_lock_lead': a.get_editor_property('facing_lock_lead'), 'turn_gathers': gathered}
    swipe = EAL.load_asset(D + '/Data/DA_Dragon_Attack_TailSwipeDouble')
    swipe.set_editor_property('shapes', [shape(*x) for x in SWIPE_SHAPES])
    res['swipe_shapes'] = [x.export_text() for x in swipe.get_editor_property('shapes')]
    return res

# Hit grade and guard Stamina cost of each boss hit (spec 2026-12-11-boss-attack-minimum, user's answers 2026-12-11 20:4x).
# Grade: answer "A": the double tail swipe's first swing and the claw stagger, the second swing is a LargeBlow.
# GuardStaminaCost: the recommended middle option, start values to look at again at the M2 gate.
# GuardHitSize is not set (left at the default, Small): the user has not chosen it. A LargeBlow is guarded as Large by
# BFGuardRules::SelectGuardHitSize whatever this value is.
# (grade, guard Stamina cost, whether it cuts or strikes: a cut makes the sound of GameplayCue.Hit.Slash)
HIT_FEEL = {'DA_Dragon_RightClawSwipeHit': (unreal.BFHitGrade.STAGGER, 35.0, unreal.BFAttackContact.SLASH),
            'DA_Dragon_LeftClawSwipeHit': (unreal.BFHitGrade.STAGGER, 35.0, unreal.BFAttackContact.SLASH),
            'DA_Dragon_TurnLeftClawSwipeHit': (unreal.BFHitGrade.STAGGER, 35.0, unreal.BFAttackContact.SLASH),
            'DA_Dragon_TurnRightClawSwipeHit': (unreal.BFHitGrade.STAGGER, 35.0, unreal.BFAttackContact.SLASH),
            'DA_Dragon_TailSwipeDoubleHit': (unreal.BFHitGrade.STAGGER, 30.0, unreal.BFAttackContact.STRIKE),
            'DA_Dragon_TailSwipeDoubleHit2': (unreal.BFHitGrade.LARGE_BLOW, 50.0, unreal.BFAttackContact.STRIKE)}

def hit_feel(hit):
    grade, cost, contact = HIT_FEEL[hit.get_name()]
    hit.set_editor_property('hit_grade', grade)
    hit.set_editor_property('guard_stamina_cost', cost)
    hit.set_editor_property('contact', contact)

def shape(bone, radius, end_bone='None', offset=(0, 0, 0), end_offset=(0, 0, 0)):
    s = unreal.BFBoneSweepShape()
    s.import_text('(Bone="%s",Offset=(X=%f,Y=%f,Z=%f),EndBone="%s",EndOffset=(X=%f,Y=%f,Z=%f),Radius=%f)' % ((bone,) + tuple(offset) + (end_bone,) + tuple(end_offset) + (radius,)))
    return s

@writes_damage
def build():
    res = {}
    # Asset names follow the clip names the user confirmed on 2026-12-11 (glossary): Skill2_1_Single is RightClawSwipe, Skill4 is
    # RightClawSlam. Only the clip and the montage of RightClawSlam are created here. Its hit windows, hit attacks and attack are in claw_slam() of
    # build_dragon_patterns_phase1.py.
    claw_seq = copy_seq('/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_Skill2_1_Single', 'AS_Dragon_RightClawSwipe_RootMotion')
    slam_seq = copy_seq('/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_Skill4', 'AS_Dragon_RightClawSlam_RootMotion')
    claw_m = montage_windows(claw_seq, 'AM_Dragon_RightClawSwipe', [(1.2, 1.6)])
    slam_m = montage(slam_seq, 'AM_Dragon_RightClawSlam')

    claw_hit = data_asset(unreal.BFAttackDefinition, D + '/Data', 'DA_Dragon_RightClawSwipeHit')
    claw_hit.set_editor_property('attack_multiplier', mult(0.2))
    hit_feel(claw_hit)

    ge = unreal.load_asset('/Game/_BossFight/Shared/GE_Damage')
    ge_class = ge.generated_class() if hasattr(ge, 'generated_class') else ge
    claw = data_asset(unreal.BFBossAttackDefinition, D + '/Data', 'DA_Dragon_Attack_RightClawSwipe')
    claw.set_editor_property('montage', claw_m)
    # Forearm capsule and a large forepaw sphere, tuned by the user in the hit shape artifact (2026-12-17). The same shapes as
    # the claw part of RightClawAndBiteCombo (CLAW_SHAPES in build_dragon_patterns_phase1.py).
    claw.set_editor_property('shapes', [shape('Lowerarm_r', 115.0, 'Carpals_r'), shape('MetaCarpals_r', 200.0)])
    claw.set_editor_property('hit_attack', claw_hit)
    claw.set_editor_property('damage_effect', ge_class)

    res['left_claw_swipe'] = left_claw_swipe()
    res['left_claw_slam'] = import_left_claw_slam()
    res['turning_claws'] = turning_claws()
    res['back_jump_breath'] = import_back_jump_breath()
    res['dive_slam'] = import_dive_slam()
    res['rush_combo'] = import_rush_combo()

    # The double tail swipe (v27, now v35) is the attack behind the dragon.
    # Start values: see SWIPE_* above (spec 2026-12-11-boss-attack-minimum, questions 37-41).
    swipe_m = tail_swipe_montage()
    swipe_hit = data_asset(unreal.BFAttackDefinition, D + '/Data', 'DA_Dragon_TailSwipeDoubleHit')
    swipe_hit.set_editor_property('attack_multiplier', mult(SWIPE_DAMAGE_FRACTIONS[0]))
    # The second swing's hit attack started as a copy of the first; the multiplier, hit grade and guard cost differ (HIT_FEEL).
    if not EAL.does_asset_exist(D + '/Data/DA_Dragon_TailSwipeDoubleHit2'):
        EAL.duplicate_asset(D + '/Data/DA_Dragon_TailSwipeDoubleHit', D + '/Data/DA_Dragon_TailSwipeDoubleHit2')
    swipe_hit2 = EAL.load_asset(D + '/Data/DA_Dragon_TailSwipeDoubleHit2')
    swipe_hit2.set_editor_property('attack_multiplier', mult(SWIPE_DAMAGE_FRACTIONS[1]))
    hit_feel(swipe_hit)
    hit_feel(swipe_hit2)
    swipe = data_asset(unreal.BFBossAttackDefinition, D + '/Data', 'DA_Dragon_Attack_TailSwipeDouble')
    swipe.set_editor_property('montage', swipe_m)
    swipe.set_editor_property('shapes', [shape(*x) for x in SWIPE_SHAPES])
    swipe.set_editor_property('hit_attack', swipe_hit)
    swipe.set_editor_property('window_hit_attacks', [swipe_hit, swipe_hit2])
    swipe.set_editor_property('aim_yaw_degrees', SWIPE_AIM_YAW)
    swipe.set_editor_property('damage_effect', ge_class)

    loco = data_asset(unreal.BFBossLocomotionSettings, D + '/Data', 'DA_Dragon_Locomotion')
    loco.set_editor_property('walk_montage', unreal.load_asset(D + '/Montages/AM_Dragon_Walk'))
    loco.set_editor_property('turn_left_montage', unreal.load_asset(D + '/Montages/AM_Dragon_Turn90L'))
    loco.set_editor_property('turn_right_montage', unreal.load_asset(D + '/Montages/AM_Dragon_Turn90R'))
    loco.set_editor_property('walk_stop_travel', 20.0)  # PIE M1: 19.8 cm
    res['turn45'] = turn45()
    res['turn_warp'] = turn_warp()
    res['tracking'] = tracking()

    combat = data_asset(unreal.BFBossCombatSettings, D + '/Data', 'DA_Dragon_Combat')
    # A placeholder until the encounter spec names the dragon (spec 2026-12-15-boss-health-bar-and-hud-tuning). The HUD font has Latin glyphs only.
    combat.set_editor_property('display_name', unreal.Text('Ancient Dragon'))
    combat.set_editor_property('awaken_distance', 3500.0)
    # Distances of the pattern table in build_dragon_statetree.py: RightClawSwipe and RightClawAndBiteCombo 950-1250, the band
    # where the claw lands on a still player (2026-12-17). The approach stops inside it and starts at its far edge, so no
    # distance in front leaves the dragon standing and waiting.
    combat.set_editor_property('approach_stop_distance', 1050.0)
    combat.set_editor_property('approach_start_distance', 1250.0)
    # The user's values (Q-101, 2026-12-26): a dragon that has stayed within 5 m for 18 s, about three attacks, moves 10 m away.
    combat.set_editor_property('relocate_after_seconds', 18.0)
    combat.set_editor_property('relocate_after_awaken_seconds', 20.0)
    combat.set_editor_property('relocate_radius', 500.0)
    combat.set_editor_property('relocate_walk_distance', 1000.0)
    combat.set_editor_property('relocate_walk_max_angle', 60.0)
    # The walk passes the player at 7 m, on a way up to 90 degrees to a side if it must (the user, 2026-12-26: the camera went through the body).
    combat.set_editor_property('relocate_walk_wide_angle', 90.0)
    combat.set_editor_property('relocate_side_distance', 700.0)
    combat.set_editor_property('relocate_head_reach', 1500.0)  # PIE: the nose is up to 1497 cm ahead of the root in the walk
    combat.set_editor_property('relocate_walk_max_seconds', 6.0)

    res['shapes_claw'] = [s.export_text() for s in claw.get_editor_property('shapes')]
    res['claw_multiplier'] = mult(0.2)
    res['swipe_multipliers'] = [mult(f) for f in SWIPE_DAMAGE_FRACTIONS]
    res['swipe_windows'] = SWIPE_WINDOWS
    res['hit_feel'] = {h.get_name(): {k: str(h.get_editor_property(k)) for k in ('hit_grade', 'guard_stamina_cost', 'guard_hit_size', 'weight')}
                       for h in (claw_hit, swipe_hit, swipe_hit2)}
    res['swipe_aim_yaw'] = SWIPE_AIM_YAW
    res['shapes_swipe'] = [s.export_text() for s in swipe.get_editor_property('shapes')]
    res['swipe_notifies'] = [e.export_text() for e in unreal.AnimationLibrary.get_animation_notify_events(swipe_m)]
    res['claw_window_start'] = unreal.BFBossAttackAbility.find_first_hit_window_start(claw_m) if hasattr(unreal.BFBossAttackAbility, 'find_first_hit_window_start') else None
    res['claw_notifies'] = [str(e.get_editor_property('notify_state_class')) for e in unreal.AnimationLibrary.get_animation_notify_events(claw_m)]
    res['slam_notifies'] = [str(e.get_editor_property('notify_state_class')) for e in unreal.AnimationLibrary.get_animation_notify_events(slam_m)]
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        json.dump(res, f, indent=1, default=str)
    return res

# Lock-on points of the dragon (dragon setup spec AC10). The user chose head and chest on 2026-12-11 (question 24: B), bone
# names only (no offset). Point format and switch rules come from the lock-on point spec (2026-12-11-lock-on-point-representation).
LOCK_ON_BONES = ['Head', 'Spine_03']

def lock_on_points():
    points = data_asset(unreal.BFLockOnPointSet, D + '/Data', 'DA_Dragon_LockOnPoints')
    entries = []
    for bone in LOCK_ON_BONES:
        entry = unreal.BFLockOnPoint()
        entry.set_editor_property('bone_name', bone)
        entries.append(entry)
    points.set_editor_property('points', entries)
    return [str(e.get_editor_property('bone_name')) for e in points.get_editor_property('points')]

def assign_bp():
    bp = unreal.load_asset(D + '/BP_Dragon')
    cdo = unreal.get_default_object(bp.generated_class())
    loco = cdo.get_editor_property('locomotion')
    combat = cdo.get_editor_property('combat')
    loco.set_editor_property('settings', unreal.load_asset(D + '/Data/DA_Dragon_Locomotion'))
    combat.set_editor_property('settings', unreal.load_asset(D + '/Data/DA_Dragon_Combat'))
    lock_on_points()
    cdo.set_editor_property('lock_on_points', unreal.load_asset(D + '/Data/DA_Dragon_LockOnPoints'))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return str(loco.get_editor_property('settings')), str(combat.get_editor_property('settings'))

# Left forepaw swipe v15a (spec 2026-12-18-dragon-left-claw-swipe), authored in Blender (SourceArt/Generated/DragonLeftClawSwipe).
# The FBX stays outside the repository. The body is Skill2_1_Single (RightClawSwipe) mirrored, started and ended in BattleReady, on
# the same beat (4.708 s, 114 keys at 24 fps). The user confirmed v15a in Blender on 2026-12-18 and approved the right swipe's values,
# mirrored, for every number below: the same hit window, damage, grade, guard cost, tracking and follow-through end.
LEFT_CLAW_FBX = 'G:/BossFightShared/Clips/Dragon/LeftClawSwipe/fbx/AS_Dragon_LeftClawSwipe_v15a.fbx'
# Hit window (AC2). Blender (logs/measure_v15a.json): Hand_l starts down at frame 29 (1.21 s), sweeps 100-505 cm a frame at frames
# 30-36 (1.25-1.50 s), stops at 37 (1.54 s) and plants at 40 (1.67 s). Measured again in the editor with measure_left_claw_swipe()
# on 2026-12-18: G:/BossFightShared/Archive/Evidence/2026-12-18-dragon-left-claw-swipe/impl-1/ac1-ac2_measure.json. The right
# swipe's 1.2-1.6 s holds the whole sweep and ends between the stop and the plant.
LEFT_CLAW_WINDOW = (1.2, 1.6)
# The right swipe's shapes (2026-12-17, CLAW_SHAPES in build_dragon_patterns_phase1.py) on the left forearm and forepaw.
LEFT_CLAW_SHAPES = [('Lowerarm_l', 115.0, 'Carpals_l'), ('MetaCarpals_l', 200.0)]
LEFT_CLAW_DAMAGE_FRACTION = 0.2
LEFT_CLAW_MEASURE = os.path.join(OUT_DIR, 'left_claw_swipe_measure.json')

@writes_damage
def left_claw_swipe():
    # Imports the clip and builds its montage, hit attack and attack (AC1-AC3). Tracking comes from TRACKING. The follow-through is
    # not set here: FOLLOW_THROUGH in build_dragon_patterns_phase1.py is its only writer.
    seq = import_animation(LEFT_CLAW_FBX, 'AS_Dragon_LeftClawSwipe')
    m = montage_windows(seq, 'AM_Dragon_LeftClawSwipe', [LEFT_CLAW_WINDOW])
    right = EAL.load_asset(D + '/Montages/AM_Dragon_RightClawSwipe')
    for k in ('blend_in', 'blend_out', 'blend_out_trigger_time', 'enable_auto_blend_out'):
        m.set_editor_property(k, right.get_editor_property(k))
    hit = data_asset(unreal.BFAttackDefinition, D + '/Data', 'DA_Dragon_LeftClawSwipeHit')
    hit.set_editor_property('attack_multiplier', mult(LEFT_CLAW_DAMAGE_FRACTION))
    hit_feel(hit)
    ge = unreal.load_asset('/Game/_BossFight/Shared/GE_Damage')
    a = data_asset(unreal.BFBossAttackDefinition, D + '/Data', 'DA_Dragon_Attack_LeftClawSwipe')
    a.set_editor_property('montage', m)
    a.set_editor_property('shapes', [shape(*x) for x in LEFT_CLAW_SHAPES])
    a.set_editor_property('hit_attack', hit)
    a.set_editor_property('damage_effect', ge.generated_class() if hasattr(ge, 'generated_class') else ge)
    set_tracking(a, 'DA_Dragon_Attack_LeftClawSwipe')
    right_attack = EAL.load_asset(D + '/Data/DA_Dragon_Attack_RightClawSwipe')
    return {'sequence': seq.get_path_name(), 'montage': m.get_path_name(),
            'notifies': [e.export_text() for e in unreal.AnimationLibrary.get_animation_notify_events(m)],
            'hit': {k: str(hit.get_editor_property(k)) for k in ('attack_multiplier', 'hit_grade', 'guard_stamina_cost', 'guard_hit_size', 'weight')},
            'attack': {k: str(a.get_editor_property(k)) for k in ('tracking_rate', 'facing_lock_lead', 'follow_through_end', 'aim_yaw_degrees', 'play_rate')},
            'shapes': [x.export_text() for x in a.get_editor_property('shapes')],
            'right_attack': {k: str(right_attack.get_editor_property(k)) for k in ('tracking_rate', 'facing_lock_lead', 'follow_through_end', 'aim_yaw_degrees', 'play_rate')},
            'right_hit': {k: str(right_attack.get_editor_property('hit_attack').get_editor_property(k)) for k in ('attack_multiplier', 'hit_grade', 'guard_stamina_cost', 'guard_hit_size', 'weight')}}

def measure_left_claw_swipe(out=LEFT_CLAW_MEASURE):
    # AC1 and AC2 measurements: length, bone tracks, the first and last poses against BattleReady's first pose, and the swiping hand's
    # speed each frame in component space, beside the right swipe's Hand_r. Writes out and returns the summary.
    import os
    ext = unreal.AnimPoseExtensions
    comp = unreal.AnimPoseSpaces.WORLD
    opts = unreal.AnimPoseEvaluationOptions()
    seq = EAL.load_asset(D + '/Animations/AS_Dragon_LeftClawSwipe')
    idle = unreal.load_asset('/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_BattleReady')
    right = EAL.load_asset(D + '/Animations/AS_Dragon_RightClawSwipe_RootMotion')
    length = seq.get_play_length()
    bones = [str(b) for b in ext.get_bone_names(ext.get_anim_pose_at_time(seq, 0.0, opts))]
    idle0 = ext.get_anim_pose_at_time(idle, 0.0, opts)

    def gap(pose):
        d = [(ext.get_bone_pose(pose, b, comp).translation - ext.get_bone_pose(idle0, b, comp).translation).length() for b in bones]
        return {'max_cm': max(d), 'mean_cm': sum(d) / len(d), 'max_bone': bones[d.index(max(d))]}

    def hand_speeds(anim, bone):
        frames = int(round(anim.get_play_length() * 24.0))
        pts = [ext.get_bone_pose(ext.get_anim_pose_at_time(anim, f / 24.0, opts), bone, comp).translation for f in range(frames + 1)]
        return [{'frame': f, 'time': round(f / 24.0, 4), 'cm_per_frame': round((pts[f] - pts[f - 1]).length(), 1)} for f in range(1, frames + 1)]

    left = hand_speeds(seq, 'Hand_l')
    res = {'asset': seq.get_path_name(), 'length_s': length, 'frames': seq.get_editor_property('number_of_sampled_frames') if hasattr(seq, 'number_of_sampled_frames') else None,
           'root_motion': seq.get_editor_property('enable_root_motion'), 'skeleton': seq.get_editor_property('skeleton').get_path_name(),
           'bone_count': len(bones), 'root_bone': bones[0],
           'start_vs_battleready': gap(ext.get_anim_pose_at_time(seq, 0.0, opts)),
           'end_vs_battleready': gap(ext.get_anim_pose_at_time(seq, length, opts)),
           'root_end': str(unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', length, False)),
           'hand_l': left, 'right_hand_r': hand_speeds(right, 'Hand_r')}
    fast = [x for x in left if x['cm_per_frame'] >= 100.0]
    res['hand_l_fast_frames'] = [fast[0]['frame'], fast[-1]['frame']] if fast else None
    res['hand_l_peak'] = max(left, key=lambda x: x['cm_per_frame'])
    m = EAL.load_asset(D + '/Montages/AM_Dragon_LeftClawSwipe')
    res['montage_windows'] = [e.export_text() for e in unreal.AnimationLibrary.get_animation_notify_events(m)]
    res['montage_first_window_start'] = unreal.BFBossAttackAbility.find_first_hit_window_start(m) if hasattr(unreal.BFBossAttackAbility, 'find_first_hit_window_start') else None
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'w', encoding='utf-8') as f:
        json.dump(res, f, indent=1, default=str)
    return {k: v for k, v in res.items() if k not in ('hand_l', 'right_hand_r')}

LEFT_CLAW_PATHS = ['/Animations/AS_Dragon_LeftClawSwipe', '/Montages/AM_Dragon_LeftClawSwipe', '/Data/DA_Dragon_LeftClawSwipeHit', '/Data/DA_Dragon_Attack_LeftClawSwipe']

def save_left_claw_swipe():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in LEFT_CLAW_PATHS}

# Left forepaw slam v4 (spec 2026-12-18-dragon-left-claw-slam), authored in Blender (SourceArt/Generated/DragonLeftClawSlam).
# The FBX stays outside the repository. The body is Skill4 (RightClawSlam) mirrored, started and ended in BattleReady: 160 keys at
# 24 fps (6.625 s), about 0.9 s longer than Skill4 for four steps back to BattleReady. The user confirmed v4 in Blender on 2026-12-18.
# Its montage and attack are in build_dragon_patterns_phase1.py. The montage plays the whole clip: blending out early would cut the front
# right paw's return that v2-v4 fixed. The paw's landing was measured with measure_left_claw_slam() on 2026-12-18:
# G:/BossFightShared/Archive/Evidence/2026-12-18-dragon-left-claw-slam/impl-1/ac1-ac3_measure.json.
LEFT_SLAM_FBX = 'G:/BossFightShared/Clips/Dragon/LeftClawSlam/fbx/Dragon_LeftClawSlam_v4.fbx'
LEFT_SLAM_MEASURE = os.path.join(OUT_DIR, 'left_claw_slam_measure.json')
LEFT_SLAM_CLIP = D + '/Animations/AS_Dragon_LeftClawSlam'

def import_left_claw_slam():
    seq = import_animation(LEFT_SLAM_FBX, 'AS_Dragon_LeftClawSlam')
    root = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', seq.get_play_length(), False)
    return {'length_s': seq.get_play_length(), 'root_end': str(root.rotation.rotator()), 'root_end_location': str(root.translation)}

def measure_left_claw_slam(out=LEFT_SLAM_MEASURE):
    # AC1-AC3 measurements: length, bone tracks, the first and last poses against BattleReady's first pose, the slamming paw's height and
    # speed each frame beside the right slam's, and where each paw lands in the actor's frame (the aim yaw's sign).
    import os, math
    ext = unreal.AnimPoseExtensions
    comp = unreal.AnimPoseSpaces.WORLD
    opts = unreal.AnimPoseEvaluationOptions()
    seq = EAL.load_asset(D + '/Animations/AS_Dragon_LeftClawSlam')
    idle = unreal.load_asset('/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_BattleReady')
    right = EAL.load_asset(D + '/Animations/AS_Dragon_RightClawSlam_RootMotion')
    length = seq.get_play_length()
    bones = [str(b) for b in ext.get_bone_names(ext.get_anim_pose_at_time(seq, 0.0, opts))]
    idle0 = ext.get_anim_pose_at_time(idle, 0.0, opts)

    def gap(pose):
        d = [(ext.get_bone_pose(pose, b, comp).translation - ext.get_bone_pose(idle0, b, comp).translation).length() for b in bones]
        return {'max_cm': max(d), 'mean_cm': sum(d) / len(d), 'max_bone': bones[d.index(max(d))]}

    # The mesh's place in BP_Dragon turns component space into the actor's frame (X ahead, Y right).
    bp = unreal.load_asset(D + '/BP_Dragon')
    mesh = unreal.get_default_object(bp.generated_class()).get_editor_property('mesh')
    mesh_rot = mesh.get_editor_property('relative_rotation')

    def actor_point(v):
        return mesh_rot.quaternion().rotate_vector(v)

    def track(anim, bone):
        frames = int(round(anim.get_play_length() * 24.0))
        pts = [actor_point(ext.get_bone_pose(ext.get_anim_pose_at_time(anim, f / 24.0, opts), bone, comp).translation) for f in range(frames + 1)]
        rows = []
        for f in range(frames + 1):
            p = pts[f]
            rows.append({'frame': f, 'time': round(f / 24.0, 4), 'x': round(p.x, 1), 'y': round(p.y, 1), 'z': round(p.z, 1),
                         'yaw_deg': round(math.degrees(math.atan2(p.y, p.x)), 2),
                         'cm_per_frame': round((pts[f] - pts[f - 1]).length(), 1) if f else 0.0})
        return rows

    def landing(rows, after):
        # The first frame after the paw's fastest drop where it is nearly still: where it plants.
        drop = max((r for r in rows if r['frame'] > after), key=lambda r: r['cm_per_frame'])
        for r in rows:
            if r['frame'] > drop['frame'] and r['cm_per_frame'] < 5.0:
                return {'peak': drop, 'plant': r}
        return {'peak': drop, 'plant': None}

    res = {'asset': seq.get_path_name(), 'length_s': length, 'root_motion': seq.get_editor_property('enable_root_motion'),
           'skeleton': seq.get_editor_property('skeleton').get_path_name(), 'bone_count': len(bones), 'root_bone': bones[0],
           'start_vs_battleready': gap(ext.get_anim_pose_at_time(seq, 0.0, opts)),
           'end_vs_battleready': gap(ext.get_anim_pose_at_time(seq, length, opts)),
           'right_end_vs_battleready': gap(ext.get_anim_pose_at_time(right, right.get_play_length(), opts)),
           'root_end': str(unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', length, False)),
           'mesh_relative_rotation': str(mesh_rot)}
    tracks = {'hand_l': track(seq, 'Hand_l'), 'middle_01_l': track(seq, 'Middle_01_l'),
              'right_hand_r': track(right, 'Hand_r'), 'right_middle_01_r': track(right, 'Middle_01_r')}
    res['tracks'] = tracks
    res['landing'] = {k: landing(v, 14) for k, v in tracks.items()}
    m = EAL.load_asset(D + '/Montages/AM_Dragon_LeftClawSlam')
    res['montage_length_s'] = m.get_play_length()
    res['montage_windows'] = [e.export_text() for e in unreal.AnimationLibrary.get_animation_notify_events(m)]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'w', encoding='utf-8') as f:
        json.dump(res, f, indent=1, default=str)
    return {k: v for k, v in res.items() if k != 'tracks'}

def save_left_claw_slam_clip():
    return EAL.save_asset(LEFT_SLAM_CLIP, only_if_is_dirty=False)

# Turning claws (spec Q-035), authored in Blender: the user confirmed left v16 and right v8 (spec Q-071: v6 with the left hind leg made
# again; the paw and the Root move as in v6). From 1.1 to 2.2 s the hips also rise up to 55 cm over v6, and the tail, the waist and the
# right thigh (up to 10.6 degrees) follow. The FBX files stay outside the repository.
# The clip's Root turns the dragon 135 degrees toward the player, so the wind-up and the hit window track nothing (TRACKING). A player on
# the left is swiped with the right forepaw and one on the right with the left forepaw. Damage, grade, guard cost and shapes are
# RightClawSwipe's, on hit attacks of their own (Q-045 tunes the damage).
# Window from the paw's path in the imported clips: it drops below 3 m at 1.83 s, crosses 60 degrees at 1.88 s and 135 degrees at 2.15 s, on
# both sides at most 0.02 s apart. The paw stops at 2.40 s (follow-through) and is planted at 2.75 s.
TURN_CLAWS = {
    'TurnLeftClawSwipe': {'fbx': 'G:/BossFightShared/Clips/Dragon/TurnLeftClawSwipe/fbx/AS_Dragon_TurnLeftClawSwipe_v16.fbx', 'paw': 'r',
                          'window': (1.85, 2.15), 'follow_through': 2.40},
    'TurnRightClawSwipe': {'fbx': 'G:/BossFightShared/Clips/Dragon/TurnRightClawSwipe/fbx/AS_Dragon_TurnRightClawSwipe_v8.fbx', 'paw': 'l',
                           'window': (1.85, 2.15), 'follow_through': 2.40},
}
TURN_CLAW_DAMAGE_FRACTION = 0.2

@writes_damage
def turning_claws():
    return {name: turning_claw(name, v) for name, v in TURN_CLAWS.items()}

@writes_damage
def turning_claw(name, v):
    seq = import_animation(v['fbx'], 'AS_Dragon_' + name)
    m = montage_windows(seq, 'AM_Dragon_' + name, [v['window']])
    swipe = EAL.load_asset(D + '/Montages/AM_Dragon_RightClawSwipe')
    for k in ('blend_in', 'blend_out', 'blend_out_trigger_time', 'enable_auto_blend_out'):
        m.set_editor_property(k, swipe.get_editor_property(k))
    hit = data_asset(unreal.BFAttackDefinition, D + '/Data', 'DA_Dragon_' + name + 'Hit')
    hit.set_editor_property('attack_multiplier', mult(TURN_CLAW_DAMAGE_FRACTION))
    hit_feel(hit)
    ge = unreal.load_asset('/Game/_BossFight/Shared/GE_Damage')
    a = data_asset(unreal.BFBossAttackDefinition, D + '/Data', 'DA_Dragon_Attack_' + name)
    a.set_editor_property('montage', m)
    a.set_editor_property('shapes', [shape('Lowerarm_' + v['paw'], 115.0, 'Carpals_' + v['paw']), shape('MetaCarpals_' + v['paw'], 200.0)])
    a.set_editor_property('hit_attack', hit)
    a.set_editor_property('damage_effect', ge.generated_class() if hasattr(ge, 'generated_class') else ge)
    set_tracking(a, 'DA_Dragon_Attack_' + name)
    a.set_editor_property('follow_through_end', v['follow_through'])
    root = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', seq.get_play_length(), False)
    return {'length_s': seq.get_play_length(), 'root_end': str(root.rotation.rotator()), 'root_end_location': str(root.translation),
            'notifies': [e.export_text() for e in unreal.AnimationLibrary.get_animation_notify_events(m)],
            'hit': {k: str(hit.get_editor_property(k)) for k in ('attack_multiplier', 'hit_grade', 'guard_stamina_cost', 'guard_hit_size', 'weight')},
            'attack': {k: str(a.get_editor_property(k)) for k in ('tracking_rate', 'facing_lock_lead', 'hit_tracking_rate', 'follow_through_end', 'aim_yaw_degrees', 'play_rate')},
            'shapes': [x.export_text() for x in a.get_editor_property('shapes')]}

TURN_CLAW_PATHS = [folder % name for name in TURN_CLAWS for folder in ('/Animations/AS_Dragon_%s', '/Montages/AM_Dragon_%s', '/Data/DA_Dragon_%sHit', '/Data/DA_Dragon_Attack_%s')]

def save_turning_claws():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in TURN_CLAW_PATHS}

# Back jump breath v11 (spec Q-040): the user confirmed it on 2026-12-23. The Root goes 24.5 m straight back and does not turn. The FBX stays
# outside the repository. Its montage and attack are in build_dragon_patterns_phase1.py.
BACK_JUMP_BREATH_FBX = 'G:/BossFightShared/Clips/Dragon/BackJumpBreath/fbx/AS_Dragon_BackJumpBreath_v11.fbx'
BACK_JUMP_BREATH_CLIP = D + '/Animations/AS_Dragon_BackJumpBreath'

def import_back_jump_breath():
    seq = import_animation(BACK_JUMP_BREATH_FBX, 'AS_Dragon_BackJumpBreath')
    root = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', seq.get_play_length(), False)
    return {'length_s': seq.get_play_length(), 'root_end': str(root.rotation.rotator()), 'root_end_location': str(root.translation)}

def save_back_jump_breath_clip():
    return EAL.save_asset(BACK_JUMP_BREATH_CLIP, only_if_is_dirty=False)

# Dive slam v10 (spec Q-043): the user confirmed it on 2026-12-23. The Root goes 30 m straight back in Start, holds in Loop and goes 49 m
# forward in End. It does not turn. The FBX files stay outside the repository. The montage and the attack are in
# build_dragon_patterns_phase1.py. Root Lock stays on the import's reference pose: the three clips' roots start where the clip before
# ended, and only the reference pose takes that out of the mesh.
DIVE_SLAM_FBX = 'G:/BossFightShared/Clips/Dragon/DiveSlam/fbx/AS_Dragon_DiveSlam_%s_v10.fbx'
DIVE_SLAM_PARTS = ('Start', 'Loop', 'End')
DIVE_SLAM_PATHS = ['/Animations/AS_Dragon_DiveSlam_' + part for part in DIVE_SLAM_PARTS]

def import_dive_slam():
    out = {}
    for part in DIVE_SLAM_PARTS:
        seq = import_animation(DIVE_SLAM_FBX % part, 'AS_Dragon_DiveSlam_' + part)
        first, last = (unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', t, False) for t in (0.0, seq.get_play_length()))
        out[part] = {'length_s': seq.get_play_length(), 'root_lock': str(seq.get_editor_property('root_motion_root_lock')),
                     'root_first': str(first.translation), 'root_last': str(last.translation), 'root_last_rotation': str(last.rotation.rotator())}
    return out

def save_dive_slam_clips():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in DIVE_SLAM_PATHS}

# Rush combo v11A (spec Q-042): the user confirmed it on 2026-12-23. The Root goes 25.5 m forward, comes back to 22.35 m and turns 180
# degrees. The FBX stays outside the repository. Its montage and attack are in build_dragon_patterns_phase1.py.
RUSH_COMBO_FBX = 'G:/BossFightShared/Clips/Dragon/RushCombo/fbx/AS_Dragon_RushCombo_v11A.fbx'
RUSH_COMBO_CLIP = D + '/Animations/AS_Dragon_RushCombo'

def import_rush_combo():
    seq = import_animation(RUSH_COMBO_FBX, 'AS_Dragon_RushCombo')
    root = unreal.AnimationLibrary.get_bone_pose_for_time(seq, 'Root', seq.get_play_length(), False)
    return {'length_s': seq.get_play_length(), 'root_end': str(root.rotation.rotator()), 'root_end_location': str(root.translation)}

def save_rush_combo_clip():
    return EAL.save_asset(RUSH_COMBO_CLIP, only_if_is_dirty=False)

PATHS = ['/Animations/AS_Dragon_RightClawSwipe_RootMotion', '/Animations/AS_Dragon_RightClawSlam_RootMotion', '/Montages/AM_Dragon_RightClawSwipe', '/Montages/AM_Dragon_RightClawSlam',
         '/Data/DA_Dragon_RightClawSwipeHit', '/Data/DA_Dragon_Attack_RightClawSwipe',
         '/Animations/AS_Dragon_LeftClawSwipe', '/Montages/AM_Dragon_LeftClawSwipe', '/Data/DA_Dragon_LeftClawSwipeHit', '/Data/DA_Dragon_Attack_LeftClawSwipe',
         '/Animations/AS_Dragon_LeftClawSlam',
         '/Animations/AS_Dragon_TailSwipeDouble', '/Montages/AM_Dragon_TailSwipeDouble', '/Data/DA_Dragon_TailSwipeDoubleHit', '/Data/DA_Dragon_TailSwipeDoubleHit2', '/Data/DA_Dragon_Attack_TailSwipeDouble',
         '/Montages/AM_Dragon_Turn90L', '/Montages/AM_Dragon_Turn90R', '/Animations/AS_Dragon_Turn45L', '/Animations/AS_Dragon_Turn45R',
         '/Montages/AM_Dragon_Turn45L', '/Montages/AM_Dragon_Turn45R', '/Data/DA_Dragon_Locomotion', '/Data/DA_Dragon_Combat', '/Data/DA_Dragon_LockOnPoints', '/BP_Dragon', '/Animations/AS_Dragon_BackJumpBreath', '/Animations/AS_Dragon_RushCombo'] + TURN_CLAW_PATHS + DIVE_SLAM_PATHS

def save_all():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in PATHS}

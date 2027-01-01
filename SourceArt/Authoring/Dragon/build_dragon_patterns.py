# Builds the dragon's attack patterns: clip copies, montages, attack and hit data,
# projectile data and GameplayCue notifies. The distances, angles, cooldowns and weights of the patterns are in
# build_dragon_statetree.py. Run in the editor's Python (Tools\Editor.ps1 python):
#   g = {}; exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_patterns.py', encoding='utf-8').read(), g); g['build'](); g['save_all']()
# build_dragon_combat.py built the first two attacks. Its build() re-imports FBX files from outside the repository, so this script
# does not call it. It reuses only its helpers.
# The cues play sounds that build_dragon_sounds.py makes, so on a project without them run that script's assets() first.
# After this script has built a montage again, run check() of build_dragon_sounds.py: the sounds of the swings may be at their old times.
# A montage made from nothing blends in over the default 0.25 s: run build() of build_dragon_attack_start.py as well.
# It has no windows for the parts that do not push either: run build() of build_dragon_no_push.py after it.
import importlib, json, math, os, sys, unreal
HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_combat as base
importlib.reload(base)  # An editor that stays open would keep the values from before an edit.
import breath_scale
importlib.reload(breath_scale)
import turn_curve  # base has just loaded it again.
BREATH_SCALE = breath_scale.BREATH_SCALE

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
D = base.D
FAB = '/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_'
# Output goes to this worktree's context/out/build_dragon_patterns/ (gitignored). The project folder is the worktree root.
OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), 'context', 'out', 'build_dragon_patterns',
                   'build_patterns.json')
mult = base.mult
writes_damage = base.writes_damage
shape = base.shape

# Clip copies with root motion on (glossary names). The Fab sequences are not changed. Rows in asset-provenance.md.
COPIES = {
    'RightClawAndBiteCombo_1': 'Skill2_1_Combo',
    'RightClawAndBiteCombo_2': 'Skill2_2',
    'RearingRoar': 'Skill1',
    'RearingFireballs_Start': 'Skill7_Start',
    'RearingFireballs_Loop': 'Skill7_Loop',
    'RearingFireballs_End': 'Skill7_End',
    'LineBreath_Start': 'Skill10_Start',
    'LineBreath_Loop': 'Skill10_Loop',
    'LineBreath_End': 'Skill10_End',
    'FlameSweep': 'Skill9',
}

def copy_clip(name):
    dst = D + '/Animations/AS_Dragon_' + name + '_RootMotion'
    if not EAL.does_asset_exist(dst):
        EAL.duplicate_asset(FAB + COPIES[name], dst)
    s = EAL.load_asset(dst)
    s.set_editor_property('enable_root_motion', True)
    return s

SLOT = None

def default_slot():
    global SLOT
    if SLOT is None:
        SLOT = EAL.load_asset(D + '/Montages/AM_Dragon_Walk').get_editor_property('slot_anim_tracks')[0].get_editor_property('slot_name')
    return SLOT

def segment_montage(name, segments):
    # segments: [(section name, sequence, play rate)]. One segment per entry, laid down in order. Returns the montage and the
    # montage-time start of each entry. Sections and their links are set by set_sections(), which also refreshes the stored
    # length; every montage built here calls it.
    dst = D + '/Montages/' + name
    if EAL.does_asset_exist(dst):
        m = EAL.load_asset(dst)
    else:
        f = unreal.AnimMontageFactory()
        f.set_editor_property('source_animation', segments[0][1])
        f.set_editor_property('target_skeleton', segments[0][1].get_editor_property('skeleton'))
        m = AT.create_asset(name, D + '/Montages', unreal.AnimMontage, f)
    tracks = m.get_editor_property('slot_anim_tracks')
    track = tracks[0]
    track.set_editor_property('slot_name', default_slot())
    anim_track = track.get_editor_property('anim_track')
    segs, starts, t = [], [], 0.0
    for _, seq, rate in segments:
        g = unreal.AnimSegment()
        g.import_text('(AnimReference="%s",StartPos=%f,AnimStartTime=0.0,AnimEndTime=%f,AnimPlayRate=%f,LoopingCount=1)' % (seq.get_path_name(), t, seq.get_play_length(), rate))
        segs.append(g)
        starts.append(t)
        t += seq.get_play_length() / rate
    anim_track.set_editor_property('anim_segments', segs)
    track.set_editor_property('anim_track', anim_track)
    tracks[0] = track
    m.set_editor_property('slot_anim_tracks', tracks)
    return m, starts, t

def set_sections(m, names, starts, nexts):
    # Python does not reach UAnimMontage::CompositeSections; the editor module's authoring library sets them.
    ok = unreal.BFAnimationAuthoringLibrary.set_montage_sections(m, [unreal.Name(n) for n in names], starts, [unreal.Name(n) for n in nexts])
    if not ok:
        raise RuntimeError('set_montage_sections failed on ' + m.get_path_name())

def reset_track(m, track):
    if track in [str(n) for n in unreal.AnimationLibrary.get_animation_notify_track_names(m)]:
        unreal.AnimationLibrary.remove_animation_notify_events_by_track(m, track)
    else:
        unreal.AnimationLibrary.add_animation_notify_track(m, track)

def hit_windows(m, windows):
    cls = unreal.load_class(None, '/Script/BossFight.BFAnimNotifyState_HitWindow')
    reset_track(m, 'HitWindow')
    for start, end in windows:
        unreal.AnimationLibrary.add_animation_notify_state_event(m, 'HitWindow', start, end - start, cls)

def projectile_windows(m, windows, projectile):
    reset_track(m, 'Projectile')
    for start, end in windows:
        state = unreal.AnimationLibrary.add_animation_notify_state_event(m, 'Projectile', start, end - start, unreal.BFAnimNotifyState_BossProjectile)
        state.set_editor_property('projectile', projectile)

def projectile_shots(m, times, projectile):
    # One sphere per notify, Queued so the spawn socket is read from the frame's final pose (look-at included).
    reset_track(m, 'Projectile')
    for time in times:
        shot = unreal.AnimationLibrary.add_animation_notify_event(m, 'Projectile', time, unreal.BFAnimNotify_BossProjectile)
        shot.set_editor_property('projectile', projectile)

FOLLOW, KEEP_POINT, FOLLOW_SIDEWAYS = unreal.BFBossLookAtAim.FOLLOW_TARGET, unreal.BFBossLookAtAim.KEEP_POINT, unreal.BFBossLookAtAim.FOLLOW_SIDEWAYS

def look_at_windows(m, windows, alpha):
    # windows: [(start, end, aim, settings)]
    reset_track(m, 'LookAt')
    for start, end, aim, settings in windows:
        state = unreal.AnimationLibrary.add_animation_notify_state_event(m, 'LookAt', start, end - start, unreal.BFAnimNotifyState_BossLookAt)
        state.set_editor_property('settings', settings)
        state.set_editor_property('alpha', alpha)
        state.set_editor_property('aim', aim)

def cue_track(m, executes=(), actives=()):
    # executes: [(time, tag)] or [(time, tag, bone)] instant cues, with a bone on the floor under it; actives: [(start, end, tag)] cues kept
    # on while the notify is open.
    reset_track(m, 'Cue')
    for time, tag, *bone in executes:
        n = unreal.AnimationLibrary.add_animation_notify_event(m, 'Cue', time, unreal.BFAnimNotify_GameplayCue)
        n.set_editor_property('cue_tag', tag_of(tag))
        n.set_editor_property('floor_bone', bone[0] if bone else 'None')
    for start, end, tag in actives:
        n = unreal.AnimationLibrary.add_animation_notify_state_event(m, 'Cue', start, end - start, unreal.BFAnimNotifyState_GameplayCue)
        n.set_editor_property('cue_tag', tag_of(tag))

def tag_of(name):
    t = unreal.GameplayTag()
    t.import_text('(TagName="%s")' % name)
    return t

def hit(name, frac, grade, guard_cost=None, damage_type=None, contact=unreal.BFAttackContact.STRIKE):
    multiplier = mult(frac, damage_type)  # First, so that a caller without @writes_damage stops before the asset is made.
    h = base.data_asset(unreal.BFAttackDefinition, D + '/Data', name)
    h.set_editor_property('attack_multiplier', multiplier)
    h.set_editor_property('hit_grade', grade)
    h.set_editor_property('contact', contact)
    if guard_cost is not None:
        h.set_editor_property('guard_stamina_cost', guard_cost)
    if damage_type is not None:
        h.set_editor_property('damage_type', damage_type)
    return h

def ge_class():
    ge = unreal.load_asset('/Game/_BossFight/Shared/GE_Damage')
    return ge.generated_class() if hasattr(ge, 'generated_class') else ge

def shapes_list(shapes):
    # Shapes is EditDefaultsOnly, so Python cannot set it on a struct instance; text import can.
    lst = unreal.BFBoneSweepShapeList()
    lst.import_text('(Shapes=(%s))' % ','.join(s.export_text() for s in shapes))
    return lst

def attack(name, montage, hit_attack, shapes, aim=0.0, tracking=(0.0, 0.2), hit_tracking=0.0, follow_through=0.0, window_hits=(), window_shapes=(), link=None, tracking_start=0.0, dive='', aims=(), shockwave='', gathers_turn=False, hit_tracking_end=0.0, watch=True):
    a = base.data_asset(unreal.BFBossAttackDefinition, D + '/Data', name)
    a.set_editor_property('montage', montage)
    a.set_editor_property('hit_attack', hit_attack)
    a.set_editor_property('window_hit_attacks', list(window_hits))
    a.set_editor_property('shapes', shapes)
    a.set_editor_property('window_shapes', [shapes_list(s) for s in window_shapes])
    a.set_editor_property('aim_yaw_degrees', aim)
    a.set_editor_property('tracking_rate', tracking[0])
    a.set_editor_property('facing_lock_lead', tracking[1])
    a.set_editor_property('hit_tracking_rate', hit_tracking)
    a.set_editor_property('tracking_start', tracking_start)
    a.set_editor_property('hit_tracking_end', hit_tracking_end)
    if gathers_turn:
        turn_curve.set_turn_curve(a)
    else:
        a.set_editor_property('tracking_curve', unreal.RuntimeFloatCurve())
    # The fields of Dive, Aims and Shockwave are EditDefaultsOnly, as the shapes' are.
    way = unreal.BFBossDive()
    way.import_text('(%s)' % dive)
    a.set_editor_property('dive', way)
    strikes = [unreal.BFBossAim() for _ in aims]
    for strike, text in zip(strikes, aims):
        strike.import_text('(%s)' % text)
    a.set_editor_property('aims', strikes)
    wave = unreal.BFShockwave()
    wave.import_text('(%s)' % shockwave)
    a.set_editor_property('shockwave', wave)
    a.set_editor_property('follow_through_end', follow_through)
    a.set_editor_property('watch_after_follow_through', watch)
    a.set_editor_property('damage_effect', ge_class())
    frm, to, chance = link if link else ('None', 'None', 0.0)
    a.set_editor_property('optional_link_from', frm)
    a.set_editor_property('optional_link_to', to)
    a.set_editor_property('optional_link_chance', chance)
    return a

# Forepaw shapes of the claw: a forearm capsule and a large forepaw sphere, tuned by the user in the hit shape artifact
# (2026-12-17). RightClawSwipe uses the same shapes (build_dragon_combat.py).
def claw_shapes(paw):
    return [('Lowerarm_' + paw, 115.0, 'Carpals_' + paw), ('MetaCarpals_' + paw, 200.0)]

CLAW_SHAPES = claw_shapes('r')

# --- RightClawAndBiteCombo. Skill2_1_Combo then Skill2_2 in one montage, both at 1.0.
# Windows from part speeds:
#   claw: the right forepaw comes down from 1.18 s and sweeps the front at 950-1,130 cm from the root, under 250 cm high,
#   1.33-1.50 s (Hand_r 4,400-12,500 cm/s). It stops at 1.52 s. Window 1.30-1.52 s.
#   bite: Skill2_2 0.67-0.87 s (the mouth passes 1,270-1,700 cm ahead under 180 cm). Montage 2.67-2.87 s.
#   follow-through: the head stays put after the bite (Head under 600 cm/s) to Skill2_2 1.10 s, montage 3.10 s.
# The tail swing at the end is not a hit.
COMBO_WINDOWS = [(1.30, 1.52), (2.67, 2.87)]
COMBO_FOLLOW_THROUGH = 3.10
# Bite shapes: a neck-to-head capsule and a large jaw sphere, tuned by the user in the hit shape artifact (2026-12-17). The
# capsule starts at Neck_02 so a still player inside the claw's band (900-1300 cm) is bitten too.
BITE_SHAPES = [('Neck_02', 150.0, 'Head'), ('Jaw', 250.0)]
# The bite lands 0-20 degrees left of the facing, so the dragon faces 8 degrees right of the target (negative aim). It keeps
# turning toward the target through the hit windows, so the bite aims again after the claw (user, 2026-12-17). It slows down when the bite
# is over and stands still by the end of the follow-through (user, 2026-12-27).
COMBO_AIM = -8.0
COMBO_HIT_TRACKING = 30.0
# Damage and grade. Guard Stamina costs are the implementation's first values: the claw part is
# lighter than the single claw (35), the bite heavier. The claw cuts, the bite strikes.
COMBO_HITS = [('DA_Dragon_RightClawAndBiteComboHit', 0.12, unreal.BFHitGrade.STAGGER, 30.0, unreal.BFAttackContact.SLASH),
              ('DA_Dragon_RightClawAndBiteComboHit2', 0.22, unreal.BFHitGrade.SMALL_BLOW, 45.0, unreal.BFAttackContact.STRIKE)]

@writes_damage
def combo():
    claw_seq = copy_clip('RightClawAndBiteCombo_1')
    bite_seq = copy_clip('RightClawAndBiteCombo_2')
    m, starts, length = segment_montage('AM_Dragon_RightClawAndBiteCombo', [('Claw', claw_seq, 1.0), ('Bite', bite_seq, 1.0)])
    set_sections(m, ['Claw', 'Bite'], starts, ['Bite', 'None'])
    hit_windows(m, COMBO_WINDOWS)
    hits = [hit(n, f, g, c, contact=k) for n, f, g, c, k in COMBO_HITS]
    claw_shapes = [shape(*s) for s in CLAW_SHAPES]
    a = attack('DA_Dragon_Attack_RightClawAndBiteCombo', m, hits[0], claw_shapes, aim=COMBO_AIM, tracking=(30.0, 0.2),
               hit_tracking=COMBO_HIT_TRACKING, hit_tracking_end=COMBO_FOLLOW_THROUGH, gathers_turn=True, follow_through=COMBO_FOLLOW_THROUGH,
               window_hits=hits, window_shapes=[claw_shapes, [shape(*s) for s in BITE_SHAPES]])
    return {'montage': m.get_path_name(), 'starts': starts, 'length': length, 'attack': a.get_path_name()}

# --- RightClawSlam and LeftClawSlam (Q-077 for the second strike). build_dragon_combat.py makes the clips and the right montage.
# The left clip is the right one mirrored on the same beat, so both have the same times. Part speeds (editor, 2026-12-25), 24 frames a second:
#   first strike: the forepaw drops from 1,221 cm high at 1.73 s to the ground at frame 45, 900-960 cm ahead and 7-8 degrees to its own side.
#   second strike: the paw stays on the ground to 2.6 s, rises 143 cm by 3.38 s and is down again on the same place at frame 83.
# The aim turns the dragon to the other side of the target by the angle at which the paw lands.
# The cues read the paw of the tick before, and the paw still comes in fast at frame 45. So the first cue is one tick of 60 fps after the
# landing. A later one would start the sound more than 0.05 s after it (Q-083).
SLAM_CUE_TIMES = (45.4 / 24.0, 83 / 24.0)
SLAM_WINDOWS = [(1.72, 1.95), (3.44, 3.54)]
SLAM_FOLLOW_THROUGH = 3.75
SLAM_SIDES = {'Right': {'paw': 'r', 'clip': 'AS_Dragon_RightClawSlam_RootMotion', 'aim': 7.0},
              'Left': {'paw': 'l', 'clip': 'AS_Dragon_LeftClawSlam', 'aim': -7.0}}
# (name after DA_Dragon_<side>ClawSlam, share of the player's max HP, grade, guard Stamina cost). The second strike has the values of the
# landing after RearingFireballs (LAND_HIT).
SLAM_HITS = [('Hit', 0.30, unreal.BFHitGrade.LARGE_BLOW, 50.0), ('Hit2', 0.08, unreal.BFHitGrade.STAGGER, 25.0)]
# The second strike hits the ground around the paw: a sphere on the bone that also holds the paw's sphere of the first strike.
SLAM_PRESS_RADIUS = 300.0
SLAM_PAW = 'MetaCarpals'
# The dust of the strikes and their sounds are put into the cues in build_dragon_slam_fx.py.
SLAM_CUES = ('GameplayCue.Dragon.ClawSlam', 'GameplayCue.Dragon.ClawSlamPress')

def claw_slam(side):
    v = SLAM_SIDES[side]
    name = side + 'ClawSlam'
    m = base.montage(EAL.load_asset(D + '/Animations/' + v['clip']), 'AM_Dragon_' + name)
    right = EAL.load_asset(D + '/Montages/AM_Dragon_RightClawSlam')
    if m != right:
        for k in ('blend_in', 'blend_out', 'blend_out_trigger_time', 'enable_auto_blend_out'):
            m.set_editor_property(k, right.get_editor_property(k))
    hit_windows(m, SLAM_WINDOWS)
    paw = SLAM_PAW + '_' + v['paw']
    cue_track(m, executes=[(time, tag, paw) for time, tag in zip(SLAM_CUE_TIMES, SLAM_CUES)])
    hits = [hit('DA_Dragon_%s%s' % (name, suffix), f, g, c) for suffix, f, g, c in SLAM_HITS]
    claw = [shape(*s) for s in claw_shapes(v['paw'])]
    a = attack('DA_Dragon_Attack_' + name, m, hits[0], claw, aim=v['aim'], tracking=(30.0, 0.2), gathers_turn=True, follow_through=SLAM_FOLLOW_THROUGH,
               window_hits=hits, window_shapes=[claw, [shape(paw, SLAM_PRESS_RADIUS)]])
    return {'montage': m.get_path_name(), 'attack': a.get_path_name()}

@writes_damage
def slam():
    return {side: claw_slam(side) for side in SLAM_SIDES}

SLAM_PATHS = [folder % side for side in SLAM_SIDES for folder in ('/Montages/AM_Dragon_%sClawSlam', '/Data/DA_Dragon_%sClawSlamHit', '/Data/DA_Dragon_%sClawSlamHit2', '/Data/DA_Dragon_Attack_%sClawSlam')]

def save_slam():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in SLAM_PATHS}

CUES = D + '/Cues'

def cue_notify(name, parent, tag, setup=None):
    # A data-only GameplayCue notify blueprint (Burst or Looping) for tag. setup(cdo) fills its effects.
    path = CUES + '/' + name
    if EAL.does_asset_exist(path):
        bp = EAL.load_asset(path)
    else:
        f = unreal.BlueprintFactory()
        f.set_editor_property('parent_class', parent)
        bp = AT.create_asset(name, CUES, unreal.Blueprint, f)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('gameplay_cue_tag', tag_of(tag))
    if setup:
        setup(cdo)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return bp

# --- Roar. RearingRoar (Skill1) at 1.25. Part speeds: the dragon crouches to
# 0.9 s, the head shoots up 1.0-1.5 s (to 1,561 cm high, 4,300-5,100 cm/s at 1.2-1.3 s) and stays high, roaring, to 3.4 s.
# The forepaws land at 3.7-3.9 s; that landing is not a hit. The roar starts at Skill1 1.2 s, montage 0.96 s.
# Shockwave window: Skill1 1.2-1.5 s, montage 0.96-1.20 s. Follow-through: the head settles high by Skill1 2.0 s, montage 1.60 s.
ROAR_RATE = 1.25
ROAR_WINDOW = (0.96, 1.20)
ROAR_CUE_TIME = 0.96
ROAR_FOLLOW_THROUGH = 1.60  # The clip is still roaring here, so the head does not watch the player (Q-136).
ROAR_RADIUS = 1500.0  # a sphere on Root at ground height
ROAR_HIT = ('DA_Dragon_RoarHit', 0.10, unreal.BFHitGrade.LARGE_BLOW, 80.0)

@writes_damage
def roar():
    seq = copy_clip('RearingRoar')
    m, starts, length = segment_montage('AM_Dragon_Roar', [('Roar', seq, ROAR_RATE)])
    set_sections(m, ['Default'], [0.0], ['None'])
    hit_windows(m, [ROAR_WINDOW])
    cue_track(m, executes=[(ROAR_CUE_TIME, 'GameplayCue.Dragon.Roar')])
    n, f, g, c = ROAR_HIT
    h = hit(n, f, g, c)
    a = attack('DA_Dragon_Attack_Roar', m, h, [shape('Root', ROAR_RADIUS)], follow_through=ROAR_FOLLOW_THROUGH, watch=False)
    # Its effects: build_dragon_roar_blast_fx.py.
    cue_notify('GC_Dragon_Roar', unreal.GameplayCueNotify_Burst, 'GameplayCue.Dragon.Roar')
    return {'montage': m.get_path_name(), 'length': length, 'attack': a.get_path_name()}

def projectile(name, **values):
    p = base.data_asset(unreal.BFBossProjectileDefinition, D + '/Data', name)
    for k, v in values.items():
        p.set_editor_property(k, v)
    return p

# Snout tip in the Head bone's space (Skill10_Loop: the nostril midpoint holds (269, -31, 1) from Head
# in every frame). The fireballs leave from here.
MOUTH_OFFSET = unreal.Vector(269.0, -31.0, 0.0)

# --- BreathMuzzle. A socket of the dragon's skeleton on the Head
# bone, inside the almost shut mouth of the breath's Fab clip. LineBreath aims its X axis at the target through the wind-up; the flames
# of LineBreath and FlameSweep leave from the throat (BREATH_ORIGIN, SWEEP_ORIGIN). This script adds it only when the skeleton has none:
# the user places it by hand in the skeleton editor.
# First values, in Head's space (Nose_l keeps one transform from Head in every frame of every clip):
#   rotation: X along the flame axis the breath had on Nose_l (the level snout pitched 3 degrees down in Skill10_Loop), Z toward
#   the component's up in that pose.
#   location: 215 cm along Head's X (forward), 15 cm along its Y (down), on the middle plane. In AS_Dragon_LineBreath_Loop_RootMotion
#   (0.0 s and 0.8 s) the tongue tip Tongue_03 is at X 184-190, Y 27-56 and the nostrils Nose_l, Nose_r at X 269, Y -31: the socket
#   is ahead of the tongue, behind the front teeth, between the jaws.
SKELETON = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon_Skeleton'
MUZZLE = 'BreathMuzzle'
MUZZLE_BONE = 'Head'
MUZZLE_X = unreal.Vector(0.998, -0.063, -0.004)
MUZZLE_Z = unreal.Vector(-0.113, -0.978, 0.153)
MUZZLE_LOCATION = unreal.Vector(215.0, 15.0, 0.0)

def muzzle():
    skeleton = EAL.load_asset(SKELETON)
    added = unreal.BFAnimationAuthoringLibrary.add_skeleton_socket_if_missing(skeleton, MUZZLE, MUZZLE_BONE, MUZZLE_LOCATION,
                                                                              unreal.MathLibrary.make_rot_from_xz(MUZZLE_X, MUZZLE_Z))
    return 'added' if added else 'present'

# --- RearingFireballs (direct shot 2026-12-17). Skill7_Start at 1.3, then Skill7_Loop three times, then Skill7_End.
# Sections Start, Loop1, Loop2, Loop3, End run in order: three fireballs. The optional link from Loop2 to End, chance 0.5, cuts
# it to two. Each Loop section has its own shot notify.
# Launch time in Skill7_Loop: the head rises 0.1-0.85 s and snaps down 0.85-1.08 s
# (Head 6,800-12,900 cm/s at 0.90-1.00 s), then settles 650-680 cm high, 626 cm ahead of the root. The lobbed fireball left at
# 0.95 s, the fastest frame. The direct shot leaves at 1.08 s, where the snap ends: at 0.95 s the head was still 640 cm above
# where it stops, and from the side the ball left before the throw ended (user, 2026-12-17).
# Landing forepaws: Skill7_End 2.13-2.35 s, the right forepaw comes down 4,000-4,400 cm/s at 2.20-2.25 s to (-356, 707) at 2.35 s;
# the left one lands at (447, 214) by 2.15 s (P1). Follow-through: the head settles by Skill7_End 2.60 s.
# Landing shock wave (Q-034): the forepaws come down 58 degrees left and 24 degrees right of the facing, and the dragon turns until
# the player is between them, so the paws alone miss. A capsule lies on the floor between the paws, and one short window as the right
# forepaw lands sweeps it with the paws, so a landing hits once.
# 2026-12-17 (user): the fireballs fly straight at the target instead of lobbing to its feet, a ball a little larger than the
# head, and the neck aims the head at the target while the dragon fires. The Head body is a 271 cm capsule of radius 32 and the
# Jaw one of radius 58 (dragon_bodies.json), so a ball of radius 100 cm reads a little larger than the head.
# At the shot the Head bone is about 680 cm high and 626 cm ahead of the root (Skill7_Loop 1.08 s); while it rises it is up to
# 1,800 cm high. Seen from the shot, a target 1,500 cm from the root is about 35 degrees down; the look-at follows the target
# down to 55 degrees through the loop. The near end of the pattern's range (build_dragon_statetree.py) keeps the rising head
# inside that limit.
FIRE_START_RATE = 1.3
FIRE_LAUNCH = 1.08
FIRE_LAND_WINDOW = (2.32, 2.40)
# The body stops turning here, 0.2 s before the first forepaw lands.
FIRE_LAND_FACING_LOCK = 1.90
FIRE_LAND_CUE = (2.30, 2.80)
FIRE_FOLLOW_THROUGH = 2.60
FIRE_RADIUS = 100.0
FIRE_SPEED = 3000.0
FIRE_RANGE = 3500.0
# The ball leaves along the line FIRE_MOUTH's lean picks between the upper jaw (Head to the nostrils) and the lower jaw (Jaw), and turns
# at most FIRE_AIM_CONE toward the target. The look-at aims that same line, so a target the neck cannot reach is missed
# instead of hit with a kink at the mouth (user, 2026-12-17: "the ball leaves at an obtuse angle to the head", and a sketch of the
# line between the jaws).
FIRE_AIM_CONE = 3.0
# Both the look-at and the ball aim 40 cm above the target's capsule centre, at the chest (about 130 cm up), so the ball's
# radius of 100 clears the floor until it reaches the target. With the mouth's middle line 2.5 to 5.5 degrees off and the centre
# as the aim, the ball touched down 4.1 to 4.7 m short at 3000 cm; 100 cm up then read as a shot at the head (user, 2026-12-17).
FIRE_TARGET_OFFSET = (0.0, 0.0, 40.0)
FIRE_EXPLOSION_RADIUS = 250.0
# The look-at holds from the first loop to the end of the last one. Alpha 1: the head points at the target when the ball leaves.
FIRE_LOOK_AT_ALPHA = 1.0
FIRE_TRACKING = 15.0
FIRE_LOOK_AT = {'yaw_limit': 45.0, 'pitch_up_limit': 50.0, 'pitch_down_limit': 55.0, 'follow_speed': 200.0, 'alpha_blend': 0.3, 'alpha_blend_out': 0.8,
                'pivot': 'Head', 'target_offset': FIRE_TARGET_OFFSET, 'aim_distance': 3000.0, 'shares': [0.15, 0.25, 0.25, 0.35]}
# The mouth's bones: Head is the upper jaw, the nostrils its tip, Jaw the lower jaw.
# Lean 1: the lower jaw's line ends on the target, and the ball leaves along it (user, 2026-12-17: the middle line still read as
# leaving from the nostrils; "raise the head until the cyan line lies on the magenta one").
FIRE_MOUTH = {'upper_jaw_bone': 'Head', 'upper_tip_bones': ['Nose_l', 'Nose_r'], 'lower_jaw_bone': 'Jaw', 'lean': 1.0}
# The ball's centre sits this far out along the lower jaw from the Jaw bone, between the teeth.
FIRE_JAW_REACH = 150.0

def set_mouth(asset):
    # Edited on the asset's own struct, like the look-at limits: a free-standing struct counts as an instance and refuses the edit.
    m = asset.get_editor_property('mouth')
    for k, v in FIRE_MOUTH.items():
        m.set_editor_property(k, v)
    asset.set_editor_property('mouth', m)
# Explosion: 0.15 fire, SmallBlow. Landing forepaws: 0.08, Stagger. Guard Stamina costs are the implementation's first values.
FIRE_HIT = ('DA_Dragon_RearingFireballsExplosionHit', 0.15, unreal.BFHitGrade.SMALL_BLOW, 40.0)
LAND_HIT = ('DA_Dragon_RearingFireballsLandingHit', 0.08, unreal.BFHitGrade.STAGGER, 25.0)
# The claws reach 200 cm past the MetaCarpals bones, so the paw spheres are that big less the player's edge.
LAND_SHAPES = [('hand_r', 60.0, 'middle_01_r'), ('metacarpals_r', 180.0), ('hand_l', 60.0, 'middle_01_l'), ('metacarpals_l', 180.0)]
# The shock wave's capsule, on Root (forward is +Y, left is +X). A player in front is hit from 0.4 to 10.9 m, as with a 5 m sphere. The
# sphere alone misses a player 9 m away and 45 degrees to the side by 1.7 m, so the capsule is LAND_WAVE_HALF_LENGTH longer to each side.
LAND_WAVE_AHEAD = 560.0
LAND_WAVE_RADIUS = 500.0
LAND_WAVE_HALF_LENGTH = 150.0
LAND_WAVE_SHAPE = ('Root', LAND_WAVE_RADIUS, 'Root', (LAND_WAVE_HALF_LENGTH, LAND_WAVE_AHEAD, 0.0), (-LAND_WAVE_HALF_LENGTH, LAND_WAVE_AHEAD, 0.0))
LAND_WAVE_CUE = 'GameplayCue.Dragon.RearingFireballsLanding'

def snout_in_head():
    """The snout, Head to the midpoint of the nostrils in the reference pose, in the Head bone's space. The nostrils keep one
    transform from Head in every clip, so the vector holds in every frame."""
    ext = unreal.AnimPoseExtensions
    pose = ext.get_reference_pose(EAL.load_asset(SKELETON))
    world = unreal.AnimPoseSpaces.WORLD
    head = ext.get_bone_pose(pose, 'Head', world)
    nose = (ext.get_bone_pose(pose, 'Nose_l', world).translation + ext.get_bone_pose(pose, 'Nose_r', world).translation) * 0.5
    return head.rotation.unrotate_vector((nose - head.translation).normal())

def lower_jaw_axis():
    """The upper jaw's direction (Head to the nostrils) in the reference pose, in the Jaw bone's space: the line the lower jaw runs
    along, since it lies along the upper jaw when the mouth is shut."""
    ext = unreal.AnimPoseExtensions
    world = unreal.AnimPoseSpaces.WORLD
    ref = ext.get_reference_pose(unreal.load_asset(SKELETON))
    head = ext.get_bone_pose(ref, FIRE_MOUTH['upper_jaw_bone'], world)
    tips = [ext.get_bone_pose(ref, b, world).translation for b in FIRE_MOUTH['upper_tip_bones']]
    tip = tips[0]
    for t in tips[1:]:
        tip = tip + t
    tip = tip * (1.0 / len(tips))
    jaw = ext.get_bone_pose(ref, FIRE_MOUTH['lower_jaw_bone'], world)
    return jaw.rotation.unrotate_vector((tip - head.translation).normal())

def jaw_opening_at(anim, time):
    """The lower jaw's turn from the reference pose, in the upper jaw bone's space, in anim at time."""
    ext = unreal.AnimPoseExtensions
    up, low = FIRE_MOUTH['upper_jaw_bone'], FIRE_MOUTH['lower_jaw_bone']
    world = unreal.AnimPoseSpaces.WORLD
    ref = ext.get_reference_pose(anim.get_editor_property('skeleton'))
    pose = ext.get_anim_pose_at_time(anim, time, unreal.AnimPoseEvaluationOptions())
    def in_upper(p):
        return ext.get_bone_pose(p, up, world).rotation.inversed() * ext.get_bone_pose(p, low, world).rotation
    return (in_upper(pose) * in_upper(ref).inversed()).rotator()

def look_at_settings(name, v, mouth_origin, mouth_opening):
    s = base.data_asset(unreal.BFBossLookAtSettings, D + '/Data', name)
    limits = s.get_editor_property('limits')
    limits.set_editor_property('yaw_limit_degrees', v['yaw_limit'])
    limits.set_editor_property('pitch_up_limit_degrees', v['pitch_up_limit'])
    limits.set_editor_property('pitch_down_limit_degrees', v['pitch_down_limit'])
    limits.set_editor_property('beyond_limit', unreal.BFBossLookAtBeyondLimit.HOLD_AT_LIMIT)
    s.set_editor_property('limits', limits)
    nearest = s.get_editor_property('nearest')
    nearest.set_editor_property('pitch_distance', v.get('nearest_pitch', 0.0))
    nearest.set_editor_property('yaw_distance', v.get('nearest_yaw', 0.0))
    s.set_editor_property('nearest', nearest)
    s.set_editor_property('follow_speed_degrees_per_second', v['follow_speed'])
    s.set_editor_property('follow_ease_seconds', v.get('follow_ease', 0.0))
    s.set_editor_property('alpha_blend_seconds', v['alpha_blend'])
    s.set_editor_property('alpha_blend_out_seconds', v.get('alpha_blend_out', 0.0))
    s.set_editor_property('pivot_bone', v['pivot'])
    s.set_editor_property('target_offset', unreal.Vector(*v['target_offset']))
    s.set_editor_property('aim_distance', v['aim_distance'])
    s.set_editor_property('chain_shares', v['shares'])
    s.set_editor_property('neck_lift_degrees', v.get('neck_lift', 0.0))
    set_mouth(s)
    s.set_editor_property('mouth_origin', mouth_origin)
    s.set_editor_property('mouth_opening', mouth_opening)
    return s

def fireball_look_at(loop):
    # The head holds the opening of the shot frame, so the jaw's snap brings the mouth's line onto the target instead of the
    # head swinging after it.
    return look_at_settings('DA_Dragon_LookAt_Fireball', FIRE_LOOK_AT, FIRE_MOUTH['lower_jaw_bone'], jaw_opening_at(loop, FIRE_LAUNCH))

@writes_damage
def fireballs():
    start = copy_clip('RearingFireballs_Start')
    loop = copy_clip('RearingFireballs_Loop')
    end = copy_clip('RearingFireballs_End')
    names = ['Start', 'Loop1', 'Loop2', 'Loop3', 'End']
    m, starts, length = segment_montage('AM_Dragon_RearingFireballs', [('Start', start, FIRE_START_RATE), ('Loop1', loop, 1.0),
                                                                        ('Loop2', loop, 1.0), ('Loop3', loop, 1.0), ('End', end, 1.0)])
    set_sections(m, names, starts, ['Loop1', 'Loop2', 'Loop3', 'End', 'None'])
    n, f, g, c = FIRE_HIT
    explosion = hit(n, f, g, c, unreal.BFDamageType.FIRE)
    jaw_axis = lower_jaw_axis()
    proj = projectile('DA_Dragon_Projectile_Fireball', path=unreal.BFBossProjectilePath.STRAIGHT, spawn_bone=FIRE_MOUTH['lower_jaw_bone'],
                      spawn_offset=jaw_axis * FIRE_JAW_REACH, spawn_direction=jaw_axis, level_direction=False,
                      aim_at_target=True, max_aim_angle_degrees=FIRE_AIM_CONE, target_offset=unreal.Vector(*FIRE_TARGET_OFFSET),
                      speed=FIRE_SPEED, start_radius=FIRE_RADIUS, end_radius=FIRE_RADIUS, range=FIRE_RANGE, explode_on_impact=True,
                      flight_radius=FIRE_RADIUS, explosion_radius=FIRE_EXPLOSION_RADIUS, explosion_seconds=0.3,
                      min_hit_interval=0.75, hit_attack=explosion, damage_effect=ge_class(),
                      launch_cue=tag_of('GameplayCue.Dragon.FireballLaunch'), flight_cue=tag_of('GameplayCue.Dragon.Fireball'), explosion_cue=tag_of('GameplayCue.Dragon.FireballExplosion'))
    set_mouth(proj)
    projectile_shots(m, [starts[i] + FIRE_LAUNCH for i in (1, 2, 3)], proj)
    look_at_windows(m, [(starts[1], starts[4], FOLLOW, fireball_look_at(loop))], FIRE_LOOK_AT_ALPHA)
    hit_windows(m, [(starts[4] + FIRE_LAND_WINDOW[0], starts[4] + FIRE_LAND_WINDOW[1])])
    cue_track(m, actives=[(starts[4] + FIRE_LAND_CUE[0], starts[4] + FIRE_LAND_CUE[1], LAND_WAVE_CUE)])
    n, f, g, c = LAND_HIT
    land = hit(n, f, g, c)
    # The body turns slowly toward the target through the shots; the neck covers the rest up to the look-at's yaw limit. At 15 deg/s
    # the planted hind feet slide less and the head visibly leads; a player sprinting round at 1000 cm gets past the neck's limit
    # in about 5 s (user picked 15 from 30/15/10, 2026-12-18).
    a = attack('DA_Dragon_Attack_RearingFireballs', m, land, [shape(*s) for s in LAND_SHAPES + [LAND_WAVE_SHAPE]],
               tracking=(FIRE_TRACKING, FIRE_LAND_WINDOW[0] - FIRE_LAND_FACING_LOCK), gathers_turn=True,
               follow_through=starts[4] + FIRE_FOLLOW_THROUGH, link=('Loop2', 'End', 0.5))
    return {'montage': m.get_path_name(), 'starts': starts, 'length': length, 'attack': a.get_path_name(), 'projectile': proj.get_path_name()}

# --- LineBreath. Skill10_Start, Skill10_Loop twice (3.17 s), Skill10_End, all at 1.0. No sections: the
# montage plays straight through. The head settles at Skill10_Start 3.0 s and holds the mouth 1,227-1,251 cm ahead, 235-290 cm
# high through both loops; it rises for the roar from Skill10_End 0.4 s. Breath: from the first loop's start to the second
# loop's end. Follow-through: Skill10_End 0.40 s.
# Spheres: one per 0.1 s, radius LINE_BREATH_START_RADIUS -> 180 * BREATH_SCALE over the range (Q-099, Q-121). BREATH_SPEED, cm/s, is the flame's: seen from
# the side, a player at 20 m and at 30 m is hit 0.04 s after the fire touches him. At 2,500 it was 0.15 s (PIE, Q-099). They leave from BREATH_ORIGIN along the flame's own axis, not levelled, so the hit follows the flame through the head's bob. Levelled spheres from the Head bone left at mouth height (235-290 cm) and only grazed a standing
# player's head when the head bobbed down, once per loop.
# Aim (Q-033): the neck aims the flame's axis at the target through the wind-up. The body stops turning 0.2 s before
# the flame, the neck stops following BREATH_AIM_LEAD before it. From the first flame to the last the body stands still and the head goes after
# the target from side to side at the speed of BREATH_FOLLOW_LOOK_AT: who keeps running sideways gets out of the fire, who walks (Q-099) or stops
# does not (Q-121). Up and down the head stays where it aimed before the flame, and it never aims lower than at BREATH_NEAREST_PITCH, so the fire
# always goes far and passes over whoever is under the head (Q-126).
BREATH_SPEED = 4000.0
BREATH_FOLLOW_THROUGH_END = 0.40  # The dragon roars at the sky after this, so the head does not watch the player (Q-136).
BREATH_HIT = ('DA_Dragon_LineBreathHit', 0.07, unreal.BFHitGrade.STAGGER, 20.0)
# User.Lifetime sets where the dense flame ends. The spheres stop 2,680 cm from where the flame leaves (BREATH_RANGE + BREATH_SETBACK);
# at 1.1 the dense flame ends at about 2,670 cm. Seen from above, level flight (2026-12-23): 2,470 cm (1.0), 2,620 cm (1.05),
# 2,670 cm (1.1), 2,720 cm (1.12), 2,860 cm (1.2).
BREATH_FLAME_LIFETIME = 1.1

BREATH_LOOK_AT_ALPHA = 1.0
# The neck stops following this long before the flame and keeps the place the target had. It was set so that walking sideways (150 cm/s) got
# out of the flame of BREATH_SCALE 1 (q033b, 2026-12-23). From the wider flame only running (430 cm/s) does.
BREATH_AIM_LEAD = 0.7
# The breath is for players at 17 m or more. A nearer one is aimed at up and down as if he stood at 17 m.
BREATH_NEAREST_PITCH = 1700.0
# While a player stood 14 m away or nearer, the mouth of the wind-up came over him, and the head turned from side to side in every frame. With
# 200 and 300 cm the head still turned at up to 15 and 10 degrees a second at the first flame, with 400 it stays at the follow speed. A player at
# 17 m is farther ahead of the mouth than this, so his aim does not change (Q-126).
BREATH_NEAREST_YAW = 400.0
# The clip's pose is so low that the barbs of its chin already go 47 cm into the floor before the flame. Aiming down at the player
# with much of the neck pushes them deeper: 65 cm with 30 % of the turn in the neck and the aim 40 cm above the player's middle,
# 41 cm with 15 % and 80 cm. While the flame burns the throat's fin goes 45 cm deep, 21 cm in the clip (q033b, 2026-12-23).
BREATH_LOOK_AT = {'nearest_pitch': BREATH_NEAREST_PITCH, 'nearest_yaw': BREATH_NEAREST_YAW, 'yaw_limit': 45.0, 'pitch_up_limit': 20.0, 'pitch_down_limit': 30.0, 'follow_speed': 120.0, 'alpha_blend': 0.5, 'alpha_blend_out': 0.8,
                  'pivot': 'Head', 'target_offset': (0.0, 0.0, 80.0), 'aim_distance': 3000.0, 'shares': [0.03, 0.05, 0.07, 0.85]}

def opening_to(axis):
    """The turn from the snout to axis, in the Head bone's space. As the look-at's mouth opening it puts that axis on the target."""
    return unreal.MathLibrary.quat_find_between_normals(snout_in_head(), axis).rotator()

def muzzle_axis():
    socket = EAL.load_asset('/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon').find_socket(MUZZLE)
    return socket.get_editor_property('relative_rotation').quaternion().rotate_vector(unreal.Vector(1.0, 0.0, 0.0))

# The open mouth (Q-051). The Fab clip burns with the mouth almost shut: the jaw is 56 to 75 degrees less open than FlameSweep's.
# The clip copies turn the lower jaw down by BREATH_JAW_OPEN more than the clip, on the jaw's own hinge, so the clip's jaw keeps its small
# movement. The look-at lifts the upper jaw: it puts the flame, which now leaves below the snout, on the player.
# The neck is lifted with it. A model of the pose put the open jaw's fin 11 cm into the floor without the lift (45 degrees open, player
# at 1,700 cm).
BREATH_JAW_OPEN = 45.0
BREATH_NECK_LIFT = {'Neck_01': 3.0, 'Neck_02': 3.0, 'Neck_03': 3.0}
BREATH_NECK_PARENTS = {'Neck_01': 'Spine_03', 'Neck_02': 'Neck_01', 'Neck_03': 'Neck_02'}
# Seconds from the first flame and from the last one, (start, end). The jaw is open before the flame and shuts after it, before the
# roar of LineBreath_End opens it again from 0.6 s.
BREATH_JAW_OPENS, BREATH_JAW_SHUTS = (-0.45, -0.05), (0.05, 0.5)
BREATH_NECK_RISES, BREATH_NECK_FALLS = (-0.7, -0.05), (0.0, 0.8)
# The jaw's hinge in the Head bone's space: the axis FlameSweep's jaw turns about from the reference pose.
JAW_HINGE = unreal.Vector(-0.010, 0.002, 1.0)
# The flame and the hit spheres leave from BREATH_ORIGIN, in the hollow between the palate and the root of the tongue, BREATH_FLAME_DOWN
# degrees below the Head bone's X axis. The line passes between the root of the tongue and the front teeth of the upper jaw while the jaw
# moves. The origin is 7 cm nearer the palate than FlameSweep's: this jaw is less open, and the root of the tongue is higher.
BREATH_ORIGIN = unreal.Vector(40.0, -36.0, 0.0)
BREATH_FLAME_DOWN = 27.0
BREATH_FLAME_SYSTEM = '/Game/_BossFight/Dragon/FX/NS_Dragon_LineFlame'
# The origin is this far behind BreathMuzzle, where the spheres left before. BREATH_RADIUS is the size at the muzzle and at the end.
BREATH_SETBACK = 180.0
BREATH_RADIUS, BREATH_RANGE = (60.0 * BREATH_SCALE, 180.0 * BREATH_SCALE), 2500.0
# The line breath's spheres start this wide at BREATH_ORIGIN and are as wide as the others at the end. From BREATH_RADIUS it would be 103, wider
# than the flame close to the mouth: when the head turned after a player who had stopped at 1,700 cm, he was hit up to 0.7 s before the flame
# touched him (0.4 s with 80, at most 0.02 s with 60). With 40, who walks to the left at 1,700 cm gets out (PIE, Q-121).
LINE_BREATH_START_RADIUS = 60.0
# From the moment the neck stops following, the head turns up to put the flame on the player. At 45 degrees a second it was still turning
# at the first flame when the body had turned after a running player. The yaw limit is wider than the wind-up's: on a head turned far to
# the left, the flame needs 52 degrees where the shut mouth needed 37.
BREATH_FIRE_LOOK_AT = dict(BREATH_LOOK_AT, yaw_limit=55.0, pitch_up_limit=45.0, follow_speed=60.0)
# While the flame burns the head goes after the player this slowly (Q-121). The clip's bob takes the head down 1.3 s and 2.9 s after the first
# flame. The neck therefore goes up by neck_lift within alpha_blend, which with the weight already full blends only the neck. Then the flame passes
# over a player who stands up to 12.5 m away: without the lift up to 11.75 m, with 1 degree up to 12.25 m. The lowest point of the head stays 41 cm
# or more above the floor, 19 cm without the lift (Q-126). The look-at lets go in 0.6 s, because the clip shuts the jaw close to the floor: with 0.8 s the fin went up to 92 cm into the floor,
# with 0.6 s it goes 68 (players from 1,000 to 3,500 cm who stand, run in, out and to the side, 2026-12-28).
BREATH_FOLLOW_LOOK_AT = dict(BREATH_FIRE_LOOK_AT, follow_speed=8.0, follow_ease=0.3, neck_lift=2.0, alpha_blend=1.0, alpha_blend_out=0.6)

def smooth(t, start, end):
    x = min(max((t - start) / (end - start), 0.0), 1.0)
    return x * x * (3.0 - 2.0 * x)

def open_mouth(part, jaw_weight, neck_weight):
    """Writes the jaw's and the neck's keys of one LineBreath clip copy, from the Fab clip's keys. The weights take clip seconds."""
    ext = unreal.AnimPoseExtensions
    local, world = unreal.AnimPoseSpaces.LOCAL, unreal.AnimPoseSpaces.WORLD
    source = EAL.load_asset(FAB + COPIES[part])
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property('evaluation_type', unreal.AnimDataEvalType.SOURCE)
    lib = unreal.MathLibrary
    keys = {bone: ([], [], []) for bone in ['Jaw'] + list(BREATH_NECK_LIFT)}
    count = unreal.AnimationLibrary.get_num_keys(source)
    length = source.get_play_length()
    for frame in range(count):
        t = length * frame / (count - 1)
        pose = ext.get_anim_pose_at_frame(source, frame, options)
        turns = {'Jaw': (JAW_HINGE, BREATH_JAW_OPEN * jaw_weight(t))}
        for bone, degrees in BREATH_NECK_LIFT.items():
            # Up is about the component's X axis, taken into the parent's space. Lifting the bones below turns the parent about the same axis.
            parent = ext.get_bone_pose(pose, BREATH_NECK_PARENTS[bone], world).rotation
            turns[bone] = (parent.unrotate_vector(unreal.Vector(1.0, 0.0, 0.0)), degrees * neck_weight(t))
        for bone, (axis, degrees) in turns.items():
            key = ext.get_bone_pose(pose, bone, local)
            positions, rotations, scales = keys[bone]
            positions.append(key.translation)
            rotations.append(lib.rotator_from_axis_and_angle(axis, degrees).quaternion() * key.rotation)
            scales.append(key.scale3d)
    copy = copy_clip(part)
    controller = copy.get_editor_property('controller')
    controller.open_bracket(unreal.Text('Open the mouth'), False)
    try:
        for bone, (positions, rotations, scales) in keys.items():
            if not controller.set_bone_track_keys(bone, positions, rotations, scales, False):
                raise RuntimeError('no keys set on %s of %s' % (bone, part))
    finally:
        controller.close_bracket(False)
    return copy

@writes_damage
def breath():
    windup = EAL.load_asset(FAB + COPIES['LineBreath_Start']).get_play_length()
    start = open_mouth('LineBreath_Start', lambda t: smooth(t - windup, *BREATH_JAW_OPENS), lambda t: smooth(t - windup, *BREATH_NECK_RISES))
    loop = open_mouth('LineBreath_Loop', lambda t: 1.0, lambda t: 1.0)
    end = open_mouth('LineBreath_End', lambda t: 1.0 - smooth(t, *BREATH_JAW_SHUTS), lambda t: 1.0 - smooth(t, *BREATH_NECK_FALLS))
    m, starts, length = segment_montage('AM_Dragon_LineBreath', [('Start', start, 1.0), ('Loop1', loop, 1.0), ('Loop2', loop, 1.0), ('End', end, 1.0)])
    set_sections(m, ['Default'], [0.0], ['None'])
    n, f, g, c = BREATH_HIT
    h = hit(n, f, g, c, unreal.BFDamageType.FIRE)
    down = math.radians(BREATH_FLAME_DOWN)
    direction = unreal.Vector(math.cos(down), math.sin(down), 0.0)
    proj = projectile('DA_Dragon_Projectile_Breath', path=unreal.BFBossProjectilePath.STRAIGHT, spawn_bone=MUZZLE_BONE, spawn_offset=BREATH_ORIGIN,
                      spawn_direction=direction, level_direction=False, emit_interval=0.1, speed=BREATH_SPEED,
                      start_radius=LINE_BREATH_START_RADIUS, end_radius=BREATH_RADIUS[1], range=BREATH_RANGE + BREATH_SETBACK,
                      min_hit_interval=0.75, hit_attack=h, damage_effect=ge_class())
    emit = (starts[1], starts[3])
    reset_track(m, 'HitWindow')
    projectile_windows(m, [emit], proj)
    kept = emit[0] - BREATH_AIM_LEAD
    # The aim turns about the Head bone. The flame leaves above that line and stays parallel to it, so the target moves down by the gap.
    gap = BREATH_ORIGIN.x * direction.y - BREATH_ORIGIN.y * direction.x
    x, y, z = BREATH_LOOK_AT['target_offset']
    windup_aim = look_at_settings('DA_Dragon_LookAt_Breath', BREATH_LOOK_AT, MUZZLE, opening_to(muzzle_axis()))
    fire_aim, follow_aim = (look_at_settings('DA_Dragon_LookAt_' + name, dict(v, target_offset=(x, y, z - gap)), MUZZLE_BONE, opening_to(direction))
                            for name, v in (('BreathFire', BREATH_FIRE_LOOK_AT), ('BreathFollow', BREATH_FOLLOW_LOOK_AT)))
    look_at_windows(m, [(0.0, kept, FOLLOW, windup_aim), (kept, emit[0], KEEP_POINT, fire_aim), (emit[0], emit[1], FOLLOW_SIDEWAYS, follow_aim)], BREATH_LOOK_AT_ALPHA)
    cue_track(m, actives=[(emit[0], emit[1], 'GameplayCue.Dragon.Breath')])
    flame_cue('Breath')
    a = attack('DA_Dragon_Attack_LineBreath', m, h, [], tracking=(30.0, 0.2), gathers_turn=True, follow_through=starts[3] + BREATH_FOLLOW_THROUGH_END, watch=False)
    return {'montage': m.get_path_name(), 'starts': starts, 'length': length, 'attack': a.get_path_name(), 'projectile': proj.get_path_name()}

# --- FlameSweep (Q-037, Q-099). The whole of Skill9 in one montage, split only where its speed changes: the wind-up at 1.2, the
# 3.0-8.3 s the head stays on the left in 0.86 s, the sweep to the right at 1.0, the rest at 1.2. The left part starts slower, because the
# tail whips there, and ends slower in steps, so that the head does not stop at once. The time on the left is a rule of the fight: a player who
# runs in at once from 19 m gets behind the fire, and one who starts 3.5 s into the attack does not
# (BossFight.Dragon.FlameSweep.RunningInAtOnceIsSafe).
# The flame pours from clip 3.0 to 9.95 s, montage 2.50-5.01 s. It lands 65 degrees left first and passes the right side, where the
# player is, at clip 9.2-9.9 s, 4.2-5.0 s into the attack. The body does not turn toward the player: that would move the places the flame passes.
# Follow-through: the dragon rears up after the flame, and the head stops at the top at clip 10.8 s.
# The far fire is turned back by the head's turn in this time: after a change of SWEEP_PARTS or SWEEP_FLAME measure yaw, orbit and closes of 'far' in
# build_dragon_throat_flame_fx.py again.
SWEEP_PARTS = [(0.0, 3.0, 1.2), (3.0, 3.5, 4.6), (3.5, 7.4, 8.25), (7.4, 8.0, 4.2), (8.0, 8.3, 2.2), (8.3, 10.0, 1.0), (10.0, None, 1.2)]
SWEEP_FLAME = (3.0, 9.95)
SWEEP_FOLLOW_THROUGH = 10.8
SWEEP_FLAME_LIFETIME = 1.0
# The flame does not leave from BreathMuzzle: the clip opens the mouth about 75 degrees, and the socket is then on the front teeth of the
# upper jaw. The flame and the hit spheres both leave from SWEEP_ORIGIN along SWEEP_DIRECTION, in the Head bone's space (X forward, Y down).
# The user drew the flame as two lines over a side view (2026-12-23). Projected onto the mesh's middle plane, they start in the throat
# around (86, 5), open to 14 degrees, and their middle points 36 degrees down from X. The origin is 57 cm back along that middle, in the
# hollow between the palate and the root of the tongue. SWEEP_DIRECTION is the drawn middle, half a degree lower: with the drawn
# middle and width the hits pass over a player 16 m away at 30 degrees. The jaw holds one opening through the whole flame.
SWEEP_BONE = 'Head'
SWEEP_ORIGIN = unreal.Vector(40.0, -29.0, 0.0)
SWEEP_DIRECTION = unreal.Vector(0.804, 0.595, -0.006)
SWEEP_FLAME_SYSTEM = '/Game/_BossFight/Dragon/FX/NS_Dragon_SweepFlame'
# The mouth is 10 to 11 m from the dragon's root, 2.5 m above the ground. The first spheres are far thinner than the fire that leaves the mouth:
# they pass over whoever stands under the head, where there is no fire either, and they are wide enough for a standing player from 11 m on. So a
# player who runs in to 10 m is safe unless the head pushes him out into the fire. The place under the head is wider at the side: the spheres reach
# 50 degrees at 11 m, 60 at 12 m, 80 at 14 m and 90 from 16 m on. At a start of 120 cm they hit a player at 10 m, 60 degrees, whom the fire never
# touched, and one in front 0.3 s before the fire did (PIE, Q-099).
# The fire comes down to the ground ('bend' and 'floor' in build_dragon_throat_flame_fx.py), but the spheres keep the head's direction, and the
# head rises from 4.9 s on: they are wide enough to reach the ground under those last spheres. When they grew to 340 cm over 2,500 cm, they passed
# 30 cm above a player who stood in the fire 16 m away at 90 degrees (PIE, Q-099).
# SWEEP_GROWTH is in cm of radius per cm of flight: the scale makes the spheres open wider, and a longer or shorter SWEEP_RANGE keeps their size at
# every distance.
SWEEP_START_RADIUS, SWEEP_GROWTH = 20.0, 0.195 * BREATH_SCALE
# The head turns up to 125 degrees a second. At the breath's 0.1 s the spheres leave gaps that a player 17 m away can stand in.
SWEEP_EMIT_INTERVAL = 1.0 / 30.0
# The breath's 2,500 follows the end of a flame that stays in one direction. In a sweep the player sees the middle of the flame pass, and
# it covers the first 10 m in 0.2 s (top view, 2026-12-23). At 2,500 a player 22 m away was hit 0.19 s after the flame had passed.
SWEEP_SPEED = 4000.0
# The spheres end with the fire that is seen ('far' in build_dragon_throat_flame_fx.py), 35 to 39 m from the root: change them together. At a
# range of 1,250 cm, 25 to 28 m from the root, a player who began to run away from 24 m up to 1.3 s after the fire had started was safe (PIE,
# Q-099).
SWEEP_RANGE = 2000.0
SWEEP_RADIUS = (SWEEP_START_RADIUS, SWEEP_START_RADIUS + SWEEP_GROWTH * SWEEP_RANGE)
# One sweep hits a target once. The least time between two hits is longer than from the first sphere's launch to the last one's end by
# this much, so no pair of spheres can hit the same target. The breath's 0.75 s does not promise that: the flame lasts
# 2.5 s.
SWEEP_ONE_HIT_MARGIN = 0.5
# The breath's damage, grade and guard cost, on a hit attack of its own.
SWEEP_HIT = ('DA_Dragon_FlameSweepHit',) + BREATH_HIT[1:]
SWEEP_CUE = 'GameplayCue.Dragon.FlameSweep'

def split_segments(m, seq, parts):
    """Lays the whole of seq down in m as parts of (clip start, clip end, rate). Returns the function from clip to montage time."""
    out, at = [], 0.0
    for start, end, rate in parts:
        out.append((start, end, rate, at))
        at += (end - start) / rate
    segments = []
    for start, end, rate, begin in out:
        g = unreal.AnimSegment()
        g.import_text('(AnimReference="%s",StartPos=%f,AnimStartTime=%f,AnimEndTime=%f,AnimPlayRate=%f,LoopingCount=1)' % (seq.get_path_name(), begin, start, end, rate))
        segments.append(g)
    tracks = m.get_editor_property('slot_anim_tracks')
    track = tracks[0]
    anim_track = track.get_editor_property('anim_track')
    anim_track.set_editor_property('anim_segments', segments)
    track.set_editor_property('anim_track', anim_track)
    tracks[0] = track
    m.set_editor_property('slot_anim_tracks', tracks)

    def to_montage(clip_time):
        start, _, rate, begin = next(p for p in out if clip_time <= p[1])
        return begin + (clip_time - start) / rate
    return to_montage

@writes_damage
def flame_sweep():
    seq = copy_clip('FlameSweep')
    m, _, _ = segment_montage('AM_Dragon_FlameSweep', [('FlameSweep', seq, 1.0)])
    to_montage = split_segments(m, seq, [(a, seq.get_play_length() if b is None else b, r) for a, b, r in SWEEP_PARTS])
    set_sections(m, ['Default'], [0.0], ['None'])
    n, f, g, c = SWEEP_HIT
    h = hit(n, f, g, c, unreal.BFDamageType.FIRE)
    flame = tuple(to_montage(t) for t in SWEEP_FLAME)
    one_hit = flame[1] - flame[0] + SWEEP_RANGE / SWEEP_SPEED + SWEEP_ONE_HIT_MARGIN
    proj = projectile('DA_Dragon_Projectile_FlameSweep', path=unreal.BFBossProjectilePath.STRAIGHT, spawn_bone=SWEEP_BONE, spawn_offset=SWEEP_ORIGIN,
                      spawn_direction=SWEEP_DIRECTION, level_direction=False, emit_interval=SWEEP_EMIT_INTERVAL, speed=SWEEP_SPEED, start_radius=SWEEP_RADIUS[0],
                      end_radius=SWEEP_RADIUS[1], range=SWEEP_RANGE, min_hit_interval=one_hit, hit_attack=h, damage_effect=ge_class())
    projectile_windows(m, [flame], proj)
    cue_track(m, actives=[(flame[0], flame[1], SWEEP_CUE)])
    flame_cue('FlameSweep')
    a = attack('DA_Dragon_Attack_FlameSweep', m, h, [], tracking=(0.0, 0.2), follow_through=to_montage(SWEEP_FOLLOW_THROUGH))
    return {'montage': m.get_path_name(), 'length': m.get_play_length(), 'flame': flame, 'attack': a.get_path_name(), 'projectile': proj.get_path_name()}

# --- BackJumpBreath (Q-040). The dragon springs 24.5 m straight back and draws a fan of fire over the ground it left, from under its
# own feet outward. The clip aims the flame: the head swings from 84 to 9 degrees below level while it burns (editor, 2026-12-23). So
# nothing tracks or looks at the player, and the way the dragon jumps is the way it faced when the attack was chosen.
# Clip times: the hind feet leave the ground at 0.71 s and land at 3.42-3.50 s, the forefeet at 3.63-3.67 s. The clip ends at 4.875 s.
BACK_JUMP_FLAME = (43 / 24.0, 81 / 24.0)
BACK_JUMP_FOLLOW_THROUGH = 88 / 24.0
# The flame and the hit spheres leave from the hollow between the palate and the bottom of the throat, behind the root of the tongue, along
# the direction the user confirmed with the clip: 10 degrees below the Head bone's X axis (X forward, Y down, Z across). At FlameSweep's
# origin the line runs through the front teeth of the upper jaw (section through the imported clip, 2026-12-23).
BACK_JUMP_BONE = 'Head'
BACK_JUMP_ORIGIN = unreal.Vector(60.0, -15.0, 0.0)
BACK_JUMP_FLAME_DOWN = 10.0
# Seven lines leave no gap at the end of the range. The first fire was 40 degrees from line to line. Thicker and faster spheres need the lines
# closer together to keep the way out: at BREATH_SCALE 2 a sprint to the side that starts 1.90, 1.97 or 2.05 s into the attack from 3, 6 or
# 9 m gets away or is hit just as from the first fire, except for one of 18 that now gets away (PIE, Q-099). Each scale was measured on its
# own, so another one needs a measurement first.
BACK_JUMP_FANS = {1.0: 40.0, 1.5: 28.0, 2.0: 25.0}
BACK_JUMP_LINES, BACK_JUMP_FAN_DEGREES, BACK_JUMP_FAN_SIDE = 7, BACK_JUMP_FANS[BREATH_SCALE], unreal.Vector(0.0, 0.0, 1.0)
BACK_JUMP_EMIT_INTERVAL = 0.033
# LineBreath's spheres, started this far behind the teeth (BreathMuzzle).
BACK_JUMP_SETBACK = 158.0
# cm/s. The flame is a copy of LineBreath's, slowed down to arrive with the spheres (build_dragon_throat_flame_fx.py).
BACK_JUMP_SPEED = 3000.0
BACK_JUMP_FLAME_SYSTEM = '/Game/_BossFight/Dragon/FX/NS_Dragon_BackJumpFlame'
BACK_JUMP_FLAME_LIFETIME = BREATH_FLAME_LIFETIME
# One jump hits a target once: longer than from the first sphere's launch to the last one's end (2.7 s).
BACK_JUMP_MIN_HIT_INTERVAL = 3.0
BACK_JUMP_HIT = ('DA_Dragon_BackJumpBreathHit', 0.15, unreal.BFHitGrade.SMALL_BLOW, 40.0)
BACK_JUMP_CUE = 'GameplayCue.Dragon.BackJumpBreath'

# Every hit attack whose damage is fire.
FIRE_HITS = [FIRE_HIT, BREATH_HIT, SWEEP_HIT, BACK_JUMP_HIT]

@writes_damage
def fire_hits():
    # Writes and saves the fire hit attacks alone. The montages stay as they are, and with them the times of their sounds.
    saved = {}
    for n, f, g, c in FIRE_HITS:
        h = hit(n, f, g, c, unreal.BFDamageType.FIRE)
        saved[n] = (h.get_editor_property('attack_multiplier'), EAL.save_asset(D + '/Data/' + n, only_if_is_dirty=False))
    return saved

@writes_damage
def back_jump_breath():
    seq = EAL.load_asset(base.BACK_JUMP_BREATH_CLIP)
    m, _, length = segment_montage('AM_Dragon_BackJumpBreath', [('BackJumpBreath', seq, 1.0)])
    set_sections(m, ['Default'], [0.0], ['None'])
    swipe = EAL.load_asset(D + '/Montages/AM_Dragon_RightClawSwipe')
    for k in ('blend_in', 'blend_out', 'blend_out_trigger_time', 'enable_auto_blend_out'):
        m.set_editor_property(k, swipe.get_editor_property(k))
    n, f, g, c = BACK_JUMP_HIT
    h = hit(n, f, g, c, unreal.BFDamageType.FIRE)
    down = math.radians(BACK_JUMP_FLAME_DOWN)
    direction = unreal.Vector(math.cos(down), math.sin(down), 0.0)
    growth = (BREATH_RADIUS[1] - BREATH_RADIUS[0]) / BREATH_RANGE
    proj = projectile('DA_Dragon_Projectile_BackJumpBreath', path=unreal.BFBossProjectilePath.STRAIGHT, spawn_bone=BACK_JUMP_BONE, spawn_offset=BACK_JUMP_ORIGIN,
                      spawn_direction=direction, level_direction=False, fan_count=BACK_JUMP_LINES, fan_degrees=BACK_JUMP_FAN_DEGREES, fan_side=BACK_JUMP_FAN_SIDE,
                      emit_interval=BACK_JUMP_EMIT_INTERVAL, speed=BACK_JUMP_SPEED, start_radius=BREATH_RADIUS[0] - growth * BACK_JUMP_SETBACK,
                      end_radius=BREATH_RADIUS[1], range=BREATH_RANGE + BACK_JUMP_SETBACK, min_hit_interval=BACK_JUMP_MIN_HIT_INTERVAL, hit_attack=h, damage_effect=ge_class())
    projectile_windows(m, [BACK_JUMP_FLAME], proj)
    cue_track(m, actives=[(BACK_JUMP_FLAME[0], BACK_JUMP_FLAME[1], BACK_JUMP_CUE)])
    flame_cue('BackJumpBreath')
    a = attack('DA_Dragon_Attack_BackJumpBreath', m, h, [], tracking=(0.0, 0.2), follow_through=BACK_JUMP_FOLLOW_THROUGH)
    return {'montage': m.get_path_name(), 'length': length, 'flame': BACK_JUMP_FLAME, 'attack': a.get_path_name(), 'projectile': proj.get_path_name()}

BACK_JUMP_PATHS = ['/Montages/AM_Dragon_BackJumpBreath', '/Data/DA_Dragon_BackJumpBreathHit', '/Data/DA_Dragon_Projectile_BackJumpBreath',
                   '/Data/DA_Dragon_Attack_BackJumpBreath', '/Cues/GC_Dragon_BackJumpBreath']

def save_back_jump_breath():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in BACK_JUMP_PATHS}

# --- DiveSlam (Q-043). The dragon springs back as in BackJumpBreath, rises to 27 m, hangs there for no beat or one of the wings and
# dives on the player's place, mouth first. Sections Start, Loop, End; the optional link from Start to End skips the hang, so the
# moment of the dive cannot be learnt by heart.
# End frames at 24 fps, measured on the clip (2026-12-23): the head begins to fall at 3, the body is down at the
# height of a person at 16, it strikes at 18 and the slide stops at 37. The body slows to 12 m/s at 33.
DIVE_FRAME = 1 / 24.0
DIVE_LOCK, DIVE_GLIDE_END, DIVE_IMPACT, DIVE_STOP = 3 * DIVE_FRAME, 14 * DIVE_FRAME, 18 * DIVE_FRAME, 37 * DIVE_FRAME
DIVE_HIT_WINDOW = (16 * DIVE_FRAME, 33 * DIVE_FRAME)
# The turn starts when the jump has made 27.9 m of its 30 m, so the dragon lands where the tree's move check looked.
DIVE_TRACKING_START, DIVE_TRACKING = 2.5, 90.0
# The root stands this far short of the player as the mouth strikes (measured on the clip). The dive reaches players 22 to 58 m from the root.
DIVE_REACH, DIVE_DISTANCE, DIVE_GLIDE_SHARE = 1270.0, (2200.0, 5800.0), 0.8
# The slide ends this far inside the ring that stops the dragon. Its capsule takes 34 cm of it.
DIVE_ARENA_MARGIN = 50.0
DIVE_FOLLOW_THROUGH = 38 * DIVE_FRAME
# The head and neck, the trunk and both forelegs. The bars from the chest to the forepaws close the gaps beside the trunk. They follow the leg's
# bones: one straight bar left the bent leg and hit a player 2.4 m away from the body. The widest gap at a hit is 1.5 m (user, 2026-12-24).
DIVE_SHAPES = [('Neck_02', 150.0, 'Head'), ('Jaw', 200.0), ('Pelvis', 140.0, 'Spine_03'), ('MetaCarpals_l', 200.0), ('MetaCarpals_r', 200.0)]
DIVE_SHAPES += [(bone + side, 150.0, end) for side in ('_l', '_r') for bone, end in (('Carpals', 'Lowerarm' + side), ('Lowerarm', 'Upperarm' + side), ('Upperarm', 'Spine_03'))]
# The strike also hits the ground around the root, so a player who runs in under the dragon is hit too (user, 2026-12-24). The dive passes over a
# player closer than DIVE_DISTANCE, so at the strike the root is 9.3 m past the place where it locked. A player who was right under it then and
# sprints away behind it (6.5 m/s) is 13.4 m behind the root. The radius is the smallest that reaches this player, also at 30 fps.
DIVE_WAVE_RADIUS, DIVE_WAVE_SECONDS = 1350.0, 0.1
DIVE_HIT = ('DA_Dragon_DiveSlamHit', 0.30, unreal.BFHitGrade.LARGE_BLOW, 50.0)
# The dust and the camera shake: build_dragon_dive_fx.py.
DIVE_CUE = 'GameplayCue.Dragon.DiveSlam'
# One root motion warp for each part of the way: (target name, start, end) in End's seconds. The attack sets the three targets.
DIVE_WARPS = [('BossDiveGlide', DIVE_LOCK, DIVE_GLIDE_END), ('BossDiveImpact', DIVE_GLIDE_END, DIVE_IMPACT), ('BossDiveStop', DIVE_IMPACT, DIVE_STOP)]

def root_warps(m, warps, turn=False):
    # Each window moves the root to its target over the ground, and with turn it also gives the root the target's facing. The clip keeps its heights.
    reset_track(m, 'MotionWarping')
    for name, start, end in warps:
        state = unreal.AnimationLibrary.add_animation_notify_state_event(m, 'MotionWarping', start, end - start, unreal.AnimNotifyState_MotionWarping)
        mod = unreal.new_object(unreal.RootMotionModifier_SkewWarp, outer=state)
        mod.set_editor_property('warp_target_name', name)
        mod.set_editor_property('warp_translation', True)
        mod.set_editor_property('ignore_z_axis', True)
        mod.set_editor_property('warp_rotation', turn)
        mod.set_editor_property('subtract_remaining_root_motion', False)
        state.set_editor_property('root_motion_modifier', mod)

def dive_slam_montage():
    clips = [EAL.load_asset(D + p) for p in base.DIVE_SLAM_PATHS]
    names = list(base.DIVE_SLAM_PARTS)
    m, starts, length = segment_montage('AM_Dragon_DiveSlam', [(n, c, 1.0) for n, c in zip(names, clips)])
    set_sections(m, names, starts, ['Loop', 'End', 'None'])
    swipe = EAL.load_asset(D + '/Montages/AM_Dragon_RightClawSwipe')
    for k in ('blend_in', 'blend_out', 'blend_out_trigger_time', 'enable_auto_blend_out'):
        m.set_editor_property(k, swipe.get_editor_property(k))
    end = starts[2]
    hit_windows(m, [(end + DIVE_HIT_WINDOW[0], end + DIVE_HIT_WINDOW[1])])
    root_warps(m, [(name, end + a, end + b) for name, a, b in DIVE_WARPS])
    cue_track(m, actives=[(end + DIVE_IMPACT, end + DIVE_STOP, DIVE_CUE)])
    return m, starts, length

@writes_damage
def dive_slam():
    m, starts, length = dive_slam_montage()
    n, f, g, c = DIVE_HIT
    h = hit(n, f, g, c)
    glide, impact, stop = (name for name, _, _ in DIVE_WARPS)
    way = 'GlideTarget="%s",ImpactTarget="%s",StopTarget="%s",ImpactReach=%f,GlideShare=%f,MinDistance=%f,MaxDistance=%f,ArenaMargin=%f' % (
        glide, impact, stop, DIVE_REACH, DIVE_GLIDE_SHARE, DIVE_DISTANCE[0], DIVE_DISTANCE[1], DIVE_ARENA_MARGIN)
    wave = 'StartTime=%f,Duration=%f,Radius=%f,bGuardedFromAnySide=True' % (starts[2] + DIVE_IMPACT, DIVE_WAVE_SECONDS, DIVE_WAVE_RADIUS)
    a = attack('DA_Dragon_Attack_DiveSlam', m, h, [shape(*s) for s in DIVE_SHAPES], tracking=(DIVE_TRACKING, DIVE_HIT_WINDOW[0] - DIVE_LOCK), follow_through=starts[2] + DIVE_FOLLOW_THROUGH,
               link=('Start', 'End', 0.5), tracking_start=DIVE_TRACKING_START, dive=way, shockwave=wave)
    return {'montage': m.get_path_name(), 'sections': starts, 'length': length, 'attack': a.get_path_name()}

DIVE_PATHS = ['/Montages/AM_Dragon_DiveSlam', '/Data/DA_Dragon_DiveSlamHit', '/Data/DA_Dragon_Attack_DiveSlam']

def save_dive_slam():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in DIVE_PATHS}

# --- RushCombo (Q-042): a leap at a far player with three claws, the right, the left and the right forepaw, and a half turn.
# The clip is v11A. Times are its frames at 24 a second.
RUSH_FRAME = 1 / 24.0
# The dragon turns toward the player until the leap. The clip's own turn starts at this frame. Tracking past it cancels the first degrees of
# that turn, and the whole way ends up beside the clip's (measured in PIE: 0.7 m with a lock two frames later).
RUSH_LOCK, RUSH_TRACKING = 38 * RUSH_FRAME, 30.0
# Each window runs while the forepaw's underside is lower than a player's head, one frame early.
RUSH_WINDOWS = [(55 * RUSH_FRAME, 61 * RUSH_FRAME), (70 * RUSH_FRAME, 77 * RUSH_FRAME), (98 * RUSH_FRAME, 108 * RUSH_FRAME)]
# How each claw is aimed again at the player (Q-100). (warp target, frames of its window, the bone about which the body turns, the place that the claw hits,
# how much shorter and longer the way may become, how far the body may turn). The place is ahead of and to the right of the clip's start, near the middle of
# the ground that the claw covers. In each window no paw stands, or only the one of the bone, so a standing paw slides only as far as the way changes.
RUSH_AIMS = [('BossRushClaw1', (45, 51), 'Root', (2600.0, -300.0), 850.0, 180.0, 20.0),
             ('BossRushClaw2', (66, 70), 'Ball_r', (2800.0, -100.0), 50.0, 50.0, 35.0),
             ('BossRushClaw3', (96, 99), 'Ball_l', (3100.0, -600.0), 30.0, 30.0, 35.0)]
# The aim of each claw keeps its place from this long before the claw's window, so that a roll in answer to it works.
RUSH_AIM_LEAD = 0.35
RUSH_ARENA_MARGIN = 50.0
# The body still turns with the third claw until this frame, and settles back after it.
RUSH_FOLLOW_THROUGH = 113 * RUSH_FRAME
RUSH_HIT = ('DA_Dragon_RushComboHit', 0.20, unreal.BFHitGrade.STAGGER, 35.0)
# The flame that starts the attack: a sign, without damage. It pours while the mouth is open, and its last fire dies before the mouth closes.
RUSH_FLAME = (19 * RUSH_FRAME, 35 * RUSH_FRAME)
RUSH_FLAME_SYSTEM = '/Game/_BossFight/Dragon/FX/NS_Dragon_RushFlame'
RUSH_FLAME_LIFETIME = 0.4
RUSH_CUE = 'GameplayCue.Dragon.RushCombo'
# The forearm and the hand, fitted to the skinned mesh of the clip: below a player's head the surfaces are at most 0.3 m apart. RUSH_PAW_MARGIN widens
# them all around, so that a player whom the paw passes closely or overhead is hit too (user, 2026-12-26; before it a hit needed a touch).
# (bone, start, radius, end), both ends in the space of the right forepaw's bone.
RUSH_PAW = [('Lowerarm', (-32, 5, 15), 62.0, (-55, -42, 32)), ('Lowerarm', (-25, 25, 15), 50.0, (-110, 10, -15)), ('Lowerarm', (-65, -35, 5), 55.0, (-215, -10, -5)),
            ('Hand', (-55, -60, 10), 44.0, (-50, 10, 0)), ('Hand', (-65, -45, -65), 40.0, (-50, -25, -25)), ('Carpals', (10, 5, 10), 40.0, (-30, -15, 0)),
            ('Carpals', (5, -20, -25), 28.0, (-60, -20, -45)), ('MetaCarpals', (-35, 0, 35), 35.0, (-30, 5, 15)), ('MetaCarpals', (-20, 0, -30), 32.0, (-40, 0, -35)),
            ('Index_01', (-20, -10, -10), 20.0, (-115, 15, 5)), ('Middle_01', (5, -10, 0), 14.0, (-120, 10, 5)), ('Thumb_01', (0, 5, 0), 13.0, (-120, 10, 5))]
RUSH_PAW_MARGIN = 100.0

def rush_paw(side):
    # The left forepaw's bones are the right ones mirrored: every offset changes its sign.
    k = 1.0 if side == 'r' else -1.0
    return [shape('%s_%s' % (bone, side), radius + RUSH_PAW_MARGIN, '%s_%s' % (bone, side), tuple(k * v for v in start), tuple(k * v for v in end)) for bone, start, radius, end in RUSH_PAW]

def rush_aims(seq):
    ext, world, options = unreal.AnimPoseExtensions, unreal.AnimPoseSpaces.WORLD, unreal.AnimPoseEvaluationOptions()
    bone = lambda name, frame: ext.get_bone_pose(ext.get_anim_pose_at_time(seq, min(frame * RUSH_FRAME, seq.get_play_length()), options), name, world)
    farthest = max((bone('Root', frame).translation for frame in range(round(seq.get_play_length() / RUSH_FRAME) + 1)), key=lambda place: place.y)
    out = []
    for (name, (start, end), pivot, (ahead, right), shorter, longer, turn), window in zip(RUSH_AIMS, RUSH_WINDOWS):
        root = bone('Root', end)

        def seen(place):
            # From the clip's space to the root's. The mesh looks along its Y, and its X is the dragon's left.
            local = root.inverse_transform_location(place)
            return '(X=%f,Y=%f,Z=0)' % (local.y, -local.x)
        out.append('WarpTarget="%s",LockPosition=%f,Reach=%s,Pivot=%s,Farthest=%s,MaxShorter=%f,MaxLonger=%f,MaxTurn=%f,ArenaMargin=%f' % (
            name, window[0] - RUSH_AIM_LEAD, seen(unreal.Vector(-right, ahead, 0.0)), seen(bone(pivot, start).translation), seen(farthest), shorter, longer, turn, RUSH_ARENA_MARGIN))
    return out

@writes_damage
def rush_combo():
    seq = EAL.load_asset(base.RUSH_COMBO_CLIP)
    m, _, length = segment_montage('AM_Dragon_RushCombo', [('RushCombo', seq, 1.0)])
    set_sections(m, ['Default'], [0.0], ['None'])
    swipe = EAL.load_asset(D + '/Montages/AM_Dragon_RightClawSwipe')
    for k in ('blend_in', 'blend_out', 'blend_out_trigger_time', 'enable_auto_blend_out'):
        m.set_editor_property(k, swipe.get_editor_property(k))
    hit_windows(m, RUSH_WINDOWS)
    root_warps(m, [(aim[0], aim[1][0] * RUSH_FRAME, aim[1][1] * RUSH_FRAME) for aim in RUSH_AIMS], turn=True)
    cue_track(m, actives=[(RUSH_FLAME[0], RUSH_FLAME[1], RUSH_CUE)])
    flame_cue('RushCombo')
    n, f, g, c = RUSH_HIT
    h = hit(n, f, g, c, contact=unreal.BFAttackContact.SLASH)
    right, left = rush_paw('r'), rush_paw('l')
    a = attack('DA_Dragon_Attack_RushCombo', m, h, right, tracking=(RUSH_TRACKING, RUSH_WINDOWS[0][0] - RUSH_LOCK), follow_through=RUSH_FOLLOW_THROUGH, window_shapes=[right, left, right],
               aims=rush_aims(seq))
    return {'montage': m.get_path_name(), 'length': length, 'windows': RUSH_WINDOWS, 'attack': a.get_path_name()}

RUSH_PATHS = ['/Montages/AM_Dragon_RushCombo', '/Data/DA_Dragon_RushComboHit', '/Data/DA_Dragon_Attack_RushCombo', '/Cues/GC_Dragon_RushCombo']

def save_rush_combo():
    return {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in RUSH_PATHS}

# --- The cues of the flames from the mouth: the flame and its sound.
def flame_cue(name):
    def along(down_degrees):
        down = math.radians(down_degrees)
        return unreal.Vector(math.cos(down), math.sin(down), 0.0)

    fan = None
    if name == 'Breath':
        tag, flames, lifetime, origin, direction = 'GameplayCue.Dragon.Breath', particle(BREATH_FLAME_SYSTEM, MUZZLE_BONE, True), BREATH_FLAME_LIFETIME, BREATH_ORIGIN, along(BREATH_FLAME_DOWN)
    elif name == 'FlameSweep':
        tag, flames, lifetime, origin, direction = SWEEP_CUE, particle(SWEEP_FLAME_SYSTEM, SWEEP_BONE, True), SWEEP_FLAME_LIFETIME, SWEEP_ORIGIN, SWEEP_DIRECTION
    elif name == 'BackJumpBreath':
        flames = ','.join([particle(BACK_JUMP_FLAME_SYSTEM, BACK_JUMP_BONE, True)] * BACK_JUMP_LINES)
        tag, lifetime, origin, direction = BACK_JUMP_CUE, BACK_JUMP_FLAME_LIFETIME, BACK_JUMP_ORIGIN, along(BACK_JUMP_FLAME_DOWN)
        fan = (BACK_JUMP_FAN_DEGREES, BACK_JUMP_FAN_SIDE)
    else:
        tag, flames, lifetime, origin, direction = RUSH_CUE, particle(RUSH_FLAME_SYSTEM, BACK_JUMP_BONE, True), RUSH_FLAME_LIFETIME, BACK_JUMP_ORIGIN, along(BACK_JUMP_FLAME_DOWN)
    return cue_notify('GC_Dragon_' + name, unreal.BFGameplayCueNotify_Looping, tag,
                      lambda cue: looping(cue, flames, {'Lifetime': lifetime}, location=origin, rotation=unreal.MathLibrary.make_rot_from_x(direction), fan=fan, sounds=flame_sound(), ends=flame_end()))

# --- GameplayCues. Effects are Fab Niagara systems used as they are; the cue assets set placement and user
# parameters. The sizes are measured:
#   breath flame NS_Dragon_LineFlame and sweep flame NS_Dragon_SweepFlame (build_dragon_throat_flame_fx.py), changed copies of
#   NS_DragonFlame_Fire01 that can start in the throat.
#   BREATH_FLAME_LIFETIME has the measured length of the line flame.
#   fireball NS_Dragon_Fireball (build_dragon_fireball_fx.py), the breath's fire balled up with a wake of it. That script holds its size.
#   The fire is larger than the 100 cm hit sphere (FIRE_RADIUS), as the user chose (2026-12-25). NS_Dragon_FireballLaunch is the burst at the mouth. Until 2026-12-17 it was NS_DragonFlame_Fire01 cut short and pointed back along the flight,
#   which read as a jet from the mouth, not a ball (user, 2026-12-17).
#   explosion NS_Explosion_Fire_01: radius about 130 cm per unit scale (explosion_side_0.35.png), so scale 2 for the 250 cm blast
#   (FIRE_EXPLOSION_RADIUS; scale 3 for the 400 cm blast of the lobbed fireball before 2026-12-17). The stone debris under it: build_dragon_debris_fx.py.
EXPLOSION = '/Game/_ThirdParty/DarkSoulsFX/FX/Explosion/NS_Explosion_Fire_01'
EXPLOSION_DEBRIS = '/Game/_BossFight/Dragon/FX/Debris/NS_Dragon_DebrisBlast'
# The floor cracks with the explosion and its pieces come down after it (build_dragon_debris_sounds.py).
EXPLOSION_STONES = ['Debris/MS_Dragon_DebrisBlastCrack', 'Debris/MS_Dragon_DebrisBlastFall']
FIREBALL = '/Game/_BossFight/Dragon/FX/NS_Dragon_Fireball'
FIREBALL_LAUNCH = '/Game/_BossFight/Dragon/FX/NS_Dragon_FireballLaunch'
EXPLOSION_SCALE = 2.0
EXPLOSION_SHAKE_RADII = (400.0, 1500.0)

def particle(system, socket='None', attach=False, rule='SnapToTarget', scale=1.0):
    # The cue structs' fields are EditDefaultsOnly, so Python cannot set them on struct instances; text import can.
    sysobj = unreal.load_asset(system)
    return ('(NiagaraSystem="%s",bOverridePlacementInfo=True,PlacementInfoOverride=(SocketName="%s",AttachPolicy=%s,AttachmentRule=%s,'
            'bOverrideScale=True,ScaleOverride=(X=%f,Y=%f,Z=%f)))') % (sysobj.get_path_name(), socket, 'AttachToTarget' if attach else 'DoNotAttach',
                                                                    rule, scale, scale, scale)

def sound(path, socket='None', fade=None, attach=False):
    # A sound of Dragon/Audio for a cue's effects (Q-091). With a socket it rides that bone, without one it stays where the cue happens.
    # attach: without a socket it rides the component that the cue is attached to, as a fireball in flight does.
    # fade: the seconds that it takes to die away when the cue of a looping sound ends.
    asset = unreal.load_asset(D + '/Audio/' + path)
    if not asset:
        raise RuntimeError('missing sound ' + path)
    text = 'Sound="%s"' % asset.get_path_name()
    if attach or socket != 'None':
        text += ',bOverridePlacementInfo=True,PlacementInfoOverride=(SocketName="%s",AttachPolicy=AttachToTarget,AttachmentRule=SnapToTarget)' % socket
    if fade is not None:
        text += ',LoopingFadeOutDuration=%f,LoopingFadeVolumeLevel=0.0' % fade
    return '(%s)' % text

# The strikes that shake the camera (Q-054) share the shake CS_Dragon_Impact (build_dragon_impact_shake.py), which holds how strong it is.
# scale: the strike's share of it. radii: from where the cue happens to the player, full within the first and gone at the second.
def impact_shake(scale, radii):
    path = CUES + '/CS_Dragon_Impact'
    if not EAL.does_asset_exist(path):
        raise RuntimeError('missing ' + path + ': run build_dragon_impact_shake.py first')
    return 'BurstCameraShake=(CameraShake="%s.CS_Dragon_Impact_C",ShakeScale=%f,bPlayInWorld=True,WorldInnerRadius=%f,WorldOuterRadius=%f,WorldFalloffExponent=1.0)' % (path, scale, *radii)

# Every flame from the mouth has the same sound. It goes on for as long as the flame pours and dies away after it (Q-091: within 0.4 s).
FLAME_FADE = 0.35

def flame_sound():
    return sound('Fire/MS_Dragon_Breath', 'Head', FLAME_FADE)

def flame_end():
    # As the flame stops, also when the attack is cut short: the fire breaks off and its embers scatter (Q-181).
    return sound('Fire/MS_Dragon_BreathEnd', 'Head')

# A fireball falls silent this long after it is gone (Q-181: within 0.1 s).
FLIGHT_FADE = 0.05

def looping(cdo, info, params, location=None, rotation=None, fan=None, sounds='', ends=''):
    # sounds: for as long as the cue is on. ends: once, as it goes off.
    effects = unreal.GameplayCueNotify_LoopingEffects()
    effects.import_text('(LoopingParticles=(%s),LoopingSounds=(%s))' % (info, sounds))
    cdo.set_editor_property('looping_effects', effects)
    removal = unreal.GameplayCueNotify_BurstEffects()
    if ends:
        removal.import_text('(BurstSounds=(%s))' % ends)
    cdo.set_editor_property('removal_effects', removal)
    cdo.set_editor_property('niagara_float_parameters', params)
    if rotation is not None:
        cdo.set_editor_property('set_relative_transform', True)
        cdo.set_editor_property('relative_location', location or unreal.Vector(0, 0, 0))
        cdo.set_editor_property('relative_rotation', rotation)
    if fan is not None:
        cdo.set_editor_property('fan_degrees', fan[0])
        cdo.set_editor_property('fan_side', fan[1])

def cues():
    looping_cls = unreal.BFGameplayCueNotify_Looping
    # The ball rides the flight anchor; its wake is in world space, so it stays behind the ball whichever way the anchor faces.
    cue_notify('GC_Dragon_Fireball', looping_cls, 'GameplayCue.Dragon.Fireball',
               lambda c: looping(c, particle(FIREBALL, 'None', True), {}, rotation=unreal.Rotator(0, 0, 0), sounds=sound('Fire/MS_Dragon_FireballFlight', fade=FLIGHT_FADE, attach=True)))

    def burst(info, sounds, shake=''):
        def fill(c):
            effects = unreal.GameplayCueNotify_BurstEffects()
            effects.import_text('(BurstParticles=(%s),BurstSounds=(%s)%s)' % (info, sounds, shake and ',' + shake))
            c.set_editor_property('burst_effects', effects)
        return fill
    cue_notify('GC_Dragon_FireballExplosion', unreal.BFGameplayCueNotify_FloorMark, 'GameplayCue.Dragon.FireballExplosion',
               burst(particle(EXPLOSION, scale=EXPLOSION_SCALE) + ',' + particle(EXPLOSION_DEBRIS), ','.join(sound(name) for name in ['Fire/MS_Dragon_FireballExplosion', *EXPLOSION_STONES]), impact_shake(1.0, EXPLOSION_SHAKE_RADII)))
    # The fire at the mouth starts where the ball leaves, facing its way, and then rides the bone it left from.
    cue_notify('GC_Dragon_FireballLaunch', unreal.GameplayCueNotify_Burst, 'GameplayCue.Dragon.FireballLaunch',
               burst(particle(FIREBALL_LAUNCH, FIRE_MOUTH['lower_jaw_bone'], True, rule='KeepWorld'), sound('Fire/MS_Dragon_FireballLaunch')))
    return {'fireball': FIREBALL}

# --- Follow-through of the first attacks. Part speeds:
#   RightClawSwipe (Skill2_1_Single): the forepaw stops at 1.60 s; the head settles under 200 cm/s by 2.00 s.
#   TailSwipeDouble (v35): the fastest part of the tail slows from 17,900 cm/s at 2.8 s to 3,000 cm/s at 3.80 s. Only the hind paws
#   are down when the follow-through ends: the left front paw lands 0.03 s later and the right one 0.12 s later.
#   LeftClawSwipe (v15a): the right swipe mirrored on the same beat, so the same end.
FOLLOW_THROUGH = {'DA_Dragon_Attack_RightClawSwipe': 2.00, 'DA_Dragon_Attack_LeftClawSwipe': 2.00, 'DA_Dragon_Attack_TailSwipeDouble': 3.80}

def follow_through():
    out = {}
    for name, end in FOLLOW_THROUGH.items():
        a = EAL.load_asset(D + '/Data/' + name)
        a.set_editor_property('follow_through_end', end)
        out[name] = end
    return out

# BP_Dragon gets the projectile component (the hit spheres). The C++ character is not changed.
def projectile_component():
    bp = EAL.load_asset(D + '/BP_Dragon')
    sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles = sds.k2_gather_subobject_data_for_blueprint(bp)
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for h in handles:
        obj = lib.get_object(lib.get_data(h))
        if obj and obj.get_class() == unreal.BFBossProjectileComponent.static_class():
            return 'present'
    params = unreal.AddNewSubobjectParams(parent_handle=handles[0], new_class=unreal.BFBossProjectileComponent, blueprint_context=bp)
    handle, fail = sds.add_new_subobject(params)
    if not fail.is_empty():
        raise RuntimeError(str(fail))
    sds.rename_subobject(handle, unreal.Text('Projectiles'))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return 'added'

@writes_damage
def build():
    res = {}
    for step in (muzzle, combo, slam, roar, fireballs, breath, flame_sweep, back_jump_breath, dive_slam, rush_combo, cues, follow_through, projectile_component):
        res[step.__name__] = step()
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as fh:
        json.dump(res, fh, indent=1, default=str)
    return res

PATHS = ['/Montages/AM_Dragon_RightClawAndBiteCombo', '/Montages/AM_Dragon_Roar',
         '/Montages/AM_Dragon_RearingFireballs', '/Montages/AM_Dragon_LineBreath', '/Montages/AM_Dragon_FlameSweep',
         '/Data/DA_Dragon_RightClawAndBiteComboHit', '/Data/DA_Dragon_RightClawAndBiteComboHit2',
         '/Data/DA_Dragon_RoarHit', '/Data/DA_Dragon_RearingFireballsExplosionHit', '/Data/DA_Dragon_RearingFireballsLandingHit',
         '/Data/DA_Dragon_LineBreathHit', '/Data/DA_Dragon_FlameSweepHit', '/Data/DA_Dragon_Projectile_FlameSweep', '/Data/DA_Dragon_Projectile_Fireball', '/Data/DA_Dragon_Projectile_Breath', '/Data/DA_Dragon_LookAt_Fireball', '/Data/DA_Dragon_LookAt_Breath', '/Data/DA_Dragon_LookAt_BreathFire', '/Data/DA_Dragon_LookAt_BreathFollow',
         '/Data/DA_Dragon_Attack_RightClawAndBiteCombo', '/Data/DA_Dragon_Attack_Roar',
         '/Data/DA_Dragon_Attack_RearingFireballs', '/Data/DA_Dragon_Attack_LineBreath', '/Data/DA_Dragon_Attack_FlameSweep', '/Data/DA_Dragon_Attack_RightClawSwipe', '/Data/DA_Dragon_Attack_LeftClawSwipe',
         '/Data/DA_Dragon_Attack_TailSwipeDouble',
         '/Cues/GC_Dragon_Roar', '/Cues/GC_Dragon_Breath', '/Cues/GC_Dragon_FlameSweep', '/Cues/GC_Dragon_Fireball', '/Cues/GC_Dragon_FireballLaunch', '/Cues/GC_Dragon_FireballExplosion', '/BP_Dragon'] + \
        ['/Animations/AS_Dragon_' + n + '_RootMotion' for n in COPIES] + SLAM_PATHS + BACK_JUMP_PATHS + DIVE_PATHS + RUSH_PATHS

def save_all():
    out = {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in PATHS}
    # Saved only when muzzle() added the socket: a run that found it leaves the skeleton file alone.
    out[SKELETON] = EAL.save_asset(SKELETON, only_if_is_dirty=True)
    return out

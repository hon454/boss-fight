# Builds the dragon phase 1 patterns of spec 2026-12-12-dragon-phase1-patterns: clip copies, montages, attack and hit data,
# projectile data and GameplayCue notifies. The distances, angles, cooldowns and weights of the patterns are in
# build_dragon_statetree.py. Run in the editor's Python:
#   exec(open('<workspace>/SourceArt/Authoring/Dragon/build_dragon_patterns_phase1.py').read()); build(); save_all()
# build_dragon_combat.py built the first two attacks. Its build() re-imports FBX files from outside the repository, so this script
# does not call it. It reuses only its helpers.
import json, os, sys, unreal
HERE = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else os.path.join(os.getcwd(), 'SourceArt/Authoring/Dragon')
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_combat as base

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
D = base.D
FAB = '/Game/Fab/UltimateDragonBoss/Animations/AS_Dragon_'
OUT = 'G:/BossFightShared/Evidence/2026-12-12-dragon-phase1-patterns/impl-1/build_patterns.json'
mult = base.mult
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

def cue_track(m, executes=(), actives=()):
    # executes: [(time, tag)] instant cues; actives: [(start, end, tag)] cues kept on while the notify is open.
    reset_track(m, 'Cue')
    for time, tag in executes:
        n = unreal.AnimationLibrary.add_animation_notify_event(m, 'Cue', time, unreal.BFAnimNotify_GameplayCue)
        n.set_editor_property('cue_tag', tag_of(tag))
    for start, end, tag in actives:
        n = unreal.AnimationLibrary.add_animation_notify_state_event(m, 'Cue', start, end - start, unreal.BFAnimNotifyState_GameplayCue)
        n.set_editor_property('cue_tag', tag_of(tag))

def tag_of(name):
    t = unreal.GameplayTag()
    t.import_text('(TagName="%s")' % name)
    return t

def hit(name, frac, grade, guard_cost=None, damage_type=None):
    h = base.data_asset(unreal.BFAttackDefinition, D + '/Data', name)
    h.set_editor_property('attack_multiplier', mult(frac))
    h.set_editor_property('hit_grade', grade)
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

def attack(name, montage, hit_attack, shapes, aim=0.0, tracking=(0.0, 0.2), hit_tracking=0.0, follow_through=0.0, window_hits=(), window_shapes=(), link=None):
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
    a.set_editor_property('follow_through_end', follow_through)
    a.set_editor_property('damage_effect', ge_class())
    frm, to, chance = link if link else ('None', 'None', 0.0)
    a.set_editor_property('optional_link_from', frm)
    a.set_editor_property('optional_link_to', to)
    a.set_editor_property('optional_link_chance', chance)
    return a

# Forepaw shapes of the claw: a forearm capsule and a large forepaw sphere, tuned by the user in the hit shape artifact
# (2026-12-17). RightClawSwipe uses the same shapes (build_dragon_combat.py).
CLAW_SHAPES = [('Lowerarm_r', 115.0, 'Carpals_r'), ('MetaCarpals_r', 200.0)]

# --- RightClawAndBiteCombo (AC1, AC5). Skill2_1_Combo then Skill2_2 in one montage, both at 1.0.
# Windows from part speeds (impl/clip_poses.json, premise poses.json):
#   claw: the right forepaw comes down from 1.18 s and sweeps the front at 950-1,130 cm from the root, under 250 cm high,
#   1.33-1.50 s (Hand_r 4,400-12,500 cm/s). It stops at 1.52 s. Window 1.30-1.52 s.
#   bite: Skill2_2 0.67-0.87 s (premise P7: the mouth passes 1,270-1,700 cm ahead under 180 cm). Montage 2.67-2.87 s.
#   follow-through: the head stays put after the bite (Head under 600 cm/s) to Skill2_2 1.10 s, montage 3.10 s.
# The tail swing at the end is not a hit (Q13).
COMBO_WINDOWS = [(1.30, 1.52), (2.67, 2.87)]
COMBO_FOLLOW_THROUGH = 3.10
# Bite shapes: a neck-to-head capsule and a large jaw sphere, tuned by the user in the hit shape artifact (2026-12-17). The
# capsule starts at Neck_02 so a still player inside the claw's band (900-1300 cm) is bitten too.
BITE_SHAPES = [('Neck_02', 150.0, 'Head'), ('Jaw', 250.0)]
# The bite lands 0-20 degrees left of the facing, so the dragon faces 8 degrees right of the target (negative aim). It keeps
# turning toward the target through the hit windows, so the bite aims again after the claw (user, 2026-12-17).
COMBO_AIM = -8.0
COMBO_HIT_TRACKING = 30.0
# Damage and grade (spec 3 "밸런스 추천값", Q13). Guard Stamina costs are the implementation's first values: the claw part is
# lighter than the single claw (35), the bite heavier.
COMBO_HITS = [('DA_Dragon_RightClawAndBiteComboHit', 0.12, unreal.BFHitGrade.STAGGER, 30.0),
              ('DA_Dragon_RightClawAndBiteComboHit2', 0.22, unreal.BFHitGrade.SMALL_BLOW, 45.0)]

def combo():
    claw_seq = copy_clip('RightClawAndBiteCombo_1')
    bite_seq = copy_clip('RightClawAndBiteCombo_2')
    m, starts, length = segment_montage('AM_Dragon_RightClawAndBiteCombo', [('Claw', claw_seq, 1.0), ('Bite', bite_seq, 1.0)])
    set_sections(m, ['Claw', 'Bite'], starts, ['Bite', 'None'])
    hit_windows(m, COMBO_WINDOWS)
    hits = [hit(n, f, g, c) for n, f, g, c in COMBO_HITS]
    claw_shapes = [shape(*s) for s in CLAW_SHAPES]
    a = attack('DA_Dragon_Attack_RightClawAndBiteCombo', m, hits[0], claw_shapes, aim=COMBO_AIM, tracking=(30.0, 0.2),
               hit_tracking=COMBO_HIT_TRACKING, follow_through=COMBO_FOLLOW_THROUGH,
               window_hits=hits, window_shapes=[claw_shapes, [shape(*s) for s in BITE_SHAPES]])
    return {'montage': m.get_path_name(), 'starts': starts, 'length': length, 'attack': a.get_path_name()}

# --- RightClawSlam (AC6). The Skill4 copy and its montage are on main; this moves them from the tail to the forepaw.
# Window from part speeds (premise poses.json): the right forepaw drops from 1,212 cm high at 1.73 s to the ground at 1.88 s,
# 900-960 cm ahead and 7-8 degrees right of the root (P6). Window 1.72-1.95 s. The paw stays on the ground to 2.6 s;
# follow-through ends at 2.30 s. Aim yaw +7: the paw lands right of the facing, so the dragon faces 7 degrees left of the target.
SLAM_WINDOWS = [(1.72, 1.95)]
SLAM_FOLLOW_THROUGH = 2.30
SLAM_AIM = 7.0
SLAM_HIT = ('DA_Dragon_RightClawSlamHit', 0.30, unreal.BFHitGrade.LARGE_BLOW, 50.0)

def slam():
    m = EAL.load_asset(D + '/Montages/AM_Dragon_RightClawSlam')
    hit_windows(m, SLAM_WINDOWS)
    n, f, g, c = SLAM_HIT
    h = hit(n, f, g, c)
    a = attack('DA_Dragon_Attack_RightClawSlam', m, h, [shape(*s) for s in CLAW_SHAPES], aim=SLAM_AIM, tracking=(30.0, 0.2), follow_through=SLAM_FOLLOW_THROUGH)
    return {'montage': m.get_path_name(), 'attack': a.get_path_name()}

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

# --- Roar (AC7, AC8). RearingRoar (Skill1) at 1.25 (Q7). Part speeds (impl-1/clip_poses.json): the dragon crouches to
# 0.9 s, the head shoots up 1.0-1.5 s (to 1,561 cm high, 4,300-5,100 cm/s at 1.2-1.3 s) and stays high, roaring, to 3.4 s.
# The forepaws land at 3.7-3.9 s; that landing is not a hit. The roar starts at Skill1 1.2 s, montage 0.96 s (spec AC7).
# Shockwave window: Skill1 1.2-1.5 s, montage 0.96-1.20 s. Follow-through: the head settles high by Skill1 2.0 s, montage 1.60 s.
ROAR_RATE = 1.25
ROAR_WINDOW = (0.96, 1.20)
ROAR_CUE_TIME = 0.96
ROAR_FOLLOW_THROUGH = 1.60
ROAR_RADIUS = 1500.0  # Q9, a sphere on Root at ground height
ROAR_HIT = ('DA_Dragon_RoarHit', 0.10, unreal.BFHitGrade.LARGE_BLOW, 80.0)

def roar():
    seq = copy_clip('RearingRoar')
    m, starts, length = segment_montage('AM_Dragon_Roar', [('Roar', seq, ROAR_RATE)])
    set_sections(m, ['Default'], [0.0], ['None'])
    hit_windows(m, [ROAR_WINDOW])
    cue_track(m, executes=[(ROAR_CUE_TIME, 'GameplayCue.Dragon.Roar')])
    n, f, g, c = ROAR_HIT
    h = hit(n, f, g, c)
    a = attack('DA_Dragon_Attack_Roar', m, h, [shape('Root', ROAR_RADIUS)], follow_through=ROAR_FOLLOW_THROUGH)
    cue_notify('GC_Dragon_Roar', unreal.GameplayCueNotify_Burst, 'GameplayCue.Dragon.Roar')
    return {'montage': m.get_path_name(), 'length': length, 'attack': a.get_path_name()}

# Shield fire guard negation (spec 3 "밸런스 추천값"): half of the physical guard negation, so the shield does not stop the
# breath. The coordinator allowed saving DA_Player_Shield (2026-12-12; the camera spec does not touch it).
SHIELD = '/Game/_BossFight/Player/Data/DA_Player_Shield'

def shield_fire_guard():
    s = EAL.load_asset(SHIELD)
    s.set_editor_property('guarded_damage_negation_fire', s.get_editor_property('guarded_damage_negation_physical') * 0.5)
    return {k: s.get_editor_property(k) for k in ('guarded_damage_negation_physical', 'guarded_damage_negation_fire')}

def projectile(name, **values):
    p = base.data_asset(unreal.BFBossProjectileDefinition, D + '/Data', name)
    for k, v in values.items():
        p.set_editor_property(k, v)
    return p

# Snout tip in the Head bone's space (impl-1/clip_poses.json, Skill10_Loop: the nostril midpoint holds (269, -31, 1) from Head
# in every frame). The fireballs leave from here.
MOUTH_OFFSET = unreal.Vector(269.0, -31.0, 0.0)

# --- BreathMuzzle (docs/specs/archive/2026-12-15-dragon-fireball-scatter.md, section 3). A socket of the dragon's skeleton on the Head
# bone, inside the mouth. The breath flame and the breath spheres leave from it, along its X axis. This script adds it only when
# the skeleton has none: the user places it by hand in the skeleton editor, and the two follow it.
# First values, in Head's space (impl-1/clip_poses.json; Nose_l keeps one transform from Head in every frame of every clip):
#   rotation: X along the flame axis the breath had on Nose_l (the level snout pitched 3 degrees down in Skill10_Loop), Z toward
#   the component's up in that pose.
#   location: 215 cm along Head's X (forward), 15 cm along its Y (down), on the middle plane. In AS_Dragon_LineBreath_Loop_RootMotion
#   (0.0 s and 0.8 s) the tongue tip Tongue_03 is at X 184-190, Y 27-56 and the nostrils Nose_l, Nose_r at X 269, Y -31: the socket
#   is ahead of the tongue, behind the front teeth, between the jaws (impl-1/pie/muzzle_side_debug.mp4 of the fireball scatter spec).
SKELETON = '/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon_Skeleton'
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

# --- RearingFireballs (AC9, AC14). Skill7_Start at 1.3 (Q19), then Skill7_Loop three times, then Skill7_End.
# Sections Start, Loop1, Loop2, Loop3, End run in order: three fireballs. The optional link from Loop2 to End, chance 0.5, cuts
# it to two (Q18). Each Loop section has its own projectile notify.
# Launch time in Skill7_Loop (impl-1/clip_poses.json): the head rises 0.1-0.85 s and snaps down 0.85-1.05 s
# (Head 6,800-12,900 cm/s at 0.90-1.00 s). The fireball leaves at 0.95 s, the fastest frame.
# Landing forepaws: Skill7_End 2.13-2.35 s, the right forepaw comes down 4,000-4,400 cm/s at 2.20-2.25 s to (-356, 707) at 2.35 s;
# the left one lands at (447, 214) by 2.15 s (P1). Window 2.10-2.36 s. Follow-through: the head settles by Skill7_End 2.60 s.
FIRE_START_RATE = 1.3
FIRE_LAUNCH = 0.95
FIRE_LAND_WINDOW = (2.10, 2.36)
FIRE_FOLLOW_THROUGH = 2.60
# Explosion: 0.15 fire, SmallBlow (Q21). Landing forepaws: 0.08, Stagger (Q15). Guard Stamina costs are the implementation's first values.
FIRE_HIT = ('DA_Dragon_RearingFireballsExplosionHit', 0.15, unreal.BFHitGrade.SMALL_BLOW, 40.0)
LAND_HIT = ('DA_Dragon_RearingFireballsLandingHit', 0.08, unreal.BFHitGrade.STAGGER, 25.0)
LAND_SHAPES = [('hand_r', 60.0, 'middle_01_r'), ('metacarpals_r', 90.0), ('hand_l', 60.0, 'middle_01_l'), ('metacarpals_l', 90.0)]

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
    proj = projectile('DA_Dragon_Projectile_Fireball', path=unreal.BFBossProjectilePath.LOB, spawn_bone='Head', spawn_offset=MOUTH_OFFSET,
                      flight_seconds=0.8, arc_height=300.0, flight_radius=0.0, explosion_radius=400.0, explosion_seconds=0.3,
                      min_hit_interval=0.75, hit_attack=explosion, damage_effect=ge_class(),
                      flight_cue=tag_of('GameplayCue.Dragon.Fireball'), explosion_cue=tag_of('GameplayCue.Dragon.FireballExplosion'))
    projectile_windows(m, [(starts[i] + FIRE_LAUNCH, starts[i] + FIRE_LAUNCH + 0.05) for i in (1, 2, 3)], proj)
    hit_windows(m, [(starts[4] + FIRE_LAND_WINDOW[0], starts[4] + FIRE_LAND_WINDOW[1])])
    n, f, g, c = LAND_HIT
    land = hit(n, f, g, c)
    a = attack('DA_Dragon_Attack_RearingFireballs', m, land, [shape(*s) for s in LAND_SHAPES], follow_through=starts[4] + FIRE_FOLLOW_THROUGH,
               link=('Loop2', 'End', 0.5))
    return {'montage': m.get_path_name(), 'starts': starts, 'length': length, 'attack': a.get_path_name(), 'projectile': proj.get_path_name()}

# --- LineBreath (AC10, AC3, AC14). Skill10_Start, Skill10_Loop twice (3.17 s, Q10), Skill10_End, all at 1.0. No sections: the
# montage plays straight through. The head settles at Skill10_Start 3.0 s and holds the mouth 1,227-1,251 cm ahead, 235-290 cm
# high through both loops (P8); it rises for the roar from Skill10_End 0.4 s. Breath: from the first loop's start to the second
# loop's end. Follow-through: Skill10_End 0.40 s.
# Spheres: one per 0.1 s, radius 60 -> 180 over the 2,500 cm range (Q12's 50 -> 150, 1.2 times by the user on 2026-12-17). Speed matches the flame (BREATH_SPEED, measured in
# impl-1). They leave from the BreathMuzzle socket along its X axis, the flame's own axis, not levelled, so the hit follows the
# flame through the head's bob. Levelled spheres from the Head bone left at mouth height (235-290 cm) and only grazed a standing
# player's head when the head bobbed down, once per loop (impl-1/pie/level_breath).
# Hit tracking 25 deg/s.
BREATH_SPEED = 2500.0
BREATH_FOLLOW_THROUGH_END = 0.40
BREATH_HIT = ('DA_Dragon_LineBreathHit', 0.07, unreal.BFHitGrade.STAGGER, 20.0)
# Flame: NS_DragonFlame_Fire01 on the BreathMuzzle socket, along its X axis. User.Lifetime shortens it to the 2,500 cm range
# (impl-1/fx).
BREATH_FLAME_LIFETIME = 1.0  # impl-1/fx/probe_top.png: dense flame ends at 2,832 cm (1.2, default), 2,480 cm (1.0), 2,316 cm (0.9)

def breath():
    start = copy_clip('LineBreath_Start')
    loop = copy_clip('LineBreath_Loop')
    end = copy_clip('LineBreath_End')
    m, starts, length = segment_montage('AM_Dragon_LineBreath', [('Start', start, 1.0), ('Loop1', loop, 1.0), ('Loop2', loop, 1.0), ('End', end, 1.0)])
    set_sections(m, ['Default'], [0.0], ['None'])
    n, f, g, c = BREATH_HIT
    h = hit(n, f, g, c, unreal.BFDamageType.FIRE)
    proj = projectile('DA_Dragon_Projectile_Breath', path=unreal.BFBossProjectilePath.STRAIGHT, spawn_bone=MUZZLE, spawn_offset=unreal.Vector(0.0, 0.0, 0.0),
                      spawn_direction=unreal.Vector(1.0, 0.0, 0.0), level_direction=False, emit_interval=0.1, speed=BREATH_SPEED, start_radius=60.0,
                      end_radius=180.0, range=2500.0, min_hit_interval=0.75, hit_attack=h, damage_effect=ge_class())
    emit = (starts[1], starts[3])
    reset_track(m, 'HitWindow')
    projectile_windows(m, [emit], proj)
    cue_track(m, actives=[(emit[0], emit[1], 'GameplayCue.Dragon.Breath')])
    a = attack('DA_Dragon_Attack_LineBreath', m, h, [], tracking=(30.0, 0.2), hit_tracking=25.0, follow_through=starts[3] + BREATH_FOLLOW_THROUGH_END)
    return {'montage': m.get_path_name(), 'starts': starts, 'length': length, 'attack': a.get_path_name(), 'projectile': proj.get_path_name()}

# --- GameplayCues (AC8, AC9, AC10). Effects are Fab Niagara systems used as they are; the cue assets set placement and user
# parameters. Sizes measured in impl-1/fx:
#   breath flame NS_DragonFlame_Fire01: User.Lifetime 1.0 puts the dense flame's end at 2,480 cm (probe_top.png).
#   fireball NS_DragonFlame_Fire01 cut to User.Lifetime 0.3 at half size, pointing back along the flight: a burning ball with a
#   short tail (trails_top.png, trails_persp.png; the ArrowTrail systems are thin streaks, P9).
#   explosion NS_Explosion_Fire_01: radius about 130 cm per unit scale (explosion_side_0.35.png), so scale 3 for the 400 cm blast.
FLAME = '/Game/Fab/DragonAndFlameFX/FX/DragonFlame/NS_DragonFlame_Fire01'
EXPLOSION = '/Game/Fab/DarkSoulsFX/FX/Explosion/NS_Explosion_Fire_01'
FIREBALL_SCALE = 0.5
FIREBALL_LIFETIME = 0.3
EXPLOSION_SCALE = 3.0

def particle(system, socket='None', attach=False, rule='SnapToTarget', scale=1.0):
    # The cue structs' fields are EditDefaultsOnly, so Python cannot set them on struct instances; text import can.
    sysobj = unreal.load_asset(system)
    return ('(NiagaraSystem="%s",bOverridePlacementInfo=True,PlacementInfoOverride=(SocketName="%s",AttachPolicy=%s,AttachmentRule=%s,'
            'bOverrideScale=True,ScaleOverride=(X=%f,Y=%f,Z=%f)))') % (sysobj.get_path_name(), socket, 'AttachToTarget' if attach else 'DoNotAttach',
                                                                    rule, scale, scale, scale)

def looping(cdo, info, params, location=None, rotation=None):
    effects = unreal.GameplayCueNotify_LoopingEffects()
    effects.import_text('(LoopingParticles=(%s))' % info)
    cdo.set_editor_property('looping_effects', effects)
    cdo.set_editor_property('niagara_float_parameters', params)
    if rotation is not None:
        cdo.set_editor_property('set_relative_transform', True)
        cdo.set_editor_property('relative_location', location or unreal.Vector(0, 0, 0))
        cdo.set_editor_property('relative_rotation', rotation)

def cues():
    looping_cls = unreal.BFGameplayCueNotify_Looping
    # The relative transform stays on, at zero: without it the cue would give the attached flame a world rotation.
    cue_notify('GC_Dragon_Breath', looping_cls, 'GameplayCue.Dragon.Breath',
               lambda c: looping(c, particle(FLAME, MUZZLE, True), {'Lifetime': BREATH_FLAME_LIFETIME}, rotation=unreal.Rotator(0, 0, 0)))
    # The flight anchor faces the way the fireball moves; the flame points back along it, a tail behind the ball.
    cue_notify('GC_Dragon_Fireball', looping_cls, 'GameplayCue.Dragon.Fireball',
               lambda c: looping(c, particle(FLAME, 'None', True, scale=FIREBALL_SCALE), {'Lifetime': FIREBALL_LIFETIME}, rotation=unreal.Rotator(0, 180, 0)))

    def burst(c):
        effects = unreal.GameplayCueNotify_BurstEffects()
        effects.import_text('(BurstParticles=(%s))' % particle(EXPLOSION, scale=EXPLOSION_SCALE))
        c.set_editor_property('burst_effects', effects)
    cue_notify('GC_Dragon_FireballExplosion', unreal.GameplayCueNotify_Burst, 'GameplayCue.Dragon.FireballExplosion', burst)
    return {'breath_socket': MUZZLE}

# --- Follow-through of the first two attacks (AC11). Part speeds (impl-1/clip_poses.json):
#   RightClawSwipe (Skill2_1_Single): the forepaw stops at 1.60 s; the head settles under 200 cm/s by 2.00 s.
#   TailSwipeDouble: the second swing slows from 13,500 cm/s at 2.6 s to under 4,300 cm/s at 3.50 s.
FOLLOW_THROUGH = {'DA_Dragon_Attack_RightClawSwipe': 2.00, 'DA_Dragon_Attack_TailSwipeDouble': 3.50}

def follow_through():
    out = {}
    for name, end in FOLLOW_THROUGH.items():
        a = EAL.load_asset(D + '/Data/' + name)
        a.set_editor_property('follow_through_end', end)
        out[name] = end
    return out

# BP_Dragon gets the projectile component (the hit spheres of AC14). The C++ character is not changed.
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

def build():
    res = {}
    for step in (muzzle, combo, slam, roar, fireballs, breath, cues, follow_through, projectile_component, shield_fire_guard):
        res[step.__name__] = step()
    with open(OUT, 'w', encoding='utf-8') as fh:
        json.dump(res, fh, indent=1, default=str)
    return res

PATHS = ['/Montages/AM_Dragon_RightClawAndBiteCombo', '/Montages/AM_Dragon_RightClawSlam', '/Montages/AM_Dragon_Roar',
         '/Montages/AM_Dragon_RearingFireballs', '/Montages/AM_Dragon_LineBreath',
         '/Data/DA_Dragon_RightClawAndBiteComboHit', '/Data/DA_Dragon_RightClawAndBiteComboHit2', '/Data/DA_Dragon_RightClawSlamHit',
         '/Data/DA_Dragon_RoarHit', '/Data/DA_Dragon_RearingFireballsExplosionHit', '/Data/DA_Dragon_RearingFireballsLandingHit',
         '/Data/DA_Dragon_LineBreathHit', '/Data/DA_Dragon_Projectile_Fireball', '/Data/DA_Dragon_Projectile_Breath',
         '/Data/DA_Dragon_Attack_RightClawAndBiteCombo', '/Data/DA_Dragon_Attack_RightClawSlam', '/Data/DA_Dragon_Attack_Roar',
         '/Data/DA_Dragon_Attack_RearingFireballs', '/Data/DA_Dragon_Attack_LineBreath', '/Data/DA_Dragon_Attack_RightClawSwipe',
         '/Data/DA_Dragon_Attack_TailSwipeDouble',
         '/Cues/GC_Dragon_Roar', '/Cues/GC_Dragon_Breath', '/Cues/GC_Dragon_Fireball', '/Cues/GC_Dragon_FireballExplosion', '/BP_Dragon'] + \
        ['/Animations/AS_Dragon_' + n + '_RootMotion' for n in COPIES]

def save_all():
    out = {p: EAL.save_asset(D + p, only_if_is_dirty=False) for p in PATHS}
    out[SHIELD] = EAL.save_asset(SHIELD, only_if_is_dirty=False)
    # Saved only when muzzle() added the socket: a run that found it leaves the skeleton file alone.
    out[SKELETON] = EAL.save_asset(SKELETON, only_if_is_dirty=True)
    return out

# Builds ST_Dragon, the dragon's StateTree (옛 스펙 2026-12-14-dragon-combat-ai). This file is the text source of the
# tree: one run clears the asset in place and rebuilds it, so BP_Dragon keeps its reference.
# The montages come from build_dragon_encounter.py, the attacks from build_dragon_combat.py and build_dragon_patterns_phase1.py.
# Before a build that renames or removes a node or instance data struct this tree uses, take the node out of the saved tree:
# the editor asserts in UStateTree::PostLoad on a saved struct it cannot find.
# Run in the editor (execute_python):
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> rebuilds, compiles, saves, writes DUMP_FILE, returns log + dump
#   g['dump']()                                                         -> text dump without GUIDs, for comparing two runs
#
# Tree:
#   global task  Boss Target Info -> Target, bHasTarget, Distance, SignedAngle, Combat (DA_Dragon_Combat), Locomotion (DA_Dragon_Locomotion),
#                DwellSeconds (how long the target has stayed within each of DwellDistances), StaySeconds (how long the dragon has stayed
#                within Combat.RelocateRadius)
#   Root                      OnEvent(Event.Death, High) -> Dead
#   |- Dormant  Enter: not Has Owned Tag(State.Dead). tasks: Grant Tag(State.Dormant), Play Montage(AM_Dragon_Stand, loop)
#   |           OnTick: Float Compare(Distance <= Combat.AwakenDistance), not Has Owned Tag(State.IntroPending) -> Awaken
#   |           OnEvent(Event.Damaged): not Has Owned Tag(State.IntroPending) -> Awaken
#   |           OnEvent(Event.Awaken) -> Awaken: the intro wakes the dragon at the cut that shows it
#   |- Awaken   Enter: not Has Owned Tag(State.Dead). tasks: Grant Tag(State.Awaken), Play Montage(AM_Dragon_Equip), Set Tag
#   |           Cooldown(Cooldown.Dragon.Roar, the roar's cooldown in PATTERNS: the clip has a roar of its own), Set Tag
#   |           Cooldown(NO_ATTACK_TAG, NO_ATTACK_SECONDS), Set Tag Cooldown(RELOCATE_TAG, Combat.RelocateAfterAwakenSeconds).
#   |           OnStateCompleted -> Phase1
#   |           Every condition to wake up is on a transition of Dormant. The intro moves this montage and sets its speed
#   |- Phase1  Enter: not Has Owned Tag(State.Dead). OnStateCompleted -> Phase1
#   |  |- Relocate  enter: not Has Owned Tag(Target, State.Dead), Bool Compare(bHasTarget), Float Compare(StaySeconds >=
#   |  |  |         Combat.RelocateAfterSeconds), not Has Owned Tag(RELOCATE_TAG). Selects the first child that can enter
#   |  |  |- Relocate<pattern>  the states of the rows RELOCATE_PATTERNS, as they are under Attack
#   |  |  |- RelocateWalk  task: Pick Open Place(Target, Combat.RelocateWalkDistance, HeadReach, SideDistance, WalkMaxAngle, WalkWideAngle)
#   |  |  |  |- RelocateAim   no task: the enter conditions of a state are tested before its parent has picked the place, so the
#   |  |  |  |                transitions of this one choose. It never completes, because its parent has a task. OnTick: Has Owned
#   |  |  |  |                Tag(Target, State.Dead) -> Wait, Absolute Angle Compare(the place's angle >= Locomotion.TurnStartAngle)
#   |  |  |  |                -> RelocateTurn, or RelocateStep
#   |  |  |  |- RelocateTurn  task: Turn To Place(that place). OnStateCompleted: Has Owned Tag(Target, State.Dead) -> Wait, or RelocateStep
#   |  |  |  |- RelocateStep  tasks: Walk To Place(that place, Combat.RelocateWalkMaxSeconds), Set Tag Cooldown(NO_ATTACK_TAG,
#   |  |  |  |                NO_ATTACK_SECONDS): the time without an attack counts for a dragon that has no attack to pick, not for one
#   |  |  |  |                that walks away. OnTick: Has Owned Tag(Target, State.Dead) -> Wait. OnStateCompleted -> Turn, or Phase1
#   |  |  |  |                when the player is in front
#   |  |- Attack    enter: not Has Owned Tag(Target, State.Dead). Selects a child at random, weighted by utility. One child state for each
#   |  |  |         row of PATTERNS:
#   |  |  |- <pattern>  enter: Distance in range, |SignedAngle| in range, dwell long enough, not Has Owned Tag(cooldown). Weight.
#   |  |  |              Constant consideration 1. A limit that every distance or angle meets (0 cm, 0 or 180 degrees) has no condition.
#   |  |  |              A pattern in SIDES also needs the sign of SignedAngle. One in NEAR takes its closer distances at some angles:
#   |  |  |              (Distance >= min OR (Distance >= closer min AND |SignedAngle| in the closer range) OR ...)
#   |  |              tasks: Activate Attack, Set Tag Cooldown, Set Tag Cooldown(NO_ATTACK_TAG, NO_ATTACK_SECONDS).
#   |  |              OnStateCompleted -> Recover
#   |  |  |  |- JumpBack, LeapAtTarget  only in a pattern of MOVES. enter: Can Reach In Arena. LeapAtTarget binds its direction to
#   |  |  |              SignedAngle. The state then has the pattern's tasks and transition. The engine tests all enter conditions of a
#   |  |  |              state, also after one failed, so this one has a state of its own: it is tested, and leaves its log line, only when
#   |  |  |              the pattern fits otherwise. Without room the dragon picks again among the other patterns. JumpBack of
#   |  |  |              BackJumpBreath also tests (not Has Owned Tag(LAST_WAS_BREATH_TAG) OR not Can Reach In Arena(the dive's jump)): after
#   |  |  |              a breath the next jump back is a dive when it has the room. The breath sets the tag and the dive takes it off
#   |  |  |- RoarWhenIdle  the Roar row's attack, distance, angle, cooldown and weight, for a player who stays close while no attack
#   |  |  |              fits. enter: Distance in range, dwell >= NO_ATTACK_SECONDS, not Has Owned Tag(NO_ATTACK_TAG), and
#   |  |  |              Has Owned Tag(Cooldown.Dragon.Roar), so it never competes with Roar
#   |  |- Turn      enter: not Has Owned Tag(Target, State.Dead), Absolute Angle Compare(SignedAngle >= Locomotion.TurnStartAngle)
#   |  |            task: Turn To Target
#   |  |- Approach  enter: not Has Owned Tag(Target, State.Dead), Bool Compare(bHasTarget), Float Compare(Distance > Combat.ApproachStartDistance)
#   |  |            task: Approach Target(Combat.ApproachStopDistance)
#   |  |            OnTick: Has Owned Tag(Target, State.Dead) -> Wait
#   |  |            OnTick: -> Attack, no condition: with no pattern to pick the transition fails and the approach goes on
#   |  |            OnTick: Absolute Angle Compare(SignedAngle >= TurnStartAngle) -> Turn
#   |  |- Wait      task: Delay(Combat.ReselectSeconds)
#   |  |- Recover   task: Delay(Combat.RecoverSeconds, RecoverDeviationSeconds). Below Wait, so only a pattern's transition reaches it
#   C++ reads the two states by their tags (ABFBossCharacter::IsInState), never by name. Grant Tag is the first task: a task that fails to
#   start keeps the later ones from starting.
#   Without a target Distance is endlessly large and SignedAngle is 0, so only Wait can enter. With a dead target only Wait can enter too.
#   No state above Attack has that condition: a pattern that runs when the target dies must reach its end.
#   |- Dead    tasks: Play Montage(AM_Dragon_Death, not considered for completion), Delay(run forever). The montage stops on its last
#              pose. Without a running task the state would complete and play the death again
# Values that one pattern owns are written in the tree from PATTERNS. Thresholds that several states share are bound to a settings asset.
# A pattern state without a consideration scores 0 and is never picked. The engine clamps the constant consideration to 0~1, so the
# weight is on the state.
# The tag conditions read the tags when they are tested (Has Owned Tag): the boss's, or the target's where Target is named. The
# engine's Has Tag reads a container that the global task would copy at the start of the tick, and a tag that a task adds in the
# same tick would be missed.
# Node layout: the StateTree editor draws its states as an outline and its hierarchy graph places nodes itself
# (UHierarchyGraph::ComputeLayout). No position is stored, so this script sets none.
import re
import unreal

A = '/Game/_BossFight/Dragon/AI/ST_Dragon'
DATA = '/Game/_BossFight/Dragon/Data/'
MONTAGES = '/Game/_BossFight/Dragon/Montages/AM_Dragon_'
DUMP_FILE = 'SourceArt/Authoring/Dragon/ST_Dragon.dump.txt'
# name, distance min~max (cm), |angle| min~max (degrees), cooldown (s), weight, dwell (s). The dwell is how long the target must have
# stayed within the maximum distance. The attack is DA_Dragon_Attack_<name>, the cooldown tag Cooldown.Dragon.<name>, unless ATTACKS or
# COOLDOWNS names another.
PATTERNS = [
    ('RightClawSwipe', 950.0, 1250.0, 0.0, 60.0, 2.0, 2.0, 0.0),
    # 2026-12-18: the left forepaw's swipe, the right swipe's row as it is (spec 2026-12-18-dragon-left-claw-swipe). The two swipes
    # come up equally often at the same distance, so the player has to read which forepaw comes.
    ('LeftClawSwipe', 950.0, 1250.0, 0.0, 60.0, 2.0, 2.0, 0.0),
    # 2026-12-22: widened from 900 cm and 150 degrees to reach a player at the hind feet (Q-031). Closer than 550 cm the body push can
    # move a standing player out of the tail's way (measured in PIE: misses at 450 and 500 cm).
    ('TailSwipeDouble', 550.0, 1950.0, 120.0, 180.0, 2.0, 2.0, 0.0),
    ('RightClawAndBiteCombo', 950.0, 1250.0, 0.0, 60.0, 6.0, 1.5, 0.0),
    ('RightClawSlam', 700.0, 950.0, 0.0, 30.0, 8.0, 1.0, 0.0),
    # 2026-12-18: the left forepaw's slam, the right slam's row as it is (spec 2026-12-18-dragon-left-claw-slam). The two slams
    # come up equally often at the same distance, so the player has to read which forepaw comes down.
    ('LeftClawSlam', 700.0, 950.0, 0.0, 30.0, 8.0, 1.0, 0.0),
    # 2026-12-26: the cooldown went from 30 to 60 s: the user heard the roar too often (Q-101).
    ('Roar', 0.0, 1500.0, 0.0, 180.0, 60.0, 3.0, 6.0),
    # 2026-12-17: a straight shot from the rearing head at a target in front, 1,500-3,000 cm away (build_dragon_patterns_phase1.py,
    # RearingFireballs). Closer than that the head would have to look down past its limit; before, it lobbed fireballs at a
    # target under the dragon (0-950 cm, any angle).
    ('RearingFireballs', 1500.0, 3000.0, 0.0, 30.0, 8.0, 3.0, 1.5),
    ('LineBreath', 1700.0, 3500.0, 0.0, 45.0, 15.0, 2.0, 0.0),
    # A flame that sweeps from the dragon's left to its right (Q-037), for a player on its right only (SIDES). A player who stands anywhere in
    # this range is hit once (BossFight.Dragon.FlameSweep.HitsRightSideOnce). 2026-12-27: from 1,600-2,200 cm and 30-75 degrees, with the larger
    # flame (Q-099). Nearer it passes only the front: at 1,200 cm nobody beyond 70 degrees is hit.
    ('FlameSweep', 1400.0, 2400.0, 20.0, 80.0, 20.0, 2.0, 0.0),
    # 2026-12-23: a claw that turns the dragon 135 degrees toward a player at its flank (Q-035). SIDES and NEAR below complete the rows.
    # The angle starts at 75 degrees: a player who stands still is then at most 60 degrees off on the other side after the turn, so the
    # other claw cannot answer at once. From 60 degrees the dragon ended 75 degrees past the player and swung back with the other claw.
    ('TurnLeftClawSwipe', 800.0, 1000.0, 75.0, 135.0, 1.0, 3.0, 0.0),
    ('TurnRightClawSwipe', 800.0, 1000.0, 75.0, 135.0, 1.0, 3.0, 0.0),
    # A jump back with a fan of fire (Q-040) or into a dive onto the player (Q-043), for a player close in front and, as states of their own,
    # one under the belly. The two attacks have the same places and one cooldown, so only the jump itself tells which one comes. Together
    # they weigh 1.0, as much as a slam, half for each (Q-101; it was 0.7 and 0.3, and the user never saw the dive).
    # ATTACKS, COOLDOWNS, ABOVE_MIN_ANGLE and MOVES below complete the rows.
    ('BackJumpBreath', 0.0, 950.0, 0.0, 60.0, 15.0, 0.5, 0.0),
    ('BackJumpBreathBelly', 0.0, 400.0, 60.0, 180.0, 15.0, 0.5, 0.0),
    ('DiveSlam', 0.0, 950.0, 0.0, 60.0, 15.0, 0.5, 0.0),
    ('DiveSlamBelly', 0.0, 400.0, 60.0, 180.0, 15.0, 0.5, 0.0),
    # 2026-12-24: a leap with three claws at a far player (Q-042). A player who stands anywhere in this range is hit at least once (measured in
    # PIE every metre and 10 degrees). MOVES below completes the row.
    ('RushCombo', 2400.0, 3300.0, 0.0, 30.0, 30.0, 2.0, 0.0),
]
# States whose attack or cooldown tag is not their own name. The attacks that jump back wait for each other.
ATTACKS = {'BackJumpBreathBelly': 'BackJumpBreath', 'DiveSlamBelly': 'DiveSlam'}
COOLDOWNS = {name: 'BackJump' for name in ('BackJumpBreath', 'BackJumpBreathBelly', 'DiveSlam', 'DiveSlamBelly')}
# The minimum angle itself is not in these ranges: it belongs to the state in front.
ABOVE_MIN_ANGLE = {'BackJumpBreathBelly', 'DiveSlamBelly'}
# Attacks that need room for their root motion: direction from the facing (degrees) or TO_TARGET, distance (cm). The distance is the clip's own
# (BossFight.Dragon.AI.BackJumpNeedsTheRoomOfItsClip compares them). For DiveSlam it is the jump alone: where the dive ends depends on where the
# player goes in the seconds after the choice, so the attack shortens its own slide. RushCombo turns toward the player before it leaps, so its
# way is the player's direction, and its distance is the farthest place of the root: the clip comes back 3 m before it ends
# (BossFight.Dragon.AI.RushComboNeedsTheRoomOfItsClip).
TO_TARGET = 'target'
MOVES = {'BackJumpBreath': (180.0, 2450.0), 'DiveSlam': (180.0, 3000.0), 'RushCombo': (TO_TARGET, 2550.0)}
# Patterns for a player on one side of the dragon only: -1 is its left (SignedAngle below 0), 1 its right. The others take both sides.
SIDES = {'TurnLeftClawSwipe': -1, 'TurnRightClawSwipe': 1, 'FlameSweep': 1}
# Closer minimum distances for a part of the row's angles: (min distance, |angle| min, |angle| max), from the hit map measured in PIE every
# 5 degrees and 50 cm (Q-035). A player who stands still is hit everywhere in these ranges. At 135 degrees both claws miss at 700 cm. At
# 600 cm the left claw hits from 75 to 110 degrees and misses from 115 on; its range starts at 80. The right claw's 600 cm stays out: at 90
# degrees it hit in one run and missed in another, because the body pushes the player away.
NEAR = {
    'TurnLeftClawSwipe': [(700.0, 75.0, 130.0), (600.0, 80.0, 110.0)],
    'TurnRightClawSwipe': [(700.0, 75.0, 130.0)],
}
ROAR = next(row for row in PATTERNS if row[0] == 'Roar')
ROAR_COOLDOWN = ROAR[5]
# 2026-12-23: the user's value (Q-032). With no attack for this long and the target within the roar's distance for as long, the dragon
# roars even while Roar is on cooldown. The end of every pattern and of the awakening starts this time again with NO_ATTACK_TAG.
NO_ATTACK_SECONDS = 8.0
NO_ATTACK_TAG = 'Cooldown.Dragon.NoAttack'
# How the dragon leaves a place where it has stayed long (Q-101), the first that fits: a dive, a jump back with fire, a walk.
RELOCATE_PATTERNS = ('DiveSlam', 'DiveSlamBelly', 'BackJumpBreath', 'BackJumpBreathBelly')
# On for Combat.RelocateAfterAwakenSeconds after the awakening: the time that the dragon slept in its place does not count.
RELOCATE_TAG = 'Cooldown.Dragon.Relocate'
# The dragon's last jump back was the breath. It stays on until a dive: the time only has to outlast a fight.
LAST_WAS_BREATH_TAG = 'Cooldown.Dragon.BackJumpBreath'
LAST_WAS_BREATH_SECONDS = {'BackJumpBreath': 3600.0, 'DiveSlam': 0.0}
DWELL_DISTANCES = sorted({max_distance for _, _, max_distance, _, _, _, _, dwell in PATTERNS if dwell > 0.0})
F = lambda p: unreal.find_object(None, p)
SUB = lambda: unreal.get_editor_subsystem(unreal.StateTreeEditingSubsystem)
T = unreal.StateTreeTransitionTrigger
TT = unreal.StateTreeTransitionType
STT = unreal.StateTreeStateType

BOSS = '/Script/BossFight.'
ENGINE = '/Script/StateTreeModule.'


def _tag(name):
    t = unreal.GameplayTag()
    if name:
        t.import_text('(TagName="%s")' % name)
    return t


def _set_instance(st, node_id, **values):
    sub = SUB()
    inst = sub.get_node_instance_data(st, node_id)
    v = inst.get_value()
    for k, x in values.items():
        v.set_editor_property(k, x)
    inst.set_value(v)
    return sub.set_node_instance_data(st, node_id, inst)


def _set_template(st, node_id, **values):
    sub = SUB()
    tmpl = sub.get_node_template_data(st, node_id)
    v = tmpl.get_value()
    for k, x in values.items():
        if k == 'operator':
            x = getattr(type(v.get_editor_property('operator')), x)
        v.set_editor_property(k, x)
    tmpl.set_value(v)
    return sub.set_node_template_data(st, node_id, tmpl)


def _invert(st, node_id):
    # A node's bInvert is not reachable by name from Python on every condition (the engine's Has Tag): use the text form.
    sub = SUB()
    tmpl = sub.get_node_template_data(st, node_id)
    v = tmpl.get_value()
    txt = v.export_text()
    if 'bInvert=False' not in txt or not v.import_text(txt.replace('bInvert=False', 'bInvert=True')):
        raise RuntimeError('cannot invert: ' + txt)
    tmpl.set_value(v)
    return sub.set_node_template_data(st, node_id, tmpl)


def _run_forever(st, node_id):
    # The engine Delay task's instance data is a private struct: set bRunForever through the text form too.
    sub = SUB()
    inst = sub.get_node_instance_data(st, node_id)
    v = inst.get_value()
    txt = v.export_text()
    if 'bRunForever=False' not in txt or not v.import_text(txt.replace('bRunForever=False', 'bRunForever=True')):
        raise RuntimeError('cannot set run forever: ' + txt)
    inst.set_value(v)
    return sub.set_node_instance_data(st, node_id, inst)


def _set_constant(st, node_id, value):
    # The constant consideration's instance data is private to Python as well.
    sub = SUB()
    inst = sub.get_node_instance_data(st, node_id)
    v = inst.get_value()
    if not v.import_text('(Constant=%f)' % value):
        raise RuntimeError('cannot set the constant: ' + v.export_text())
    inst.set_value(v)
    return sub.set_node_instance_data(st, node_id, inst)


def _join_with_or(state, sizes):
    # Joins the state's enter conditions so far into one bracket: (first group OR (second group) OR ...). The sizes count the conditions
    # of each group in order. A group's own conditions stay joined with AND, and so do the conditions added after this. A bracket opens
    # on the node whose next node has a deeper indent (FStateTreeCompiler), so a group's first node has the indent outside its bracket.
    nodes = list(state.get_editor_property('enter_conditions'))
    if len(nodes) != sum(sizes):
        raise RuntimeError('%d conditions for the groups %s' % (len(nodes), sizes))
    index = 0
    for group, size in enumerate(sizes):
        for place in range(size):
            if group:
                # Both are EditDefaultsOnly: set them through the text form, which leaves the node's other properties.
                if not nodes[index].import_text('(ExpressionIndent=%d,ExpressionOperand=%s)' % ((2, 'And') if place else (1, 'Or'))):
                    raise RuntimeError('cannot join: ' + nodes[index].export_text())
            index += 1
    state.set_editor_property('enter_conditions', nodes)


def _set_dwell_distances(st, node_id):
    # The compiler resolves DwellSeconds[i] on this data, so the output needs its elements here too. The task sizes it again on start.
    sub = SUB()
    inst = sub.get_node_instance_data(st, node_id)
    v = inst.get_value()
    if not v.import_text('(DwellDistances=(%s),DwellSeconds=(%s))' % (','.join('%f' % d for d in DWELL_DISTANCES), ','.join('0.0' for _ in DWELL_DISTANCES))):
        raise RuntimeError('cannot set the dwell distances: ' + v.export_text())
    inst.set_value(v)
    return sub.set_node_instance_data(st, node_id, inst)


def _bind(ed, log, target_owner, target_path, source_owner, source_path):
    tgt = ed.resolve_binding_path(target_owner, target_path)
    src = ed.resolve_binding_path(source_owner, source_path)
    res = ed.can_bind(tgt, src, None)
    ok = res.get_editor_property('success')
    log.append('bind %s <- %s: %s %s' % (target_path, source_path, ok, [str(m) for m in res.get_editor_property('messages')]))
    if not ok:
        raise RuntimeError('cannot bind %s <- %s' % (target_path, source_path))
    ed.set_binding(tgt, src, None)


def _clear(st, ed, log):
    # Clears the tree in place. The asset is not deleted, so references to it (BP_Dragon) stay.
    for b in ed.get_bindings(None):
        t = b.get_editor_property('target')
        ed.clear_binding(ed.resolve_binding_path(t.get_editor_property('owner_id'), str(t.get_editor_property('path'))))
    for n in list(ed.get_editor_property('global_tasks')):
        ed.remove_global_task(n.get_editor_property('id'))
    for n in list(ed.get_editor_property('evaluators')):
        ed.remove_evaluator(n.get_editor_property('id'))
    for s in list(ed.get_editor_property('sub_trees')):
        ed.remove_sub_tree(s)
    log.append('cleared: bindings=%d globals=%d subtrees=%d' % (len(ed.get_bindings(None)), len(ed.get_editor_property('global_tasks')),
                                                               len(ed.get_editor_property('sub_trees'))))


def _use_ai_schema(ed, log):
    # A tree made before the boss AI controller has the plain component schema: change it in place, so references stay.
    if not isinstance(ed.get_editor_property('schema'), unreal.StateTreeAIComponentSchema):
        ed.set_editor_property('schema', unreal.new_object(unreal.StateTreeAIComponentSchema, ed))
        log.append('schema changed to StateTreeAIComponentSchema')


def build():
    EAL = unreal.EditorAssetLibrary
    log = []
    sub = SUB()
    if EAL.does_asset_exist(A):
        st = EAL.load_asset(A)
    else:
        f = unreal.StateTreeFactory()
        f.set_editor_property('state_tree_schema_class', unreal.StateTreeAIComponentSchema)
        st = unreal.AssetToolsHelpers.get_asset_tools().create_asset('ST_Dragon', A.rsplit('/', 1)[0], unreal.StateTree, f)
    ed = sub.get_editor_data(st)
    _use_ai_schema(ed, log)
    ed.get_editor_property('schema').set_editor_property('context_actor_class', unreal.load_class(None, BOSS + 'BFBossCharacter'))
    _clear(st, ed, log)

    info = ed.add_global_task(F(BOSS + 'BFStateTreeTask_BossTargetInfo'))
    sub.set_task_considered_for_completion(st, info, False)
    _set_dwell_distances(st, info)

    root = ed.add_sub_tree('Root', STT.STATE)
    has_tag = F(BOSS + 'BFStateTreeCondition_HasOwnedTag')
    fcmp = F(ENGINE + 'StateTreeCompareFloatCondition')
    bcmp = F(ENGINE + 'StateTreeCompareBoolCondition')
    angle = F(BOSS + 'BFStateTreeCondition_AbsoluteAngleCompare')

    def tag_condition(cid, tag, invert=False):
        _set_instance(st, cid, tag=_tag(tag))
        if invert:
            _invert(st, cid)

    def turn_condition(cid):
        _set_template(st, cid, operator='GREATER_OR_EQUAL')
        _bind(ed, log, cid, 'SignedAngle', info, 'SignedAngle')
        _bind(ed, log, cid, 'Threshold', info, 'Locomotion.TurnStartAngle')

    def distance_condition(cid, operator, value):
        _set_template(st, cid, operator=operator)
        _bind(ed, log, cid, 'Left', info, 'Distance')
        _set_instance(st, cid, right=value)

    def angle_condition(cid, operator, value):
        _set_template(st, cid, operator=operator)
        _bind(ed, log, cid, 'SignedAngle', info, 'SignedAngle')
        _set_instance(st, cid, threshold=value)

    def side_condition(cid, side):
        _set_template(st, cid, operator='LESS' if side < 0 else 'GREATER')
        _bind(ed, log, cid, 'Left', info, 'SignedAngle')
        _set_instance(st, cid, right=0.0)

    def dwell_condition(cid, distance, seconds):
        _set_template(st, cid, operator='GREATER_OR_EQUAL')
        _bind(ed, log, cid, 'Left', info, 'DwellSeconds[%d]' % DWELL_DISTANCES.index(distance))
        _set_instance(st, cid, right=seconds)

    def has_target_condition(cid):
        _bind(ed, log, cid, 'bLeft', info, 'bHasTarget')
        _set_instance(st, cid, bRight=True)

    def target_dead_condition(cid, invert=False):
        # Actor is the boss unless it is bound.
        _bind(ed, log, cid, 'Actor', info, 'Target')
        tag_condition(cid, 'State.Dead', invert=invert)

    def living_state(name):
        # A tree started after the boss died (AI off, then on) goes to Dead: no other child of Root can enter.
        state = root.add_child_state(name, STT.STATE)
        tag_condition(state.add_enter_condition(has_tag), 'State.Dead', invert=True)
        return state

    def play_montage(state, clip, loop=False):
        task = state.add_task(F(BOSS + 'BFStateTreeTask_PlayMontage'))
        _set_instance(st, task, montage=unreal.load_asset(MONTAGES + clip), bLoop=loop)
        return task

    def cooldown_task(state, tag, seconds):
        task = state.add_task(F(BOSS + 'BFStateTreeTask_SetTagCooldown'))
        _set_instance(st, task, tag=_tag(tag), seconds=seconds)
        return task

    def grant_tag(state, tag):
        _set_instance(st, state.add_task(F(BOSS + 'BFStateTreeTask_GrantTag')), tag=_tag(tag))

    dormant = living_state('Dormant')
    awaken = living_state('Awaken')
    phase1 = living_state('Phase1')

    grant_tag(dormant, 'State.Dormant')
    play_montage(dormant, 'Stand', loop=True)
    near = dormant.add_transition(T.ON_TICK, TT.GOTO_STATE, awaken, _tag(''))
    within = dormant.add_transition_condition(near, fcmp)
    _set_template(st, within, operator='LESS_OR_EQUAL')
    _bind(ed, log, within, 'Left', info, 'Distance')
    _bind(ed, log, within, 'Right', info, 'Combat.AwakenDistance')
    tag_condition(dormant.add_transition_condition(near, has_tag), 'State.IntroPending', invert=True)
    hurt = dormant.add_transition(T.ON_EVENT, TT.GOTO_STATE, awaken, _tag('Event.Damaged'))
    tag_condition(dormant.add_transition_condition(hurt, has_tag), 'State.IntroPending', invert=True)
    dormant.add_transition(T.ON_EVENT, TT.GOTO_STATE, awaken, _tag('Event.Awaken'))

    grant_tag(awaken, 'State.Awaken')
    play_montage(awaken, 'Equip')
    cooldown_task(awaken, 'Cooldown.Dragon.Roar', ROAR_COOLDOWN)
    cooldown_task(awaken, NO_ATTACK_TAG, NO_ATTACK_SECONDS)
    _bind(ed, log, cooldown_task(awaken, RELOCATE_TAG, 0.0), 'Seconds', info, 'Combat.RelocateAfterAwakenSeconds')
    awaken.add_transition(T.ON_STATE_COMPLETED, TT.GOTO_STATE, phase1, _tag(''))

    phase1.add_transition(T.ON_STATE_COMPLETED, TT.GOTO_STATE, phase1, _tag(''))

    # Phase1 children, checked from the top.
    relocate = phase1.add_child_state('Relocate', STT.STATE)
    target_dead_condition(relocate.add_enter_condition(has_tag), invert=True)
    has_target_condition(relocate.add_enter_condition(bcmp))
    stayed = relocate.add_enter_condition(fcmp)
    _set_template(st, stayed, operator='GREATER_OR_EQUAL')
    _bind(ed, log, stayed, 'Left', info, 'StaySeconds')
    _bind(ed, log, stayed, 'Right', info, 'Combat.RelocateAfterSeconds')
    tag_condition(relocate.add_enter_condition(has_tag), RELOCATE_TAG, invert=True)

    attack = phase1.add_child_state('Attack', STT.STATE)
    attack.set_editor_property('selection_behavior', unreal.StateTreeStateSelectionBehavior.TRY_SELECT_CHILDREN_AT_RANDOM_WEIGHTED_BY_UTILITY)
    target_dead_condition(attack.add_enter_condition(has_tag), invert=True)

    turn = phase1.add_child_state('Turn', STT.STATE)
    target_dead_condition(turn.add_enter_condition(has_tag), invert=True)
    turn_condition(turn.add_enter_condition(angle))
    turn.add_task(F(BOSS + 'BFStateTreeTask_TurnToTarget'))

    approach = phase1.add_child_state('Approach', STT.STATE)
    target_dead_condition(approach.add_enter_condition(has_tag), invert=True)
    has_target_condition(approach.add_enter_condition(bcmp))
    far = approach.add_enter_condition(fcmp)
    _set_template(st, far, operator='GREATER')
    _bind(ed, log, far, 'Left', info, 'Distance')
    _bind(ed, log, far, 'Right', info, 'Combat.ApproachStartDistance')
    walk = approach.add_task(F(BOSS + 'BFStateTreeTask_ApproachTarget'))
    _bind(ed, log, walk, 'StopDistance', info, 'Combat.ApproachStopDistance')
    wait = phase1.add_child_state('Wait', STT.STATE)
    to_wait = approach.add_transition(T.ON_TICK, TT.GOTO_STATE, wait, _tag(''))
    target_dead_condition(approach.add_transition_condition(to_wait, has_tag))
    approach.add_transition(T.ON_TICK, TT.GOTO_STATE, attack, _tag(''))
    to_turn = approach.add_transition(T.ON_TICK, TT.GOTO_STATE, turn, _tag(''))
    turn_condition(approach.add_transition_condition(to_turn, angle))

    _bind(ed, log, wait.add_task(F(ENGINE + 'StateTreeDelayTask')), 'Duration', info, 'Combat.ReselectSeconds')

    recover = phase1.add_child_state('Recover', STT.STATE)
    pause = recover.add_task(F(ENGINE + 'StateTreeDelayTask'))
    _bind(ed, log, pause, 'Duration', info, 'Combat.RecoverSeconds')
    _bind(ed, log, pause, 'RandomDeviation', info, 'Combat.RecoverDeviationSeconds')

    def room_condition(cid, direction, distance, invert=False):
        _set_instance(st, cid, direction=direction, distance=distance)
        if invert:
            _invert(st, cid)

    def pattern_state(parent, name, row, when_idle=False):
        pattern_name, min_distance, max_distance, min_angle, max_angle, cooldown, weight, dwell = row
        attack_name = ATTACKS.get(pattern_name, pattern_name)
        cooldown_tag = 'Cooldown.Dragon.' + COOLDOWNS.get(pattern_name, pattern_name)
        pattern = parent.add_child_state(name, STT.STATE)
        pattern.set_editor_property('weight', weight)
        if min_distance > 0.0:
            distance_condition(pattern.add_enter_condition(fcmp), 'GREATER_OR_EQUAL', min_distance)
        for near_distance, near_min_angle, near_max_angle in NEAR.get(pattern_name, ()):
            distance_condition(pattern.add_enter_condition(fcmp), 'GREATER_OR_EQUAL', near_distance)
            angle_condition(pattern.add_enter_condition(angle), 'GREATER_OR_EQUAL', near_min_angle)
            angle_condition(pattern.add_enter_condition(angle), 'LESS_OR_EQUAL', near_max_angle)
        if pattern_name in NEAR:
            _join_with_or(pattern, [1] + [3] * len(NEAR[pattern_name]))
        if pattern_name in SIDES:
            side_condition(pattern.add_enter_condition(fcmp), SIDES[pattern_name])
        distance_condition(pattern.add_enter_condition(fcmp), 'LESS_OR_EQUAL', max_distance)
        if min_angle > 0.0:
            angle_condition(pattern.add_enter_condition(angle), 'GREATER' if pattern_name in ABOVE_MIN_ANGLE else 'GREATER_OR_EQUAL', min_angle)
        if max_angle < 180.0:
            angle_condition(pattern.add_enter_condition(angle), 'LESS_OR_EQUAL', max_angle)
        if when_idle:
            dwell_condition(pattern.add_enter_condition(fcmp), max_distance, NO_ATTACK_SECONDS)
            tag_condition(pattern.add_enter_condition(has_tag), NO_ATTACK_TAG, invert=True)
        elif dwell > 0.0:
            dwell_condition(pattern.add_enter_condition(fcmp), max_distance, dwell)
        tag_condition(pattern.add_enter_condition(has_tag), cooldown_tag, invert=not when_idle)
        if parent is attack:
            _set_constant(st, pattern.add_consideration(F(ENGINE + 'StateTreeConstantConsideration')), 1.0)
        action = pattern
        if attack_name in MOVES:
            direction, distance = MOVES[attack_name]
            to_target = direction == TO_TARGET
            action = pattern.add_child_state('LeapAtTarget' if to_target else 'JumpBack', STT.STATE)
            can_reach = F(BOSS + 'BFStateTreeCondition_CanReachInArena')
            if attack_name == 'BackJumpBreath':
                tag_condition(action.add_enter_condition(has_tag), LAST_WAS_BREATH_TAG, invert=True)
                room_condition(action.add_enter_condition(can_reach), *MOVES['DiveSlam'], invert=True)
                _join_with_or(action, [1, 1])
            room = action.add_enter_condition(can_reach)
            room_condition(room, 0.0 if to_target else direction, distance)
            if to_target:
                _bind(ed, log, room, 'Direction', info, 'SignedAngle')
        activate = action.add_task(F(BOSS + 'BFStateTreeTask_ActivateAttack'))
        _set_instance(st, activate, attack=unreal.load_asset(DATA + 'DA_Dragon_Attack_' + attack_name))
        _bind(ed, log, activate, 'Target', info, 'Target')
        cooldown_task(action, cooldown_tag, cooldown)
        cooldown_task(action, NO_ATTACK_TAG, NO_ATTACK_SECONDS)
        if attack_name in LAST_WAS_BREATH_SECONDS:
            cooldown_task(action, LAST_WAS_BREATH_TAG, LAST_WAS_BREATH_SECONDS[attack_name])
        action.add_transition(T.ON_STATE_COMPLETED, TT.GOTO_STATE, recover, _tag(''))

    for row in PATTERNS:
        pattern_state(attack, row[0], row)
    pattern_state(attack, 'RoarWhenIdle', ROAR, when_idle=True)

    rows = {row[0]: row for row in PATTERNS}
    for name in RELOCATE_PATTERNS:
        pattern_state(relocate, 'Relocate' + name, rows[name])
    leave = relocate.add_child_state('RelocateWalk', STT.STATE)
    pick = leave.add_task(F(BOSS + 'BFStateTreeTask_PickOpenPlace'))
    _bind(ed, log, pick, 'Target', info, 'Target')
    for name, value in (('Distance', 'WalkDistance'), ('HeadReach', 'HeadReach'), ('SideDistance', 'SideDistance'), ('MaxAngle', 'WalkMaxAngle'),
                        ('WideMaxAngle', 'WalkWideAngle')):
        _bind(ed, log, pick, name, info, 'Combat.Relocate' + value)
    aim = leave.add_child_state('RelocateAim', STT.STATE)
    face = leave.add_child_state('RelocateTurn', STT.STATE)
    go = leave.add_child_state('RelocateStep', STT.STATE)
    # A walk stops at once when the player dies. A turn plays to its end first.
    for state, trigger in ((aim, T.ON_TICK), (face, T.ON_STATE_COMPLETED), (go, T.ON_TICK)):
        to_wait = state.add_transition(trigger, TT.GOTO_STATE, wait, _tag(''))
        target_dead_condition(state.add_transition_condition(to_wait, has_tag))
    to_face = aim.add_transition(T.ON_TICK, TT.GOTO_STATE, face, _tag(''))
    aside = aim.add_transition_condition(to_face, angle)
    _set_template(st, aside, operator='GREATER_OR_EQUAL')
    _bind(ed, log, aside, 'SignedAngle', pick, 'SignedAngle')
    _bind(ed, log, aside, 'Threshold', info, 'Locomotion.TurnStartAngle')
    aim.add_transition(T.ON_TICK, TT.GOTO_STATE, go, _tag(''))
    _bind(ed, log, face.add_task(F(BOSS + 'BFStateTreeTask_TurnToPlace')), 'Place', pick, 'Place')
    face.add_transition(T.ON_STATE_COMPLETED, TT.GOTO_STATE, go, _tag(''))
    walk = go.add_task(F(BOSS + 'BFStateTreeTask_WalkToPlace'))
    _bind(ed, log, walk, 'Place', pick, 'Place')
    _bind(ed, log, walk, 'MaxWalkSeconds', info, 'Combat.RelocateWalkMaxSeconds')
    cooldown_task(go, NO_ATTACK_TAG, NO_ATTACK_SECONDS)
    go.add_transition(T.ON_STATE_COMPLETED, TT.GOTO_STATE, turn, _tag(''))
    go.add_transition(T.ON_STATE_COMPLETED, TT.GOTO_STATE, phase1, _tag(''))

    dead = root.add_child_state('Dead', STT.STATE)
    sub.set_task_considered_for_completion(st, play_montage(dead, 'Death'), False)
    # A state without a running task completes and Root would select Dead again.
    _run_forever(st, dead.add_task(F(ENGINE + 'StateTreeDelayTask')))
    death = root.add_transition(T.ON_EVENT, TT.GOTO_STATE, dead, _tag('Event.Death'))
    # The death cancels the attack in the same frame, so Phase1's completion transition and this one meet in one tick.
    root.set_transition_priority(death, unreal.StateTreeTransitionPriority.HIGH)

    sub.mark_as_modified(st)
    res = sub.compile_with_result(st)
    log.append('compile success=%s' % res.get_editor_property('success'))
    for m in res.get_editor_property('messages'):
        log.append('  msg %s' % m.export_text())
    if not res.get_editor_property('success'):
        raise RuntimeError('\n'.join(log))
    log.append('saved %s' % EAL.save_asset(A, only_if_is_dirty=False))
    text = dump()
    with open(unreal.Paths.combine([unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), DUMP_FILE]), 'w', encoding='utf-8', newline='\n') as f:
        f.write(text + '\n')
    return {'log': log, 'dump': text}


GUID_RE = re.compile(r'[0-9A-Fa-f]{32}')
# Indices the compiler fills in. They say nothing about the authored tree.
COMPILED_RE = re.compile(r',BindingsBatch=.*$')


def dump():
    st = unreal.load_asset(A)
    ed = SUB().get_editor_data(st)
    names = {}
    lines = []

    def gid(g):
        return unreal.GuidLibrary.conv_guid_to_string(g).upper()

    def node_line(kind, n):
        names[gid(n.get_editor_property('id'))] = '%s#%s' % (kind, len(names))
        node = n.get_editor_property('node')
        inst = n.get_editor_property('instance')
        return '%s %s node=%s inst=%s' % (names[gid(n.get_editor_property('id'))], node.get_struct_type().get_name() if node.is_valid() else None,
                                          COMPILED_RE.sub(')', node.get_value().export_text()) if node.is_valid() else '',
                                          inst.get_value().export_text() if inst.is_valid() else '')

    def join(c):
        # Only a condition in a bracket or joined with OR says so.
        operand, indent = c.get_editor_property('expression_operand').name, c.get_editor_property('expression_indent')
        return '' if operand == 'AND' and indent == 0 else '%s indent=%d ' % (operand, indent)

    lines.append('schema %s ctx=%s' % (ed.get_editor_property('schema').get_class().get_name(),
                                      ed.get_editor_property('schema').get_editor_property('context_actor_class').get_path_name()))
    for n in ed.get_editor_property('global_tasks'):
        lines.append(node_line('global', n))

    def walk(s, depth):
        pad = '  ' * depth
        names[gid(s.get_editor_property('id'))] = 'state:' + str(s.get_editor_property('name'))
        p = s.get_editor_property('parameters')
        names[gid(p.get_editor_property('id'))] = 'params:' + str(s.get_editor_property('name'))
        lines.append('%s%s type=%s selection=%s weight=%s' % (pad, s.get_editor_property('name'), s.get_editor_property('type').name,
                                                            s.get_editor_property('selection_behavior').name, s.get_editor_property('weight')))
        for c in s.get_editor_property('enter_conditions'):
            lines.append(pad + '  ' + join(c) + node_line('cond', c))
        for c in s.get_editor_property('considerations'):
            lines.append(pad + '  ' + node_line('consideration', c))
        for t in s.get_editor_property('tasks'):
            lines.append(pad + '  ' + node_line('task', t))
        for tr in s.get_editor_property('transitions'):
            lines.append(pad + '  trans trigger=%s to=%s priority=%s event=%s' % (
                tr.get_editor_property('trigger').name, tr.get_editor_property('state').get_editor_property('name'),
                tr.get_editor_property('priority').name, tr.get_editor_property('required_event').get_editor_property('tag').export_text()))
            for c in tr.get_editor_property('conditions'):
                lines.append(pad + '    ' + node_line('tcond', c))
        for c in s.get_editor_property('children'):
            walk(c, depth + 1)

    for s in ed.get_editor_property('sub_trees'):
        walk(s, 0)
    for b in ed.get_bindings(None):
        lines.append('bind %s@%s <- %s@%s' % (b.get_editor_property('target').get_editor_property('path'),
                                              gid(b.get_editor_property('target').get_editor_property('owner_id')),
                                              b.get_editor_property('source').get_editor_property('path'),
                                              gid(b.get_editor_property('source').get_editor_property('owner_id'))))
    text = '\n'.join(lines)
    return GUID_RE.sub(lambda m: names.get(m.group(0).upper(), 'guid?'), text)

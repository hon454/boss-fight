# Builds ST_Dragon, the dragon's StateTree (spec 2026-12-12-boss-statetree-redesign, "새 트리 구조"). This file is the text
# source of the tree: one run clears the asset in place and rebuilds it, so BP_Dragon keeps its reference.
# Run in the editor (execute_python):
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> rebuilds, compiles, saves, returns log + dump
#   g['dump']()                                                         -> text dump without GUIDs, for comparing two runs
#
# Tree:
#   global task  Boss Target Info -> Target, Distance, SignedAngle, Combat (DA_Dragon_Combat), Locomotion (DA_Dragon_Locomotion)
#   Root                      OnEvent(Event.Death, High) -> Dead
#   |- Phase1  Linked -> Engage, PatternSet = DA_Dragon_Patterns_Phase1. Enter: not Has Owned Tag(State.Dead). OnStateCompleted -> Phase1
#   |- Dead    task: Delay(run forever). Does nothing; without a running task the state would complete and re-enter every tick
#   Engage (Subtree, parameter PatternSet: BFBossPatternSet)
#   |- Recover   enter: Has Owned Tag(State.Boss.Recovering)                       task: Recover
#   |- Attack    enter: Has Eligible Pattern(PatternSet, Target, Distance, SignedAngle)
#   |            tasks: Select Pattern (same inputs, not considered for completion) -> Activate Attack(Attack <- Select Pattern.Attack)
#   |- Turn      enter: Absolute Angle Compare(SignedAngle >= Locomotion.TurnStartAngle)   task: Turn To Target
#   |- Approach  enter: Float Compare(Distance > Combat.ApproachStartDistance)
#   |            task: Approach Target(Combat.ApproachStopDistance, Combat.ApproachStopTravel)
#   |            OnTick: Has Eligible Pattern -> Attack; Absolute Angle Compare(SignedAngle >= TurnStartAngle) -> Turn
#   |- Wait      task: Delay(Duration <- Combat.ReselectSeconds)
# No threshold number is written in the tree: every threshold is bound to a field of a settings asset.
# The Recovery time and the pattern come from the boss's seeded random stream (Recover, Select Pattern), not from engine Random nodes.
# The tag conditions read the boss's tags when they are tested (Has Owned Tag). The engine's Has Tag reads a container that the
# global task would copy at the start of the tick: Recover clears its tag and Phase1 picks again in the same tick, so the
# copy still held the tag and Recover ran twice (impl PIE 2026-12-12, impl/pie/front_full.log).
# Node layout: the StateTree editor draws its states as an outline and its hierarchy graph places nodes itself
# (UHierarchyGraph::ComputeLayout). No position is stored, so this script sets none.
import re
import unreal

A = '/Game/_BossFight/Dragon/AI/ST_Dragon'
PATTERNS = '/Game/_BossFight/Dragon/Data/DA_Dragon_Patterns_Phase1'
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


def _bind(ed, log, target_owner, target_path, source_owner, source_path):
    tgt = ed.resolve_binding_path(target_owner, target_path)
    src = ed.resolve_binding_path(source_owner, source_path)
    res = ed.can_bind(tgt, src, None)
    ok = res.get_editor_property('success')
    log.append('bind %s <- %s: %s %s' % (target_path, source_path, ok, [str(m) for m in res.get_editor_property('messages')]))
    if not ok:
        raise RuntimeError('cannot bind %s <- %s' % (target_path, source_path))
    ed.set_binding(tgt, src, None)


def _override_param(state, name, value, log):
    # FStateTreeStateParameters.PropertyOverrides is not exposed to Python: set the value, then import the text form with
    # the property's ID in PropertyOverrides, as the details panel's override checkbox does (premise check 2026-12-12).
    p = state.get_editor_property('parameters')
    b = p.get_editor_property('parameters')
    b.set_property_value(name, value)
    p.set_editor_property('parameters', b)
    pid = unreal.GuidLibrary.conv_guid_to_string(b.find_property_desc(name).get_editor_property('id'))
    txt = re.sub(r'PropertyOverrides=\([^)]*\)|PropertyOverrides=', 'PropertyOverrides=(%s)' % pid, p.export_text(), count=1)
    if not p.import_text(txt):
        raise RuntimeError(txt)
    state.set_editor_property('parameters', p)
    log.append('override %s' % name)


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


def build():
    EAL = unreal.EditorAssetLibrary
    log = []
    sub = SUB()
    if EAL.does_asset_exist(A):
        st = EAL.load_asset(A)
    else:
        f = unreal.StateTreeFactory()
        f.set_editor_property('state_tree_schema_class', unreal.StateTreeComponentSchema)
        st = unreal.AssetToolsHelpers.get_asset_tools().create_asset('ST_Dragon', A.rsplit('/', 1)[0], unreal.StateTree, f)
    ed = sub.get_editor_data(st)
    ed.get_editor_property('schema').set_editor_property('context_actor_class', unreal.load_class(None, BOSS + 'BFBossCharacter'))
    _clear(st, ed, log)

    info = ed.add_global_task(F(BOSS + 'BFStateTreeTask_BossTargetInfo'))
    sub.set_task_considered_for_completion(st, info, False)

    root = ed.add_sub_tree('Root', STT.STATE)
    engage = ed.add_sub_tree('Engage', STT.SUBTREE)
    params = engage.get_editor_property('parameters')
    bag = params.get_editor_property('parameters')
    bag.add_property('PatternSet', unreal.PropertyBagPropertyType.OBJECT, unreal.BFBossPatternSet.static_class())
    params.set_editor_property('parameters', bag)
    engage.set_editor_property('parameters', params)
    engage_params = engage.get_editor_property('parameters').get_editor_property('id')

    has_tag = F(BOSS + 'BFStateTreeCondition_HasOwnedTag')
    fcmp = F(ENGINE + 'StateTreeCompareFloatCondition')
    angle = F(BOSS + 'BFStateTreeCondition_AbsoluteAngleCompare')
    eligible = F(BOSS + 'BFStateTreeCondition_HasEligiblePattern')

    def tag_condition(cid, tag, invert=False):
        _set_instance(st, cid, tag=_tag(tag))
        if invert:
            _invert(st, cid)

    def target_inputs(node):
        _bind(ed, log, node, 'PatternSet', engage_params, 'PatternSet')
        _bind(ed, log, node, 'Target', info, 'Target')
        _bind(ed, log, node, 'Distance', info, 'Distance')
        _bind(ed, log, node, 'SignedAngle', info, 'SignedAngle')

    def turn_condition(cid):
        _set_template(st, cid, operator='GREATER_OR_EQUAL')
        _bind(ed, log, cid, 'SignedAngle', info, 'SignedAngle')
        _bind(ed, log, cid, 'Threshold', info, 'Locomotion.TurnStartAngle')

    # Engage children, checked from the top.
    recover = engage.add_child_state('Recover', STT.STATE)
    recover.add_task(F(BOSS + 'BFStateTreeTask_Recover'))
    tag_condition(recover.add_enter_condition(has_tag), 'State.Boss.Recovering')

    attack = engage.add_child_state('Attack', STT.STATE)
    target_inputs(attack.add_enter_condition(eligible))
    select = attack.add_task(F(BOSS + 'BFStateTreeTask_SelectPattern'))
    target_inputs(select)
    sub.set_task_considered_for_completion(st, select, False)
    activate = attack.add_task(F(BOSS + 'BFStateTreeTask_ActivateAttack'))
    _bind(ed, log, activate, 'Attack', select, 'Attack')
    _bind(ed, log, activate, 'Target', info, 'Target')

    turn = engage.add_child_state('Turn', STT.STATE)
    turn_condition(turn.add_enter_condition(angle))
    turn.add_task(F(BOSS + 'BFStateTreeTask_TurnToTarget'))

    approach = engage.add_child_state('Approach', STT.STATE)
    far = approach.add_enter_condition(fcmp)
    _set_template(st, far, operator='GREATER')
    _bind(ed, log, far, 'Left', info, 'Distance')
    _bind(ed, log, far, 'Right', info, 'Combat.ApproachStartDistance')
    walk = approach.add_task(F(BOSS + 'BFStateTreeTask_ApproachTarget'))
    _bind(ed, log, walk, 'StopDistance', info, 'Combat.ApproachStopDistance')
    _bind(ed, log, walk, 'StopTravel', info, 'Combat.ApproachStopTravel')
    to_attack = approach.add_transition(T.ON_TICK, TT.GOTO_STATE, attack, _tag(''))
    target_inputs(approach.add_transition_condition(to_attack, eligible))
    to_turn = approach.add_transition(T.ON_TICK, TT.GOTO_STATE, turn, _tag(''))
    turn_condition(approach.add_transition_condition(to_turn, angle))

    wait = engage.add_child_state('Wait', STT.STATE)
    delay = wait.add_task(F(ENGINE + 'StateTreeDelayTask'))
    _bind(ed, log, delay, 'Duration', info, 'Combat.ReselectSeconds')

    # Phase1 runs Engage with the phase 1 patterns and goes back to itself when Engage's state ends, so Engage picks again.
    phase1 = root.add_child_state('Phase1', STT.LINKED)
    link = unreal.StateTreeStateLink()
    txt = '(Name="Engage",ID=%s,LinkType=GotoState)' % unreal.GuidLibrary.conv_guid_to_string(engage.get_editor_property('id'))
    if not link.import_text(txt):
        raise RuntimeError(txt)
    phase1.set_editor_property('linked_subtree', link)
    p1 = phase1.get_editor_property('parameters')
    b1 = p1.get_editor_property('parameters')
    if not b1.has_property('PatternSet'):
        b1.add_property('PatternSet', unreal.PropertyBagPropertyType.OBJECT, unreal.BFBossPatternSet.static_class())
    p1.set_editor_property('parameters', b1)
    phase1.set_editor_property('parameters', p1)
    _override_param(phase1, 'PatternSet', unreal.load_asset(PATTERNS), log)
    # A tree started after the boss died (Sandbox AI off, then on) goes to Dead instead of Phase1.
    tag_condition(phase1.add_enter_condition(has_tag), 'State.Dead', invert=True)
    phase1.add_transition(T.ON_STATE_COMPLETED, TT.GOTO_STATE, phase1, _tag(''))

    dead = root.add_child_state('Dead', STT.STATE)
    # A state without a running task completes at once and Root would select Dead again every tick.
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
    if 'PatternSet=None' in phase1.get_editor_property('parameters').export_text():
        raise RuntimeError('Phase1 PatternSet lost after compile')
    log.append('saved %s' % EAL.save_asset(A, only_if_is_dirty=False))
    return {'log': log, 'dump': dump()}


GUID_RE = re.compile(r'[0-9A-Fa-f]{32}')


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
        return '%s %s node=%s inst=%s' % (kind, node.get_struct_type().get_name() if node.is_valid() else None,
                                          node.get_value().export_text() if node.is_valid() else '',
                                          inst.get_value().export_text() if inst.is_valid() else '')

    lines.append('schema %s ctx=%s' % (ed.get_editor_property('schema').get_class().get_name(),
                                      ed.get_editor_property('schema').get_editor_property('context_actor_class')))
    for n in ed.get_editor_property('global_tasks'):
        lines.append(node_line('global', n))

    def walk(s, depth):
        pad = '  ' * depth
        names[gid(s.get_editor_property('id'))] = 'state:' + str(s.get_editor_property('name'))
        p = s.get_editor_property('parameters')
        names[gid(p.get_editor_property('id'))] = 'params:' + str(s.get_editor_property('name'))
        lines.append('%s%s type=%s linked=%s params=%s' % (pad, s.get_editor_property('name'), s.get_editor_property('type'),
                                                         s.get_editor_property('linked_subtree').get_editor_property('name'),
                                                         p.export_text()))
        for c in s.get_editor_property('enter_conditions'):
            lines.append(pad + '  ' + node_line('cond', c))
        for t in s.get_editor_property('tasks'):
            lines.append(pad + '  ' + node_line('task', t))
        for tr in s.get_editor_property('transitions'):
            lines.append(pad + '  trans trigger=%s to=%s priority=%s event=%s' % (
                tr.get_editor_property('trigger'), tr.get_editor_property('state').get_editor_property('name'),
                tr.get_editor_property('priority'), tr.get_editor_property('required_event').get_editor_property('tag').export_text()))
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

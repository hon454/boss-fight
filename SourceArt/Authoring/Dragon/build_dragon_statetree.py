# Builds ST_Dragon (StateTreeComponentSchema on ABFBossCharacter) per s5-draft design 7.6.
# Python parts only: create(), transitions(), assign(). Toolset calls (states, tasks, conditions, compile) are made from MCP.
import unreal
P = '/Game/_BossFight/Dragon/AI'
A = P + '/ST_Dragon'

def create():
    EAL = unreal.EditorAssetLibrary
    if EAL.does_asset_exist(A):
        st = EAL.load_asset(A)
    else:
        f = unreal.StateTreeFactory()
        f.set_editor_property('state_tree_schema_class', unreal.StateTreeComponentSchema)
        st = unreal.AssetToolsHelpers.get_asset_tools().create_asset('ST_Dragon', P, unreal.StateTree, f)
    sub = unreal.get_editor_subsystem(unreal.StateTreeEditingSubsystem)
    ed = sub.get_editor_data(st)
    sch = ed.get_editor_property('schema')
    with unreal.ScopedEditorTransaction('schema'):
        sch.set_editor_property('context_actor_class', unreal.load_class(None, '/Script/BossFight.BFBossCharacter'))
    sub.mark_as_modified(st)
    return str(sch.get_editor_property('context_actor_class'))

def transitions():
    st = unreal.load_asset(A)
    sub = unreal.get_editor_subsystem(unreal.StateTreeEditingSubsystem)
    ed = sub.get_editor_data(st)
    root = ed.get_editor_property('sub_trees')[0]
    G = lambda: unreal.GuidLibrary.conv_guid_to_string(unreal.GuidLibrary.new_guid())
    rid = unreal.GuidLibrary.conv_guid_to_string(root.get_editor_property('id'))
    out = []
    with unreal.ScopedEditorTransaction('transitions'):
        for c in root.get_editor_property('children'):
            txt = '(Trigger=OnStateCompleted,State=(Name="Root",ID=%s,LinkType=GotoState),ID=%s,Priority=Normal,bTransitionEnabled=True)' % (rid, G())
            t = unreal.StateTreeTransition()
            if not t.import_text(txt):
                raise RuntimeError(txt)
            c.set_editor_property('transitions', [t])
            out.append(str(c.get_editor_property('name')))
    sub.mark_as_modified(st)
    return out

def assign():
    bp = unreal.load_asset('/Game/_BossFight/Dragon/BP_Dragon')
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('ai_state_tree', unreal.load_asset(A))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    return str(cdo.get_editor_property('ai_state_tree'))


# Toolset steps, run from MCP execute_python after create() (call_tool is available there):
#   TS = 'state_tree_toolset.state_tree.StateTreeToolset.'
#   ST = {'refPath': A + '.ST_Dragon'}
#   root = (await call_tool(TS + 'get_root_states', state_tree=ST))[0]
#   for name, task, check in PLAN:
#       s = await call_tool(TS + 'add_child_state', state_tree=ST, parent=root, name=name, state_type='State')
#       await call_tool(TS + 'add_task', state_tree=ST, state=s, task_struct={'refPath': '/Script/BossFight.' + task})
#       if check:
#           cid = await call_tool(TS + 'add_enter_condition', state_tree=ST, state=s, condition_struct={'refPath': '/Script/BossFight.BFStateTreeCondition_Boss'})
#           await call_tool(TS + 'set_node_template_data', state_tree=ST, node_id=cid, node_data={'_structType': '/Script/BossFight.BFStateTreeCondition_Boss', 'check': check})
#   transitions(); await call_tool(TS + 'compile', state_tree=ST); then save, reload, assign().
PLAN = [('Recover', 'BFStateTreeTask_BossRecover', 'NeedsRecovery'),
        ('Attack', 'BFStateTreeTask_BossAttack', 'HasEligiblePattern'),
        ('Turn', 'BFStateTreeTask_BossTurn', 'NeedsTurn'),
        ('Approach', 'BFStateTreeTask_BossApproach', 'NeedsApproach'),
        ('Wait', 'BFStateTreeTask_BossWait', None)]

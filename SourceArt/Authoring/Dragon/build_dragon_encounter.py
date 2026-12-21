# Builds the montages of the dragon's encounter states (옛 스펙 2026-12-14-dragon-combat-ai): Dormant, Awaken and Dead of
# ST_Dragon play them. Run it before build_dragon_statetree.py, which points the states at them.
# Run in the editor (execute_python):
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> builds and saves the montages, returns their values
#   result = await g['insert_dead_blending'](call_tool)   -> the ABP_Dragon node the blend of the death needs, after build_dragon_lookat.py
#
# The montages play the original clips. Their root does not move, so there is no root motion copy as the attacks have.
# Measured on 2026-12-14 (mean and maximum distance between the bones of two poses):
#   Stand    4.958 s  coiled and breathing. Its first and last pose are the first pose of Equip.
#   Equip   12.125 s  uncoils, rises and roars. Its last pose is the first pose of BattleReady, the idle clip of ABP_Dragon.
#   Death    7.083 s  starts in the first pose of BattleReady and ends on the ground. The montage plays it from DEATH_START.
#   sleep    5.125 s  not used: it lies down from standing to coiled. First against last pose: 806 cm mean, 3249 cm maximum.
import unreal

EAL = unreal.EditorAssetLibrary
CLIPS = '/Game/Fab/UltimateDragonBoss/Animations/AS_Dragon_'
MONTAGES = '/Game/_BossFight/Dragon/Montages'
# clip, auto blend out. Death has none: the montage stops on its last pose.
ENCOUNTER = [('Stand', True), ('Equip', True), ('Death', False)]


ANIM_BLUEPRINT = '/Game/_BossFight/Dragon/ABP_Dragon'
# The death clip staggers for 5 s before it falls. The montage starts it at the last rise of the head (clip seconds), and the pose the
# dragon died in blends into it over DEATH_BLEND_IN seconds. A later start puts the front feet under the floor while it blends (Q-026).
DEATH_START = 4.4
DEATH_BLEND_IN = 1.0


def montage(clip, auto_blend_out):
    name = 'AM_Dragon_' + clip
    path = MONTAGES + '/' + name
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
    else:
        seq = unreal.load_asset(CLIPS + clip)
        f = unreal.AnimMontageFactory()
        f.set_editor_property('source_animation', seq)
        f.set_editor_property('target_skeleton', seq.get_editor_property('skeleton'))
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MONTAGES, unreal.AnimMontage, f)
    m.set_editor_property('enable_auto_blend_out', auto_blend_out)
    return m


def fall_montage():
    m = montage('Death', False)
    seq = unreal.load_asset(CLIPS + 'Death')
    tracks = m.get_editor_property('slot_anim_tracks')
    track = tracks[0]
    anim_track = track.get_editor_property('anim_track')
    segment = unreal.AnimSegment()
    segment.import_text('(AnimReference="%s",StartPos=0.0,AnimStartTime=%f,AnimEndTime=%f,AnimPlayRate=1.0,LoopingCount=1)' % (
        seq.get_path_name(), DEATH_START, seq.get_play_length()))
    anim_track.set_editor_property('anim_segments', [segment])
    track.set_editor_property('anim_track', anim_track)
    tracks[0] = track
    m.set_editor_property('slot_anim_tracks', tracks)
    # One section over the new length: setting the segments from Python leaves the length of the montage as it was.
    if not unreal.BFAnimationAuthoringLibrary.set_montage_sections(m, ['Default'], [0.0], ['None']):
        raise RuntimeError('set_montage_sections failed on ' + m.get_path_name())
    blend = m.get_editor_property('blend_in')
    blend.set_editor_property('blend_time', DEATH_BLEND_IN)
    m.set_editor_property('blend_in', blend)
    m.set_editor_property('blend_mode_in', unreal.MontageBlendMode.INERTIALIZATION)
    return m


async def insert_dead_blending(call_tool):
    # The node after the montage slot of ABP_Dragon that serves the inertialization request of AM_Dragon_Death. It passes every
    # other pose through. It goes between the slot and whatever the slot feeds, so it runs after build_dragon_lookat.py. A node that is
    # left out of that path is removed and made again.
    tools = 'BlueprintToolsets.BlueprintToolset.'
    pin = lambda node, index, direction: {'node': {'refPath': node}, 'indexId': index, 'direction': direction}
    blueprint = unreal.load_asset(ANIM_BLUEPRINT)
    graph_path = blueprint.get_path_name() + ':AnimGraph'
    nodes = [n['refPath'] for n in await call_tool(tools + 'FindNodes', graph={'refPath': graph_path})]
    async def fed_by(node):
        info = (await call_tool(tools + 'GetNodeInfos', nodes=[{'refPath': node}]))[0]
        return info['outputPins'][0]['connectedPins']

    slot = next(n for n in nodes if 'AnimGraphNode_Slot' in n)
    old = [n for n in nodes if 'AnimGraphNode_DeadBlending' in n]
    slot_feeds = await fed_by(slot)
    if len(old) == 1 and any(p['node']['refPath'] == old[0] for p in slot_feeds) and await fed_by(old[0]):
        return 'already there'
    # What the slot feeds, straight or through an old node.
    targets = [p for p in slot_feeds if p['node']['refPath'] not in old]
    for n in old:
        targets += [p for p in await fed_by(n) if p['node']['refPath'] not in old]
    if not targets:
        raise RuntimeError('the slot of ABP_Dragon feeds nothing; run insert_lookat_node of build_dragon_lookat.py first')
    fed = targets[0]
    for n in old:
        await call_tool(tools + 'DeleteNode', node={'refPath': n})
    node = unreal.BFAnimationAuthoringLibrary.add_anim_graph_node(unreal.find_object(None, graph_path), unreal.AnimGraphNode_DeadBlending, unreal.Vector2D(-60, -120))
    for p in await fed_by(slot):
        await call_tool(tools + 'DisconnectPins', outputPin=pin(slot, 0, 'EGPD_Output'), inputPin=p)
    await call_tool(tools + 'ConnectPins', outputPin=pin(slot, 0, 'EGPD_Output'), inputPin=pin(node.get_path_name(), 0, 'EGPD_Input'))
    await call_tool(tools + 'ConnectPins', outputPin=pin(node.get_path_name(), 0, 'EGPD_Output'), inputPin=fed)
    compiled = await call_tool(tools + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    return {'compiled': compiled, 'fed': fed, 'saved': EAL.save_loaded_asset(blueprint, False)}


def build():
    res = {}
    for clip, auto_blend_out in ENCOUNTER:
        m = fall_montage() if clip == 'Death' else montage(clip, auto_blend_out)
        res[m.get_name()] = {
            'length': m.get_play_length(), 'auto_blend_out': m.get_editor_property('enable_auto_blend_out'),
            'blend_in': m.get_editor_property('blend_in').get_editor_property('blend_time'),
            'blend_out': m.get_editor_property('blend_out').get_editor_property('blend_time'),
            'slots': [str(t.get_editor_property('slot_name')) for t in m.get_editor_property('slot_anim_tracks')],
            'saved': EAL.save_loaded_asset(m, False)}
    return res

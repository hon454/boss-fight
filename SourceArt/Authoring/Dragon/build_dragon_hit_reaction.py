# Makes the dragon flinch where it is hit (spec Q-061-dragon-hit-reaction-pose, ADR 0034): the data asset with the parts and their
# strength, the two nodes at the end of ABP_Dragon, and the reference in BP_Dragon. The nodes stand after the look-at rig, so the rig
# never sees the flinch:
#   look-at rig -> Local To Component -> BF Boss Flinch -> BF Boss Hold Feet -> Component To Local -> output pose
# Order: build_dragon_base.py, build_dragon_lookat.py, build_dragon_eyelids.py, this script. The look-at and the eyelid script leave
# these nodes where they are. build_dragon_base.py deletes every node: run all of them again after it.
# Run in the editor with Tools\Editor.ps1 python from the workspace that should own the result:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_hit_reaction.py', encoding='utf-8').read())
#   result = await build_all(call_tool)
#   result = build_settings()                # the values only
# Saves DA_Dragon_HitReaction, ABP_Dragon and BP_Dragon.
import unreal

DRAGON_FOLDER = '/Game/_BossFight/Dragon'
SETTINGS_FOLDER = DRAGON_FOLDER + '/HitReaction'
SETTINGS = 'DA_Dragon_HitReaction'
ANIM_BLUEPRINT = DRAGON_FOLDER + '/ABP_Dragon'
BLUEPRINT = DRAGON_FOLDER + '/BP_Dragon'
SKELETON = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon_Skeleton'
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'

SIDES = ('l', 'r')


def chain(name, rotated, end, light, medium, body=0.0, sag=0.0, up=0.0, angle=8.0, hit=()):
    def names(bones):
        return ','.join('"%s"' % bone for bone in bones)
    return ('(Name="%s",RotatedBones=(%s),EndBone="%s",HitBones=(%s),LightDistance=%f,MediumDistance=%f,BodyShare=%f,BodySag=%f,UpwardBias=%f,MaxAnglePerBone=%f)'
            % (name, names(rotated), end, names(hit), light, medium, body, sag, up, angle))


# The strengths of the trial Q-058. The user chose 1.3 times them from the videos (2026-12-24), which strength_scale holds. The distances are
# pushes, not what the measured bone moves: the table of the spec comes from these values.
# The belly, the tail and the wings would reach the trial's angle limits at 1.3 times the push, so their limits are 1.3 times the trial's.
def chains():
    made = [chain('Head', ['Neck_01', 'Neck_02', 'Neck_03'], 'Head', 45.0, 90.0, body=0.10, up=0.6),
            chain('Belly', ['Spine_01', 'Spine_02'], 'Neck_01', 22.0, 42.0, body=1.0, up=0.15, angle=1.95, hit=['Pelvis', 'Spine_03']),
            chain('Tail', ['Tail_%02d' % i for i in range(1, 8)], 'Tail_08', 45.0, 90.0, body=0.05, up=0.2, angle=5.2)]
    for s in SIDES:
        u = s.upper()
        made += [chain('Arm' + u, ['Clavicle_' + s, 'Upperarm_' + s], 'Lowerarm_' + s, 26.0, 50.0, body=0.45, sag=0.35, angle=20.0, hit=['Hand_' + s]),
                 chain('Leg' + u, ['Thigh_' + s], 'Calf_' + s, 26.0, 50.0, body=0.45, sag=0.35, angle=20.0, hit=['Tarsus_' + s]),
                 chain('Wing' + u, ['Wing_01_' + s], 'Wing_02_' + s, 40.0, 80.0, up=0.4, angle=10.4)]
    return made


LEGS = ['(UpperBone="%s_{0}",MiddleBone="%s_{0}",EndBone="%s_{0}")'.format(s) % leg for s in SIDES for leg in (('Upperarm', 'Lowerarm', 'Hand'), ('Thigh', 'Calf', 'Tarsus'))]
VALUES = {'body_bone': 'Pelvis', 'strength_scale': 1.3, 'spring_frequency': 1.5, 'spring_damping_ratio': 0.45, 'max_stacked_hits': 1.3, 'attack_fade_seconds': 0.1,
          'lock_on_follows_flinch': False}

OWN_NODES = ('AnimGraphNode_LocalToComponentSpace', 'BFAnimGraphNode_BossFlinch', 'BFAnimGraphNode_BossHoldFeet', 'AnimGraphNode_ComponentToLocalSpace')


def _struct(kind, text):
    made = kind()
    if not made.import_text(text):
        raise RuntimeError('could not read ' + text)
    return made


def _save(asset):
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError('could not save ' + asset.get_path_name())
    return asset.get_path_name()


def build_settings():
    path = SETTINGS_FOLDER + '/' + SETTINGS
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        asset = unreal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFBossHitReactionSettings)
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, SETTINGS_FOLDER, unreal.BFBossHitReactionSettings, factory)
    asset.set_editor_property('skeleton', unreal.load_asset(SKELETON))
    asset.set_editor_property('chains', [_struct(unreal.BFBossHitReactionChain, c) for c in chains()])
    asset.set_editor_property('legs', [_struct(unreal.BFBossHitReactionLeg, leg) for leg in LEGS])
    for key, value in VALUES.items():
        asset.set_editor_property(key, value)
    return _save(asset)


def assign():
    blueprint = unreal.load_asset(BLUEPRINT)
    unreal.get_default_object(blueprint.generated_class()).set_editor_property('hit_reaction', unreal.load_asset(SETTINGS_FOLDER + '/' + SETTINGS))
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    return _save(blueprint)


def _pin(node_ref, index, direction):
    return {'node': {'refPath': node_ref}, 'indexId': index, 'direction': 'EGPD_' + direction}


class _Graph:
    def __init__(self, call_tool):
        self.call_tool = call_tool
        self.blueprint = unreal.load_asset(ANIM_BLUEPRINT)
        self.path = self.blueprint.get_path_name() + ':AnimGraph'

    async def nodes(self):
        return [node['refPath'] for node in await self.call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph={'refPath': self.path})]

    async def find(self, name):
        return next((ref for ref in await self.nodes() if ref.rsplit('.', 1)[-1].startswith(name)), None)

    async def info(self, ref):
        return (await self.call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[{'refPath': ref}]))[0]

    async def next_node(self, ref):
        linked = (await self.info(ref))['outputPins'][0]['connectedPins']
        return linked[0]['node']['refPath'] if linked else None

    async def connect(self, source, target):
        pins = {pin['name']: pin['pinId']['indexId'] for pin in (await self.info(target))['inputPins']}
        index = next(pins[name] for name in ('ComponentPose', 'LocalPose', 'Result') if name in pins)
        await self.call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(source, 0, 'Output'), inputPin=_pin(target, index, 'Input'))

    async def compile_and_save(self):
        await self.call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': self.blueprint.get_path_name()}, bWarningsAsErrors=True)
        return _save(self.blueprint)

    # Leaves the rig connected to the output pose. The eyelid script puts the same two conversions before the rig, so only what stands
    # after the rig goes.
    async def take_out(self):
        rig, root = await self.find('AnimGraphNode_ControlRig'), await self.find('AnimGraphNode_Root')
        if not rig:
            raise RuntimeError('ABP_Dragon has no look-at rig; run build_dragon_lookat.py and build_dragon_eyelids.py first')
        ref, old = await self.next_node(rig), []
        while ref and ref != root:
            if not ref.rsplit('.', 1)[-1].startswith(OWN_NODES):
                raise RuntimeError('an unknown node stands after the look-at rig: ' + ref)
            old.append(ref)
            ref = await self.next_node(ref)
        for node in old:
            await self.call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node={'refPath': node})
        if old:
            await self.connect(rig, root)
        return rig, root


async def insert_nodes(call_tool):
    graph = _Graph(call_tool)
    rig, root = await graph.take_out()
    await call_tool(BLUEPRINT_TOOLS + 'DisconnectPins', outputPin=_pin(rig, 0, 'Output'), inputPin=_pin(root, 0, 'Input'))
    graph_object = unreal.find_object(None, graph.path)
    made = [unreal.BFAnimationAuthoringLibrary.add_anim_graph_node(graph_object, getattr(unreal, name).static_class(), unreal.Vector2D(300 + 250 * index, 300)).get_path_name()
            for index, name in enumerate(OWN_NODES)]
    for source, target in zip([rig] + made, made + [root]):
        await graph.connect(source, target)
    return await graph.compile_and_save()


async def build_all(call_tool):
    return {'settings': build_settings(), 'anim_blueprint': await insert_nodes(call_tool), 'blueprint': assign()}

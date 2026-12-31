# Puts the eyes of the intro into ABP_Dragon (Q-028): the sleeping dragon opens its eyes and looks around while
# its body still sleeps. It also sets the two upper chest bones (Q-131) and the two upper eyelids (Q-177) right, which is needed in every clip.
# The nodes stand between the montage slot and the look-at rig:
#   slot -> Layered blend per bone (the four eyelid bones of AS_Dragon_Equip at 2.0 s, weight EyesOpenAlpha)
#        -> Local To Component
#        -> for each of Eye_r and Eye_l: Modify Bone (EyeLookRotation, added in the bone's own space), Modify Bone (the fixed roll of PUPIL_ROLLS,
#           and for Eye_l the shift that keeps its middle in place)
#        -> for each of UpperChest_l, UpperChest_r, Eyelid_Up_l and Eyelid_Up_r: Modify Bone (the rotation of the reference pose, in the parent's space)
#        -> Component To Local -> rig
# UBFIntroSubsystem decides when and where to; UBFBossAnimInstance holds the two values. At 0 the lids and the gaze are the slot's.
# The roll is always on: the mesh has the slit of the pupil lying aslant, and the roll stands it up on a level head (the user, 2026-12-22).
# It comes after the look and after the clip, so it turns the eyeball about the pupil wherever the eye points.
# The middle of the eyeball is half a centimeter off its bone, so a roll about the bone moves the eyeball by 0.8 cm. The left one came out through
# its shut lid (Q-177). The right one goes in, away from the lid, and keeps the look the user accepted (2027-01-01).
# The clips hold UpperChest_l 97 degrees off its reference rotation, which dents that side of the chest. The mirrored clips hold UpperChest_r
# there instead, and pass from one to the other on the way in and out. No clip turns these bones on purpose. Breathing moves them, and the nodes
# leave the clip's translation alone.
# Eyelid_Up_l has the same fault: 80 degrees off in every clip, Eyelid_Up_r in the mirrored ones. The lid then lies askew, so that eye looks half
# shut when it is open and shows a gap when it is shut. The clips open and shut the lids by translation only. The open lids of the intro come
# from such a clip too, so these nodes stand after that blend.
# Order: build_dragon_base.py, build_dragon_lookat.py, this script. Run this again after build_dragon_base.py.
# Run in the editor with Tools\Editor.ps1 python from the workspace that should own the result:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_eyelids.py', encoding='utf-8').read())
#   result = await insert_eye_nodes(call_tool)        # the eyes, the chest and the lids
# Saves only ABP_Dragon. A rerun deletes the nodes of the last run first. What stands after the rig (build_dragon_hit_reaction.py) stays.
import unreal

ANIM_BLUEPRINT = '/Game/_BossFight/Dragon/ABP_Dragon'
OPEN_CLIP = '/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_Equip.AS_Dragon_Equip'
# The clip's eyes are fully open from here on.
OPEN_SECONDS = 2.0
# The skeleton spells Dwon.
EYELIDS = ('Eyelid_Up_r', 'Eyelid_Dwon_r', 'Eyelid_Up_l', 'Eyelid_Dwon_l')
EYES = ('Eye_r', 'Eye_l')
# The way the pupil points in the eye bone's space, measured on the mesh of the eyeball (a sphere about half a centimeter off the bone), and the roll about it in degrees.
PUPIL_ROLLS = {'Eye_r': ((-0.315, -0.949, -0.006), 105.0), 'Eye_l': ((0.24, 0.97, -0.006), -105.0)}
# The point the roll turns about, in the space of the bone, in cm: the middle of the sphere of 10.5 cm fitted to the mesh. The others turn about the bone.
ROLL_CENTERS = {'Eye_l': (-0.525, 0.015, -0.06)}
MESH = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon'
# The bones the clips hold at a wrong rotation.
RESTING_BONES = ('UpperChest_l', 'UpperChest_r', 'Eyelid_Up_l', 'Eyelid_Up_r')
OPEN_SOURCE = 'EyesOpenAlpha'
LOOK_SOURCE = 'EyeLookRotation'
OWN_CLASSES = ('AnimGraphNode_SequenceEvaluator', 'AnimGraphNode_LayeredBoneBlend', 'AnimGraphNode_LocalToComponentSpace', 'AnimGraphNode_ModifyBone',
               'AnimGraphNode_ComponentToLocalSpace')
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'


def _pin(node_ref, index, direction):
    return {'node': {'refPath': node_ref}, 'indexId': index, 'direction': direction}


def _add_node(graph_object, node_class, x, y, text=None):
    node = unreal.BFAnimationAuthoringLibrary.add_anim_graph_node(graph_object, node_class, unreal.Vector2D(x, y))
    if text:
        anim_node = node.get_editor_property('node')
        if not anim_node.import_text(text):
            raise RuntimeError('%s refuses %s' % (node_class, text))
        node.set_editor_property('node', anim_node)
    return node.get_path_name()


async def insert_eye_nodes(call_tool):
    blueprint = unreal.load_asset(ANIM_BLUEPRINT)
    graph_path = blueprint.get_path_name() + ':AnimGraph'
    graph, graph_object = {'refPath': graph_path}, unreal.find_object(None, graph_path)

    async def nodes():
        return [node['refPath'] for node in await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=graph)]

    async def info(ref):
        return (await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[{'refPath': ref}]))[0]

    async def inputs(ref):
        return {pin['name']: pin['pinId']['indexId'] for pin in (await info(ref))['inputPins']}

    async def connect(source, target, index=0):
        await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(source, 0, 'EGPD_Output'), inputPin=_pin(target, index, 'EGPD_Input'))

    async def getter(variable, x, y):
        found = await call_tool(BLUEPRINT_TOOLS + 'FindNodeReferences', graph=graph, query=variable)
        reference = next(f['reference'] for f in found if f['reference'] == 'self.' + variable)
        return (await call_tool(BLUEPRINT_TOOLS + 'CreateNode', graph=graph, reference=reference, pos={'x': x, 'y': y}))['refPath']

    async def after_the_rig():
        found, ref = [], next((ref for ref in await nodes() if 'AnimGraphNode_ControlRig' in ref), None)
        while ref:
            linked = (await info(ref))['outputPins']
            linked = linked[0]['connectedPins'] if linked else []
            ref = linked[0]['node']['refPath'] if linked else None
            found.append(ref)
        return found

    removed, kept = [], await after_the_rig()
    for ref in await nodes():
        if ref in kept:
            continue
        own_getter = 'K2Node_VariableGet' in ref and any(pin['name'] in (OPEN_SOURCE, LOOK_SOURCE) for pin in (await info(ref))['outputPins'])
        if own_getter or any(name in ref for name in OWN_CLASSES):
            removed.append(ref.rsplit('.', 1)[-1])
            await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node={'refPath': ref})
    left = await nodes()
    slot = next(ref for ref in left if 'AnimGraphNode_Slot' in ref)
    rig = next((ref for ref in left if 'AnimGraphNode_ControlRig' in ref), None)
    if not rig:
        raise RuntimeError('ABP_Dragon has no look-at rig; run build_dragon_lookat.py first')
    rig_source = (await inputs(rig))['Source']
    if (await info(slot))['outputPins'][0]['connectedPins']:
        await call_tool(BLUEPRINT_TOOLS + 'DisconnectPins', outputPin=_pin(slot, 0, 'EGPD_Output'), inputPin=_pin(rig, rig_source, 'EGPD_Input'))

    clip = _add_node(graph_object, unreal.AnimGraphNode_SequenceEvaluator, -700, -350, '(Sequence="%s")' % OPEN_CLIP)
    # The time is a pin. Its default wins over the node's own value.
    await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(clip, (await inputs(clip))['ExplicitTime'], 'EGPD_Input'), value=str(OPEN_SECONDS))
    filters = ','.join('(BoneName="%s",BlendDepth=0)' % bone for bone in EYELIDS)
    lids = _add_node(graph_object, unreal.AnimGraphNode_LayeredBoneBlend, -350, -350, '(LayerSetup=((BranchFilters=(%s))),bMeshSpaceRotationBlend=False)' % filters)
    lid_inputs = await inputs(lids)
    await connect(slot, lids, lid_inputs['BasePose'])
    await connect(clip, lids, lid_inputs['BlendPoses_0'])
    await connect(await getter(OPEN_SOURCE, -700, -200), lids, lid_inputs['BlendWeights_0'])

    last = _add_node(graph_object, unreal.AnimGraphNode_LocalToComponentSpace, -50, -350)
    await connect(lids, last)

    async def turn(bone, x, mode='BMM_Additive', space='BCS_BoneSpace', move='BMM_Ignore'):
        node = _add_node(graph_object, unreal.AnimGraphNode_ModifyBone, x, -350,
                         '(BoneToModify=(BoneName="%s"),TranslationMode=%s,RotationMode=%s,ScaleMode=BMM_Ignore,TranslationSpace=BCS_BoneSpace,RotationSpace=%s)' % (bone, move, mode, space))
        node_inputs = await inputs(node)
        await connect(last, node, node_inputs['ComponentPose'])
        return node, node_inputs['Rotation'], node_inputs.get('Translation')

    async def set_rotation(node, pin, rotator):
        await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(node, pin, 'EGPD_Input'), value='%f,%f,%f' % (rotator.pitch, rotator.yaw, rotator.roll))

    for number, bone in enumerate(EYES):
        x = 150 + 700 * number
        last, rotation, _ = await turn(bone, x)
        await connect(await getter(LOOK_SOURCE, x, -200), last, rotation)
        last, rotation, translation = await turn(bone, x + 350, move='BMM_Additive')
        axis, degrees = PUPIL_ROLLS[bone]
        roll = unreal.MathLibrary.rotator_from_axis_and_angle(unreal.Vector(*axis), degrees)
        await set_rotation(last, rotation, roll)
        center = unreal.Vector(*ROLL_CENTERS.get(bone, (0.0, 0.0, 0.0)))
        away = center - unreal.MathLibrary.greater_greater_vector_rotator(center, roll)
        await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(last, translation, 'EGPD_Input'), value='%f,%f,%f' % (away.x, away.y, away.z))
    poses = unreal.AnimPoseExtensions
    reference = poses.get_reference_pose(unreal.load_asset(MESH).skeleton)
    for number, bone in enumerate(RESTING_BONES):
        last, rotation, _ = await turn(bone, 1550 + 350 * number, 'BMM_Replace', 'BCS_ParentBoneSpace')
        await set_rotation(last, rotation, poses.get_ref_bone_pose(reference, bone, unreal.AnimPoseSpaces.LOCAL).rotation.rotator())
    out = _add_node(graph_object, unreal.AnimGraphNode_ComponentToLocalSpace, 1550 + 350 * len(RESTING_BONES), -350)
    await connect(last, out)
    await connect(out, rig, rig_source)

    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return {'removed': removed, 'nodes': len(await nodes()), 'compiled': compiled, 'saved': saved}

# Builds the dragon's camera fade (spec 2026-12-12-boss-close-range-camera AC9).
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/DragonCameraFade/build_dragon_camera_fade.py', encoding='utf-8').read())
#   result = await build_dragon_camera_fade(call_tool)
# Dragon surfaces closer to the camera than Hidden Distance are not drawn. Between Hidden Distance and Fade Start Distance
# they are dithered in by pixel depth. The shadow pass ignores the fade, so the dragon's shadow stays whole.
# The head and the neck leave as one piece (spec Q-105). UBFBossAnimInstance writes how far they are gone to the scalar parameter
# Head Hidden (custom primitive data) by DA_Dragon_CameraFade. The material finds them by the reference pose: ahead of Neck Start,
# all gone from Neck End on. By pixel depth they fade much closer than the body, or holes would open in them before they go.
# A hidden neck leaves a hole in the chest. The material is two-sided and draws the back faces of the body only while the neck is
# hidden, so the hole shows the inside of the back instead of the sky. At all other times it drops them. The scene does not light the
# inside. It glows a little in a color between its texture and the skin, or it would show as a black hole or as ribs and stripes.
# The torso leaves as one piece too (spec Q-138). A camera in the flesh sees no wall around it, because the wall is back faces, and the folds
# that face it would hang in the air. Torso Hidden thins the torso to its outline, and the inside of the chest goes with it. Inside Torso
# drops the outline as well while the camera is in the flesh. The anim instance writes both like Head Hidden.
# The distances, the neck's box, the look of the inside and how much of the torso stays live in MPC_DragonCameraFade. The bounds of the
# torso's box are literals in FADE_CODE. The player's MF_CameraFade and MPC_PlayerCameraFade are not touched; this
# script only borrows the helpers of build_player_camera_fade.py. M_Dragon is Masked and takes the dithered mask as its opacity mask.
# MI_Dragon_Body and MI_Dragon_Wing inherit it.
# DragonSkin/build_dragon_skin.py puts the skin color and the skin specular in the same material. The two run in any order.
# Every step checks what is already there, so the script can run again. Build the C++ first: it has UBFBossCameraFadeSettings.
import unreal

exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/PlayerCameraFade/build_player_camera_fade.py', encoding='utf-8').read())

DRAGON_FOLDER = '/Game/_BossFight/Dragon/Materials'
DRAGON_FUNCTION = 'MF_DragonCameraFade'
DRAGON_COLLECTION = 'MPC_DragonCameraFade'
DRAGON_DISTANCES = {
    'Hidden Distance': 50.0, 'Fade Start Distance': 150.0,
    'Head Hidden Distance': 15.0, 'Head Fade Start Distance': 50.0,
    # Reference pose, along the dragon and to its sides. The wings spread wider than the neck at the same place. 34 vertices of the
    # roots of the wings and the forelegs (Wing_Clavicle_*, Clavicle_*) reach y 656.1 inside the width, so the neck starts past them.
    # No vertex of a lower bone of the legs, the claws or the wings is in the box.
    'Neck Start': 660.0, 'Neck End': 800.0, 'Neck Half Width': 250.0,
    # Back faces stay out of the camera's way: none closer than the first distance, all from the second on.
    'Inside Hidden Distance': 200.0, 'Inside Fade Start Distance': 300.0,
    'Inside Glow': 0.22, 'Inside Skin Share': 0.5,
    'Inside Root Half Width': 220.0, 'Inside Root End': 400.0, 'Inside Root Bottom': 380.0,
    # How much of the hidden torso stays, everywhere and on its outline.
    'Torso Rest': 0.1, 'Torso Rim': 0.55,
}
# Linear. The mean of the skin on the chest before build_dragon_skin.py brightens it. The texture share is brighter through that script. In
# the Arena the inside has about half the screen brightness of the skin around it, as before the skin changed (Q-107).
INSIDE_SKIN = (0.06, 0.043, 0.038)
HEAD_PARAMETER = 'Head Hidden'
HEAD_PRIMITIVE_DATA_INDEX = 0
# 1 and 2 are the wounds and the eyes.
TORSO_PARAMETERS = {'Torso Hidden': 3, 'Inside Torso': 4}
# The literals are the bounds of the torso in the reference pose, in cm: x to the side, y ahead, z up. The ranges below are the middle 90% of
# the vertices that follow a bone the most.
# Side, 150 to 250, and to 420 above z 330 to 430: the pelvis reaches x 155. Low down the tarsi reach 252. Higher up the thighs reach 265 and
#   the upper arms 356. 250 at every height left the roots of the legs standing in the captures, so it widens there (Q-138).
# Height, 180 to 300: the hands end at z 165. The skin of the spine starts at 313 and that of the pelvis at 351.
# y -560 to -460: behind it the tail sinks to z 163, so the height does not count there. The toes end at y -418.
# Thinned to y -1100 to -900: the bone Tail_02 is at -900, where TORSO_TUBE ends. Dropped to y -2200 to -1700: Tail_03 ends at -1789 and Tail_04
#   at -2127. The power of the rim, 2.5, is by eye.
FADE_CODE = '''float neck = abs(RefPosition.x) < NeckHalfWidth ? smoothstep(NeckStart, NeckEnd, RefPosition.y) : 0;
if (Side < 0)
{
	return (1 - max(TorsoHidden, InsideTorso)) * Hidden * (1 - neck) * saturate((Distance - InsideHiddenDistance) / (InsideFadeStartDistance - InsideHiddenDistance));
}
float from = lerp(HiddenDistance, HeadHiddenDistance, neck);
float to = lerp(FadeStartDistance, HeadFadeStartDistance, neck);
float fade = min(saturate((Depth - from) / (to - from)), 1 - Hidden * neck);
// The torso with the upper ends of the legs. The forelegs, the shins, the wings and the tail stay. A camera inside also sees far into the
// tail, so then the front half of the tail goes too.
float side = lerp(250, 420, smoothstep(330, 430, RefPosition.z));
float torso = (1 - neck) * (1 - smoothstep(150, side, abs(RefPosition.x)));
torso *= max(smoothstep(180, 300, RefPosition.z), 1 - smoothstep(-560, -460, RefPosition.y));
float drop = torso * smoothstep(-2200, -1700, RefPosition.y) * InsideTorso;
float thin = torso * smoothstep(-1100, -900, RefPosition.y) * TorsoHidden;
float rim = pow(1 - saturate(abs(dot(SkinNormal, ToCamera))), 2.5);
return min(fade, 1 - max(drop, thin * (1 - TorsoRest - TorsoRim * rim)));'''
INSIDE_CODE = 'return Side < 0 ? Hidden * InsideGlow * (1 - InsideSkinShare) : 0;'
# The roots of the wings are inside the body, and their outer faces would show in the hole as black scraps.
INSIDE_SKIN_CODE = '''bool root = abs(RefPosition.x) < InsideRootHalfWidth && RefPosition.y < InsideRootEnd && RefPosition.z > InsideRootBottom;
return Side < 0 || root ? Hidden * InsideGlow * InsideSkinShare * Skin : 0;'''
OUTSIDE_CODE = 'return Side < 0 ? 0 : 1;'
SPECULAR = 0.5
INSIDE_COLOR_PARAMETERS = ('Inside Glow', 'Inside Skin Share', 'Inside Root Half Width', 'Inside Root End', 'Inside Root Bottom')
INSIDE_NOTE = 'Camera fade: inside of the body'
# On the nodes of build_dragon_skin.py.
SKIN_NOTE = 'Dragon skin'
DRAGON_SETTINGS = 'DA_Dragon_CameraFade'
DRAGON_SETTINGS_VALUES = {
    'hidden_parameter': HEAD_PARAMETER,
    'hide_distance': 50.0, 'show_distance': 130.0, 'hide_seconds': 0.1, 'show_seconds': 0.25,
    'torso_hidden_parameter': 'Torso Hidden', 'inside_torso_parameter': 'Inside Torso',
    'torso_hide_distance': 60.0, 'torso_show_distance': 100.0,
    # Two wishes pull this one apart: a jaw that brushes the camera should leave the torso, and the hole in the chest should not show. The
    # head and the neck are gone from 50 cm on, so while the torso stands the hole is open. In LeftClawSwipe at 60 fps the brushing jaw
    # thins the torso to 0.56 of the way at 30 cm and to 0.44 at 0 cm, and the hole takes over 1% of the screen for 8 and 9 frames. When the
    # head then stays at the camera, the hole does so for 6 frames at 30 cm and for 11 at 0 cm. At 50 cm the torso went to 0.89.
    'torso_hide_distance_to_head': 30.0, 'torso_show_distance_to_head': 50.0,
    'inside_torso_hide_distance': 20.0, 'inside_torso_show_distance': 60.0,
    'torso_hide_seconds': 0.15, 'torso_show_seconds': 0.3,
}
# Bone or socket: distance to the skin around it, measured on the mesh. The snout is BreathMuzzle, a socket
# in the mouth on the middle plane, and its radius reaches the end of the snout: measure it again if the socket moves. Nose_l and Nose_r
# are 14.75 cm off the plane, and one of them would hide the head earlier on its side. From there the tube turns back to the
# tongue: the tongue goes down with the jaw, so an open mouth is inside. A snout as wide as the head would hide a head that only stands
# in front of the camera.
DRAGON_TUBE = {'Neck_01': 110.0, 'Neck_02': 130.0, 'Neck_03': 100.0, 'Head': 130.0, 'BreathMuzzle': 90.0, 'Tongue_03': 60.0}
# Bones: distance to the skin of the belly, the flanks and the back around them.
TORSO_TUBE = {'Tail_02': 95.0, 'Tail_01': 150.0, 'Pelvis': 190.0, 'Spine_01': 165.0, 'Spine_02': 185.0, 'Spine_03': 230.0, 'Neck_01': 170.0}
DRAGON_ANIM_BLUEPRINT = '/Game/_BossFight/Dragon/ABP_Dragon'
DRAGON_MATERIAL = 'M_Dragon'
DRAGON_INSTANCES = ['MI_Dragon_Body', 'MI_Dragon_Wing']
DRAGON_DESCRIPTION = 'Fades dragon surfaces near the camera (MPC_DragonCameraFade) and hides the head and the neck (Head Hidden) and the torso (Torso Hidden, Inside Torso) as one piece each. Shadows ignore it.'


def _code(function, collection, code, inputs, parameters, x, y, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1):
    # A Custom node. inputs: input name -> (node, output). parameters: names in the collection, without their spaces in the code.
    node = _node(function, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property('code', code)
    node.set_editor_property('output_type', output_type)
    sources = dict(inputs)
    for i, name in enumerate(parameters):
        p = _node(function, unreal.MaterialExpressionCollectionParameter, x - 500, y + 500 + 120 * i)
        p.set_editor_property('collection', collection)
        p.set_editor_property('parameter_name', name)
        sources[name.replace(' ', '')] = (p, '')
    pins = []
    for name in sources:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    node.set_editor_property('inputs', pins)
    for name, (source, output) in sources.items():
        _link(source, output, node, name)
    return node


def _build_dragon_function(collection):
    f = _function(DRAGON_FOLDER, DRAGON_FUNCTION)
    f.set_editor_property('description', DRAGON_DESCRIPTION)
    depth = _node(f, unreal.MaterialExpressionPixelDepth, -1900, 0)
    distance = _node(f, unreal.MaterialExpressionDistance, -1900, 100)
    _link(_node(f, unreal.MaterialExpressionWorldPosition, -2200, 100), '', distance, 'A')
    _link(_node(f, unreal.MaterialExpressionCameraPositionWS, -2200, 200), '', distance, 'B')
    side = _node(f, unreal.MaterialExpressionTwoSidedSign, -1900, 250)
    position = _node(f, unreal.MaterialExpressionVertexInterpolator, -1900, 350)
    _link(_node(f, unreal.MaterialExpressionPreSkinnedPosition, -2200, 350), '', position, '')
    hidden = _node(f, unreal.MaterialExpressionScalarParameter, -1900, 450)
    hidden.set_editor_property('parameter_name', HEAD_PARAMETER)
    hidden.set_editor_property('default_value', 0.0)
    hidden.set_editor_property('use_custom_primitive_data', True)
    hidden.set_editor_property('primitive_data_index', HEAD_PRIMITIVE_DATA_INDEX)

    torso = {}
    for i, (name, index) in enumerate(TORSO_PARAMETERS.items()):
        p = _node(f, unreal.MaterialExpressionScalarParameter, -2200, 550 + 120 * i)
        p.set_editor_property('parameter_name', name)
        p.set_editor_property('default_value', 0.0)
        p.set_editor_property('use_custom_primitive_data', True)
        p.set_editor_property('primitive_data_index', index)
        torso[name.replace(' ', '')] = (p, '')
    torso['SkinNormal'] = (_node(f, unreal.MaterialExpressionVertexNormalWS, -2200, 800), '')
    torso['ToCamera'] = (_node(f, unreal.MaterialExpressionCameraVectorWS, -2200, 900), '')
    fade = _code(f, collection, FADE_CODE,
                 {'Depth': (depth, ''), 'Distance': (distance, ''), 'Side': (side, ''), 'RefPosition': (position, ''), 'Hidden': (hidden, ''), **torso},
                 [name for name in DRAGON_DISTANCES if name not in INSIDE_COLOR_PARAMETERS], -1200, 100)
    one = _node(f, unreal.MaterialExpressionConstant, -1200, 400)
    one.set_editor_property('r', 1.0)
    shadow = _node(f, unreal.MaterialExpressionShadowReplace, -900, 100)
    _link(fade, '', shadow, 'Default')
    _link(one, '', shadow, 'Shadow')
    dither = _call(f, '/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA', -700, 100)
    _link(shadow, '', dither, 'Alpha Threshold')
    _link(dither, 'Result', _output(f, 'Dithered Mask', 0, -300, 100), '')

    skin = _node(f, unreal.MaterialExpressionConstant3Vector, -1900, 700)
    skin.set_editor_property('constant', unreal.LinearColor(*INSIDE_SKIN, 1.0))
    inside = _code(f, collection, INSIDE_CODE, {'Side': (side, ''), 'Hidden': (hidden, '')}, INSIDE_COLOR_PARAMETERS[:2], -1200, 1900)
    _link(inside, '', _output(f, 'Inside Glow', 1, -300, 1900), '')
    inside_skin = _code(f, collection, INSIDE_SKIN_CODE, {'Side': (side, ''), 'Hidden': (hidden, ''), 'RefPosition': (position, ''), 'Skin': (skin, '')},
                        INSIDE_COLOR_PARAMETERS, -1200, 2700, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    _link(inside_skin, '', _output(f, 'Inside Skin', 2, -300, 2700), '')
    outside = _code(f, collection, OUTSIDE_CODE, {'Side': (side, '')}, [], -1200, 3500)
    _link(outside, '', _output(f, 'Outside', 3, -300, 3500), '')
    specular = _node(f, unreal.MaterialExpressionMultiply, -900, 3650)
    specular.set_editor_property('const_b', SPECULAR)
    _link(outside, '', specular, 'A')
    _link(specular, '', _output(f, 'Outside Specular', 4, -300, 3650), '')
    MEL.update_material_function(f)
    unreal.EditorAssetLibrary.save_loaded_asset(f, False)
    return f


def _connect(material, node, output, prop):
    if not MEL.connect_material_property(node, output, prop):
        raise RuntimeError('could not connect %s to %s of %s' % (output, prop, DRAGON_MATERIAL))


def _inside_nodes(material):
    # The nodes _light_only_outside made in an earlier run, or None.
    base = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_BASE_COLOR)
    if base.get_editor_property('desc') != INSIDE_NOTE:
        return None
    glow = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    own_outside, inside = MEL.get_inputs_for_material_expression(material, glow)[:2]
    return {'base': base, 'glow': glow, 'own_outside': own_outside, 'inside': inside,
            'inside_texture': MEL.get_inputs_for_material_expression(material, inside)[0]}


def _light_only_outside(material, call):
    # Base color = the texture x Outside. Emissive = the dragon's own glow x Outside + the texture x Inside Glow + Inside Skin.
    # Rebuilding the function in place drops the links of the call. The nodes here keep theirs to the textures, so a second run finds
    # them by the note on them and links the call again.
    color, emissive, specular = unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_EMISSIVE_COLOR, unreal.MaterialProperty.MP_SPECULAR
    nodes = _inside_nodes(material)
    if nodes:
        base, glow, own_outside, inside, inside_texture = (nodes[name] for name in ('base', 'glow', 'own_outside', 'inside', 'inside_texture'))
    else:
        texture, texture_output = MEL.get_material_property_input_node(material, color), MEL.get_material_property_input_node_output_name(material, color)
        own, own_output = MEL.get_material_property_input_node(material, emissive), MEL.get_material_property_input_node_output_name(material, emissive)

        def node(cls, x, y):
            made = MEL.create_material_expression(material, cls, x, y)
            made.set_editor_property('desc', INSIDE_NOTE)
            return made
        base = node(unreal.MaterialExpressionMultiply, -150, 1000)
        _link(texture, texture_output, base, 'A')
        inside_texture = node(unreal.MaterialExpressionMultiply, -550, 1200)
        _link(texture, texture_output, inside_texture, 'A')
        inside = node(unreal.MaterialExpressionAdd, -350, 1200)
        _link(inside_texture, '', inside, 'A')
        own_outside = node(unreal.MaterialExpressionMultiply, -350, 1100)
        _link(own, own_output, own_outside, 'A')
        glow = node(unreal.MaterialExpressionAdd, -150, 1150)
        _link(own_outside, '', glow, 'A')
        _link(inside, '', glow, 'B')
    _link(call, 'Outside', base, 'B')
    _link(call, 'Outside', own_outside, 'B')
    _link(call, 'Inside Glow', inside_texture, 'B')
    _link(call, 'Inside Skin', inside, 'B')
    _connect(material, base, '', color)
    _connect(material, glow, '', emissive)
    skin = MEL.get_material_property_input_node(material, specular)
    if skin and skin.get_editor_property('desc') == SKIN_NOTE:
        _link(call, 'Outside Specular', skin, 'A')
    else:
        _connect(material, call, 'Outside Specular', specular)


async def _fade_dragon_material(call_tool, function):
    material = unreal.load_asset('%s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    if not material:
        raise RuntimeError('missing %s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    if material.get_editor_property('use_material_attributes'):
        raise RuntimeError(DRAGON_MATERIAL + ' uses material attributes')
    current = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY_MASK)
    calls = await _calls(call_tool, material, DRAGON_FUNCTION)
    if current and current not in calls:
        raise RuntimeError('%s already has an opacity mask %s' % (DRAGON_MATERIAL, current.get_name()))
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    call, state = await _fade_call(call_tool, material, function, -400, 900)
    _connect(material, call, 'Dithered Mask', unreal.MaterialProperty.MP_OPACITY_MASK)
    material.set_editor_property('two_sided', True)
    _light_only_outside(material, call)
    _save(material)
    return [DRAGON_MATERIAL, 'masked ' + state]


def _instances():
    # An instance that overrides the blend mode would keep the dragon Opaque. One that overrides Two Sided would keep the hole open.
    report = {}
    for name in DRAGON_INSTANCES:
        mi = unreal.load_asset('%s/%s' % (DRAGON_FOLDER, name))
        overrides = mi.get_editor_property('base_property_overrides')
        if overrides.get_editor_property('override_blend_mode'):
            raise RuntimeError(name + ' overrides the blend mode')
        if overrides.get_editor_property('override_two_sided'):
            raise RuntimeError(name + ' overrides Two Sided')
        report[name] = {'parent': mi.get_editor_property('parent').get_name(), 'blend_mode': str(mi.get_blend_mode())}
    return report


async def _settings(call_tool):
    path = '%s/%s' % (DRAGON_FOLDER, DRAGON_SETTINGS)
    asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not asset:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFBossCameraFadeSettings)
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(DRAGON_SETTINGS, DRAGON_FOLDER, unreal.BFBossCameraFadeSettings, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    for name, value in DRAGON_SETTINGS_VALUES.items():
        asset.set_editor_property(name, value)
    for name, tube in {'bones': DRAGON_TUBE, 'torso_bones': TORSO_TUBE}.items():
        bones = []
        for bone_name, radius in tube.items():
            bone = unreal.BFBossCameraFadeBone()
            bone.import_text('(Bone="%s",Radius=%f)' % (bone_name, radius))
            bones.append(bone)
        asset.set_editor_property(name, bones)
    unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    blueprint = unreal.load_asset(DRAGON_ANIM_BLUEPRINT)
    if unreal.get_default_object(blueprint.generated_class()).get_editor_property('camera_fade_settings') == asset:
        return [path, 'kept in the slot']
    unreal.get_default_object(blueprint.generated_class()).set_editor_property('camera_fade_settings', asset)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    slot = unreal.get_default_object(blueprint.generated_class()).get_editor_property('camera_fade_settings')
    if slot != asset:
        raise RuntimeError('ABP_Dragon lost its CameraFadeSettings: %s' % slot)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return [path, 'put in the slot']


async def build_dragon_camera_fade(call_tool):
    collection = _collection(DRAGON_FOLDER, DRAGON_COLLECTION, DRAGON_DISTANCES)
    function = _build_dragon_function(collection)
    report = {'collection': collection.get_path_name(),
              'distances': {str(p.get_editor_property('parameter_name')): p.get_editor_property('default_value')
                            for p in collection.get_editor_property('scalar_parameters')},
              'function': function.get_path_name()}
    report['material'] = await _fade_dragon_material(call_tool, function)
    report['instances'] = _instances()
    report['settings'] = await _settings(call_tool)
    return report

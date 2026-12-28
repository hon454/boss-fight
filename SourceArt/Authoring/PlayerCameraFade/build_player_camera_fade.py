# Builds the player's camera fade (spec 2026-12-12-boss-close-range-camera AC11).
# Run in the editor with Tools\Editor.ps1 python after build_player_death_dissolve.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerCameraFade/build_player_camera_fade.py', encoding='utf-8').read())
#   result = await build_player_camera_fade(call_tool)
# Player surfaces closer to the camera than Hidden Distance are not drawn. Between Hidden Distance and Fade Start Distance
# they are dithered in by pixel depth. The two distances live in MPC_PlayerCameraFade. The shadow pass ignores the fade,
# so the player's shadow on the floor stays whole.
# MF_CameraFade takes and returns Material Attributes and also gives the dithered mask and the smooth fade on their own.
# The death dissolve masters (Materials/DeathDissolve/*_Dissolve) get MF_CameraFade after MF_DeathDissolve.
# build_player_death_dissolve.py recreates those masters, so run this script again after it.
# Then run build_sword_blood.py: the sword wears a copy of the opaque master with both.
# Then run build_cape_embroidery.py: this script links the masked master past the embroidery of the cape.
# BP_PlayerCharacter wears the _Dissolve material instances at all times (body, weapon, shield), so the fade is always on.
# GC_Player_DeathDissolve maps each _Dissolve instance to itself, so the cue still finds a dissolve material for every slot.
# The flask masters are this project's own: the opaque glass and the liquid turn Masked and take the dithered mask, the
# translucent glass multiplies its opacity, Specular and Metallic by the fade and blends its transmittance color to white
# by the fade. Thin Translucent draws its specular reflection outside the opacity, so opacity alone leaves the rim and
# highlights. M_Player_Flask_LiquidHidden is always hidden and stays as it is.
# Every step checks what is already there. Rebuilding MF_CameraFade or MF_DeathDissolve in place drops the links made
# through them, so each run relinks the calls it finds.
import unreal

FOLDER = '/Game/_BossFight/Player/Materials/CameraFade'
FUNCTION_NAME = 'MF_CameraFade'
COLLECTION_NAME = 'MPC_PlayerCameraFade'
DISTANCES = {'Hidden Distance': 40.0, 'Fade Start Distance': 100.0}
TAG = 'BFCameraFade'
# Added to the dither before flooring: 1 - 0.3334, just above the opacity mask clip value 0.3333.
GATE_OFFSET = 0.6666

DISSOLVE_FOLDER = '/Game/_BossFight/Player/Materials/DeathDissolve'
DISSOLVE_MASTERS = ['M_Opaque_Master_Dissolve', 'M_Mask_Master_Dissolve']
DISSOLVE_FUNCTION = 'MF_DeathDissolve'
DISSOLVE_AMOUNT = 'Dissolve Amount'
DISSOLVE_MASTER_LAST_FUNCTION = 'MaterialExpressionMaterialFunctionCall_11'
PLAYER_BLUEPRINT = '/Game/_BossFight/Player/BP_PlayerCharacter'
PLAYER_COMPONENTS = ['CharacterMesh0', 'WeaponMesh', 'ShieldMesh']
CUE = '/Game/_BossFight/Player/GC_Player_DeathDissolve'
SUFFIX = '_Dissolve'

FLASK_FOLDER = '/Game/_BossFight/Player/Flask'
FLASK_MASKED = ['M_Player_Flask_GlassOpaque', 'M_Player_Flask_Liquid']
FLASK_TRANSLUCENT = ['M_Player_Flask_GlassTranslucent']
# (property, label, value used when nothing is linked: the engine default)
TRANSLUCENT_REFLECTANCE = [(unreal.MaterialProperty.MP_SPECULAR, 'Specular', 0.5), (unreal.MaterialProperty.MP_METALLIC, 'Metallic', 0.0)]

MEL = unreal.MaterialEditingLibrary


def _link(a, a_out, b, b_in):
    if not MEL.connect_material_expressions(a, a_out, b, b_in):
        raise RuntimeError('could not connect %s.%s -> %s.%s' % (a.get_name(), a_out, b.get_name(), b_in))


def _normalized(name):
    return name.replace('CustomizedUVs_', 'CustomizedUV').replace(' ', '').lower()


def _collection(folder=FOLDER, name=COLLECTION_NAME, distances=DISTANCES):
    path = '%s/%s' % (folder, name)
    collection = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not collection:
        collection = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    if not collection:
        raise RuntimeError('could not create ' + path)
    scalars = []
    for parameter, value in distances.items():
        p = unreal.CollectionScalarParameter()
        p.set_editor_property('parameter_name', parameter)
        p.set_editor_property('default_value', value)
        scalars.append(p)
    current = [(str(p.get_editor_property('parameter_name')), p.get_editor_property('default_value')) for p in collection.get_editor_property('scalar_parameters')]
    if current != list(distances.items()):
        collection.set_editor_property('scalar_parameters', scalars)
        unreal.EditorAssetLibrary.save_loaded_asset(collection, False)
    return collection


def _function(folder=FOLDER, name=FUNCTION_NAME):
    path = '%s/%s' % (folder, name)
    function = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if function:
        # Rebuild in place: the masters keep pointing at the same asset.
        MEL.delete_all_material_expressions_in_function(function)
    else:
        function = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())
    if not function:
        raise RuntimeError('could not create ' + path)
    return function


def _node(function, cls, x, y):
    return MEL.create_material_expression_in_function(function, cls, x, y)


def _call(function, asset_path, x, y):
    node = _node(function, unreal.MaterialExpressionMaterialFunctionCall, x, y)
    node.set_material_function(unreal.load_asset(asset_path))
    return node


def _output(function, name, priority, x, y):
    node = _node(function, unreal.MaterialExpressionFunctionOutput, x, y)
    node.set_editor_property('output_name', name)
    node.set_editor_property('sort_priority', priority)
    return node


async def _pin_names(call_tool, node, outputs):
    tool = 'GetExpressionOutputNames' if outputs else 'GetExpressionInputNames'
    return await call_tool('EditorToolset.MaterialToolset.' + tool, expression={'refPath': node.get_path_name()})


PLAYER_FUNCTION_DESCRIPTION = 'Fades player surfaces near the camera: hidden inside Hidden Distance, dithered in up to Fade Start Distance (MPC_PlayerCameraFade). Shadows ignore it.'


async def _build_function(call_tool, collection, folder=FOLDER, name=FUNCTION_NAME, description=PLAYER_FUNCTION_DESCRIPTION):
    # The collection must hold the two DISTANCES parameter names.
    f = _function(folder, name)
    f.set_editor_property('description', description)

    inp = _node(f, unreal.MaterialExpressionFunctionInput, -1600, 0)
    inp.set_editor_property('input_name', 'Material Attributes')
    inp.set_editor_property('input_type', unreal.FunctionInputType.FUNCTION_INPUT_MATERIAL_ATTRIBUTES)
    inp.set_editor_property('use_preview_value_as_default', True)
    brk = _node(f, unreal.MaterialExpressionBreakMaterialAttributes, -1300, 0)
    make = _node(f, unreal.MaterialExpressionMakeMaterialAttributes, 400, 0)
    _link(inp, '', brk, 'Attr')

    depth = _node(f, unreal.MaterialExpressionPixelDepth, -1600, 700)
    params = []
    for i, name in enumerate(DISTANCES):
        p = _node(f, unreal.MaterialExpressionCollectionParameter, -1600, 850 + 150 * i)
        p.set_editor_property('collection', collection)
        p.set_editor_property('parameter_name', name)
        params.append(p)
    remap = _call(f, '/Engine/Functions/Engine_MaterialFunctions03/Math/RemapValueRangeNormalized', -1300, 800)
    _link(depth, '', remap, 'Input')
    _link(params[0], '', remap, 'Input Low')
    _link(params[1], '', remap, 'Input High')
    fade = _node(f, unreal.MaterialExpressionSaturate, -1100, 800)
    _link(remap, 'Result', fade, '')
    one = _node(f, unreal.MaterialExpressionConstant, -1100, 950)
    one.set_editor_property('r', 1.0)
    shadow = _node(f, unreal.MaterialExpressionShadowReplace, -900, 850)
    _link(fade, '', shadow, 'Default')
    _link(one, '', shadow, 'Shadow')
    dither = _call(f, '/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA', -700, 850)
    _link(shadow, '', dither, 'Alpha Threshold')
    # The dither is the fade plus noise in [-0.5, 0.33]. A 0 or 1 gate keeps a texture opacity mask (cape, plume) as it
    # is at full fade and hides everything at zero fade. Multiplying the mask by the raw dither would punch holes into it.
    gate_offset = _node(f, unreal.MaterialExpressionAdd, -500, 850)
    gate_offset.set_editor_property('const_b', GATE_OFFSET)
    _link(dither, 'Result', gate_offset, 'A')
    gate_floor = _node(f, unreal.MaterialExpressionFloor, -400, 850)
    _link(gate_offset, '', gate_floor, '')
    gate = _node(f, unreal.MaterialExpressionSaturate, -300, 850)
    _link(gate_floor, '', gate, '')

    mask = _node(f, unreal.MaterialExpressionMultiply, -200, 500)
    _link(brk, 'OpacityMask', mask, 'A')
    _link(gate, '', mask, 'B')
    opacity = _node(f, unreal.MaterialExpressionMultiply, -200, 300)
    _link(brk, 'Opacity', opacity, 'A')
    _link(shadow, '', opacity, 'B')

    replaced = {'opacitymask': mask, 'opacity': opacity}
    break_outputs = {_normalized(n): n for n in await _pin_names(call_tool, brk, True)}
    for name in await _pin_names(call_tool, make, False):
        key = _normalized(name)
        if key in replaced:
            _link(replaced[key], '', make, name)
        elif key in break_outputs:
            _link(brk, break_outputs[key], make, name)
        else:
            raise RuntimeError('no break output for ' + name)

    result = _output(f, 'Result', 0, 700, 0)
    _link(make, '', result, '')
    dithered = _output(f, 'Dithered Mask', 1, 700, 850)
    _link(gate, '', dithered, '')
    smooth = _output(f, 'Fade', 2, 700, 1000)
    _link(shadow, '', smooth, '')
    MEL.update_material_function(f)
    unreal.EditorAssetLibrary.save_loaded_asset(f, False)
    return f


async def _expressions(call_tool, material):
    found = await call_tool('EditorToolset.MaterialToolset.GetExpressions', materialOrFunction={'refPath': material.get_path_name()})
    return [unreal.find_object(None, e['refPath']) for e in found]


async def _calls(call_tool, material, function_name):
    return [e for e in await _expressions(call_tool, material)
            if isinstance(e, unreal.MaterialExpressionMaterialFunctionCall) and e.get_editor_property('material_function')
            and e.get_editor_property('material_function').get_name() == function_name]


async def _fade_call(call_tool, material, function, x, y):
    # Rebuilding a function in place drops the links made through it, so every run relinks the call it finds.
    calls = await _calls(call_tool, material, function.get_name())
    if len(calls) > 1:
        raise RuntimeError('%s has %d camera fade calls' % (material.get_name(), len(calls)))
    if calls:
        calls[0].set_material_function(function)
        return calls[0], 'relinked'
    call = MEL.create_material_expression(material, unreal.MaterialExpressionMaterialFunctionCall, x, y)
    call.set_material_function(function)
    return call, 'added'


def _save(material):
    MEL.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material, False)


async def _fade_dissolve_master(call_tool, name, function):
    # Chain: the knight master's last function -> MF_DeathDissolve -> MF_CameraFade -> Material Attributes.
    material = unreal.load_asset('%s/%s' % (DISSOLVE_FOLDER, name))
    if not material:
        raise RuntimeError('missing %s/%s' % (DISSOLVE_FOLDER, name))
    last = unreal.find_object(None, '%s:%s' % (material.get_path_name(), DISSOLVE_MASTER_LAST_FUNCTION))
    dissolve = await _calls(call_tool, material, DISSOLVE_FUNCTION)
    if not last or len(dissolve) != 1:
        raise RuntimeError('%s: last function %s, %d dissolve calls' % (name, last, len(dissolve)))
    dissolve[0].set_material_function(dissolve[0].get_editor_property('material_function'))
    call, state = await _fade_call(call_tool, material, function, 700, 0)
    _link(last, 'Result', dissolve[0], 'Material Attributes')
    _link(dissolve[0], 'Result', call, 'Material Attributes')
    if not MEL.connect_material_property(call, 'Result', unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES):
        raise RuntimeError('could not connect the camera fade to ' + name)
    _save(material)
    return [name, state]


async def _fade_flask_masked(call_tool, name, function):
    material = unreal.load_asset('%s/%s' % (FLASK_FOLDER, name))
    current = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY_MASK)
    calls = await _calls(call_tool, material, FUNCTION_NAME)
    if current and current not in calls:
        raise RuntimeError('%s already has an opacity mask %s' % (name, current.get_name()))
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    call, state = await _fade_call(call_tool, material, function, -400, 600)
    if not MEL.connect_material_property(call, 'Dithered Mask', unreal.MaterialProperty.MP_OPACITY_MASK):
        raise RuntimeError('could not connect the camera fade to ' + name)
    _save(material)
    return [name, 'masked ' + state]


async def _fade_flask_translucent(call_tool, name, function):
    material = unreal.load_asset('%s/%s' % (FLASK_FOLDER, name))
    current = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY)
    if not current:
        raise RuntimeError(name + ' has no opacity input')
    multiplies = [e for e in await _expressions(call_tool, material) if isinstance(e, unreal.MaterialExpressionMultiply) and e.get_editor_property('desc') == TAG]
    if multiplies and current != multiplies[0]:
        raise RuntimeError('%s opacity comes from %s, not the camera fade multiply' % (name, current.get_name()))
    call, state = await _fade_call(call_tool, material, function, -400, 800)
    if multiplies:
        multiply = multiplies[0]
    else:
        multiply = MEL.create_material_expression(material, unreal.MaterialExpressionMultiply, -150, 700)
        multiply.set_editor_property('desc', TAG)
        _link(current, '', multiply, 'A')
    _link(call, 'Fade', multiply, 'B')
    if not MEL.connect_material_property(multiply, '', unreal.MaterialProperty.MP_OPACITY):
        raise RuntimeError('could not connect the camera fade to ' + name)
    # Thin Translucent still tints what is behind it by the transmittance color when the opacity is 0, so the color
    # also goes to white (no tint) with the fade.
    tint = await _fade_transmittance(call_tool, material, call)
    # Thin Translucent draws its specular reflection outside the opacity, so the glass rim and highlights stay at
    # opacity 0. Specular and Metallic go to 0 with the fade, which takes the reflectance (F0) to 0.
    reflect = [_fade_scalar(material, call, prop, label, default, 1200 + 150 * i)
               for i, (prop, label, default) in enumerate(TRANSLUCENT_REFLECTANCE)]
    _save(material)
    return [name, 'translucent ' + state, tint] + reflect


def _fade_scalar(material, call, prop, label, default, y):
    # Property input = its current source (or the constant default when nothing is linked) x Fade.
    desc = '%s %s' % (TAG, label)
    current = MEL.get_material_property_input_node(material, prop)
    if isinstance(current, unreal.MaterialExpressionMultiply) and current.get_editor_property('desc') == desc:
        _link(call, 'Fade', current, 'B')
        return label + ' relinked'
    multiply = MEL.create_material_expression(material, unreal.MaterialExpressionMultiply, -150, y)
    multiply.set_editor_property('desc', desc)
    if current:
        _link(current, MEL.get_material_property_input_node_output_name(material, prop), multiply, 'A')
    else:
        multiply.set_editor_property('const_a', default)
    _link(call, 'Fade', multiply, 'B')
    if not MEL.connect_material_property(multiply, '', prop):
        raise RuntimeError('could not connect the camera fade to %s %s' % (material.get_name(), label))
    return label + ' added'


async def _fade_transmittance(call_tool, material, call):
    outputs = [e for e in await _expressions(call_tool, material) if isinstance(e, unreal.MaterialExpressionThinTranslucentMaterialOutput)]
    if not outputs:
        return 'no thin translucent output'
    output = outputs[0]
    inputs = await call_tool('EditorToolset.MaterialToolset.GetExpressionInputs', materialOrFunction={'refPath': material.get_path_name()},
                             expression={'refPath': output.get_path_name()})
    color = [i for i in inputs if i['inputName'] == 'TransmittanceColor'][0]
    source = unreal.find_object(None, color['expression']['refPath']) if color['expression'] else None
    if isinstance(source, unreal.MaterialExpressionLinearInterpolate) and source.get_editor_property('desc') == TAG:
        _link(call, 'Fade', source, 'Alpha')
        return 'tint relinked'
    if not source:
        raise RuntimeError(material.get_name() + ' has no transmittance color')
    lerp = MEL.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -150, 1000)
    lerp.set_editor_property('desc', TAG)
    lerp.set_editor_property('const_a', 1.0)
    _link(source, color['outputName'], lerp, 'B')
    _link(call, 'Fade', lerp, 'Alpha')
    _link(lerp, '', output, 'TransmittanceColor')
    return 'tint added'



def _dissolve_instance(material):
    # The copies, and the sword with its blood (build_sword_blood.py), which has the dissolve and the fade of its own.
    if DISSOLVE_AMOUNT in [str(name) for name in MEL.get_scalar_parameter_names(material)]:
        return material
    copy = unreal.load_asset('%s/%s%s' % (DISSOLVE_FOLDER, material.get_name(), SUFFIX))
    if not copy:
        raise RuntimeError('no dissolve copy of ' + material.get_name())
    return copy


def _wear_dissolve_instances():
    blueprint = unreal.load_asset(PLAYER_BLUEPRINT)
    cdo = unreal.get_default_object(blueprint.generated_class())
    report = {}
    for component in cdo.get_components_by_class(unreal.SkinnedMeshComponent):
        if component.get_name() not in PLAYER_COMPONENTS:
            continue
        materials = [_dissolve_instance(m) for m in component.get_materials()]
        if list(component.get_editor_property('override_materials')) != materials:
            component.set_editor_property('override_materials', materials)
        report[component.get_name()] = [m.get_name() for m in component.get_editor_property('override_materials')]
    missing = [n for n in PLAYER_COMPONENTS if n not in report]
    if missing:
        raise RuntimeError('BP_PlayerCharacter has no ' + ', '.join(missing))
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return report


def _map_cue_to_itself():
    blueprint = unreal.load_asset(CUE)
    cdo = unreal.get_default_object(blueprint.generated_class())
    materials = dict(cdo.get_editor_property('dissolve_materials'))
    for copy in list(materials.values()):
        materials[copy] = copy
    cdo.set_editor_property('dissolve_materials', materials)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return {k.get_name(): v.get_name() for k, v in cdo.get_editor_property('dissolve_materials').items()}


async def build_player_camera_fade(call_tool):
    unreal.EditorAssetLibrary.make_directory(FOLDER)
    collection = _collection()
    function = await _build_function(call_tool, collection)
    report = {'collection': collection.get_path_name(), 'distances': {str(p.get_editor_property('parameter_name')): p.get_editor_property('default_value')
                                                                     for p in collection.get_editor_property('scalar_parameters')},
              'function': function.get_path_name()}
    report['dissolve_masters'] = [await _fade_dissolve_master(call_tool, n, function) for n in DISSOLVE_MASTERS]
    report['flask'] = [await _fade_flask_masked(call_tool, n, function) for n in FLASK_MASKED]
    report['flask'] += [await _fade_flask_translucent(call_tool, n, function) for n in FLASK_TRANSLUCENT]
    report['player'] = _wear_dissolve_instances()
    report['cue_materials'] = _map_cue_to_itself()
    return report

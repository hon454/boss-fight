# Builds the player's death dissolve materials (spec 2026-12-09-player-death-presentation AC2).
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerDeath/build_player_death_dissolve.py', encoding='utf-8').read())
#   result = await build_player_death_dissolve(call_tool)
# MF_DeathDissolve ports the noise dissolve of the NiagaraExamples M_Mannequin (panned noise on world aligned screen
# coordinates, remapped by Dissolve Width, dithered into the opacity mask, the partly dissolved band glowing) into a
# Material Attributes function. Dissolve Amount runs from 0 (whole) to 1 (gone) and the cue drives it. Before the body
# goes, the base color fades to Ash Color, and the band glows in Ember Color.
# Each knight master gets a copy that is Masked and puts MF_DeathDissolve between its last function and the output.
# Running the script again rebuilds MF_DeathDissolve in place and recreates the masters, instances and cue.
# build_player_camera_fade.py then has to run again (it adds the camera fade to the masters), and build_sword_blood.py after that (the sword
# wears a copy of the opaque master) and build_cape_embroidery.py (the embroidery of the cape, in the masked master).
# Each knight material instance gets a copy whose parent is the copied master or the copied parent instance, so every
# texture value of the original chain carries over. The original materials are not changed. The copies are brighter than the
# originals: the knight always wears them, and Maps/Arena is dark. The steel is smoother, so its edges catch the light (spec
# Q-046). apply_arena_look() sets only that.
# NS_Player_DeathAsh copies NiagaraExamples NS_Player_Teleport_Out. Its mesh spawner emits ash flakes from the skinned
# surface with the lit masked MI_SimpleDebris in User.Color (ash grey) and rises slowly. Its Glow emitter glows along
# the bones in User.EmberColor. GC_Player_DeathDissolve holds the material map, the parameter name and the system.
# The cue blueprint gets its tag after it is created, so the GameplayCueManager maps the tag to it only after the editor
# restarts. Restart the editor after the first run before testing the cue.
import json

import unreal

DEFAULT_FOLDER = '/Game/_BossFight/Player/Materials/DeathDissolve'
NOISE_TEXTURE = '/Game/_ThirdParty/NiagaraExamples/Textures/Noise/T_Hermite2Noise_CenteredTiling'
# PlayerLockGuardAsh/build_player_lock_guard_ash_sfx.py imports it.
ASH_SOUND = '/Game/_BossFight/Player/Audio/Death/SW_Player_Death_Ash'
FUNCTION_NAME = 'MF_DeathDissolve'
SUFFIX = '_Dissolve'

MASTERS = [
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/Master/M_Opaque_Master',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/Master/M_Mask_Master',
]
MASTER_LAST_FUNCTION = 'MaterialExpressionMaterialFunctionCall_11'

# Parents come before their children.
INSTANCES = [
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/INSTANCE_MASTER/MI_DC_Knight_Opaque',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/INSTANCE_MASTER/MI_DC_Knight_Mask',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/SILVER/MI_DC_Knight_Gauntlets',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/SILVER/MI_DC_Knight_Belt',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/SILVER/MI_DC_Knight_Greaves',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/SILVER/MI_DC_Knight_Knife',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/SILVER/MI_DC_Knight_Body_armor',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/OTHER/MI_DC_Knight_Head',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/GOLDEN/MI_DC_Knight_Sword_Golden',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/GOLDEN/MI_DC_Knight_Shield_Golden',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/SILVER/MI_DC_Knight_Cloth_Silver',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/OTHER/MI_DC_Knight_Cloth_Skirt_dark_red',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/OTHER/MI_DC_Knight_Cloth_Cape_dark_red',
    '/Game/_ThirdParty/DARK_C_KNIGHT/MATERIALS/INSTANCES/OTHER/MI_DC_Knight_Plume_red',
]

BRIGHTNESS_PARAMETER = 'Brightness'
BRIGHTNESS_SCALE = 1.2
ROUGHNESS_PARAMETER = 'Roughness Intensity'
ROUGHNESS_SCALE = 0.6
STEEL = ('MI_DC_Knight_Gauntlets', 'MI_DC_Knight_Greaves', 'MI_DC_Knight_Body_armor', 'MI_DC_Knight_Head', 'MI_DC_Knight_Knife', 'MI_DC_Knight_Sword_Golden')

SCALARS = {
    'Dissolve Amount': 0.0,
    'Dissolve Width': 0.12,
    'Ash Lead': 3.0,
}
VECTORS = {
    'Noise UV Tile/Speed': (48.0, 32.0, 0.0, 0.05),
    'Ash Color': (0.16, 0.15, 0.14, 1.0),
    'Ember Color': (4.0, 0.9, 0.06, 1.0),
}

ASH_SOURCE = '/Game/_ThirdParty/NiagaraExamples/FX_Player/NS_Player_Teleport_Out'
ASH_SYSTEM = '/Game/_BossFight/Player/FX/NS_Player_DeathAsh'
ASH_MATERIAL = '/Game/_ThirdParty/NiagaraExamples/Materials/MI_SimpleDebris'
ASH_EMITTER = 'Skeletal_Mesh_Particle_Spawner'
EMBER_EMITTER = 'Glow'
ASH_COLOR = (0.12, 0.11, 0.10, 1.0)
EMBER_COLOR = (2.5, 0.6, 0.06, 1.0)
# (script, module, input) -> (struct, value)
ASH_INPUTS = [
    ('ParticleSpawnScript', 'InitializeParticle', 'Lifetime Min', 'NiagaraFloat', 1.2),
    ('ParticleSpawnScript', 'InitializeParticle', 'Lifetime Max', 'NiagaraFloat', 2.6),
    ('ParticleSpawnScript', 'InitializeParticle', 'Uniform Sprite Size Min', 'NiagaraFloat', 3.0),
    ('ParticleSpawnScript', 'InitializeParticle', 'Uniform Sprite Size Max', 'NiagaraFloat', 7.0),
    ('EmitterUpdateScript', 'SpawnRate', 'SpawnRate', 'NiagaraFloat', 200.0),
    ('EmitterUpdateScript', 'SpawnBurst_Instantaneous', 'Spawn Count', 'NiagaraInt32', 48),
    ('ParticleUpdateScript', 'GravityForce', 'Gravity', 'Vector3f', (0.0, 0.0, 60.0)),
]

CUE_FOLDER = '/Game/_BossFight/Player/Cues'
CUE_NAME = 'GC_Player_DeathDissolve'
CUE_TAG = 'GameplayCue.Player.Death.Dissolve'
LEAF_INSTANCES = [
    'MI_DC_Knight_Gauntlets', 'MI_DC_Knight_Belt', 'MI_DC_Knight_Greaves', 'MI_DC_Knight_Knife', 'MI_DC_Knight_Body_armor',
    'MI_DC_Knight_Head', 'MI_DC_Knight_Sword_Golden', 'MI_DC_Knight_Shield_Golden', 'MI_DC_Knight_Cloth_Silver',
    'MI_DC_Knight_Cloth_Skirt_dark_red', 'MI_DC_Knight_Cloth_Cape_dark_red', 'MI_DC_Knight_Plume_red',
]

MEL = unreal.MaterialEditingLibrary
# Added to the dither before flooring: 1 - 0.3334, just above the masters' opacity mask clip value 0.3333.
GATE_OFFSET = 0.6666


def _find_source(path):
    asset = unreal.load_asset(path)
    if not asset:
        found = [a for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets_by_path('/Game/_ThirdParty/DARK_C_KNIGHT', recursive=True)
                 if str(a.asset_name) == path.split('/')[-1]]
        if found:
            asset = unreal.load_asset(str(found[0].package_name))
    if not asset:
        raise RuntimeError('missing ' + path)
    return asset


def _new_function(folder):
    # Rebuilds in place when the function exists, so the dissolve masters keep pointing at it.
    path = '%s/%s' % (folder, FUNCTION_NAME)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        function = unreal.load_asset(path)
        MEL.delete_all_material_expressions_in_function(function)
        return function
    function = unreal.AssetToolsHelpers.get_asset_tools().create_asset(FUNCTION_NAME, folder, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())
    if not function:
        raise RuntimeError('could not create ' + path)
    return function


def _node(function, cls, x, y):
    return MEL.create_material_expression_in_function(function, cls, x, y)


def _scalar(function, name, x, y):
    node = _node(function, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property('parameter_name', name)
    node.set_editor_property('default_value', SCALARS[name])
    node.set_editor_property('group', 'Death Dissolve')
    return node


def _vector(function, name, x, y):
    node = _node(function, unreal.MaterialExpressionVectorParameter, x, y)
    node.set_editor_property('parameter_name', name)
    r, g, b, a = VECTORS[name]
    node.set_editor_property('default_value', unreal.LinearColor(r, g, b, a))
    node.set_editor_property('group', 'Death Dissolve')
    return node


def _call(function, asset_path, x, y):
    node = _node(function, unreal.MaterialExpressionMaterialFunctionCall, x, y)
    MEL.set_material_function_call_function(node, unreal.load_asset(asset_path)) if hasattr(MEL, 'set_material_function_call_function') else node.set_material_function(unreal.load_asset(asset_path))
    return node


def _link(a, a_out, b, b_in):
    if not MEL.connect_material_expressions(a, a_out, b, b_in):
        raise RuntimeError('could not connect %s.%s -> %s.%s' % (a.get_name(), a_out, b.get_name(), b_in))


def _normalized(name):
    return name.replace('CustomizedUVs_', 'CustomizedUV').replace(' ', '').lower()


async def _pin_names(call_tool, function, node, outputs):
    tool = 'GetExpressionOutputNames' if outputs else 'GetExpressionInputNames'
    return await call_tool('EditorToolset.MaterialToolset.' + tool, expression={'refPath': node.get_path_name()})


async def _build_function(call_tool, folder):
    f = _new_function(folder)
    f.set_editor_property('description', 'Noise dissolve of the knight for the death presentation. Ported from NiagaraExamples M_Mannequin.')

    inp = _node(f, unreal.MaterialExpressionFunctionInput, -2200, 0)
    inp.set_editor_property('input_name', 'Material Attributes')
    inp.set_editor_property('input_type', unreal.FunctionInputType.FUNCTION_INPUT_MATERIAL_ATTRIBUTES)
    out = _node(f, unreal.MaterialExpressionFunctionOutput, 800, 0)
    out.set_editor_property('output_name', 'Result')

    brk = _node(f, unreal.MaterialExpressionBreakMaterialAttributes, -1900, 0)
    make = _node(f, unreal.MaterialExpressionMakeMaterialAttributes, 500, 0)
    _link(inp, '', brk, 'Attr')
    _link(make, '', out, '')

    amount = _scalar(f, 'Dissolve Amount', -2200, 700)
    width = _scalar(f, 'Dissolve Width', -2200, 900)
    tile = _vector(f, 'Noise UV Tile/Speed', -2200, 1100)

    # blend = 1 - amount: 1 keeps the body, 0 removes it (M_Mannequin "Blend").
    blend = _node(f, unreal.MaterialExpressionOneMinus, -1900, 700)
    _link(amount, '', blend, '')

    coords = _call(f, '/Engine/Functions/Engine_MaterialFunctions02/UVs/WorldSpaceAlignedScreenCoordinates', -1900, 1300)
    speed = _call(f, '/Engine/Functions/Engine_MaterialFunctions02/Utility/MakeFloat2', -1900, 1100)
    _link(tile, 'B', speed, 'X')
    _link(tile, 'B', speed, 'Y')
    panner = _node(f, unreal.MaterialExpressionPanner, -1600, 1200)
    _link(coords, 'Offset and Scaled UVS', panner, 'Coordinate')
    _link(speed, 'Result', panner, 'Speed')
    tile_rg = _node(f, unreal.MaterialExpressionComponentMask, -1600, 1050)
    tile_rg.set_editor_property('r', True)
    tile_rg.set_editor_property('g', True)
    tile_rg.set_editor_property('b', False)
    tile_rg.set_editor_property('a', False)
    _link(tile, '', tile_rg, '')
    uv = _node(f, unreal.MaterialExpressionMultiply, -1400, 1150)
    _link(panner, '', uv, 'A')
    _link(tile_rg, '', uv, 'B')
    noise = _node(f, unreal.MaterialExpressionTextureSample, -1200, 1150)
    noise.set_editor_property('texture', unreal.load_asset(NOISE_TEXTURE))
    _link(uv, '', noise, 'UVs')

    edge = _node(f, unreal.MaterialExpressionLinearInterpolate, -1200, 850)
    edge.set_editor_property('const_a', -1.0)
    _link(width, '', edge, 'B')
    _link(blend, '', edge, 'Alpha')
    level = _node(f, unreal.MaterialExpressionAdd, -1000, 1000)
    _link(noise, 'R', level, 'A')
    _link(edge, '', level, 'B')
    zero = _node(f, unreal.MaterialExpressionConstant, -1000, 1200)
    remap = _call(f, '/Engine/Functions/Engine_MaterialFunctions03/Math/RemapValueRangeNormalized', -800, 1000)
    _link(level, '', remap, 'Input')
    _link(zero, '', remap, 'Input Low')
    _link(width, '', remap, 'Input High')
    body = _node(f, unreal.MaterialExpressionSaturate, -600, 1000)
    _link(remap, 'Result', body, '')

    dither = _call(f, '/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA', -400, 1000)
    _link(body, '', dither, 'Alpha Threshold')
    # DitherTemporalAA gives the threshold plus noise in [-0.5, 0.33]. Turning it into a 0 or 1 gate (kept where it
    # is at least 0.3334, the masters' clip value) keeps a texture opacity mask (cape, plume) as it is while the body
    # is whole. Multiplying the mask by the raw dither punched holes into the mask's partly opaque texels.
    gate_offset = _node(f, unreal.MaterialExpressionAdd, -250, 1000)
    gate_offset.set_editor_property('const_b', GATE_OFFSET)
    _link(dither, 'Result', gate_offset, 'A')
    gate_floor = _node(f, unreal.MaterialExpressionFloor, -150, 1000)
    _link(gate_offset, '', gate_floor, '')
    gate = _node(f, unreal.MaterialExpressionSaturate, -50, 1000)
    _link(gate_floor, '', gate, '')
    mask = _node(f, unreal.MaterialExpressionMultiply, -100, 600)
    _link(brk, 'OpacityMask', mask, 'A')
    _link(gate, '', mask, 'B')

    ember = _vector(f, 'Ember Color', -600, 1300)
    band = _node(f, unreal.MaterialExpressionOneMinus, -400, 1250)
    _link(body, '', band, '')
    glow = _node(f, unreal.MaterialExpressionMultiply, -200, 1250)
    _link(ember, 'RGB', glow, 'A')
    _link(band, '', glow, 'B')
    emissive = _node(f, unreal.MaterialExpressionAdd, 0, 400)
    _link(brk, 'EmissiveColor', emissive, 'A')
    _link(glow, '', emissive, 'B')

    ash_lead = _scalar(f, 'Ash Lead', -1200, 400)
    ash_color = _vector(f, 'Ash Color', -1200, 200)
    ash_raw = _node(f, unreal.MaterialExpressionMultiply, -1000, 400)
    _link(amount, '', ash_raw, 'A')
    _link(ash_lead, '', ash_raw, 'B')
    ash = _node(f, unreal.MaterialExpressionSaturate, -800, 400)
    _link(ash_raw, '', ash, '')
    base = _node(f, unreal.MaterialExpressionLinearInterpolate, -100, -400)
    _link(brk, 'BaseColor', base, 'A')
    _link(ash_color, 'RGB', base, 'B')
    _link(ash, '', base, 'Alpha')
    rough = _node(f, unreal.MaterialExpressionLinearInterpolate, -100, -200)
    rough.set_editor_property('const_b', 1.0)
    _link(brk, 'Roughness', rough, 'A')
    _link(ash, '', rough, 'Alpha')
    metal = _node(f, unreal.MaterialExpressionLinearInterpolate, -100, 0)
    metal.set_editor_property('const_b', 0.0)
    _link(brk, 'Metallic', metal, 'A')
    _link(ash, '', metal, 'Alpha')

    replaced = {'basecolor': (base, ''), 'roughness': (rough, ''), 'metallic': (metal, ''), 'emissivecolor': (emissive, ''), 'opacitymask': (mask, '')}
    break_outputs = {_normalized(n): n for n in await _pin_names(call_tool, f, brk, True)}
    passed = []
    for name in await _pin_names(call_tool, f, make, False):
        key = _normalized(name)
        if key in replaced:
            node, pin = replaced[key]
            _link(node, pin, make, name)
        elif key in break_outputs:
            _link(brk, break_outputs[key], make, name)
            passed.append(name)
        else:
            raise RuntimeError('no break output for ' + name)
    MEL.update_material_function(f)
    unreal.EditorAssetLibrary.save_loaded_asset(f, False)
    return f, passed


def _duplicate(source, folder):
    name = source.get_name() + SUFFIX
    path = '%s/%s' % (folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
    copy = unreal.EditorAssetLibrary.duplicate_asset(source.get_path_name(), path)
    if not copy:
        raise RuntimeError('could not duplicate ' + source.get_path_name())
    return copy


def _build_master(source_path, function, folder):
    source = _find_source(source_path)
    copy = _duplicate(source, folder)
    copy.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    last = unreal.find_object(None, '%s:%s' % (copy.get_path_name(), MASTER_LAST_FUNCTION))
    if not last:
        raise RuntimeError('no %s in %s' % (MASTER_LAST_FUNCTION, copy.get_path_name()))
    call = MEL.create_material_expression(copy, unreal.MaterialExpressionMaterialFunctionCall, 400, 0)
    call.set_material_function(function)
    _link(last, 'Result', call, 'Material Attributes')
    if not MEL.connect_material_property(call, 'Result', unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES):
        raise RuntimeError('could not connect the dissolve to ' + copy.get_path_name())
    MEL.recompile_material(copy)
    unreal.EditorAssetLibrary.save_loaded_asset(copy, False)
    return source, copy


def _build_instances(copies, folder, instance_paths):
    built = []
    for path in instance_paths:
        source = _find_source(path)
        parent = source.get_editor_property('parent')
        new_parent = copies.get(parent.get_path_name()) if parent else None
        if not new_parent:
            raise RuntimeError('parent %s of %s has no dissolve copy' % (parent.get_path_name() if parent else None, path))
        copy = _duplicate(source, folder)
        MEL.set_material_instance_parent(copy, new_parent)
        MEL.update_material_instance(copy)
        unreal.EditorAssetLibrary.save_loaded_asset(copy, False)
        copies[source.get_path_name()] = copy
        built.append((source.get_path_name(), copy.get_path_name(), new_parent.get_name()))
    return built


def apply_arena_look(folder=DEFAULT_FOLDER, instance_paths=INSTANCES):
    """Sets the brightness of every copy and the roughness of the steel from the originals, so a second run does not add up."""
    applied = {}
    for path in instance_paths:
        source = _find_source(path)
        copy = unreal.load_asset('%s/%s%s' % (folder, source.get_name(), SUFFIX))
        scales = {BRIGHTNESS_PARAMETER: BRIGHTNESS_SCALE}
        if source.get_name() in STEEL:
            scales[ROUGHNESS_PARAMETER] = ROUGHNESS_SCALE
        names = [str(name) for name in MEL.get_scalar_parameter_names(source)]
        for parameter, scale in scales.items():
            if parameter in names:
                value = MEL.get_material_instance_scalar_parameter_value(source, parameter) * scale
                MEL.set_material_instance_scalar_parameter_value(copy, parameter, value)
                applied.setdefault(copy.get_name(), {})[parameter] = value
        MEL.update_material_instance(copy)
        unreal.EditorAssetLibrary.save_loaded_asset(copy, False)
    return applied


def _color(rgba):
    return {'r': rgba[0], 'g': rgba[1], 'b': rgba[2], 'a': rgba[3]}


def _input_value(struct, value):
    if struct == 'Vector3f':
        return {'struct': {'refPath': '/Script/CoreUObject.Vector3f'}, 'value': {'x': value[0], 'y': value[1], 'z': value[2]}}
    return {'struct': {'refPath': '/Script/Niagara.' + struct}, 'value': {'value': value}}


async def _build_ash_system(call_tool):
    if unreal.EditorAssetLibrary.does_asset_exist(ASH_SYSTEM):
        if not unreal.EditorAssetLibrary.delete_asset(ASH_SYSTEM):
            raise RuntimeError('could not delete ' + ASH_SYSTEM)
    unreal.EditorAssetLibrary.make_directory(ASH_SYSTEM.rsplit('/', 1)[0])
    if not unreal.EditorAssetLibrary.duplicate_asset(ASH_SOURCE, ASH_SYSTEM):
        raise RuntimeError('could not duplicate ' + ASH_SOURCE)
    system = {'refPath': '%s.%s' % (ASH_SYSTEM, ASH_SYSTEM.split('/')[-1])}
    color_type = {'classStructOrEnum': {'refPath': '/Script/CoreUObject.LinearColor'}}
    await call_tool('NiagaraToolsets.NiagaraToolset_System.AddUserVariables', system=system, variablesToAdd=[
        {'name': 'User.Color', 'type': color_type, 'description': 'Ash flake color',
         'defaultValue': {'struct': {'refPath': '/Script/CoreUObject.LinearColor'}, 'value': _color(ASH_COLOR)}},
        {'name': 'User.EmberColor', 'type': color_type, 'description': 'Ember glow color along the bones',
         'defaultValue': {'struct': {'refPath': '/Script/CoreUObject.LinearColor'}, 'value': _color(EMBER_COLOR)}},
    ])
    await call_tool('NiagaraToolsets.NiagaraToolset_System.SetStackInputData',
                    stackInputRef={'system': system, 'emitterName': EMBER_EMITTER, 'scriptName': 'ParticleSpawnScript', 'moduleName': 'InitializeParticle', 'inputNameStack': ['Color']},
                    inputData={'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_Linked'},
                               'value': {'linkedVariable': {'name': 'User.EmberColor', 'type': color_type}}})
    for script, module, name, struct, value in ASH_INPUTS:
        await call_tool('NiagaraToolsets.NiagaraToolset_System.SetStackInputData',
                        stackInputRef={'system': system, 'emitterName': ASH_EMITTER, 'scriptName': script, 'moduleName': module, 'inputNameStack': [name]},
                        inputData=_input_value(struct, value))
    await call_tool('NiagaraToolsets.NiagaraToolset_System.SetRendererData',
                    rendererRef={'system': system, 'emitterName': ASH_EMITTER, 'rendererIndex': 0},
                    rendererData={'propertyValues': json.dumps({'Material': {'refPath': '%s.%s' % (ASH_MATERIAL, ASH_MATERIAL.split('/')[-1])}})})
    asset = unreal.load_asset(ASH_SYSTEM)
    unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    return asset


async def _build_cue(call_tool, mapping, ash):
    path = '%s/%s' % (CUE_FOLDER, CUE_NAME)
    ash_sound = unreal.load_asset(ASH_SOUND)
    if not ash_sound:
        raise RuntimeError('missing ' + ASH_SOUND)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.BFGameplayCueNotify_DeathDissolve)
    cue = unreal.AssetToolsHelpers.get_asset_tools().create_asset(CUE_NAME, CUE_FOLDER, unreal.Blueprint, factory)
    if not cue:
        raise RuntimeError('could not create ' + path)
    unreal.BlueprintEditorLibrary.compile_blueprint(cue)
    cdo_path = '%s.Default__%s_C' % (path, CUE_NAME)
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': cdo_path}, values=json.dumps({'GameplayCueTag': {'tagName': CUE_TAG}}))
    cdo = unreal.find_object(None, cdo_path)
    materials = {}
    for original, copy in mapping.items():
        if original.split('/')[-1].split('.')[0] in LEAF_INSTANCES:
            materials[unreal.load_asset(original)] = unreal.load_asset(copy)
    cdo.set_editor_property('dissolve_materials', materials)
    cdo.set_editor_property('dissolve_amount_parameter', 'Dissolve Amount')
    cdo.set_editor_property('ash_system', ash)
    cdo.set_editor_property('ash_sound', ash_sound)
    unreal.BlueprintEditorLibrary.compile_blueprint(cue)
    unreal.EditorAssetLibrary.save_loaded_asset(cue, False)
    return cue, cdo


async def build_player_death_dissolve(call_tool, folder=DEFAULT_FOLDER, masters=None, instances=None, with_cue=True):
    unreal.EditorAssetLibrary.make_directory(folder)
    function, passed = await _build_function(call_tool, folder)
    copies = {}
    report = {'function': function.get_path_name(), 'passed_through': passed, 'masters': [], 'instances': []}
    for path in masters or MASTERS:
        source, copy = _build_master(path, function, folder)
        copies[source.get_path_name()] = copy
        report['masters'].append((source.get_path_name(), copy.get_path_name(), str(copy.get_editor_property('blend_mode'))))
    report['instances'] = _build_instances(copies, folder, instances or INSTANCES)
    report['arena_look'] = apply_arena_look(folder, instances or INSTANCES)
    report['mapping'] = {k: v.get_path_name() for k, v in copies.items() if isinstance(v, unreal.MaterialInstance)}
    if with_cue:
        ash = await _build_ash_system(call_tool)
        cue, cdo = await _build_cue(call_tool, report['mapping'], ash)
        report['ash_system'] = ash.get_path_name()
        report['cue'] = cue.get_path_name()
        report['cue_tag'] = str(cdo.get_editor_property('gameplay_cue_tag'))
        report['cue_materials'] = {k.get_name(): v.get_name() for k, v in cdo.get_editor_property('dissolve_materials').items()}
    return report

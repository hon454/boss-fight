# Builds the embroidery of the emblem on the cape (Q-124). Three steps:
#   1. in the editor with Tools\Editor.ps1 python:
#      exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerCape/build_cape_embroidery.py', encoding='utf-8').read())
#      result = export_cape_emblem()
#   2. python SourceArt/Authoring/PlayerCape/make_cape_embroidery_texture.py (system Python)
#   3. the exec line again, then: result = await build_cape_embroidery(call_tool)
# The emblem is a mask that blends two cloths with the same normal map, so it looked printed. MF_CapeEmbroidery takes and returns Material
# Attributes and gives the emblem raised threads and a roughness of its own. It leaves the color and the opacity mask alone. The threads come
# from the same mask and lie at the same place: the function reads the parameters that place the mask (Mask_TranslateX and so on).
# M_Mask_Master_Dissolve gets it before MF_DeathDissolve, so the embroidery turns to ash and fades with the cape. The static switch Cape
# Embroidery is on in the cape's instance only, so the other materials of the master do not pay for it.
# The knight wears that instance alive and dead (build_player_camera_fade.py), so nothing else has to change.
# Run step 3 again after build_player_death_dissolve.py, which makes the master anew, and after build_player_camera_fade.py, which links the
# master's last function straight to the dissolve.
import os

import unreal

exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/PlayerCameraFade/build_player_camera_fade.py', encoding='utf-8').read())

CAPE_FOLDER = '/Game/_BossFight/Player/Materials/Cape'
CAPE_OUTPUT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_cape_embroidery/'
CAPE_EMBLEM = '/Game/_ThirdParty/DARK_C_KNIGHT/TEXTURES/ORNAMENTS/T_Knight_ornament_O'
CAPE_TEXTURE, CAPE_FUNCTION, CAPE_SWITCH = 'T_Player_Cape_Embroidery', 'MF_CapeEmbroidery', 'Cape Embroidery'
CAPE_MASTER = DISSOLVE_FOLDER + '/M_Mask_Master_Dissolve'
CAPE_INSTANCE = DISSOLVE_FOLDER + '/MI_DC_Knight_Cloth_Cape_dark_red_Dissolve'
# The names in MF_Blend_material of the knight, and its default values.
CAPE_PLACE = {'Mask_TranslateX': 0.5, 'Mask_TranslateY': 0.5, 'Mask_ScaleX': 1.0, 'Mask_ScaleY': 1.0}
CAPE_VALUES = {
    'Embroidery Height': 1.0,       # how far the threads stand out
    'Embroidery Weave': 0.25,       # how much of the weave of the cloth shows through the threads
    'Embroidery Roughness': 0.5,
    'Embroidery Specular': 0.35,
    'Embroidery Shade': 0.8,        # how dark it is between the threads
}
# Mips to skip. The renderer sharpens textures for the upscaler, and threads of about one pixel then flash when the knight or the camera moves.
CAPE_SOFTNESS = 'Embroidery Softness', 1.0
# The names and default values in MF_DeathDissolve. The threads leave as the ash covers the color of the emblem.
CAPE_ASH = {'Dissolve Amount': 0.0, 'Ash Lead': 3.0}
# Slopes are stored as in make_cape_embroidery_texture.py, with the same range. What the mips average away of them goes to the roughness.
CAPE_CODE = '''const float Range = 1.5;
float whole = 1 - saturate(Amount * Lead);
float2 slope = (Picture.rg * 255 - 128) / 127 * Range * whole;
float lost = max(0, Picture.b * Range * Range * whole * whole - dot(slope, slope)) * Height * Height;
float cover = saturate(Picture.a * 2) * whole, top = saturate(Picture.a * 2 - 1);
float2 weave = Normal.xy / max(Normal.z, .1) * lerp(1, Weave, cover);
OutNormal = normalize(float3(weave - slope * Height, 1));
float rough = pow(Thread, 4) + min(lost, .25);
OutRoughness = lerp(Roughness, saturate(pow(rough, .25)), cover);
OutSpecular = lerp(Specular, Shine, cover);
return Occlusion * lerp(1, lerp(1 - Shade, 1, top), cover);'''


def export_cape_emblem():
    os.makedirs(CAPE_OUTPUT, exist_ok=True)
    task = unreal.AssetExportTask()
    for key, value in {'object': unreal.load_asset(CAPE_EMBLEM), 'filename': CAPE_OUTPUT + CAPE_EMBLEM.split('/')[-1] + '.png', 'automated': True, 'prompt': False,
                       'replace_identical': True, 'exporter': unreal.TextureExporterPNG()}.items():
        task.set_editor_property(key, value)
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError('could not export ' + CAPE_EMBLEM)
    return task.get_editor_property('filename')


def _cape_texture():
    source = CAPE_OUTPUT + CAPE_TEXTURE + '.png'
    if not os.path.exists(source):
        raise RuntimeError('run make_cape_embroidery_texture.py first')
    task = unreal.AssetImportTask()
    for key, value in {'filename': source, 'destination_path': CAPE_FOLDER, 'destination_name': CAPE_TEXTURE, 'replace_existing': True, 'automated': True, 'save': False}.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset('%s/%s' % (CAPE_FOLDER, CAPE_TEXTURE))
    # The mask does not repeat over the cape, so the threads do not either.
    for key, value in {'srgb': False, 'compression_settings': unreal.TextureCompressionSettings.TC_BC7, 'lod_group': unreal.TextureGroup.TEXTUREGROUP_CHARACTER,
                       'address_x': unreal.TextureAddress.TA_CLAMP, 'address_y': unreal.TextureAddress.TA_CLAMP}.items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    return texture


async def _cape_function(call_tool, texture):
    f = _function(CAPE_FOLDER, CAPE_FUNCTION)
    f.set_editor_property('description', 'Raised threads on the emblem of the cape (Q-124). The color and the opacity mask stay.')

    def scalar(name, value, y):
        node = _node(f, unreal.MaterialExpressionScalarParameter, -1900, y)
        for key, setting in {'parameter_name': name, 'default_value': value, 'group': 'Cape Embroidery'}.items():
            node.set_editor_property(key, setting)
        return node, ''

    def custom(code, inputs, size, x, y, more=()):
        node = _node(f, unreal.MaterialExpressionCustom, x, y)
        pins, outputs = [], []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        for name, width in more:
            output = unreal.CustomOutput()
            output.set_editor_property('output_name', name)
            output.set_editor_property('output_type', getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT%d' % width))
            outputs.append(output)
        for key, value in {'code': code, 'inputs': pins, 'additional_outputs': outputs, 'output_type': getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT%d' % size)}.items():
            node.set_editor_property(key, value)
        for name, (source, output) in inputs.items():
            _link(source, output, node, name)
        return node

    attributes = _node(f, unreal.MaterialExpressionFunctionInput, -1900, 0)
    for key, value in {'input_name': 'Material Attributes', 'input_type': unreal.FunctionInputType.FUNCTION_INPUT_MATERIAL_ATTRIBUTES, 'use_preview_value_as_default': True}.items():
        attributes.set_editor_property(key, value)
    get = _node(f, unreal.MaterialExpressionBreakMaterialAttributes, -1300, 0)
    make = _node(f, unreal.MaterialExpressionMakeMaterialAttributes, 0, 0)
    _link(attributes, '', get, 'Attr')
    outputs = {_normalized(name): name for name in await _pin_names(call_tool, get, True)}

    place = {name: scalar(name, value, 1300 + 150 * i) for i, (name, value) in enumerate(CAPE_PLACE.items())}
    uv = custom('return (UV * 2 - float2(TranslateX, TranslateY)) * float2(ScaleX, ScaleY);',
                {'UV': (_node(f, unreal.MaterialExpressionTextureCoordinate, -1900, 1150), ''), **{name.split('_')[1]: node for name, node in place.items()}}, 2, -1500, 1300)
    picture = _node(f, unreal.MaterialExpressionTextureSample, -1200, 1300)
    picture.set_editor_property('texture', texture)
    picture.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    picture.set_editor_property('mip_value_mode', unreal.TextureMipValueMode.TMVM_MIP_BIAS)
    _link(uv, '', picture, 'UVs')
    _link(*scalar(*CAPE_SOFTNESS, 1950), picture, 'MipBias')
    values = [scalar(name, value, 400 + 150 * i) for i, (name, value) in enumerate(CAPE_VALUES.items())]
    ash = {name.split()[-1]: scalar(name, value, 2100 + 150 * i) for i, (name, value) in enumerate(CAPE_ASH.items())}
    old = {name: (get, outputs[key]) for name, key in {'Normal': 'normal', 'Roughness': 'roughness', 'Specular': 'specular', 'Occlusion': 'ambientocclusion'}.items()}
    threads = custom(CAPE_CODE, {**old, 'Picture': (picture, 'RGBA'), **dict(zip(('Height', 'Weave', 'Thread', 'Shine', 'Shade'), values)), **ash}, 1, -600, 500,
                     (('OutNormal', 3), ('OutRoughness', 1), ('OutSpecular', 1)))
    changed = {'normal': 'OutNormal', 'roughness': 'OutRoughness', 'specular': 'OutSpecular', 'ambientocclusion': 'return'}
    for name in await _pin_names(call_tool, make, False):
        key = _normalized(name)
        _link(*((threads, changed[key]) if key in changed else (get, outputs[key])), make, name)
    switch = _node(f, unreal.MaterialExpressionStaticSwitchParameter, 300, 0)
    for key, value in {'parameter_name': CAPE_SWITCH, 'default_value': False, 'group': 'Cape Embroidery'}.items():
        switch.set_editor_property(key, value)
    _link(make, '', switch, 'True')
    _link(attributes, '', switch, 'False')
    _link(switch, '', _output(f, 'Result', 0, 600, 0), '')
    MEL.update_material_function(f)
    unreal.EditorAssetLibrary.save_loaded_asset(f, False)
    return f


async def build_cape_embroidery(call_tool):
    unreal.EditorAssetLibrary.make_directory(CAPE_FOLDER)
    instance = unreal.load_asset(CAPE_INSTANCE)
    function = await _cape_function(call_tool, _cape_texture())
    master = unreal.load_asset(CAPE_MASTER)
    last = unreal.find_object(None, '%s:%s' % (master.get_path_name(), DISSOLVE_MASTER_LAST_FUNCTION))
    dissolve = await _calls(call_tool, master, DISSOLVE_FUNCTION)
    if not last or len(dissolve) != 1:
        raise RuntimeError('%s: last function %s, %d dissolve calls' % (CAPE_MASTER, last, len(dissolve)))
    call, state = await _fade_call(call_tool, master, function, 200, 300)
    _link(last, 'Result', call, 'Material Attributes')
    _link(call, 'Result', dissolve[0], 'Material Attributes')
    _save(master)
    MEL.set_material_instance_static_switch_parameter_value(instance, CAPE_SWITCH, True)
    MEL.update_material_instance(instance)
    unreal.EditorAssetLibrary.save_loaded_asset(instance, False)
    statistics = MEL.get_statistics(instance)
    return {'call': state, 'switch': MEL.get_material_instance_static_switch_parameter_value(instance, CAPE_SWITCH),
            'place': {name: MEL.get_material_instance_scalar_parameter_value(instance, name) for name in CAPE_PLACE},
            'cape': (statistics.num_pixel_shader_instructions, statistics.num_samplers)}

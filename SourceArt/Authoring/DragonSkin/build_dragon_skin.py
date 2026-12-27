# Builds the dragon's skin (Q-107): normal maps that read X from the right channel, and a slightly brighter color with less shine.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/DragonSkin/build_dragon_skin.py', encoding='utf-8').read())
#   result = build_dragon_skin()
# The normal maps of Content/Fab/UltimateDragonBoss keep X in alpha and Y in green, but the engine reads red and green. The script moves
# alpha to red, computes Z and imports the result as T_Dragon_Body_N and T_Dragon_Wing_N. The originals stay as they are.
# M_Dragon gets three parameters. Skin Brightness multiplies the color. Skin Dark Curve below 1 lifts the colors darker than 0.2.
# Skin Specular multiplies the specular of the camera fade.
# build_dragon_camera_fade.py links the color, the emissive and the specular of the same material. The skin color goes between the texture
# and the nodes of the camera fade, and the camera fade links its specular to the skin's node when there is one. So the two scripts
# can run in any order, and again. The inside of the body reads the skin color too, but its flat share is INSIDE_SKIN in that script.
import os
import unreal

exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/DragonCameraFade/build_dragon_camera_fade.py', encoding='utf-8').read())

SKIN_SOURCE = '/Game/Fab/UltimateDragonBoss/Textures/T_Dragon_%s_NM'
SKIN_TEXTURES = '/Game/_BossFight/Dragon/Textures'
SKIN_OUTPUT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_dragon_skin/'
SKIN_PARTS = ('Body', 'Wing')
# The user chose these on 2026-12-27 from pictures (Q-046).
SKIN_COLOR = (('Skin Brightness', 1.3), ('Skin Dark Curve', 0.75))
SKIN_SPECULAR = ('Skin Specular', 0.8)
SKIN_COLOR_CODE = '''float luminance = max(dot(Color, float3(.2126, .7152, .0722)), 1e-4);
return saturate(Color * SkinBrightness * max(1, pow(luminance / .2, SkinDarkCurve - 1)));'''


def _read_tga(path):
    # The four channels of a 32-bit true color TGA, plain or run-length encoded, and the byte with its row order.
    data = open(path, 'rb').read()
    kind, width, height, bits, order = data[2], data[12] | data[13] << 8, data[14] | data[15] << 8, data[16], data[17]
    if kind not in (2, 10) or bits != 32:
        raise RuntimeError('%s is not a 32-bit true color TGA (type %d, %d bits)' % (path, kind, bits))
    at, size = 18 + data[0], width * height * 4
    if kind == 2:
        pixels = data[at:at + size]
    else:
        pixels = bytearray()
        while len(pixels) < size:
            count = (data[at] & 127) + 1
            if data[at] & 128:
                pixels += data[at + 1:at + 5] * count
                at += 5
            else:
                pixels += data[at + 1:at + 1 + 4 * count]
                at += 1 + 4 * count
    if len(pixels) != size:
        raise RuntimeError('%s holds %d bytes of pixels, not %d' % (path, len(pixels), size))
    return width, height, order & 0x30, pixels[2::4], pixels[1::4], pixels[0::4], pixels[3::4]


def _write_tga(path, width, height, order, red, green, blue):
    pixels = bytearray(width * height * 3)
    pixels[0::3], pixels[1::3], pixels[2::3] = blue, green, red
    with open(path, 'wb') as file:
        file.write(bytes([0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, width & 255, width >> 8, height & 255, height >> 8, 24, order]) + pixels)


def _per_xy(x, y, table):
    # table[x << 8 | y] for every pixel.
    pairs = bytearray(len(x) * 2)
    pairs[0::2], pairs[1::2] = y, x
    return bytes(map(table.__getitem__, memoryview(pairs).cast('H')))


def _normal_map(part):
    source = unreal.load_asset(SKIN_SOURCE % part)
    if not source:
        raise RuntimeError('missing ' + SKIN_SOURCE % part)
    os.makedirs(SKIN_OUTPUT, exist_ok=True)
    exported, fixed = SKIN_OUTPUT + source.get_name() + '.tga', '%sT_Dragon_%s_N.tga' % (SKIN_OUTPUT, part)
    task = unreal.AssetExportTask()
    for key, value in {'object': source, 'filename': exported, 'automated': True, 'prompt': False, 'replace_identical': True, 'exporter': unreal.TextureExporterTGA()}.items():
        task.set_editor_property(key, value)
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError('could not export ' + source.get_name())
    width, height, order, red, green, _, alpha = _read_tga(exported)
    unit = [i / 127.5 - 1 for i in range(256)]
    blue = bytes(round((max(0.0, 1 - x * x - y * y) ** 0.5 + 1) * 127.5) for x in unit for y in unit)
    outside = bytes(x * x + y * y > 1.02 for x in unit for y in unit)
    _write_tga(fixed, width, height, order, alpha, green, _per_xy(alpha, green, blue))

    task = unreal.AssetImportTask()
    for key, value in {'filename': fixed, 'destination_path': SKIN_TEXTURES, 'destination_name': 'T_Dragon_%s_N' % part, 'replace_existing': True, 'automated': True, 'save': False}.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset('%s/T_Dragon_%s_N' % (SKIN_TEXTURES, part))
    if not texture:
        raise RuntimeError('could not import ' + fixed)
    for key, value in {'srgb': False, 'compression_settings': unreal.TextureCompressionSettings.TC_NORMALMAP,
                       'lod_group': unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP, 'flip_green_channel': False}.items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    # The share of pixels whose X and Y do not fit in a unit vector shows a wrong channel.
    share = lambda x: round(100 * sum(_per_xy(x, green, outside)) / len(green), 3)
    return texture, {'size': [width, height], 'outside the unit circle, %': {'red': share(red), 'alpha': share(alpha)}}


def _skin_node(material, cls, x, y):
    node = MEL.create_material_expression(material, cls, x, y)
    node.set_editor_property('desc', SKIN_NOTE)
    return node


def _skin_parameter(material, name, value, x, y):
    node = _skin_node(material, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property('parameter_name', name)
    node.set_editor_property('group', 'Skin')
    node.set_editor_property('default_value', value)
    return node


def _brighten(material):
    nodes = _inside_nodes(material)
    if nodes:
        texture = MEL.get_inputs_for_material_expression(material, nodes['base'])[0]
        output = MEL.get_input_node_output_name_for_material_expression(nodes['base'], texture)
    else:
        texture = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_BASE_COLOR)
        output = MEL.get_material_property_input_node_output_name(material, unreal.MaterialProperty.MP_BASE_COLOR)
    if texture.get_editor_property('desc') == SKIN_NOTE:
        skin = texture
        skin.set_editor_property('code', SKIN_COLOR_CODE)
        for node, (name, value) in zip(MEL.get_inputs_for_material_expression(material, skin)[1:], SKIN_COLOR):
            node.set_editor_property('default_value', value)
    else:
        skin = _skin_node(material, unreal.MaterialExpressionCustom, -800, 1100)
        skin.set_editor_property('code', SKIN_COLOR_CODE)
        skin.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        pins = []
        for name in ['Color'] + [name.replace(' ', '') for name, _ in SKIN_COLOR]:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        skin.set_editor_property('inputs', pins)
        _link(texture, output, skin, 'Color')
        for i, (name, value) in enumerate(SKIN_COLOR):
            _link(_skin_parameter(material, name, value, -1100, 1200 + 100 * i), '', skin, name.replace(' ', ''))
    if nodes:
        _link(skin, '', nodes['base'], 'A')
        _link(skin, '', nodes['inside_texture'], 'A')
    else:
        _connect(material, skin, '', unreal.MaterialProperty.MP_BASE_COLOR)


def _dull(material):
    specular = unreal.MaterialProperty.MP_SPECULAR
    source, output = MEL.get_material_property_input_node(material, specular), MEL.get_material_property_input_node_output_name(material, specular)
    if source and source.get_editor_property('desc') == SKIN_NOTE:
        MEL.get_inputs_for_material_expression(material, source)[1].set_editor_property('default_value', SKIN_SPECULAR[1])
        return
    node = _skin_node(material, unreal.MaterialExpressionMultiply, -150, 1350)
    node.set_editor_property('const_a', SPECULAR)
    if source:
        _link(source, output, node, 'A')
    _link(_skin_parameter(material, *SKIN_SPECULAR, -350, 1400), '', node, 'B')
    _connect(material, node, '', specular)


def _skin_material(textures):
    material = unreal.load_asset('%s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    if not material:
        raise RuntimeError('missing %s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    normal = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_NORMAL)
    normal.set_editor_property('texture', textures['Body'])
    _brighten(material)
    _dull(material)
    _save(material)
    parameter = normal.get_editor_property('parameter_name')
    report = {}
    for part in SKIN_PARTS:
        instance = unreal.load_asset('%s/MI_Dragon_%s' % (DRAGON_FOLDER, part))
        MEL.set_material_instance_texture_parameter_value(instance, parameter, textures[part])
        MEL.update_material_instance(instance)
        used = MEL.get_material_instance_texture_parameter_value(instance, parameter)
        if used != textures[part]:
            raise RuntimeError('%s reads its normal map from %s' % (instance.get_name(), used))
        unreal.EditorAssetLibrary.save_loaded_asset(instance, False)
        report[instance.get_name()] = {'normal': used.get_name(), **{name: round(MEL.get_material_instance_scalar_parameter_value(instance, name), 4) for name, _ in (*SKIN_COLOR, SKIN_SPECULAR)}}
    return report


def build_dragon_skin():
    report, textures = {}, {}
    for part in SKIN_PARTS:
        textures[part], report['T_Dragon_%s_N' % part] = _normal_map(part)
    report['material'] = _skin_material(textures)
    return report

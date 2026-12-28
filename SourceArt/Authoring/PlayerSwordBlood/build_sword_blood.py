# Builds the blood on the sword (Q-112). The user chose it from three drafts (2026-12-28). Two steps:
#   1. python SourceArt/Authoring/PlayerSwordBlood/make_sword_blood_texture.py (system Python)
#   2. in the editor with Tools\Editor.ps1 python:
#      exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerSwordBlood/build_sword_blood.py', encoding='utf-8').read())
#      result = await build_sword_blood(call_tool)
# MF_SwordBlood takes and returns Material Attributes and puts the blood of T_Player_SwordBlood over them. M_Player_SwordBlood is a copy of
# M_Opaque_Master_Dissolve with MF_SwordBlood before MF_DeathDissolve: the blood dissolves and fades with the sword. MI_Player_SwordBlood keeps
# every value of the sword's own instances, and the sword of BP_PlayerCharacter wears it. GC_Player_DeathDissolve needs no row for it, because
# the material can dissolve on its own. The scalar Blood Amount is custom primitive data that UBFWeaponBloodComponent sets on the sword mesh by its
# name, 0 clean, 1 fresh. At 0 the sword looks as it does without the blood. How long it stays is in DA_Player_Sword.
# Run this again after build_player_death_dissolve.py or build_player_camera_fade.py, or the sword keeps a copy of the old master.
import os

import unreal

exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/PlayerCameraFade/build_player_camera_fade.py', encoding='utf-8').read())

BLOOD_FOLDER = '/Game/_BossFight/Player/Materials/SwordBlood'
BLOOD_OUTPUT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_sword_blood/'
BLOOD_TEXTURE, BLOOD_FUNCTION, BLOOD_MASTER, BLOOD_INSTANCE = 'T_Player_SwordBlood', 'MF_SwordBlood', 'M_Player_SwordBlood', 'MI_Player_SwordBlood'
SWORD_MASTER = DISSOLVE_FOLDER + '/M_Opaque_Master_Dissolve'
# Parent first.
SWORD_INSTANCES = [(DISSOLVE_FOLDER + '/MI_DC_Knight_Opaque_Dissolve', BLOOD_INSTANCE + '_Base'), (DISSOLVE_FOLDER + '/MI_DC_Knight_Sword_Golden_Dissolve', BLOOD_INSTANCE)]
BLOOD_AMOUNT = 'Blood Amount'
BLOOD_WEAPON, BLOOD_FADE_SECONDS = '/Game/_BossFight/Player/Data/DA_Player_Sword', 8.0
# Linear.
BLOOD_COLORS = {'Blood Thin': (0.115, 0.0040, 0.0030), 'Blood Thick': (0.036, 0.0014, 0.0012)}
BLOOD_ROUGHNESS, BLOOD_SPECULAR = 0.32, 0.25
# The blade lies along z of the sword mesh, its width along x. In cm, the same as in make_sword_blood_texture.py.
BLOOD_MASK_CODE = '''if (Amount <= 0) return 0;
float2 uv = float2((Place.z - 12) / 108, saturate(Place.x / 7 + .5));
if (uv.x < 0 || uv.x > 1) return 0;
float2 share = float2(1, .5), fine = share * View.MaterialTextureDerivativeMultiply;
float4 blood = Texture2DSampleGrad(Picture, PictureSampler, (uv + float2(0, Facing.y > 0 ? 1 : 0)) * share, ddx(uv) * fine, ddy(uv) * fine);
return float2(smoothstep(0, .22, blood.r - 1 + Amount), blood.g);'''


def _blood_function():
    f = _function(BLOOD_FOLDER, BLOOD_FUNCTION)
    f.set_editor_property('description', 'Blood on the blade of the sword (Q-112). Blood Amount: 0 clean, 1 fresh. Custom primitive data.')
    attributes = _node(f, unreal.MaterialExpressionFunctionInput, -1600, 0)
    for key, value in {'input_name': 'Material Attributes', 'input_type': unreal.FunctionInputType.FUNCTION_INPUT_MATERIAL_ATTRIBUTES, 'use_preview_value_as_default': True}.items():
        attributes.set_editor_property(key, value)

    def custom(code, inputs, size, x, y):
        node = _node(f, unreal.MaterialExpressionCustom, x, y)
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        for key, value in {'code': code, 'inputs': pins, 'output_type': getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT%d' % size)}.items():
            node.set_editor_property(key, value)
        for name, (source, output) in inputs.items():
            _link(source, output, node, name)
        return node

    def carried(cls, y):
        node = _node(f, unreal.MaterialExpressionVertexInterpolator, -1300, y)
        _link(_node(f, cls, -1600, y), '', node, '')
        return node, ''
    amount = _node(f, unreal.MaterialExpressionScalarParameter, -1600, 500)
    for key, value in {'parameter_name': BLOOD_AMOUNT, 'group': 'Blood', 'default_value': 0.0, 'use_custom_primitive_data': True, 'primitive_data_index': 0}.items():
        amount.set_editor_property(key, value)
    vectors = {}
    for i, (name, value) in enumerate(BLOOD_COLORS.items()):
        vectors[name] = _node(f, unreal.MaterialExpressionVectorParameter, -1600, 650 + 200 * i)
        for key, setting in {'parameter_name': name, 'group': 'Blood', 'default_value': unreal.LinearColor(*value, 1.0)}.items():
            vectors[name].set_editor_property(key, setting)
    picture = _node(f, unreal.MaterialExpressionTextureObject, -1600, 1300)
    picture.set_editor_property('texture', unreal.load_asset('%s/%s' % (BLOOD_FOLDER, BLOOD_TEXTURE)))
    picture.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mask = (custom(BLOOD_MASK_CODE, {'Amount': (amount, ''), 'Place': carried(unreal.MaterialExpressionPreSkinnedPosition, 1450), 'Facing': carried(unreal.MaterialExpressionPreSkinnedNormal, 1600),
                                     'Picture': (picture, '')}, 2, -1000, 600), '')
    get = _node(f, unreal.MaterialExpressionBreakMaterialAttributes, -1000, 0)
    _link(attributes, '', get, 'Attr')
    return f, attributes, get, mask, vectors, custom


def _dress_sword(material):
    blueprint = unreal.load_asset(PLAYER_BLUEPRINT)
    sword = next(c for c in unreal.get_default_object(blueprint.generated_class()).get_components_by_class(unreal.SkinnedMeshComponent) if c.get_name() == 'WeaponMesh')
    sword.set_editor_property('override_materials', [material])
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)


async def build_sword_blood(call_tool):
    source = BLOOD_OUTPUT + BLOOD_TEXTURE + '.png'
    if not os.path.exists(source):
        raise RuntimeError('run make_sword_blood_texture.py first')
    task = unreal.AssetImportTask()
    for key, value in {'filename': source, 'destination_path': BLOOD_FOLDER, 'destination_name': BLOOD_TEXTURE, 'replace_existing': True, 'automated': True, 'save': False}.items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset('%s/%s' % (BLOOD_FOLDER, BLOOD_TEXTURE))
    for key, value in {'srgb': False, 'compression_settings': unreal.TextureCompressionSettings.TC_BC7, 'lod_group': unreal.TextureGroup.TEXTUREGROUP_WEAPON,
                       'address_x': unreal.TextureAddress.TA_CLAMP, 'address_y': unreal.TextureAddress.TA_CLAMP}.items():
        texture.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)

    f, attributes, get, mask, vectors, custom = _blood_function()
    make = _node(f, unreal.MaterialExpressionMakeMaterialAttributes, 0, 0)
    outputs = {_normalized(name): name for name in await _pin_names(call_tool, get, True)}
    inputs = {_normalized(name): name for name in await _pin_names(call_tool, make, False)}
    old = lambda key: {'Old': (get, outputs[key]), 'Mask': mask}
    changed = {
        'basecolor': custom('return lerp(Old, lerp(Thin, Thick, smoothstep(.25, .8, Mask.y)), Mask.x * .94);', {**old('basecolor'), 'Thin': (vectors['Blood Thin'], ''), 'Thick': (vectors['Blood Thick'], '')}, 3, -500, 300),
        'metallic': custom('return lerp(Old, 0, Mask.x);', old('metallic'), 1, -500, 500),
        'roughness': custom('return lerp(Old, %g, Mask.x);' % BLOOD_ROUGHNESS, old('roughness'), 1, -500, 700),
        'specular': custom('return lerp(Old, %g, Mask.x);' % BLOOD_SPECULAR, old('specular'), 1, -500, 900),
    }
    for key, name in inputs.items():
        _link(*((changed[key], '') if key in changed else (get, outputs[key])), make, name)
    _link(make, '', _output(f, 'Result', 0, 300, 0), '')
    MEL.update_material_function(f)
    unreal.EditorAssetLibrary.save_loaded_asset(f, False)

    # Copies made anew, so they take over every change of the sword's own materials.
    _dress_sword(unreal.load_asset(SWORD_INSTANCES[-1][0]))
    for name in (*(name for _, name in reversed(SWORD_INSTANCES)), BLOOD_MASTER):
        path = '%s/%s' % (BLOOD_FOLDER, name)
        if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not replace ' + path)
    master = unreal.EditorAssetLibrary.duplicate_asset(SWORD_MASTER, '%s/%s' % (BLOOD_FOLDER, BLOOD_MASTER))
    dissolve = (await _calls(call_tool, master, DISSOLVE_FUNCTION))[0]
    last = MEL.get_inputs_for_material_expression(master, dissolve)[0]
    call = MEL.create_material_expression(master, unreal.MaterialExpressionMaterialFunctionCall, 400, 300)
    call.set_material_function(f)
    _link(last, 'Result', call, 'Material Attributes')
    _link(call, 'Result', dissolve, 'Material Attributes')
    _save(master)
    parent, report = master, {}
    for source, name in SWORD_INSTANCES:
        instance = unreal.EditorAssetLibrary.duplicate_asset(source, '%s/%s' % (BLOOD_FOLDER, name))
        MEL.set_material_instance_parent(instance, parent)
        MEL.update_material_instance(instance)
        unreal.EditorAssetLibrary.save_loaded_asset(instance, False)
        parent = instance
    _dress_sword(parent)
    weapon = unreal.load_asset(BLOOD_WEAPON)
    blood = unreal.BFWeaponBlood()
    blood.import_text('(AmountParameter="%s",FadeSeconds=%g)' % (BLOOD_AMOUNT, BLOOD_FADE_SECONDS))
    weapon.set_editor_property('blood', blood)
    unreal.EditorAssetLibrary.save_loaded_asset(weapon, False)
    statistics = MEL.get_statistics(parent)
    report['blood'], report[parent.get_name()] = weapon.get_editor_property('blood').export_text(), (statistics.num_pixel_shader_instructions, statistics.num_samplers)
    before = MEL.get_statistics(unreal.load_asset(SWORD_INSTANCES[-1][0]))
    report['before'] = (before.num_pixel_shader_instructions, before.num_samplers)
    return report

# Adds the keyboard walk key: IA_Walk, its Left Alt mapping in IMC_Player and the InputTag.Walk native mapping in DA_InputConfig.
# The gamepad has no walk button; it walks by stick tilt (WalkInputThreshold in DA_PlayerMovement).
# Left Alt is the walk key.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Input/add_walk_input.py', encoding='utf-8').read())
#   result = await add_walk_input(call_tool)
# Running it again keeps one action, one mapping and one native entry.
import json

import unreal

INPUT_FOLDER = '/Game/_BossFight/Input'
ACTION = 'IA_Walk'
CONTEXT = INPUT_FOLDER + '/IMC_Player'
CONFIG = INPUT_FOLDER + '/DA_InputConfig'
TAG = 'InputTag.Walk'
KEY = 'LeftAlt'


def _find_or_create_action():
    path = INPUT_FOLDER + '/' + ACTION
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    action = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ACTION, INPUT_FOLDER, unreal.InputAction, unreal.InputAction_Factory())
    if not action:
        raise RuntimeError('could not create ' + path)
    return action


async def add_walk_input(call_tool):
    action = _find_or_create_action()
    action.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)

    context = unreal.load_asset(CONTEXT)
    key = unreal.Key()
    key.set_editor_property('key_name', KEY)
    mappings = [m for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if m.action == action]
    if not mappings:
        context.map_key(action, key)
    elif str(mappings[0].key.get_editor_property('key_name')) != KEY:
        raise RuntimeError('%s is mapped to %s' % (ACTION, mappings[0].key.get_editor_property('key_name')))

    config = unreal.load_asset(CONFIG)
    native = list(config.get_editor_property('native_input_mappings'))
    if not any(m.get_editor_property('input_action') == action for m in native):
        entries = [{'InputAction': {'refPath': m.get_editor_property('input_action').get_path_name()},
                    'InputTag': {'TagName': str(unreal.GameplayTagLibrary.get_tag_name(m.get_editor_property('input_tag')))}} for m in native]
        entries.append({'InputAction': {'refPath': action.get_path_name()}, 'InputTag': {'TagName': TAG}})
        for value in ([], entries):
            await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': config.get_path_name()},
                            values=json.dumps({'NativeInputMappings': value}))

    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (action, context, config)]
    return {
        'saved': saved,
        'value_type': str(action.get_editor_property('value_type')),
        'context': [(m.action.get_name(), str(m.key.get_editor_property('key_name')))
                    for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if m.action == action],
        'native': [(str(unreal.GameplayTagLibrary.get_tag_name(m.get_editor_property('input_tag'))), m.get_editor_property('input_action').get_name()) for m in config.get_editor_property('native_input_mappings')],
    }

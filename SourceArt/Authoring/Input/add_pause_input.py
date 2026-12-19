# Adds the pause key and names every player action for the controls guide (spec Q-007).
# IA_Pause gets Escape and the gamepad Menu button (Gamepad_Special_Right) in IMC_Player and the InputTag.Pause native mapping in
# DA_InputConfig. Every action of IMC_Player gets the Korean name the pause menu's controls guide shows (ActionDescription).
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Input/add_pause_input.py', encoding='utf-8').read())
#   result = await add_pause_input(call_tool)
# Running it again keeps one action, one mapping per key and one native entry.
import json

import unreal

INPUT_FOLDER = '/Game/_BossFight/Input'
ACTION = 'IA_Pause'
CONTEXT = INPUT_FOLDER + '/IMC_Player'
CONFIG = INPUT_FOLDER + '/DA_InputConfig'
TAG = 'InputTag.Pause'
KEYS = ('Escape', 'Gamepad_Special_Right')

# The guide's name of each action, in the words of docs/glossary.md.
DESCRIPTIONS = {
    'IA_AttackLight': '약공격',
    'IA_Move': '이동',
    'IA_Look': '시점 (스틱)',
    'IA_MouseLook': '시점 (마우스)',
    'IA_Dodge': '구르기 (길게: 질주)',
    'IA_LockOn': '록온',
    'IA_Walk': '걷기',
    'IA_Guard': '가드',
    'IA_Flask': '물약',
    'IA_Pause': '일시 정지',
}


def _find_or_create_action():
    path = INPUT_FOLDER + '/' + ACTION
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    action = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ACTION, INPUT_FOLDER, unreal.InputAction, unreal.InputAction_Factory())
    if not action:
        raise RuntimeError('could not create ' + path)
    return action


def _mappings(context):
    return list(context.get_editor_property('default_key_mappings').get_editor_property('mappings'))


async def add_pause_input(call_tool):
    action = _find_or_create_action()
    action.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)

    context = unreal.load_asset(CONTEXT)
    mapped = [str(m.key.get_editor_property('key_name')) for m in _mappings(context) if m.action == action]
    for key_name in KEYS:
        if key_name not in mapped:
            key = unreal.Key()
            key.set_editor_property('key_name', key_name)
            context.map_key(action, key)

    config = unreal.load_asset(CONFIG)
    native = list(config.get_editor_property('native_input_mappings'))
    if not any(m.get_editor_property('input_action') == action for m in native):
        entries = [{'InputAction': {'refPath': m.get_editor_property('input_action').get_path_name()},
                    'InputTag': {'TagName': str(unreal.GameplayTagLibrary.get_tag_name(m.get_editor_property('input_tag')))}} for m in native]
        entries.append({'InputAction': {'refPath': action.get_path_name()}, 'InputTag': {'TagName': TAG}})
        for value in ([], entries):
            await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': config.get_path_name()},
                            values=json.dumps({'NativeInputMappings': value}))

    actions = []
    for m in _mappings(context):
        if m.action and m.action not in actions:
            actions.append(m.action)
    missing = [a.get_name() for a in actions if a.get_name() not in DESCRIPTIONS]
    if missing:
        raise RuntimeError('no guide name for ' + ', '.join(missing))
    for a in actions:
        a.set_editor_property('action_description', DESCRIPTIONS[a.get_name()])

    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in [context, config] + actions]
    return {
        'saved': saved,
        'context': [(m.action.get_name(), str(m.key.get_editor_property('key_name'))) for m in _mappings(context)],
        'descriptions': [(a.get_name(), str(a.get_editor_property('action_description'))) for a in actions],
        'native': [(str(unreal.GameplayTagLibrary.get_tag_name(m.get_editor_property('input_tag'))), m.get_editor_property('input_action').get_name())
                   for m in config.get_editor_property('native_input_mappings')],
    }

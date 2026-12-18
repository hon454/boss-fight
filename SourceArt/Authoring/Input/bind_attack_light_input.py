# Binds IA_AttackLight to InputTag.Attack.Light in the ability mappings of DA_InputConfig.
# The keys (LeftMouseButton, Gamepad_RightShoulder) are already in IMC_Player; this script only checks them.
# Spec 2026-12-08-melee-attack-foundation, AC3.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Input/bind_attack_light_input.py', encoding='utf-8').read())
#   result = await bind_attack_light_input(call_tool)
# Running it again keeps one ability entry for IA_AttackLight with the same tag.
import json

import unreal

INPUT_FOLDER = '/Game/_BossFight/Input'
ACTION = INPUT_FOLDER + '/IA_AttackLight'
CONTEXT = INPUT_FOLDER + '/IMC_Player'
CONFIG = INPUT_FOLDER + '/DA_InputConfig'
TAG = 'InputTag.Attack.Light'
KEYS = ['LeftMouseButton', 'Gamepad_RightShoulder']


def _tag_name(mapping):
    return str(unreal.GameplayTagLibrary.get_tag_name(mapping.get_editor_property('input_tag')))


async def bind_attack_light_input(call_tool):
    action = unreal.load_asset(ACTION)
    context = unreal.load_asset(CONTEXT)
    keys = sorted(str(m.key.get_editor_property('key_name')) for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if m.action == action)
    if keys != sorted(KEYS):
        raise RuntimeError('IA_AttackLight keys are %s' % keys)

    config = unreal.load_asset(CONFIG)
    entries = []
    found = False
    for mapping in config.get_editor_property('ability_input_mappings'):
        mapped_action = mapping.get_editor_property('input_action')
        if mapped_action == action:
            if found:
                continue
            found = True
            tag = TAG
        else:
            tag = _tag_name(mapping)
        entries.append({'InputAction': {'refPath': mapped_action.get_path_name()} if mapped_action else None,
                        'InputTag': {'TagName': tag}})
    if not found:
        entries.append({'InputAction': {'refPath': action.get_path_name()}, 'InputTag': {'TagName': TAG}})
    for value in ([], entries):
        await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': config.get_path_name()},
                        values=json.dumps({'AbilityInputMappings': value}))

    saved = unreal.EditorAssetLibrary.save_loaded_asset(config, False)
    return {
        'saved': saved,
        'keys': keys,
        'ability': [(_tag_name(m), m.get_editor_property('input_action').get_name() if m.get_editor_property('input_action') else None)
                    for m in config.get_editor_property('ability_input_mappings')],
    }

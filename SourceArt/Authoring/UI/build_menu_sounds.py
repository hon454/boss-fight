# Builds the menu sounds (Q-023): the four waves, DA_MenuSounds, which holds each sound with its volume, and points the
# four menus at it.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_menu_sounds.py', encoding='utf-8').read())
#   result = await build_menu_sounds(call_tool)
# The menus come from build_title_screen.py, build_pause_menu.py and build_result_screen.py. A rerun of those keeps the class default this
# script sets; run this script again after one of them made its menu for the first time.
# The waves are the files the user picked on 2026-12-21, unchanged. Their levels against
# each other are part of that choice, so the four start with one volume.
# The generic helpers come from build_result_screen.py, which defines only constants and functions when it is run.
import importlib
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

_RESULT_SCRIPT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/UI/build_result_screen.py'
_HELPERS = {}
exec(open(_RESULT_SCRIPT, encoding='utf-8').read(), _HELPERS)
_set = _HELPERS['_set']
_get = _HELPERS['_get']

UI_FOLDER = '/Game/_BossFight/UI'
FOLDER = UI_FOLDER + '/Audio'
# Under the generated sources (shared_sources.py).
SOURCE_FOLDER = 'MenuSounds/'
SETTINGS = 'DA_MenuSounds'
# Starting value, to be judged in the playtest.
VOLUME = 0.5
# The whole wave loads with the menu. With the engine's default, load on demand, the first play of each sound started about 0.1 s later than
# the ones after it (recordings 2026-12-21: 0.12 to 0.13 s against 0.02 to 0.04 s).
LOADING = unreal.SoundWaveLoadingBehavior.FORCE_INLINE
SOUNDS = {'Open': 'SW_UI_Menu_Open', 'Move': 'SW_UI_Menu_Move', 'Confirm': 'SW_UI_Menu_Confirm', 'Cancel': 'SW_UI_Menu_Cancel'}
MENUS = [UI_FOLDER + '/Title/WBP_TitleScreen', UI_FOLDER + '/Pause/WBP_PauseMenu', UI_FOLDER + '/Pause/WBP_ControlsGuide', UI_FOLDER + '/Result/WBP_ResultMenu']


def _save(asset):
    if not unreal.EditorLoadingAndSavingUtils.save_packages([asset.get_outermost()], False):
        raise RuntimeError('could not save ' + asset.get_path_name())


async def _import_sounds(call_tool):
    sources = shared_sources.generated([SOURCE_FOLDER + name + '.wav' for name in SOUNDS.values()])
    waves = {}
    for (key, name), source in zip(SOUNDS.items(), sources):
        await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=FOLDER, assetName=name, sourceFile=source, bReplaceExisting=True, bSave=False)
        waves[key] = unreal.load_asset(FOLDER + '/' + name)
        waves[key].set_editor_property('loading_behavior', LOADING)
        _save(waves[key])
    return waves


async def _build_settings(call_tool, waves):
    settings = unreal.load_asset(FOLDER + '/' + SETTINGS)
    if not settings:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFMenuSoundSettings)
        settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, FOLDER, unreal.BFMenuSoundSettings, factory)
    await _set(call_tool, settings.get_path_name(), {key: {'Sound': {'refPath': wave.get_path_name()}, 'Volume': VOLUME} for key, wave in waves.items()})
    _save(settings)
    return settings


async def _set_menu_sounds(call_tool, path, settings):
    menu = unreal.load_asset(path)
    if not menu:
        raise RuntimeError('no menu ' + path)
    cdo = '%s.Default__%s_C' % (path, path.rsplit('/', 1)[1])
    await _set(call_tool, cdo, {'MenuSounds': {'refPath': settings.get_path_name()}})
    compiled = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': menu.get_path_name()})
    _save(menu)
    return {'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['MenuSounds'])}


async def build_menu_sounds(call_tool):
    waves = await _import_sounds(call_tool)
    settings = await _build_settings(call_tool, waves)
    return {'settings': await _get(call_tool, settings.get_path_name(), list(SOUNDS)),
            'seconds': {key: round(wave.get_editor_property('duration'), 3) for key, wave in waves.items()},
            'menus': {path: await _set_menu_sounds(call_tool, path, settings) for path in MENUS}}

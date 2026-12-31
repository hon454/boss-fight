# Builds the player footstep data: physical materials, DA_Player_Footstep, GC_Player_Footstep, the footstep attenuation and
# concurrency, and the footstep settings on BP_PlayerCharacter. It imports the trimmed waves SOURCES into SOUND_FOLDER and fills the cells with them.
# Run in the editor with Tools\Editor.ps1 python after build_footstep_dust.py and build_footstep_metasound.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Footstep/build_player_footstep.py', encoding='utf-8').read())
#   result = await build_player_footstep(call_tool)
# Dust values start from the shape the user approved: the NS_Footstep_Gravel
# defaults are dirt Heavy (scale 1) and Medium is 0.6. Light is 0.45, so that a walk shows from the game camera. Stone is weaker. The
# default surface is the arena's floor and has the dust of dirt without its debris.
# Count, size and speed share the scale. A scale of 0 makes no dust. A roll lands with two Heavy steps at once, so it raises the most dust.
import importlib
import json
import os
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

FOOTSTEP_FOLDER = '/Game/_BossFight/Shared/Footstep'
PLAYER = '/Game/_BossFight/Player'
CUE_FOLDER = PLAYER + '/Cues'
SOUND_FOLDER = PLAYER + '/Audio/Footstep'
SETTINGS = PLAYER + '/DA_Player_Footstep'
CUE = CUE_FOLDER + '/GC_Player_Footstep'
CUE_TAG = 'GameplayCue.Player.Footstep'
CHARACTER = PLAYER + '/BP_PlayerCharacter'
CHANNEL = FOOTSTEP_FOLDER + '/NDC_Footstep'
METASOUND = FOOTSTEP_FOLDER + '/MS_Footstep'
ATTENUATION = FOOTSTEP_FOLDER + '/ATT_Footstep'
CONCURRENCY = FOOTSTEP_FOLDER + '/SCON_Footstep'

SURFACES = {'Stone': 'SURFACE_TYPE1', 'Dirt': 'SURFACE_TYPE2', 'Default': 'SURFACE_TYPE_DEFAULT'}
STRENGTHS = ('Light', 'Medium', 'Heavy')
ARMOR = 'Armor'
TAKES = 4

DUST_PER_SCALE = 20
DEBRIS_PER_SCALE = 100
DUST_SCALE = {
    ('Dirt', 'Heavy'): 1.0, ('Dirt', 'Medium'): 0.6, ('Dirt', 'Light'): 0.45,
    ('Stone', 'Heavy'): 0.6, ('Stone', 'Medium'): 0.3, ('Stone', 'Light'): 0.25,
    ('Default', 'Heavy'): 1.0, ('Default', 'Medium'): 0.6, ('Default', 'Light'): 0.45,
}
NO_DEBRIS = {('Dirt', 'Light'), ('Stone', 'Light'), ('Default', 'Heavy'), ('Default', 'Medium'), ('Default', 'Light')}
# The dust is unlit, so it is as bright in the shade as in the sun. The color of Default is the arena's floor: its hue, and a brightness that
# both the sunlit and the shaded floor have (Q-120). It is half of TINT in build_dragon_ground_fx.py, because the dust doubles it.
DUST_COLOR = {'Stone': (0.35, 0.35, 0.35, 0.5), 'Dirt': (0.36, 0.26, 0.16, 0.5), 'Default': (0.0935, 0.085, 0.061, 0.5)}

TRACE_LENGTH_CM = 30.0
MIN_FOOT_INTERVAL_SECONDS = 0.15
FOOT_VOLUME_DB = -17.0
ARMOR_VOLUME_DB = -23.0
VOLUME_JITTER_DB = 2.0
PITCH_JITTER = 0.05
MAX_FOOTSTEPS = 6
FALLOFF_START_CM = 400.0
FALLOFF_DISTANCE_CM = 2600.0


def sound_name(layer, strength, index):
    return 'SW_Player_Footstep_%s_%s_%02d' % (layer, strength, index)


# Under the generated sources (shared_sources.py). process_footstep_audio.py writes them.
SOURCES = ['PlayerFootstep/processed/%s.wav' % sound_name(layer, strength, index + 1) for layer in (*SURFACES, ARMOR) for strength in STRENGTHS for index in range(TAKES)]


def import_sounds(names=None):
    # names limits the import to those files. None imports all of them.
    tasks = []
    for path in shared_sources.generated([source for source in SOURCES if names is None or os.path.basename(source) in names]):
        task = unreal.AssetImportTask()
        task.set_editor_property('filename', path)
        task.set_editor_property('destination_path', SOUND_FOLDER)
        task.set_editor_property('replace_existing', True)
        task.set_editor_property('automated', True)
        task.set_editor_property('save', True)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    return [path for task in tasks for path in task.get_editor_property('imported_object_paths')]


def _sounds(layer, strength):
    sounds = []
    index = 1
    while unreal.EditorAssetLibrary.does_asset_exist('%s/%s' % (SOUND_FOLDER, sound_name(layer, strength, index))):
        sounds.append(unreal.load_asset('%s/%s' % (SOUND_FOLDER, sound_name(layer, strength, index))))
        index += 1
    return sounds


def _create(name, folder, asset_class, factory):
    path = '%s/%s' % (folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, asset_class, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _physical_material(name, surface):
    material = _create(name, FOOTSTEP_FOLDER, unreal.PhysicalMaterial, unreal.PhysicalMaterialFactoryNew())
    material.set_editor_property('surface_type', getattr(unreal.PhysicalSurface, surface))
    unreal.EditorAssetLibrary.save_loaded_asset(material, False)
    return material


def _dust(surface, strength):
    scale = DUST_SCALE[(surface, strength)]
    dust_count = max(1, int(round(DUST_PER_SCALE * scale))) if scale > 0 else 0
    debris_count = 0 if (surface, strength) in NO_DEBRIS else int(round(DEBRIS_PER_SCALE * scale))
    red, green, blue, alpha = DUST_COLOR[surface]
    return {'DustCount': dust_count, 'DebrisCount': debris_count, 'SizeScale': scale, 'SpeedScale': scale,
            'Color': {'R': red, 'G': green, 'B': blue, 'A': alpha}}


def _sound_paths(layer, strength):
    return [sound.get_path_name() for sound in _sounds(layer, strength)]


def _attenuation():
    attenuation = _create('ATT_Footstep', FOOTSTEP_FOLDER, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = attenuation.get_editor_property('attenuation')
    settings.set_editor_property('attenuate', True)
    settings.set_editor_property('spatialize', True)
    settings.set_editor_property('falloff_distance', FALLOFF_DISTANCE_CM)
    settings.set_editor_property('attenuation_shape_extents', unreal.Vector(FALLOFF_START_CM, 0.0, 0.0))
    attenuation.set_editor_property('attenuation', settings)
    unreal.EditorAssetLibrary.save_loaded_asset(attenuation, False)
    return attenuation


def _concurrency():
    concurrency = _create('SCON_Footstep', FOOTSTEP_FOLDER, unreal.SoundConcurrency, unreal.SoundConcurrencyFactory())
    settings = concurrency.get_editor_property('concurrency')
    settings.set_editor_property('max_count', MAX_FOOTSTEPS)
    settings.set_editor_property('resolution_rule', unreal.MaxConcurrentResolutionRule.STOP_OLDEST)
    concurrency.set_editor_property('concurrency', settings)
    unreal.EditorAssetLibrary.save_loaded_asset(concurrency, False)
    return concurrency


async def _settings(call_tool, attenuation, concurrency):
    if unreal.EditorAssetLibrary.does_asset_exist(SETTINGS):
        settings = unreal.load_asset(SETTINGS)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFFootstepSettings)
        settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_Player_Footstep', PLAYER, unreal.BFFootstepSettings, factory)
    surface_names = {'Stone': 'SurfaceType1', 'Dirt': 'SurfaceType2', 'Default': 'SurfaceType_Default'}
    cells = [{'Surface': surface_names[surface], 'Strength': strength, 'Sounds': _sound_paths(surface, strength), 'Dust': _dust(surface, strength)}
             for surface in SURFACES for strength in STRENGTHS]
    armor = [{'Strength': strength, 'Sounds': _sound_paths(ARMOR, strength)} for strength in STRENGTHS]
    for values in ({'Cells': [], 'ArmorCells': []}, {'Cells': cells, 'ArmorCells': armor}):
        await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': settings.get_path_name()}, values=json.dumps(values))
    values = {
        'trace_length': TRACE_LENGTH_CM, 'min_foot_interval_seconds': MIN_FOOT_INTERVAL_SECONDS,
        'sound': unreal.load_asset(METASOUND) if unreal.EditorAssetLibrary.does_asset_exist(METASOUND) else None,
        'attenuation': attenuation, 'concurrency': concurrency, 'foot_volume_db': FOOT_VOLUME_DB, 'armor_volume_db': ARMOR_VOLUME_DB,
        'volume_jitter_db': VOLUME_JITTER_DB, 'pitch_jitter': PITCH_JITTER, 'dust_channel': unreal.load_asset(CHANNEL),
    }
    for key, value in values.items():
        settings.set_editor_property(key, value)
    unreal.EditorAssetLibrary.save_loaded_asset(settings, False)
    return settings


async def _cue(call_tool, settings):
    if not unreal.EditorAssetLibrary.does_asset_exist(CUE):
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.BFGameplayCueNotify_Footstep)
        if not unreal.AssetToolsHelpers.get_asset_tools().create_asset('GC_Player_Footstep', CUE_FOLDER, unreal.Blueprint, factory):
            raise RuntimeError('could not create ' + CUE)
    cue = unreal.load_asset(CUE)
    unreal.BlueprintEditorLibrary.compile_blueprint(cue)
    cdo_path = '%s.Default__GC_Player_Footstep_C' % CUE
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': cdo_path},
                    values=json.dumps({'GameplayCueTag': {'tagName': CUE_TAG}, 'Settings': settings.get_path_name()}))
    unreal.BlueprintEditorLibrary.compile_blueprint(cue)
    unreal.EditorAssetLibrary.save_loaded_asset(cue, False)
    cdo = unreal.find_object(None, cdo_path)
    return {'cue_tag': str(cdo.get_editor_property('gameplay_cue_tag').get_editor_property('tag_name')), 'settings': cdo.get_editor_property('settings').get_path_name()}


async def _character(call_tool, settings):
    blueprint = unreal.load_asset(CHARACTER)
    cdo = unreal.get_default_object(blueprint.generated_class())
    component = cdo.get_editor_property('footstep_component')
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': component.get_path_name()},
                    values=json.dumps({'Settings': settings.get_path_name()}))
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    component = unreal.get_default_object(blueprint.generated_class()).get_editor_property('footstep_component')
    return {'component': component.get_path_name(), 'settings': component.get_editor_property('settings').get_path_name()}


def describe_settings():
    settings = unreal.load_asset(SETTINGS)
    cells = []
    for cell in settings.get_editor_property('cells'):
        dust = cell.get_editor_property('dust')
        cells.append({'surface': str(cell.get_editor_property('surface')), 'strength': str(cell.get_editor_property('strength')),
                      'sounds': [sound.get_name() for sound in cell.get_editor_property('sounds')],
                      'dust': [dust.get_editor_property(key) for key in ('dust_count', 'debris_count', 'size_scale', 'speed_scale')],
                      'color': str(dust.get_editor_property('color'))})
    armor = [{'strength': str(cell.get_editor_property('strength')), 'sounds': [sound.get_name() for sound in cell.get_editor_property('sounds')]}
             for cell in settings.get_editor_property('armor_cells')]
    sound = settings.get_editor_property('sound')
    return {'cells': cells, 'armor': armor, 'sound': sound.get_path_name() if sound else None}


async def build_player_footstep(call_tool):
    imported = import_sounds()
    _physical_material('PM_Stone', SURFACES['Stone'])
    _physical_material('PM_Dirt', SURFACES['Dirt'])
    settings = await _settings(call_tool, _attenuation(), _concurrency())
    return {'imported': len(imported), 'cue': await _cue(call_tool, settings), 'character': await _character(call_tool, settings), 'settings': describe_settings()}

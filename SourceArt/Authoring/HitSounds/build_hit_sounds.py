# Builds the sounds of hits that cut and of the dragon's claw slams (Q-083):
# - Content/_BossFight/Shared/Audio/Hit: five waves of one cut, MS_Hit_Slash that picks one at random without repeating the last one, and its
#   attenuation. Content/_BossFight/Shared/GC_Hit_Slash plays it where the attack struck (GameplayCue.Hit.Slash, executed by BFDamageApplication).
#   HitEffects/build_hit_effects.py puts the flash and the blood on the same cue.
#   The sword on the dragon and the claws on the player share it. An attack cuts when its definition's Contact is Slash.
# - Content/_BossFight/Dragon/Audio/Slam: the waves of the two strikes. Dragon/build_dragon_slam_fx.py puts them into the cues of the strikes.
# Run in the editor with Tools\Editor.ps1 python:
#   g = {}; exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/HitSounds/build_hit_sounds.py', encoding='utf-8').read(), g); await g['build'](call_tool)
import importlib
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
for folder in (AUTHORING, AUTHORING + '/PlayerHit'):
    if folder not in sys.path:
        sys.path.insert(0, folder)
import build_player_hit_sfx as sfx
import shared_sources

importlib.reload(shared_sources)
importlib.reload(sfx)

SHARED = '/Game/_BossFight/Shared'
SLASH = SHARED + '/Audio/Hit'
SLAM = '/Game/_BossFight/Dragon/Audio/Slam'
SLASH_CUE = 'GC_Hit_Slash'
SLASH_WAVES = ['SW_Hit_Slash_%02d' % i for i in range(1, 6)]
# Under the generated sources (shared_sources.py).
SLASH_SOURCE, SLAM_SOURCE = 'HitSlash/%s.wav', 'DragonClawSlamSound/%s.wav'

# --- Loudness. The waves keep the levels of the approved files; these values are the only thing to turn.
# The user chose them by ear on 2026-12-25.
SLASH_VOLUME = 0.40
SLAM_VOLUMES = {'SW_Dragon_ClawSlam': 0.35, 'SW_Dragon_ClawSlamPress': 0.53}
# (full volume up to here, then fading over this distance), cm from the camera. A hit happens a sword's length from the player and the camera
# stands behind him, so a cut never fades in a fight. The slam lands up to 15 m away and stays a danger to hear.
SLASH_DISTANCE = (1200.0, 4000.0)
SLAM_DISTANCE = (2000.0, 8000.0)
# The whole wave loads with its cue. With the engine's default, load on demand, the first slam after the game started sounded 0.09 s late
# (recording 2026-12-25), and the later ones on time.
LOADING = unreal.SoundWaveLoadingBehavior.FORCE_INLINE


def _attenuation(name, folder, distance):
    path = folder + '/' + name
    attenuation = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else \
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    settings = attenuation.get_editor_property('attenuation')
    settings.set_editor_property('attenuate', True)
    settings.set_editor_property('spatialize', True)
    settings.set_editor_property('attenuation_shape_extents', unreal.Vector(distance[0], 0.0, 0.0))
    settings.set_editor_property('falloff_distance', distance[1])
    attenuation.set_editor_property('attenuation', settings)
    sfx._save(attenuation)
    return attenuation


async def _slash(call_tool):
    for name in SLASH_WAVES:
        await sfx._import_wave(call_tool, {'folder': SLASH, 'name': name, 'source': SLASH_SOURCE % name, 'volume': SLASH_VOLUME, 'loading': LOADING})
    path = await sfx._build_random_metasound(call_tool, {'folder': SLASH, 'name': 'MS_Hit_Slash', 'builder': 'BF_HitSlashMetaSound', 'waves': SLASH_WAVES,
                                                         'format': 'Stereo', 'volume': SLASH_VOLUME, 'cues': [SHARED + '/' + SLASH_CUE]})
    sound = unreal.load_asset(path)
    sound.set_editor_property('attenuation_settings', _attenuation('ATT_Hit_Slash', SLASH, SLASH_DISTANCE))
    sfx._save(sound)
    return path


def _slash_cue(sound_path):
    path = SHARED + '/' + SLASH_CUE
    blueprint = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not blueprint:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.BFGameplayCueNotify_Slash)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SLASH_CUE, SHARED, unreal.Blueprint, factory)
    cdo = unreal.get_default_object(blueprint.generated_class())
    cdo.set_editor_property('gameplay_cue_tag', sfx._tag('GameplayCue.Hit.Slash'))
    cdo.set_editor_property('burst_effects', sfx._effects(sound_path))
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    sfx._save(blueprint)
    return path


async def _slam(call_tool):
    attenuation = _attenuation('ATT_Dragon_ClawSlam', SLAM, SLAM_DISTANCE)
    for name, volume in SLAM_VOLUMES.items():
        sound = await sfx._import_wave(call_tool, {'folder': SLAM, 'name': name, 'source': SLAM_SOURCE % name, 'volume': volume, 'loading': LOADING})
        sound.set_editor_property('attenuation_settings', attenuation)
        sfx._save(sound)
    return [SLAM + '/' + name for name in SLAM_VOLUMES]


async def build(call_tool):
    shared_sources.generated([SLASH_SOURCE % name for name in SLASH_WAVES] + [SLAM_SOURCE % name for name in SLAM_VOLUMES])
    sound = await _slash(call_tool)
    return {'slash': sound, 'cue': _slash_cue(sound), 'slam': await _slam(call_tool)}

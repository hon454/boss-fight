# Builds the player hit sounds: one GameplayCueNotify_Burst per hit grade for unguarded physical hits, one per hit grade for
# unguarded fire hits, one for a guard hit and one for a guard break. Each Burst plays its sound attached to the player.
# ABFPlayerCharacter executes the cues in C++ when the hit lands (GameplayCue.Player.Hit.<Grade>, GameplayCue.Player.Hit.Fire.<Grade>,
# GameplayCue.Player.GuardHit, GameplayCue.Player.GuardBreak, for a blow and for fire). A physical hit plays an armor impact
# with a pain voice. A fire hit plays only the voice: GameplayCue.Hit.Fire carries the burst of flame and its sound
# (HitEffects/build_fire_hit.py), and this script imports the wave. A physical hit that cuts (a claw swipe) also
# plays only the voice: GameplayCue.Hit.Slash carries the sound of the cut (HitSounds/build_hit_sounds.py).
# MS_Player_Hit_<Grade>, MS_Player_GuardHit and MS_Player_Grunt_Light are MetaSounds that pick one of their waves at random without repeating
# the last one.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerHit/build_player_hit_sfx.py', encoding='utf-8').read())
#   result = await build_player_hit_sfx(call_tool)
# process_player_hit_audio.py makes the waves of a blow, SW_Player_Hit_<Grade>_<nn>, out of the raw takes.
# The waves are generated with ElevenLabs. A wave's source is its path under the generated sources (shared_sources.py).
import importlib
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

PLAYER = '/Game/_BossFight/Player'
CUE_FOLDER = PLAYER + '/Cues'
# Every wave but those of a blow peaks at -1 dBFS. The level against the -9 dB footsteps and the -14 dB dodge sounds is a first guess to check in game.
SOUND_VOLUME = 0.5
# The waves of a blow have the level the user chose by ear (Q-151), so the game must not turn them down.
BLOW_VOLUME = 1.0
BLOW_GRADES = ('Stagger', 'SmallBlow', 'LargeBlow')
BLOW_VARIATIONS = range(1, 4)
# Voice 1 alone. The value comes from the blow of a stagger before Q-151, whose voice it matched.
CUT_VOICE_VOLUME = 0.45
# As loud as the large blow was before Q-151, by momentary loudness.
FIRE_HIT_VOLUME = 0.4
# The whole wave loads with its cue. With the engine's default, load on demand, the first hit after the game started sounded about 0.1 s late
# (Q-143), as the first slam did (HitSounds/build_hit_sounds.py). The guard and death sounds load the same way; how late they were was not measured (Q-147).
LOADING = unreal.SoundWaveLoadingBehavior.FORCE_INLINE
WAVES = [
    {'folder': PLAYER + '/Audio/Guard', 'name': 'SW_Player_GuardBreak', 'source': 'PlayerGuardBreak/SW_Player_GuardBreak.wav'},
    {'folder': PLAYER + '/Audio/Hit', 'name': 'SW_Player_Grunt_Pain', 'source': 'PlayerHit/SW_Player_Grunt_Pain.wav'},
    {'folder': PLAYER + '/Audio/Hit', 'name': 'SW_Player_Grunt_Heavy', 'source': 'PlayerHit/SW_Player_Grunt_Heavy.wav'},
    {'folder': PLAYER + '/Audio/Hit', 'name': 'SW_Player_Hit_Fire', 'source': 'PlayerFireHit/SW_Player_Hit_Fire.wav', 'volume': FIRE_HIT_VOLUME},
] + [{'folder': PLAYER + '/Audio/Guard', 'name': 'SW_Player_GuardHit_%02d' % i, 'source': 'PlayerGuardHit/SW_Player_GuardHit_%02d.wav' % i}
     for i in range(1, 5)] \
  + [{'folder': PLAYER + '/Audio/Hit', 'name': 'SW_Player_Grunt_Light_%02d' % i, 'source': 'PlayerHit/SW_Player_Grunt_Light_%02d.wav' % i,
      'volume': CUT_VOICE_VOLUME if i == 1 else SOUND_VOLUME}
     for i in range(1, 5)] \
  + [{'folder': PLAYER + '/Audio/Hit', 'name': 'SW_Player_Hit_%s_%02d' % (grade, i), 'source': 'PlayerHit/SW_Player_Hit_%s_%02d.wav' % (grade, i),
      'volume': BLOW_VOLUME}
     for grade in BLOW_GRADES for i in BLOW_VARIATIONS]
RANDOM_METASOUNDS = [
    {'folder': PLAYER + '/Audio/Guard', 'name': 'MS_Player_GuardHit', 'builder': 'BF_PlayerGuardHitMetaSound',
     'waves': ['SW_Player_GuardHit_%02d' % i for i in range(1, 5)]},
    # The breath hits every 0.75 s, so its stagger voice rotates through four takes.
    {'folder': PLAYER + '/Audio/Hit', 'name': 'MS_Player_Grunt_Light', 'builder': 'BF_PlayerGruntLightMetaSound',
     'waves': ['SW_Player_Grunt_Light_%02d' % i for i in range(1, 5)]},
] + [{'folder': PLAYER + '/Audio/Hit', 'name': 'MS_Player_Hit_' + grade, 'builder': 'BF_PlayerHit%sMetaSound' % grade, 'volume': BLOW_VOLUME,
      'waves': ['SW_Player_Hit_%s_%02d' % (grade, i) for i in BLOW_VARIATIONS]}
     for grade in BLOW_GRADES]
# Faceplant has no sound of its own: it is as heavy as a large blow.
CUES = [
    {'cue': 'GC_Player_Hit_Stagger', 'tag': 'GameplayCue.Player.Hit.Stagger', 'sound': PLAYER + '/Audio/Hit/MS_Player_Hit_Stagger',
     'cut_sound': PLAYER + '/Audio/Hit/SW_Player_Grunt_Light_01'},
    {'cue': 'GC_Player_Hit_SmallBlow', 'tag': 'GameplayCue.Player.Hit.SmallBlow', 'sound': PLAYER + '/Audio/Hit/MS_Player_Hit_SmallBlow'},
    {'cue': 'GC_Player_Hit_LargeBlow', 'tag': 'GameplayCue.Player.Hit.LargeBlow', 'sound': PLAYER + '/Audio/Hit/MS_Player_Hit_LargeBlow'},
    {'cue': 'GC_Player_Hit_Faceplant', 'tag': 'GameplayCue.Player.Hit.Faceplant', 'sound': PLAYER + '/Audio/Hit/MS_Player_Hit_LargeBlow'},
    {'cue': 'GC_Player_Hit_Fire_Stagger', 'tag': 'GameplayCue.Player.Hit.Fire.Stagger', 'sound': PLAYER + '/Audio/Hit/MS_Player_Grunt_Light'},
    {'cue': 'GC_Player_Hit_Fire_SmallBlow', 'tag': 'GameplayCue.Player.Hit.Fire.SmallBlow', 'sound': PLAYER + '/Audio/Hit/SW_Player_Grunt_Pain'},
    {'cue': 'GC_Player_Hit_Fire_LargeBlow', 'tag': 'GameplayCue.Player.Hit.Fire.LargeBlow', 'sound': PLAYER + '/Audio/Hit/SW_Player_Grunt_Heavy'},
    {'cue': 'GC_Player_Hit_Fire_Faceplant', 'tag': 'GameplayCue.Player.Hit.Fire.Faceplant', 'sound': PLAYER + '/Audio/Hit/SW_Player_Grunt_Heavy'},
    {'cue': 'GC_Player_GuardHit', 'tag': 'GameplayCue.Player.GuardHit', 'sound': PLAYER + '/Audio/Guard/MS_Player_GuardHit'},
    {'cue': 'GC_Player_GuardBreak', 'tag': 'GameplayCue.Player.GuardBreak', 'sound': PLAYER + '/Audio/Guard/SW_Player_GuardBreak'},
]

TOOLS = 'MetaSoundToolset.MetaSoundAuthoringToolset.'
ON_PLAY = 'UE.Source.OnPlay'
ON_FINISHED = 'UE.Source.OneShot.OnFinished'
AUDIO_OUT = 'UE.OutputFormat.%s.Audio'
RANDOM_GET = {'namespace': 'Array', 'name': 'Random Get', 'variant': 'WaveAsset:Array'}


def _save(asset):
    # EditorAssetLibrary.save_asset returned false for audio and cue assets on 2026-12-17 while save_packages wrote them.
    if not unreal.EditorLoadingAndSavingUtils.save_packages([asset.get_outermost()], False):
        raise RuntimeError('could not save ' + asset.get_path_name())


def _tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="%s")' % name)
    if tag.export_text() == '(TagName="")':
        raise RuntimeError('unknown gameplay tag ' + name)
    return tag


def _check(report, step):
    if not report['bOk']:
        raise RuntimeError('%s failed: %s' % (step, report['errors']))
    return report


async def _import_wave(call_tool, wave):
    source = shared_sources.generated([wave['source']])[0]
    await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=wave['folder'], assetName=wave['name'], sourceFile=source,
                    bReplaceExisting=True, bSave=False)
    sound = unreal.load_asset(wave['folder'] + '/' + wave['name'])
    sound.set_editor_property('volume', wave.get('volume', SOUND_VOLUME))
    if 'loading' in wave:
        sound.set_editor_property('loading_behavior', wave['loading'])
    _save(sound)
    return sound


def _release_cues(cues):
    for path in cues:
        bp = unreal.load_asset(path)
        if bp:
            unreal.get_default_object(bp.generated_class()).set_editor_property('burst_effects', unreal.GameplayCueNotify_BurstEffects())
            unreal.BlueprintEditorLibrary.compile_blueprint(bp)


async def _build_random_metasound(call_tool, spec):
    # A Wave Player does not apply the SoundWave volume, so the mixer gain carries the volume. HitSounds/build_hit_sounds.py also calls this,
    # with a stereo spec of its own.
    layout = spec.get('format', 'Mono')
    channels = {'Mono': [('Out Mono', 'In 0', 'Out', ':0')], 'Stereo': [('Out Left', 'In 0 L', 'Out L', ':0'), ('Out Right', 'In 0 R', 'Out R', ':1')]}[layout]
    path = '%s/%s' % (spec['folder'], spec['name'])
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        # A loaded cue holds the old MetaSound in memory, and BuildToAsset then fails on the name. Release the cues first.
        _release_cues(spec.get('cues', [CUE_FOLDER + '/' + cue['cue'] for cue in CUES if cue['sound'] == path]))
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
        unreal.SystemLibrary.collect_garbage()
    await call_tool(TOOLS + 'CreateSourceBuilder', builderName=spec['builder'], outputFormat=layout, bIsOneShot=True)
    _check(await call_tool(TOOLS + 'AddGraphInputs', builderName=spec['builder'],
                           inputs=[{'name': 'Waves', 'dataType': 'WaveAsset:Array'}]), 'AddGraphInputs')
    added = _check(await call_tool(TOOLS + 'AddNodes', builderName=spec['builder'],
                                   nodes=[{'className': RANDOM_GET},
                                          {'className': {'namespace': 'UE', 'name': 'Wave Player', 'variant': layout}},
                                          {'className': {'namespace': 'AudioMixer', 'name': 'Audio Mixer (%s, 2)' % layout, 'variant': ''}}]), 'AddNodes')
    random_get, player, mixer = [node['ref'] for node in added['nodes']]
    _check(await call_tool(TOOLS + 'Connect', builderName=spec['builder'], connections=[
        {'fromNode': ON_PLAY, 'toNode': random_get, 'toPin': 'Next'},
        {'fromNode': 'Waves', 'toNode': random_get, 'toPin': 'In Array'},
        {'fromNode': random_get, 'fromPin': 'On Next', 'toNode': player, 'toPin': 'Play'},
        {'fromNode': random_get, 'fromPin': 'Value', 'toNode': player, 'toPin': 'Wave Asset'},
        {'fromNode': player, 'fromPin': 'On Finished', 'toNode': ON_FINISHED},
    ] + [{'fromNode': player, 'fromPin': wave_pin, 'toNode': mixer, 'toPin': mixer_in} for wave_pin, mixer_in, _, _ in channels]
      + [{'fromNode': mixer, 'fromPin': mixer_out, 'toNode': AUDIO_OUT % layout + index} for _, _, mixer_out, index in channels]), 'Connect')
    waves = ['%s/%s.%s' % (spec['folder'], w, w) for w in spec['waves']]
    # Shared state lets the no-repeat memory carry from one play to the next. Each play is a new MetaSound instance.
    _check(await call_tool(TOOLS + 'SetDefaults', builderName=spec['builder'], defaults=[
        {'node': '', 'pin': 'Waves', 'value': '[%s]' % ', '.join('"%s"' % w for w in waves)},
        {'node': random_get, 'pin': 'Enable Shared State', 'value': 'true'},
        {'node': mixer, 'pin': 'Gain 0', 'value': str(spec.get('volume', SOUND_VOLUME))},
    ]), 'SetDefaults')
    await call_tool(TOOLS + 'LayoutGraph', builderName=spec['builder'])
    built = await call_tool(TOOLS + 'BuildToAsset', builderName=spec['builder'], assetName=spec['name'], packagePath=spec['folder'], author='BossFight')
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError('MetaSound not built: %s' % built)
    _save(asset)
    return path


def _effects(sound_path):
    sound = unreal.load_asset(sound_path)
    if not sound:
        raise RuntimeError('missing sound ' + sound_path)
    # FGameplayCueNotify_SoundInfo::Sound cannot be set from Python on an instance, so the effects are written as text.
    effects = unreal.GameplayCueNotify_BurstEffects()
    effects.import_text('(BurstSounds=((Sound="%s")))' % sound.get_path_name())
    return effects


def _build_cue(spec):
    path = CUE_FOLDER + '/' + spec['cue']
    bp = unreal.load_asset(path)
    parent = unreal.BFGameplayCueNotify_PlayerHit if 'cut_sound' in spec else unreal.GameplayCueNotify_Burst
    if not bp:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(spec['cue'], CUE_FOLDER, unreal.Blueprint, factory)
    unreal.BlueprintEditorLibrary.reparent_blueprint(bp, parent)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('gameplay_cue_tag', _tag(spec['tag']))
    placement = unreal.GameplayCueNotify_PlacementInfo()
    placement.import_text('(AttachPolicy=AttachToTarget)')
    cdo.set_editor_property('default_placement_info', placement)
    cdo.set_editor_property('burst_effects', _effects(spec['sound']))
    if 'cut_sound' in spec:
        cdo.set_editor_property('slash_burst_effects', _effects(spec['cut_sound']))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    _save(bp)
    return path


async def build_player_hit_sfx(call_tool):
    shared_sources.generated([wave['source'] for wave in WAVES])
    result = {'waves': {}}
    for wave in WAVES:
        sound = await _import_wave(call_tool, {**wave, 'loading': LOADING})
        result['waves'][wave['name']] = round(sound.get_editor_property('duration'), 3)
    result['metasounds'] = [await _build_random_metasound(call_tool, spec) for spec in RANDOM_METASOUNDS]
    result['cues'] = [_build_cue(spec) for spec in CUES]
    return result

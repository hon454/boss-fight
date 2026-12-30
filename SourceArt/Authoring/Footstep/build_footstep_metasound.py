# Builds MS_Footstep: a mono one-shot MetaSound source that plays the foot wave and the armor wave together.
# GC_Player_Footstep picks the waves, gains and pitch shifts in C++ and passes them as the graph inputs below. The graph has
# no randomness. OnFinished fires once both wave players finish.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Footstep/build_footstep_metasound.py', encoding='utf-8').read())
#   result = await build_footstep_metasound(call_tool)
import unreal

FOLDER = '/Game/_BossFight/Shared/Footstep'
NAME = 'MS_Footstep'
BUILDER = 'BF_FootstepMetaSound'
AUTHOR = 'BossFight'
TOOLS = 'MetaSoundToolset.MetaSoundAuthoringToolset.'

ON_PLAY = 'UE.Source.OnPlay'
ON_FINISHED = 'UE.Source.OneShot.OnFinished'
AUDIO_OUT = 'UE.OutputFormat.Mono.Audio:0'

LAYERS = ('Foot', 'Armor')
INPUTS = [{'name': layer + 'Wave', 'dataType': 'WaveAsset'} for layer in LAYERS] + \
         [{'name': layer + 'Gain', 'dataType': 'Float', 'default': '1.0'} for layer in LAYERS] + \
         [{'name': layer + 'PitchShift', 'dataType': 'Float', 'default': '0.0'} for layer in LAYERS]

WAVE_PLAYER = {'namespace': 'UE', 'name': 'Wave Player', 'variant': 'Mono'}
MIXER = {'namespace': 'AudioMixer', 'name': 'Audio Mixer (Mono, 2)', 'variant': ''}
ACCUMULATE = {'namespace': 'TriggerAccumulator', 'name': 'Trigger Accumulate (2)', 'variant': ''}


def _check(report, step):
    if not report['bOk']:
        raise RuntimeError('%s failed: %s' % (step, report['errors']))
    return report


async def build_footstep_metasound(call_tool):
    path = '%s/%s' % (FOLDER, NAME)
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
        raise RuntimeError('could not delete ' + path)
    await call_tool(TOOLS + 'CreateSourceBuilder', builderName=BUILDER, outputFormat='Mono', bIsOneShot=True)
    _check(await call_tool(TOOLS + 'AddGraphInputs', builderName=BUILDER, inputs=INPUTS), 'AddGraphInputs')
    added = _check(await call_tool(TOOLS + 'AddNodes', builderName=BUILDER,
                                   nodes=[{'className': WAVE_PLAYER}, {'className': WAVE_PLAYER}, {'className': MIXER}, {'className': ACCUMULATE}]), 'AddNodes')
    foot, armor, mixer, accumulate = [node['ref'] for node in added['nodes']]
    players = {'Foot': foot, 'Armor': armor}
    edges = []
    for index, layer in enumerate(LAYERS):
        player = players[layer]
        edges += [
            {'fromNode': ON_PLAY, 'toNode': player, 'toPin': 'Play'},
            {'fromNode': layer + 'Wave', 'toNode': player, 'toPin': 'Wave Asset'},
            {'fromNode': layer + 'PitchShift', 'toNode': player, 'toPin': 'Pitch Shift'},
            {'fromNode': player, 'fromPin': 'Out Mono', 'toNode': mixer, 'toPin': 'In %d' % index},
            {'fromNode': layer + 'Gain', 'toNode': mixer, 'toPin': 'Gain %d' % index},
            {'fromNode': player, 'fromPin': 'On Finished', 'toNode': accumulate, 'toPin': 'In %d' % index},
        ]
    edges += [
        {'fromNode': mixer, 'fromPin': 'Out', 'toNode': AUDIO_OUT},
        {'fromNode': accumulate, 'fromPin': 'Out', 'toNode': ON_FINISHED},
    ]
    _check(await call_tool(TOOLS + 'Connect', builderName=BUILDER, connections=edges), 'Connect')
    _check(await call_tool(TOOLS + 'LayoutGraph', builderName=BUILDER), 'LayoutGraph')
    built = await call_tool(TOOLS + 'BuildToAsset', builderName=BUILDER, assetName=NAME, packagePath=FOLDER, author=AUTHOR)
    asset = unreal.load_asset(path)
    unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    return {'asset': str(built), 'nodes': [foot, armor, mixer, accumulate], 'edges': len(edges)}

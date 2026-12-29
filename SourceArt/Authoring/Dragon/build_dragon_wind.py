# Builds the dragon's wind (spec Q-117): the collection that carries it to the materials and the particles, its numbers, the moments on the montages
# that blow it, and the push on the embers of the breaths.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
#   g['settings']() writes only the numbers, g['blows']() only the notifies. After a clip changes, run g['blows'](): it measures the beats again.
# The sand and the grass that the wind moves are in Arena/build_arena_assets.py.
import asyncio
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_ground_fx as ground
import wind_field as field

importlib.reload(field)
importlib.reload(ground)
patterns = ground.patterns
EAL, LIB, D = unreal.EditorAssetLibrary, unreal.AnimationLibrary, patterns.D
KIND = unreal.BFBossWind

PARTICLES = field.FOLDER + '/NPC_DragonWind'
SPACE = 'DragonWind'
SETTINGS = 'DA_Dragon_Wind'

# --- Numbers. STRENGTH turns everything up and down: 0 is none, 1 the middle, 1.8 strong (the three of the spec's review).
STRENGTH = 1.0
WAVE = {'FrontSpeed': 10000.0, 'RiseSeconds': 0.08, 'FallSeconds': 0.45}
# A wind from higher over the floor than WholeBelow is weaker on it, and from NoneAbove on there is none. In cm.
HEIGHT = {'WholeBelow': 600.0, 'NoneAbove': 2200.0}
# Speed of the air at the origin in cm/s, reach in cm, share that blows forward instead of outward.
SHAPES = {'wing_beat': (3200.0, 4200.0, 0.0), 'landing': (4000.0, 5000.0, 0.0), 'roar': (2400.0, 3500.0, 0.5), 'dive': (4600.0, 5500.0, 0.35)}

# --- Moments. A wing beats down where both tips fall fastest against the body: faster than BEAT_SPEED in cm/s, and BEAT_APART s from a faster beat.
# The wings also fold fast as the dragon lands. The wind of the landing takes the place of a beat that close to it.
WING_TIPS, BODY = ('Wing_17_l', 'Wing_17_r'), 'Pelvis'
# The wind of a beat comes from between these, and weakens with the height of the body.
WINGS = ('Wing_03_l', 'Wing_03_r')
SAMPLE, BEAT_SPEED, BEAT_APART = 1 / 48.0, 3500.0, 0.5
BEATING = ('AM_Dragon_BackJumpBreath', 'AM_Dragon_DiveSlam', 'AM_Dragon_RearingFireballs', 'AM_Dragon_Equip')
TRACK = 'Wind'

# --- Embers: (system, emitters). A wind of 1000 cm/s speeds an ember up by EMBER_PUSH times that in a second, and lifts it by EMBER_LIFT of the push.
EMBERS = {'NS_Dragon_%sFlame' % name: ('Ember', 'Ground_Ember') for name in ('Line', 'Sweep', 'BackJump', 'Rush')}
EMBER_PUSH, EMBER_LIFT = 4.0, 0.15
T = 'NiagaraToolsets.NiagaraToolset_System.'
VECTOR = {'refPath': '/Script/CoreUObject.Vector3f'}


def _asset(path, kind, factory):
    if EAL.does_asset_exist(path):
        return unreal.load_asset(path)
    folder, name = path.rsplit('/', 1)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, kind, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def collection():
    """Writes the parameters only when they changed: every write gives them new ids, and all the materials that read them compile again."""
    asset = _asset(field.COLLECTION, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    held = {str(p.get_editor_property('parameter_name')): p.get_editor_property('default_value').to_tuple() for p in asset.get_editor_property('vector_parameters')}
    if held != field.PARAMETERS:
        parameters = []
        for name, value in field.PARAMETERS.items():
            parameter = unreal.CollectionVectorParameter()
            parameter.set_editor_property('parameter_name', name)
            parameter.set_editor_property('default_value', unreal.LinearColor(*value))
            parameters.append(parameter)
        asset.set_editor_property('vector_parameters', parameters)
        EAL.save_loaded_asset(asset, False)
    particles = _asset(PARTICLES, unreal.NiagaraParameterCollection, unreal.NiagaraParameterCollectionFactoryNew())
    if str(particles.get_editor_property('namespace')) != SPACE or particles.get_editor_property('source_material_collection') != asset:
        particles.set_editor_property('namespace', SPACE)
        particles.set_editor_property('source_material_collection', asset)
        EAL.save_loaded_asset(particles, False)
    return asset


def _struct(kind, values):
    """The fields are EditDefaultsOnly, so Python cannot set them on a struct instance; text import can."""
    out = kind()
    out.import_text('(%s)' % ','.join('%s=%r' % (key, value) for key, value in values.items()))
    return out


def settings():
    asset = patterns.base.data_asset(unreal.BFBossWindSettings, field.FOLDER, SETTINGS)
    asset.set_editor_property('strength', STRENGTH)
    asset.set_editor_property('wave', _struct(unreal.BFBossWindWave, WAVE))
    asset.set_editor_property('height', _struct(unreal.BFBossWindHeight, HEIGHT))
    for name, values in SHAPES.items():
        asset.set_editor_property(name, _struct(unreal.BFBossWindShape, dict(zip(('Speed', 'Reach', 'ForwardShare'), values))))
    asset.set_editor_property('collection', unreal.load_asset(field.COLLECTION))
    EAL.save_loaded_asset(asset, False)
    blueprint = unreal.load_asset(D + '/BP_Dragon')
    component = unreal.get_default_object(blueprint.generated_class()).get_component_by_class(unreal.BFBossWindComponent)
    if component.get_editor_property('settings') != asset:
        component.set_editor_property('settings', asset)
        EAL.save_loaded_asset(blueprint, False)
    return asset


def beats(montage):
    """[seconds] of the downward beats of the wings."""
    extensions, options, world = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions(), unreal.AnimPoseSpaces.WORLD
    heights = []
    for segment in montage.get_editor_property('slot_anim_tracks')[0].get_editor_property('anim_track').get_editor_property('anim_segments'):
        clip, at, begin, end, rate = (segment.get_editor_property(name) for name in ('anim_reference', 'start_pos', 'anim_start_time', 'anim_end_time', 'anim_play_rate'))
        for index in range(int((end - begin) / rate / SAMPLE)):
            pose = extensions.get_anim_pose_at_time(clip, begin + index * SAMPLE * rate, options)
            z = {bone: extensions.get_bone_pose(pose, bone, world).translation.z for bone in (*WING_TIPS, BODY)}
            heights.append((at + index * SAMPLE, max(z[tip] for tip in WING_TIPS) - z[BODY]))
    falls = [((now[0] + then[0]) / 2, (then[1] - now[1]) / (now[0] - then[0])) for then, now in zip(heights, heights[1:])]
    found = []
    for time, fall in sorted(falls, key=lambda row: -row[1]):
        if fall < BEAT_SPEED:
            break
        if all(abs(time - other) > BEAT_APART for other in found):
            found.append(time)
    return sorted(found)


def plan(name):
    """[(seconds, kind, bones)] of one montage. A beat blows from between the wings, a landing from the dragon's root and the dive from the jaw, which
    strikes the floor 13 m ahead of the root."""
    montage = unreal.load_asset('%s/Montages/%s' % (D, name))
    out = [(time, KIND.WING_BEAT, WINGS) for time in beats(montage)] if name in BEATING else []
    if name == 'AM_Dragon_BackJumpBreath':
        contacts = ground.contacts(montage)
        out.append((min(contacts['Hind' + side, 'on'][-1] for side in ('Left', 'Right')), KIND.LANDING, ()))
    if name == 'AM_Dragon_RearingFireballs':
        out.append((_cue(montage, patterns.LAND_WAVE_CUE), KIND.LANDING, ()))
    if name == 'AM_Dragon_Roar':
        out.append((patterns.ROAR_CUE_TIME, KIND.ROAR, ('Head',)))
    if name == 'AM_Dragon_DiveSlam':
        out.append((_cue(montage, patterns.DIVE_CUE), KIND.DIVE, ('Jaw',)))
    out = [row for row in out if row[1] != KIND.WING_BEAT or all(abs(row[0] - other[0]) > BEAT_APART for other in out if other[1] != KIND.WING_BEAT)]
    return sorted(out, key=lambda row: row[0])


def _cue(montage, tag):
    for event in LIB.get_animation_notify_events(montage):
        state = event.get_editor_property('notify_state_class')
        if isinstance(state, unreal.BFAnimNotifyState_GameplayCue) and str(state.get_editor_property('cue_tag').get_editor_property('tag_name')) == tag:
            return LIB.get_anim_notify_event_trigger_time(event)
    raise RuntimeError('%s has no cue %s' % (montage.get_name(), tag))


BLOWING = (*BEATING, 'AM_Dragon_Roar')


def held(name):
    montage = unreal.load_asset('%s/Montages/%s' % (D, name))
    out = [(LIB.get_anim_notify_event_trigger_time(event), event.get_editor_property('notify')) for event in LIB.get_animation_notify_events(montage)]
    return sorted((round(time, 3), str(notify.get_editor_property('kind')), [str(bone) for bone in notify.get_editor_property('bones')], str(notify.get_editor_property('height_bone'))) for time, notify in out if isinstance(notify, unreal.BFAnimNotify_BossWind))


def blows():
    """The notifies have a track of their own, so no other script takes them away."""
    for name in BLOWING:
        montage = unreal.load_asset('%s/Montages/%s' % (D, name))
        patterns.reset_track(montage, TRACK)
        for time, kind, bones in plan(name):
            notify = LIB.add_animation_notify_event(montage, TRACK, time, unreal.BFAnimNotify_BossWind)
            notify.set_editor_property('kind', kind)
            notify.set_editor_property('bones', bones)
            notify.set_editor_property('height_bone', BODY if kind == KIND.WING_BEAT else 'None')
        EAL.save_loaded_asset(montage, False)
    return {name: held(name) for name in BLOWING}


async def embers(call_tool, folder=D + '/FX', systems=EMBERS):
    """Adds the wind to the velocity at the end of the particle's update. A second run writes the same expression into the same module."""
    flame = {'unreal': unreal}
    exec(open(HERE + '/build_dragon_throat_flame_fx.py', encoding='utf-8').read(), flame)
    wind = field.wind('Particles.Position', 'NPC.%s.' % SPACE)
    velocity = 'Particles.Velocity + float3(%s, 0) * %.3f * Engine.DeltaTime + float3(0, 0, length(%s)) * %.3f * Engine.DeltaTime' % (wind, EMBER_PUSH, wind, EMBER_PUSH * EMBER_LIFT)
    script = 'ParticleUpdateScript'
    for name, emitters in systems.items():
        path = '%s/%s' % (folder, name)
        for emitter in emitters:
            place = {'system': flame['_system'](path), 'emitterName': emitter, 'scriptName': script}

            async def module():
                stack = flame['_plain'](await call_tool(T + 'GetScriptStackInputValues', scriptRef=place))
                return next((m['moduleName'] for m in stack if m['moduleName'].startswith('SetVariables') and any(i['name'] == 'Particles.Velocity' for i in m['inputs'])), None)
            if not await module():
                await call_tool(T + 'AddSetParametersModule', moduleLocationRef=place, parameters=[
                    {'variable': {'name': 'Particles.Velocity', 'type': {'classStructOrEnum': VECTOR, 'bIsStatic': False}}, 'defaultValue': {'struct': VECTOR, 'value': {'x': 0, 'y': 0, 'z': 0}}}])
            found = await module()
            await flame['_set'](call_tool, flame['_ref'](path, emitter, script, found, 'Particles.Velocity'), flame['_hlsl'](velocity))
            # A new expression does not make its script compile again. Turning the module off and on does.
            for on in (False, True):
                await flame['_enable'](call_tool, path, emitter, script, found, on)
        await flame['_compiled'](call_tool, path)
        EAL.save_asset(path, only_if_is_dirty=False)
    return list(systems)


async def build(call_tool):
    collection()
    settings()
    return {'blows': blows(), 'embers': await embers(call_tool)}

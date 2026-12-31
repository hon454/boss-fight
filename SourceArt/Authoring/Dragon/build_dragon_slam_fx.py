# Builds the dust of the two strikes of RightClawSlam and LeftClawSlam (Q-077) in Content/_BossFight/Dragon: the systems
# FX/Slam/NS_Dragon_ClawSlamDust and FX/Slam/NS_Dragon_ClawSlamPressDust and the cues Cues/GC_Dragon_ClawSlam and Cues/GC_Dragon_ClawSlamPress.
# The cues also play the sounds that HitSounds/build_hit_sounds.py imports, so run that script first. They shake the camera
# with the shake of build_dragon_impact_shake.py. Both throw the stone debris of
# build_dragon_debris_fx.py with the sound of build_dragon_debris_sounds.py: run those scripts first.
# build_dragon_patterns.py puts the cues on the montages, on the floor under the paw that strikes.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# A rerun fills the same assets again. The layers and the materials are those of the landing's dust (build_dragon_landing_fx.py).
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_landing_fx as landing

importlib.reload(landing)
patterns, roar = landing.patterns, landing.roar

FOLDER = roar.FX + '/Slam'
SOUNDS = patterns.D + '/Audio/Slam'
DEBRIS = {'ClawSlam': 'Medium', 'ClawSlamPress': 'Small'}
# The sound of that debris.
STONES = {'ClawSlam': 'Slam', 'ClawSlamPress': 'SlamPress'}

# The first strike cracks the floor: build_dragon_floor_marks.py gives its cue the marks.
PARENTS = {'ClawSlam': unreal.BFGameplayCueNotify_FloorMark, 'ClawSlamPress': unreal.GameplayCueNotify_Burst}

# --- Values. The dust of the second strike fills the ground that it hits (SLAM_PRESS_RADIUS). The first strike comes down from 12 m, so its
# dust is wider and higher than the second one's. It is also wider than the paw that hits. Both stay below the player's waist and let the
# player and the paw show through (user, 2026-12-25).
STRIKES = {
    'ClawSlam': {'Radius': 480.0, 'Layers': {
        'Rim': {'Count': 130, 'RimFrom': 0.8, 'StartFraction': 0.5, 'Inset': 40.0, 'Drag': 16.0, 'Lift': 170.0, 'Size': 95.0, 'Grow': 1.5, 'Life': 0.65, 'Opacity': 0.35},
        'Streak': {'Count': 110, 'RimFrom': 0.5, 'StartFraction': 0.35, 'Inset': 60.0, 'Drag': 18.0, 'Lift': 0.0, 'Size': 170.0, 'Grow': 1.6, 'Life': 0.6, 'Opacity': 0.3}}},
    'ClawSlamPress': {'Radius': patterns.SLAM_PRESS_RADIUS + landing.PLAYER_RADIUS, 'Layers': {
        'Rim': {'Count': 130, 'RimFrom': 0.85, 'StartFraction': 0.55, 'Inset': 30.0, 'Drag': 20.0, 'Lift': 60.0, 'Size': 62.0, 'Grow': 1.4, 'Life': 0.7, 'Opacity': 0.45},
        'Streak': {'Count': 115, 'RimFrom': 0.5, 'StartFraction': 0.35, 'Inset': 40.0, 'Drag': 20.0, 'Lift': 0.0, 'Size': 110.0, 'Grow': 1.5, 'Life': 0.7, 'Opacity': 0.38}}},
}


# The second strike only presses down, so it shakes the camera less than the first, which comes down from 12 m (Q-054).
SHAKE_SCALES = {'ClawSlam': 1.0, 'ClawSlamPress': 0.6}
SHAKE_RADII = (1000.0, 3000.0)


async def dust_system(call_tool, strike):
    v = STRIKES[strike]
    s = roar._System(call_tool, 'NS_Dragon_' + strike + 'Dust', FOLDER)
    user = {'Ahead': 0.0, 'HalfLength': 0.0, 'Radius': v['Radius']}
    for layer, values in v['Layers'].items():
        user.update({layer + key: value for key, value in values.items() if key != 'Count'})
    await s.reset(user)
    for layer, values in v['Layers'].items():
        await landing._layer(s, layer, values)
    return await s.finish(v['Radius'])


def cue(strike):
    def fill(notify):
        effects = unreal.GameplayCueNotify_BurstEffects()
        sound = unreal.load_asset(SOUNDS + '/SW_Dragon_' + strike)
        if not sound:
            raise RuntimeError('missing sound of ' + strike)
        particles = [FOLDER + '/NS_Dragon_' + strike + 'Dust'] + ([roar.FX + '/Debris/NS_Dragon_Debris' + DEBRIS[strike]] if strike in DEBRIS else [])
        effects.import_text('(BurstParticles=(%s),BurstSounds=((Sound="%s"),%s),%s)' % (
            ','.join(patterns.particle(path) for path in particles), sound.get_path_name(), patterns.sound('Debris/MS_Dragon_Debris' + STONES[strike]), patterns.impact_shake(SHAKE_SCALES[strike], SHAKE_RADII)))
        notify.set_editor_property('burst_effects', effects)

    blueprint = patterns.cue_notify('GC_Dragon_' + strike, PARENTS[strike], 'GameplayCue.Dragon.' + strike, fill)
    return unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)


async def build(call_tool):
    return {strike: {'dust': await dust_system(call_tool, strike), 'cue': cue(strike)} for strike in STRIKES}

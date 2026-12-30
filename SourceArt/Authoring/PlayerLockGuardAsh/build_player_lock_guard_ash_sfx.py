# Builds the sounds of the lock-on, of raising the guard and of the body turning to ash (spec Q-147).
# UBFLockOnComponent executes GameplayCue.Player.LockOn.Acquire, .Switch and .Release and UBFGuardAbility executes GameplayCue.Player.GuardRaise.
# Each has a GameplayCueNotify_Burst that plays its wave attached to the player. The ash wave goes into the AshSound of GC_Player_DeathDissolve, which
# starts it with the dissolve and stops it when the player stands up again.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerLockGuardAsh/build_player_lock_guard_ash_sfx.py', encoding='utf-8').read())
#   result = await build_player_lock_guard_ash_sfx(call_tool)
# The cue blueprints get their tags after they are created, so restart the editor after the first run before testing the cues.
# PlayerDeath/build_player_death_dissolve.py makes GC_Player_DeathDissolve anew and puts the ash wave back into it.
# Where the waves come from: SourceArt/Generated/PlayerLockOn/, PlayerGuardRaise/ and PlayerDeathAsh/README.md.
import unreal

# The import, save, tag and cue helpers are shared with the hit sounds.
exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/PlayerHit/build_player_hit_sfx.py',
          encoding='utf-8').read())

LOCK_ON = PLAYER + '/Audio/LockOn'
GUARD = PLAYER + '/Audio/Guard'
DEATH = PLAYER + '/Audio/Death'
GENERATED = 'SourceArt/Generated/'
# Loudness at these volumes (BS.1770, 400 ms / 100 ms window, LUFS). SW_Player_DodgeRoll at its volume is -29.7 / -26.5, and nothing here is above it.
#   Acquire -34.0 / -28.0, Switch -40.0 / -34.0, Release -34.9 / -28.9, GuardRaise -32.8 / -26.9, Death_Ash -29.7 / -28.0
LOCK_GUARD_ASH_WAVES = [
    {'folder': LOCK_ON, 'name': 'SW_Player_LockOn_Acquire', 'source': GENERATED + 'PlayerLockOn/SW_Player_LockOn_Acquire.wav', 'volume': 0.8},
    # The same wave, 6 dB softer. A cue has no volume of its own.
    {'folder': LOCK_ON, 'name': 'SW_Player_LockOn_Switch', 'source': GENERATED + 'PlayerLockOn/SW_Player_LockOn_Acquire.wav', 'volume': 0.4},
    {'folder': LOCK_ON, 'name': 'SW_Player_LockOn_Release', 'source': GENERATED + 'PlayerLockOn/SW_Player_LockOn_Release.wav', 'volume': 0.63},
    {'folder': GUARD, 'name': 'SW_Player_GuardRaise', 'source': GENERATED + 'PlayerGuardRaise/SW_Player_GuardRaise.wav', 'volume': 0.7},
    {'folder': DEATH, 'name': 'SW_Player_Death_Ash', 'source': GENERATED + 'PlayerDeathAsh/SW_Player_Death_Ash.wav', 'volume': 0.55},
]
LOCK_GUARD_CUES = [
    {'cue': 'GC_Player_LockOn_Acquire', 'tag': 'GameplayCue.Player.LockOn.Acquire', 'sound': LOCK_ON + '/SW_Player_LockOn_Acquire'},
    {'cue': 'GC_Player_LockOn_Switch', 'tag': 'GameplayCue.Player.LockOn.Switch', 'sound': LOCK_ON + '/SW_Player_LockOn_Switch'},
    {'cue': 'GC_Player_LockOn_Release', 'tag': 'GameplayCue.Player.LockOn.Release', 'sound': LOCK_ON + '/SW_Player_LockOn_Release'},
    {'cue': 'GC_Player_GuardRaise', 'tag': 'GameplayCue.Player.GuardRaise', 'sound': GUARD + '/SW_Player_GuardRaise'},
]
DISSOLVE_CUE = CUE_FOLDER + '/GC_Player_DeathDissolve'


def _play_one_at_a_time(sound):
    # The guard can go up again before its sound ends. The new sound takes the place of the old one.
    settings = sound.get_editor_property('concurrency_overrides')
    settings.set_editor_property('max_count', 1)
    settings.set_editor_property('resolution_rule', unreal.MaxConcurrentResolutionRule.STOP_OLDEST)
    settings.set_editor_property('voice_steal_release_time', 0.03)
    sound.set_editor_property('concurrency_overrides', settings)
    sound.set_editor_property('override_concurrency', True)
    _save(sound)


def _set_ash_sound(sound):
    bp = unreal.load_asset(DISSOLVE_CUE)
    unreal.get_default_object(bp.generated_class()).set_editor_property('ash_sound', sound)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    _save(bp)


async def build_player_lock_guard_ash_sfx(call_tool):
    waves = {wave['name']: await _import_wave(call_tool, {**wave, 'loading': LOADING}) for wave in LOCK_GUARD_ASH_WAVES}
    _play_one_at_a_time(waves['SW_Player_GuardRaise'])
    _set_ash_sound(waves['SW_Player_Death_Ash'])
    return {'waves': {name: (round(wave.get_editor_property('duration'), 3), round(wave.get_editor_property('volume'), 3)) for name, wave in waves.items()},
            'cues': [_build_cue(cue) for cue in LOCK_GUARD_CUES]}

# Builds the player death sounds. GC_Player_Death is a GameplayCueNotify_Burst that plays the death voice attached to the
# player. UBFDeathAbility executes GameplayCue.Player.Death when it starts, so the killing blow plays the death voice in place
# of a hit sound. The knees and the body hitting the floor are AnimNotify_PlaySound notifies on AM_Player_Death, so they
# stay on the frames of the montage if its rate or length changes.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerDeath/build_player_death_sfx.py', encoding='utf-8').read())
#   result = await build_player_death_sfx(call_tool)
# The cue blueprint gets its tag after it is created, so restart the editor after the first run before testing the cue.
# The waves are generated with ElevenLabs, see SourceArt/Generated/PlayerDeath/README.md.
import unreal

# The import, save, tag and cue helpers are shared with the hit sounds.
exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/PlayerHit/build_player_hit_sfx.py',
          encoding='utf-8').read())

DEATH_FOLDER = PLAYER + '/Audio/Death'
DEATH_MONTAGE = PLAYER + '/Animation/AM_Player_Death'
# Every wave peaks at -1 dBFS. The voice plays at the hit sound level; the knees at -6 dB and the body fall at -3 dB under it,
# the balance of the page the user picked from on 2026-12-17.
DEATH_WAVES = [
    {'folder': DEATH_FOLDER, 'name': 'SW_Player_Death_Voice', 'source': 'SourceArt/Generated/PlayerDeath/SW_Player_Death_Voice.wav', 'volume': 0.5},
    {'folder': DEATH_FOLDER, 'name': 'SW_Player_Death_Knee', 'source': 'SourceArt/Generated/PlayerDeath/SW_Player_Death_Knee.wav', 'volume': 0.25},
    {'folder': DEATH_FOLDER, 'name': 'SW_Player_Death_Fall', 'source': 'SourceArt/Generated/PlayerDeath/SW_Player_Death_Fall.wav', 'volume': 0.355},
]
DEATH_CUE = {'cue': 'GC_Player_Death', 'tag': 'GameplayCue.Player.Death', 'sound': DEATH_FOLDER + '/SW_Player_Death_Voice'}
SOUND_TRACK = 'Sound'
# Montage times, before the montage rate. AS_Player_Die_01 drops the pelvis onto the knees at about 0.6 s and the head reaches
# the floor at about 1.36 s; a side recording on 2026-12-17 showed both contacts at those frames.
DEATH_NOTIFIES = [
    {'time': 0.60, 'sound': DEATH_FOLDER + '/SW_Player_Death_Knee'},
    {'time': 1.36, 'sound': DEATH_FOLDER + '/SW_Player_Death_Fall'},
]


def _place_death_notifies():
    library = unreal.AnimationLibrary
    montage = unreal.load_asset(DEATH_MONTAGE)
    if not montage:
        raise RuntimeError('missing ' + DEATH_MONTAGE)
    # A run replaces the notifies on its own track and leaves the rest notify on the other track alone.
    if library.is_valid_anim_notify_track_name(montage, SOUND_TRACK):
        library.remove_animation_notify_events_by_track(montage, SOUND_TRACK)
    else:
        library.add_animation_notify_track(montage, SOUND_TRACK)
    placed = []
    for spec in DEATH_NOTIFIES:
        sound = unreal.load_asset(spec['sound'])
        if not sound:
            raise RuntimeError('missing sound ' + spec['sound'])
        notify = library.add_animation_notify_event(montage, SOUND_TRACK, spec['time'], unreal.AnimNotify_PlaySound)
        notify.set_editor_property('sound', sound)
        notify.set_editor_property('follow', True)
        placed.append((spec['time'], sound.get_name()))
    _save(montage)
    return placed


async def build_player_death_sfx(call_tool):
    result = {'waves': {}}
    for wave in DEATH_WAVES:
        sound = await _import_wave(call_tool, wave)
        sound.set_editor_property('volume', wave['volume'])
        _save(sound)
        result['waves'][wave['name']] = round(sound.get_editor_property('duration'), 3)
    result['cue'] = _build_cue(DEATH_CUE)
    result['notifies'] = _place_death_notifies()
    return result

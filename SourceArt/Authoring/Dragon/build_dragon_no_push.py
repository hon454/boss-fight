# Puts the windows in which chosen parts of the dragon do not push the player into the attack montages (Q-148, ADR 0039).
# Run it after the scripts that make the montages. It replaces the notifies on its own tracks and leaves the rest of the montage as it is.
# Run in the editor with Tools\Editor.ps1 python:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> saves the montages, returns their windows
#
# A window opens after the last hit window, when the part starts on its way back, and closes when the part stands again.
import unreal

LIB = unreal.AnimationLibrary
MONTAGES = '/Game/_BossFight/Dragon/Montages/AM_Dragon_'
# One track for each window: the engine moves a notify to another track when one on its own track starts at the same time.
TRACKS = ['NoPush1', 'NoPush2']
FORELEGS = ['Upperarm_l', 'Upperarm_r']
HIND_LEGS = ['Thigh_l', 'Thigh_r']
HEAD = ['Neck_01']
# attack: (start, end, bones) in montage seconds. A bone takes the bones below it along.
# To take the windows out of a montage, leave its attack here with an empty list. A run does not touch an attack that is not here.
WINDOWS = {
    # The foreleg that swiped steps back from 2.1 s, lands at 3.5 s and stands still at 3.6 s. The head comes down to the player's height from 3.5 s.
    # The left swipe moves the right foreleg last, until 4.6 s. Out of the window, that foot pushed the player up to 241 cm. In the window, it can
    # stand over him for up to 3 s.
    'LeftClawSwipe': [(2.1, 4.6, FORELEGS), (3.5, 4.6, HEAD)],
    'RightClawSwipe': [(2.1, 3.6, ['Upperarm_r']), (3.5, 4.6, HEAD)],
    # The body goes back over the planted foot from 4.4 s. The foot follows at 5.0 s and is in the air until the clip ends (5.708 s).
    'RightClawSlam': [(4.4, 5.7, ['Upperarm_r'])],
    # The jump comes down after the last hit window: the hind paws land at 3.54 and 3.67 s, the front paws at 3.83 and 3.92 s, and none steps again.
    'TailSwipeDouble': [(3.41, 3.7, HIND_LEGS), (3.41, 4.0, FORELEGS)],
}


def read(montage):
    """The windows as (start, end, bones), and the end of the last hit window."""
    windows, last_hit = [], 0.0
    for event in LIB.get_animation_notify_events(montage):
        start = LIB.get_anim_notify_event_trigger_time(event)
        end = start + LIB.get_anim_notify_event_duration(event)
        state = event.get_editor_property('notify_state_class')
        if isinstance(state, unreal.BFAnimNotifyState_BossNoPush):
            windows.append((round(start, 3), round(end, 3), [str(bone) for bone in state.get_editor_property('bones')]))
        elif isinstance(state, unreal.BFAnimNotifyState_HitWindow):
            last_hit = max(last_hit, end)
    return sorted(windows), last_hit


def build():
    report = {}
    for attack, windows in WINDOWS.items():
        montage = unreal.load_asset(MONTAGES + attack)
        for track in TRACKS:
            if track in [str(name) for name in LIB.get_animation_notify_track_names(montage)]:
                LIB.remove_animation_notify_events_by_track(montage, track)
                LIB.remove_animation_notify_track(montage, track)
        for track, (start, end, bones) in zip(TRACKS, windows):
            LIB.add_animation_notify_track(montage, track)
            state = LIB.add_animation_notify_state_event(montage, track, start, end - start, unreal.BFAnimNotifyState_BossNoPush)
            state.set_editor_property('bones', bones)
        made, last_hit = read(montage)
        if made != sorted(windows) or any(start < last_hit for start, end, bones in made):
            raise RuntimeError('%s: windows %s, last hit window ends at %.3f s' % (attack, made, last_hit))
        report[attack] = (made, round(last_hit, 3), unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
    return report

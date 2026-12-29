# Sets how long an attack montage blends in from the standing pose (Q-145). The user chose these times on 2026-12-29.
# Run it last: the other scripts create the montages and copy blend_in from one montage to another.
# Run in the editor with Tools\Editor.ps1 python:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> saves the montages, returns their values before and after
#
# Every attack clip starts in the first pose of the standing clip, but an attack starts at any time of that clip (in the playtest logs mostly
# 1.3-2.8 s after the last attack). With the default 0.25 s the whole body goes to the clip's pose within 15 frames.
# The montage's time and its notifies do not change. The blend must end before the attack's first hit window opens.
import unreal

MONTAGES = '/Game/_BossFight/Dragon/Montages/AM_Dragon_'
# attack: blend in (s). First hit window of TailSwipeDouble 1.10 s, first flame of FlameSweep 2.50 s.
BLEND_IN = {'TailSwipeDouble': 0.6, 'FlameSweep': 0.8}


def build():
    report = {}
    for name, seconds in BLEND_IN.items():
        montage = unreal.load_asset(MONTAGES + name)
        blend = montage.get_editor_property('blend_in')
        before = blend.get_editor_property('blend_time')
        blend.set_editor_property('blend_time', seconds)
        blend.set_editor_property('blend_option', unreal.AlphaBlendOption.HERMITE_CUBIC)
        montage.set_editor_property('blend_in', blend)
        saved = unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
        report[name] = (before, montage.get_editor_property('blend_in').get_editor_property('blend_time'), saved)
    return report

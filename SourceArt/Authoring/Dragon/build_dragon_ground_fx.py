# Builds the dust under the dragon's paws (Q-086) in Content/_BossFight/Dragon/FX/Ground: a system and a cue for a paw that pushes off or
# lands hard (FootfallHeavy) and for a step of a walk or a turn (FootfallLight). It also puts the cues on the montages, on a notify track of
# their own, so build_dragon_patterns.py, which clears the track Cue, leaves them alone.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# After a clip changes, run g['steps'](): it measures the contacts again. g['check']() only compares the montages with the clips.
# The layers and the materials are those of the landing's dust (build_dragon_landing_fx.py). The cues also play the sound of the step
# (build_dragon_sounds.py).
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_landing_fx as landing

importlib.reload(landing)
patterns, roar = landing.patterns, landing.roar
EAL, LIB, D = unreal.EditorAssetLibrary, unreal.AnimationLibrary, patterns.D

FOLDER = roar.FX + '/Ground'
TAGS = {'Heavy': 'GameplayCue.Dragon.Footfall.Heavy', 'Light': 'GameplayCue.Dragon.Footfall.Light', 'Awaken': 'GameplayCue.Dragon.Footfall.Awaken'}
# The steps of the awakening have a sound of their own, for the far cameras of the intro (Q-106). Their dust is that of a light step.
DUST_OF = {'Heavy': 'Heavy', 'Light': 'Light', 'Awaken': 'Light'}
# A hard step also throws a few stones (Q-156), which are heard as they fall (Q-158). build_dragon_debris_fx.py and build_dragon_debris_sounds.py build
# them: run those scripts first.
DEBRIS = {'Heavy': roar.FX + '/Debris/NS_Dragon_DebrisStep'}
DEBRIS_SOUNDS = {'Heavy': 'Debris/MS_Dragon_DebrisStep'}
# A forepaw that slides after a hard landing leaves the marks of its claws: build_dragon_floor_marks.py gives the cue its marks.
PARENTS = {'Heavy': unreal.BFGameplayCueNotify_FloorMark}
CUE_FOLDERS = {'Heavy': FOLDER, 'Light': FOLDER, 'Awaken': patterns.CUES}

# --- Values. This dust marks no hit area, so it must not look like the dust of a strike: RimFrom near 0 fills the ground around the paw evenly
# instead of drawing a ring, and the dust hardly travels. The puffs stay below the player's waist. The longest life is 1.3 times Life.
DUST = {
    'Heavy': {'Radius': 430.0, 'Layers': {
        'Rim': {'Count': 90, 'RimFrom': 0.15, 'StartFraction': 0.5, 'Inset': 40.0, 'Drag': 7.0, 'Lift': 150.0, 'Size': 92.0, 'Grow': 1.55, 'Life': 0.95, 'Opacity': 0.5},
        'Streak': {'Count': 50, 'RimFrom': 0.1, 'StartFraction': 0.45, 'Inset': 60.0, 'Drag': 8.0, 'Lift': 0.0, 'Size': 150.0, 'Grow': 1.6, 'Life': 0.9, 'Opacity': 0.45}}},
    'Light': {'Radius': 260.0, 'Layers': {
        'Rim': {'Count': 34, 'RimFrom': 0.15, 'StartFraction': 0.6, 'Inset': 30.0, 'Drag': 6.0, 'Lift': 60.0, 'Size': 58.0, 'Grow': 1.5, 'Life': 0.72, 'Opacity': 0.36},
        'Streak': {'Count': 20, 'RimFrom': 0.1, 'StartFraction': 0.55, 'Inset': 40.0, 'Drag': 7.0, 'Lift': 0.0, 'Size': 100.0, 'Grow': 1.5, 'Life': 0.68, 'Opacity': 0.32}}},
}
# The color of the arena's floor, as a factor on the texture's sand (Q-120). The dust is unlit, so it is as bright in the shade as in the
# sun: this is a brightness that both the sunlit and the shaded floor have. The knight's dust has the same (build_player_footstep.py).
TINT = (0.187, 0.17, 0.122)

# The build measures the size of each system this long after the start, while all of its dust is there, and stops when it is smaller than CHECK_SHARE of
# the size here. Without its speed or its place the dust still has 87 to 91 % of the size. Measure the sizes again when DUST changes.
CHECK_AT, CHECK_SHARE = 0.3, 0.95
CHECK_SIZE = {'Heavy': 1638.0, 'Light': 973.0}

# --- Contacts. A paw's height is that of its lowest toe bone. A standing paw holds that bone at PLANTED. A paw is off the ground from the last
# key within CONTACT_GAP of that height to the next one, if it rises by STEP_RISE in between. Lower rises are a paw that slides.
KEYS_PER_SECOND = 24.0
PAWS = {
    'ForeLeft': (('Middle_01_l', 'Index_01_l', 'Thumb_01_l'), 'MetaCarpals_l'), 'ForeRight': (('Middle_01_r', 'Index_01_r', 'Thumb_01_r'), 'MetaCarpals_r'),
    'HindLeft': (('Toe_01_l', 'Toe_02_l', 'Toe_03_l'), 'Ball_l'), 'HindRight': (('Toe_01_r', 'Toe_02_r', 'Toe_03_r'), 'Ball_r')}
PLANTED = {'Fore': 30.0, 'Hind': 24.0}
CONTACT_GAP, STEP_RISE = 6.0, 15.0
# A paw stands still from the key after which its floor bone moves slower than this over the floor (cm/s).
STILL_SPEED = 300.0
# A standing paw that slides farther than this (cm) takes a step without leaving the floor.
SLIDE = 100.0
TRACK, APART = 'Footfall', 0.004

# Which contacts raise dust: montage -> (strength, paw, 'on' for a landing, 'still' for the place where
# a landed paw stops sliding, 'slid' for the end of a step that slides without leaving the floor or 'off' for a push, which ones in the order of time).
# RushCombo: the hind paws push off once, and every paw that comes down after that lands hard. Its first step (HindRight 0) is the wind-up.
# Of the claws only the landing after the swipe counts, not the step back to the stance. The right claw touches the floor,
# slides 5 m along it and stops, so it raises dust twice: where it touches and where it stays.
# The first one is one frame of the slide behind the paw (2 m at 60 fps), and the second one comes 0.12 s after the touch.
ALL = slice(None)
EVERY_STEP = [('Light', paw, 'on', ALL) for paw in PAWS]
PUSH = [('Heavy', 'HindLeft', 'off', slice(0, 1)), ('Heavy', 'HindRight', 'off', slice(0, 1))]
STEPS = {
    'Montages/AM_Dragon_BackJumpBreath': PUSH + [('Heavy', paw, 'on', ALL) for paw in PAWS],
    'Montages/AM_Dragon_DiveSlam': PUSH,
    # The jump of the second swing. HindLeft takes a step in the first swing, so its push is the last time it leaves the floor.
    'Montages/AM_Dragon_TailSwipeDouble': [('Heavy', 'HindLeft', 'off', slice(-1, None)), ('Heavy', 'HindRight', 'off', slice(-1, None))] + [('Heavy', paw, 'on', slice(-1, None)) for paw in PAWS],
    'Montages/AM_Dragon_RushCombo': [('Heavy', 'HindLeft', 'off', slice(0, 1)), ('Heavy', 'HindRight', 'off', slice(1, 2)), ('Heavy', 'ForeLeft', 'on', ALL),
                                     ('Heavy', 'ForeRight', 'on', ALL), ('Heavy', 'HindLeft', 'on', ALL), ('Heavy', 'HindRight', 'on', slice(1, None))],
    'Montages/AM_Dragon_RightClawSwipe': [('Heavy', 'ForeRight', 'on', slice(0, 1)), ('Heavy', 'ForeRight', 'still', slice(0, 1))],
    'Montages/AM_Dragon_RightClawAndBiteCombo': [('Heavy', 'ForeRight', 'on', slice(0, 1)), ('Heavy', 'ForeRight', 'still', slice(0, 1))],
    'Montages/AM_Dragon_LeftClawSwipe': [('Heavy', 'ForeLeft', 'on', slice(0, 1))],
    'Montages/AM_Dragon_TurnLeftClawSwipe': [('Heavy', 'ForeRight', 'on', slice(0, 1))],
    'Montages/AM_Dragon_TurnRightClawSwipe': [('Heavy', 'ForeLeft', 'on', slice(0, 1))],
    'Montages/AM_Dragon_Roar': [('Heavy', 'ForeLeft', 'on', ALL), ('Heavy', 'ForeRight', 'on', ALL)],
    # The awakening: the paws are set down one by one in the intro. In the fight the forepaws come down hard after the roar, and a hind paw follows.
    'Montages/AM_Dragon_Equip': [('Awaken', 'ForeLeft', 'on', slice(0, 2)), ('Awaken', 'ForeRight', 'on', slice(0, 1)), ('Awaken', 'HindLeft', 'on', ALL),
                                 ('Awaken', 'HindRight', 'on', slice(0, 1)), ('Light', 'HindRight', 'on', slice(1, 2)), ('Heavy', 'ForeLeft', 'on', slice(2, 3)), ('Heavy', 'ForeRight', 'on', slice(1, 2))],
    # The right forepaw comes down far ahead for the stance and slides back after the breath.
    'Montages/AM_Dragon_LineBreath': [('Heavy', 'ForeRight', 'on', ALL), ('Light', 'ForeRight', 'slid', ALL)],
    'Montages/AM_Dragon_Walk': EVERY_STEP,
    'Montages/AM_Dragon_Turn45L': EVERY_STEP, 'Montages/AM_Dragon_Turn45R': EVERY_STEP, 'Montages/AM_Dragon_Turn90L': EVERY_STEP, 'Montages/AM_Dragon_Turn90R': EVERY_STEP,
}


def _keys(asset):
    """(time in the asset, clip, clip time) of every key that the asset plays."""
    if isinstance(asset, unreal.AnimMontage):
        parts = [[segment.get_editor_property(name) for name in ('anim_reference', 'start_pos', 'anim_start_time', 'anim_end_time', 'anim_play_rate')]
                 for segment in asset.get_editor_property('slot_anim_tracks')[0].get_editor_property('anim_track').get_editor_property('anim_segments')]
    else:
        parts = [[asset, 0.0, 0.0, asset.get_play_length(), 1.0]]
    keys = []
    for clip, at, start, end, rate in parts:
        for key in range(round(start * KEYS_PER_SECOND), round(end * KEYS_PER_SECOND) + 1):
            time = min(key / KEYS_PER_SECOND, clip.get_play_length())
            keys.append((at + (time - start) / rate, clip, time))
    return keys


def contacts(asset):
    """{(paw, 'on', 'still', 'slid' or 'off'): [time]} of an animation or a montage, from the paws. The times of 'on' and 'still' belong together in pairs. One of
    'still' is None when the paw rises again before it stops."""
    ext, options, world = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions(), unreal.AnimPoseSpaces.WORLD
    keys = _keys(asset)
    poses = [ext.get_anim_pose_at_time(clip, time, options) for _, clip, time in keys]
    found = {}
    for paw, (toes, floor_bone) in PAWS.items():
        rises = [min(ext.get_bone_pose(pose, toe, world).translation.z for toe in toes) - PLANTED[paw[:4]] for pose in poses]
        places = [ext.get_bone_pose(pose, floor_bone, world).translation for pose in poses]
        on, off = [], []
        last, top = None, 0.0
        for index, rise in enumerate(rises):
            if rise > CONTACT_GAP:
                top = max(top, rise)
                continue
            if top >= STEP_RISE:
                if last is not None:
                    off.append(last)
                on.append(index)
            last, top = index, 0.0
        if top >= STEP_RISE and last is not None:
            off.append(last)
        found[paw, 'on'] = [keys[index][0] for index in on]
        found[paw, 'off'] = [keys[index][0] for index in off]
        found[paw, 'still'] = [_still(keys, rises, places, index) for index in on]
        found[paw, 'slid'] = _slides(keys, rises, places)
    return found


def _still(keys, rises, places, index):
    """The time of the first key, from the landing on, after which the paw does not slide."""
    while index + 1 < len(keys) and rises[index] <= STEP_RISE:
        now, then = places[index], places[index + 1]
        moved = ((then.x - now.x) ** 2 + (then.y - now.y) ** 2) ** 0.5
        passed = keys[index + 1][0] - keys[index][0]
        # The end of one segment of a montage and the start of the next one are the same time.
        if passed > 0.0 and moved / passed < STILL_SPEED:
            return keys[index][0]
        index += 1
    return None


def _slides(keys, rises, places):
    """The times at which the paw stops after a slide that began while it stood on the floor."""
    out, start = [], None
    for index in range(1, len(keys)):
        (x, y), passed = (places[index].x - places[index - 1].x, places[index].y - places[index - 1].y), keys[index][0] - keys[index - 1][0]
        moves = passed > 0.0 and (x * x + y * y) ** 0.5 / passed >= STILL_SPEED
        if moves and start is None:
            start = index - 1
        elif not moves and passed > 0.0 and start is not None:
            way = ((places[index - 1].x - places[start].x) ** 2 + (places[index - 1].y - places[start].y) ** 2) ** 0.5
            if way > SLIDE and all(rise <= CONTACT_GAP for rise in rises[max(start - 1, 0):index + 1]):
                out.append(keys[index - 1][0])
            start = None
    return out


def plan(path):
    """[(time, tag, bone)] of the dust of one montage or clip, measured on its clips."""
    found, out = contacts(EAL.load_asset(D + '/' + path)), []
    for strength, paw, kind, which in STEPS[path]:
        chosen = found[paw, kind][which]
        if not chosen or None in chosen:
            raise RuntimeError('%s: %s has no such contact (%s)' % (path, paw, kind))
        out += [(time, TAGS[strength], PAWS[paw][1]) for time in chosen]
    out.sort()
    for index in range(1, len(out)):
        # The engine puts a second notify of the same time on the first track instead of this one.
        if out[index][0] < out[index - 1][0] + APART:
            out[index] = (out[index - 1][0] + APART,) + out[index][1:]
    return out


def _held(path):
    """[(time, tag, bone)] of the dust that an asset holds, on any track."""
    out = []
    for event in LIB.get_animation_notify_events(EAL.load_asset(D + '/' + path)):
        notify = event.get_editor_property('notify')
        tag = str(notify.get_editor_property('cue_tag').get_editor_property('tag_name')) if isinstance(notify, unreal.BFAnimNotify_GameplayCue) else None
        if tag in TAGS.values():
            out.append((LIB.get_anim_notify_event_trigger_time(event), tag, str(notify.get_editor_property('floor_bone'))))
    return sorted(out)


def check():
    """The dust that every montage holds. Raises when one does not match its clips."""
    out = {}
    for path in STEPS:
        held, wanted = _held(path), plan(path)
        if len(held) != len(wanted) or any(abs(a[0] - b[0]) > 0.002 or a[1:] != b[1:] for a, b in zip(held, wanted)):
            raise RuntimeError('%s holds %s, its clips have %s' % (path, held, wanted))
        out[path] = [(round(time, 3), tag.split('.')[-1], bone) for time, tag, bone in held]
    return out


def steps(paths=STEPS):
    for path in paths:
        asset, wanted = EAL.load_asset(D + '/' + path), plan(path)
        patterns.reset_track(asset, TRACK)
        for time, tag, bone in wanted:
            notify = LIB.add_animation_notify_event(asset, TRACK, time, unreal.BFAnimNotify_GameplayCue)
            notify.set_editor_property('cue_tag', patterns.tag_of(tag))
            notify.set_editor_property('floor_bone', bone)
        EAL.save_asset(D + '/' + path, only_if_is_dirty=False)
    return check()


async def dust_system(call_tool, strength):
    s, values = roar._System(call_tool, 'NS_Dragon_Footfall' + strength, FOLDER), DUST[strength]
    user = {'Ahead': 0.0, 'HalfLength': 0.0, 'Radius': values['Radius']}
    for layer, layer_values in values['Layers'].items():
        user.update({layer + key: value for key, value in layer_values.items() if key != 'Count'})
    await s.reset(user)
    for layer, layer_values in values['Layers'].items():
        await landing._layer(s, layer, layer_values, TINT)
    # After a second the light dust is gone.
    return await s.finish(CHECK_SHARE * CHECK_SIZE[strength], CHECK_AT)


def cue_path(strength):
    return CUE_FOLDERS[strength] + '/GC_Dragon_Footfall' + strength


def cue(strength):
    path = cue_path(strength)
    folder, name = path.rsplit('/', 1)
    if EAL.does_asset_exist(path):
        blueprint = EAL.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', PARENTS.get(strength, unreal.GameplayCueNotify_Burst))
        blueprint = roar.AT.create_asset(name, folder, unreal.Blueprint, factory)
    notify = unreal.get_default_object(blueprint.generated_class())
    notify.set_editor_property('gameplay_cue_tag', patterns.tag_of(TAGS[strength]))
    effects = unreal.GameplayCueNotify_BurstEffects()
    particles = [FOLDER + '/NS_Dragon_Footfall' + DUST_OF[strength]] + ([DEBRIS[strength]] if strength in DEBRIS else [])
    heard = ['Footstep/MS_Dragon_Footstep' + strength] + ([DEBRIS_SOUNDS[strength]] if strength in DEBRIS_SOUNDS else [])
    effects.import_text('(BurstParticles=(%s),BurstSounds=(%s))' % (','.join(patterns.particle(system) for system in particles), ','.join(patterns.sound(sound) for sound in heard)))
    notify.set_editor_property('burst_effects', effects)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    return EAL.save_loaded_asset(blueprint, False)


async def build(call_tool):
    dust = {strength: await dust_system(call_tool, strength) for strength in DUST}
    return {'dust': dust, 'cues': [cue(strength) for strength in TAGS], 'steps': steps()}

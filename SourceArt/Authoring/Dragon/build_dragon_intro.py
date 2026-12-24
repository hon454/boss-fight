# Builds the dragon's intro (specs Q-008-intro-minimum and Q-028-longer-intro-and-eye): one level sequence per take in Content/_BossFight/Dragon/Intro/, and
# DA_Dragon_Intro, which DA_Dragon_Combat points at. TAKES below is the source of the shots.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> builds and saves every asset, returns what it set
# A rerun makes the sequences' bindings, tracks and marks again. build_dragon_roar_fx.py builds the effects that A shows and must have run.
#
# A sequence holds spawned cameras with their shakes and the ripple of the screen, a camera cut track and the mark Wake, where the game
# wakes the dragon. It holds no fade, no particles and no dragon: UBFIntroSubsystem darkens the screen, plays the take's cues of
# DA_Dragon_Intro, which bring the particles, and wakes the dragon, which plays its own montage from the mark on.
# A take with eyes has three more marks. EyeCut is the start of the cut to the eye: the game places the sleep there so that Stand ends at
# Wake. EyesOpen is where the eyes open. FullSpeed is the start of the last cut: the awakening runs at the take's rate from Wake to there.
# Points are in cm from the dragon's capsule centre: x ahead, y to its right, z up. The floor is at z -88. The sequence player is given the
# dragon as the origin of its transforms, so the same take works wherever the dragon stands.
# An aim is a point or a bone. A bone's place is read from the clip the dragon plays at that time (Stand before the mark, Equip after it)
# and at the take's speed, and baked into the camera's keys: both clips play without root motion or look-at while the intro runs. A camera is a point, or it rides
# with the right eye (_ride), so that the eye keeps its size while the head swings through 6 m in the first 1.6 s of Equip.
import math

import unreal

EAL = unreal.EditorAssetLibrary
D = '/Game/_BossFight/Dragon'
FOLDER = D + '/Intro'
CLIPS = '/Game/Fab/UltimateDragonBoss/Animations/AS_Dragon_'
WAKE, EYE_CUT, EYES_OPEN, FULL_SPEED = 'Wake', 'EyeCut', 'EyesOpen', 'FullSpeed'
FPS = 30

EYE = 'Eye_r'  # the left eye shows an orange gap when it is shut
HEAD = 'Head'


def _ride(side, ahead, height, distance):
    # From the right eye, on the level: side counts out of the head's right, ahead counts towards the nose. The height is absolute.
    return {'side': side, 'ahead': ahead, 'height': height, 'distance': distance}


# Where the eyeballs turn: seconds after the eyes begin to open, the turn in the eye bone's space (y, z) and the twist about the pupil. First
# only the twist, behind the shut lids, then aside, then to the camera of the eye cut. z beyond +10 or -45 and y beyond 30 show the rim of
# the eyeball. The twist takes back a part of the fixed roll of build_dragon_eyelids.py: that roll is for a level head, and the head lies
# tilted here, so the slit would lean by 20 to 45 degrees. The last twist splits the lean between the lying head and the head that has come
# level before the cut ends. The eyes go back to the clip's own place as the eye cut ends: the next cuts' cameras see the rim of an eye that
# looks at the eye cut's camera.
EYE_LOOKS = [(-0.1, 0.0, 0.0, -30.0), (0.45, 30.0, -10.0, -50.0), (0.77, -3.0, -35.0, -10.0)]
PUPIL_AXIS = (-0.315, -0.949, -0.006)  # of the eye the camera sees, as in build_dragon_eyelids.py

# How fast the camera of A's last cut draws back, as (second of the cut, speed). A speed counts only against the others. The head swings up
# from 0.5 to 1.0 and is up at 1.1, so the camera starts gently, is fastest at 1.2 and slows down until the cut ends (the user, 2026-12-22).
ROAR_SPEEDS = [(0.0, 0.0), (0.9, 0.15), (1.2, 1.0), (1.5, 0.6), (2.0, 0.25), (2.6, 0.07), (3.2, 0.0)]

# The shakes of A's roar: camera shake blueprints in FOLDER. An amplitude is in degrees or cm, a frequency in Hz (the user, 2026-12-22). The
# noise starts at a random place, so no two plays shake alike, and the camera moves by about half of the amplitude.
SHAKES = {
    'CS_Dragon_Intro_RoarBurst': {'duration': 0.7, 'blend_in_time': 0.03, 'blend_out_time': 0.6,
                                  'pitch': (1.8, 10.0), 'yaw': (1.0, 8.0), 'roll': (0.9, 6.0), 'z': (15.0, 11.0)},
    'CS_Dragon_Intro_RoarTail': {'duration': 2.6, 'blend_in_time': 0.1, 'blend_out_time': 2.4,
                                 'pitch': (0.8, 14.0), 'yaw': (0.5, 13.0), 'roll': (0.2, 9.0), 'z': (4.0, 14.0)},
}
# The roar breaks out at 6.3 of Equip, 1.1 s into A's last cut. A shake is (name, second of the cut). The ripple is the second at which the
# wavefront starts out for the camera.
ROAR = {'shakes': [('CS_Dragon_Intro_RoarBurst', 1.1), ('CS_Dragon_Intro_RoarTail', 1.1)], 'ripple': 1.1}
MOUTH = (HEAD, (0.0, 110.0, 0.0))
# (second of the sequence, cue, on the floor under the mouth), in the order of the seconds.
ROAR_CUES = [(17.4, 'GameplayCue.Dragon.IntroRoarWave', False), (17.6, 'GameplayCue.Dragon.IntroRoarDust', True)]
# The ripple is strongest as the wavefront reaches the camera, and is there while it is this many cm away or closer.
RIPPLE_WIDTH = 450.0

# take: (Wake, awakening jump (from, to) or None, cuts, eyes). A take without eyes leaves the last out.
# cut: (name, start, end, lens in mm, exposure bias, keys, effects). Effects are as in ROAR. A cut without them leaves the last out.
# key: (time, camera, aim). Times are seconds of the sequence. Between two keys the camera eases in and out. A key that ends with a list of speeds, as in ROAR_SPEEDS, is reached at those speeds instead.
TAKES = {
    # The eyes open 0.7 s into the eye cut. The dragon rises at 0.65 of the clip's speed (the user, 2026-12-22).
    'A': (8.3, None, [
        ('Asleep', 0.0, 3.6, 24.0, 0.0, [(0.0, (3100, -1000, 130), (100, 120, 150)), (3.6, (2700, -850, 105), (100, 120, 150))]),
        ('ShutFace', 3.6, 6.2, 35.0, -1.0, [(3.6, (1320, -300, -15), (600, 130, 100)), (6.2, (1200, -230, -15), (600, 130, 100))]),
        ('Eye', 6.2, 9.9, 100.0, -1.2, [(6.2, _ride(0.95, 0.35, 20, 540), EYE), (9.9, _ride(0.95, 0.35, 20, 500), EYE)]),
        ('Uncoil', 9.9, 16.3, 24.0, 0.0, [(9.9, (2300, 900, 20), HEAD), (16.3, (2350, 750, 10), HEAD)]),
        ('Roar', 16.3, 19.5, 18.0, 0.0, [(16.3, (2420, -460, 0), 'Neck_03'), (19.5, (4010, -1040, 62), (0, -230, 900), ROAR_SPEEDS)], ROAR),
    ], {'eye_cut': 6.2, 'eyes_open': 6.9, 'full_speed': 16.3, 'rate': 0.65, 'looks': EYE_LOOKS + [(9.9 - 6.9, 0.0, 0.0, 0.0)], 'cues': ROAR_CUES}),
    'B': (3.0, None, [
        ('B1_FromAbove', 0.0, 3.0, 24.0, 0.0, [(0.0, (300, -200, 4000), (150, 0, 0)), (3.0, (2000, -1800, 1050), (300, 0, 80))]),
        ('B2_Eye', 3.0, 4.6, 35.0, -1.0, [(3.0, _ride(0.8, 0.6, 15, 620), EYE), (4.6, _ride(0.8, 0.6, 30, 560), EYE)]),
        ('B3_FromTheSide', 4.6, 8.5, 28.0, 0.0, [(4.6, (900, -3100, 380), (500, 0, 200)), (8.5, (1500, -3000, 300), (700, 0, 230))]),
        ('B4_Roar', 8.5, 11.0, 24.0, 0.0, [(8.5, (4300, 1500, 500), (200, 0, 750)), (11.0, (4300, -300, 350), (0, 0, 960))]),
    ]),
    # The short take. The cut at 3.8 hides a jump of 2.7 s in the awakening.
    'C': (1.6, (2.2, 4.9), [
        ('C1_BuriedHead', 0.0, 0.8, 50.0, -0.8, [(0.0, (900, -1500, 60), (560, 100, 100)), (0.8, (860, -1420, 60), (560, 100, 100))]),
        ('C2_ShutFace', 0.8, 1.6, 35.0, -1.0, [(0.8, (1250, -250, -15), (640, 100, 80)), (1.6, (1180, -230, -15), (640, 100, 80))]),
        ('C3_Eye', 1.6, 3.0, 65.0, -1.2, [(1.6, _ride(0.95, 0.35, 15, 620), EYE), (3.0, _ride(0.9, 0.45, 20, 560), EYE)]),
        ('C4_Teeth', 3.0, 3.8, 35.0, 0.0, [(3.0, (2300, -500, 0), HEAD), (3.8, (2300, -500, 0), HEAD)]),
        ('C5_Rise', 3.8, 5.0, 28.0, 0.0, [(3.8, (2300, 900, 20), HEAD), (5.0, (2200, 900, 20), HEAD)]),
        ('C6_UnderTheNeck', 5.0, 5.7, 16.0, 0.0, [(5.0, (1300, -700, -20), (200, 0, 1450)), (5.7, (1300, -700, -20), (100, 0, 1500))]),
        ('C7_Roar', 5.7, 7.0, 24.0, 0.0, [(5.7, (4200, 900, 300), (0, 0, 850)), (7.0, (4400, 950, 320), (0, 0, 850))]),
    ]),
    'D': (3.0, None, [
        ('D1_OneShot', 0.0, 11.0, 28.0, -0.4, [(0.0, (2600, 900, 350), (300, 100, 100)), (3.0, _ride(0.95, 0.35, 20, 560), EYE), (4.6, _ride(0.9, 0.45, 25, 500), EYE),
                                               (8.0, (3400, 900, 60), HEAD), (9.6, (4600, 700, 60), (0, 0, 900)), (11.0, (4900, 650, 60), (0, 0, 930))]),
    ]),
}
ACTIVE_TAKE = 'A'
SETTINGS_VALUES = {'fade_seconds': 0.4, 'black_seconds': 0.5, 'max_black_seconds': 1.5, 'hide_player': True, 'eyes_open_seconds': 0.15,
                   'eye_dart_seconds': 0.07, 'resume_awaken_at_seconds': 7.5}


def _data_asset(cls, folder, name):
    path = folder + '/' + name
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', cls)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


class _Bones:
    """The places of the dragon's bones, in the space of its capsule."""

    def __init__(self):
        self.to_capsule = unreal.get_default_object(unreal.load_object(None, D + '/BP_Dragon.BP_Dragon_C')).get_editor_property('mesh').get_relative_transform()
        self.stand = unreal.load_asset(CLIPS + 'Stand')
        self.equip = unreal.load_asset(CLIPS + 'Equip')
        self.options = unreal.AnimPoseEvaluationOptions()

    def ride(self, spec, montage_seconds):
        right, left = self.place(EYE, montage_seconds), self.place('Eye_l', montage_seconds)
        nose = (self.place('Nose_l', montage_seconds) + self.place('Nose_r', montage_seconds)) * 0.5
        side = (right - left).normal()
        ahead = nose - (right + left) * 0.5
        ahead = (ahead - side * ahead.dot(side)).normal()
        level = side * spec['side'] + ahead * spec['ahead']
        level.z = 0.0
        camera = right + level.normal() * spec['distance']
        camera.z = spec['height']
        return camera

    def place(self, bone, montage_seconds):
        # The last pose of Stand is the first pose of Equip. Below zero is the time before that, in Stand.
        clip, time = (self.equip, montage_seconds) if montage_seconds >= 0.0 else (self.stand, max(0.0, self.stand.get_play_length() + montage_seconds))
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, time, self.options)
        point = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
        return self.to_capsule.transform_location(point)

    def mouth(self, montage_seconds):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(self.equip, montage_seconds, self.options)
        bone = unreal.AnimPoseExtensions.get_bone_pose(pose, MOUTH[0], unreal.AnimPoseSpaces.WORLD)
        return self.to_capsule.transform_location(bone.transform_location(unreal.Vector(*MOUTH[1])))


def _montage_seconds(time, wake, skip, eyes):
    seconds = time - wake
    if seconds < 0.0:
        # Without the eyes' marks the game does not place the sleep, so its last pose stands for it.
        return seconds if eyes else -0.0001
    if eyes:
        slow = min(seconds, eyes['full_speed'] - wake)
        return slow * eyes['rate'] + seconds - slow
    return seconds + skip[1] - skip[0] if skip and seconds >= skip[0] else seconds


def _look(camera, aim):
    away = aim - camera
    return (math.degrees(math.atan2(away.z, math.hypot(away.x, away.y))), math.degrees(math.atan2(away.y, away.x)))


def _way(speeds, seconds):
    way = 0.0
    for (start, slow), (end, fast) in zip(speeds, speeds[1:]):
        if seconds > start:
            now = min(seconds, end)
            way += (now - start) * (slow + 0.5 * (fast - slow) * (now - start) / (end - start))
    return way


def _camera_at(keys, time, montage_seconds, bones):
    def camera_of(key):
        return bones.ride(key[1], montage_seconds) if isinstance(key[1], dict) else unreal.Vector(*key[1])

    def aim_of(key):
        return bones.place(key[2], montage_seconds) if isinstance(key[2], str) else unreal.Vector(*key[2])

    first, last = keys[0], keys[-1]
    for left, right in zip(keys, keys[1:]):
        if left[0] <= time <= right[0]:
            first, last = left, right
            break
    share = min(1.0, max(0.0, (time - first[0]) / (last[0] - first[0])))
    share = _way(last[3], time - first[0]) / _way(last[3], last[0] - first[0]) if len(last) > 3 else share * share * (3.0 - 2.0 * share)
    camera = unreal.MathLibrary.v_lerp(camera_of(first), camera_of(last), share)
    return camera, unreal.MathLibrary.v_lerp(aim_of(first), aim_of(last), share)


def build_shake(folder, name, values):
    path = folder + '/' + name
    if EAL.does_asset_exist(path):
        blueprint = EAL.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.CameraShakeBase)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)
    shake = unreal.get_default_object(blueprint.generated_class())
    pattern = shake.get_editor_property('root_shake_pattern')
    if not isinstance(pattern, unreal.PerlinNoiseCameraShakePattern):
        pattern = unreal.new_object(unreal.PerlinNoiseCameraShakePattern, outer=shake)
        shake.set_editor_property('root_shake_pattern', pattern)
    for key in ('rotation_amplitude_multiplier', 'rotation_frequency_multiplier', 'location_amplitude_multiplier', 'location_frequency_multiplier'):
        pattern.set_editor_property(key, 1.0)
    for key in ('duration', 'blend_in_time', 'blend_out_time'):
        pattern.set_editor_property(key, values[key])
    for key in ('pitch', 'yaw', 'roll', 'x', 'y', 'z', 'fov'):
        amplitude, frequency = values.get(key, (0.0, 1.0))
        shaker = unreal.PerlinNoiseShaker()
        shaker.set_editor_property('amplitude', amplitude)
        shaker.set_editor_property('frequency', frequency)
        pattern.set_editor_property(key, shaker)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    return EAL.save_loaded_asset(blueprint, False)


def _add_shakes(binding, start, shakes):
    track = binding.add_track(unreal.MovieSceneCameraShakeTrack)
    for row, (name, seconds) in enumerate(shakes):
        section = track.add_section()
        # On one row only one of two overlapping shakes plays.
        section.set_row_index(row)
        # A section shorter than its shake would cut the shake's length. The last one goes on past the sequence's end.
        section.set_range(round((start + seconds) * FPS), round((start + seconds + SHAKES[name]['duration']) * FPS))
        data = section.get_editor_property('shake_data')
        data.set_editor_property('shake_class', EAL.load_blueprint_class(FOLDER + '/' + name))
        section.set_editor_property('shake_data', data)


def _wave_radius(seconds):
    source = {}
    exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_roar_fx.py', encoding='utf-8').read(), source)
    wave = source['WAVE_USER']
    return wave['RadiusMax'] * (1.0 - (1.0 - min(1.0, seconds / wave['ExpandTime'])) ** wave['EaseExponent'])


def _add_ripple(sequence, component, cut, ripple, camera_at, montage_seconds_at, bones):
    # The blendable is on this camera alone. Pulse and Mouth are explained in build_dragon_roar_fx.py.
    name, start, end, lens = cut[:4]
    material = EAL.load_asset(D + '/Materials/M_Dragon_RoarRipple')
    post = component.get_editor_property('post_process_settings')
    post.set_editor_property('weighted_blendables', unreal.WeightedBlendables(array=[unreal.WeightedBlendable(weight=1.0, object=material)]))
    component.set_editor_property('post_process_settings', post)
    half_width = component.get_editor_property('filmback').get_editor_property('sensor_width') / (2.0 * lens)

    track = sequence.add_track(unreal.MovieSceneMaterialParameterCollectionTrack)
    track.set_editor_property('mpc', EAL.load_asset(D + '/Materials/MPC_Dragon_RoarRipple'))
    section = track.add_section()
    first, last = round((start + ripple) * FPS), round(end * FPS)
    section.set_range(first, last)
    ticks = sequence.get_tick_resolution()
    peak = (0.0, 0.0)
    for frame in range(first, last + 1):
        time = min(frame / FPS, end - 0.001)
        camera, aim = camera_at(time)
        mouth = bones.mouth(montage_seconds_at(time)) - camera
        pitch, yaw = _look(camera, aim)
        look = unreal.Rotator(pitch=pitch, yaw=yaw, roll=0.0)
        ahead = mouth.dot(look.get_forward_vector())
        side, up = (mouth.dot(axis) / ahead / half_width for axis in (look.get_right_vector(), look.get_up_vector()))
        away = (_wave_radius(time - start - ripple) - mouth.length()) / RIPPLE_WIDTH
        pulse = math.exp(-away * away) if frame < last else 0.0
        peak = max(peak, (pulse, time - start))
        tick = unreal.FrameNumber(round(frame / FPS * ticks.numerator / ticks.denominator))
        section.add_scalar_parameter_key('Pulse', tick, pulse, unreal.MovieSceneKeyInterpolation.LINEAR)
        section.add_color_parameter_key('Mouth', tick, unreal.LinearColor(side, up, 0.0, 0.0), unreal.MovieSceneKeyInterpolation.LINEAR)
    return peak


def _add_cut(sequence, cuts, cut, wake, skip, eyes, bones):
    name, start, end, lens, exposure, keys = cut[:6]
    first, last = round(start * FPS), round(end * FPS)
    binding = sequence.add_spawnable_from_class(unreal.CineCameraActor)
    binding.set_display_name(name)
    component = binding.get_object_template().get_editor_property('camera_component')
    component.set_editor_property('constrain_aspect_ratio', False)
    focus = component.get_editor_property('focus_settings')
    focus.set_editor_property('focus_method', unreal.CameraFocusMethod.DISABLE)
    component.set_editor_property('focus_settings', focus)
    component.set_editor_property('current_focal_length', lens)
    if exposure:
        post = component.get_editor_property('post_process_settings')
        post.set_editor_property('override_auto_exposure_bias', True)
        post.set_editor_property('auto_exposure_bias', exposure)
        component.set_editor_property('post_process_settings', post)

    section = binding.add_track(unreal.MovieScene3DTransformTrack).add_section()
    section.set_range(first, last)
    channels = section.get_all_channels()
    old_yaw = None
    for frame in range(first, last + 1):
        # The bones are read just before the cut's end, on this side of a jump of the awakening.
        time = min(frame / FPS, end - 0.001)
        camera, aim = _camera_at(keys, time, _montage_seconds(time, wake, skip, eyes), bones)
        pitch, yaw = _look(camera, aim)
        if old_yaw is not None:
            yaw = old_yaw + (yaw - old_yaw + 180.0) % 360.0 - 180.0
        old_yaw = yaw
        for channel, value in zip(channels, (camera.x, camera.y, camera.z, 0.0, pitch, yaw, 1.0, 1.0, 1.0)):
            channel.add_key(unreal.FrameNumber(frame), value)

    ripple = None
    if len(cut) > 6:
        _add_shakes(binding, start, cut[6]['shakes'])
        ripple = _add_ripple(sequence, component, cut, cut[6]['ripple'], lambda time: _camera_at(keys, time, _montage_seconds(time, wake, skip, eyes), bones),
                             lambda time: _montage_seconds(time, wake, skip, eyes), bones)

    shot = cuts.add_section()
    shot.set_range(first, last)
    shot.set_camera_binding_id(sequence.get_binding_id(binding))
    return [name, first, last, ripple]


def _build_sequence(take, bones):
    wake, skip, cuts = TAKES[take][:3]
    eyes = TAKES[take][3] if len(TAKES[take]) > 3 else None
    name = 'LS_Dragon_Intro_' + take
    path = FOLDER + '/' + name
    if EAL.does_asset_exist(path):
        sequence = EAL.load_asset(path)
    else:
        sequence = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.LevelSequence, unreal.LevelSequenceFactoryNew())
    for binding in sequence.get_bindings():
        binding.remove()
    for track in sequence.get_tracks():
        sequence.remove_track(track)
    sequence.delete_marked_frames()

    sequence.set_display_rate(unreal.FrameRate(FPS, 1))
    sequence.set_playback_start(0)
    sequence.set_playback_end(round(cuts[-1][2] * FPS))
    # Marks count in ticks of the sequence, not in its display frames.
    ticks = sequence.get_tick_resolution()
    marks = [(WAKE, wake)]
    if eyes:
        marks += [(EYE_CUT, eyes['eye_cut']), (EYES_OPEN, eyes['eyes_open']), (FULL_SPEED, eyes['full_speed'])]
    for label, seconds in marks:
        mark = unreal.MovieSceneMarkedFrame()
        mark.set_editor_property('label', label)
        mark.set_editor_property('frame_number', unreal.FrameNumber(round(seconds * ticks.numerator / ticks.denominator)))
        sequence.add_marked_frame(mark)
    track = sequence.add_track(unreal.MovieSceneCameraCutTrack)
    shots = [_add_cut(sequence, track, cut, wake, skip, eyes, bones) for cut in cuts]
    return sequence, {'shots': shots, 'saved': EAL.save_loaded_asset(sequence, False),
                      'marks': [(str(m.get_editor_property('label')), m.get_editor_property('frame_number').value) for m in sequence.get_marked_frames()]}


def _eye_look(seconds, pitch, yaw, twist):
    turn = unreal.MathLibrary.compose_rotators(unreal.MathLibrary.rotator_from_axis_and_angle(unreal.Vector(*PUPIL_AXIS), twist),
                                               unreal.Rotator(pitch=pitch, yaw=yaw, roll=0.0))
    return '(Seconds=%f,Rotation=(Pitch=%f,Yaw=%f,Roll=%f))' % (seconds, turn.pitch, turn.yaw, turn.roll)


def _cue(seconds, cue, on_floor):
    return '(Seconds=%f,Cue=(TagName="%s"),Bone="%s",Offset=(X=%f,Y=%f,Z=%f),bOnFloor=%s)' % ((seconds, cue, MOUTH[0]) + MOUTH[1] + (on_floor,))


def build(only=None):
    res = {'shakes': {name: build_shake(FOLDER, name, values) for name, values in SHAKES.items()}}
    bones = _Bones()
    takes = []
    for take in TAKES:
        if only and take not in only:
            sequence = EAL.load_asset(FOLDER + '/LS_Dragon_Intro_' + take)
        else:
            sequence, res[take] = _build_sequence(take, bones)
        skip = TAKES[take][1] or (0.0, 0.0)
        eyes = TAKES[take][3] if len(TAKES[take]) > 3 else None
        looks = ','.join(_eye_look(*look) for look in eyes['looks']) if eyes else ''
        # set_editor_property refuses the EditDefaultsOnly members of a struct.
        entry = unreal.BFBossIntroTake()
        entry.import_text('(Name="%s",Sequence="%s",AwakenSkipFromSeconds=%f,AwakenSkipToSeconds=%f,AwakenPlayRate=%f,EyeLooks=(%s),Cues=(%s))'
                          % ((take, sequence.get_path_name()) + skip + (eyes['rate'] if eyes else 1.0, looks, ','.join(_cue(*cue) for cue in eyes['cues']) if eyes else '')))
        takes.append(entry)

    settings = _data_asset(unreal.BFBossIntroSettings, D + '/Data', 'DA_Dragon_Intro')
    settings.set_editor_property('takes', takes)
    settings.set_editor_property('active_take', list(TAKES).index(ACTIVE_TAKE))
    for name, value in SETTINGS_VALUES.items():
        settings.set_editor_property(name, value)
    res['settings'] = [[take.export_text() for take in settings.get_editor_property('takes')], EAL.save_loaded_asset(settings, False)]

    combat = EAL.load_asset(D + '/Data/DA_Dragon_Combat')
    combat.set_editor_property('intro', settings)
    res['combat'] = [str(combat.get_editor_property('intro')), EAL.save_loaded_asset(combat, False)]
    return res

# Builds the dragon's intro (spec Q-008-intro-minimum): one level sequence per take in Content/_BossFight/Dragon/Intro/, and
# DA_Dragon_Intro, which DA_Dragon_Combat points at. TAKES below is the source of the shots.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> builds and saves every asset, returns what it set
# A rerun makes the sequences' bindings, tracks and marks again.
#
# A sequence holds spawned cameras, a camera cut track and the mark Wake, where the game wakes the dragon. It holds no fade and no
# dragon: UBFIntroSubsystem darkens the screen and wakes the dragon, which plays its own montage from the mark on.
# Points are in cm from the dragon's capsule centre: x ahead, y to its right, z up. The floor is at z -88. The sequence player is given the
# dragon as the origin of its transforms, so the same take works wherever the dragon stands.
# An aim is a point or a bone. A bone's place is read from the clip the dragon plays at that time (Stand before the mark, Equip after it)
# and baked into the camera's keys: both clips play without root motion or look-at while the intro runs. A camera is a point, or it rides
# with the right eye (_ride), so that the eye keeps its size while the head swings through 6 m in the first 1.6 s of Equip.
import math

import unreal

EAL = unreal.EditorAssetLibrary
D = '/Game/_BossFight/Dragon'
FOLDER = D + '/Intro'
CLIPS = '/Game/Fab/UltimateDragonBoss/Animations/AS_Dragon_'
WAKE = 'Wake'
FPS = 30

EYE = 'Eye_r'  # the left eye shows an orange gap when it is shut
HEAD = 'Head'



def _ride(side, ahead, height, distance):
    # From the right eye, on the level: side counts out of the head's right, ahead counts towards the nose. The height is absolute.
    return {'side': side, 'ahead': ahead, 'height': height, 'distance': distance}


# take: (Wake, awakening jump (from, to) or None, cuts). cut: (name, start, end, lens in mm, exposure bias, keys). key: (time, camera,
# aim). Times are seconds of the sequence. Between two keys the camera eases in and out.
TAKES = {
    'A': (3.0, None, [
        ('A1_Asleep', 0.0, 1.6, 24.0, 0.0, [(0.0, (3100, -1000, 130), (100, 120, 150)), (1.6, (2850, -900, 115), (100, 120, 150))]),
        ('A2_ShutFace', 1.6, 3.0, 35.0, -1.0, [(1.6, (1320, -300, -15), (600, 130, 100)), (3.0, (1240, -250, -15), (600, 130, 100))]),
        # The exposure is held down: the dark skin that fills the frame would else be lifted until the eye is as white as its lid.
        ('A3_Eye', 3.0, 4.6, 50.0, -1.2, [(3.0, _ride(0.95, 0.35, 15, 620), EYE), (4.6, _ride(0.9, 0.45, 20, 500), EYE)]),
        ('A4_Uncoil', 4.6, 8.4, 24.0, 0.0, [(4.6, (2300, 900, 20), HEAD), (8.4, (2350, 750, 10), HEAD)]),
        ('A5_Roar', 8.4, 11.0, 18.0, 0.0, [(8.4, (2700, -700, -30), (700, 0, 350)), (9.4, (2700, -700, -30), (0, 0, 900)),
                                           (11.0, (2850, -740, -30), (0, 0, 900))]),
    ]),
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
SETTINGS_VALUES = {'fade_seconds': 0.4, 'black_seconds': 0.5, 'max_black_seconds': 1.5, 'hide_player': True}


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
        # The last pose of Stand is the first pose of Equip, and Stand only breathes, so its last pose stands for the sleep.
        clip, time = (self.equip, montage_seconds) if montage_seconds >= 0.0 else (self.stand, self.stand.get_play_length())
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, time, self.options)
        point = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
        return self.to_capsule.transform_location(point)


def _montage_seconds(time, wake, skip):
    seconds = time - wake
    return seconds + skip[1] - skip[0] if skip and seconds >= skip[0] else seconds


def _look(camera, aim):
    away = aim - camera
    return (math.degrees(math.atan2(away.z, math.hypot(away.x, away.y))), math.degrees(math.atan2(away.y, away.x)))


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
    share = share * share * (3.0 - 2.0 * share)
    camera = unreal.MathLibrary.v_lerp(camera_of(first), camera_of(last), share)
    return camera, unreal.MathLibrary.v_lerp(aim_of(first), aim_of(last), share)


def _add_cut(sequence, cuts, cut, wake, skip, bones):
    name, start, end, lens, exposure, keys = cut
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
        camera, aim = _camera_at(keys, time, _montage_seconds(time, wake, skip), bones)
        pitch, yaw = _look(camera, aim)
        if old_yaw is not None:
            yaw = old_yaw + (yaw - old_yaw + 180.0) % 360.0 - 180.0
        old_yaw = yaw
        for channel, value in zip(channels, (camera.x, camera.y, camera.z, 0.0, pitch, yaw, 1.0, 1.0, 1.0)):
            channel.add_key(unreal.FrameNumber(frame), value)

    shot = cuts.add_section()
    shot.set_range(first, last)
    shot.set_camera_binding_id(sequence.get_binding_id(binding))
    return [name, first, last]


def _build_sequence(take, bones):
    wake, skip, cuts = TAKES[take]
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
    mark = unreal.MovieSceneMarkedFrame()
    mark.set_editor_property('label', WAKE)
    mark.set_editor_property('frame_number', unreal.FrameNumber(round(wake * ticks.numerator / ticks.denominator)))
    sequence.add_marked_frame(mark)
    track = sequence.add_track(unreal.MovieSceneCameraCutTrack)
    shots = [_add_cut(sequence, track, cut, wake, skip, bones) for cut in cuts]
    return sequence, {'shots': shots, 'saved': EAL.save_loaded_asset(sequence, False),
                      'marks': [(str(m.get_editor_property('label')), m.get_editor_property('frame_number').value) for m in sequence.get_marked_frames()]}


def build(only=None):
    res = {}
    bones = _Bones()
    takes = []
    for take in TAKES:
        if only and take not in only:
            sequence = EAL.load_asset(FOLDER + '/LS_Dragon_Intro_' + take)
        else:
            sequence, res[take] = _build_sequence(take, bones)
        skip = TAKES[take][1] or (0.0, 0.0)
        # set_editor_property refuses the EditDefaultsOnly members of a struct.
        entry = unreal.BFBossIntroTake()
        entry.import_text('(Name="%s",Sequence="%s",AwakenSkipFromSeconds=%f,AwakenSkipToSeconds=%f)' % ((take, sequence.get_path_name()) + skip))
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

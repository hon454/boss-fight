# Places BF Footstep notifies (UBFAnimNotify_Footstep) on the player's AS_Player_ clips at the frames where a foot touches down.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Footstep/generate_player_footsteps.py', encoding='utf-8').read())
#   result = generate_player_footsteps()
# duplicate_player_clips() calls it at its end, so a rerun of the clip duplication also places the footsteps again.
# The notifies live on one notify track per foot, FOOTSTEP_TRACKS. A run first removes every BF Footstep notify by its notify
# name and drops the tracks this leaves empty, then places them again. Running it twice gives the same notifies, and other
# notifies and sync markers stay as they are. Removing a whole track that held two notifies at the same time left one behind
# (5.9 preview), so removal goes by notify name.
# Contact: a frame where the ball bone is no higher than its clip minimum plus a band and its central-difference vertical speed
# is at most CONTACT_SPEED_CM_PER_FRAME, after the
# foot has been lifted. The band is the smaller of CONTACT_HEIGHT_CM and CONTACT_HEIGHT_RATIO of the clip's ball height range.
# Loop clips wrap around, so the lift before frame 0 counts. Strength comes from STRENGTH_RULES; in roll and backstep clips the
# first contact of each foot is the landing and is Heavy, and later contacts of that foot are Medium.
import unreal

CLIP_FOLDER = '/Game/_BossFight/Player/Animation'
FOOTSTEP_TRACKS = {'LEFT': 'Footstep_L', 'RIGHT': 'Footstep_R'}
CUE_TAG = 'GameplayCue.Player.Footstep'
FEET = (('ball_l', 'LEFT'), ('ball_r', 'RIGHT'))

CONTACT_HEIGHT_CM = 2.0
CONTACT_HEIGHT_RATIO = 0.25
CONTACT_SPEED_CM_PER_FRAME = 1.0
LIFT_RATIO = 2.0
MIN_LIFT_CM = 1.0

LANDING = 'Landing'
STRENGTH_RULES = [
    ('Walk_Loop_F', 'LIGHT', True), ('Walk_Loop_B', 'LIGHT', True), ('Walk_Loop_L', 'LIGHT', True), ('Walk_Loop_R', 'LIGHT', True),
    ('Jog_Loop_F', 'MEDIUM', True), ('Jog_Loop_B', 'MEDIUM', True), ('Jog_Loop_L', 'MEDIUM', True), ('Jog_Loop_R', 'MEDIUM', True),
    ('Run_01', 'HEAVY', True),
    ('Walk_Stop_F', 'LIGHT', False), ('Jog_Stop_F', 'MEDIUM', False), ('Run_Stop_01', 'HEAVY', False),
    ('Roll_F', LANDING, False), ('Roll_L', LANDING, False), ('Roll_R', LANDING, False), ('Roll_BL', LANDING, False), ('Roll_BR', LANDING, False),
    ('Dodge_03_B', LANDING, False),
    ('TurnInPlace_90_L', 'LIGHT', False), ('TurnInPlace_90_R', 'LIGHT', False), ('TurnInPlace_180_L', 'LIGHT', False), ('TurnInPlace_180_R', 'LIGHT', False),
    ('Attack_01', 'MEDIUM', False), ('Attack_02', 'MEDIUM', False), ('Attack_03', 'MEDIUM', False),
]


def clip_path(clip):
    return '%s/AS_Player_%s' % (CLIP_FOLDER, clip)


def ball_heights(sequence, frames):
    options = unreal.AnimPoseEvaluationOptions()
    heights = {bone: [] for bone, _ in FEET}
    for frame in range(frames + 1):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(sequence, frame, options)
        for bone in heights:
            heights[bone].append(unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation.z)
    return heights


def vertical_speed(heights, frame, loop):
    # Central difference in cm per frame. Loop clips wrap (the last frame equals frame 0); other clips use a one-sided
    # difference at their ends.
    last = len(heights) - 1
    if loop:
        return (heights[(frame + 1) % last] - heights[(frame - 1) % last]) / 2.0
    if frame == 0:
        return heights[1] - heights[0]
    if frame == last:
        return heights[last] - heights[last - 1]
    return (heights[frame + 1] - heights[frame - 1]) / 2.0


def contact_frames(heights, loop):
    last = len(heights) - 1
    low = min(heights)
    band = low + min(CONTACT_HEIGHT_CM, CONTACT_HEIGHT_RATIO * (max(heights) - low))
    lift = low + max(MIN_LIFT_CM, LIFT_RATIO * (band - low))
    planted = [heights[f] <= band and abs(vertical_speed(heights, f, loop)) <= CONTACT_SPEED_CM_PER_FRAME for f in range(last + 1)]
    lifted = [heights[f] > lift for f in range(last + 1)]
    frames = []
    raised = False
    for step in range(-last if loop else 0, last if loop else last + 1):
        frame = step % last if loop else step
        if lifted[frame]:
            raised = True
        if planted[frame] and raised:
            raised = False
            if step >= 0:
                frames.append(frame)
    return frames


def strengths(contacts, rule):
    if rule != LANDING:
        return [rule] * len(contacts)
    landed = set()
    levels = []
    for _, bone, _ in contacts:
        levels.append('MEDIUM' if bone in landed else 'HEAVY')
        landed.add(bone)
    return levels


def _footstep_events(sequence):
    return [event for event in unreal.AnimationLibrary.get_animation_notify_events(sequence)
            if isinstance(event.get_editor_property('notify'), unreal.BFAnimNotify_Footstep)]


def remove_footsteps(sequence):
    library = unreal.AnimationLibrary
    tracks = [str(track) for track in library.get_animation_notify_track_names(sequence)]
    used = [track for track in tracks if any(isinstance(event.get_editor_property('notify'), unreal.BFAnimNotify_Footstep)
                                             for event in library.get_animation_notify_events_for_track(sequence, track))]
    names = sorted({str(event.get_editor_property('notify_name')) for event in _footstep_events(sequence)})
    for name in names:
        library.remove_animation_notify_events_by_name(sequence, name)
    if _footstep_events(sequence):
        raise RuntimeError('could not remove the footstep notifies of ' + sequence.get_path_name())
    for track in used:
        if len(library.get_animation_notify_track_names(sequence)) > 1 and not library.get_animation_notify_events_for_track(sequence, track):
            library.remove_animation_notify_track(sequence, track)
    return {'names': names, 'tracks': used}


def _cue_tag():
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="%s")' % CUE_TAG)
    return tag


def place_footsteps(clip, rule, loop):
    library = unreal.AnimationLibrary
    sequence = unreal.load_asset(clip_path(clip))
    if not sequence:
        raise RuntimeError('missing ' + clip_path(clip))
    frames = library.get_num_frames(sequence)
    frame_seconds = sequence.get_play_length() / frames
    heights = ball_heights(sequence, frames)
    contacts = sorted((frame, bone, foot) for bone, foot in FEET for frame in contact_frames(heights[bone], loop))
    levels = strengths(contacts, rule)

    removed = remove_footsteps(sequence)
    tag = _cue_tag()
    placed = []
    for (frame, bone, foot), level in zip(contacts, levels):
        track = FOOTSTEP_TRACKS[foot]
        if not library.is_valid_anim_notify_track_name(sequence, track):
            library.add_animation_notify_track(sequence, track)
        notify = library.add_animation_notify_event(sequence, track, frame * frame_seconds, unreal.BFAnimNotify_Footstep)
        notify.set_editor_property('foot', getattr(unreal.BFFoot, foot))
        notify.set_editor_property('trace_bone', bone)
        notify.set_editor_property('strength', getattr(unreal.BFFootstepStrength, level))
        notify.set_editor_property('cue_tag', tag)
        placed.append({'frame': frame, 'foot': foot, 'bone': bone, 'strength': level})
    unreal.EditorAssetLibrary.save_loaded_asset(sequence, False)
    return {'frames': frames, 'loop': loop, 'removed': removed, 'footsteps': placed}


def generate_player_footsteps():
    return {clip: place_footsteps(clip, rule, loop) for clip, rule, loop in STRENGTH_RULES}


def read_player_footsteps():
    library = unreal.AnimationLibrary
    result = {}
    for clip, _, _ in STRENGTH_RULES:
        sequence = unreal.load_asset(clip_path(clip))
        frame_seconds = sequence.get_play_length() / library.get_num_frames(sequence)
        steps = []
        for event in _footstep_events(sequence):
            notify = event.get_editor_property('notify')
            steps.append({'frame': round(library.get_anim_notify_event_trigger_time(event) / frame_seconds, 3),
                          'foot': str(notify.get_editor_property('foot')), 'bone': str(notify.get_editor_property('trace_bone')),
                          'strength': str(notify.get_editor_property('strength')), 'cue': notify.get_editor_property('cue_tag').export_text()})
        result[clip] = sorted(steps, key=lambda step: (step['frame'], step['bone']))
    return result

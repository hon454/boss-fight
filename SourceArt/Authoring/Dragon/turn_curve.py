# When a dragon attack turns toward the player during its wind-up (spec Q-102): the shares of TrackingRate over the montage. The turn gathers
# where a forepaw swings through the air, and the dragon hardly turns while its paws stand. The times are read from the clips, so a new clip
# needs only a new run of the function that builds its attack.
import itertools, unreal

FOREPAWS = ('MetaCarpals_l', 'MetaCarpals_r')
STEP = 1 / 60.0
# A swing is a stretch in which a forepaw goes faster than MOVING_SPEED (cm/s) and, for SWING_FRAMES of it or more, faster than SWING_SPEED. The
# frames leave out the raised paws of the rearing dragon that sway as it breathes in (1,380 cm/s for one or two frames). MOVING_SPEED keeps
# the slams turning while the raised paw still comes over: a turn that ended with the rise let a sprinting player out of the strike.
# The left claw swipe turns almost evenly by this rule, and that is right: a forepaw is in the air for nearly all of its wind-up. The right paw
# steps 5 m across (0.08-0.53 s, 70 cm up), and the striking left paw leaves the ground as it lands (0.57 s).
SWING_SPEED = 1300.0
SWING_FRAMES = 3
MOVING_SPEED = 600.0
# The turn begins this long before a swing and goes on this long after it, and takes RAMP seconds to rise and to fall.
SWING_MARGIN = 0.05
RAMP = 0.12
# The share while no forepaw swings.
PLANTED_SHARE = 0.25

def paw_tracks(montage):
    """[(montage time, {paw: place})] for each clip of the montage. The places hold the clip's own root motion."""
    ext, options = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions()
    track = montage.get_editor_property('slot_anim_tracks')[0].get_editor_property('anim_track')
    out = []
    for segment in track.get_editor_property('anim_segments'):
        clip, at, start, end, rate = (segment.get_editor_property(k) for k in ('anim_reference', 'start_pos', 'anim_start_time', 'anim_end_time', 'anim_play_rate'))
        rows = []
        for i in range(int((end - start) / rate / STEP + 1e-3) + 1):
            pose = ext.get_anim_pose_at_time(clip, min(start + i * STEP * rate, end), options)
            rows.append((at + i * STEP, {paw: ext.get_bone_pose(pose, paw, unreal.AnimPoseSpaces.WORLD).translation for paw in FOREPAWS}))
        out.append(rows)
    return out

def swings(montage):
    """[(start, end)] in montage seconds, in order, without the margin."""
    tracks = paw_tracks(montage)
    found = []
    for paw in FOREPAWS:
        for rows in tracks:
            steps = [(b[1][paw] - a[1][paw]).length() / STEP for a, b in zip(rows, rows[1:])]
            speeds = [sum(near) / len(near) for near in (steps[max(i - 2, 0):i + 3] for i in range(len(steps)))]
            for moving, group in itertools.groupby(range(len(speeds)), lambda i: speeds[i] > MOVING_SPEED):
                stretch = list(group)
                runs = [len(list(run)) for fast, run in itertools.groupby(stretch, lambda i: speeds[i] > SWING_SPEED) if fast]
                if moving and max(runs, default=0) >= SWING_FRAMES:
                    found.append((rows[stretch[0]][0], rows[stretch[-1] + 1][0]))
    return sorted(found)

def spans(montage, start, lock):
    """The stretches between start and lock in which the turn gathers: the swings with their margins, joined where less than a ramp parts them."""
    out = []
    for a, b in swings(montage):
        a, b = max(a - SWING_MARGIN, start), min(b + SWING_MARGIN, lock)
        if out and a - out[-1][1] < RAMP:
            out[-1][1] = max(out[-1][1], b)
        else:
            out.append([a, b])
    return [(a, b) for a, b in out if b - a >= 2 * RAMP]

def facing_lock(montage, lead):
    kinds = (unreal.load_class(None, '/Script/BossFight.BFAnimNotifyState_HitWindow'), unreal.BFAnimNotifyState_BossProjectile.static_class())
    events = [e for e in unreal.AnimationLibrary.get_animation_notify_events(montage)
              if e.get_editor_property('notify_state_class') and e.get_editor_property('notify_state_class').get_class() in kinds]
    return max(min(unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e) for e in events) - lead, 0.0)

def turn_curve(attack):
    """(the curve for TrackingCurve, its spans). Read after the attack has its montage, TrackingStart and FacingLockLead."""
    montage, start = attack.get_editor_property('montage'), attack.get_editor_property('tracking_start')
    lock = facing_lock(montage, attack.get_editor_property('facing_lock_lead'))
    gathered = spans(montage, start, lock)
    curve = unreal.RuntimeFloatCurve()
    if not gathered:
        return curve, gathered
    # A smooth ramp has half of its length under it. The swing's share makes the mean 1.
    area = sum(b - a - RAMP for a, b in gathered)
    swing = (lock - start - PLANTED_SHARE * (lock - start - area)) / area
    keys = [(start, PLANTED_SHARE)]
    for a, b in gathered:
        keys += [(a, PLANTED_SHARE), (a + RAMP, swing), (b - RAMP, swing), (b, PLANTED_SHARE)]
    keys.append((lock, PLANTED_SHARE))
    keys = [k for i, k in enumerate(keys) if i == 0 or k[0] - keys[i - 1][0] > 1e-3]
    curve.import_text('(EditorCurveData=(Keys=(%s)))' % ','.join(
        '(InterpMode=RCIM_Cubic,TangentMode=RCTM_User,Time=%f,Value=%f,ArriveTangent=0.0,LeaveTangent=0.0)' % k for k in keys))
    return curve, gathered

def set_turn_curve(attack):
    curve, gathered = turn_curve(attack)
    attack.set_editor_property('tracking_curve', curve)
    return [[round(a, 3), round(b, 3)] for a, b in gathered]

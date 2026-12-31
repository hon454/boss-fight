# Key file for the motion between chained Flask drinks (Q-080), in the ADR 0014 style: build_player_flask.py (_build_chain_clip)
# reads these curves and computes every key of AS_Player_Potion_Chain_01. No key is set by hand.
#
# Why a clip of its own: the chain used to cut from the stow (hand going down at 420 cm/s at 1.75 s) to the draw (hand going up at
# 250 cm/s at 0.60 s). Inertialization drops the speed that runs past the target, so the hand turned around in one frame.
# Here one loop of CYCLE_END - CYCLE_START seconds is a closed curve: the pose and the speed at 1.75 s are the pose and the speed at
# 0.60 s, so the rewind has nothing to blend.
#
# The user chose this motion (2026-12-25): the bottle stays near the mouth and the head does the gulp.
#
# The clip has the montage's times. Each channel is a periodic cubic spline through its keys (time, value).
#   lower    cm: how far the hand has gone down the clip's own way from the mouth (PATH_START to PATH_END of AS_Player_Potion_01).
#            0 is the drinking pose. The other channels are added to the pose it reads. The chest and the head move the hand too,
#            so it travels about 24 cm in the clip while 'lower' stays under 8.
#   tilt     degrees: the bottle about its mouth. + pours more
#   head     degrees: neck and head pitch, + looks up
#   chest    degrees: upper spine pitch, + arches back
#   shoulder degrees: both clavicles up
#   elbow    degrees: the right elbow about the line from the shoulder to the hand, + out and up
#   away     cm: the mouth of the bottle, straight forward from the face. 0 is where the drink clip holds it. Between the gulps the head bows while the
#            bottle stays tipped, so its upper edge would come close to the visor: this keeps the gap of the drink clip.
#
# The bottle stays tipped mouth down (6 degrees or more) over the whole loop: 'tilt' makes up for the head, which bows between the gulps.
#
# JOIN and LEAVE are the montage's FlaskChainMotionJoin and FlaskChainMotionLeave times: the upper body changes over from and to the
# drink clip there. The hand turns around at the mouth then (it stands still), so the change starts from rest.

CYCLE_START = 0.60
CYCLE_END = 1.75
PATH_START = 1.60
PATH_END = 1.85
# At the mouth the bottle stays where the drink clip holds it on the visor (grip_keys.py). That fades out over
# CONTACT_FADE_CM of 'lower'.
CONTACT_FADE_CM = 14.0
# After CYCLE_END the clip only plays while a cancel blends out. The pose eases to the locomotion Idle pose.
RELAX_SECONDS = 0.5

HEAD_BONES = [('neck_01', 0.3), ('neck_02', 0.3), ('head', 0.4)]
CHEST_BONES = [('spine_03', 0.3), ('spine_04', 0.3), ('spine_05', 0.4)]

JOIN = 1.20
LEAVE = 1.20
CURVES = {
    'lower': [(0.66, 7.0), (0.86, 2.0), (1.0, 0.0), (1.18, 0.0), (1.34, 0.0), (1.50, 3.0)],
    'tilt': [(0.66, 5.0), (0.90, 5.0), (1.05, 9.0), (1.25, 14.0), (1.42, 5.0), (1.55, 4.0)],
    'head': [(0.68, -16.0), (0.86, -4.0), (1.04, 10.0), (1.26, 14.0), (1.42, 2.0), (1.55, -10.0)],
    'chest': [(0.70, -7.0), (1.0, 2.0), (1.28, 5.0), (1.50, -2.0)],
    'shoulder': [(0.68, 7.0), (0.88, 0.0), (1.10, 0.0), (1.30, 1.0), (1.52, 3.0)],
    'elbow': [(0.68, 0.0), (1.20, 8.0)],
    'away': [(0.66, 2.3), (0.82, 1.1), (0.98, 0.1), (1.18, 0.0), (1.36, 0.1), (1.50, 0.9), (1.62, 1.8)],
}

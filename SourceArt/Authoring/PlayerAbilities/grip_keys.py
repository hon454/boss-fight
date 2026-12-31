# Key file for the right hand around the Flask bottle (Q-154), in the ADR 0014 style: build_player_flask.py (_fit_bottle) reads it and computes
# the keys of the right arm, hand and fingers of AS_Player_Potion_01. No key is set by hand. The numbers belong to SM_Player_Flask and
# the flask_r socket (FLASK_SOCKET in build_player_flask_bottle.py): the user wanted the bottle of the picture at its own size, and the hand fitted to it.
#
# How they were found: a least squares fit on the skinned hand of SK_DarkKnight against the surface of the bottle, for the joints of the
# fingers and the place of the bottle in the hand together (every finger and the palm touch, none goes in), and then for the bottle against the helmet
# (BOTTLE_TURN: the rim lies flat on the ridge of the visor over the mouth, close to how the clip turned it). That covered the face from the chin to the nose
# like a lid, so the user asked for a gap and then for the wrist to turn outwards: the lower edge of the rim comes to the lower lip, as one drinks.

# Local rotations (x, y, z, w) of the finger joints around the bottle.
FINGERS = {
    'thumb_01_r': (0.564305, -0.495288, 0.353149, -0.558154),
    'thumb_02_r': (0.001894, 0.009724, -0.191188, 0.981503),
    'thumb_03_r': (0.000000, 0.000000, -0.145113, 0.989415),
    'index_01_r': (0.005860, 0.003635, -0.284793, 0.958564),
    'index_02_r': (0.004128, -0.007295, -0.183265, 0.983028),
    'index_03_r': (0.002849, -0.009154, -0.182737, 0.983115),
    'middle_01_r': (0.003299, 0.003754, -0.404500, 0.914524),
    'middle_02_r': (-0.000289, 0.001979, -0.066183, 0.997805),
    'middle_03_r': (0.006616, 0.001518, -0.152189, 0.988328),
    'ring_01_r': (-0.006744, 0.023018, -0.449358, 0.893030),
    'ring_02_r': (-0.009112, 0.009736, -0.047193, 0.998797),
    'ring_03_r': (-0.013237, 0.009290, -0.131430, 0.991194),
    'pinky_01_r': (-0.046330, 0.023214, -0.295421, 0.953961),
    'pinky_02_r': (-0.016450, 0.003587, -0.034996, 0.999246),
    'pinky_03_r': (-0.022865, 0.002462, -0.103128, 0.994402),
}
# The fingers open behind the hip before the bottle shows (0.27 s) and close after it is gone (2.15 s).
# Each key is (time, value, ease into this key), as in stow_keys.py.
FINGER_WEIGHT = [
    (0.05, 0.0, 'linear'),
    (0.27, 1.0, 'smooth'),
    (2.13, 1.0, 'linear'),
    (2.35, 0.0, 'smooth'),
]

# The drink. Lengths are in cm in the head bone: x is up along the face, y is forward, z is to the side. The numbers to change by hand are the first three.
# Rebuild both clips with build_player_flask.py after a change, and check them with measure_player_flask_fit.py.
# MOUTH_UP: degrees the bottle is turned mouth up from how it lies straight on the visor (0). The wrist makes this turn. More drinks flatter.
MOUTH_UP = 15.0
# LOWER_EDGE: the height of the lower edge of the rim, where the drink runs out. The lower lip is at about 1.2, the lips meet at 2, the chin ends at
# -2 and the nose at 6.
LOWER_EDGE = 1.2
# RIM_GAP: how far the rim stays in front of the helmet, close to the nearest distance between the two.
RIM_GAP = 2.0
# The place of the helmet for these: the lower edge touches the visor at HELMET_FRONT, with the middle of the rim at RIM_SIDE. HELMET_FRONT belongs to
# MOUTH_UP and LOWER_EDGE, so RIM_GAP and the measured distance part when those two change a lot.
HELMET_FRONT = 10.6
RIM_SIDE = 0.343
# The middle of the rim, above the socket, and its radius.
RIM_Z = 12.4
RIM_RADIUS = 3.2
# The turn of the bottle against the head from how the clip holds it, to lie straight on the visor.
BOTTLE_TURN = (0.100507, 0.002688, -0.042207, 0.994037)
# The arm goes to the mouth and leaves it inside the clip's own fast moves up and down. 1.60 s is the pose the chained drink starts from.
REACH_WEIGHT = [
    (0.45, 0.0, 'linear'),
    (0.85, 1.0, 'smooth'),
    (1.61, 1.0, 'linear'),
    (1.90, 0.0, 'smooth'),
]

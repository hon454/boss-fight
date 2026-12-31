# Key file for the Flask stow path, in the ADR 0014 style:
# build_player_flask.py (_bake_stow) reads these curves and computes the right-arm keys of AS_Player_Potion_01. No key is set by hand.
#
# Pass 2 (user 2026-12-10): the stow should feel like the draw played backwards without being a plain reverse, and the hand
# should go back to where it drew the bottle (behind the right hip). The hand follows the draw's path relative to HIP_BONE
# backwards, on its own speed curve (quick off the mouth, settling at the hip), and lands on the draw's spot at the sword
# reveal (2.15 s). Two-bone IK places it; the hand turns in component space. Bones outside the arm and every frame before
# START_SECONDS keep the clip keys, so the draw and the drink are untouched. The chain opens at 1.75 s, inside the stow, and goes back
# to 0.60 s in the draw (build_player_flask.py CHAIN_OPEN_SECONDS, Q-076).
#
# Pass 3 (user 2026-12-10): with only the arm reversed, the arm reached behind the hip while the chest stayed turned away (spine_05
# 37 ~ 40 degrees off the reversed draw at 1.95 ~ 2.15 s, the right shoulder 6 ~ 8 cm), so the arm read as bent back. The draw
# turns the chest about 40 degrees and the right clavicle 52 degrees toward the hip. Now the whole upper body (CHAIN_ROOT spine_01,
# the upper body layer's root) follows the draw backwards, and after the sword reveal it goes on to the draw's first frame,
# so the sword hand comes back from the hip the way it left at the start.
#
# Times are clip seconds (the montage plays the clip at rate 1). Each key is (time, value, ease into this key):
# 'linear', 'smooth' (rest at both ends), 'in', 'out', 'lead' (rate 1 + LEAD at the start falling to 1 - LEAD at the end).

CHAIN_ROOT = 'spine_01'
IK_UPPER = 'upperarm_r'
IK_LOWER = 'lowerarm_r'
IK_HAND = 'hand_r'
HIP_BONE = 'thigh_r'
START_SECONDS = 1.65

# The draw's own path is slow at both ends (leaving the hip, reaching the mouth). Played back on a 'lead' curve the hand
# leaves the mouth quickly (peak 479 cm/s at 1.78 s offline, the draw peaks at 518) and settles into the hip until about
# 2.05 s. A plain reverse (linear) peaks late (1.95 s); 'smooth' crams the travel into 1.75 ~ 2.05 s at 638 cm/s.
LEAD = 0.5

# Stow time -> draw time. 2.15 s lands on 0.27 s, the frame the bottle appeared behind the hip, at rest.
# After it the pose holds (pass 4) and SETTLE_WEIGHT takes it to the neutral pose.
TIME_REMAP = [
    (1.65, 0.75, 'linear'),
    (2.15, 0.27, 'lead'),
    (2.50, 0.27, 'linear'),
]

# Pass 4 (user 2026-12-10): after the reveal pass 3 retraced the draw's first 0.27 s, a 50 cm swing in 0.1 s (peak 519 cm/s), and
# ended on the draw's first frame, which is not the locomotion pose: in PIE the hand landed 32 cm across the body and the blend
# out pulled it back, so the sword arm flicked forward and came back. Now the reversed draw holds its 0.27 s pose after
# SETTLE_SECONDS and the upper body eases from there into the locomotion Idle pose by the clip end, on a curve that starts from
# rest, peaks early and slows into the end ('settle'), so the blend out has nothing left to move when standing.
NEUTRAL_CLIP = '/Game/_BossFight/Player/Animation/AS_Player_Idle'
NEUTRAL_FRAME = 0
SETTLE_SECONDS = 2.15
SETTLE_WEIGHT = [
    (2.15, 0.0, 'linear'),
    (2.50, 1.0, 'settle'),
]

# The drink leaves the hand away from the draw's 0.75 s spot; this offset fades so the path joins the reversed draw.
START_OFFSET_WEIGHT = [
    (1.65, 1.0, 'linear'),
    (1.95, 0.0, 'smooth'),
]

# Extra hand offset (cm, component space: x = left, y = forward, z = up) at the landing, faded in and out.
LANDING_OFFSET = (0.0, 0.0, 0.0)
LANDING_WEIGHT = [
    (1.65, 0.0, 'linear'),
    (2.15, 1.0, 'smooth'),
    (2.50, 1.0, 'linear'),
]

# Hand orientation: drink -> draw, in component space.
HAND_ROTATION_WEIGHT = [
    (1.65, 0.0, 'linear'),
    (1.95, 1.0, 'smooth'),
    (2.50, 1.0, 'linear'),
]

# Local rotations of every upper body bone under CHAIN_ROOT (spine, neck, clavicles, both arms, fingers, weapon_r) and the
# elbow pole: clip -> reversed draw.
LIMB_WEIGHT = [
    (1.65, 0.0, 'linear'),
    (1.90, 1.0, 'smooth'),
    (2.50, 1.0, 'linear'),
]

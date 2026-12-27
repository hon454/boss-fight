# How large the fire of every breath is, next to its first version (spec Q-099: 1, 1.5 and 2 were filmed, and 2 is the size in the game).
# build_dragon_throat_flame_fx.py scales the flames by it and build_dragon_patterns_phase1.py the hit spheres. After a change run build() of the
# first for its four flames, then breath(), flame_sweep() and back_jump_breath() of the second.
# flame_sweep() makes the montage new: run mouths(['AM_Dragon_FlameSweep']) of build_dragon_sounds.py after it.
BREATH_SCALE = 2.0

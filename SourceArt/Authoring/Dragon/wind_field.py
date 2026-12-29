# The dragon's wind as the materials and the particles read it (spec Q-117). build_dragon_wind.py makes the collection, UBFBossWindComponent writes it.
# Source/BossFight/Boss/BFBossWindRules.cpp holds the same sum for the game. Change both.
FOLDER = '/Game/_BossFight/Dragon/FX/Wind'
COLLECTION = FOLDER + '/MPC_DragonWind'
GUSTS = 4
# GustNPlace: origin in cm, age in s. GustNBlow: the forward share as a vector, the speed of the air in cm/s with the strength in it, the reach in cm.
# Wave: speed of the front in cm/s, seconds of the rise, seconds of the fall, strength.
PLACES = ['Gust%dPlace' % index for index in range(GUSTS)]
BLOWS = ['Gust%dBlow' % index for index in range(GUSTS)]
WAVE = 'Wave'
PARAMETERS = {**{name: (0.0, 0.0, 0.0, 0.0) for name in PLACES + BLOWS}, WAVE: (1.0, 1.0, 1.0, 0.0)}

_WAY = 'max(length({P} - {G}.xyz), 1)'
_SECONDS = '({G}.w - %s / {W}.x)' % _WAY
_NEAR = 'saturate(1 - %s / max({B}.w, 1))' % _WAY


def _smooth(part):
    """smoothstep() written out: the particles on the CPU do not have it."""
    return '(%s * %s * (3 - 2 * %s))' % (part, part, part)


_PULSE = '(%s * (1 - %s))' % (_smooth('saturate(%s / {W}.y)' % _SECONDS), _smooth('saturate((%s - {W}.y) / {W}.z)' % _SECONDS))
# HLSL of the velocity of the air in one gust, a float2 in cm/s. P: place in the world in cm, G: GustNPlace, B: GustNBlow, W: Wave.
GUST = '((({P} - {G}.xyz).xy / %s * (1 - length({B}.xy)) + {B}.xy) * {B}.z * %s * %s * %s)' % (_WAY, _NEAR, _NEAR, _PULSE)


def wind(place, prefix=''):
    """HLSL of the velocity of the air at a place, a float2 in cm/s. prefix: what stands before the names of the parameters."""
    return '(%s)' % ' + '.join(GUST.format(P=place, G=prefix + at, B=prefix + blow, W=prefix + WAVE) for at, blow in zip(PLACES, BLOWS))

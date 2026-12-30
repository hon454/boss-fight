# Builds the dragon's flames that start deep in the throat, from copies of NS_DragonFlame_Fire01 (Fab):
#   NS_Dragon_SweepFlame, FlameSweep (spec Q-037). The user drew it on 2026-12-23: bright fire from deep in the throat, narrow there,
#     widening to 14 degrees in side view.
#   NS_Dragon_LineFlame, LineBreath (spec Q-051).
#   NS_Dragon_BackJumpFlame, BackJumpBreath (spec Q-040). One of the seven lines of its fan. It arrives with the hit spheres.
#   NS_Dragon_RushFlame, RushCombo (spec Q-042). A puff that starts the attack and hits nobody. It stops close in front of the mouth.
# Run in the editor through the MCP's execute_python, which provides call_tool:
#     exec(open(<this file>).read()); await build(call_tool, 'NS_Dragon_LineFlame')
# A copy is made once, because its GameplayCue points at it. Every run writes all the values below again. A flame takes about five minutes.
# After a flame is made from the Fab one, run build_dragon_wind.py too: the embers get their push from the wind there (spec Q-117), not here.
#
# The sizes below are the first version's. BREATH_SCALE (breath_scale.py, spec Q-099) makes the fire larger once it has left the mouth: the
# sprites grow, and their speed across the breath grows with them, so the flame opens wider and stays as dense. In the mouth it keeps the first
# size, because the head and the jaw have room for no more. The scale does not change the number of particles. FlameSweep's fire on the
# ground ('floor') and the fire that flies on to the end of its hits ('far') are emitters of their own on top of the flame.
# Fire that meets the ground runs out sideways. All of it goes thin in front of the camera, so that a player in the fire is seen (see MATERIALS).
#
# The Fab flame cannot start in a mouth. Three things in it hide or bend its first metres. Each was put back alone and filmed (2026-12-23):
#   - The GPU particles die where the camera cannot see them. The cheek hides them at birth, and only scraps of the flame are left.
#   - From 0.025 s on the particles collide, the sprites with the dragon's bodies and the GPU ones with the scene depth. Smoke and fire
#     stick to the cheek and the neck.
#   - Its opacity rises from 0 at birth to 1 at a third of its life, which is over 15 m from the mouth. The start is pale.
#
# Ground_Burn, the soot the fire leaves where it hits, is the emitter that dropped black scraps after a breath (spec Q-079; turned off alone,
# the scraps were gone). It drew masked sprites up to 37 cm above the floor or on a body and let them sink for two seconds. Here it draws
# decals where the fire hit a level floor, and nothing where it hit a body.

import asyncio
import importlib
import json
import math
import sys

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import breath_scale
importlib.reload(breath_scale)
# The emitters that are built new use the helpers of the fireball's script.
FIREBALL = {'unreal': unreal}
exec(open(HERE + '/build_dragon_fireball_fx.py', encoding='utf-8').read(), FIREBALL)

SYSTEM_DIR = '/Game/_BossFight/Dragon/FX'
SOURCE = '/Game/_ThirdParty/DragonAndFlameFX/FX/DragonFlame/NS_DragonFlame_Fire01'
T = 'NiagaraToolsets.NiagaraToolset_System.'

FLAMES = ('Main_Flame', 'Main_Flame_Volume')
# Module names differ between the emitters.
COLLISION = {'Main_Flame': 'Collision001', 'Main_Flame_Volume': 'Collision001', 'Smoke': 'Collision001', 'Heat_Haze': 'Collision', 'Ember': 'Collision'}
GPU = ('Main_Flame_Volume', 'Smoke', 'Heat_Haze', 'Ember')

# Seconds. Particles leave at 37 to 60 m/s, so the slowest is then about 3.7 m from the throat, and 2.7 m for BackJumpBreath. The teeth are
# 2 m from it.
COLLISION_START = 0.1
# The flame's lights take the particles' colour and opacity and cast no shadow. At full strength the opaque start paints the outside of
# the head red through the skin.
LIGHT_SCALE = 0.015
# The Fab flame gives every particle of Main_Flame and Ground_fire a light of its own. BackJumpFlame plays seven times at once and had up to 2700
# lights, and each is a draw call of its own or more: the render thread took 25 ms and the breath ran at 35 fps (spec Q-078). 'lights' of a
# shape thins them out, for each emitter:
#   every is how many particles share one light, a power of 2. The light is wide times as large. In a cloud of particles the light that falls on a
#   place is the number of lights times radius^3 times strength, so with wide^3 = every the scene is as bright at the same strength.
#   near is the age, s, up to which every particle keeps its light. Larger lights at the mouth paint the smoke there red.
#   air is whether the lights light the smoke. Fewer and larger ones make red clouds of it.
#   In the Fab flame the lights of Ground_fire light the smoke too. Here they do not: each such light is one more pass for every part of the volume
#   that it reaches, and the user approved the breaths without it on 2026-12-29 (spec Q-149).
# The light of the fire on the ground and on the knight (spec Q-109), lights of its own next to the ones above. They cast no shadow, so they
# must not reach the head: a light that is lit is smaller than its way to the throat, less GLOW_CLEAR.
# GLOW_RADIUS is the largest radius, cm. 800 is the variant with a small pool of light. Nothing else changes with it: a smaller light is
# brighter by GLOW_EVENS, so the ground at the fire is as bright. GLOW_BRIGHT is the strength at GLOW_FULL.
GLOW_RADIUS, GLOW_FULL, GLOW_EVENS = 2000.0, 2000.0, 1.25
GLOW_BRIGHT, GLOW_EXPONENT, GLOW_SPECULAR = 4.5, 2.0, 0.3
# Seconds a light takes to its full strength.
GLOW_RISES, GLOW_CLEAR = 0.08, 150.0
GLOW_COLOR = (1.0, 0.36, 0.07)
# Per flame and emitter. every: one particle in so many carries a light, a power of 2, because the particle scripts have no integer division.
# BackJumpFlame plays seven times at once. from: cm from the throat where the light begins and where it is at full strength. dies: seconds of
# age where it begins to fade and where it is gone, well before the particle is: the ground goes dark with the fire, not after it. lift: cm the
# light is above its particle. RushFlame starts high over the ground, so its light hangs below it. bright multiplies GLOW_BRIGHT.
MAIN_GLOW = {'every': 8, 'from': (300.0, 900.0), 'dies': (0.45, 0.8), 'lift': 250.0, 'bright': 1.0}
GLOW = {
    'NS_Dragon_SweepFlame': {'Main_Flame': dict(MAIN_GLOW, bright=0.8), 'Far': dict(MAIN_GLOW, every=64, dies=(0.35, 0.6), bright=0.8)},
    'NS_Dragon_LineFlame': {'Main_Flame': MAIN_GLOW},
    'NS_Dragon_BackJumpFlame': {'Main_Flame': dict(MAIN_GLOW, every=64, dies=(0.7, 1.2), bright=1.8)},
    'NS_Dragon_RushFlame': {'Main_Flame': dict(MAIN_GLOW, lift=-300.0, bright=2.0)},
}
# Keys are (share of the particle's life, value). A particle travels about 60 m in one life.
FLAME_ALPHA = [(0.0, 1.0), (0.344, 1.0), (1.0, 0.0)]
# Per flame: the cone the particles leave in, degrees, and the size of the fire sprites. The Fab flame has 15 and (0, 0.2), (0.6, 1).
# flight replaces the Fab flame's speeds (2500 to 4000) and drags, 1/s (0.2 to 1), and multiplies its lifetimes. The effect flies at the
# speed times its Velocity parameter, 1.5, in cm/s.
# The mouth of BackJumpBreath rises while it breathes. Fire under way keeps the direction it left in, so it hangs below the mouth's axis, and
# more so the slower it is. The range of speeds fills the outer side of the bend. The spheres fly at 30 m/s. With these speeds the hit
# comes about 0.08 s after the fire touches the player at 3, 6 and 9.5 m. Faster fire comes too early, and slower or longer fire hides the head
# for more than 0.5 s (PIE, Q-099). A changed speed or lifetime shows only in an editor that loaded the saved system.
# mouth is the share of the life up to which the fire is still in the mouth: its size there does not grow with the scale. From leaves,
# in seconds, the fire opens.
# bend turns the flame down to the ground once it is out of the mouth: from and over are seconds of a particle's age, down the degrees below
# level that it ends at. FlameSweep's flame is almost level and leaves 2.5 m above the ground, 10 m in front of the body, so without the bend it
# met the ground far away. collide replaces COLLISION_START for the fire sprites: they come down sooner than they did.
# floor is that flame's fire on the ground. All of it is born in front of the mouth, where the flame is, so the fire is one piece from the
# mouth to the ground and nothing burns under the neck and the chest (the user's choice of 2026-12-27, "A", Q-099).
#   rate is per second, from and ends are when the first and the last of it is born. Lengths are in cm, along the flame from the throat.
#   near is where it starts, reach how much farther it gets, flies the flame's speed: fire that is born 10 m away belongs to the flame that left
#   the mouth 0.23 s ago, and the head has turned since. Its place and its way are turned back by that angle. root is how far the mouth is from
#   the dragon's root, which it turns round. lead is (seconds, cm): the fire next to the mouth is born where the head will be so much later, and
#   that lead is gone after so many cm. Without it the hits came 0.1 to 0.3 s before the fire 10 to 12 m from the root (PIE, Q-099).
#   wide is half the width at the mouth and its growth per cm. fall is where it leaves the mouth's height, where it is on the ground, and how
#   far down that is. speed is how fast it runs on along the ground, side how fast it opens, sink its speed down at the mouth and up on the ground.
#   alpha, heat and grow are HLSL of the particle's AGE, 0 to 1.
# far is that flame's fire beyond the floor's. The flame and the floor's fire end 28 m from the dragon's root, and a player who backs away has to be
# caught farther out (Q-099). It flies along the ground at the flame's speed, and SWEEP_RANGE in build_dragon_patterns_phase1.py ends where it ends:
# change them together. The last hits end 35 to 39 m from the root. 39 m away the fire still covers a quarter to a half of a player for up to 0.2 s, and
# hardly anybody is hit there. Its keys are the floor's, but for these:
#   rate is per second, before and after the change of thicker (seconds of the breath: from, over). The end of the sweep is where the player is, and
#   the fire is spread over the widest arc there.
#   born is how far from the throat it starts and how much farther it gets, cm. The flame has come down to the ground there.
#   closes is (from, over, share), in the breath's seconds: from then on it starts nearer and nearer to the mouth. The share is for the end of the slope,
#   2.74 s, but the breath ends at 2.51 s and only the start of the slope is used: the last of the fire starts 21 to 25 % nearer. The flame that has just
#   left the mouth when the breath ends has no far fire yet, and its hits fly on for 0.5 s. Without closes a player who was hit 36 m away at 80 degrees
#   had already seen the fire go by (PIE, Q-099).
#   yaw is where the head points and orbit where the mouth is, seen from the dragon's root: (the breath's second, degrees to the right) keys, measured
#   on the sweep. Second 0 is the start of the flame (SWEEP_FLAME). Take the Head bone of AS_Dragon_FlameSweep_RootMotion in the root's space and put
#   SWEEP_ORIGIN and SWEEP_DIRECTION on it: yaw is the direction's angle on the ground and orbit the origin's. SWEEP_PARTS turns the clip's seconds
#   into the breath's. When the clip or these four values change, measure yaw and orbit again and look at closes.
#   The fire is turned back by what the head has turned since it left the mouth. The mouth's speed cannot say how much that is: the head turns at
#   under half of its rate round the root at first, at three times it at the end.
#   side is how fast it opens. It is wider than the floor's, because the hits grow on their way. rise is its speed up. wear is how much of a flame's
#   picture is left when it dies. With the floor's 0.15 and fewer flames the last 6 m were scraps (PIE, Q-099).
#   whole is how far along the flame it has its full size, cm. Nearer to the mouth it is smaller, like the flame.
# lights thins out the flame's own lights (see LIGHT_SCALE).
# green replaces the green of an emitter's colour: (share of the particle's life, value) keys. Only the light of that emitter shows it. The sprites take
# just the red of the particle's colour into the core (see CORE), and the glow has a colour of its own.
# LineFlame and SweepFlame play once, not seven times, and have about 400 lights. On a free machine the frame has room for them. While other programs
# fill the processor the render thread takes twice as long, and with these lights it was over the frame (spec Q-149).
ONE_FLAME_LIGHTS = {'Main_Flame': {'every': 8, 'wide': 2.0, 'near': 0.12, 'air': True}, 'Ground_fire': {'every': 4, 'wide': 1.587, 'near': 0.0, 'air': False}}
SHAPES = {
    'NS_Dragon_SweepFlame': {'cone': 15.0, 'mouth': 0.05, 'leaves': 0.055, 'size': [(0.0, 0.12), (0.05, 0.22), (0.28, 0.75), (0.6, 1.2)],
                             'bend': {'from': 0.05, 'over': 0.07, 'down': 23.0}, 'collide': 0.07, 'lights': ONE_FLAME_LIGHTS,
                             'floor': {'rate': 1000.0, 'from': 0.06, 'ends': 2.46, 'near': 170.0, 'reach': 1360.0, 'flies': 4300.0, 'root': 1040.0, 'lead': (0.17, 550.0), 'wide': (170.0, 0.25), 'fall': (120.0, 600.0, 165.0),
                                       'life': (0.26, 0.46), 'size': (260.0, 430.0), 'speed': (700.0, 1500.0), 'side': 600.0, 'sink': (-500.0, 90.0), 'drag': 2.0,
                                       'alpha': 'saturate(AGE * 14) * saturate((1 - AGE) * 2)', 'heat': 'lerp(float3(14, 1.0, 0.03), float3(1.8, 0.05, 0), saturate(AGE * 1.5))',
                                       'grow': '0.75 + 0.5 * AGE'},
                             'far': {'rate': (1000.0, 2200.0), 'thicker': (1.6, 0.3), 'born': (500.0, 600.0), 'closes': (2.42, 0.32, 0.74), 'flies': 4300.0, 'root': 1040.0,
                                     'yaw': [(0.0, -72.0), (0.3, -69.7), (1.2, -41.3), (1.6, -22.2), (1.75, -12.1), (1.9, 4.3), (2.05, 28.1), (2.32, 83.5), (2.42, 98.2), (2.51, 103.1)],
                                     'orbit': [(0.0, -59.1), (0.3, -47.1), (0.6, -25.4), (1.2, -0.7), (1.6, 21.7), (2.32, 68.4), (2.42, 72.8), (2.51, 73.8)],
                                     'wide': (50.0, 0.41), 'fall': (120.0, 600.0, 165.0),
                                     'life': (0.60, 0.65), 'size': (420.0, 620.0), 'whole': 850.0, 'speed': (4800.0, 5200.0), 'side': 1100.0, 'rise': 60.0, 'drag': 0.25, 'wear': 0.5,
                                     'alpha': 'saturate(AGE * 10) * saturate((1 - AGE) * 4)', 'heat': 'lerp(float3(12, 0.9, 0.03), float3(2.2, 0.08, 0), saturate(AGE * 1.4))',
                                     'grow': '0.7 + 0.8 * AGE'}},
    'NS_Dragon_LineFlame': {'cone': 12.0, 'mouth': 0.05, 'leaves': 0.055, 'size': [(0.0, 0.12), (0.05, 0.2), (0.6, 1.0)], 'lights': ONE_FLAME_LIGHTS},
    'NS_Dragon_BackJumpFlame': {'cone': 12.0, 'mouth': 0.05, 'leaves': 0.075, 'size': [(0.0, 0.12), (0.05, 0.2), (0.6, 1.0)],
                                'flight': {'speed': (2100.0, 2900.0), 'drag': (0.5, 1.2), 'life': 1.4},
                                # The seven lines hit the floor together in front of the mouth, and their marks piled up into a black patch. The
                                # flames are still small there and touch the floor from under 20 cm (see SOOT_EVENTS). Those leave no mark.
                                'soot': '(Particles.UniqueID & 3) == 0 && length(Particles.SpriteFacing) > 1.2',
                                # The breath ends with the head level, and its last fire flies over the player's head to the camera. It hits nobody
                                # (from 1.2 s on, 3.0 s into the attack; standing players up to 28 m, PIE, Q-099). The fire above the players in the same time hides the head too. With both gone
                                # early the head is hidden for 0.4 s, without for 0.9 s.
                                'late': {'from': 1.2, 'out': 0.15, 'fade': 0.1, 'sinks': 1.6, 'over': 0.12, 'below': (100.0, 200.0)},
                                'lights': {'Main_Flame': {'every': 16, 'wide': 2.52, 'near': 0.12, 'air': True},
                                           'Ground_fire': {'every': 4, 'wide': 1.587, 'near': 0.0, 'air': False}},
                                # The Fab flame's colour turns pure red as it burns out, and so did its light. A tenth of the red in green keeps the light
                                # orange (Q-099). Main_Flame_Volume has no light, so its green shows nowhere.
                                'green': {'Main_Flame': [(0.0, 0.0), (0.17, 0.049), (1.0, 0.5)], 'Main_Flame_Volume': [(0.0, 0.0), (0.17, 0.049), (1.0, 0.5)], 'Ground_fire': [(0.0, 15.0), (1.0, 0.0)]},
                                # The fire comes down on the player from the front, and the dragon is 35 m away behind it. With the other flames'
                                # fade the dragon was gone for about a second (Q-099). The camera is down on the ground, 2.5 m from the knight, and few
                                # flames fit between the two: the shares are larger and the cut is nearer (Q-129).
                                'fade': {'BreathFire': ('BackJumpFire', {'FadeFrom': 450.0, 'FadeTo': 1300.0, 'NearShare': 0.5, 'EdgeShare': 0.9, 'CutFrom': 60.0, 'CutTo': 150.0}),
                                         'BreathSmoke': ('BackJumpSmoke', {'FadeFrom': 800.0, 'FadeTo': 2000.0, 'NearShare': 0.25, 'EdgeShare': 0.45, 'CutFrom': 60.0, 'CutTo': 150.0})}},
    'NS_Dragon_RushFlame': {'cone': 14.0, 'mouth': 0.2, 'leaves': 0.13, 'size': [(0.0, 0.12), (0.2, 0.3), (0.6, 0.7)],
                            'flight': {'speed': (900.0, 1700.0), 'drag': (3.5, 5.5), 'life': 1.0}},
}
# The emitters whose sprites are drawn only where they show. When BackJumpFlame comes down on the player the sprites lie over the whole screen in many
# layers, and drawing them took 9 ms on the GPU (spec Q-149). Two parts are left out: sprites with an opacity of next to nothing, which 'late' makes
# many of, and the rim of each picture, outside an outline of eight points round everything over SEEN_RIM.
# {emitter: (texture, channel)}, what the material makes the opacity of. The renderer finds the texture by itself but not the channel: the fire's texture has
# an alpha of 1 everywhere, and an outline of its alpha cuts nothing. The outline leaves 39 to 49 % of a fire picture, and the opacity it cuts off is 0.03
# at most. Of the smoke it leaves 5 to 39 %, and what it cuts off is under 0.1, the faint rim.
_FAB_TEXTURES = '/Game/_ThirdParty/DragonAndFlameFX/Texture/'
SEEN_ONLY = {'Main_Flame': (_FAB_TEXTURES + 'T_Rock_01', 'OSM_RedChannel'), 'Main_Flame_Volume': (_FAB_TEXTURES + 'T_Rock_01', 'OSM_RedChannel'),
             'Smoke': (_FAB_TEXTURES + 'T_Smoke_01', 'OSM_Alpha')}
SEEN_ALPHA = 0.002
SEEN_RIM = 0.1
# Seconds in which the fire opens to its new width.
SPREAD_TIME = 0.1
# The fire where the breath meets the ground: cm, seconds, cm/s sideways, cm/s up, opacity. Size and speed grow with the scale.
GROUND_FIRE = {'size': (90.0, 150.0), 'life': (0.35, 0.7), 'speed': 450.0, 'rise': (60.0, 220.0), 'alpha': 0.7}
# name: (material that is copied, instance that is copied, emitters, numbers). NearShare is the share of the fire that is left up to FadeFrom cm
# in front of the camera, and EdgeShare the same toward the edges of the screen (see FADE); from FadeTo it is whole. Nothing is left up to CutFrom cm,
# and from CutTo the cut is gone: a flame that passes right in front of the camera would cover the screen for a frame or two. The fade of a flame
# replaces an instance by one of its own with other numbers.
# The locked camera is 4.9 m from the knight, or 1.3 to 2.5 m when it is down on the ground and looks up. The shares are small because the flames lie
# in many layers: with 0.2 in the middle the knight is gone in LineBreath, and with 0 he stands in front of the fire, not in it (PIE, Q-129).
MATERIALS = {
    'BreathFire': ('/Game/_ThirdParty/DragonAndFlameFX/Materials/M_Master/M_ComplexMasterDefault', '/Game/_ThirdParty/DragonAndFlameFX/Materials/MI_Instance/MI_Fire_01', FLAMES,
                   {'FadeFrom': 420.0, 'FadeTo': 700.0, 'NearShare': 0.1, 'EdgeShare': 0.5, 'CutFrom': 100.0, 'CutTo': 250.0}),
    'BreathGroundFire': ('/Game/_ThirdParty/DragonAndFlameFX/Materials/M_Master/M_Fire', None, ('Ground_fire',),
                         {'FadeFrom': 420.0, 'FadeTo': 650.0, 'NearShare': 0.1, 'EdgeShare': 0.5, 'CutFrom': 100.0, 'CutTo': 250.0}),
    'BreathSmoke': ('/Game/_ThirdParty/DragonAndFlameFX/Materials/M_Master/M_Smoke', None, ('Smoke',),
                    {'FadeFrom': 450.0, 'FadeTo': 900.0, 'NearShare': 0.05, 'EdgeShare': 0.25, 'CutFrom': 100.0, 'CutTo': 250.0}),
}
# The inside of the fire (spec Q-116). The Fab flame's own colours went to red and yellow without a dark place in between. The core picks a colour
# from dark red over orange to yellow by the fire's own light and dark, leaves yellow only near the mouth and in the middle, and puts dark gaps
# between the flames. It leaves the opacity alone: with thinner gaps the fire covered less of the screen. The user chose it on
# 2026-12-29 from three drafts (all three are at the tag q116-drafts).
CORED = ('BreathFire', 'BreathGroundFire')
CORE_NOISE = '/Game/_ThirdParty/DragonAndFlameFX/Texture/T_Noise_5'
# Numbers of the core, scalar parameters of the materials. Local is the place of the pixel seen from the throat, cm, x along the breath.
#   HotReach: how far from the throat the heat of the mouth is gone. HotWide: the middle that stays hot, cm across per cm along. Cold: the heat of all
#   the rest, a share. Full: the red of the Fab flame that counts as whole.
CORE_NUMBERS = {'HotReach': 600.0, 'HotWide': 0.06, 'Cold': 0.61, 'Full': 14.0}
# The fire of BackJumpFlame comes down on the player with its old end first, and there the Fab flame's red has gone down.
CORE_OWN = {'BackJumpFire': {'Full': 6.0}}
# HLSL. dark is 1 in a gap.
CORE = """float dark = smoothstep(0.36, 0.16, sqrt(Noise) * 0.75 + sqrt(Fine) * 0.25);
float near = saturate(1 - Local.x / HotReach);
float middle = 1 - smoothstep(0.4, 1, length(Local.yz) / (60 + max(Local.x, 0) * HotWide));
float heat = pow(saturate(Before.r / Full), 0.35) * lerp(Cold, 1, max(near, middle)) * (1 - 0.9 * dark);
float3 color = lerp(float3(0.008, 0.003, 0.002), float3(0.2, 0.014, 0.002), saturate(heat / 0.3));
color = lerp(color, float3(1.6, 0.24, 0.008), saturate((heat - 0.3) / 0.35));
color = lerp(color, float3(6, 2.6, 0.2), saturate((heat - 0.65) / 0.35));
return color;"""
# The smoke and the haze show only outside the mouth.
SMOKE_ALPHA = [(0.0, 0.0), (0.08, 0.0), (0.3, 1.0), (1.0, 0.0)]
HAZE_SIZE = [(0.0, 0.0), (0.05, 0.0), (0.8, 1.0)]
# SOOT is the emitter. SOOT_COLOR keys are (share of the mark's life, value). A mark fades out over most of its life.
SOOT = 'Ground_Burn'
SOOT_MATERIAL = '/Game/_BossFight/Dragon/Materials/M_Dragon_FlameSoot'
SOOT_MASK = '/Game/_ThirdParty/NiagaraExamples/Textures/Decals/ExplosionDecalMasks'
SOOT_COLOR = {'RedCurve': [(0.0, 0.03), (1.0, 0.03)], 'GreenCurve': [(0.0, 0.026), (1.0, 0.026)], 'BlueCurve': [(0.0, 0.023), (1.0, 0.023)],
              'AlphaCurve': [(0.0, 0.0), (0.05, 0.85), (0.35, 0.75), (1.0, 0.0)]}
# The collision event writes the normal of what the fire hit into SpriteFacing (see SOOT_EVENTS). Every second hit leaves a mark
# (SOOT_SHARE, or 'soot' of the shape): more of them cost GPU time and only pile up. The decal box is thin, 8 cm up and down,
# because it colours every surface inside it, feet too.
SOOT_SHARE = '(Particles.UniqueID & 1) == 0'
SOOT_SIZE = ('normalize(Particles.SpriteFacing).z > 0.9 && %s ? '
             'float3(16, Particles.Initial.SpriteSize.x, Particles.Initial.SpriteSize.x) : float3(0, 0, 0)')
# (emitter, module, input, HLSL). The collision event sends the middle of the flame sprite, which floats up to 40 cm above the floor. The
# soot needs the point the flame touched. Ground_fire, Ground_Ember and Ground_Haze are born where Ground_Burn is, and from the floor they
# would come out flat, so the soot hands them the old height again. That height travels in the length of the normal: 1 + metres.
# In the Fab flame Ground_Burn sinks under GravityForce, 20 cm/s2.
# The Collision module traces twice a frame and hands over the point of the second trace, even when only the first one hit. It then puts the
# plane 1e16 cm below, and the point comes out about 1e23 cm away. From there the soot sends NaN to Ground_fire, which traces with it: an
# ensure, and a stall of 8 s the first time (spec Q-096). About a fifth of the hits are like that. They send no event.
SOOT_EVENTS = (
    ('Main_Flame', 'GenerateCollisionEvent', 'Event Generation Enabled', 'Transient.CollisionDistanceToCollision < 1e15'),
    ('Main_Flame', 'GenerateCollisionEvent', 'Vector to Send as Vector 1 (Position)', 'Transient.CollisionWorldPosition'),
    ('Main_Flame', 'GenerateCollisionEvent', 'Vector to Send as Vector 3 (Collision Normal)',
     'Transient.CollisionNormal * (1 + 0.01 * max(dot(Particles.Position - Transient.CollisionWorldPosition, Transient.CollisionNormal), 0))'),
    (SOOT, 'GenerateLocationEvent', 'Vector to Send as Vector 1 (Position)',
     'Particles.Position + normalize(Particles.SpriteFacing) * max(100 * (length(Particles.SpriteFacing) - 1) - 10 * Particles.Age * Particles.Age, 0)'),
)


def _plain(o):
    return json.loads(json.dumps(o, default=lambda x: dict(x)))


def _keys(points):
    return [{'interpMode': 'RCIM_Linear', 'tangentMode': 'RCTM_Auto', 'tangentWeightMode': 'RCTWM_WeightedNone', 'time': t, 'value': v,
             'arriveTangent': 0, 'arriveTangentWeight': 0, 'leaveTangent': 0, 'leaveTangentWeight': 0} for t, v in points]


def _number(kind, value):
    return {'struct': {'refPath': '/Script/Niagara.' + kind}, 'value': {'value': value}}


def _system(path):
    return {'refPath': '%s.%s' % (path, path.split('/')[-1])}


def _ref(name, emitter, script, module, *inputs):
    return {'system': _system(name), 'emitterName': emitter, 'scriptName': script, 'moduleName': module, 'inputNameStack': list(inputs)}


async def _compiled(call_tool, name):
    for _ in range(120):
        state = _plain(await call_tool(T + 'GetSystemCompileState', system=_system(name)))
        if not state['bIsCompiling'] and not state['bIsStale']:
            break
        await asyncio.sleep(0.5)
    errors = [e['message'] for s in state['scripts'] for e in s['compileEvents'] if e['severity'] == 'Error']
    if errors or state['bIsCompiling'] or state['bIsStale']:
        raise RuntimeError('%s does not compile: %s' % (name, errors[:3]))


async def _set(call_tool, ref, data):
    await call_tool(T + 'SetStackInputData', stackInputRef=ref, inputData=data)
    # An edit during a compile can be left out of the system.
    await _compiled(call_tool, ref['system']['refPath'].split('.')[0])


async def _curve(call_tool, ref, name, points):
    """Replaces one curve of a curve input and keeps its other curves."""
    data = _plain(await call_tool(T + 'GetStackInputData', stackInputRef=ref))
    values = json.loads(data['value']['propertyValues'])
    values[name]['keys'] = _keys(points)
    data['value']['propertyValues'] = json.dumps(values)
    await _set(call_tool, ref, data)


async def _scale(call_tool, name, emitter, script, module, stack, factor):
    """Writes the Fab flame's number times factor."""
    data = _plain(await call_tool(T + 'GetStackInputData', stackInputRef=_ref(SOURCE, emitter, script, module, *stack)))
    data['value']['value'] *= factor
    await _set(call_tool, _ref(name, emitter, script, module, *stack), data)


async def _flight(call_tool, name, flight):
    spawn, update = 'ParticleSpawnScript', 'ParticleUpdateScript'
    for emitter in COLLISION:
        for i, end in enumerate(('Minimum', 'Maximum')):
            await _set(call_tool, _ref(name, emitter, spawn, 'AddVelocity', 'Velocity Speed', end, 'A'), _number('NiagaraFloat', flight['speed'][i]))
            await _set(call_tool, _ref(name, emitter, update, 'Drag', 'Drag', end), _number('NiagaraFloat', flight['drag'][i]))
        for end in ('Lifetime Min', 'Lifetime Max'):
            await _scale(call_tool, name, emitter, spawn, 'InitializeParticle', (end, 'A'), flight['life'])


async def _enable(call_tool, name, emitter, script, module, on):
    await call_tool(T + 'SetModuleEnabled', moduleRef={'system': _system(name), 'emitterName': emitter, 'scriptName': script, 'moduleName': module}, bEnabled=on)
    await asyncio.sleep(0.7)  # the compile starts a few ticks later
    await _compiled(call_tool, name)


def _soot_material():
    """The decal renderer hands the particle's colour and alpha over as DecalColor. The decals in NiagaraExamples do not read it:
    they stay black at full strength and vanish in one frame. The mask is the first of the texture's 2x2 marks."""
    mel = unreal.MaterialEditingLibrary
    folder, name = SOOT_MATERIAL.rsplit('/', 1)
    material = unreal.load_asset(SOOT_MATERIAL) if unreal.EditorAssetLibrary.does_asset_exist(SOOT_MATERIAL) else \
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    material.set_editor_property('material_domain', unreal.MaterialDomain.MD_DEFERRED_DECAL)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)

    def node(cls, x, y, **values):
        made = mel.create_material_expression(material, cls, x, y)
        for key, value in values.items():
            made.set_editor_property(key, value)
        return made
    color = node(unreal.MaterialExpressionDecalColor, -600, 0)
    uv = node(unreal.MaterialExpressionTextureCoordinate, -900, 250, u_tiling=0.5, v_tiling=0.5)
    mask = node(unreal.MaterialExpressionTextureSample, -600, 250, texture=unreal.load_asset(SOOT_MASK),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    opacity = node(unreal.MaterialExpressionMultiply, -250, 200)
    rough = node(unreal.MaterialExpressionConstant, -250, 400, r=0.95)
    links = [mel.connect_material_expressions(uv, '', mask, 'UVs'), mel.connect_material_expressions(mask, 'R', opacity, 'A'),
             mel.connect_material_expressions(color, 'A', opacity, 'B'),
             mel.connect_material_property(color, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR),
             mel.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY),
             mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)]
    if not all(links):
        raise RuntimeError('%s: a pin does not connect %s' % (name, links))
    mel.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)


async def _soot(call_tool, name, share):
    update, emitter = 'ParticleUpdateScript', {'system': _system(name), 'emitterName': SOOT}
    vector = {'refPath': '/Script/CoreUObject.Vector3f'}

    async def size_module():
        stack = _plain(await call_tool(T + 'GetScriptStackInputValues', scriptRef=dict(emitter, scriptName=update)))
        return next((m['moduleName'] for m in stack if any(i['name'] == 'Particles.DecalSize' for i in m['inputs'])), None)
    _soot_material()
    material = {'propertyValues': json.dumps({'Material': {'refPath': '%s.%s' % (SOOT_MATERIAL, SOOT_MATERIAL.rsplit('/', 1)[1])}})}
    if not await size_module():
        added = _plain(await call_tool(T + 'AddRenderer', newRendererLocation=emitter, rendererClass={'refPath': '/Script/Niagara.NiagaraDecalRendererProperties'}))
        await call_tool(T + 'SetRendererData', rendererRef=dict(emitter, rendererIndex=added.get('returnValue', added)['rendererIndex']), rendererData=material)
        await call_tool(T + 'RemoveRenderer', rendererRef=dict(emitter, rendererIndex=0))
        await call_tool(T + 'AddSetParametersModule', moduleLocationRef=dict(emitter, scriptName=update), parameters=[
            {'variable': {'name': 'Particles.DecalSize', 'type': {'classStructOrEnum': vector, 'bIsStatic': False}},
             'defaultValue': {'struct': vector, 'value': {'x': 0, 'y': 0, 'z': 0}}}])
    await call_tool(T + 'SetRendererData', rendererRef=dict(emitter, rendererIndex=0), rendererData=material)
    # ScaleColor would scale a colour that Color, later in the stack, writes over.
    for module in ('GravityForce', 'Collision', 'ScaleColor'):
        await _enable(call_tool, name, SOOT, update, module, False)
    for curve, keys in SOOT_COLOR.items():
        await _curve(call_tool, _ref(name, SOOT, update, 'Color', 'Color', 'ColorCurve'), curve, keys)
    module = await size_module()
    await _set(call_tool, _ref(name, SOOT, update, module, 'Particles.DecalSize'),
               {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'}, 'value': {'hlslExpression': SOOT_SIZE % share}})
    for owner, event, value, expression in SOOT_EVENTS:
        await _set(call_tool, _ref(name, owner, update, event, value),
                   {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'}, 'value': {'hlslExpression': expression}})
    # Writing an expression does not make its script compile again. Turning the module off and on does.
    for owner, changed in ((SOOT, module), ('Main_Flame', 'GenerateCollisionEvent'), (SOOT, 'GenerateLocationEvent')):
        for on in (False, True):
            await _enable(call_tool, name, owner, update, changed, on)


ZERO = {'/Script/Niagara.NiagaraFloat': {'value': 0}, '/Script/CoreUObject.Vector2f': {'x': 0, 'y': 0}, '/Script/CoreUObject.LinearColor': {'r': 0, 'g': 0, 'b': 0, 'a': 0}}


async def _attributes(call_tool, name, emitter, script, values, once=False):
    """Writes HLSL into particle attributes. values: {attribute: (type, HLSL)}. The module is made once. once: a module that is there stays as it
    is. Turning it off and on would leave an error in the modules that read its attributes."""
    location = {'system': _system(name), 'emitterName': emitter, 'scriptName': script}

    async def module():
        stack = _plain(await call_tool(T + 'GetScriptStackInputValues', scriptRef=location))
        return next((m['moduleName'] for m in stack if any(i['name'] == 'Particles.' + next(iter(values)) for i in m['inputs'])), None)
    if await module():
        if once:
            return
    else:
        await call_tool(T + 'AddSetParametersModule', moduleLocationRef=location, parameters=[
            {'variable': {'name': 'Particles.' + n, 'type': {'classStructOrEnum': {'refPath': kind}, 'bIsStatic': False}},
             'defaultValue': {'struct': {'refPath': kind}, 'value': ZERO.get(kind, {'x': 0, 'y': 0, 'z': 0})}} for n, (kind, _) in values.items()])
    found = await module()
    for n, (_, expression) in values.items():
        await _set(call_tool, _ref(name, emitter, script, found, 'Particles.' + n), _hlsl(expression))
    for on in (False, True):
        await _enable(call_tool, name, emitter, script, found, on)


def _hlsl(expression):
    return {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'}, 'value': {'hlslExpression': expression}}


# HLSL of what is left of the fire in front of the camera (see MATERIALS). The middle is an ellipse on the screen, which is 1 wide and 1
# high: the knight and the locked dragon's head are in it, and a roll to the side still ends in it.
FADE = """float edge = smoothstep(0.7, 1.3, length((Screen - float2(0.5, 0.5)) / float2(0.28, 0.36)));
return lerp(lerp(NearShare, EdgeShare, edge), 1, smoothstep(FadeFrom, FadeTo, Depth)) * smoothstep(CutFrom, CutTo, Depth);"""
FADE_NUMBERS = ('FadeFrom', 'FadeTo', 'NearShare', 'EdgeShare', 'CutFrom', 'CutTo')


# The nodes of the core carry this description. Everything else in a material is the Fab flame's or the fade's.
CORE_MARK = 'BreathCore'


def _uncored(material):
    """Takes the core out of a material: what it read goes back to the pin."""
    mel, pin = unreal.MaterialEditingLibrary, unreal.MaterialProperty.MP_EMISSIVE_COLOR
    marked = lambda n: n is not None and n.get_editor_property('desc') == CORE_MARK
    top = mel.get_material_property_input_node(material, pin)
    if not marked(top):
        return
    before, old = mel.get_inputs_for_material_expression(material, top)[0], [top]
    if not mel.connect_material_property(before, mel.get_input_node_output_name_for_material_expression(top, before), pin):
        raise RuntimeError('%s: the core does not come out' % material.get_name())
    while old:
        n = old.pop()
        old += [i for i in mel.get_inputs_for_material_expression(material, n) if marked(i) and i not in old]
        mel.delete_material_expression(material, n)


def _cored(material):
    """Puts the core between the emissive pin and what fed it, which is the core's first input, Before."""
    mel, pin, x, y = unreal.MaterialEditingLibrary, unreal.MaterialProperty.MP_EMISSIVE_COLOR, 1000, 1600

    def node(cls, x, y, **values):
        made = mel.create_material_expression(material, cls, x, y)
        for key, value in dict(values, desc=CORE_MARK).items():
            made.set_editor_property(key, value)
        return made

    def custom(x, y, code, output, pins):
        inputs = [unreal.CustomInput() for _ in pins]
        for i, name in zip(inputs, pins):
            i.set_editor_property('input_name', name)
        return node(unreal.MaterialExpressionCustom, x, y, inputs=inputs, code=code, output_type=output)
    before, output = mel.get_material_property_input_node(material, pin), mel.get_material_property_input_node_output_name(material, pin)
    out = custom(x + 500, y, CORE, unreal.CustomMaterialOutputType.CMOT_FLOAT3, ('Before', 'Local', 'Noise', 'Fine') + tuple(CORE_NUMBERS))
    local = node(unreal.MaterialExpressionTransformPosition, x, y + 100, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    world = node(unreal.MaterialExpressionWorldPosition, x - 300, y + 100)
    links = [mel.connect_material_expressions(before, output, out, 'Before'), mel.connect_material_expressions(world, '', local, ''),
             mel.connect_material_expressions(local, '', out, 'Local')]
    # Each flame has the noise somewhere else on its picture.
    uv, chance = node(unreal.MaterialExpressionTextureCoordinate, x - 900, y + 250), node(unreal.MaterialExpressionParticleRandom, x - 900, y + 400)
    for step, (name, tile) in enumerate((('Noise', 0.55), ('Fine', 1.9))):
        at = custom(x - 600, y + 250 + 200 * step, 'return UV * %.2f + Chance * float2(7.31, 3.17);' % tile, unreal.CustomMaterialOutputType.CMOT_FLOAT2, ('UV', 'Chance'))
        sample = node(unreal.MaterialExpressionTextureSample, x - 300, y + 250 + 200 * step, texture=unreal.load_asset(CORE_NOISE),
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        links += [mel.connect_material_expressions(uv, '', at, 'UV'), mel.connect_material_expressions(chance, '', at, 'Chance'),
                  mel.connect_material_expressions(at, '', sample, 'UVs'), mel.connect_material_expressions(sample, 'R', out, name)]
    for i, key in enumerate(CORE_NUMBERS):
        links.append(mel.connect_material_expressions(node(unreal.MaterialExpressionScalarParameter, x, y + 200 + 60 * i, parameter_name=key), '', out, key))
    links.append(mel.connect_material_property(out, '', pin))
    if not all(links):
        raise RuntimeError('%s: a pin of the core does not connect %s' % (material.get_name(), links))


def _is_fade(n):
    """Whether a node is one that _fading made."""
    if isinstance(n, unreal.MaterialExpressionCustom):
        return set(FADE_NUMBERS) <= {str(i.get_editor_property('input_name')) for i in n.get_editor_property('inputs')}
    if isinstance(n, unreal.MaterialExpressionScalarParameter):
        return str(n.get_editor_property('parameter_name')) in FADE_NUMBERS
    return isinstance(n, (unreal.MaterialExpressionPixelDepth, unreal.MaterialExpressionScreenPosition))


def _old_fade(name):
    """The nodes of the fade that _fading made in a material, all that hangs on the second pin of its opacity. None without the material.
    Changes nothing, and stops at nodes that _fading did not make."""
    mel, path = unreal.MaterialEditingLibrary, SYSTEM_DIR + '/' + name
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        return None
    material = unreal.load_asset(path)
    out = mel.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY)
    if not isinstance(out, unreal.MaterialExpressionMultiply):
        raise RuntimeError('%s: the opacity is not the product with the fade' % name)
    fade, old = [], [mel.get_inputs_for_material_expression(material, out)[1]]
    while old:
        n = old.pop()
        if n and n not in fade:
            fade.append(n)
            old += mel.get_inputs_for_material_expression(material, n)
    strange = [n.get_name() for n in fade if not _is_fade(n)]
    if strange:
        raise RuntimeError('%s: these nodes hang where the fade belongs, and the fade did not make them: %s' % (name, strange))
    return fade


def _fading(source, name):
    """A copy of a fire or smoke material that goes thin in front of the camera."""
    mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
    path, opacity = SYSTEM_DIR + '/' + name, unreal.MaterialProperty.MP_OPACITY
    fade = _old_fade(name)
    made = fade is None
    if made:
        eal.duplicate_asset(source, path)
    material = unreal.load_asset(path)
    _uncored(material)
    node = lambda cls, x, y: mel.create_material_expression(material, cls, x, y)
    links, out = [], mel.get_material_property_input_node(material, opacity)
    if made:
        whole, output = out, mel.get_material_property_input_node_output_name(material, opacity)
        out = node(unreal.MaterialExpressionMultiply, 700, 600)
        links = [mel.connect_material_expressions(whole, output, out, 'A'), mel.connect_material_property(out, '', opacity)]
    # Every run builds the fade again.
    for n in fade or []:
        mel.delete_material_expression(material, n)
    share, inputs = node(unreal.MaterialExpressionCustom, 400, 800), []
    for pin in ('Depth', 'Screen') + FADE_NUMBERS:
        i = unreal.CustomInput()
        i.set_editor_property('input_name', pin)
        inputs.append(i)
    share.set_editor_property('inputs', inputs)
    share.set_editor_property('code', FADE)
    share.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    links += [mel.connect_material_expressions(node(unreal.MaterialExpressionPixelDepth, 0, 700), '', share, 'Depth'),
              mel.connect_material_expressions(node(unreal.MaterialExpressionScreenPosition, 0, 800), 'ViewportUV', share, 'Screen'),
              mel.connect_material_expressions(share, '', out, 'B')]
    for i, key in enumerate(FADE_NUMBERS):
        number = node(unreal.MaterialExpressionScalarParameter, 0, 900 + 100 * i)
        number.set_editor_property('parameter_name', key)
        links.append(mel.connect_material_expressions(number, '', share, key))
    if not all(links):
        raise RuntimeError('%s: a pin does not connect %s' % (name, links))
    return material


def _materials(own):
    """The flame's materials with the fade. own: the fade of the flame. Returns {emitter: material path}."""
    mel, eal = unreal.MaterialEditingLibrary, unreal.EditorAssetLibrary
    made = {}
    # All of them are checked before any is changed.
    for name, (_, _, _, fade) in MATERIALS.items():
        _old_fade('M_Dragon_' + name)
        used, fade = own.get(name, (name, fade))
        if set(fade) != set(FADE_NUMBERS):
            raise RuntimeError('%s: the fade needs %s and has %s' % (used, sorted(FADE_NUMBERS), sorted(fade)))
    for name, (source, instance, emitters, fade) in MATERIALS.items():
        master = _fading(source, 'M_Dragon_' + name)
        used, fade = own.get(name, (name, fade))
        path = SYSTEM_DIR + '/MI_Dragon_' + used
        if not eal.does_asset_exist(path):
            if instance:
                eal.duplicate_asset(instance, path)
            else:
                unreal.AssetToolsHelpers.get_asset_tools().create_asset('MI_Dragon_' + used, SYSTEM_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mi = unreal.load_asset(path)
        if name in CORED:
            _cored(master)
        mel.set_material_instance_parent(mi, master)
        numbers = dict(fade, **(dict(CORE_NUMBERS, **CORE_OWN.get(used, {})) if name in CORED else {}))
        for key, value in numbers.items():
            mel.set_material_instance_scalar_parameter_value(mi, key, value)
        mel.recompile_material(master)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(master)
        eal.save_loaded_asset(mi)
        for e in emitters:
            made[e] = path
    return made


async def _spread(call_tool, name, emitter, leaves, factor, bend=None):
    """Opens the fire's cone once it has left the mouth: from leaves (seconds) on, the speed across the breath grows to factor times. bend turns
    the fire down (see SHAPES). The two are in one module, because both write the velocity."""
    vector = '/Script/CoreUObject.Vector3f'
    await _attributes(call_tool, name, emitter, 'ParticleSpawnScript', {'BreathAxis': (vector, 'Engine.Owner.SystemXAxis')}, once=True)
    across = 'Particles.Velocity - dot(Particles.Velocity, Particles.BreathAxis) * Particles.BreathAxis'
    share = 'Particles.Age > %.3f && Particles.Age < %.3f ? exp(%.4f * Engine.DeltaTime) - 1 : 0' % (leaves, leaves + SPREAD_TIME, math.log(factor) / SPREAD_TIME)
    velocity = 'Particles.Velocity + (%s) * (%s)' % (across, share)
    if bend:
        # BreathAxis.z is the slope the fire left with. It gets the speed down that it lacks for the slope of bend['down'], in equal parts.
        velocity += ' - float3(0, 0, 1) * (Particles.Age > %.3f && Particles.Age < %.3f ? max(Particles.BreathAxis.z + %.4f, 0) * length(Particles.Velocity) * min(Engine.DeltaTime / %.3f, 1) : 0)' % (
            bend['from'], bend['from'] + bend['over'], math.sin(math.radians(bend['down'])), bend['over'])
    await _attributes(call_tool, name, emitter, 'ParticleUpdateScript', {'Velocity': (vector, velocity)})


def _late_share(late):
    """HLSL: what is left of a particle's opacity. Fire that leaves after late['from'] seconds of the breath goes out while it is still near the
    mouth. From late['sinks'] seconds on only the fire near the ground is left: it goes from whole to nothing between the two heights below, cm
    under the mouth."""
    out = 'Emitter.Age - Particles.Age > %.3f ? saturate((%.3f - Particles.Age) / %.3f) : 1' % (late['from'], late['out'], late['fade'])
    none, whole = late['below']
    low = 'saturate((Engine.Owner.Position.z - %.1f - Particles.Position.z) / %.1f)' % (none, whole - none)
    return '(%s) * lerp(1, %s, saturate((Emitter.Age - %.3f) / %.3f))' % (out, low, late['sinks'], late['over'])


async def _late(call_tool, name, late):
    alpha = _late_share(late)
    for emitter in FLAMES + ('Smoke',):
        await _set(call_tool, _ref(name, emitter, 'ParticleUpdateScript', 'Color', 'Scale Alpha'), _hlsl(alpha))
        for on in (False, True):
            await _enable(call_tool, name, emitter, 'ParticleUpdateScript', 'Color', on)


async def _ground_fire(call_tool, name, scale):
    """The fire born where the breath meets the ground runs out sideways."""
    emitter, spawn, update = 'Ground_fire', 'ParticleSpawnScript', 'ParticleUpdateScript'
    for end, size in zip(('Uniform Sprite Size Min', 'Uniform Sprite Size Max'), GROUND_FIRE['size']):
        await _set(call_tool, _ref(name, emitter, spawn, 'InitializeParticle', end), _number('NiagaraFloat', size * scale))
    for end, life in zip(('Lifetime Min', 'Lifetime Max'), GROUND_FIRE['life']):
        await _set(call_tool, _ref(name, emitter, spawn, 'InitializeParticle', end, 'A'), _number('NiagaraFloat', life))
    out, up = GROUND_FIRE['speed'] * scale, GROUND_FIRE['rise']
    for end, side, z in (('Minimum', -out, up[0]), ('Maximum', out, up[1])):
        await _set(call_tool, _ref(name, emitter, spawn, 'AddVelocity', 'Velocity', end), {'struct': {'refPath': '/Script/CoreUObject.Vector3f'}, 'value': {'x': side, 'y': side, 'z': z}})
    await _set(call_tool, _ref(name, emitter, update, 'Color', 'Scale Alpha'), _number('NiagaraFloat', GROUND_FIRE['alpha']))


# HLSL for the fire on the ground. Three parts of UniqueID that do not depend on each other: the way along the flame, the way across it, the speed.
ALONG, ACROSS, FAST = ('frac(Particles.UniqueID * %s)' % x for x in ('0.754878', '0.414214', '0.56984'))
# How the mouth moves, without its way up and down.
MOUTH_MOVES = 'float3(Engine.Owner.Velocity.x, Engine.Owner.Velocity.y, 0)'


def _turned_back(turn):
    """The flame's directions along the ground, ahead and to its side, before the head turned by the last turn (HLSL, radians)."""
    axis = 'normalize(float3(Engine.Owner.SystemXAxis.x, Engine.Owner.SystemXAxis.y, 0.0001))'
    ahead = 'float3({a}.x * cos({t}) + {a}.y * sin({t}), -{a}.x * sin({t}) + {a}.y * cos({t}), 0)'.format(a=axis, t=turn)
    return ahead, 'float3(-%s.y, %s.x, 0)' % (ahead, ahead)


async def _ground_emitter(call_tool, path, emitter, fire, rate, place, run, material):
    """Makes an emitter of fire on the ground anew. fire: its entry in SHAPES. rate, place and run (the velocity) are HLSL."""
    s = FIREBALL['System'](call_tool, *path.rsplit('/', 1))
    if emitter in [e['emitterName'] for e in _plain(await call_tool(T + 'GetSystemSummary', system=s.ref))['emitters']]:
        await call_tool(T + 'RemoveEmitter', emitterRef={'system': s.ref, 'emitterName': emitter})
    await FIREBALL['_many'](s, emitter, _hlsl(rate), fire['life'], fire['size'], 1.0, drag=fire['drag'], velocity=run)
    await _attributes(call_tool, path, emitter, 'ParticleSpawnScript', {'Position': ('/Script/Niagara.NiagaraPosition', place)})
    await FIREBALL['_fire_sprites'](s, emitter, fire['alpha'], fire['heat'], fire['grow'], 0, **({'wear': fire['wear']} if 'wear' in fire else {}))
    await s.renderer(emitter, {'Material': _system(material)})
    _, errors, warnings = await s.finish()
    if errors:
        raise RuntimeError('%s has %d errors in its stack' % (path, errors))
    # On 2026-12-27: ten from the Fab flame's emitters and one from Sub UV Animation on each of these.
    unreal.log('%s: %d warnings in its stack' % (path, warnings))


async def _floor(call_tool, path, floor, material):
    """The fire on the ground in front of the mouth, for a flame that sweeps over it (see SHAPES)."""
    # The breath's first fire reaches no farther than it has flown.
    far = '(%.1f + %.1f * %s * saturate(Emitter.Age * %.3f))' % (floor['near'], floor['reach'], ALONG, floor['flies'] / (floor['near'] + floor['reach']))
    ago = '(%s / %.1f - %.3f * saturate(1 - (%s - %.1f) / %.1f))' % (far, floor['flies'], floor['lead'][0], far, floor['near'], floor['lead'][1])
    # The mouth moves only to the dragon's right while this fire is born, so the size of its velocity is enough. It is the mouth's way round
    # the root. The head's own turn differs: while the head stays on the left it is half of that (35 and 75 degrees a second at 3.0 s), and
    # the far end trails by up to 14 degrees, still in one piece with the flame (seen from above, PIE, Q-099).
    turn = '(length(%s) / %.1f * %s)' % (MOUTH_MOVES, floor['root'], ago)
    ahead, side = _turned_back(turn)
    off = '(%s * 2 - 1)' % ACROSS
    start, ground, height = floor['fall']
    down = 'saturate((%s - %.1f) / %.1f)' % (far, start, ground - start)
    place = 'Engine.Owner.Position - %s * %s + %s * %s + %s * %s * (%.1f + %.3f * %s) - float3(0, 0, %.1f * %s)' % (
        MOUTH_MOVES, ago, ahead, far, side, off, *floor['wide'], far, height, down)
    run = '%s * lerp(%.1f, %.1f, %s) + %s * %s * %.1f + float3(0, 0, lerp(%.1f, %.1f, %s))' % (ahead, *floor['speed'], FAST, side, off, floor['side'], *floor['sink'], down)
    rate = '%.1f * step(%.3f, Emitter.Age) * step(Emitter.Age, %.3f)' % (floor['rate'], floor['from'], floor['ends'])
    await _ground_emitter(call_tool, path, 'Floor', floor, rate, place, run, material)


def _through(keys, at):
    """HLSL of a curve of straight lines through keys, (at, value). Before the first and after the last key it keeps their values."""
    return '(%.4f%s)' % (keys[0][1], ''.join(' + %.4f * saturate((%s - %.3f) / %.3f)' % (v1 - v0, at, t0, t1 - t0) for (t0, v0), (t1, v1) in zip(keys, keys[1:])))


async def _far(call_tool, path, far, material):
    """The fire that flies on over the ground to where the hits end (see SHAPES). It is born where the flame that left the mouth a moment ago has
    come to, and moves on as that flame would."""
    (near, reach), (since, over, nearer) = far['born'], far['closes']
    # The same numbers for a particle at its birth and later: born is the breath's second in which it was born.
    way = lambda born: '((%.1f + %.1f * %s) * (1 - %.3f * saturate((%s - %.3f) / %.3f)))' % (near, reach, ALONG, nearer, born, since, over)
    here = way('Emitter.Age')
    ago = '(%s / %.1f)' % (here, far['flies'])
    since_then = lambda keys: '(%s - %s)' % (_through(keys, 'Emitter.Age'), _through(keys, '(Emitter.Age - %s)' % ago))
    ahead, side = _turned_back('radians%s' % since_then(far['yaw']))
    moved = '%s / max(length(%s), 1) * %.1f * radians%s' % (MOUTH_MOVES, MOUTH_MOVES, far['root'], since_then(far['orbit']))
    off = '(%s * 2 - 1)' % ACROSS
    start, ground, height = far['fall']
    down = 'saturate((%s - %.1f) / %.1f)' % (here, start, ground - start)
    place = 'Engine.Owner.Position - %s + %s * %s + %s * %s * (%.1f + %.3f * %s) - float3(0, 0, %.1f * %s)' % (
        moved, ahead, here, side, off, *far['wide'], here, height, down)
    run = '%s * lerp(%.1f, %.1f, %s) + %s * %s * %.1f + float3(0, 0, %.1f)' % (ahead, *far['speed'], FAST, side, off, far['side'], far['rise'])
    # The first of the flame is past these places by then.
    (thin, thick), (after, within) = far['rate'], far['thicker']
    rate = '(%.1f + %.1f * saturate((Emitter.Age - %.3f) / %.3f)) * step(%.3f, Emitter.Age)' % (thin, thick - thin, after, within, (near + reach) / far['flies'])
    grow = '(%s) * clamp((%s + %.1f * Particles.Age) / %.1f, 0.15, 1)' % (far['grow'], way('(Emitter.Age - Particles.Age)'), far['flies'], far['whole'])
    await _ground_emitter(call_tool, path, 'Far', dict(far, grow=grow), rate, place, run, material)


def _bound(binding, name):
    """A renderer's binding turned to the particle attribute name."""
    variable = dict(binding['paramMapVariable'], name='Particles.' + name)
    return dict(binding, rootName=name, dataSetName=name, cachedDisplayName='Particles.' + name, paramMapVariable=variable)


async def _few_lights(call_tool, path, emitter, lights):
    """Gives one particle in every a larger light and the others none (see LIGHT_SCALE). The renderer reads LightRadius, which the Fab flame
    does not write: each particle had the default radius, 100 cm."""
    await _attributes(call_tool, path, emitter, 'ParticleUpdateScript', {
        'LightRadius': ('/Script/Niagara.NiagaraFloat', 'Particles.Age < %.2f ? 100 : (((Particles.UniqueID + Engine.Emitter.InstanceSeed) & %d) == 0 ? %.1f : 0)' % (
            lights['near'], lights['every'] - 1, 100 * lights['wide']))})
    ref = {'system': _system(path), 'emitterName': emitter, 'rendererIndex': 1}
    await call_tool(T + 'SetRendererData', rendererRef=ref, rendererData={'propertyValues': json.dumps({'bAffectsTranslucency': lights['air']})})
    binding = json.loads(_plain(await call_tool(T + 'GetRendererData', rendererRef=ref))['propertyValues'])['RadiusBinding']
    if not binding['bBindingExistsOnSource'] or binding['paramMapVariable']['name'] != 'Particles.LightRadius':
        raise RuntimeError('%s: the lights of %s do not read LightRadius' % (path, emitter))


async def _glow(call_tool, path, emitter, glow, late=None):
    """The light of an emitter's fire on the ground and on the knight (see GLOW). late: that of the fire (see SHAPES), the light goes with it."""
    # The flame's own renderers come first: the sprites, and on Main_Flame its small lights.
    where = {'system': _system(path), 'emitterName': emitter}
    ref = dict(where, rendererIndex=2 if emitter == 'Main_Flame' else 1)
    try:
        data = _plain(await call_tool(T + 'GetRendererData', rendererRef=ref))
    except Exception:
        added = _plain(await call_tool(T + 'AddRenderer', newRendererLocation=where, rendererClass={'refPath': '/Script/Niagara.NiagaraLightRendererProperties'}))
        index = added.get('returnValue', added)['rendererIndex']
        if index != ref['rendererIndex']:
            await call_tool(T + 'RemoveRenderer', rendererRef=dict(where, rendererIndex=index))
            raise RuntimeError('%s: the renderers of %s are not the known ones' % (path, emitter))
        data = _plain(await call_tool(T + 'GetRendererData', rendererRef=ref))
    # The bindings name the attributes below. They come first: with the renderer added last, the saved Far had no such attributes in its compiled
    # script, and every one of its particles was a light of the default radius (PIE: 600 lights more, +0.9 ms on the GPU).
    data = json.loads(data['propertyValues'])
    values = {'DefaultExponent': GLOW_EXPONENT, 'bAffectsTranslucency': False, 'bAlphaScalesBrightness': True, 'RadiusScale': 1.0,
              'DiffuseScale': GLOW_BRIGHT * glow['bright'], 'SpecularScale': GLOW_BRIGHT * glow['bright'] * GLOW_SPECULAR}
    for binding, name in (('RadiusBinding', 'GlowRadius'), ('PositionBinding', 'GlowPosition'), ('ColorBinding', 'GlowColor')):
        values[binding] = _bound(data[binding], name)
    # The exponent can be set only after the falloff.
    for step in ({'bUseInverseSquaredFalloff': False}, values):
        await call_tool(T + 'SetRendererData', rendererRef=ref, rendererData={'propertyValues': json.dumps(step)})
    (start, whole), (dies, gone), place = glow['from'], glow['dies'], 'Particles.Position + float3(0, 0, %.1f)' % glow['lift']
    away = 'max(length(%s - Engine.Owner.Position) - %.1f, 0)' % (place, GLOW_CLEAR)
    share = 'saturate((%s - %.1f) / %.1f) * saturate(Particles.Age / %.3f) * saturate((%.3f - Particles.Age) / %.3f)' % (
        away, start, whole - start, GLOW_RISES, gone, gone - dies)
    if late:
        share += ' * ' + _late_share(late)
    radius = 'min(%s, %.1f)' % (away, GLOW_RADIUS)
    await _attributes(call_tool, path, emitter, 'ParticleUpdateScript', {
        'GlowRadius': ('/Script/Niagara.NiagaraFloat', '((Particles.UniqueID + Engine.Emitter.InstanceSeed) & %d) == 0 && %s > 0.001 ? %s : 0' % (glow['every'] - 1, share, radius)),
        'GlowPosition': ('/Script/Niagara.NiagaraPosition', place),
        'GlowColor': ('/Script/CoreUObject.LinearColor',
                      'float4(%.3f, %.3f, %.3f, %s * pow(%.1f / max(%s, 1), %.2f))' % (*GLOW_COLOR, share, GLOW_FULL, radius, GLOW_EVENS))})
    # bBindingExistsOnSource only reports whether the compiled script has the attribute.
    data = json.loads(_plain(await call_tool(T + 'GetRendererData', rendererRef=ref))['propertyValues'])
    missing = [b for b in ('RadiusBinding', 'PositionBinding', 'ColorBinding') if not data[b]['bBindingExistsOnSource']]
    if missing:
        raise RuntimeError('%s: the compiled %s has nothing for %s' % (path, emitter, missing))


def _opacity_channel(path, texture):
    """The channel of texture that a material makes its opacity of."""
    mel, material = unreal.MaterialEditingLibrary, unreal.load_asset(path).get_base_material()
    seen, left = [], [mel.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY)]
    while left:
        n = left.pop()
        seen.append(n)
        for i in mel.get_inputs_for_material_expression(material, n):
            if isinstance(i, unreal.MaterialExpressionTextureSample) and i.get_editor_property('texture').get_path_name() == _system(texture)['refPath']:
                # A pin that takes one number from RGB takes the red.
                return {'A': 'OSM_Alpha', 'R': 'OSM_RedChannel', 'RGB': 'OSM_RedChannel'}.get(str(mel.get_input_node_output_name_for_material_expression(n, i)))
            if i and i not in seen:
                left.append(i)


async def _only_seen(call_tool, path, emitter):
    """Draws less of an emitter's sprites (see SEEN_ONLY)."""
    texture, channel = SEEN_ONLY[emitter]
    # The bindings of a renderer name an attribute. It gets one of its own, so the collisions and the soot keep the sprite's size.
    await _attributes(call_tool, path, emitter, 'ParticleUpdateScript', {
        'SeenSize': ('/Script/CoreUObject.Vector2f', 'Particles.Color.a > %.4f ? Particles.SpriteSize : float2(0, 0)' % SEEN_ALPHA)})
    ref = {'system': _system(path), 'emitterName': emitter, 'rendererIndex': 0}
    binding = json.loads(_plain(await call_tool(T + 'GetRendererData', rendererRef=ref))['propertyValues'])['SpriteSizeBinding']
    await call_tool(T + 'SetRendererData', rendererRef=ref, rendererData={'propertyValues': json.dumps(
        {'SpriteSizeBinding': _bound(binding, 'SeenSize'), 'CutoutMode': 'Material', 'BoundingMode': 'BVC_EightVertices',
         'OpacitySourceMode': channel, 'AlphaThreshold': SEEN_RIM})})
    await _compiled(call_tool, path)
    data = json.loads(_plain(await call_tool(T + 'GetRendererData', rendererRef=ref))['propertyValues'])
    if data['CutoutMode'] != 'Material' or not data['SpriteSizeBinding']['bBindingExistsOnSource'] or data['SpriteSizeBinding']['paramMapVariable']['name'] != 'Particles.SeenSize':
        raise RuntimeError('%s: the sprites of %s do not read SeenSize' % (path, emitter))
    cut = (data['CutoutTexture'] or {}).get('refPath'), data['OpacitySourceMode'], round(data['AlphaThreshold'], 4)
    if cut != (_system(texture)['refPath'], channel, SEEN_RIM):
        raise RuntimeError('%s: the outline of %s is of %s' % (path, emitter, cut))
    used = _opacity_channel(data['Material']['refPath'].split('.')[0], texture)
    if used != channel:
        raise RuntimeError('%s: the outline of %s is of %s, and its material uses %s' % (path, emitter, channel, used))


def _sizes(shape, scale):
    """The keys of the fire's size. In the mouth it is the first flame's, and right after it scale times that."""
    keys, mouth = shape['size'], shape['mouth']
    out = 1.8 * mouth
    (t0, v0), (t1, v1) = next((a, b) for a, b in zip(keys, keys[1:]) if a[0] <= out <= b[0])
    grown = [(t, v * scale) for t, v in keys if t > out]
    return [k for k in keys if k[0] <= mouth] + [(out, scale * (v0 + (v1 - v0) * (out - t0) / (t1 - t0)))] + grown


async def build(call_tool, name, scale=None, path=None):
    """scale and path are for trying other sizes on copies."""
    scale, path, shape = scale or breath_scale.BREATH_SCALE, path or SYSTEM_DIR + '/' + name, SHAPES[name]
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.duplicate_asset(SOURCE, path)
    cone = _number('NiagaraFloat', shape['cone'])
    update, spawn = 'ParticleUpdateScript', 'ParticleSpawnScript'
    size = _sizes(shape, scale)
    for emitter, module in COLLISION.items():
        starts = shape.get('collide', COLLISION_START) if emitter in FLAMES else COLLISION_START
        await _set(call_tool, _ref(path, emitter, update, module, 'Collision Enabled', 'A'), _number('NiagaraFloat', starts))
        if emitter in GPU:
            await _set(call_tool, _ref(path, emitter, update, module, 'Kill Occluded Particles'), _number('NiagaraBool', 0))
    await call_tool(T + 'SetRendererData', rendererRef={'system': _system(path), 'emitterName': 'Main_Flame', 'rendererIndex': 1},
                    rendererData={'propertyValues': json.dumps({'DiffuseScale': LIGHT_SCALE, 'SpecularScale': LIGHT_SCALE})})
    materials = _materials(shape.get('fade', {}))
    for emitter, material in materials.items():
        await call_tool(T + 'SetRendererData', rendererRef={'system': _system(path), 'emitterName': emitter, 'rendererIndex': 0},
                        rendererData={'propertyValues': json.dumps({'Material': _system(material)})})
    for emitter in FLAMES:
        await _set(call_tool, _ref(path, emitter, spawn, 'AddVelocity', 'Cone Angle'), cone)
        await _curve(call_tool, _ref(path, emitter, update, 'Color', 'Color', 'ColorCurve'), 'AlphaCurve', FLAME_ALPHA)
        await _curve(call_tool, _ref(path, emitter, update, 'ScaleSpriteSize001', 'Uniform Curve Sprite Scale'), 'Curve', size)
    if 'flight' in shape:
        await _flight(call_tool, path, shape['flight'])
    for emitter in FLAMES + ('Smoke', 'Heat_Haze'):
        await _spread(call_tool, path, emitter, shape['leaves'], scale, shape.get('bend'))
    await _set(call_tool, _ref(path, 'Smoke', spawn, 'AddVelocity', 'Cone Angle'), cone)
    await _set(call_tool, _ref(path, 'Heat_Haze', spawn, 'AddVelocity', 'Cone Angle'), cone)
    await _curve(call_tool, _ref(path, 'Smoke', update, 'Color', 'Color', 'ColorCurve'), 'AlphaCurve', SMOKE_ALPHA)
    await _curve(call_tool, _ref(path, 'Heat_Haze', update, 'ScaleSpriteSize', 'Uniform Curve Sprite Scale'), 'Curve', HAZE_SIZE)
    if 'late' in shape:
        await _late(call_tool, path, shape['late'])
    await _ground_fire(call_tool, path, scale)
    for emitter, keys in shape.get('green', {}).items():
        await _curve(call_tool, _ref(path, emitter, update, 'Color', 'Color', 'ColorCurve'), 'GreenCurve', keys)
    await _soot(call_tool, path, shape.get('soot', SOOT_SHARE))
    if 'floor' in shape:
        await _floor(call_tool, path, shape['floor'], materials['Main_Flame'])
    if 'far' in shape:
        await _far(call_tool, path, shape['far'], materials['Main_Flame'])
    for emitter in SEEN_ONLY if 'late' in shape else ():
        await _only_seen(call_tool, path, emitter)
    for emitter, lights in shape.get('lights', {}).items():
        await _few_lights(call_tool, path, emitter, lights)
    for emitter, glow in GLOW[name].items():
        await _glow(call_tool, path, emitter, glow, shape.get('late') if emitter == 'Main_Flame' else None)
    await _compiled(call_tool, path)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    return path

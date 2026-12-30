# Builds the shock wave of the dragon's Roar attack (spec Q-038) in Content/_BossFight/Dragon: FX/NS_Dragon_RoarBlast bursts at the mouth and holds
# shells of vapour, a shell that bends the picture and a jolt of the screen. FX/NS_Dragon_RoarBlastDust bursts at the root and pushes dust over the
# floor. The cue Cues/GC_Dragon_Roar brings both, with the camera shake Cues/CS_Dragon_Roar. build_dragon_patterns_phase1.py puts the cue on the
# montage, and the roar's sound is a cue of the dragon's voice (build_dragon_sounds.py). The effects of the intro's roar are others (build_dragon_roar_fx.py); this script uses its helpers, sphere, dust textures and M_Dragon_RoarWave.
# Run in the editor with Tools\Editor.ps1 python after build_dragon_roar_fx.py:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# A rerun fills the same assets again.
#
# A cue at a place of its own ignores a socket unless it attaches to it, so NS_Dragon_RoarBlast has to be attached to BreathMuzzle.
# Its particles stay where they burst.
import importlib
import json
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_intro as intro
import build_dragon_patterns_phase1 as patterns
import build_dragon_roar_fx as roar

importlib.reload(roar)
importlib.reload(patterns)
importlib.reload(intro)

CLOUDS, FILAMENTS = '/Game/_ThirdParty/MagicCircles/Textures/T_CloudsNoise', '/Game/_ThirdParty/DarkSoulsFX/Texture/T_FractalNoise'
WAVE_SYSTEM, DUST_SYSTEM = 'NS_Dragon_RoarBlast', 'NS_Dragon_RoarBlastDust'
SHAKE, CUE = 'CS_Dragon_Roar', 'GC_Dragon_Roar'

# --- Values, cm and seconds from the cue.

# The front of the wave: it grows to RadiusMax in ExpandTime, fastest at first. The attack hits everyone within 15 m in the first frame of its
# window (build_dragon_patterns_phase1.py), so the front is 9 m away after 0.05 s and 15 m after 0.09 s. It fades out between FadeFrom and FadeTo.
WAVE = {'RadiusMax': 4500.0, 'ExpandTime': 0.9, 'EaseExponent': 4.0}
FADE = {'FadeFrom': 1500.0, 'FadeTo': 3800.0}

# Shells: how many, and Delay behind each other, each Falloff as strong as the one before.
VAPOR_SHELLS, VAPOR = 4, {'VaporDelay': 0.055, 'VaporFalloff': 0.75, 'VaporIntensity': 2.0}
BEND = {'BendDelay': 0.0, 'BendFalloff': 1.0, 'BendIntensity': 2.0}
SCREEN = {'ScreenDelay': 0.0, 'ScreenFalloff': 1.0, 'ScreenIntensity': 1.0}

# The vapour does not cover the dragon: what stands higher than BodyAbove over the floor, closer than BodyRadius to the mouth, shows through and
# takes only BodyShow of it.
MASK = {'Floor': 0.0, 'BodyAbove': 60.0, 'BodyRadius': 2600.0, 'BodyShow': 0.2}
VAPOR_MATERIAL = {**MASK, 'Brightness': 1.15, 'RimPower': 2.2, 'Film': 0.12, 'NoiseScale': 1.0, 'NoiseLow': 0.24, 'NoiseHigh': 0.66, 'CameraFadeLength': 500.0, 'FloorFade': 120.0}
# The jolt lasts from Rise before the front reaches the camera to Length behind it. It is full within NearDistance of the mouth and gone at FarDistance.
SCREEN_MATERIAL = {'Push': 0.08, 'Ripple': 0.02, 'RippleCount': 5.0, 'Rise': 250.0, 'Length': 1800.0, 'NearDistance': 2000.0, 'FarDistance': 3500.0}
# The dust is thin close to the camera, so that it does not cover the view.
DUST_MATERIAL = {**roar.DUST_MATERIAL, 'CameraFadeFrom': 250.0, 'CameraFadeLength': 700.0}

# Dust is born where the front of the wave is, until SpawnWindow of ExpandTime, and is pushed outward at a part of the front's speed.
DUST = {
    'SpawnWindow': 0.21,
    'DustRate': 1500.0, 'DustPush': 0.16, 'DustSpeedMax': 1900.0, 'DustLift': 60.0, 'DustSize': 200.0, 'DustGrow': 1.7, 'DustLife': 0.9, 'DustOpacity': 0.4, 'DustDrag': 2.6,
    'StreakRate': 1500.0, 'StreakPush': 0.22, 'StreakSpeedMax': 2600.0, 'StreakSize': 200.0, 'StreakGrow': 1.8, 'StreakStretchSpeed': 700.0, 'StreakStretchMax': 4.0, 'StreakLife': 0.8, 'StreakOpacity': 0.6, 'StreakDrag': 3.0,
}

# The shake: an amplitude is in degrees or cm, a frequency in Hz. It is full within the first radius of the dragon's root and gone at the second.
SHAKE_VALUES = {'duration': 0.7, 'blend_in_time': 0.02, 'blend_out_time': 0.6, 'pitch': (1.5, 11.0), 'yaw': (0.8, 9.0), 'roll': (0.7, 7.0), 'z': (12.0, 12.0)}
SHAKE_RADII = (patterns.ROAR_RADIUS, SCREEN_MATERIAL['FarDistance'])

# Before the depth of field, so that the wave bends the vapour and the dust with everything else. Later, the dust would keep the unbent outlines.
TRANSLUCENT = {'blend_mode': unreal.BlendMode.BLEND_TRANSLUCENT, 'shading_model': unreal.MaterialShadingModel.MSM_UNLIT, 'use_translucency_vertex_fog': False,
               'translucency_pass': unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF}


# The part of a pixel that is not the dragon: 0 where the thing behind the effect stands higher than BodyAbove over the floor and closer than BodyRadius to the mouth.
BODY = '''float3 Behind = Eye + (Here - Eye) * (Depth / max(PixelZ, 1));
float Clear = 1 - step(Floor + BodyAbove, Behind.z) * step(length(Behind.xy - Centre.xy), BodyRadius) * (1 - BodyShow);
float Soft = saturate((Depth - PixelZ) / FloorFade) * saturate(PixelZ / CameraLength);
'''


def _body_inputs(g, v):
    return {'Eye': g.node('CameraPositionWS'), 'Here': g.node('WorldPosition'), 'Centre': g.node('ParticlePositionWS'), 'Depth': g.node('SceneDepth'), 'PixelZ': g.node('PixelDepth'),
            'Floor': v['Floor'], 'BodyAbove': v['BodyAbove'], 'BodyRadius': v['BodyRadius'], 'BodyShow': v['BodyShow'], 'FloorFade': v['FloorFade'], 'CameraLength': v['CameraFadeLength']}


def vapor_material():
    g = roar._Graph('M_Dragon_RoarBlastVapor', {**TRANSLUCENT, 'used_with_niagara_mesh_particles': True})
    v = g.values(VAPOR_MATERIAL)
    shell, normal = g.node('DynamicParameter'), g.node('VertexNormalWS')
    texture = g.node('TextureObject', texture=roar.EAL.load_asset(CLOUDS))
    alpha = g.code(BODY + '''float Facing = abs(dot(N, V));
float3 W = pow(abs(N), 4); W /= W.x + W.y + W.z;
float2 Slide = float2(0, Seed);
float A = Texture2DSample(Tex, TexSampler, N.yz * NoiseScale + Slide).r * W.x + Texture2DSample(Tex, TexSampler, N.xz * NoiseScale + Slide).r * W.y + Texture2DSample(Tex, TexSampler, N.xy * NoiseScale + Slide).r * W.z;
float B = Texture2DSample(Fine, FineSampler, N.yz * NoiseScale * 1.7 - Slide).r * W.x + Texture2DSample(Fine, FineSampler, N.xz * NoiseScale * 1.7 - Slide).r * W.y + Texture2DSample(Fine, FineSampler, N.xy * NoiseScale * 1.7 - Slide).r * W.z;
float Cloud = smoothstep(NoiseLow, NoiseHigh, sqrt(A) * 0.5 + sqrt(B) * 0.5);
float Rim = pow(1 - Facing, RimPower) * smoothstep(0, 0.12, Facing);
return saturate((Rim + Film) * Cloud * Intensity) * Clear * Soft;''', 1,
                   {**_body_inputs(g, v), 'N': normal, 'V': g.node('CameraVectorWS'), 'Tex': texture, 'Fine': g.node('TextureObject', texture=roar.EAL.load_asset(FILAMENTS)), 'Seed': (shell, 'Param3'), 'Intensity': (shell, 'Param1'),
                    **{key: v[key] for key in ('NoiseScale', 'NoiseLow', 'NoiseHigh', 'RimPower', 'Film')}})
    return g.finish({'MP_EMISSIVE_COLOR': g.node('Multiply', {'A': g.node('Constant3Vector', constant=unreal.LinearColor(1.0, 0.97, 0.93, 1)), 'B': v['Brightness']}), 'MP_OPACITY': alpha}).get_name()


def screen_material():
    # The screen's own jolt as the wave passes the camera. The particle is a plane that this material lays over the whole view, so it lives and
    # dies with the effect: nothing is left on the camera when the dragon dies or the fight starts again. Param2 is the wave's radius.
    g = roar._Graph('M_Dragon_RoarBlastScreen', {
        'blend_mode': unreal.BlendMode.BLEND_TRANSLUCENT, 'two_sided': True, 'disable_depth_test': True, 'refraction_depth_bias': -100000.0, 'refraction_method': unreal.RefractionMode.RM_2D_OFFSET,
        'refraction_coverage_mode': unreal.RefractionCoverageMode.RCM_COVERAGE_IGNORED, 'translucency_pass': unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF,
        'use_translucency_vertex_fog': False, 'used_with_niagara_mesh_particles': True})
    v = g.values(SCREEN_MATERIAL)
    eye, shell, mouth = g.node('CameraPositionWS'), g.node('DynamicParameter'), g.node('ParticlePositionWS')
    place = g.code('''float2 C = (UV - 0.5) * 2.2;
float2 Half = float2(1 / ResolvedView.ViewToClip[0][0], 1 / ResolvedView.ViewToClip[1][1]);
return Eye + 60 * (ResolvedView.ViewForward + ResolvedView.ViewRight * C.x * Half.x + ResolvedView.ViewUp * C.y * Half.y) - Here;''', 3,
                   {'UV': g.node('TextureCoordinate'), 'Eye': eye, 'Here': g.node('WorldPosition', world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)})
    offset = g.code('''float3 To = Mouth - Eye;
float Away = length(To);
float Past = Radius - Away;
float Pulse = smoothstep(-Rise, 0, Past) * pow(saturate(1 - Past / Length), 2) * (1 - smoothstep(NearDistance, FarDistance, Away));
float3 Seen = float3(dot(To, ResolvedView.ViewRight), dot(To, ResolvedView.ViewUp), dot(To, ResolvedView.ViewForward));
float2 Lens = float2(ResolvedView.ViewToClip[0][0], ResolvedView.ViewToClip[1][1]);
float2 Centre = clamp(Seen.xy / max(Seen.z, 0.3 * Away) * Lens, -1.5, 1.5);
float2 At = (UV - 0.5) * float2(2, -2);
float2 D = At - Centre;
float Aspect = Lens.y / Lens.x;
float L = length(D * float2(Aspect, 1)) / Aspect;
float Edge = saturate((1 - max(abs(At.x), abs(At.y))) * 8);
float Wave = sin(6.2832 * RippleCount * (L - Past / Length * 1.5));
float2 Move = -D * Push + D / max(L, 0.05) * Wave * Ripple * Edge;
float EngineScale = 0.00023 * ResolvedView.ViewSizeAndInvSize.x * ResolvedView.ResolutionFractionAndInv.y;
return Move * 0.5 / EngineScale * Pulse * Intensity;''', 2,
                    {'Mouth': mouth, 'Eye': eye, 'Radius': (shell, 'Param2'), 'Intensity': (shell, 'Param1'), 'UV': (g.node('ScreenPosition'), 'ViewportUV'),
                     **{key: v[key] for key in SCREEN_MATERIAL}})
    clear = g.node('SubstrateUnlitBSDF', {'EmissiveColor': g.node('Constant3Vector', constant=unreal.LinearColor(0, 0, 0, 1)),
                                          'TransmittanceColor': g.node('Constant3Vector', constant=unreal.LinearColor(1, 1, 1, 1))})
    return g.finish({'MP_FRONT_MATERIAL': clear, 'MP_REFRACTION': offset, 'MP_WORLD_POSITION_OFFSET': place}).get_name()


def dust_material(name, texture):
    g = roar._Graph(name, {**TRANSLUCENT, 'used_with_niagara_sprites': True})
    v = g.values(DUST_MATERIAL)
    cell, particle = g.node('ParticleSubUV', texture=roar.EAL.load_asset(roar.TEXTURES + '/' + texture), blend=True), g.node('ParticleColor')
    grey = g.node('Desaturation', {'': g.node('Multiply', {'A': (cell, 'RGB'), 'B': (particle, 'RGB')}), 'Fraction': v['Desaturate']})
    alpha = g.code('return Cell * Alpha * Soft * saturate((PixelZ - From) / Length);', 1,
                   {'Cell': (cell, 'A'), 'Alpha': (particle, 'A'), 'Soft': g.node('DepthFade', {'FadeDistance': v['FadeDistance']}), 'PixelZ': g.node('PixelDepth'), 'From': v['CameraFadeFrom'], 'Length': v['CameraFadeLength']})
    return g.finish({'MP_EMISSIVE_COLOR': g.node('Multiply', {'A': grey, 'B': v['Brightness']}), 'MP_OPACITY': alpha}).get_name()


# --- Niagara

def _reach(age):
    return 'User.RadiusMax * (1.0 - pow(1.0 - saturate((%s) / User.ExpandTime), User.EaseExponent))' % age


def _thin(radius):
    return '(1.0 - %s)' % roar._smooth('User.FadeFrom', 'User.FadeTo', radius)


async def _shells(s, emitter, material, count, mesh=roar.MESHES + '/SM_Dragon_RoarSphere', scale=None, share=0.4):
    # count particles that carry the wave: a mesh of radius 100 that grows with it, or one of the fixed scale.
    # share: the part of ExpandTime after which a shell is gone. With WAVE and FADE, a shell has faded out at 0.37.
    def user(name):
        return 'User.' + emitter + name

    await s.add(emitter, 'UpwardMeshBurst')
    await s.remove_modules(emitter, 'ParticleSpawnScript', ('AddVelocity', 'InitialMeshOrientation'))
    await s.remove_modules(emitter, 'ParticleUpdateScript', ('GravityForce', 'UpdateMeshOrientation', 'Drag', 'ScaleColor', 'ScaleMeshSize'))
    await s.set(emitter, 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', {'Spawn Count': roar._number(count, '/Script/Niagara.NiagaraInt32')})
    await s.set(emitter, 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': roar.SELF, 'Loop Behavior': roar.ONCE})
    life = roar._hlsl('User.ExpandTime * %.2f + %s * %d.0' % (share, user('Delay'), count - 1))
    await s.set(emitter, 'ParticleSpawnScript', 'InitializeParticle', {'Lifetime Min': life, 'Lifetime Max': life, 'Mesh Uniform Scale Min': roar._number(0.001), 'Mesh Uniform Scale Max': roar._number(0.001)})
    shell = '(float(Particles.UniqueID) - {0}.0 * floor(float(Particles.UniqueID) / {0}.0))'.format(count)
    radius = _reach('Particles.Age - %s * %s' % (shell, user('Delay')))
    intensity = '%s * pow(%s, %s) * saturate((%s) / 150.0) * %s' % (user('Intensity'), user('Falloff'), shell, radius, _thin(radius))
    await s.write(emitter, 'ParticleSpawnScript', [('Particles.DynamicMaterialParameter', roar.VECTOR4, 'float4(0, 0, 0, 0)')])
    await s.write(emitter, 'ParticleUpdateScript', [('Particles.Scale', roar.VECTOR3, scale or 'float3(1, 1, 1) * max(%s, 1.0) / 100.0' % radius),
                                                    ('Particles.DynamicMaterialParameter', roar.VECTOR4, 'float4(%s, %s, %s * 0.37, 0)' % (intensity, radius, shell))])
    renderer = await s.call(roar.T + 'GetRendererData', rendererRef={'system': s.ref, 'emitterName': emitter, 'rendererIndex': 0})
    entry = json.loads(renderer['propertyValues'])['Meshes'][0]
    entry['mesh'] = {'refPath': mesh + '.' + mesh.split('/')[-1]}
    await s.render(emitter, {'Meshes': [entry], 'bOverrideMaterials': True, 'OverrideMaterials': [{'explicitMat': {'refPath': material + '.' + material.split('/')[-1]}}]}, ('ScaleBinding', 'DynamicMaterialBinding'))


async def wave_system(call_tool):
    s = roar._System(call_tool, WAVE_SYSTEM)
    await s.reset({**WAVE, **FADE, **VAPOR, **BEND, **SCREEN})
    await _shells(s, 'Bend', roar.MATERIALS + '/M_Dragon_RoarWave', 1)
    await _shells(s, 'Vapor', roar.MATERIALS + '/M_Dragon_RoarBlastVapor', VAPOR_SHELLS)
    # The plane's scale is only its bounds: the material lays it over the view.
    await _shells(s, 'Screen', roar.MATERIALS + '/M_Dragon_RoarBlastScreen', 1, '/Engine/BasicShapes/Plane', 'float3(40.0, 40.0, 1.0)', 0.6)
    return await s.finish(1000.0, 0.3)


async def dust_system(call_tool):
    s = roar._System(call_tool, DUST_SYSTEM)
    await s.reset({**WAVE, **DUST})
    for layer, material in (('Dust', 'M_Dragon_RoarBlastDust'), ('Streak', 'M_Dragon_RoarBlastDustStreak')):
        await roar._dust_layer(s, layer)
        # The layer's own duration is that of the intro's dust. This one is over when the last dust is born.
        await s.set(layer, 'EmitterUpdateScript', 'EmitterState', {'Loop Duration': roar._number(0.3)})
        look, bindings = s.renderers[layer]
        await s.render(layer, {**look, 'Material': {'refPath': '%s/%s.%s' % (roar.MATERIALS, material, material)}}, bindings)
    return await s.finish(1200.0, 0.4)


def cue():
    def fill(notify):
        effects = unreal.GameplayCueNotify_BurstEffects()
        effects.import_text('(BurstParticles=(%s,%s),BurstCameraShake=(CameraShake="%s.%s_C",ShakeScale=1.0,bPlayInWorld=True,WorldInnerRadius=%f,WorldOuterRadius=%f,WorldFalloffExponent=1.0))' % (
            patterns.particle(roar.FX + '/' + WAVE_SYSTEM, patterns.MUZZLE, True), patterns.particle(roar.FX + '/' + DUST_SYSTEM, 'Root'), patterns.CUES + '/' + SHAKE, SHAKE, *SHAKE_RADII))
        notify.set_editor_property('burst_effects', effects)

    blueprint = patterns.cue_notify(CUE, unreal.GameplayCueNotify_Burst, 'GameplayCue.Dragon.Roar', fill)
    return roar.EAL.save_loaded_asset(blueprint, False)


async def build(call_tool):
    return {'materials': [vapor_material(), screen_material(), dust_material('M_Dragon_RoarBlastDust', 'T_Dragon_RoarDust'),
                          dust_material('M_Dragon_RoarBlastDustStreak', 'T_Dragon_RoarDustStreak')],
            'wave': await wave_system(call_tool), 'dust': await dust_system(call_tool),
            'shake': intro.build_shake(patterns.CUES, SHAKE, SHAKE_VALUES), 'cue': cue()}

# Builds the effects of the roar in the dragon's intro (Q-028) in Content/_BossFight/Dragon: a refraction
# wavefront that grows from the mouth (NS_Dragon_RoarWave), low dust on the floor (NS_Dragon_RoarDust), a screen ripple for the camera
# (M_Dragon_RoarRipple, which build_dragon_intro.py puts on the roar's camera and drives) and the two cues that hold the systems.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built, then build_dragon_intro.py:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# A rerun fills the same assets again. The textures come from the generated sources (shared_sources.py).
#
# The first versions were drafts of 2026-12-12 in Content/_BossFight/Scratch/Roar. The user chose the parts on 2026-12-22.
import asyncio
import importlib
import json
import math
import os
import sys

import unreal

EAL, MEL, AT = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.AssetToolsHelpers.get_asset_tools()
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
if PROJECT + 'SourceArt/Authoring' not in sys.path:
    sys.path.insert(0, PROJECT + 'SourceArt/Authoring')
import shared_sources

importlib.reload(shared_sources)
SOURCES = ['DragonRoar/T_Dragon_RoarDust.png', 'DragonRoar/T_Dragon_RoarDustStreak.png']
D = '/Game/_BossFight/Dragon'
TEXTURES, MATERIALS, MESHES, FX, CUES = D + '/Textures', D + '/Materials', D + '/Meshes', D + '/FX', D + '/Cues'
T = 'NiagaraToolsets.NiagaraToolset_System.'

# --- Values

# The wavefront: three shells, one behind the other, that grow to RadiusMax in ExpandTime, fast at first. Intensity scales the refraction.
WAVE_USER = {'RadiusMax': 4500.0, 'ExpandTime': 1.5, 'EaseExponent': 3.0, 'ShellDelay': 0.07, 'ShellRadiusScale': 0.93, 'ShellFalloff': 0.6,
             'FadeInFraction': 0.06, 'FadeOutStart': 0.45, 'Intensity': 1.0}
SHELLS = 3
# Strength is how far a shell pushes the picture, as a part of the shell's own size on the screen. At 0.09 and more the dragon's chest swells,
# and at 0.015 the wave can hardly be seen. A shell is gone when it is this close to the camera (CameraFadeLength, cm).
WAVE_MATERIAL = {'Strength': 0.05, 'CameraFadeLength': 600.0}

# The dust: Dust is low puffs, Streak lies flat on the floor. They are born on a ring that grows as the wavefront does, but
# only to RadiusMax, so the dust stays at the feet.
DUST_USER = {
    'RadiusMax': 1800.0, 'ExpandTime': 1.0, 'EaseExponent': 3.0, 'SpawnWindow': 0.85,
    'DustRate': 300.0, 'DustPush': 0.30, 'DustSpeedMax': 900.0, 'DustLift': 30.0, 'DustSize': 200.0, 'DustGrow': 1.6, 'DustLife': 0.9, 'DustOpacity': 0.25,
    'DustDrag': 2.5,
    'StreakRate': 250.0, 'StreakPush': 0.45, 'StreakSpeedMax': 1200.0, 'StreakSize': 220.0, 'StreakGrow': 2.0, 'StreakStretchSpeed': 800.0,
    'StreakStretchMax': 3.0, 'StreakLife': 0.8, 'StreakOpacity': 0.5, 'StreakDrag': 3.0,
}
DUST_LAYERS = ('Dust', 'Streak')
# build_dragon_dive_fx.py copies these two into the materials of the dive slam. Run its dust_materials() too after a change here.
DUST_MATERIAL = {'Brightness': 0.85, 'Desaturate': 0.2, 'FadeDistance': 30.0}
STREAK_MATERIAL = {**DUST_MATERIAL, 'FadeDistance': 10.0}

# The ripple at its full Pulse. Push and Blur are parts of the screen, away from the mouth. Contrast darkens what is below Middle and brightens what
# is above it. Middle is near the mean of the roar's cut in the arena (0.25 of the display value), so the picture as a whole keeps its brightness.
# Keep Contrast below 1 / (4 * (1 - Middle)), or the bright parts turn over at the peak.
RIPPLE_MATERIAL = {'Push': 0.035, 'Blur': 0.02, 'Contrast': 0.35, 'Middle': 0.3}
RIPPLE_TAPS = 6

WAVE_CUE, DUST_CUE = 'GameplayCue.Dragon.IntroRoarWave', 'GameplayCue.Dragon.IntroRoarDust'


# --- Textures and the mesh

def _import(filename, folder, name):
    task = unreal.AssetImportTask()
    for key, value in {'filename': filename, 'destination_path': folder, 'destination_name': name, 'replace_existing': True, 'automated': True, 'save': False}.items():
        task.set_editor_property(key, value)
    AT.import_asset_tasks([task])
    asset = EAL.load_asset(folder + '/' + name)
    if not asset:
        raise RuntimeError('could not import ' + filename)
    return asset


def _texture(source, srgb, compression):
    name = os.path.splitext(os.path.basename(source))[0]
    texture = _import(source, TEXTURES, name)
    texture.set_editor_property('srgb', srgb)
    texture.set_editor_property('compression_settings', compression)
    EAL.save_loaded_asset(texture, False)
    return texture


def textures():
    settings = unreal.TextureCompressionSettings
    return [_texture(source, True, settings.TC_DEFAULT) for source in shared_sources.generated(SOURCES)]


def sphere():
    # Radius 100 cm: a particle's scale is its radius / 100. U goes once around, V from the top to the bottom.
    around_count, down_count = 96, 48
    path = PROJECT + 'Saved/SM_Dragon_RoarSphere.obj'
    with open(path, 'w') as out:
        for j in range(down_count + 1):
            for i in range(around_count + 1):
                down, around = math.pi * j / down_count, 2.0 * math.pi * i / around_count
                x, y, z = math.sin(down) * math.cos(around), math.sin(down) * math.sin(around), math.cos(down)
                # OBJ is Y-up. The importer turns it.
                out.write('v %.4f %.4f %.4f\nvt %.5f %.5f\nvn %.5f %.5f %.5f\n' % (x * 100.0, z * 100.0, -y * 100.0, i / around_count, 1.0 - j / down_count, x, z, -y))
        for j in range(down_count):
            for i in range(around_count):
                a = j * (around_count + 1) + i + 1
                b, c, d = a + 1, a + around_count + 1, a + around_count + 2
                for face in ([(a, b, d)] if j > 0 else []) + ([(a, d, c)] if j < down_count - 1 else []):
                    out.write('f %s\n' % ' '.join('%d/%d/%d' % (p, p, p) for p in face))
    mesh = _import(path, MESHES, 'SM_Dragon_RoarSphere')
    os.remove(path)
    nanite = mesh.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled', False)
    mesh.set_editor_property('nanite_settings', nanite)
    EAL.save_loaded_asset(mesh, False)
    return mesh.get_num_triangles(0)


# --- Materials

class _Graph:
    def __init__(self, name, settings, folder=MATERIALS):
        path = folder + '/' + name
        if EAL.does_asset_exist(path):
            self.material = EAL.load_asset(path)
            MEL.delete_all_material_expressions(self.material)
        else:
            self.material = AT.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        for key, value in settings.items():
            self.material.set_editor_property(key, value)

    def node(self, kind, inputs=None, **values):
        node = MEL.create_material_expression(self.material, getattr(unreal, 'MaterialExpression' + kind), 0, 0)
        for key, value in values.items():
            node.set_editor_property(key, value)
        for pin, source in (inputs or {}).items():
            self.connect(source, node, pin)
        return node

    @staticmethod
    def connect(source, node, pin):
        source, output = source if isinstance(source, tuple) else (source, '')
        if not MEL.connect_material_expressions(source, output, node, pin):
            raise RuntimeError('cannot connect %s.%s to %s.%s' % (source.get_name(), output, node.get_name(), pin))

    def values(self, table):
        return {name: self.node('ScalarParameter', parameter_name=name, default_value=value) for name, value in table.items()}

    def code(self, code, output, inputs):
        node = self.node('Custom', output_type=getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT%d' % output), code=code)
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        node.set_editor_property('inputs', pins)
        for name, source in inputs.items():
            self.connect(source, node, name)
        return node

    def finish(self, outputs):
        for prop, source in outputs.items():
            source, output = source if isinstance(source, tuple) else (source, '')
            if not MEL.connect_material_property(source, output, getattr(unreal.MaterialProperty, prop)):
                raise RuntimeError('cannot connect ' + prop)
        MEL.layout_material_expressions(self.material)
        MEL.recompile_material(self.material)
        EAL.save_loaded_asset(self.material, False)
        return self.material


def wave_material():
    # The refraction is an offset on the screen: a smooth ring that is zero in the middle and at the rim of the shell. Only the near half of
    # the shell draws, over everything. The far half would push the other way, and where something hides it the picture would jump, so that
    # the wing edges break into pieces. The depth bias keeps the engine from leaving out what stands in front of the shell, which does the
    # same. EngineScale takes back the engine's factor (DistortionCommon.ush), which grows with the resolution. Param1 of the particle is the shell's intensity, Param2 its radius.
    g = _Graph('M_Dragon_RoarWave', {
        'blend_mode': unreal.BlendMode.BLEND_TRANSLUCENT, 'two_sided': False, 'disable_depth_test': True, 'refraction_depth_bias': -100000.0, 'refraction_method': unreal.RefractionMode.RM_2D_OFFSET,
        'refraction_coverage_mode': unreal.RefractionCoverageMode.RCM_COVERAGE_IGNORED, 'translucency_pass': unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF,
        'use_translucency_vertex_fog': False, 'used_with_niagara_mesh_particles': True})
    v = g.values(WAVE_MATERIAL)
    shell = g.node('DynamicParameter')
    normal = g.node('VertexNormalWS')
    view_normal = g.node('Transform', {'': normal}, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                         transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_VIEW)
    away = g.node('Distance', {'A': g.node('ParticlePositionWS'), 'B': g.node('CameraPositionWS')})
    offset = g.code('''float Out = saturate(1 - Facing * Facing);
float Ring = 10.9 * Out * (1 - Out) * (1 - Out);
float Size = min(Radius / sqrt(max(Away * Away - Radius * Radius, 1)), 1);
float2 Screen = 0.5 * float2(1, ResolvedView.ViewToClip[1][1] / ResolvedView.ViewToClip[0][0]);
float EngineScale = 0.00023 * ResolvedView.ViewSizeAndInvSize.x * ResolvedView.ResolutionFractionAndInv.y;
return ViewNormal.xy * Screen / EngineScale * (Ring * Size * Strength * Intensity * saturate((Away - Radius) / CameraLength));''', 2,
                    {'Facing': g.node('DotProduct', {'A': normal, 'B': g.node('CameraVectorWS')}), 'Radius': (shell, 'Param2'), 'Away': away, 'ViewNormal': view_normal,
                     'Strength': v['Strength'], 'Intensity': (shell, 'Param1'), 'CameraLength': v['CameraFadeLength']})
    clear = g.node('SubstrateUnlitBSDF', {'EmissiveColor': g.node('Constant3Vector', constant=unreal.LinearColor(0, 0, 0, 1)),
                                          'TransmittanceColor': g.node('Constant3Vector', constant=unreal.LinearColor(1, 1, 1, 1))})
    return g.finish({'MP_FRONT_MATERIAL': clear, 'MP_REFRACTION': offset}).get_name()


def _dust_material(name, texture, values, folder=MATERIALS):
    # With CameraFadeFrom and CameraFadeLength in values, the dust is gone up to CameraFadeFrom cm in front of the camera and whole
    # CameraFadeLength cm behind that.
    g = _Graph(name, {'blend_mode': unreal.BlendMode.BLEND_TRANSLUCENT, 'shading_model': unreal.MaterialShadingModel.MSM_UNLIT, 'used_with_niagara_sprites': True}, folder)
    v = g.values(values)
    cell = g.node('ParticleSubUV', texture=EAL.load_asset(TEXTURES + '/' + texture), blend=True)
    particle = g.node('ParticleColor')
    grey = g.node('Desaturation', {'': g.node('Multiply', {'A': (cell, 'RGB'), 'B': (particle, 'RGB')}), 'Fraction': v['Desaturate']})
    alpha = g.node('Multiply', {'A': (cell, 'A'), 'B': (particle, 'A')})
    opacity = g.node('Multiply', {'A': alpha, 'B': g.node('DepthFade', {'FadeDistance': v['FadeDistance']})})
    if 'CameraFadeFrom' in v:
        near = g.code('return saturate((PixelZ - From) / Length);', 1, {'PixelZ': g.node('PixelDepth'), 'From': v['CameraFadeFrom'], 'Length': v['CameraFadeLength']})
        opacity = g.node('Multiply', {'A': opacity, 'B': near})
    return g.finish({'MP_EMISSIVE_COLOR': g.node('Multiply', {'A': grey, 'B': v['Brightness']}), 'MP_OPACITY': opacity})


def dust_materials():
    return [_dust_material('M_Dragon_RoarDust', 'T_Dragon_RoarDust', DUST_MATERIAL).get_name(),
            _dust_material('M_Dragon_RoarDustStreak', 'T_Dragon_RoarDustStreak', STREAK_MATERIAL).get_name()]


def ripple_material():
    # Pulse goes from 0 to 1 and back as the wavefront passes the camera. Mouth is the way from the middle of the screen to the mouth, in
    # half widths of the screen, x to the right and y up. The intro's sequence keys both.
    path = MATERIALS + '/MPC_Dragon_RoarRipple'
    if EAL.does_asset_exist(path):
        collection = EAL.load_asset(path)
    else:
        collection = AT.create_asset('MPC_Dragon_RoarRipple', MATERIALS, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
        pulse, mouth = unreal.CollectionScalarParameter(), unreal.CollectionVectorParameter()
        pulse.set_editor_property('parameter_name', 'Pulse')
        mouth.set_editor_property('parameter_name', 'Mouth')
        collection.set_editor_property('scalar_parameters', [pulse])
        collection.set_editor_property('vector_parameters', [mouth])
        EAL.save_loaded_asset(collection, False)

    g = _Graph('M_Dragon_RoarRipple', {'material_domain': unreal.MaterialDomain.MD_POST_PROCESS,
                                       'blendable_location': unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING})
    v = g.values(RIPPLE_MATERIAL)
    pulse = g.node('CollectionParameter', collection=collection, parameter_name='Pulse')
    mouth = g.node('CollectionParameter', collection=collection, parameter_name='Mouth')
    uv = (g.node('ScreenPosition'), 'ViewportUV')
    away = g.code('return UV - (0.5 + 0.5 * Mouth.xy * float2(1, -Size.x / Size.y));', 2, {'UV': uv, 'Mouth': mouth, 'Size': g.node('ViewSize')})
    total = None
    for index in range(RIPPLE_TAPS):
        tap = g.code('return UV - Away * Pulse * (Push + Blur * %.3f);' % (index / (RIPPLE_TAPS - 1)), 2,
                     {'UV': uv, 'Away': away, 'Pulse': pulse, 'Push': v['Push'], 'Blur': v['Blur']})
        color = (g.node('SceneTexture', {'UVs': tap}, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0), 'Color')
        total = g.node('Add', {'A': total, 'B': color}) if total else color
    # The change is zero at black and at white, so the dark wings are not cut to black (Q-134).
    result = g.code('float3 Color = saturate(Total.rgb / %d.0);\nreturn Color + 4 * Color * (1 - Color) * (Color - Middle) * Contrast * Pulse;' % RIPPLE_TAPS, 3,
                    {'Total': total, 'Contrast': v['Contrast'], 'Middle': v['Middle'], 'Pulse': pulse})
    return g.finish({'MP_EMISSIVE_COLOR': result}).get_name()


# --- Niagara. The particle scripts run on the CPU, whose compiler has no %, fmod, step or smoothstep.

FLOAT, VECTOR2, VECTOR3, VECTOR4 = '/Script/Niagara.NiagaraFloat', '/Script/CoreUObject.Vector2f', '/Script/CoreUObject.Vector3f', '/Script/CoreUObject.Vector4f'
COLOR = '/Script/CoreUObject.LinearColor'


def _number(value, kind=FLOAT):
    return {'struct': {'refPath': kind}, 'value': {'value': value}}


def _hlsl(expression):
    return {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'}, 'value': {'hlslExpression': expression}}


def _option(enum, entry, label):
    return {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum'},
            'value': {'enum': {'refPath': '/Niagara/Enums/%s.%s' % (enum, enum)}, 'enumName': '%s::%s' % (enum, entry), 'displayName': label}}


SELF, ONCE = _option('ENiagaraEmitterLifeCycleMode', 'NewEnumerator1', 'Self'), _option('ENiagara_EmitterStateOptions', 'NewEnumerator1', 'Once')


def _smooth(start, end, x):
    u = 'saturate((%s - (%s)) / ((%s) - (%s)))' % (x, start, end, start)
    return '(%s * %s * (3.0 - 2.0 * %s))' % (u, u, u)


def _random(index):
    return 'frac(sin((float(Particles.UniqueID) + 1.0) * %.4f) * 43758.5453)' % (12.9898 + 7.31 * index)


class _System:
    def __init__(self, call_tool, name, folder=FX):
        self.call, self.name, self.folder, self.path = call_tool, name, folder, folder + '/' + name
        self.ref = {'refPath': self.path + '.' + name}
        self.written, self.renderers = [], {}

    async def reset(self, user):
        # An existing system keeps its asset, because a cue points at it, and loses its emitters.
        if not EAL.does_asset_exist(self.path):
            await self.call(T + 'CreateNiagaraSystem', assetName=self.name, assetPath=self.folder, templateSystem={'refPath': '/Niagara/DefaultAssets/DefaultSystem.DefaultSystem'})
        for emitter in (await self.call(T + 'GetSystemSummary', system=self.ref))['emitters']:
            await self.call(T + 'RemoveEmitter', emitterRef={'system': self.ref, 'emitterName': emitter['emitterName']})
        await self.call(T + 'AddUserVariables', system=self.ref, variablesToAdd=[
            {'name': 'User.' + key, 'type': {'classStructOrEnum': {'refPath': FLOAT}}, 'defaultValue': _number(value)} for key, value in user.items()])

    async def add(self, emitter, template):
        await self.call(T + 'AddEmitter', system=self.ref, templateEmitter={'refPath': '/Niagara/DefaultAssets/Templates/Emitters/%s.%s' % (template, template)}, emitterName=emitter)
        await self.call(T + 'SetEmitterData', emitterRef={'system': self.ref, 'emitterName': emitter},
                        emitterData={'propertyValues': json.dumps({'bRequiresPersistentIDs': True, 'bLocalSpace': False})})

    def _module(self, emitter, script, module):
        return {'system': self.ref, 'emitterName': emitter, 'scriptName': script, 'moduleName': module}

    async def add_module(self, emitter, script, path):
        await self.call(T + 'AddModule', moduleLocationRef={'system': self.ref, 'emitterName': emitter, 'scriptName': script}, moduleAsset={'refPath': path + '.' + path.split('/')[-1]})

    async def remove_modules(self, emitter, script, modules):
        for module in modules:
            await self.call(T + 'RemoveModule', moduleRef=self._module(emitter, script, module))

    async def set(self, emitter, script, module, values):
        for name, value in values.items():
            await self.call(T + 'SetStackInputData', stackInputRef={**self._module(emitter, script, module), 'inputNameStack': [name]}, inputData=value)
            # This waits for the compile. An edit during a compile can be left out of the system.
            await self.call(T + 'GetSystemCompileState', system=self.ref)

    async def write(self, emitter, script, entries):
        added = await self.call(T + 'AddSetParametersModule', moduleLocationRef={'system': self.ref, 'emitterName': emitter, 'scriptName': script},
                                parameters=[{'variable': {'name': name, 'type': {'classStructOrEnum': {'refPath': kind}}}} for name, kind, _ in entries])
        await self.set(emitter, script, added['moduleName'], {name: _hlsl(expression) for name, _, expression in entries})
        self.written.append(self._module(emitter, script, added['moduleName']))

    async def render(self, emitter, values, bindings):
        self.renderers[emitter] = (values, bindings)
        await self.call(T + 'SetRendererData', rendererRef={'system': self.ref, 'emitterName': emitter, 'rendererIndex': 0}, rendererData={'propertyValues': json.dumps(values)})

    async def _compile(self):
        EAL.save_asset(self.path, only_if_is_dirty=False)
        for _ in range(60):
            state = await self.call(T + 'GetSystemCompileState', system=self.ref)
            if not state['bIsCompiling'] and not state['bIsStale']:
                break
            await asyncio.sleep(1.0)
        errors = [event['message'] for script in state['scripts'] for event in script['compileEvents'] if event['severity'] == 'Error']
        if errors or state['bIsCompiling'] or state['bIsStale']:
            raise RuntimeError('%s does not compile: %s' % (self.name, errors[:3]))

    async def finish(self, radius, seconds=1.0, height=5000.0):
        # A compile that starts between two edits leaves the later ones out and still says that it is up to date. Turning the modules off and
        # on brings a new one. The size of the system after some seconds shows whether the expressions run.
        for module in self.written:
            for enabled in (False, True):
                await self._compile()
                await self.call(T + 'SetModuleEnabled', moduleRef=module, bEnabled=enabled)
        await self._compile()
        # A renderer reads only the values that the compiled spawn script knows, so every value that it needs is also written there.
        for emitter, (values, bindings) in self.renderers.items():
            await self.render(emitter, values, bindings)
        await self._compile()
        for emitter, (_, bindings) in self.renderers.items():
            data = await self.call(T + 'GetRendererData', rendererRef={'system': self.ref, 'emitterName': emitter, 'rendererIndex': 0})
            values = json.loads(data['propertyValues'])
            missing = [name for name in bindings if not values[name]['bBindingExistsOnSource']]
            if missing:
                raise RuntimeError('%s %s draws without %s' % (self.name, emitter, missing))
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        component = unreal.NiagaraFunctionLibrary.spawn_system_at_location(world, EAL.load_asset(self.path), unreal.Vector(0.0, 0.0, height), auto_destroy=False)
        component.advance_simulation(round(60 * seconds), 1.0 / 60.0)
        size = unreal.SystemLibrary.get_component_bounds(component)[2]
        component.destroy_component(component)
        if size < radius:
            raise RuntimeError('%s is only %.0f cm in size after %.1f s' % (self.name, size, seconds))
        EAL.save_asset(self.path, only_if_is_dirty=False)
        return round(size)


async def wave_system(call_tool):
    s = _System(call_tool, 'NS_Dragon_RoarWave')
    await s.reset(WAVE_USER)
    await s.add('Wavefront', 'UpwardMeshBurst')
    await s.remove_modules('Wavefront', 'ParticleSpawnScript', ('AddVelocity', 'InitialMeshOrientation'))
    await s.remove_modules('Wavefront', 'ParticleUpdateScript', ('GravityForce', 'UpdateMeshOrientation', 'Drag', 'ScaleColor', 'ScaleMeshSize'))
    await s.set('Wavefront', 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', {'Spawn Count': _number(SHELLS, '/Script/Niagara.NiagaraInt32')})
    await s.set('Wavefront', 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': SELF, 'Loop Behavior': ONCE})
    life = _hlsl('User.ExpandTime + User.ShellDelay * %d.0' % (SHELLS + 1))
    await s.set('Wavefront', 'ParticleSpawnScript', 'InitializeParticle', {'Lifetime Min': life, 'Lifetime Max': life, 'Mesh Uniform Scale Min': _number(0.001),
                                                                           'Mesh Uniform Scale Max': _number(0.001)})
    shell = '(float(Particles.UniqueID) - {0}.0 * floor(float(Particles.UniqueID) / {0}.0))'.format(SHELLS)
    age = 'saturate((Particles.Age - %s * User.ShellDelay) / User.ExpandTime)' % shell
    radius = 'User.RadiusMax * pow(User.ShellRadiusScale, %s) * (1.0 - pow(1.0 - %s, User.EaseExponent))' % (shell, age)
    intensity = 'User.Intensity * pow(User.ShellFalloff, %s) * %s * (1.0 - %s)' % (shell, _smooth('0.0', 'User.FadeInFraction', age), _smooth('User.FadeOutStart', '1.0', age))
    await s.write('Wavefront', 'ParticleSpawnScript', [('Particles.DynamicMaterialParameter', VECTOR4, 'float4(0, 0, 0, 0)')])
    await s.write('Wavefront', 'ParticleUpdateScript', [('Particles.Scale', VECTOR3, 'float3(1, 1, 1) * max(%s, 1.0) / 100.0' % radius),
                                                        ('Particles.DynamicMaterialParameter', VECTOR4, 'float4(%s, %s, 0, 0)' % (intensity, radius))])
    renderer = await call_tool(T + 'GetRendererData', rendererRef={'system': s.ref, 'emitterName': 'Wavefront', 'rendererIndex': 0})
    mesh = json.loads(renderer['propertyValues'])['Meshes'][0]
    mesh['mesh'] = {'refPath': MESHES + '/SM_Dragon_RoarSphere.SM_Dragon_RoarSphere'}
    await s.render('Wavefront', {'Meshes': [mesh], 'bOverrideMaterials': True, 'OverrideMaterials': [{'explicitMat': {'refPath': MATERIALS + '/M_Dragon_RoarWave.M_Dragon_RoarWave'}}]},
                   ('ScaleBinding', 'DynamicMaterialBinding'))
    return await s.finish(WAVE_USER['RadiusMax'])


async def _dust_layer(s, layer):
    def user(name):
        return 'User.' + layer + name

    ring_age = 'saturate(Emitter.Age / User.ExpandTime)'
    ring = 'User.RadiusMax * (1.0 - pow(1.0 - %s, User.EaseExponent))' % ring_age
    ring_speed = 'User.RadiusMax * User.EaseExponent * pow(1.0 - %s, User.EaseExponent - 1.0) / User.ExpandTime' % ring_age
    angle = '(%s * 6.2831853)' % _random(1)
    out = 'float3(cos(%s), sin(%s), 0.0)' % (angle, angle)
    flat = layer == 'Streak'
    height = '3.0' if flat else _random(3) + ' * 30.0'
    lift = '0.0' if flat else 'User.DustLift * (0.3 + %s)' % _random(5)
    width = '%s * (0.6 + 0.8 * %s)' % (user('Size'), _random(8))

    await s.add(layer, 'Minimal')
    await s.add_module(layer, 'EmitterUpdateScript', '/Niagara/Modules/Emitter/SpawnRate')
    await s.add_module(layer, 'ParticleUpdateScript', '/Niagara/Modules/Update/Forces/Drag')
    await s.add_module(layer, 'ParticleUpdateScript', '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    await s.set(layer, 'EmitterUpdateScript', 'SpawnRate', {'SpawnRate': _hlsl('%s * saturate((User.ExpandTime * User.SpawnWindow - Emitter.Age) * 20.0)' % user('Rate'))})
    await s.set(layer, 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': SELF, 'Loop Behavior': ONCE,
                                                               'Loop Duration': _number(DUST_USER['ExpandTime'] + 0.5 + 1.4 * max(DUST_USER[name + 'Life'] for name in DUST_LAYERS))})
    await s.set(layer, 'ParticleUpdateScript', 'Drag', {'Drag': _hlsl(user('Drag'))})
    # Particles.Position does not take a value from a parameter module, so the ring is the offset of the particle's start.
    await s.set(layer, 'ParticleSpawnScript', 'InitializeParticle', {
        'UsePositionOffset': _number(1, '/Script/Niagara.NiagaraBool'),
        'Position Offset': _hlsl('%s * (%s + (%s - 0.5) * 120.0) + float3(0, 0, %s)' % (out, ring, _random(2), height))})
    spawn = [('Particles.Velocity', VECTOR3, '%s * min(%s * %s, %s) * (0.7 + 0.6 * %s) + float3(0, 0, %s)' % (out, ring_speed, user('Push'), user('SpeedMax'), _random(4), lift)),
             ('Particles.Lifetime', FLOAT, '%s * (0.7 + 0.6 * %s)' % (user('Life'), _random(6))),
             ('Particles.Color', COLOR, 'float4(1.0, 1.0, 1.0, 0.0)'), ('Particles.SubImageIndex', FLOAT, '0.0')]
    if flat:
        spawn += [('Particles.SpriteSize', VECTOR2, 'float2(%s, 2.0 * %s)' % (width, width)), ('Particles.SpriteAlignment', VECTOR3, out),
                  ('Particles.SpriteFacing', VECTOR3, 'float3(0.0, 0.0, 1.0)')]
    else:
        spawn += [('Particles.SpriteSize', VECTOR2, 'float2(2.0 * %s, %s)' % (width, width)), ('Particles.SpriteRotation', FLOAT, '(%s - 0.5) * 20.0' % _random(7))]
    await s.write(layer, 'ParticleSpawnScript', spawn)

    age = 'Particles.NormalizedAge'
    grow = '(1.0 + (%s - 1.0) * Engine.DeltaTime / max(Particles.Lifetime, 0.01))' % user('Grow')
    size = 'Particles.SpriteSize * ' + grow
    if flat:
        wide = 'Particles.SpriteSize.x * ' + grow
        size = 'float2(%s, %s * 2.0 * (1.0 + min(length(Particles.Velocity) / User.StreakStretchSpeed, User.StreakStretchMax)))' % (wide, wide)
    fade = '%s * %s * (1.0 - %s)' % (user('Opacity'), _smooth(0.0, 0.08, age), _smooth(0.45, 1.0, age))
    await s.write(layer, 'ParticleUpdateScript', [('Particles.Color', COLOR, 'float4(1.0, 1.0, 1.0, %s)' % fade), ('Particles.SubImageIndex', FLOAT, age + ' * 63.0'),
                                                  ('Particles.SpriteSize', VECTOR2, size)])
    name = 'M_Dragon_RoarDustStreak' if flat else 'M_Dragon_RoarDust'
    look = {'Alignment': 'CustomAlignment', 'FacingMode': 'CustomFacingVector', 'PivotInUVSpace': {'x': 0.5, 'y': 0.5}} if flat else \
        {'Alignment': 'Unaligned', 'FacingMode': 'FaceCamera', 'PivotInUVSpace': {'x': 0.5, 'y': 0.92}}
    await s.render(layer, {'Material': {'refPath': MATERIALS + '/%s.%s' % (name, name)}, 'SubImageSize': {'x': 8.0, 'y': 8.0}, 'bSubImageBlend': True, 'SortMode': 'ViewDistance', **look},
                   ('ColorBinding', 'SubImageIndexBinding', 'SpriteSizeBinding', 'VelocityBinding'))


async def dust_system(call_tool):
    s = _System(call_tool, 'NS_Dragon_RoarDust')
    await s.reset(DUST_USER)
    for layer in DUST_LAYERS:
        await _dust_layer(s, layer)
    return await s.finish(DUST_USER['RadiusMax'])


# --- Cues

def _cue(name, tag, system):
    path = CUES + '/' + name
    if EAL.does_asset_exist(path):
        blueprint = EAL.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.BFGameplayCueNotify_Looping)
        blueprint = AT.create_asset(name, CUES, unreal.Blueprint, factory)
    cue = unreal.get_default_object(blueprint.generated_class())
    tag_value = unreal.GameplayTag()
    tag_value.import_text('(TagName="%s")' % tag)
    cue.set_editor_property('gameplay_cue_tag', tag_value)
    # Python cannot set the EditDefaultsOnly members of a struct; text import can.
    effects = unreal.GameplayCueNotify_LoopingEffects()
    effects.import_text('(LoopingParticles=((NiagaraSystem="%s",bOverridePlacementInfo=True,PlacementInfoOverride=(AttachPolicy=DoNotAttach))))'
                        % EAL.load_asset(system).get_path_name())
    cue.set_editor_property('looping_effects', effects)
    cue.set_editor_property('particles_end_at_once', True)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    return EAL.save_loaded_asset(blueprint, False)


def cues():
    return [_cue('GC_Dragon_IntroRoarWave', WAVE_CUE, FX + '/NS_Dragon_RoarWave'), _cue('GC_Dragon_IntroRoarDust', DUST_CUE, FX + '/NS_Dragon_RoarDust')]


async def build(call_tool):
    shared_sources.generated(SOURCES)
    return {'textures': [t.get_name() for t in textures()], 'sphere_triangles': sphere(), 'wave_material': wave_material(), 'dust_materials': dust_materials(),
            'ripple_material': ripple_material(), 'wave': await wave_system(call_tool), 'dust': await dust_system(call_tool), 'cues': cues()}

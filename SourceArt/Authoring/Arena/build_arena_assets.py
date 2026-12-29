# Imports the meshes and textures of the arena and builds its materials in Content/_BossFight/Arena (spec Q-046).
# Before it, once: export_arena_blend.py and bake_arena_textures.py write their files to context/out/arena/export of this workspace.
# Run in the editor (execute_python), outside PIE:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()
#   g['build'](what=('materials',))   -> only the materials: 'textures', 'meshes' and 'materials' are the parts
# Every material is emptied and filled again in place, so the map keeps its references.
import importlib
import json
import math
import os
import sys

import unreal

ROOT = '/Game/_BossFight/Arena'
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
HERE = PROJECT + 'SourceArt/Authoring/Arena/'
EXPORT = PROJECT + 'context/out/arena/export/'
# The dragon's wind moves the sand on the floor and the grass (spec Q-117). Its collection is made by Dragon/build_dragon_wind.py, before this script.
if PROJECT + 'SourceArt/Authoring/Dragon' not in sys.path:
    sys.path.insert(0, PROJECT + 'SourceArt/Authoring/Dragon')
import wind_field

importlib.reload(wind_field)
# The centre of the arena in the world. The scene's centre is the boundary's (build_dragon_arena.py).
CENTER = (-1000.0, 0.0, 0.0)
SMALL_TINTS = {'Stones': (0.78, 0.64, 0.50), 'Rocks': (0.78, 0.64, 0.50), 'Twigs': (0.55, 0.42, 0.32)}
MIST_ALPHAS = (0.55, 0.45, 0.5, 0.5, 0.3, 0.3, 0.3, 0.3)
# The mesh that a boss projectile hits is the coarse one that stands in where Nanite does not draw.
ROCK_FALLBACK_TRIANGLES = 0.02
TUFT_LEAN, TUFT_TALLEST = 1.1, 75.0
# How far the normals of the stones and the grass turn up, from 0 to 1 (spec Q-125). The sun pools are steep. Toward the sun the camera sees only the sides that
# are turned away from it: they were nearly black on the bright floor. With the normals turned up they take the light like the floor under them.
STONE_UP, TUFT_UP = 0.35, 0.3
NODE_COLUMN, NODE_ROW = 400, 250

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
USAGE = unreal.MaterialUsage
SAMPLER = unreal.MaterialSamplerType
SPACE = unreal.MaterialVectorCoordTransformSource


def linear(*rgb):
    return unreal.LinearColor(*rgb, 1.0)


def scene():
    with open(EXPORT + 'scene.json') as file:
        return json.load(file)


def asset_name(exported):
    """SM_horn_1 -> SM_Arena_Horn_1, SM_HStone_0 -> SM_Arena_Stone_0, T_horn_1_BC -> T_Arena_Horn_1_BC."""
    prefix, rest = exported.split('_', 1)
    if prefix == 'SM' and rest.startswith('H') and rest[1:2].isupper():
        rest = rest[1:]
    return '%s_Arena_%s%s' % (prefix, rest[0].upper(), rest[1:])


def mesh_path(exported):
    return '%s/Meshes/%s' % (ROOT, asset_name(exported))


def material_path(name):
    return '%s/Materials/%s' % (ROOT, name)


def texture(exported):
    return unreal.load_asset('%s/Textures/%s' % (ROOT, asset_name(exported)))


def cloud_name(index):
    return 'MI_Arena_Cloud_%02d' % index


def has_cloud(light):
    # A pattern below 1 is nearly one value across the light. build_arena_scene.py multiplies it into the light instead.
    return light['cloud'] >= 1


# ---- Import --------------------------------------------------------------------------------------------------------

def import_files(folder, extension, target, options=None):
    tasks = []
    for name in sorted(os.listdir(folder)):
        if not name.endswith(extension):
            continue
        task = unreal.AssetImportTask()
        task.set_editor_properties({'filename': folder + name, 'destination_path': ROOT + target, 'destination_name': asset_name(name[:-len(extension)]),
                                    'replace_existing': True, 'automated': True, 'save': False})
        if options:
            task.set_editor_property('options', options())
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    assets = [unreal.load_asset(path) for task in tasks for path in task.get_editor_property('imported_object_paths')]
    if len(assets) != len(tasks):
        raise RuntimeError('imported %d of %d files of %s' % (len(assets), len(tasks), folder))
    return assets


def import_textures():
    settings = unreal.TextureCompressionSettings
    textures = import_files(EXPORT + 'tex/ue/', '.png', '/Textures')
    for asset in textures:
        name = asset.get_name()
        # Through set_editor_property: a plain assignment does not build the texture again, and the shader reads wrong heights.
        asset.set_editor_property('srgb', name.endswith('_BC') or name == 'T_Arena_RockFace')
        if name.endswith('_N'):
            asset.set_editor_property('compression_settings', settings.TC_NORMALMAP)
            asset.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif not name.endswith('_BC'):
            asset.set_editor_property('compression_settings', settings.TC_BC7)
        EAL.save_loaded_asset(asset, False)
    return len(textures)


def mesh_options():
    options = unreal.FbxImportUI()
    options.set_editor_properties({'import_mesh': True, 'import_as_skeletal': False, 'import_materials': False, 'import_textures': False, 'import_animations': False,
                                   'mesh_type_to_import': unreal.FBXImportType.FBXIT_STATIC_MESH})
    options.static_mesh_import_data.set_editor_properties({'combine_meshes': True, 'auto_generate_collision': False, 'generate_lightmap_u_vs': False, 'build_nanite': False,
                                                           'normal_import_method': unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS})
    return options


def import_meshes():
    modules = {asset_name('SM_' + name) for name in scene()['modules']}
    editing = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    meshes = import_files(EXPORT + 'mesh/', '.fbx', '/Meshes', mesh_options)
    for asset in meshes:
        name = asset.get_name()
        if '_Mist' not in name:
            nanite = asset.get_editor_property('nanite_settings')
            nanite.set_editor_property('enabled', True)
            if '_Tuft' in name:
                nanite.set_editor_property('shape_preservation', unreal.NaniteShapePreservation.PRESERVE_AREA)
            if name in modules:
                nanite.set_editor_property('fallback_target', unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
                nanite.set_editor_property('fallback_percent_triangles', ROCK_FALLBACK_TRIANGLES)
            editing.set_nanite_settings(asset, nanite, apply_changes=True)
        if name in modules:
            asset.get_editor_property('body_setup').set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        EAL.save_loaded_asset(asset, False)
    return {asset.get_name(): asset.get_num_triangles(0) for asset in meshes if asset.get_name() in modules}


# ---- Materials -----------------------------------------------------------------------------------------------------

class Graph:
    """A material being filled. A source is a node or a (node, output name) pair. A node stands one column left of what it feeds."""

    def __init__(self, name, **properties):
        path = material_path(name)
        if EAL.does_asset_exist(path):
            self.material = unreal.load_asset(path)
            MEL.delete_all_material_expressions(self.material)
        else:
            self.material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
        for key, value in properties.items():
            self.material.set_editor_property(key, value)
        self.links = {}
        self.nodes = []
        self.results = []

    def node(self, kind, wires=None, **properties):
        node = MEL.create_material_expression(self.material, getattr(unreal, 'MaterialExpression' + kind))
        for key, value in properties.items():
            node.set_editor_property(key, value)
        self.nodes.append(node)
        for pin, source in (wires or {}).items():
            source, output = source if isinstance(source, tuple) else (source, '')
            if not MEL.connect_material_expressions(source, output, node, pin):
                raise RuntimeError('cannot connect %s.%s to %s.%s' % (source.get_name(), output, node.get_name(), pin))
            self.links.setdefault(node, []).append(source)
        return node

    def output(self, source, material_property):
        source, output = source if isinstance(source, tuple) else (source, '')
        if not MEL.connect_material_property(source, output, material_property):
            raise RuntimeError('cannot connect %s to %s' % (source.get_name(), material_property))
        self.results.append(source)

    def constant(self, *values):
        return self.node('Constant', r=values[0]) if len(values) == 1 else self.node('Constant3Vector', constant=linear(*values))

    def scalar(self, name, value):
        return self.node('ScalarParameter', parameter_name=name, default_value=value)

    def texture_object(self, exported):
        asset = texture(exported)
        return self.node('TextureObject', texture=asset, sampler_type=SAMPLER.SAMPLERTYPE_COLOR if asset.get_editor_property('srgb') else SAMPLER.SAMPLERTYPE_LINEAR_COLOR)

    def texture_parameter(self, name, exported, sampler=SAMPLER.SAMPLERTYPE_COLOR):
        return self.node('TextureSampleParameter2D', parameter_name=name, texture=texture(exported), sampler_type=sampler)

    def code(self, code, inputs, size, more_outputs=()):
        def output_type(count):
            return getattr(unreal.CustomMaterialOutputType, 'CMOT_FLOAT%d' % count)

        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        outputs = []
        for name, count in more_outputs:
            pin = unreal.CustomOutput()
            pin.set_editor_property('output_name', name)
            pin.set_editor_property('output_type', output_type(count))
            outputs.append(pin)
        return self.node('Custom', inputs, code=code, inputs=pins, output_type=output_type(size), additional_outputs=outputs)

    def metres(self, center, offsets=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS):
        """The world position in m from the center, without the shader's own offsets unless asked for."""
        world = self.node('WorldPosition', world_position_shader_offset=offsets)
        offset = self.node('Subtract', {'A': world, 'B': self.constant(*center)})
        # The world position is in large-world precision, which a custom expression cannot do arithmetic with.
        return self.node('Multiply', {'A': self.node('TruncateLWC', {'': offset}), 'B': self.constant(0.01)})

    def wind(self):
        """The parameters of the dragon's wind and what a sum with them needs: the place in the world in cm and the time."""
        collection = unreal.load_asset(wind_field.COLLECTION)
        pins = {name: self.node('CollectionParameter', collection=collection, parameter_name=name) for name in wind_field.PARAMETERS}
        place = self.node('WorldPosition', world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
        return {**pins, 'Wp': self.node('TruncateLWC', {'': place}), 'Time': self.node('Time')}

    def turned_up(self, normal, share):
        return self.code('return normalize(lerp(N, float3(0, 0, 1), %.2f));' % share, {'N': normal}, 3)

    def world_normal(self, texture_name):
        return self.node('Transform', {'': (self.texture_parameter('N', texture_name, SAMPLER.SAMPLERTYPE_NORMAL), 'RGB')},
                         transform_source_type=SPACE.TRANSFORMSOURCE_TANGENT, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)

    def lay_out(self):
        depth = {}

        def place(node, column):
            if depth.get(node, -1) < column:
                depth[node] = column
                for source in self.links.get(node, ()):
                    place(source, column + 1)

        for node in self.results:
            place(node, 1)
        rows = {}
        for node in self.nodes:
            column = depth.get(node, 0)
            node.set_editor_property('material_expression_editor_x', -NODE_COLUMN * column)
            node.set_editor_property('material_expression_editor_y', NODE_ROW * rows.get(column, 0))
            rows[column] = rows.get(column, 0) + 1

    def save(self, *usages):
        self.lay_out()
        # A packaged game draws a material without its saved usage as the engine's default material.
        for usage in usages:
            MEL.set_material_usage(self.material, usage)
        MEL.recompile_material(self.material)
        EAL.save_loaded_asset(self.material, False)


def shader(name):
    with open(HERE + name, encoding='utf-8') as file:
        return file.read()


def floor_surface(graph, defines, more_inputs):
    """The node of floor.hlsl, the place it reads in m and the texture nodes."""
    world = graph.metres(CENTER)

    def plane(source):
        return graph.code('return float2(W.x,-W.y);', {'W': source}, 2)

    place, along_x, along_y = plane(world), plane(graph.node('DDX', {'': world})), plane(graph.node('DDY', {'': world}))
    textures = {pin: graph.texture_object('T_' + exported) for pin, exported in
                {'Macro': 'FloorMacro', 'Height': 'FloorHeight', 'Slope': 'FloorSlope', 'Noise': 'Noise', 'Face': 'RockFace', 'FaceSlope': 'RockFaceSlope',
                 'Gravel': 'Gravel', 'GravelSlope': 'GravelSlope'}.items()}
    inputs = {'P': place, 'PX': along_x, 'PY': along_y, **textures, **graph.wind(), **more_inputs}
    return graph.code(defines + shader('floor.hlsl'), inputs, 3, (('N', 3), ('R', 1))), place, textures


def floor_material(name, displaced):
    graph = Graph(name, tangent_space_normal=False)
    more_inputs = {}
    if displaced:
        # The height with the displacement in it. The place has none, and the walls of the cracks are nothing but displacement.
        height = graph.node('ComponentMask', {'': graph.metres(CENTER, unreal.WorldPositionIncludedOffsets.WPT_DEFAULT)}, r=False, g=False, b=True, a=False)
        more_inputs = {'Z': height, 'Facet': graph.texture_object('T_RockFacet')}
    surface, place, textures = floor_surface(graph, '#define WALLS %d\n#define DRIFT 0\n' % displaced, more_inputs)
    graph.output((surface, 'return'), MP.MP_BASE_COLOR)
    graph.output((surface, 'N'), MP.MP_NORMAL)
    graph.output((surface, 'R'), MP.MP_ROUGHNESS)
    graph.output(graph.constant(0.35), MP.MP_SPECULAR)
    graph.material.set_editor_property('enable_tessellation', displaced)
    if displaced:
        scaling = unreal.DisplacementScaling()
        scaling.set_editor_property('magnitude', 20.0)
        scaling.set_editor_property('center', 0.69)
        graph.material.set_editor_property('displacement_scaling', scaling)
        graph.output(graph.code(shader('floor_height.hlsl'), {'P': place, **{pin: textures[pin] for pin in ('Macro', 'Height', 'Gravel')}}, 1), MP.MP_DISPLACEMENT)
    graph.save(USAGE.MATUSAGE_NANITE)


def drift_material():
    """The sand of the floor on the mesh of build_arena_drifts.py. It has the floor's color at every place, so the two run into each other."""
    graph = Graph('M_Arena_Drift', tangent_space_normal=False)
    graph.output(graph.constant(0.35), MP.MP_SPECULAR)
    height = graph.node('ComponentMask', {'': graph.metres(CENTER)}, r=False, g=False, b=True, a=False)
    surface = floor_surface(graph, '#define WALLS 0\n#define DRIFT 1\n', {'Z': height, 'Ng': graph.node('VertexNormalWS')})[0]
    graph.output((surface, 'return'), MP.MP_BASE_COLOR)
    graph.output((surface, 'N'), MP.MP_NORMAL)
    graph.output((surface, 'R'), MP.MP_ROUGHNESS)
    graph.save(USAGE.MATUSAGE_NANITE)


def rock_material():
    graph = Graph('M_Arena_Rock', tangent_space_normal=False)
    world = graph.metres((0.0, 0.0, 0.0))
    normal = graph.world_normal('T_block_1_N')
    instance_values = graph.node('VertexInterpolator', {'': graph.node('PerInstanceCustomData3Vector', data_index=0, const_default_value=linear(20.0, 0.0, 0.5))})
    surface = graph.code(shader('rock.hlsl'), {
        'W': world, 'WX': graph.node('DDX', {'': world}), 'WY': graph.node('DDY', {'': world}), 'BC': (graph.texture_parameter('BC', 'T_block_1_BC'), 'RGB'), 'Nw': normal,
        'Ng': graph.node('VertexNormalWS'), 'D': instance_values, 'Bump': graph.scalar('Bump', 0.6), 'Facet': graph.texture_object('T_RockFacet'),
        'Noise': graph.texture_object('T_Noise')}, 3, (('N', 3),))
    graph.output((surface, 'return'), MP.MP_BASE_COLOR)
    graph.output((surface, 'N'), MP.MP_NORMAL)
    graph.output(graph.constant(0.85), MP.MP_ROUGHNESS)
    graph.output(graph.constant(0.35), MP.MP_SPECULAR)
    graph.save(USAGE.MATUSAGE_NANITE, USAGE.MATUSAGE_INSTANCED_STATIC_MESHES)


def small_material():
    graph = Graph('M_Arena_Small', tangent_space_normal=False)
    color = graph.code('float l=dot(BC,float3(.2126,.7152,.0722)); return lerp(l.xxx,BC,.45)*T*lerp(.62,1.25,R);', {
        'BC': (graph.texture_parameter('BC', 'T_Stones_BC'), 'RGB'), 'R': graph.node('PerInstanceRandom'),
        'T': graph.node('VectorParameter', parameter_name='Tint', default_value=linear(*SMALL_TINTS['Stones']))}, 3)
    graph.output(color, MP.MP_BASE_COLOR)
    graph.output(graph.turned_up(graph.world_normal('T_Stones_N'), STONE_UP), MP.MP_NORMAL)
    graph.output(graph.constant(0.9), MP.MP_ROUGHNESS)
    graph.save(USAGE.MATUSAGE_NANITE, USAGE.MATUSAGE_INSTANCED_STATIC_MESHES)


def tuft_material():
    graph = Graph('M_Arena_Tuft', two_sided=True, tangent_space_normal=False)
    local = graph.node('TransformPosition', {'': graph.node('WorldPosition')}, transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                       transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
    color = graph.code('return lerp(float3(.30,.215,.125),float3(.30,.205,.105),smoothstep(0,70,L.z))*lerp(float3(.66,.64,.62),float3(1.2,1.18,1.1),R);',
                       {'L': local, 'R': graph.node('PerInstanceRandom')}, 3)
    graph.output(color, MP.MP_BASE_COLOR)
    # A normal in world space is not turned for the back of a blade.
    graph.output(graph.turned_up(graph.node('Multiply', {'A': graph.node('VertexNormalWS'), 'B': graph.node('TwoSidedSign')}), TUFT_UP), MP.MP_NORMAL)
    graph.output(graph.constant(0.85), MP.MP_ROUGHNESS)
    # The dragon's wind bends the tuft from its foot, up to TUFT_LEAN radians. The floor is at 0. The blades shake while it blows.
    code = '''float2 wind = %s; float speed = length(wind), height = max(Wp.z+5, 0), lean = 1-exp(-speed/450);
float angle = lean*%.2f*saturate(height/35)*(1+.25*sin(Time*(16+7*R)+R*40+Wp.x*.06+Wp.y*.04));
return float3(wind/max(speed, 1)*height*sin(angle), -height*(1-cos(angle)));''' % (wind_field.wind('Wp'), TUFT_LEAN)
    graph.output(graph.code(code, {**graph.wind(), 'R': graph.node('PerInstanceRandom')}, 3), MP.MP_WORLD_POSITION_OFFSET)
    graph.material.set_editor_property('max_world_position_offset_displacement', TUFT_TALLEST)
    graph.save(USAGE.MATUSAGE_NANITE, USAGE.MATUSAGE_INSTANCED_STATIC_MESHES)


def mist_material():
    graph = Graph('M_Arena_Mist', blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    code = '''float u = UV.x, v = 1-UV.y;
float edge = smoothstep(0, .25, u)*smoothstep(0, .25, 1-u)*smoothstep(0, .12, v)*smoothstep(0, .15, 1-v);
float2 q = float2(atan2(W.y, W.x)*length(W.xy), -W.z);
float n = Noise.SampleLevel(NoiseSampler, q/900, 4).b*.6+Noise.SampleLevel(NoiseSampler, q/420+.3, 4).b*.4;
return edge*smoothstep(.25, .8, n)*A*smoothstep(.05, .42, abs(dot(V, Ng)));'''
    opacity = graph.code(code, {'UV': graph.node('TextureCoordinate'), 'W': graph.metres(CENTER), 'A': graph.scalar('Alpha', 0.3), 'V': graph.node('CameraVectorWS'),
                                'Ng': graph.node('VertexNormalWS'), 'Noise': graph.texture_object('T_Noise')}, 1)
    graph.output(opacity, MP.MP_OPACITY)
    graph.output(graph.node('VectorParameter', parameter_name='Color', default_value=linear(0.15, 0.118, 0.104)), MP.MP_EMISSIVE_COLOR)
    graph.save()


def sky_material():
    graph = Graph('M_Arena_Sky', shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True)
    code = '''float3 d = -V;
float2 q = d.xy/(abs(d.z)*.9+.35);
float n = Noise.SampleLevel(NoiseSampler, q*.21, 0).b*.65+Noise.SampleLevel(NoiseSampler, q*.13+.4, 0).r*.35;
return lerp(float3(.30, .265, .33), float3(.80, .72, .72), smoothstep(.38, .66, n))*1.19;'''
    graph.output(graph.code(code, {'V': graph.node('CameraVectorWS'), 'Noise': graph.texture_object('T_Noise')}, 3), MP.MP_EMISSIVE_COLOR)
    graph.save()


def cloud_material():
    graph = Graph('M_Arena_Cloud', material_domain=unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    code = 'float n = Noise.SampleLevel(NoiseSampler, (UV-.5)*S+O, 0).r; return lerp(.18, 1, smoothstep(.30, .66, n));'
    graph.output(graph.code(code, {'UV': graph.node('TextureCoordinate'), 'S': graph.scalar('S', 0.3), 'O': graph.scalar('O', 0.0), 'Noise': graph.texture_object('T_Noise')}, 1),
                 MP.MP_EMISSIVE_COLOR)
    graph.save()


def material_instance(name, parent, textures=None, vectors=None, scalars=None):
    path = material_path(name)
    if EAL.does_asset_exist(path):
        asset = unreal.load_asset(path)
    else:
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT + '/Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(asset, unreal.load_asset(material_path(parent)))
    for key, exported in (textures or {}).items():
        MEL.set_material_instance_texture_parameter_value(asset, key, texture(exported))
    for key, value in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(asset, key, linear(*value))
    for key, value in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(asset, key, value)
    MEL.update_material_instance(asset)
    EAL.save_loaded_asset(asset, False)


def build_materials():
    data = scene()
    floor_material('M_Arena_Floor', True)
    # The ground around the fight. No foot comes there, so it does without the displacement.
    floor_material('M_Arena_Ground', False)
    drift_material()
    rock_material()
    small_material()
    tuft_material()
    mist_material()
    sky_material()
    cloud_material()
    for name in data['modules']:
        material_instance(asset_name('MI_' + name), 'M_Arena_Rock', {'BC': 'T_%s_BC' % name, 'N': 'T_%s_N' % name})
    for name, tint in SMALL_TINTS.items():
        material_instance('MI_Arena_' + name, 'M_Arena_Small', {'BC': 'T_%s_BC' % name, 'N': 'T_%s_N' % name}, {'Tint': tint})
    for (name, color), alpha in zip(data['mist'], MIST_ALPHAS):
        material_instance(asset_name(name.replace('SM_', 'MI_')), 'M_Arena_Mist', None, {'Color': color}, {'Alpha': alpha})
    for index, light in enumerate(data['lights']):
        if has_cloud(light):
            half = math.radians(light['angle'] / 2)
            material_instance(cloud_name(index), 'M_Arena_Cloud', None, None, {'S': 2 * math.sin(half) * light['cloud'] / 16, 'O': (index * 0.37) % 1})


def build(what=('textures', 'meshes', 'materials')):
    report = {}
    if 'textures' in what:
        report['textures'] = import_textures()
    if 'meshes' in what:
        report['rock_collision_triangles'] = import_meshes()
    if 'materials' in what:
        build_materials()
    names = [package.get_name() for package in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
    report['unsaved'] = [name for name in names if name.startswith(ROOT)]
    return report

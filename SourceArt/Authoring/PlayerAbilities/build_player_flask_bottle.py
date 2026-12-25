# Builds the Flask bottle the player holds while drinking (spec 2026-12-09-flask-stamina-bar AC3, added by the user 2026-12-10):
# SM_Player_Flask and its four textures imported from outside the repo, the full and empty materials, DA_Player_Flask
# (UBFFlaskDefinition: mesh, socket, materials per slot, and the heal height from build_player_flask_cues.py), the
# flask_r socket on SK_DarkKnight, and the definition on BP_PlayerCharacter. ABFPlayerCharacter attaches the bottle to the socket at BeginPlay and shows it while State.FlaskVisible
# is open (the window is built by build_player_flask.py).
# The bottle was cut out, optimized and rebaked
# outside the repo; G:/BossFightShared/Clips/Player/Flask/final/NOTES.md holds the import settings and the material values below.
# The FBX is at the source bottle's size (glass 11.435 x 11.435 x 22.784 cm, pivot 8.571 cm above the bottom, where the fist holds
# it, as NOTES.md says). The import scales it uniformly by FLASK_IMPORT_SCALE: the user set 0.8 for the hand on 2026-12-10, so the
# imported bottle is 9.148 x 9.148 x 18.227 cm with the pivot 6.857 cm above the bottom (Z -6.857 to +11.370 cm).
# Materials (NOTES "언리얼 머티리얼"): the full bottle is a translucent Thin Translucent glass over an unlit glowing liquid; the
# empty bottle is an opaque two-sided Clear Coat glass and the liquid slot gets a masked material that hides it. Substrate is on in
# this project, so the legacy shading models go through Substrate's legacy conversion.
# Socket: flask_r on the weapon_r bone (a child of hand_r that the drink clip animates as the grip). The user set the transform by
# hand in the skeletal mesh editor; FLASK_SOCKET holds that value for rebuilding the socket. The socket scale is 1. This script writes the socket transform only when it creates the socket, so a
# rerun keeps the user's value. Copy a hand-set value into FLASK_SOCKET with read_flask_socket() if the socket must be rebuilt.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_flask_bottle.py', encoding='utf-8').read())
#   result = await build_player_flask_bottle(call_tool)
# To prepare the socket placement: open SK_DarkKnight and pause the preview on the drink clip.
#   prepare_socket_placement()
import json

import unreal

SOURCE_FOLDER = 'G:/BossFightShared/Clips/Player/Flask/final'
FOLDER = '/Game/_BossFight/Player/Flask'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
PLAYER_MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'
MESH = 'SM_Player_Flask'
DEFINITION = 'DA_Player_Flask'
CUES_SCRIPT = 'SourceArt/Authoring/PlayerAbilities/build_player_flask_cues.py'
GLASS_SLOT = 'Flask_Glass'
LIQUID_SLOT = 'Flask_Liquid'
FLASK_IMPORT_SCALE = 0.8  # the user's size for the hand (2026-12-10); the FBX stays at the source size
SOURCE_BOUNDS_Z = (-8.571, 14.213)  # cm, the FBX
MESH_BOUNDS_Z = tuple(round(z * FLASK_IMPORT_SCALE, 4) for z in SOURCE_BOUNDS_Z)  # cm, checked after import

FLASK_SOCKET = {
    'name': 'flask_r',
    'bone': 'weapon_r',
    # The user's hand-set value (2026-12-10). Used only when the socket is created; a rerun keeps the value on the mesh.
    'location': (0.773176, -0.557148, -1.069969),
    'rotation': {'roll': 80.999125, 'pitch': 83.457099, 'yaw': -18.933913},
    'scale': (1.0, 1.0, 1.0),  # the size is in the mesh (FLASK_IMPORT_SCALE); the character attach ignores socket scale
}

# (name, sRGB, compression, sampler)
TEXTURES = [
    ('T_Player_Flask_BaseColor', True, unreal.TextureCompressionSettings.TC_DEFAULT, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
    ('T_Player_Flask_ORM', False, unreal.TextureCompressionSettings.TC_MASKS, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
    ('T_Player_Flask_Normal', False, unreal.TextureCompressionSettings.TC_NORMALMAP, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
    ('T_Player_Flask_GlowMask', False, unreal.TextureCompressionSettings.TC_GRAYSCALE, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE),
]

GLASS_OPAQUE = 'M_Player_Flask_GlassOpaque'
GLASS_TRANSLUCENT = 'M_Player_Flask_GlassTranslucent'
LIQUID = 'M_Player_Flask_Liquid'
LIQUID_HIDDEN = 'M_Player_Flask_LiquidHidden'

# Instance values. Starting values from NOTES (Blender preview); changes made after looking in Unreal are noted beside them.
INSTANCES = {
    'MI_Player_Flask_Glass_Empty': (GLASS_OPAQUE, {
        'GlassDarkColor': (0.002, 0.006, 0.001, 1.0),
        'GlassLightColor': (0.03, 0.09, 0.01, 1.0),
        'MetallicScale': 1.0,
        'RoughnessScale': 1.0,
        'ClearCoat': 1.0,
        'ClearCoatRoughness': 0.02,
    }),
    'MI_Player_Flask_Glass_Full': (GLASS_TRANSLUCENT, {
        'GlassDarkColor': (0.08, 0.025, 0.002, 1.0),
        'GlassLightColor': (0.2, 0.07, 0.008, 1.0),
        'MetallicScale': 0.0,
        'RoughnessScale': 1.0,
        'OpacityFacing': 0.22,
        'OpacityEdge': 0.85,
        'OpacityDetailMin': 0.4,
        'OpacityDetailRange': 1.4,
        'TransmitTint': (1.0, 0.66, 0.28, 1.0),
    }),
    'MI_Player_Flask_Liquid_Full': (LIQUID, {
        # 7.0 and (1.0, 0.85, 0.5) in NOTES: in PIE the middle washed to cream in daylight and to white under auto exposure in a dim
        # scene (impl-8 lookdev_v1). 4.0 was gold in daylight and still near white in the dim scene (lookdev_v2).
        'GlowIntensity': 2.5,
        'GlowCoreColor': (1.0, 0.7, 0.3, 1.0),
        'GlowEdgeColor': (0.5, 0.1, 0.0, 1.0),
        'CoreFalloff': 4.0,
    }),
}
FULL_MATERIALS = {GLASS_SLOT: 'MI_Player_Flask_Glass_Full', LIQUID_SLOT: 'MI_Player_Flask_Liquid_Full'}
EMPTY_MATERIALS = {GLASS_SLOT: 'MI_Player_Flask_Glass_Empty', LIQUID_SLOT: LIQUID_HIDDEN}

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty


def _path(name):
    return '%s/%s' % (FOLDER, name)


def _import(filename, options=None):
    task = unreal.AssetImportTask()
    task.filename = '%s/%s' % (SOURCE_FOLDER, filename)
    task.destination_path = FOLDER
    task.automated = True
    task.save = False
    task.replace_existing = True
    if options:
        task.options = options
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    paths = list(task.get_editor_property('imported_object_paths'))
    if not paths:
        raise RuntimeError('could not import ' + filename)
    return unreal.load_asset(paths[0])


def _import_textures(report):
    textures = {}
    for name, srgb, compression, _ in TEXTURES:
        texture = _import(name + '.png')
        if texture.get_name() != name:
            raise RuntimeError('%s imported as %s' % (name, texture.get_name()))
        # Set before the first save (a normal map saved with default compression keeps a wrong DDC entry).
        texture.set_editor_property('srgb', srgb)
        texture.set_editor_property('compression_settings', compression)
        texture.set_editor_property('flip_green_channel', False)
        EAL.save_loaded_asset(texture, False)
        textures[name] = texture
        report[name] = {'size': (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()), 'srgb': texture.get_editor_property('srgb'),
                        'compression': str(texture.get_editor_property('compression_settings'))}
    return textures


def _import_mesh(report):
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_as_skeletal', False)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = ui.get_editor_property('static_mesh_import_data')
    data.set_editor_property('auto_generate_collision', False)
    data.set_editor_property('generate_lightmap_u_vs', False)
    data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property('combine_meshes', True)
    data.set_editor_property('import_uniform_scale', FLASK_IMPORT_SCALE)
    mesh = _import(MESH + '.fbx', ui)
    if not isinstance(mesh, unreal.StaticMesh) or mesh.get_name() != MESH:
        raise RuntimeError('the FBX did not import as ' + MESH)
    slots = [str(m.get_editor_property('material_slot_name')) for m in mesh.get_editor_property('static_materials')]
    if slots != [GLASS_SLOT, LIQUID_SLOT]:
        raise RuntimeError('unexpected material slots %s' % slots)
    box = mesh.get_bounding_box()
    if abs(box.min.z - MESH_BOUNDS_Z[0]) > 0.05 or abs(box.max.z - MESH_BOUNDS_Z[1]) > 0.05:
        raise RuntimeError('the pivot moved: Z %.2f to %.2f' % (box.min.z, box.max.z))
    body = mesh.get_editor_property('body_setup')
    geometry = body.get_editor_property('agg_geom') if body else None
    shapes = sum(len(geometry.get_editor_property(n)) for n in ('sphere_elems', 'box_elems', 'sphyl_elems', 'convex_elems')) if geometry else 0
    if shapes:
        raise RuntimeError('%s has %d collision shapes' % (MESH, shapes))
    report[MESH] = {'slots': slots, 'triangles': mesh.get_num_triangles(0), 'lods': mesh.get_num_lods(),
                    'bounds': [[round(v, 3) for v in (box.min.x, box.min.y, box.min.z)], [round(v, 3) for v in (box.max.x, box.max.y, box.max.z)]],
                    'collision_shapes': shapes}
    return mesh


class _Graph:
    def __init__(self, material):
        self.material = material
        self.y = 0

    def node(self, cls, x=-600, **props):
        expression = MEL.create_material_expression(self.material, cls, x, self.y)
        self.y += 140
        for key, value in props.items():
            expression.set_editor_property(key, value)
        return expression

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, -1200, parameter_name=name, default_value=value)

    def vector(self, name, value):
        return self.node(unreal.MaterialExpressionVectorParameter, -1200, parameter_name=name, default_value=unreal.LinearColor(*value))

    def texture(self, textures, name):
        _, _, _, sampler = next(t for t in TEXTURES if t[0] == name)
        return self.node(unreal.MaterialExpressionTextureSampleParameter2D, -1200, parameter_name=name.replace('T_Player_Flask_', ''),
                         texture=textures[name], sampler_type=sampler)

    def op(self, cls, inputs, **props):
        expression = self.node(cls, -600, **props)
        for pin, (source, output) in inputs.items():
            if not MEL.connect_material_expressions(source, output, expression, pin):
                raise RuntimeError('could not connect %s.%s to %s.%s' % (source.get_name(), output, cls.__name__, pin))
        return expression

    def out(self, source, output, prop):
        if not MEL.connect_material_property(source, output, prop):
            raise RuntimeError('could not connect %s.%s to %s' % (source.get_name(), output, prop))

    def facing(self):
        dot = self.op(unreal.MaterialExpressionDotProduct, {'A': (self.node(unreal.MaterialExpressionVertexNormalWS, -1200), ''),
                                                             'B': (self.node(unreal.MaterialExpressionCameraVectorWS, -1200), '')})
        return self.op(unreal.MaterialExpressionSaturate, {'': (dot, '')})


def _new_material(name):
    path = _path(name)
    if EAL.does_asset_exist(path):
        material = unreal.load_asset(path)
        MEL.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    return material


def _glass_color(graph, textures):
    base = graph.texture(textures, 'T_Player_Flask_BaseColor')
    color = graph.op(unreal.MaterialExpressionLinearInterpolate, {'A': (graph.vector('GlassDarkColor', (0, 0, 0, 1)), ''),
                                                                 'B': (graph.vector('GlassLightColor', (1, 1, 1, 1)), ''), 'Alpha': (base, 'R')})
    orm = graph.texture(textures, 'T_Player_Flask_ORM')
    graph.out(color, '', MP.MP_BASE_COLOR)
    graph.out(graph.op(unreal.MaterialExpressionMultiply, {'A': (orm, 'B'), 'B': (graph.scalar('MetallicScale', 1.0), '')}), '', MP.MP_METALLIC)
    graph.out(graph.op(unreal.MaterialExpressionMultiply, {'A': (orm, 'G'), 'B': (graph.scalar('RoughnessScale', 1.0), '')}), '', MP.MP_ROUGHNESS)
    graph.out(graph.texture(textures, 'T_Player_Flask_Normal'), 'RGB', MP.MP_NORMAL)
    return base, orm


def _build_glass_opaque(textures):
    material = _new_material(GLASS_OPAQUE)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    material.set_editor_property('two_sided', True)
    graph = _Graph(material)
    _, orm = _glass_color(graph, textures)
    graph.out(orm, 'R', MP.MP_AMBIENT_OCCLUSION)
    graph.out(graph.scalar('ClearCoat', 1.0), '', MP.MP_CUSTOM_DATA0)
    graph.out(graph.scalar('ClearCoatRoughness', 0.02), '', MP.MP_CUSTOM_DATA1)
    return material


def _build_glass_translucent(textures):
    material = _new_material(GLASS_TRANSLUCENT)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_THIN_TRANSLUCENT)
    material.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    material.set_editor_property('two_sided', False)
    graph = _Graph(material)
    base, _ = _glass_color(graph, textures)
    edge = graph.op(unreal.MaterialExpressionLinearInterpolate, {'A': (graph.scalar('OpacityEdge', 0.85), ''), 'B': (graph.scalar('OpacityFacing', 0.22), ''),
                                                                'Alpha': (graph.facing(), '')})
    detail = graph.op(unreal.MaterialExpressionAdd, {'A': (graph.scalar('OpacityDetailMin', 0.4), ''),
                                                     'B': (graph.op(unreal.MaterialExpressionMultiply, {'A': (base, 'R'), 'B': (graph.scalar('OpacityDetailRange', 1.4), '')}), '')})
    graph.out(graph.op(unreal.MaterialExpressionMultiply, {'A': (edge, ''), 'B': (detail, '')}), '', MP.MP_OPACITY)
    thin = graph.node(unreal.MaterialExpressionThinTranslucentMaterialOutput, 0)
    tint = graph.vector('TransmitTint', (1, 1, 1, 1))
    if not MEL.connect_material_expressions(tint, '', thin, 'TransmittanceColor'):
        raise RuntimeError('could not connect TransmitTint to the Thin Translucent output')
    return material


def _build_liquid(textures):
    material = _new_material(LIQUID)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    graph = _Graph(material)
    falloff = graph.op(unreal.MaterialExpressionPower, {'Base': (graph.facing(), ''), 'Exponent': (graph.scalar('CoreFalloff', 4.0), '')})
    color = graph.op(unreal.MaterialExpressionLinearInterpolate, {'A': (graph.vector('GlowEdgeColor', (0.5, 0.1, 0, 1)), ''),
                                                                 'B': (graph.vector('GlowCoreColor', (1, 0.85, 0.5, 1)), ''), 'Alpha': (falloff, '')})
    masked = graph.op(unreal.MaterialExpressionMultiply, {'A': (graph.texture(textures, 'T_Player_Flask_GlowMask'), 'R'), 'B': (color, '')})
    graph.out(graph.op(unreal.MaterialExpressionMultiply, {'A': (masked, ''), 'B': (graph.scalar('GlowIntensity', 7.0), '')}), '', MP.MP_EMISSIVE_COLOR)
    return material


def _build_liquid_hidden():
    material = _new_material(LIQUID_HIDDEN)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    graph = _Graph(material)
    graph.out(graph.node(unreal.MaterialExpressionConstant, -600, r=0.0), '', MP.MP_OPACITY_MASK)
    return material


def _build_instances(parents, report):
    instances = {}
    for name, (parent, values) in INSTANCES.items():
        path = _path(name)
        instance = unreal.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(instance, parents[parent])
        MEL.clear_all_material_instance_parameters(instance)
        for key, value in values.items():
            ok = (MEL.set_material_instance_vector_parameter_value(instance, key, unreal.LinearColor(*value)) if isinstance(value, tuple)
                  else MEL.set_material_instance_scalar_parameter_value(instance, key, value))
            if not ok:
                raise RuntimeError('%s has no parameter %s' % (name, key))
        MEL.update_material_instance(instance)
        EAL.save_loaded_asset(instance, False)
        instances[name] = instance
        report[name] = {'parent': parent, 'values': values}
    return instances


def _build_materials(textures, report):
    parents = {}
    for build in (_build_glass_opaque, _build_glass_translucent, _build_liquid):
        material = build(textures)
        parents[material.get_name()] = material
    parents[LIQUID_HIDDEN] = _build_liquid_hidden()
    for material in parents.values():
        MEL.layout_material_expressions(material)
        MEL.recompile_material(material)
        EAL.save_loaded_asset(material, False)
        report[material.get_name()] = {'blend': str(material.get_editor_property('blend_mode')), 'shading': str(material.get_editor_property('shading_model')),
                                       'two_sided': material.get_editor_property('two_sided'), 'expressions': MEL.get_num_material_expressions(material)}
    materials = dict(parents)
    materials.update(_build_instances(parents, report))
    return materials


def _flask_socket_report(socket):
    return {'owner': socket.get_outer().get_path_name(), 'bone': str(socket.bone_name),
            'location': [round(v, 4) for v in (socket.relative_location.x, socket.relative_location.y, socket.relative_location.z)],
            'rotation': {'roll': round(socket.relative_rotation.roll, 4), 'pitch': round(socket.relative_rotation.pitch, 4), 'yaw': round(socket.relative_rotation.yaw, 4)},
            'scale': [round(v, 4) for v in (socket.relative_scale.x, socket.relative_scale.y, socket.relative_scale.z)]}


def read_flask_socket():
    """The flask_r transform on SK_DarkKnight as FLASK_SOCKET takes it. Copy a hand-set value from here into FLASK_SOCKET."""
    socket = unreal.load_asset(PLAYER_MESH).find_socket(FLASK_SOCKET['name'])
    return _flask_socket_report(socket) if socket else None


async def _add_socket(call_tool, report):
    spec = FLASK_SOCKET
    mesh = unreal.load_asset(PLAYER_MESH)
    socket = mesh.find_socket(spec['name'])
    if socket and str(socket.bone_name) != spec['bone']:
        raise RuntimeError('%s exists on bone %s' % (spec['name'], socket.bone_name))
    created = not socket
    if created:
        await call_tool('EditorToolset.SkeletalMeshToolset.AddSocket', mesh={'refPath': mesh.get_path_name()}, socketName=spec['name'], boneName=spec['bone'])
        socket = mesh.find_socket(spec['name'])
        if not socket:
            raise RuntimeError('could not add ' + spec['name'])
        # Only a new socket gets the transform: the user's hand-set value is kept on a rerun.
        socket.set_editor_property('relative_location', unreal.Vector(*spec['location']))
        socket.set_editor_property('relative_rotation', unreal.Rotator(**spec['rotation']))
        socket.set_editor_property('relative_scale', unreal.Vector(*spec['scale']))
        mesh.modify()
        EAL.save_loaded_asset(mesh, False)
    # The bottle as the socket's preview asset in the skeletal mesh editor (editor-only data on the mesh), for hand placement.
    if not unreal.BFAnimationAuthoringLibrary.add_preview_attached_asset(mesh, unreal.load_asset('%s/%s' % (FOLDER, MESH)), spec['name']):
        raise RuntimeError('could not attach the preview bottle to ' + spec['name'])
    EAL.save_loaded_asset(mesh, True)
    report['socket'] = dict(_flask_socket_report(socket), created=created)


def _build_definition(mesh, materials, report):
    path = _path(DEFINITION)
    if EAL.does_asset_exist(path):
        definition = unreal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFFlaskDefinition)
        definition = unreal.AssetToolsHelpers.get_asset_tools().create_asset(DEFINITION, FOLDER, unreal.BFFlaskDefinition, factory)
    definition.set_editor_property('mesh', mesh)
    definition.set_editor_property('socket_name', FLASK_SOCKET['name'])
    for prop, slots in (('full_materials', FULL_MATERIALS), ('empty_materials', EMPTY_MATERIALS)):
        definition.set_editor_property(prop, {unreal.Name(slot): materials[name] for slot, name in slots.items()})
    EAL.save_loaded_asset(definition, False)
    cues = {}
    exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + CUES_SCRIPT, encoding='utf-8').read(), cues)
    cues['place_heal_cue']()
    report[DEFINITION] = {'mesh': mesh.get_path_name(), 'socket': FLASK_SOCKET['name'], 'full': FULL_MATERIALS, 'empty': EMPTY_MATERIALS}
    return definition


def _set_mesh_slots(mesh, materials):
    # The mesh's own slots show the full bottle in the content browser and the socket preview.
    slots = list(mesh.get_editor_property('static_materials'))
    for slot in slots:
        slot.set_editor_property('material_interface', materials[FULL_MATERIALS[str(slot.get_editor_property('material_slot_name'))]])
    mesh.set_editor_property('static_materials', slots)
    EAL.save_loaded_asset(mesh, False)


async def _assign_to_player(call_tool, definition, report):
    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': player_cdo},
                    values=json.dumps({'FlaskDefinition': {'refPath': definition.get_path_name()}}))
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': unreal.load_asset(PLAYER).get_path_name()})
    EAL.save_loaded_asset(unreal.load_asset(PLAYER), False)
    report['player'] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': player_cdo}, properties=['FlaskDefinition']))


async def build_player_flask_bottle(call_tool):
    report = {}
    textures = _import_textures(report)
    mesh = _import_mesh(report)
    materials = _build_materials(textures, report)
    _set_mesh_slots(mesh, materials)
    definition = _build_definition(mesh, materials, report)
    await _add_socket(call_tool, report)
    await _assign_to_player(call_tool, definition, report)
    return report


def prepare_socket_placement(position=1.2):
    mesh = unreal.load_asset(PLAYER_MESH)
    unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([mesh])
    return unreal.BFAnimationAuthoringLibrary.set_skeletal_mesh_editor_preview_animation(
        mesh, unreal.load_asset('/Game/_BossFight/Player/Animation/AS_Player_Potion_01'), position)

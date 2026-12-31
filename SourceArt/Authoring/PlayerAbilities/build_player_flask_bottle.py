# Builds the Flask bottle the player holds while drinking: SM_Player_Flask and its three textures, the full and empty materials,
# DA_Player_Flask (UBFFlaskDefinition: mesh, socket, materials per slot, and the heal height from build_player_flask_cues.py), the
# flask_r socket on SK_DarkKnight, and the definition on BP_PlayerCharacter. ABFPlayerCharacter attaches the bottle to the socket at
# BeginPlay and shows it while State.FlaskVisible is open (the window is built by build_player_flask.py).
# Source: this project's own bottle (Q-154), made by make_player_flask_bottle.py into the generated sources (shared_sources.py). The FBX is
# at its game size, with the pivot in the fist.
# Slots: Flask_Scale (the scales, the mouth ring and the inside of the neck), Flask_Glass (the thick cloudy body), Flask_Liquid (the
# surface of the contents in the mouth).
# The glass is opaque: the user turned down a translucent body, whose surface vanished in dim light and left only the contents to see. The
# light of the contents is baked for the surface and dims towards the outline, where the glass is thickest.
# Full: everything glows by the light in the textures (red as a root in Masks B, green against red in BaseColor A, from Ember to Gold). Empty: the same
# materials without the glow, and a masked material that hides the contents. Substrate is on, so the legacy shading models go through
# Substrate's legacy conversion.
# Building the materials drops the camera fade in them. Run fade_player_flask of build_player_camera_fade.py right after this script.
# Socket: flask_r on the weapon_r bone (a child of hand_r that the drink clip animates as the grip). FLASK_SOCKET was found together with
# the open hand around the bottle in grip_keys.py, and the two belong together. The script writes it
# when it creates the socket or when the socket still holds a value listed in REPLACED_SOCKETS. Any other value was set by hand and is
# kept: copy it into FLASK_SOCKET with read_flask_socket(). The socket scale is 1.
# The drink clips bring the mouth of the bottle to the helmet by this socket and the height of the mesh: run build_player_flask.py after a
# change of either.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_flask_bottle.py', encoding='utf-8').read())
#   result = await build_player_flask_bottle(call_tool)
# To place the socket by hand: open SK_DarkKnight and pause the preview on the drink clip.
#   prepare_socket_placement()
import importlib
import json
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

SOURCE_FOLDER = 'PlayerFlaskBottle/'
FOLDER = '/Game/_BossFight/Player/Flask'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
PLAYER_MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'
MESH = 'SM_Player_Flask'
DEFINITION = 'DA_Player_Flask'
CUES_SCRIPT = 'SourceArt/Authoring/PlayerAbilities/build_player_flask_cues.py'
SCALE_SLOT = 'Flask_Scale'
GLASS_SLOT = 'Flask_Glass'
LIQUID_SLOT = 'Flask_Liquid'
MESH_BOUNDS_Z = (-7.00, 12.75)  # cm, checked after import

FLASK_SOCKET = {
    'name': 'flask_r',
    'bone': 'weapon_r',
    'location': (-2.66667, -1.86947, -3.3692),
    'rotation': {'roll': -86.0316, 'pitch': -31.2545, 'yaw': 152.7202},
    'scale': (1.0, 1.0, 1.0),  # the character attach ignores socket scale
}
# The value the user set by hand on 2026-12-10 for the bottle before this one, and the one for this bottle in the closed fist.
REPLACED_SOCKETS = [
    {'location': (0.773176, -0.557148, -1.069969), 'rotation': {'roll': 80.999125, 'pitch': 83.457099, 'yaw': -18.933913}},
    {'location': (1.51527, -0.681049, -1.44699), 'rotation': {'roll': 96.322052, 'pitch': -24.086578, 'yaw': -23.998713}},
]

# (name, sRGB, compression, sampler)
TEXTURES = [
    ('T_Player_Flask_BaseColor', True, unreal.TextureCompressionSettings.TC_DEFAULT, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
    ('T_Player_Flask_Normal', False, unreal.TextureCompressionSettings.TC_NORMALMAP, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
    ('T_Player_Flask_Masks', False, unreal.TextureCompressionSettings.TC_MASKS, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
]

SCALE = 'M_Player_Flask_Scale'
GLASS = 'M_Player_Flask_Glass'
CONTENTS = 'M_Player_Flask_Contents'
CONTENTS_HIDDEN = 'M_Player_Flask_ContentsHidden'

INSTANCES = {
    'MI_Player_Flask_Scale_Full': (SCALE, {'ColorScale': 0.45, 'GlowIntensity': 0.875, 'Gold': 0.35, 'Ember': 0.05}),
    'MI_Player_Flask_Scale_Empty': (SCALE, {'ColorScale': 0.4, 'GlowIntensity': 0.0}),
    'MI_Player_Flask_Glass_Full': (GLASS, {'ColorScale': 0.65, 'GlowIntensity': 2.25, 'Gold': 0.35, 'Ember': 0.05, 'EdgeStart': 0.35, 'EdgeEnd': 0.9, 'EdgeGlow': 0.03}),
    'MI_Player_Flask_Glass_Empty': (GLASS, {'ColorScale': 0.5, 'GlowIntensity': 0.0}),
    'MI_Player_Flask_Contents_Full': (CONTENTS, {'GlowIntensity': 1.5, 'Gold': 0.35, 'Ember': 0.05}),
}
FULL_MATERIALS = {SCALE_SLOT: 'MI_Player_Flask_Scale_Full', GLASS_SLOT: 'MI_Player_Flask_Glass_Full', LIQUID_SLOT: 'MI_Player_Flask_Contents_Full'}
EMPTY_MATERIALS = {SCALE_SLOT: 'MI_Player_Flask_Scale_Empty', GLASS_SLOT: 'MI_Player_Flask_Glass_Empty', LIQUID_SLOT: CONTENTS_HIDDEN}

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty


def _path(name):
    return '%s/%s' % (FOLDER, name)


def _import(filename, options=None):
    task = unreal.AssetImportTask()
    task.filename = shared_sources.generated([SOURCE_FOLDER + filename])[0]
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
    mesh = _import(MESH + '.fbx', ui)
    if not isinstance(mesh, unreal.StaticMesh) or mesh.get_name() != MESH:
        raise RuntimeError('the FBX did not import as ' + MESH)
    slots = [str(m.get_editor_property('material_slot_name')) for m in mesh.get_editor_property('static_materials')]
    if slots != [SCALE_SLOT, GLASS_SLOT, LIQUID_SLOT]:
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


def _surface(graph, textures):
    masks = graph.texture(textures, 'T_Player_Flask_Masks')
    base = graph.texture(textures, 'T_Player_Flask_BaseColor')
    graph.out(graph.texture(textures, 'T_Player_Flask_Normal'), 'RGB', MP.MP_NORMAL)
    return base, masks


def _times(graph, a, a_out, b, b_out=''):
    return graph.op(unreal.MaterialExpressionMultiply, {'A': (a, a_out), 'B': (b, b_out)})


def _glow(graph, base, masks):
    """The light from inside: red is the square of Masks B, green a part of it from Ember to Gold by BaseColor A, and no blue. Without
    the green of Ember the tone mapper turns the red parts pink; with much more than a third of green in Gold it turns the
    middle lemon. The more GlowIntensity, the yellower the same Gold looks."""
    red = _times(graph, masks, 'B', masks, 'B')
    green = graph.op(unreal.MaterialExpressionLinearInterpolate, {'A': (graph.scalar('Ember', .06), ''), 'B': (graph.scalar('Gold', .3), ''), 'Alpha': (base, 'A')})
    hue = graph.op(unreal.MaterialExpressionAppendVector, {
        'A': (graph.op(unreal.MaterialExpressionAppendVector, {'A': (graph.node(unreal.MaterialExpressionConstant, -900, r=1.0), ''),
                                                               'B': (green, '')}), ''),
        'B': (graph.node(unreal.MaterialExpressionConstant, -900, r=0.0), '')})
    return _times(graph, _times(graph, hue, '', red), '', graph.scalar('GlowIntensity', 1.0))


def _lit(name, textures):
    material = _new_material(name)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    graph = _Graph(material)
    base, masks = _surface(graph, textures)
    graph.out(_times(graph, base, 'RGB', graph.scalar('ColorScale', 1.0)), '', MP.MP_BASE_COLOR)
    graph.out(masks, 'G', MP.MP_ROUGHNESS)
    graph.out(graph.scalar('Specular', .25), '', MP.MP_SPECULAR)  # a full sheen lays a grey film over the dark horn
    graph.out(masks, 'R', MP.MP_AMBIENT_OCCLUSION)
    return material, graph, _glow(graph, base, masks)


def _build_scale(textures):
    material, graph, glow = _lit(SCALE, textures)
    graph.out(glow, '', MP.MP_EMISSIVE_COLOR)
    return material


def _build_glass(textures):
    material, graph, glow = _lit(GLASS, textures)
    material.set_editor_property('two_sided', True)  # the inside shows through the mouth of an empty bottle
    through = graph.op(unreal.MaterialExpressionSmoothStep, {'Min': (graph.scalar('EdgeStart', .25), ''), 'Max': (graph.scalar('EdgeEnd', .75), ''),
                                                             'Value': (graph.facing(), '')})
    edge = graph.op(unreal.MaterialExpressionLinearInterpolate, {'A': (graph.scalar('EdgeGlow', .03), ''), 'Alpha': (through, '')}, const_b=1.0)
    graph.out(_times(graph, glow, '', edge), '', MP.MP_EMISSIVE_COLOR)
    return material


def _build_contents(textures):
    material = _new_material(CONTENTS)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    graph = _Graph(material)
    glow = _glow(graph, graph.texture(textures, 'T_Player_Flask_BaseColor'), graph.texture(textures, 'T_Player_Flask_Masks'))
    graph.out(glow, '', MP.MP_EMISSIVE_COLOR)
    return material


def _build_contents_hidden(_):
    material = _new_material(CONTENTS_HIDDEN)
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
    for build in (_build_scale, _build_glass, _build_contents, _build_contents_hidden):
        material = build(textures)
        parents[material.get_name()] = material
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


def _holds(socket, spec):
    location, rotation = socket.relative_location, socket.relative_rotation
    return (all(abs(a - b) < 1e-3 for a, b in zip((location.x, location.y, location.z), spec['location']))
            and all(abs(getattr(rotation, k) - v) < 1e-2 for k, v in spec['rotation'].items()))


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
    placed = created or any(_holds(socket, old) for old in REPLACED_SOCKETS)
    if placed:
        socket.set_editor_property('relative_location', unreal.Vector(*spec['location']))
        socket.set_editor_property('relative_rotation', unreal.Rotator(**spec['rotation']))
        socket.set_editor_property('relative_scale', unreal.Vector(*spec['scale']))
        mesh.modify()
        EAL.save_loaded_asset(mesh, False)
    # The bottle as the socket's preview asset in the skeletal mesh editor (editor-only data on the mesh), for hand placement.
    if not unreal.BFAnimationAuthoringLibrary.add_preview_attached_asset(mesh, unreal.load_asset('%s/%s' % (FOLDER, MESH)), spec['name']):
        raise RuntimeError('could not attach the preview bottle to ' + spec['name'])
    EAL.save_loaded_asset(mesh, True)
    report['socket'] = dict(_flask_socket_report(socket), placed=placed)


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
    shared_sources.generated([SOURCE_FOLDER + name for name in [MESH + '.fbx', *(texture[0] + '.png' for texture in TEXTURES)]])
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

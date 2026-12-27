# Dresses the open level Maps/Arena with the desert arena: rocks, floor, lights, fog (spec Q-046). build_dragon_arena.py calls dress().
# Needs the assets of build_arena_assets.py and context/out/arena/export (export_arena_blend.py). It takes nothing from the level: every value is here
# or in the exported scene.json, so a second run gives the same level.
# The lighting channels: 0 the world, 1 the sun pools that the floor, the rocks and the knight get, 2 the lights that only the characters get.
import json
import math
import random

import unreal

SCRIPTS = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/'
ASSETS = {'__name__': 'build_arena_assets'}
exec(open(SCRIPTS + 'Arena/build_arena_assets.py', encoding='utf-8').read(), ASSETS)
ORIGIN = unreal.Vector(*ASSETS['CENTER'])
FOLDER = 'Arena'
BOUNDARY_SETTINGS = '/Game/_BossFight/Maps/DA_Arena_Boundary'
# More rocks than the exported scene has, in the form of its rows: (module, group, location in cm from the centre, quaternion (x, y, z, w),
# scale of the 20 m mesh, height in m, how bare it is from 0 to 1). A group 'Far' or 'Pebble' has no collision.
EXTRA_ROCKS = ()
# Moves rocks of the exported scene: place in the list -> module, location in the export, move, in cm.
# 1013 is a low slab whose edge stood 80 cm inside the player's circle.
MOVED_ROCKS = {1013: ('flat_4', (-6914.8, 4750.6, -2341.2), (-170.0, 117.0, 0.0))}
# The small things stand this far above the plane, about the mean height of the sand.
SCATTER_LIFT = 1.2
SCATTER_CULL = {'Stone': 4500, 'Tuft': 9000, 'Twig': 0}
# Blender's watts to candelas is 1/(4 pi). The rest is by eye against the Blender picture (docs in the shared folder, unreal/README.md).
LIGHT_SCALE = {'Rake': 0.8, 'Flood': 0.8, 'Deep': 0.8}
SUN_SCALE = 0.5
# What a cloud pattern too coarse to see leaves of the light.
COARSE_CLOUD = 0.66
FOG_DENSITY = 0.95
EXPOSURE = 0.98
# Lights only the characters get, from the sides and below: direction, intensity in lux. No specular: the wet parts of the dragon's skin would sparkle.
FILL_COLOR = unreal.Color(r=255, g=232, b=214)
FILL_LIGHTS = (('FillLeft', (-1.0, 1.0, -0.35), 0.5), ('FillRight', (-1.0, -1.0, -0.35), 0.5), ('FillBack', (1.0, 0.2, -0.2), 0.4), ('FillBelow', (0.1, -1.0, 0.6), 0.4))
# Draws the edges of the knight's armor and sword: the specular of FillLeft alone, on the channel of the sun pools, which the dragon does not get.
KNIGHT_EDGE = ('KnightEdge', (-1.0, 1.0, -0.35), 0.5)
KNIGHT_EDGE_SPECULAR = 0.3


def spawn(actor_class, label, location=ORIGIN, rotation=unreal.Rotator()):
    actor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(actor_class, location, rotation)
    actor.set_actor_label(label)
    actor.set_folder_path(FOLDER)
    return actor


def channels(*enabled):
    value = unreal.LightingChannels()
    for index in range(3):
        value.set_editor_property('channel%d' % index, index in enabled)
    return value


def color(rgb):
    return unreal.MathLibrary.conv_linear_color_to_color(unreal.LinearColor(*rgb, 1.0), True)


def add_component(actor, component_class, name):
    subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    parameters = unreal.AddNewSubobjectParams()
    parameters.set_editor_property('parent_handle', subobjects.k2_gather_subobject_data_for_instance(actor)[0])
    parameters.set_editor_property('new_class', component_class)
    handle, _ = subobjects.add_new_subobject(parameters)
    subobjects.rename_subobject(handle, unreal.Text(name))
    return unreal.SubobjectDataBlueprintFunctionLibrary.get_object(subobjects.k2_find_subobject_data_from_handle(handle))


def group_actor(label):
    actor = spawn(unreal.Actor, label)
    if not actor.root_component:
        add_component(actor, unreal.SceneComponent, 'Root')
    actor.set_actor_location(ORIGIN, False, True)
    return actor


def transform(location, quaternion, scale):
    return unreal.Transform(location=unreal.Vector(*map(float, location)), rotation=unreal.Quat(*map(float, quaternion)).rotator(), scale=unreal.Vector(*map(float, scale)))


def stop_projectiles(component):
    """The rock is hit by the sweep of a boss projectile, which asks for world objects. Characters and the camera pass: the boundary stops the characters first."""
    component.set_collision_profile_name('Custom')
    component.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
    component.set_collision_object_type(unreal.CollisionChannel.ECC_WORLD_STATIC)
    component.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)


def add_instances(actor, name, mesh, material, transforms, values=None, cull=0, solid=False):
    component = add_component(actor, unreal.InstancedStaticMeshComponent, name)
    component.set_editor_property('mobility', unreal.ComponentMobility.STATIC)
    component.set_static_mesh(unreal.load_asset(ASSETS['mesh_path'](mesh)))
    component.set_material(0, unreal.load_asset(ASSETS['material_path'](material)))
    component.set_editor_property('can_ever_affect_navigation', False)
    component.set_editor_property('lighting_channels', channels(0, 1))
    if solid:
        stop_projectiles(component)
    else:
        component.set_collision_profile_name('NoCollision')
    if values:
        component.set_editor_property('num_custom_data_floats', len(values[0]))
    if cull:
        component.set_editor_property('instance_start_cull_distance', int(cull * 0.8))
        component.set_editor_property('instance_end_cull_distance', cull)
    component.add_instances(transforms, False, False)
    for index, row in enumerate(values or ()):
        for channel, value in enumerate(row):
            component.set_custom_data_value(index, channel, value, False)
    return len(transforms)


def check_circle(rocks):
    """No rock reaches into the circle the player walks in. A rock whose bounds do is checked by its vertices above the floor."""
    radius = unreal.load_asset(BOUNDARY_SETTINGS).get_editor_property('radius')
    vertices = {}
    for index, rock in enumerate(rocks):
        module, place = rock[0], transform(*rock[2:5])
        mesh = unreal.load_asset(ASSETS['mesh_path']('SM_' + module))
        bounds = mesh.get_bounds()
        middle = place.transform_location(bounds.origin)
        if math.hypot(middle.x, middle.y) - bounds.sphere_radius * max(rock[4]) > radius:
            continue
        if module not in vertices:
            description = mesh.get_static_mesh_description(0)
            vertices[module] = [description.get_vertex_position(unreal.VertexID(number)) for number in range(description.get_vertex_count())]
        nearest = min((math.hypot(point.x, point.y) for point in map(place.transform_location, vertices[module]) if point.z > 0.0), default=radius)
        if nearest < radius:
            raise RuntimeError('rock %d (%s) reaches %.0f cm into the circle of the player' % (index, module, radius - nearest))


def place_rocks(scene):
    rocks = [list(rock) for rock in scene['rocks']]
    for index, (module, place, offset) in MOVED_ROCKS.items():
        if rocks[index][0] != module or math.dist(rocks[index][2], place) > 1.0:
            raise RuntimeError('rock %d is now %s at %s: the export changed, look for the rock to move again' % (index, rocks[index][0], rocks[index][2]))
        rocks[index][2] = [value + moved for value, moved in zip(rocks[index][2], offset)]
    rocks += [list(rock) for rock in EXTRA_ROCKS]
    check_circle(rocks)
    actor = group_actor('Rocks')
    rng = random.Random(5)
    counts = {}
    for group in ('Near', 'Far', 'Pebble'):
        for module in scene['modules']:
            chosen = [rock for rock in rocks if rock[0] == module and (rock[1] if rock[1] in ('Far', 'Pebble') else 'Near') == group]
            if chosen:
                counts[group + '_' + module] = add_instances(
                    actor, group + '_' + module, 'SM_' + module, ASSETS['asset_name']('MI_' + module), [transform(*rock[2:5]) for rock in chosen],
                    [(rock[5], rock[6], rng.random()) for rock in chosen], solid=group == 'Near')
    return counts


def place_scatter(scene):
    actor = group_actor('Scatter')
    counts = {}
    for name in scene['scatter']:
        with open(ASSETS['EXPORT'] + name + '.json') as file:
            rows = json.load(file)
        kind = name[1:-2]
        material = {'Stone': 'MI_Arena_Stones' if int(name[-1]) < 5 else 'MI_Arena_Rocks', 'Tuft': 'M_Arena_Tuft', 'Twig': 'MI_Arena_Twigs'}[kind]
        counts[name] = add_instances(actor, name[1:], 'SM_' + name, material,
                                     [transform((row[0], row[1], row[2] + SCATTER_LIFT), row[3:7], [row[7]] * 3) for row in rows], cull=SCATTER_CULL[kind])
    return counts


def place_mesh(label, mesh, material, **properties):
    actor = spawn(unreal.StaticMeshActor, label)
    component = actor.static_mesh_component
    component.set_static_mesh(unreal.load_asset(mesh))
    component.set_material(0, unreal.load_asset(ASSETS['material_path'](material)))
    component.set_collision_profile_name('NoCollision')
    component.set_editor_property('can_ever_affect_navigation', False)
    component.set_editor_property('lighting_channels', channels(0, 1))
    for key, value in properties.items():
        component.set_editor_property(key, value)
    return actor


def place_floor_and_air(scene):
    unlit = {'cast_shadow': False, 'affect_dynamic_indirect_lighting': False, 'visible_in_ray_tracing': False}
    place_mesh('FloorSurface', ASSETS['mesh_path']('SM_Floor'), 'M_Arena_Floor')
    place_mesh('Ground', ASSETS['mesh_path']('SM_Ground'), 'M_Arena_Ground')
    for name, _ in scene['mist']:
        place_mesh(name[3:], ASSETS['mesh_path'](name), ASSETS['asset_name'](name.replace('SM_', 'MI_')), **unlit)
    sky = place_mesh('Sky', '/Engine/BasicShapes/Sphere', 'M_Arena_Sky', affect_distance_field_lighting=False, **unlit)
    sky.set_actor_scale3d(unreal.Vector(4000.0, 4000.0, 4000.0))


def place_sun(light):
    component = spawn(unreal.DirectionalLight, light['name'], unreal.Vector(0.0, 0.0, 3000.0), unreal.MathLibrary.make_rot_from_x(unreal.Vector(*light['dir']))).light_component
    component.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'intensity': light['energy'] * SUN_SCALE, 'light_color': color(light['color']), 'light_source_angle': light['angle'],
        'lighting_channels': channels(2), 'atmosphere_sun_light': False, 'forward_shading_priority': 1 if light['name'] == 'DragonKey' else 0})


def place_spot(index, light):
    half = math.radians(light['angle'] / 2)
    is_floor_sun = light['name'].startswith('FloorSun')
    intensity = light['energy'] / (4 * math.pi) * LIGHT_SCALE.get(light['name'].split('.')[0], 1.0)
    if 0 < light['cloud'] and not ASSETS['has_cloud'](light):
        intensity *= COARSE_CLOUD
    location = unreal.Vector(*light['pos']) + ORIGIN
    component = spawn(unreal.SpotLight, light['name'], location, unreal.MathLibrary.make_rot_from_x(unreal.Vector(*light['dir']))).light_component
    component.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'intensity_units': unreal.LightUnits.CANDELAS, 'intensity': intensity, 'light_color': color(light['color']),
        'outer_cone_angle': min(math.degrees(half), 80.0),
        # The inner cone nearest to a spot of Blender with its blend at 1.
        'inner_cone_angle': math.degrees(math.acos(math.cos(half) + 0.707 * (1 - math.cos(half)))),
        'source_radius': light['soft'] * 100.0, 'attenuation_radius': 45000.0 if light['name'].startswith('Deep') else 25000.0,
        'lighting_channels': channels(1) if is_floor_sun else channels(0)})
    if ASSETS['has_cloud'](light):
        component.set_editor_property('light_function_material', unreal.load_asset(ASSETS['material_path'](ASSETS['cloud_name'](index))))
        component.set_editor_property('light_function_fade_distance', 1e6)


def place_fill(name, direction, intensity, properties):
    component = spawn(unreal.DirectionalLight, name, unreal.Vector(0.0, 0.0, 3000.0), unreal.MathLibrary.make_rot_from_x(unreal.Vector(*direction))).light_component
    component.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'intensity': intensity, 'light_color': FILL_COLOR, 'cast_shadows': False, 'atmosphere_sun_light': False,
        'forward_shading_priority': -1, **properties})


def place_lights(scene):
    for index, light in enumerate(scene['lights']):
        if light['type'] == 'SUN':
            place_sun(light)
        else:
            place_spot(index, light)
    for name, direction, intensity in FILL_LIGHTS:
        place_fill(name, direction, intensity, {'specular_scale': 0.0, 'lighting_channels': channels(2)})
    place_fill(*KNIGHT_EDGE, {'specular_scale': KNIGHT_EDGE_SPECULAR, 'diffuse_scale': 0.0, 'lighting_channels': channels(1)})
    sky = spawn(unreal.SkyLight, 'SkyLight').light_component
    sky.set_editor_properties({
        'mobility': unreal.ComponentMobility.MOVABLE, 'source_type': unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP,
        'cubemap': unreal.load_asset('/Engine/EngineResources/GrayLightTextureCube'), 'intensity': 0.2, 'light_color': color((1.0, 0.8, 0.76)),
        'lower_hemisphere_is_black': False})


def place_fog_and_exposure():
    fog = spawn(unreal.ExponentialHeightFog, 'Fog').component
    fog.set_editor_properties({
        'fog_density': 0.0455 * FOG_DENSITY, 'fog_height_falloff': 0.317, 'fog_inscattering_luminance': unreal.LinearColor(0.150, 0.114, 0.114, 1.0), 'fog_max_opacity': 0.94,
        'start_distance': 8000.0, 'fog_cutoff_distance': 150000.0})
    high = unreal.ExponentialHeightFogData()
    high.set_editor_property('fog_density', 0.0273 * FOG_DENSITY)
    high.set_editor_property('fog_height_falloff', 0.001)
    fog.set_editor_property('second_fog_data', high)
    volume = spawn(unreal.PostProcessVolume, 'PostProcess')
    volume.set_editor_property('unbound', True)
    volume.set_editor_property('priority', 10.0)
    settings = volume.get_editor_property('settings')
    for key, value in {'auto_exposure_method': unreal.AutoExposureMethod.AEM_MANUAL, 'auto_exposure_apply_physical_camera_exposure': False, 'auto_exposure_bias': EXPOSURE}.items():
        settings.set_editor_property('override_' + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property('settings', settings)


def dress():
    scene = ASSETS['scene']()
    counts = {'rocks': sum(place_rocks(scene).values()), 'scatter': sum(place_scatter(scene).values()), 'lights': len(scene['lights']) + len(FILL_LIGHTS) + 1}
    place_floor_and_air(scene)
    place_lights(scene)
    place_fog_and_exposure()
    return counts

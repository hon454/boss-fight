# Places the footstep surface lanes in Maps/Sandbox: stone, dirt and one without a physical material. Each lane is a thin
# engine cube on the floor along +X, left of the start so the existing scenarios (start at the PlayerStart, dummy 8m ahead,
# move right) do not cross them. Re-running replaces the lanes.
# Run in the editor with Tools\Editor.ps1 python with Maps/Sandbox loaded:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Footstep/build_footstep_sandbox_zones.py', encoding='utf-8').read())
#   result = build_footstep_sandbox_zones()
import unreal

LEVEL = '/Game/_BossFight/Maps/Sandbox'
FOOTSTEP_FOLDER = '/Game/_BossFight/Shared/Footstep'
CUBE = '/Engine/BasicShapes/Cube'
BASE_MATERIAL = '/Engine/BasicShapes/BasicShapeMaterial'
FOLDER = 'FootstepZones'
LABEL_PREFIX = 'FootstepZone_'

LANE_LENGTH_CM = 8000.0
LANE_WIDTH_CM = 800.0
LANE_THICKNESS_CM = 2.0
LANE_START_X_CM = -4000.0
LANES = [
    {'name': 'Stone', 'y': -3000.0, 'physical_material': FOOTSTEP_FOLDER + '/PM_Stone', 'color': (0.30, 0.30, 0.32)},
    {'name': 'Dirt', 'y': -4500.0, 'physical_material': FOOTSTEP_FOLDER + '/PM_Dirt', 'color': (0.36, 0.24, 0.13)},
    {'name': 'Default', 'y': -6000.0, 'physical_material': None, 'color': (0.70, 0.70, 0.70)},
]


def _material(lane):
    name = 'MI_FootstepZone_' + lane['name']
    path = '%s/%s' % (FOOTSTEP_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        instance = unreal.load_asset(path)
    else:
        factory = unreal.MaterialInstanceConstantFactoryNew()
        instance = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOOTSTEP_FOLDER, unreal.MaterialInstanceConstant, factory)
    unreal.MaterialEditingLibrary.set_material_instance_parent(instance, unreal.load_asset(BASE_MATERIAL))
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(instance, 'Color', unreal.LinearColor(*lane['color'], 1.0))
    unreal.EditorAssetLibrary.save_loaded_asset(instance, False)
    return instance


def build_footstep_sandbox_zones():
    world = unreal.EditorLevelLibrary.get_editor_world()
    if not world.get_path_name().startswith(LEVEL):
        raise RuntimeError('load %s first, open level is %s' % (LEVEL, world.get_path_name()))
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label().startswith(LABEL_PREFIX):
            actors.destroy_actor(actor)
    mesh = unreal.load_asset(CUBE)
    report = []
    for lane in LANES:
        center = unreal.Vector(LANE_START_X_CM + LANE_LENGTH_CM / 2, lane['y'], LANE_THICKNESS_CM / 2)
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, center)
        actor.set_actor_label(LABEL_PREFIX + lane['name'])
        actor.set_folder_path(FOLDER)
        actor.set_actor_scale3d(unreal.Vector(LANE_LENGTH_CM / 100, LANE_WIDTH_CM / 100, LANE_THICKNESS_CM / 100))
        component = actor.static_mesh_component
        component.set_static_mesh(mesh)
        component.set_material(0, _material(lane))
        if lane['physical_material']:
            component.set_phys_material_override(unreal.load_asset(lane['physical_material']))
        override = component.get_editor_property('body_instance').get_editor_property('phys_material_override')
        report.append({'lane': lane['name'], 'center': [center.x, center.y, center.z],
                       'physical_material': override.get_path_name() if override else None})
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    return report

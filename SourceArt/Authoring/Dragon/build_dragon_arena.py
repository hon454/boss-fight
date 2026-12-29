# Builds Maps/Arena, the level of the dragon fight (옛 스펙 2026-12-14-dragon-combat-ai): the plane everyone stands on, the player start, one coiled
# dragon that starts with its AI on, the boundary the fight stays in (spec Q-036) and the desert around it (spec Q-046, Arena/build_arena_scene.py).
# The first run copies Maps/Sandbox for its floor plane. Later runs keep that plane and place everything else again.
# The boundary's values live in Maps/DA_Arena_Boundary. The script creates that asset once and never writes over it: the radius is tuned by play.
# Before the first run in a workspace: the export and the bake of Arena/, then Arena/build_arena_assets.py if its assets are not there,
# then Arena/build_arena_drifts.py. It also runs after every change of the rocks.
# Run in the editor (execute_python), outside PIE:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> builds and saves the level, returns its actors
import unreal

LEVEL = '/Game/_BossFight/Maps/Arena'
TEMPLATE = '/Game/_BossFight/Maps/Sandbox'
DRAGON = '/Game/_BossFight/Dragon/BP_Dragon'
DRESSING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Arena/build_arena_scene.py'
# What the arena takes from Sandbox. Every other actor is removed.
KEEP = ('PlayerStart', 'Floor')
# The plane is only stood on. It reaches past the far end of the longest boss move that leaves the boundary.
FLOOR_HALF_SIZE = 20000.0
# The actors stand at the height they have in Sandbox. The dragon faces the player start.
DRAGON_LOCATION = unreal.Vector(0.0, 0.0, 88.0)
DRAGON_YAW = 180.0
# Farther from the dragon than Combat.AwakenDistance (3500 cm): the player runs 3.5 s before the intro (spec Q-028).
PLAYER_START_LOCATION = unreal.Vector(-5000.0, 0.0, 92.0)
PLAYER_START_YAW = 0.0
# 10 m from the dragon toward the player start, the middle of the desert's floor.
BOUNDARY_CENTER = unreal.Vector(-1000.0, 0.0, 0.0)
BOUNDARY_SETTINGS = '/Game/_BossFight/Maps/DA_Arena_Boundary'


def boundary_settings():
    if unreal.EditorAssetLibrary.does_asset_exist(BOUNDARY_SETTINGS):
        return unreal.load_asset(BOUNDARY_SETTINGS)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFArenaBoundarySettings)
    folder, name = BOUNDARY_SETTINGS.rsplit('/', 1)
    settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.BFArenaBoundarySettings, factory)
    if not unreal.EditorAssetLibrary.save_loaded_asset(settings):
        raise RuntimeError('cannot save ' + BOUNDARY_SETTINGS)
    return settings


def hide_floor(floor):
    component = floor.static_mesh_component
    component.set_visibility(False)
    component.set_editor_property('cast_shadow', False)
    component.set_editor_property('affect_distance_field_lighting', False)
    half_size = component.static_mesh.get_bounds().box_extent
    floor.set_actor_scale3d(unreal.Vector(FLOOR_HALF_SIZE / half_size.x, FLOOR_HALF_SIZE / half_size.y, floor.get_actor_scale3d().z))


def build():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(LEVEL):
        opened = levels.load_level(LEVEL)
    else:
        opened = levels.new_level_from_template(LEVEL, TEMPLATE)
    if not opened:
        raise RuntimeError('cannot open ' + LEVEL)
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label() not in KEEP:
            actors.destroy_actor(actor)
    kept = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    hide_floor(kept['Floor'])
    start = kept['PlayerStart']
    start.set_actor_location_and_rotation(PLAYER_START_LOCATION, unreal.Rotator(yaw=PLAYER_START_YAW), False, True)
    dragon = actors.spawn_actor_from_class(unreal.EditorAssetLibrary.load_blueprint_class(DRAGON), DRAGON_LOCATION, unreal.Rotator(yaw=DRAGON_YAW))
    dragon.set_actor_label('Dragon')
    settings = boundary_settings()
    boundary = actors.spawn_actor_from_class(unreal.BFArenaBoundary, BOUNDARY_CENTER)
    boundary.set_actor_label('ArenaBoundary')
    boundary.set_editor_property('settings', settings)
    dressing = {'__name__': 'build_arena_scene'}
    exec(open(DRESSING, encoding='utf-8').read(), dressing)
    counts = dressing['dress']()
    saved = levels.save_current_level()
    return {'saved': saved, 'dressing': counts, 'start_ai_on_begin_play': dragon.get_editor_property('start_ai_on_begin_play'),
            'boundary': {name: settings.get_editor_property(name) for name in ('radius', 'body_margin', 'boss_margin', 'ring_height', 'ring_thickness', 'ring_segments')},
            'actors': ['%s %s yaw=%.1f' % (a.get_actor_label(), a.get_actor_location().to_tuple(), a.get_actor_rotation().yaw) for a in actors.get_all_level_actors()]}

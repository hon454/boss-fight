# Builds Maps/Arena, the level of the dragon fight (docs/specs/archive/2026-12-14-dragon-combat-ai.md): flat floor, light, the player start
# and one coiled dragon that starts with its AI on. The first run copies Maps/Sandbox for its floor, sky and light. Later runs keep
# those and place the player start and the dragon again.
# Run in the editor (execute_python), outside PIE:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> builds and saves the level, returns its actors
import unreal

LEVEL = '/Game/_BossFight/Maps/Arena'
TEMPLATE = '/Game/_BossFight/Maps/Sandbox'
DRAGON = '/Game/_BossFight/Dragon/BP_Dragon'
# What the arena takes from Sandbox. Every other actor is removed.
KEEP = ('DirectionalLight', 'SkyAtmosphere', 'SkyLight', 'ExponentialHeightFog', 'VolumetricCloud', 'PlayerStart', 'SM_SkySphere', 'Floor')
# The actors stand at the height they have in Sandbox. The dragon faces the player start.
DRAGON_LOCATION = unreal.Vector(0.0, 0.0, 88.0)
DRAGON_YAW = 180.0
# Farther from the dragon than Combat.AwakenDistance (2500 cm) and than its longest pattern (3500 cm).
PLAYER_START_LOCATION = unreal.Vector(-4000.0, 0.0, 92.0)
PLAYER_START_YAW = 0.0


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
    start = next(a for a in actors.get_all_level_actors() if a.get_actor_label() == 'PlayerStart')
    start.set_actor_location_and_rotation(PLAYER_START_LOCATION, unreal.Rotator(yaw=PLAYER_START_YAW), False, True)
    dragon = actors.spawn_actor_from_class(unreal.EditorAssetLibrary.load_blueprint_class(DRAGON), DRAGON_LOCATION, unreal.Rotator(yaw=DRAGON_YAW))
    dragon.set_actor_label('Dragon')
    saved = levels.save_current_level()
    return {'saved': saved, 'start_ai_on_begin_play': dragon.get_editor_property('start_ai_on_begin_play'),
            'actors': ['%s %s yaw=%.1f' % (a.get_actor_label(), a.get_actor_location().to_tuple(), a.get_actor_rotation().yaw) for a in actors.get_all_level_actors()]}

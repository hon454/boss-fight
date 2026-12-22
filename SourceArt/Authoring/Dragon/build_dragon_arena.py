# Builds Maps/Arena, the level of the dragon fight (옛 스펙 2026-12-14-dragon-combat-ai): flat floor, light, the player start,
# one coiled dragon that starts with its AI on and the boundary the fight stays in (spec Q-036). The first run copies Maps/Sandbox for
# its floor, sky and light. Later runs keep those and place the player start, the dragon and the boundary again.
# The boundary's values live in Maps/DA_Arena_Boundary. The script creates that asset and its wall material once and never writes over
# them: the radius is tuned by play. To make one of them again, delete it and run the script. Settings that lost their material get the
# script's material back.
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
# Farther from the dragon than Combat.AwakenDistance (3500 cm): the player runs 3.5 s before the intro (spec Q-028).
PLAYER_START_LOCATION = unreal.Vector(-5000.0, 0.0, 92.0)
PLAYER_START_YAW = 0.0
# 10 m from the dragon toward the player start, so that the player starts 10 m inside a circle of radius 50 m (spec Q-036).
BOUNDARY_CENTER = unreal.Vector(-1000.0, 0.0, 0.0)
BOUNDARY_SETTINGS = '/Game/_BossFight/Maps/DA_Arena_Boundary'
WALL_MATERIAL = '/Game/_BossFight/Maps/M_Arena_Boundary'
WALL_COLOR = unreal.LinearColor(0.16, 0.17, 0.19, 1.0)
WALL_LINE_COLOR = unreal.LinearColor(0.05, 0.055, 0.065, 1.0)
WALL_ROUGHNESS = 0.9
# 1 on the lines of a grid around the boundary's centre: one line per degree (87 cm apart at 50 m) and one per metre of height, 3 cm wide.
# Every block computes the same grid from the world position, so blocks that overlap do not flicker.
WALL_GRID = '''
float angle = atan2(Offset.y, Offset.x) * 57.29578;
float2 cells = float2(angle, Offset.z / 100.0);
float2 halfWidth = float2(1.5 / (length(Offset.xy) * 0.01745329), 0.015);
float2 pixel = max(fwidth(cells), 0.0001);
float2 gap = abs(frac(cells - 0.5) - 0.5);
float2 lines = saturate((halfWidth - gap) / pixel + 0.5) * saturate(2.0 * halfWidth / pixel);
return abs(Normal.z) > 0.5 ? lines.x : max(lines.x, lines.y);
'''


def make_asset(path, asset_class, factory, fill):
    """Creates the asset, fills it and saves it. When a step fails, no unsaved asset stays behind for the next run to take as finished."""
    folder, name = path.rsplit('/', 1)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, asset_class, factory)
    if not asset:
        raise RuntimeError('cannot create ' + path)
    try:
        fill(asset)
        if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
            raise RuntimeError('cannot save ' + path)
    except Exception:
        unreal.EditorAssetLibrary.delete_loaded_asset(asset)
        raise
    return asset


def fill_wall_material(material):
    editing = unreal.MaterialEditingLibrary

    def node(cls, x, y, **properties):
        expression = editing.create_material_expression(material, cls, x, y)
        expression.set_editor_properties(properties)
        return expression

    def connect(source, target, pin=''):
        if not editing.connect_material_expressions(source, '', target, pin):
            raise RuntimeError('cannot connect ' + target.get_name() + '.' + pin)

    offset = node(unreal.MaterialExpressionSubtract, -900, 0)
    connect(node(unreal.MaterialExpressionWorldPosition, -1150, 0), offset, 'A')
    connect(node(unreal.MaterialExpressionActorPositionWS, -1150, 120), offset, 'B')
    # The world position is in large-world precision, which a custom expression cannot do arithmetic with.
    near_offset = node(unreal.MaterialExpressionTruncateLWC, -750, 0)
    connect(offset, near_offset)
    inputs = []
    for input_name in ('Offset', 'Normal'):
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property('input_name', input_name)
        inputs.append(custom_input)
    grid = node(unreal.MaterialExpressionCustom, -550, 0, code=WALL_GRID, inputs=inputs, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description='Grid')
    connect(near_offset, grid, 'Offset')
    connect(node(unreal.MaterialExpressionVertexNormalWS, -750, 120), grid, 'Normal')
    color = node(unreal.MaterialExpressionLinearInterpolate, -250, 0)
    connect(node(unreal.MaterialExpressionConstant3Vector, -550, -300, constant=WALL_COLOR), color, 'A')
    connect(node(unreal.MaterialExpressionConstant3Vector, -550, -150, constant=WALL_LINE_COLOR), color, 'B')
    connect(grid, color, 'Alpha')
    editing.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
    editing.connect_material_property(node(unreal.MaterialExpressionConstant, -250, 200, r=WALL_ROUGHNESS), '', unreal.MaterialProperty.MP_ROUGHNESS)
    # The rings are instanced meshes. Without the saved usage a packaged game draws them with the engine's default material.
    editing.set_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    editing.recompile_material(material)


def wall_material():
    if unreal.EditorAssetLibrary.does_asset_exist(WALL_MATERIAL):
        return unreal.load_asset(WALL_MATERIAL)
    return make_asset(WALL_MATERIAL, unreal.Material, unreal.MaterialFactoryNew(), fill_wall_material)


def boundary_settings():
    # First, on every run: a material that was deleted is made again, and settings are never made without one.
    material = wall_material()
    if not unreal.EditorAssetLibrary.does_asset_exist(BOUNDARY_SETTINGS):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFArenaBoundarySettings)
        return make_asset(BOUNDARY_SETTINGS, unreal.BFArenaBoundarySettings, factory, lambda made: made.set_editor_property('wall_material', material))
    settings = unreal.load_asset(BOUNDARY_SETTINGS)
    if not settings.get_editor_property('wall_material'):
        settings.set_editor_property('wall_material', material)
        if not unreal.EditorAssetLibrary.save_loaded_asset(settings):
            raise RuntimeError('cannot save ' + BOUNDARY_SETTINGS)
    return settings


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
    settings = boundary_settings()
    boundary = actors.spawn_actor_from_class(unreal.BFArenaBoundary, BOUNDARY_CENTER)
    boundary.set_actor_label('ArenaBoundary')
    boundary.set_editor_property('settings', settings)
    saved = levels.save_current_level()
    return {'saved': saved, 'start_ai_on_begin_play': dragon.get_editor_property('start_ai_on_begin_play'),
            'boundary': {name: settings.get_editor_property(name) for name in ('radius', 'body_margin', 'boss_margin', 'curb_height', 'wall_setback', 'wall_height', 'wall_thickness', 'wall_segments')},
            'actors': ['%s %s yaw=%.1f' % (a.get_actor_label(), a.get_actor_location().to_tuple(), a.get_actor_rotation().yaw) for a in actors.get_all_level_actors()]}

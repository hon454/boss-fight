# Puts a soft dark spot on the floor under each foot of the dragon and the knight, and a wide faint one under the dragon's body (spec Q-046).
# Most of the arena's floor is in shade, where a cast shadow does not show, and the feet looked as if they floated.
# Makes the decal material M_Arena_ContactShade and one DA_*_ContactShade for each character, and gives it to the ContactShade component of BP_Dragon and
# BP_PlayerCharacter. A spot hangs on the bone and looks straight down. The material fades it by the height of the bone over the floor, so a lifted foot loses its spot. The characters themselves take no decals.
# Run in the editor (execute_python), outside PIE. A second run writes the values below over tuned ones:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()
import unreal

ASSETS = {'__name__': 'build_arena_assets'}
exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Arena/build_arena_assets.py', encoding='utf-8').read(), ASSETS)
MATERIAL = 'M_Arena_ContactShade'
# Blueprint -> settings, spots: bone, reach down in cm, half width in cm, opacity in the middle when the bone is at the floor.
CHARACTERS = {
    '/Game/_BossFight/Dragon/BP_Dragon': ('/Game/_BossFight/Dragon/DA_Dragon_ContactShade', (
        ('MetaCarpals_l', 200.0, 290.0, 1.0),
        ('MetaCarpals_r', 200.0, 290.0, 1.0),
        ('Ball_l', 200.0, 270.0, 1.0),
        ('Ball_r', 200.0, 270.0, 1.0),
        ('Spine_03', 900.0, 750.0, 0.9),
        ('Pelvis', 900.0, 700.0, 0.9),
    )),
    '/Game/_BossFight/Player/BP_PlayerCharacter': ('/Game/_BossFight/Player/DA_Player_ContactShade', (
        ('ball_l', 40.0, 32.0, 0.9),
        ('ball_r', 40.0, 32.0, 0.9),
        ('pelvis', 220.0, 75.0, 0.9),
    )),
}


def build_material():
    graph = ASSETS['Graph'](MATERIAL, material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    graph.output(graph.constant(0.0, 0.0, 0.0), ASSETS['MP'].MP_BASE_COLOR)
    # A decal of Substrate writes these two as well. Their defaults make the floor look wet.
    graph.output(graph.constant(1.0), ASSETS['MP'].MP_ROUGHNESS)
    graph.output(graph.constant(0.0), ASSETS['MP'].MP_SPECULAR)
    # How far the floor lies under the bone. The UV runs over the width of the spot. The alpha of the decal's color fades it out with a dying body.
    drop = graph.node('TruncateLWC', {'': graph.node('Subtract', {'A': graph.node('ActorPositionWS'), 'B': graph.node('WorldPosition')})})
    code = 'float2 d = UV*2-1; float r = saturate(1-dot(d, d)); return smoothstep(0, 1, r)*saturate(1-abs(Drop.z)/Reach)*Strength*Fade;'
    graph.output(graph.code(code, {'UV': graph.node('TextureCoordinate'), 'Drop': drop, 'Reach': graph.scalar('Reach', 170.0), 'Strength': graph.scalar('Strength', 0.85),
                                   'Fade': (graph.node('DecalColor'), 'A')}, 1), ASSETS['MP'].MP_OPACITY)
    graph.save()


def build_settings(path, spots):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        settings = unreal.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFContactShadeSettings)
        folder, name = path.rsplit('/', 1)
        settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.BFContactShadeSettings, factory)
    values = []
    for bone, reach, half_width, opacity in spots:
        value = unreal.BFContactShadeSpot()
        if not value.import_text('(Bone="%s",Reach=%f,HalfWidth=%f,Opacity=%f)' % (bone, reach, half_width, opacity)):
            raise RuntimeError('cannot read the spot of ' + bone)
        values.append(value)
    settings.set_editor_properties({'material': unreal.load_asset(ASSETS['material_path'](MATERIAL)), 'spots': values})
    if not unreal.EditorAssetLibrary.save_loaded_asset(settings, False):
        raise RuntimeError('cannot save ' + path)
    return settings


def assign(path, settings):
    blueprint = unreal.load_asset(path)
    unreal.get_default_object(blueprint.generated_class()).get_editor_property('contact_shade').set_editor_property('settings', settings)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    if not unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False):
        raise RuntimeError('cannot save ' + path)


def build():
    build_material()
    for path, (settings, spots) in CHARACTERS.items():
        assign(path, build_settings(settings, spots))
    return {settings: len(spots) for settings, spots in CHARACTERS.values()}

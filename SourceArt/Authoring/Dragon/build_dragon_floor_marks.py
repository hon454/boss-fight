# Builds the marks that the dragon's fight leaves on the floor until it ends (Q-053): the textures Textures/T_Dragon_FloorMark_*, the decal material
# Materials/M_Dragon_FloorMark with an instance for each kind of mark, and FX/DA_Dragon_FloorMarks, which says which cue leaves which mark. Then it
# gives the settings to the cues and makes the burst cues children of BFGameplayCueNotify_FloorMark.
# Run SourceArt/Authoring/FloorMarks/make_floor_marks.py first for the pictures. A cue that another script makes anew needs this script after it.
# Run in the editor with Tools\Editor.ps1 python, outside PIE. A second run writes the values below over tuned ones:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()
import importlib
import sys

import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
if PROJECT + 'SourceArt/Authoring' not in sys.path:
    sys.path.insert(0, PROJECT + 'SourceArt/Authoring')
import shared_sources

importlib.reload(shared_sources)
ASSETS = {'__name__': 'build_arena_assets'}
exec(open(PROJECT + 'SourceArt/Authoring/Arena/build_arena_assets.py', encoding='utf-8').read(), ASSETS)
EAL, MEL, MP = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.MaterialProperty
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
D = '/Game/_BossFight/Dragon'
MATERIAL = 'M_Dragon_FloorMark'
SETTINGS = D + '/FX/DA_Dragon_FloorMarks'
CLAWS = D + '/ClawTrail/DA_Dragon_ClawTrail'

# --- Values. The color is that of the floor's own shade and never black: marks on top of each other end at that color, not below it.
# Color, Pale: where the picture is dark and where it is not. Strength: the opacity of the whole mark. Bumps: the slope of the picture's surface.
KINDS = {
    'Scorch': {'Color': (0.045, 0.038, 0.031), 'Pale': (0.095, 0.078, 0.06), 'Strength': 0.85, 'Bumps': 1.0},
    'Crack': {'Color': (0.018, 0.014, 0.011), 'Pale': (0.17, 0.135, 0.095), 'Strength': 0.85, 'Bumps': 1.5},
    'Claw': {'Color': (0.03, 0.024, 0.018), 'Pale': (0.2, 0.155, 0.105), 'Strength': 1.0, 'Bumps': 1.5},
}
# Under the generated sources (shared_sources.py).
PICTURES = ['FloorMarks/T_Dragon_FloorMark_%s.png' % kind for kind in KINDS]
MAX_MARKS, FADE_OUT, HALF_HEIGHT = 40, 8.0, 28.0
# cue, bone, kind, half length, half width, opacity, seconds to appear
SPOTS = (
    ('ClawSlam', None, 'Crack', 430.0, 430.0, 1.0, 0.0),
    ('DiveSlam', 'Jaw', 'Crack', 600.0, 600.0, 1.0, 0.0),
    ('RearingFireballsLanding', 'MetaCarpals_l', 'Crack', 330.0, 330.0, 0.9, 0.0),
    ('RearingFireballsLanding', 'MetaCarpals_r', 'Crack', 330.0, 330.0, 0.9, 0.0),
    ('FireballExplosion', None, 'Scorch', 330.0, 330.0, 1.0, 0.5),
)
# cue, half length, half width, opacity, seconds to appear, spread of the fire, reach, least distance between two marks
STREAMS = (
    ('Breath', 480.0, 360.0, 1.0, 1.0, 8.0, 3000.0, 600.0),
    ('FlameSweep', 480.0, 360.0, 1.0, 1.0, 8.0, 2000.0, 1100.0),
    ('BackJumpBreath', 480.0, 360.0, 1.0, 1.0, 8.0, 2200.0, 1000.0),
    ('RushCombo', 480.0, 360.0, 1.0, 1.0, 8.0, 1600.0, 1000.0),
)
SLIDE_CUES = ('Footfall.Heavy',)
# half length at least and at most, half width, opacity, shortest way
SLIDE = (170.0, 420.0, 170.0, 1.0, 120.0)
# The cues that hold the settings: path, whether it is a burst.
CUES = (
    ('/Cues/GC_Dragon_ClawSlam', True), ('/Cues/GC_Dragon_FireballExplosion', True), ('/FX/Ground/GC_Dragon_FootfallHeavy', True),
    ('/Cues/GC_Dragon_DiveSlam', False), ('/Cues/GC_Dragon_RearingFireballsLanding', False),
    ('/Cues/GC_Dragon_Breath', False), ('/Cues/GC_Dragon_FlameSweep', False), ('/Cues/GC_Dragon_BackJumpBreath', False), ('/Cues/GC_Dragon_RushCombo', False),
)


def save(asset):
    if not EAL.save_loaded_asset(asset, False):
        raise RuntimeError('cannot save ' + asset.get_path_name())


def texture_path(kind):
    return D + '/Textures/T_Dragon_FloorMark_' + kind


def instance_path(kind):
    return D + '/Materials/MI_Dragon_FloorMark_' + kind


def textures():
    tasks = []
    for kind, picture in zip(KINDS, shared_sources.generated(PICTURES)):
        task = unreal.AssetImportTask()
        folder, name = texture_path(kind).rsplit('/', 1)
        task.set_editor_properties({'filename': picture, 'destination_path': folder, 'destination_name': name, 'replace_existing': True, 'automated': True, 'save': False})
        tasks.append(task)
    TOOLS.import_asset_tasks(tasks)
    for kind in KINDS:
        asset = unreal.load_asset(texture_path(kind))
        for name, value in (('srgb', False), ('compression_settings', unreal.TextureCompressionSettings.TC_BC7), ('lod_group', unreal.TextureGroup.TEXTUREGROUP_EFFECTS),
                            ('address_x', unreal.TextureAddress.TA_CLAMP), ('address_y', unreal.TextureAddress.TA_CLAMP)):
            asset.set_editor_property(name, value)
        save(asset)


def material():
    # Graph makes its material in the arena's folder. An asset that exists is filled where it is, so make this one first and hand it over.
    path = D + '/Materials/' + MATERIAL
    if not EAL.does_asset_exist(path):
        TOOLS.create_asset(MATERIAL, D + '/Materials', unreal.Material, unreal.MaterialFactoryNew())
    ASSETS['material_path'] = lambda name: D + '/Materials/' + name
    graph = ASSETS['Graph'](MATERIAL, material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT)
    picture = graph.node('TextureSampleParameter2D', parameter_name='Mark', texture=unreal.load_asset(texture_path('Scorch')), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    color = graph.node('VectorParameter', parameter_name='Color', default_value=unreal.LinearColor(0.05, 0.04, 0.03, 1.0))
    pale = graph.node('VectorParameter', parameter_name='Pale', default_value=unreal.LinearColor(0.2, 0.16, 0.11, 1.0))
    graph.output(graph.node('LinearInterpolate', {'A': pale, 'B': color, 'Alpha': (picture, 'B')}), MP.MP_BASE_COLOR)
    slope = graph.code('float2 n = M*2-1.00392; return normalize(float3(n*Bumps, sqrt(saturate(1-dot(n, n)))));',
                       {'M': graph.node('AppendVector', {'A': (picture, 'R'), 'B': (picture, 'G')}), 'Bumps': graph.scalar('Bumps', 1.0)}, 3)
    graph.output(slope, MP.MP_NORMAL)
    # A decal of Substrate writes these two as well. Their defaults make the floor look wet.
    graph.output(graph.constant(0.95), MP.MP_ROUGHNESS)
    graph.output(graph.constant(0.2), MP.MP_SPECULAR)
    graph.output(graph.code('return M*Strength*Share*Age;', {'M': (picture, 'A'), 'Strength': graph.scalar('Strength', 0.7), 'Share': (graph.node('DecalColor'), 'A'),
                                                             'Age': graph.node('DecalLifetimeOpacity')}, 1), MP.MP_OPACITY)
    graph.save()
    return graph.material


def instances(parent):
    for kind, values in KINDS.items():
        path = instance_path(kind)
        folder, name = path.rsplit('/', 1)
        asset = unreal.load_asset(path) if EAL.does_asset_exist(path) else TOOLS.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(asset, parent)
        MEL.set_material_instance_texture_parameter_value(asset, 'Mark', unreal.load_asset(texture_path(kind)))
        for key in ('Color', 'Pale'):
            MEL.set_material_instance_vector_parameter_value(asset, key, unreal.LinearColor(*values[key], 1.0))
        for key in ('Strength', 'Bumps'):
            MEL.set_material_instance_scalar_parameter_value(asset, key, values[key])
        MEL.update_material_instance(asset)
        save(asset)


def shape(kind, half_length, half_width, opacity, appear):
    path = instance_path(kind)
    return 'Shape=(Material="%s.%s",HalfLength=%f,HalfWidth=%f,Opacity=%f,AppearSeconds=%f)' % (path, path.rsplit('/', 1)[1], half_length, half_width, opacity, appear)


def tag(cue):
    return '(TagName="GameplayCue.Dragon.%s")' % cue


def read(kind, text):
    value = kind()
    if not value.import_text(text):
        raise RuntimeError('cannot read ' + text)
    return value


def settings():
    if EAL.does_asset_exist(SETTINGS):
        asset = unreal.load_asset(SETTINGS)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFFloorMarkSettings)
        folder, name = SETTINGS.rsplit('/', 1)
        asset = TOOLS.create_asset(name, folder, unreal.BFFloorMarkSettings, factory)
    spots = [read(unreal.BFFloorMarkSpot, '(Cue=%s,Bone="%s",%s)' % (tag(cue), bone or 'None', shape(*values))) for cue, bone, *values in SPOTS]
    streams = [read(unreal.BFFloorMarkStream, '(Cue=%s,%s,SpreadDegrees=%f,Reach=%f,Spacing=%f)' % (tag(cue), shape('Scorch', *values), spread, reach, spacing))
               for cue, *values, spread, reach, spacing in STREAMS]
    least, most, half_width, opacity, way = SLIDE
    slide = read(unreal.BFFloorMarkSlide, '(Cues=(GameplayTags=(%s)),Claws="%s.%s",%s,MaxHalfLength=%f,MinWay=%f)' % (
        ','.join(tag(cue) for cue in SLIDE_CUES), CLAWS, CLAWS.rsplit('/', 1)[1], shape('Claw', least, half_width, opacity, 0.0), most, way))
    asset.set_editor_properties({'max_marks': MAX_MARKS, 'fade_out_seconds': FADE_OUT, 'half_height': HALF_HEIGHT, 'spots': spots, 'streams': streams, 'slides': [slide]})
    save(asset)
    return asset


def cues(marks):
    for path, burst in CUES:
        blueprint = unreal.load_asset(D + path)
        if burst and not isinstance(unreal.get_default_object(blueprint.generated_class()), unreal.BFGameplayCueNotify_FloorMark):
            before = unreal.get_default_object(blueprint.generated_class()).get_editor_property('burst_effects').export_text()
            unreal.BlueprintEditorLibrary.reparent_blueprint(blueprint, unreal.BFGameplayCueNotify_FloorMark)
            if unreal.get_default_object(blueprint.generated_class()).get_editor_property('burst_effects').export_text() != before:
                raise RuntimeError('the new parent changed the effects of ' + path)
        unreal.get_default_object(blueprint.generated_class()).set_editor_property('floor_marks', marks)
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        save(blueprint)


def build():
    shared_sources.generated(PICTURES)
    textures()
    instances(material())
    marks = settings()
    cues(marks)
    return {'marks': marks.export_text() if hasattr(marks, 'export_text') else marks.get_path_name(), 'cues': len(CUES)}

# Builds the dragon's claw trail in Content/_BossFight/Dragon/ClawTrail (Q-057) and gives it to BP_Dragon.
# Run in the editor with Tools\Editor.ps1 python after make_claw_trail_mask.py has written the mask PNG:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/ClawTrail/build_claw_trail.py', encoding='utf-8').read())
#   result = await build_claw_trail(call_tool)
#   T_Dragon_ClawTrail   mask, its R is the opacity
#   M_Dragon_ClawTrail   translucent, unlit, for UBFBossClawTrailComponent's mesh. Vertex color is the trail color, its alpha the strength.
#   MI_Dragon_ClawTrail  the material with the mask
#   DA_Dragon_ClawTrail  UBFBossClawTrailSettings
import importlib
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

FOLDER = '/Game/_BossFight/Dragon/ClawTrail'
# Under the generated sources (shared_sources.py).
MASK = 'ClawTrail/T_Dragon_ClawTrail.png'
MESH = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon'
BLUEPRINT = '/Game/_BossFight/Dragon/BP_Dragon'
DATA = '/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_'

CLAWS = ('Thumb_01', 'Index_01', 'Middle_01')  # across the forepaw
HIT_BONE = 'MetaCarpals'
ATTACKS = ('LeftClawSwipe', 'RightClawSwipe', 'RightClawAndBiteCombo', 'TurnLeftClawSwipe', 'TurnRightClawSwipe', 'RushCombo',
           'LeftClawSlam', 'RightClawSlam')
VALUES = {
    'min_speed': 5000.0,         # cm/s; at 4000 a frame of the wind-up of a swipe (41-43 m/s) flickered
    'lead_seconds': 0.1,         # the turning claws and the rush are already fast when their hit windows open
    'max_step_distance': 50.0,
    # The width, the margin and the lifetime are those in make_claw_trail_mask.py.
    'claw_sheet_width': 70.0,
    'sheet_margin': 10.0,
    'lifetime': 0.2,
    # Bright, so that it is not lost on a sunlit floor, and thin instead: a line shows what is behind it.
    # At 0.4 the first claw of the rush was only 35 to 59 of 255 levels brighter than the sunlit rock behind it, at 0.65 it is 50 to 75 (Q-120).
    'color': unreal.LinearColor(0.7, 0.66, 0.58, 0.65),
}
# The trail is gone where the claws went straight toward or away from the camera and whole where they went across. There the sheet folds
# into a sharp corner on the screen, though the claws' way is round. The values are the sines of the angles between the two.
ALONG_VIEW = 0.42                # 25 degrees
ACROSS_VIEW = 0.77               # 50 degrees


def _load(name):
    # Freshly made assets can be missing from the asset registry, so load by object path.
    return unreal.load_object(None, '%s/%s.%s' % (FOLDER, name, name))


def _asset(name, cls, factory):
    path = '%s/%s' % (FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, cls, factory)


def _first(value, cls):
    return value if isinstance(value, cls) else next(v for v in value if isinstance(v, cls))


def measure_tips():
    # The vertex farthest from each claw bone, in the bone's space. It follows that bone alone, so bone and offset give the tip in any pose.
    mesh = unreal.load_asset(MESH)
    dynamic = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(mesh, dynamic, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    queries, weights = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_BoneWeights
    rows, profile = (list, unreal.Array), unreal.GeometryScriptBoneWeightProfile()
    names = {b.get_editor_property('index'): str(b.get_editor_property('name')) for b in _first(weights.get_all_bones_info(dynamic), rows)}
    reference = unreal.AnimPoseExtensions.get_reference_pose(mesh.get_editor_property('skeleton'))
    bones = {n: unreal.AnimPoseExtensions.get_bone_pose(reference, n, unreal.AnimPoseSpaces.WORLD) for n in ('%s_%s' % (c, s) for c in CLAWS for s in 'lr')}
    tips = {}
    for i in range(queries.get_vertex_count(dynamic)):
        held = {names[w.get_editor_property('bone_index')]: w.get_editor_property('weight') for w in _first(weights.get_vertex_bone_weights(dynamic, i, profile), rows)}
        bone = max(held, key=held.get)
        if bone in bones:
            local = bones[bone].inverse_transform_location(_first(queries.get_vertex_position(dynamic, i), unreal.Vector))
            if bone not in tips or local.length() > tips[bone][0].length():
                tips[bone] = (local, held[bone])
    loose = {b: w for b, (_, w) in tips.items() if w < 0.999}
    if loose or len(tips) != len(bones):
        raise RuntimeError('claw tips that do not follow one bone: %s of %d' % (loose, len(tips)))
    return {b: t for b, (t, _) in tips.items()}


async def _texture(call_tool):
    name = 'T_Dragon_ClawTrail'
    await call_tool('EditorToolset.TextureToolset.ImportFile', folderPath=FOLDER, assetName=name, sourceFile=shared_sources.generated([MASK])[0], bReplaceExisting=True, bSave=False)
    texture = _load(name)
    texture.set_editor_property('srgb', False)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    return texture


def _material(texture):
    mel = unreal.MaterialEditingLibrary
    material = _asset('M_Dragon_ClawTrail', unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided', True)

    def node(cls, x, y, **values):
        n = mel.create_material_expression(material, cls, x, y)
        for key, value in values.items():
            n.set_editor_property(key, value)
        return n

    def link(source, pin, target, to):
        mel.connect_material_expressions(source, pin, target, to)

    mask = node(unreal.MaterialExpressionTextureSampleParameter2D, -700, 0, parameter_name='Mask', texture=texture, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    vertex = node(unreal.MaterialExpressionVertexColor, -700, -250)

    # Opacity = saturate(mask * vertex alpha), softened where the trail meets a surface
    strength = node(unreal.MaterialExpressionMultiply, -100, 300)
    link(mask, 'R', strength, 'A')
    link(vertex, 'A', strength, 'B')
    clamp = node(unreal.MaterialExpressionSaturate, 50, 300)
    link(strength, '', clamp, '')
    fade = node(unreal.MaterialExpressionDepthFade, 200, 300, fade_distance_default=20.0)
    # sin = length(cross(way of the claws, view))
    way = node(unreal.MaterialExpressionVertexTangentWS, -700, 500)
    view = node(unreal.MaterialExpressionCameraVectorWS, -700, 600)
    cross = node(unreal.MaterialExpressionCrossProduct, -500, 550)
    link(way, '', cross, 'A')
    link(view, '', cross, 'B')
    squared = node(unreal.MaterialExpressionDotProduct, -350, 550)
    link(cross, '', squared, 'A')
    link(cross, '', squared, 'B')
    sine = node(unreal.MaterialExpressionSquareRoot, -200, 550)
    link(squared, '', sine, '')
    turned = node(unreal.MaterialExpressionSmoothStep, -50, 500, const_min=ALONG_VIEW, const_max=ACROSS_VIEW)
    link(sine, '', turned, 'Value')
    seen = node(unreal.MaterialExpressionMultiply, 100, 400)
    link(clamp, '', seen, 'A')
    link(turned, '', seen, 'B')
    link(seen, '', fade, 'Opacity')

    mel.connect_material_property(vertex, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(fade, '', unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(material)
    return material


def _settings(instance, tips):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFBossClawTrailSettings)
    settings = _asset('DA_Dragon_ClawTrail', unreal.BFBossClawTrailSettings, factory)

    # The struct members are EditDefaultsOnly, which Python can only write as text.
    def paw(side):
        claws = ','.join('(Bone="%s",TipOffset=(X=%.3f,Y=%.3f,Z=%.3f))' % (b, tips[b].x, tips[b].y, tips[b].z) for b in ('%s_%s' % (c, side) for c in CLAWS))
        p = unreal.BFBossClawPaw()
        p.import_text('(HitBone="%s_%s",Claws=(%s))' % (HIT_BONE, side, claws))
        return p
    settings.set_editor_property('skeleton', unreal.load_asset(MESH).get_editor_property('skeleton'))
    settings.set_editor_property('paws', [paw('l'), paw('r')])
    settings.set_editor_property('attacks', [unreal.load_asset(DATA + n) for n in ATTACKS])
    settings.set_editor_property('material', instance)
    for key, value in VALUES.items():
        settings.set_editor_property(key, value)
    return settings


def _give_to_dragon(settings):
    blueprint = unreal.load_asset(BLUEPRINT)
    trail = unreal.get_default_object(blueprint.generated_class()).get_component_by_class(unreal.BFBossClawTrailComponent)
    if trail.get_editor_property('settings') != settings:
        trail.set_editor_property('settings', settings)
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        unreal.EditorAssetLibrary.save_asset(BLUEPRINT, only_if_is_dirty=False)
    trail = unreal.get_default_object(unreal.load_asset(BLUEPRINT).generated_class()).get_component_by_class(unreal.BFBossClawTrailComponent)
    return trail.get_editor_property('settings').get_path_name()


async def build_claw_trail(call_tool):
    shared_sources.generated([MASK])
    tips = measure_tips()
    texture = await _texture(call_tool)
    material = _material(texture)
    instance = _asset('MI_Dragon_ClawTrail', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(instance, material)
    unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(instance, 'Mask', texture)
    settings = _settings(instance, tips)
    saved = {a.get_name(): unreal.EditorAssetLibrary.save_loaded_asset(_load(a.get_name()), False) for a in (texture, material, instance, settings)}
    return {'tips': {b: [round(t.x, 2), round(t.y, 2), round(t.z, 2)] for b, t in tips.items()}, 'saved': saved, 'dragon': _give_to_dragon(settings)}

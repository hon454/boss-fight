"""Rebuilds PHYS_Dragon by rule. Editor steps around one local step, run in this order:

  0. editor (execute_python): exec this file, then settings()        -> DA_Dragon_BodyPushOut, referenced by BP_Dragon (once)
  1. editor: exec this file, then export()                           -> Saved/DragonBodies/export.json
  2. local:  python fit_dragon_bodies.py Saved/DragonBodies/export.json -> dragon_bodies.json (committed)
  3. editor: exec this file, then await apply(call_tool)             -> /Game/_BossFight/Dragon/Physics/PHYS_Dragon

The shape threshold is MaxShapeDeviation in DA_Dragon_BodyPushOut.
"""
import json, os
import unreal

MESH = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon'
ANIMATION = '/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_BattleReady'
PHYSICS = '/Game/_BossFight/Dragon/Physics/PHYS_Dragon'
BLUEPRINT = '/Game/_BossFight/Dragon/BP_Dragon'
SETTINGS = '/Game/_BossFight/Dragon/Data/DA_Dragon_BodyPushOut'
ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
EXPORT = ROOT + 'Saved/DragonBodies/export.json'
MANIFEST = ROOT + 'SourceArt/Authoring/Dragon/dragon_bodies.json'
# The mesh's culling bounds come from the physics asset, which has no body on the wing tips. At 1.75 they still cover the
# bounds of the former asset with a body on every bone (measured idle, roaring and rearing).
BOUNDS_SCALE = 1.75
TOOLSET = 'PhysicsToolsets.PhysicsAssetToolset.'


def _first(result, kind):
    return next(x for x in (result if isinstance(result, tuple) else (result,)) if isinstance(x, kind))


def settings():
    """Creates the asset with the C++ defaults. An existing asset keeps its tuned values."""
    asset = unreal.load_asset(SETTINGS) if unreal.EditorAssetLibrary.does_asset_exist(SETTINGS) else None
    if not asset:
        kind = unreal.BFBossBodyPushOutSettings
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', kind)
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS.split('/')[-1], SETTINGS.rsplit('/', 1)[0], kind, factory)
        unreal.EditorAssetLibrary.save_asset(SETTINGS, only_if_is_dirty=False)
    blueprint = unreal.load_asset(BLUEPRINT)
    defaults = unreal.get_default_object(blueprint.generated_class())
    component, mesh = defaults.get_editor_property('body_push_out'), defaults.get_editor_property('mesh')
    if component.get_editor_property('settings') != asset or mesh.get_editor_property('bounds_scale') != BOUNDS_SCALE:
        component.set_editor_property('settings', asset)
        mesh.set_editor_property('bounds_scale', BOUNDS_SCALE)
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        unreal.EditorAssetLibrary.save_asset(BLUEPRINT, only_if_is_dirty=False)
    component = unreal.get_default_object(blueprint.generated_class()).get_editor_property('body_push_out')
    return component.get_editor_property('settings').get_path_name()


def export():
    mesh, sequence = unreal.load_asset(MESH), unreal.load_asset(ANIMATION)
    dynamic = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(mesh, dynamic, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    Q, W = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_BoneWeights
    profile, rows = unreal.GeometryScriptBoneWeightProfile(), (list, unreal.Array)
    bones = _first(W.get_all_bones_info(dynamic), rows)
    names = {b.get_editor_property('index'): str(b.get_editor_property('name')) for b in bones}
    vertices, weights = [], []
    for i in range(Q.get_vertex_count(dynamic)):
        p = _first(Q.get_vertex_position(dynamic, i), unreal.Vector)
        vertices.append([round(p.x, 3), round(p.y, 3), round(p.z, 3)])
        weights.append([[w.get_editor_property('bone_index'), round(w.get_editor_property('weight'), 4)] for w in _first(W.get_vertex_bone_weights(dynamic, i, profile), rows)])
    triangles = []
    for i in range(Q.get_num_triangle_i_ds(dynamic)):
        t = _first(Q.get_triangle_indices(dynamic, i), unreal.IntVector)
        triangles.append([t.x, t.y, t.z])
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property('optional_skeletal_mesh', mesh)
    A = unreal.AnimPoseExtensions
    poses = {'ref': A.get_reference_pose(mesh.get_editor_property('skeleton')), 'pose': _first(A.get_anim_pose_at_time(sequence, 0.0, options), unreal.AnimPose)}

    def transform(pose, bone):
        t = A.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
        p, q = t.translation, t.rotation
        return [p.x, p.y, p.z, q.x, q.y, q.z, q.w]
    out = {'mesh': MESH, 'animation': ANIMATION, 'threshold_cm': unreal.load_asset(SETTINGS).get_editor_property('max_shape_deviation'),
           'bones': [names[i] for i in sorted(names)],
           'parents': {names[b.get_editor_property('index')]: names.get(b.get_editor_property('parent_index')) for b in bones},
           'vertices': vertices, 'triangles': triangles, 'weights': weights}
    for key, pose in poses.items():
        out[key] = {n: transform(pose, n) for n in out['bones']}
    os.makedirs(os.path.dirname(EXPORT), exist_ok=True)
    with open(EXPORT, 'w', encoding='utf-8') as f:
        json.dump(out, f)
    return '%s: %d bones, %d vertices, %d triangles' % (EXPORT, len(out['bones']), len(vertices), len(triangles))


async def apply(call_tool, asset=PHYSICS, save=True):
    ref = {'refPath': asset + '.' + asset.split('/')[-1]}

    async def names():
        r = await call_tool(TOOLSET + 'GetBodyNames', physicsAsset=ref)
        return list(r['returnValue'] if isinstance(r, dict) else r)
    for bone in await names():
        await call_tool(TOOLSET + 'RemoveBody', physicsAsset=ref, boneName=bone)
    with open(MANIFEST, encoding='utf-8') as f:
        bodies = json.load(f)['bodies']
    for b in bodies:
        await call_tool(TOOLSET + 'AddBody', physicsAsset=ref, boneName=b['bone'])
        await call_tool(TOOLSET + 'SetCapsule', physicsAsset=ref, boneName=b['bone'], shapeName='Rule', center=dict(zip('xyz', b['center'])),
                        rotation=dict(zip(('pitch', 'yaw', 'roll'), b['rotation_pyr'])), radius=b['radius'], length=b['length'])
    made = await names()
    if sorted(made) != sorted(b['bone'] for b in bodies):
        raise RuntimeError('bodies differ from the manifest: %s' % sorted(set(made) ^ {b['bone'] for b in bodies}))
    if save:
        unreal.EditorAssetLibrary.save_asset(asset, only_if_is_dirty=False)
    return '%s: %d bodies' % (asset, len(made))

# Measures how the Flask bottle fits the hand and the helmet (Q-154). The numbers come from the skinned vertices of SK_DarkKnight in the two drink clips, not from a picture.
# 1. In the editor, with Tools\Editor.ps1 python, dump the meshes and the poses to context/out/measure_player_flask_fit/dump.json:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/measure_player_flask_fit.py', encoding='utf-8').read())
#   dump_flask_fit()
# 2. Outside, with Python (numpy, scipy):
#   python SourceArt/Authoring/PlayerAbilities/measure_player_flask_fit.py            the bottle and the socket of the asset
#   python ... --bottle old.npz --socket 0.773,-0.557,-1.070,81.0,83.457,-18.934    another bottle (V, T in cm) and socket (x,y,z,roll,pitch,yaw)
# Hand: for each finger, the thumb and the palm, the deepest place inside the bottle and the closest place to it: the worst of HAND_TIMES of each clip.
# The hand is one shell, so a finger that goes in on one side and stands off on the other shows both numbers.
# Mouth: over MOUTH_TIMES of each clip, the smallest and the largest gap between the ring and the helmet, how deep the helmet goes in the bottle, the height of
# the lower edge of the rim up the face (cm in the head bone; the lower lip is at about 1.2, the lips meet at 2), how many degrees the bottle points mouth down, and how
# many degrees the wrist bends (the forearm against the middle knuckle).
import json
import os
import sys

CLIPS = ('AS_Player_Potion_01', 'AS_Player_Potion_Chain_01')
SOCKET, SOCKET_BONE = 'flask_r', 'weapon_r'
FEATHER_MATERIAL = 10  # the crest of the helmet, left out
HAND_TIMES = {CLIPS[0]: (.27, 2.15), CLIPS[1]: (.6, 1.75)}  # while the bottle shows, and one loop of the chain
MOUTH_TIMES = {CLIPS[0]: (.85, 1.6), CLIPS[1]: (.6, 1.75)}  # with the bottle at the mouth
FINGERS = ('thumb', 'index', 'middle', 'ring', 'pinky')


def dump_flask_fit():
    import unreal
    root = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    out = root + 'context/out/measure_player_flask_fit'
    os.makedirs(out, exist_ok=True)
    knight = unreal.load_asset('/Game/_BossFight/Player/Mesh/SK_DarkKnight')
    poses, queries, lists, weights = unreal.AnimPoseExtensions, unreal.GeometryScript_MeshQueries, unreal.GeometryScript_List, unreal.GeometryScript_BoneWeights
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property('optional_skeletal_mesh', knight)

    def pick(result, kind):  # some getters return the mesh as well
        return next(r for r in (result if isinstance(result, tuple) else (result,)) if isinstance(r, kind))

    def flat(t):
        a, q, s = t.translation, t.rotation, t.scale3d
        return [a.x, a.y, a.z, q.x, q.y, q.z, q.w, s.x, s.y, s.z]

    def geometry(mesh):
        points = lists.convert_vector_list_to_array(pick(queries.get_all_vertex_positions(mesh, False), unreal.GeometryScriptVectorList))
        triangles = lists.convert_triangle_list_to_array(pick(queries.get_all_triangle_indices(mesh, False), unreal.GeometryScriptTriangleList))
        return [[p.x, p.y, p.z] for p in points], [[t.x, t.y, t.z] for t in triangles]

    data = {'clips': {}}
    for clip in CLIPS:
        sequence = unreal.load_asset('/Game/_BossFight/Player/Animation/' + clip)
        keys, length = unreal.AnimationLibrary.get_num_keys(sequence), sequence.get_play_length()
        frames = data['clips'][clip] = {}
        for i in range(keys):
            time = i * length / (keys - 1)
            pose = poses.get_anim_pose_at_time(sequence, min(time, length - 1e-4), options)
            if 'bones' not in data:
                data['bones'] = [str(b) for b in poses.get_bone_names(pose)]
                data['ref'] = [flat(poses.get_ref_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD)) for b in data['bones']]
            frames[round(time, 4)] = [flat(poses.get_bone_pose(pose, b, unreal.AnimPoseSpaces.WORLD)) for b in data['bones']]
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(knight, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    data['pos'], data['tri'] = geometry(mesh)
    data['mat'] = list(lists.convert_index_list_to_array(pick(unreal.GeometryScript_Materials.get_all_triangle_material_i_ds(mesh), unreal.GeometryScriptIndexList)))
    array = (unreal.Array, list)
    data['w'] = [[[w.bone_index, w.weight] for w in pick(weights.get_vertex_bone_weights(mesh, i), array)] for i in range(len(data['pos']))]
    data['wbones'] = [[b.index, str(b.name)] for b in pick(weights.get_all_bones_info(mesh), array)]
    bottle = unreal.DynamicMesh()
    unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(unreal.load_asset('/Game/_BossFight/Player/Flask/SM_Player_Flask'), bottle,
                                                                unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    data['bottle'] = geometry(bottle)
    socket = knight.find_socket(SOCKET)
    l, r = socket.relative_location, socket.relative_rotation
    data['socket'] = [l.x, l.y, l.z, r.roll, r.pitch, r.yaw]
    json.dump(data, open(out + '/dump.json', 'w'))
    return {'vertices': len(data['pos']), 'bottle': len(data['bottle'][0]), 'socket': data['socket']}


def _measure(argv):
    import numpy as np
    from scipy.spatial import cKDTree
    from scipy.spatial.transform import Rotation

    root = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
    data = json.load(open(os.path.join(root, 'context', 'out', 'measure_player_flask_fit', 'dump.json')))
    bones = {b.lower(): i for i, b in enumerate(data['bones'])}
    points, triangles, materials = np.array(data['pos']), np.array(data['tri']), np.array(data['mat'])
    weight = np.zeros((len(points), len(bones)))
    names = {i: bones[n.lower()] for i, n in data['wbones']}
    for i, row in enumerate(data['w']):
        for b, w in row:
            weight[i, names[b]] += w
    weight /= weight.sum(1, keepdims=True)

    def matrix(t):
        m = np.eye(4)
        m[:3, :3] = Rotation.from_quat(t[3:7]).as_matrix() * np.array(t[7:10])
        m[:3, 3] = t[:3]
        return m

    def rotator(roll, pitch, yaw):  # FRotator, for column vectors
        (sr, sp, sy), (cr, cp, cy) = np.sin(np.radians([roll, pitch, yaw])), np.cos(np.radians([roll, pitch, yaw]))
        return np.array([[cp * cy, cp * sy, sp], [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp], [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp]]).T

    def rigid(m):
        m = m.copy()
        m[:3, :3] /= np.linalg.norm(m[:3, :3], axis=0)
        return m

    def local(m, v):
        i = np.linalg.inv(m)
        return v @ i[:3, :3].T + i[:3, 3]

    inverse_ref = np.array([np.linalg.inv(matrix(t)) for t in data['ref']])
    argument = lambda name: argv[argv.index(name) + 1] if name in argv else None
    values = [float(v) for v in argument('--socket').split(',')] if argument('--socket') else data['socket']
    socket = np.eye(4)
    socket[:3, 3], socket[:3, :3] = values[:3], rotator(*values[3:])
    if argument('--bottle'):
        with np.load(argument('--bottle')) as z:
            bottle, bottle_tri = z['V'], z['T']
    else:
        bottle, bottle_tri = np.array(data['bottle'][0]), np.array(data['bottle'][1])

    def frame(clip, time):
        """Skinned vertices in the bottle, the bottle in the head bone, and the bones, at the key nearest to the time."""
        keys = data['clips'][clip]
        m = np.array([matrix(t) for t in keys[min(keys, key=lambda k: abs(float(k) - time))]])
        posed = np.einsum('vb,bij,vj->vi', weight, np.einsum('bij,bjk->bik', m, inverse_ref), np.c_[points, np.ones(len(points))])[:, :3]
        grip = rigid(m[bones[SOCKET_BONE]]) @ socket
        return local(grip, posed), np.linalg.inv(rigid(m[bones['head']])) @ grip, grip, m

    def cast(origins, directions, tri, farthest):
        a, e1, e2 = tri[:, 0], tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]
        out = np.full(len(origins), np.nan)
        for i in range(0, len(origins), 256):
            o, d = origins[i:i + 256, None], directions[i:i + 256, None]
            p = np.cross(d, e2[None])
            det = (p * e1).sum(-1)
            det = np.where(abs(det) < 1e-12, 1e-12, det)
            s = o - a[None]
            u, q = (s * p).sum(-1) / det, np.cross(s, e1[None])
            v, t = (d * q).sum(-1) / det, (e2[None] * q).sum(-1) / det
            ok = (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 1e-4)
            hit = np.where(ok, t, -np.inf if farthest else np.inf)
            hit = hit.max(1) if farthest else hit.min(1)
            out[i:i + 256] = np.where(np.isfinite(hit), hit, np.nan)
        return out

    def rays(zs, count):
        z, a = np.meshgrid(zs, np.arange(count) * 2 * np.pi / count, indexing='ij')
        return np.stack([0 * a, 0 * a, z], -1).reshape(-1, 3), np.stack([np.cos(a), np.sin(a), 0 * a], -1).reshape(-1, 3), z.shape

    # The outside of the bottle as seen from its axis, so the pieces inside do not count.
    lo, hi = bottle[:, 2].min(), bottle[:, 2].max()
    zs = np.linspace(lo + .02, hi - .02, 170)
    o, d, shape = rays(zs, 180)
    radius = np.nan_to_num(cast(o, d, bottle[bottle_tri], True).reshape(shape))
    surface = cKDTree((o + d * radius.reshape(-1, 1)))

    def signed(p):
        """cm from the outside of the bottle, negative inside."""
        j = np.clip(np.round((p[:, 2] - zs[0]) / (zs[1] - zs[0])).astype(int), 0, len(zs) - 1)
        i = np.round(np.degrees(np.arctan2(p[:, 1], p[:, 0])) / 2).astype(int) % 180
        inside = (p[:, 2] > lo) & (p[:, 2] < hi) & (np.hypot(p[:, 0], p[:, 1]) < radius[j, i])
        return np.where(inside, -1, 1) * surface.query(p)[0]

    def dense(v, tri, n=6):
        a, b, c = v[tri[:, 0]], v[tri[:, 1]], v[tri[:, 2]]
        return np.concatenate([a * (1 - (i + j) / n) + b * i / n + c * j / n for i in range(n + 1) for j in range(n + 1 - i)])

    def share(match):
        return weight[:, [i for b, i in bones.items() if match(b)]].sum(1) > .5

    parts = {k: share(lambda b, k=k: b.endswith('_r') and k in b and 'meta' not in b) for k in FINGERS}
    hand = share(lambda b: b == 'hand_r' or b.endswith('_r') and any(k in b for k in FINGERS))
    parts['palm'] = hand & ~np.any(list(parts.values()), axis=0)
    report = {'socket': [round(x, 4) for x in values], 'bottle_cm': [round(float(x), 2) for x in np.ptp(bottle, axis=0)], 'mouth_z': round(float(hi), 2),
              'bottom_z': round(float(lo), 2), 'hand': {}, 'mouth': {}}
    faces = {name: triangles[mask[triangles].all(1)] for name, mask in parts.items()}
    for clip in CLIPS:
        nearest = {name: [] for name in parts}
        for time in np.arange(*HAND_TIMES[clip], .1):
            v = frame(clip, time)[0]
            for name in parts:
                nearest[name].append(signed(dense(v, faces[name])).min())
        report['hand'][clip] = {name: {'deepest': round(float(max(-min(s), 0)), 2), 'gap': round(float(max(max(s), 0)), 2)} for name, s in nearest.items()}
    helmet = triangles[(weight[:, bones['head']] > .5)[triangles].all(1) & (materials != FEATHER_MATERIAL)]
    ring = bottle[bottle[:, 2] > hi - .5]
    for clip in CLIPS:
        rows = []
        for time in np.arange(MOUTH_TIMES[clip][0], MOUTH_TIMES[clip][1] + .01, .05):
            v, in_head, grip, m = frame(clip, time)
            shell = dense(v, helmet, 4)
            elbow, wrist, knuckle = (m[bones[b]][:3, 3] for b in ('lowerarm_r', 'hand_r', 'middle_01_r'))
            bend = (wrist - elbow) @ (knuckle - wrist) / np.linalg.norm(wrist - elbow) / np.linalg.norm(knuckle - wrist)
            rows.append((cKDTree(shell).query(ring)[0].min(), max(-signed(shell).min(), 0), (ring @ in_head[:3, :3].T + in_head[:3, 3])[:, 0].min(),
                         -np.degrees(np.arcsin(grip[2, 2])), np.degrees(np.arccos(bend))))
        labels = ('ring_to_helmet', 'helmet_inside_bottle', 'lower_edge', 'mouth_down_degrees', 'wrist_degrees')
        report['mouth'][clip] = {name: {'min': round(float(column.min()), 2), 'max': round(float(column.max()), 2)} for name, column in zip(labels, np.array(rows).T)}
    print(json.dumps(report, indent=1))


if __name__ == '__main__' and '__file__' in globals():
    _measure(sys.argv[1:])

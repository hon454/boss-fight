# Records one move of the PIE player as an MP4 for visual review.
# Run in the editor with Tools\Editor.ps1 python, with the editor on the map to record in:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/VisualReview/capture.py', encoding='utf-8').read())
#   job = launch(call_tool, out_dir=OUT_DIR, name='run_side', view='side', inputs=[move(0, 1, 3.0)], seconds=3.0, slow=True)
#   frame='body' frames the side view tighter for moves that stay close to the body (run, backstep); the default 'full' fits attacks and rolls.
#   frame='dragon' with anchor='BFBossCharacter' frames the whole dragon in the side and top views; the camera rides on the dragon.
#   setup(world, pawn) runs after PIE starts and before the camera is placed; action(world, pawn) is awaited from the first input on.
#   status(job)
# capture() is the same take awaited in place; keep it for takes that finish well inside one MCP call.
import asyncio
import builtins
import json
import math
import os
import shutil
import time
import traceback

import unreal

APP = 'EditorToolset.EditorAppToolset.'
APPLY = 'InputToolset.InputToolset.ApplyInput'
SCENE = 'SceneCaptureToolset.SceneCaptureToolset.'
ADD_COMPONENT = 'EditorToolset.ActorToolset.AddComponent'
INPUT_FOLDER = '/Game/_BossFight/Input/'
INPUT_CONFIG = INPUT_FOLDER + 'DA_InputConfig'

VIEWS = ('side', 'top', 'zoom', 'game')
SLOW_DILATION = 0.25
WALK_SCALE = 0.3

FRAME_RATE = 0
MAX_FPS = 50
MAX_RESOLUTION = 1296
BORDER_CROP = 4
MIN_LONG_EDGE = 1280
MIN_ACHIEVED_FPS = 45.0
MIN_OUTPUT_FPS = 30.0
MAX_GAP_RATIO = 2.0
TRIM_WALL_SECONDS = 0.15
LEAD_GAME_SECONDS = 0.4
TAIL_GAME_SECONDS = 0.3
SETTLE_GAME_SECONDS = 2.0
WARMUP_SECONDS = 1.0
PREPARE_SETTLE_SECONDS = 0.8
TAP_SECONDS = 0.1
TAP_ATTEMPTS = 3

SIDE_FOV = 50.0
# Side frames: (square side in cm at the aim point, aim height above the capsule centre in cm).
# The centre square of the video (side = video height) holds the move: 'full' fits the light combo, rolls and the backstep;
# 'body' fits run and the backstep only (walk was not measured). Measured 2026-12-08 (G:/BossFightShared/Archive/Evidence/2026-12-08-capture-side-framing).
# 'dragon' rides on the anchor actor (see ANCHOR_FRAMES) and its aim height is measured from the anchor's floor instead.
SIDE_FRAMES = {'full': (430.0, 45.0), 'body': (310.0, 25.0), 'dragon': (6000.0, None)}
# Frames that need an anchor actor: (side square cm, side aim height above the floor cm, top square cm, aim along the anchor's
# forward cm). The dragon's head reaches 1450 cm in front of its root and the tail mesh 3230 cm behind it (top view; the last tail bone
# is at 2150 cm), so the aim sits 900 cm behind the root. A 5000 cm square on the root cut the tail off in Walk and the 90-degree
# turns; 6000 cm holds idle, Walk (the camera follows the root) and the turns. Wings spread to 6334 cm (Skill11) do not fit.
# Measured 2026-12-09 (Saved/Evidence/2026-12-09-dragon-setup/probe-1/framing in the main workspace; not archived).
ANCHOR_FRAMES = {'dragon': (6000.0, 500.0, 6000.0, -900.0)}
SIDE_DOWN_DEGREES = 8.3
CAMERA_ASPECT = 16.0 / 9.0
TOP_FOV = 60.0
TOP_FRAME_HEIGHT = 420.0
TOP_FRAMES = {'dragon': ANCHOR_FRAMES['dragon'][2]}
ZOOM_FOV = 40.0
# Zoom frames: square side in cm at the aim. The camera stays on the capsule, so the side must hold how far the part travels from
# its start: feet reach 0.75 x 90 cm in run, backstep and the light combo; hands 0.95 x 90 cm in the light combo. Rolls do not fit
# (feet 1.44, hands 1.25 x 90 cm): use the side view. Measured 2026-12-09 (G:/BossFightShared/Archive/Evidence/2026-12-09-capture-top-zoom-fov).
ZOOM_FRAMES = {'foot': 150.0, 'hand': 200.0}
FOOT_NEAR_FLOOR = 40.0  # a zoom bone this close to the floor at the start counts as a foot
ZOOM_DOWN_DEGREES = 12.0
FOOT_AIM_ABOVE_FLOOR = 30.0

FREE_START = (-1500.0, 0.0)
LOCK_ON_RADIUS = 1200.0
OBSTACLE_MARGIN = 300.0
RETAKES = 3
MAX_TRAVEL_DIFF_CM = 3.0

CS_ACTOR = unreal.RelativeTransformSpace.RTS_ACTOR


def move(x, y, seconds, start=0.0):
    return {'action': 'IA_Move', 'value': (x, y), 'start': start, 'seconds': seconds}


def walk(x, y, seconds, start=0.0):
    return move(x * WALK_SCALE, y * WALK_SCALE, seconds, start)


def hold(action, seconds, start=0.0, value=(1.0, 0.0)):
    return {'action': action, 'value': value, 'start': start, 'seconds': seconds}


def sprint(x, y, seconds, start=0.0):
    return [move(x, y, seconds, start), hold('IA_Dodge', seconds, start)]


def _flat(inputs):
    out = []
    for e in inputs:
        out.extend(_flat(e) if isinstance(e, (list, tuple)) else [e])
    return out


def _entry(e):
    x, y = e['value']
    return {'action': {'refPath': '%s%s.%s' % (INPUT_FOLDER, e['action'], e['action'])}, 'value': {'x': x, 'y': y, 'z': 0.0}}


def _editor():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)


def _editor_actors():
    return sorted(a.get_path_name() for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors())


def _dirty_packages():
    pk = list(unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()) + list(unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages())
    return sorted(p.get_name() for p in pk)


def _sun_from(world):
    lights = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.DirectionalLight)
    if not lights:
        return None
    f = lights[0].get_actor_forward_vector()
    return [-f.x, -f.y, -f.z]


def _unit2(v):
    n = math.hypot(v[0], v[1])
    return (v[0] / n, v[1] / n) if n > 1e-6 else (1.0, 0.0)


def _rot2(v, yaw_deg):
    c, s = math.cos(math.radians(yaw_deg)), math.sin(math.radians(yaw_deg))
    return (v[0] * c - v[1] * s, v[0] * s + v[1] * c)


def _yaw_of(v):
    return math.degrees(math.atan2(v[1], v[0]))


def _main_move(inputs):
    moves = [e for e in _flat(inputs) if e['action'] == 'IA_Move']
    if not moves:
        return (0.0, 0.0), 0.0
    m = max(moves, key=lambda e: e['seconds'])
    return m['value'], m['seconds']


def _move_local(value, lock_on):
    x, y = value
    return _unit2((y, x)) if lock_on else (1.0, 0.0)


def _side_axis(move_local):
    return (-move_local[1], move_local[0])


def plan(view, inputs, seconds, prepare=(), sun_from=(-0.639, 0.116, 0.761), speed=306.0, dummy=(800.0, 0.0)):
    lock_on = 'lock_on' in prepare
    value, move_seconds = _main_move(inputs)
    mag = min(1.0, math.hypot(*value))
    ml = _move_local(value, lock_on)
    sun = _unit2(sun_from[:2])
    p = _side_axis(ml)
    if not lock_on:
        side = p
        yaw = _yaw_of(sun) - _yaw_of(side)
        start = FREE_START
        mid_yaw = yaw
    else:
        r = LOCK_ON_RADIUS
        v_lat = speed * mag * ml[1]
        sweep = -math.degrees(v_lat * min(move_seconds, seconds) / r)
        candidates = []
        for side in (p, (-p[0], -p[1])):
            mid_yaw = _yaw_of(sun) - _yaw_of(side)
            yaw = mid_yaw - sweep / 2.0
            theta = math.radians(yaw + 180.0)
            start = (dummy[0] + r * math.cos(theta), dummy[1] + r * math.sin(theta))
            to_dummy = _unit2((dummy[0] - start[0], dummy[1] - start[1]))
            cam_dir = _rot2(side, yaw)
            candidates.append((cam_dir[0] * to_dummy[0] + cam_dir[1] * to_dummy[1], side, yaw, start, mid_yaw))
        _, side, yaw, start, mid_yaw = max(candidates, key=lambda c: c[0])
    world_side = _rot2(side, mid_yaw)
    sun_dot = world_side[0] * sun[0] + world_side[1] * sun[1]
    return {'lock_on': lock_on, 'move_local': ml, 'side_local': side, 'start': start, 'yaw': yaw, 'mid_yaw': mid_yaw,
            'sun_dot': sun_dot, 'move_world': _rot2(ml, mid_yaw), 'speed_estimate': speed * mag}


def side_tan_v(fov=SIDE_FOV):
    # AspectRatio_MaintainYFOV (BaseEngine.ini, LocalPlayer) keeps the vertical FOV the camera has at its own 16:9 aspect,
    # whatever the PIE window's shape. _take measures it on screen and passes the measured value. Holds for every view's FOV.
    return math.tan(math.radians(fov) / 2.0) / CAMERA_ASPECT


VIEW_FOV = {'side': SIDE_FOV, 'top': TOP_FOV, 'zoom': ZOOM_FOV}


def zoom_kind(bone_local, floor_z):
    return 'foot' if bone_local[2] < floor_z + FOOT_NEAR_FLOOR else 'hand'


def camera_pose(view, side_local, aspect, bone_local=None, floor_z=-88.0, frame='full', tan_v=None):
    if view == 'side':
        size, aim_z = SIDE_FRAMES[frame]
        aim_x = 0.0
        if frame in ANCHOR_FRAMES:
            aim_z, aim_x = ANCHOR_FRAMES[frame][1] + floor_z, ANCHOR_FRAMES[frame][3]
        dist = (size / 2.0) / (tan_v or side_tan_v())
        down = math.radians(SIDE_DOWN_DEGREES)
        horiz, rise = dist * math.cos(down), dist * math.sin(down)
        loc = (aim_x + side_local[0] * horiz, side_local[1] * horiz, aim_z + rise)
        return loc, (-SIDE_DOWN_DEGREES, _yaw_of((-side_local[0], -side_local[1]))), SIDE_FOV
    if view == 'top':
        d = (TOP_FRAMES.get(frame, TOP_FRAME_HEIGHT) / 2.0) / (tan_v or side_tan_v(TOP_FOV))
        return (ANCHOR_FRAMES[frame][3] if frame in ANCHOR_FRAMES else 0.0, 0.0, d), (-89.9, 0.0), TOP_FOV
    if view == 'zoom':
        bx, by, bz = bone_local
        kind = zoom_kind(bone_local, floor_z)
        aim = (0.0, by, max(bz, floor_z + FOOT_AIM_ABOVE_FLOOR) if kind == 'foot' else bz)
        d = (ZOOM_FRAMES[kind] / 2.0) / (tan_v or side_tan_v(ZOOM_FOV))
        horiz = d * math.cos(math.radians(ZOOM_DOWN_DEGREES))
        rise = d * math.sin(math.radians(ZOOM_DOWN_DEGREES))
        loc = (aim[0] + side_local[0] * horiz, aim[1] + side_local[1] * horiz, aim[2] + rise)
        return loc, (-ZOOM_DOWN_DEGREES, _yaw_of((-side_local[0], -side_local[1]))), ZOOM_FOV
    return None


async def _tap(call_tool, action):
    for attempt in range(TAP_ATTEMPTS):
        r = await call_tool(APPLY, request={'entries': [_entry(hold(action, TAP_SECONDS))], 'durationSeconds': TAP_SECONDS})
        if r['entries'][0]['handledTicks'] != 0:
            return attempt + 1
    raise RuntimeError('%s tap was not handled in %d attempts' % (action, TAP_ATTEMPTS))


async def _prepare_lock_on(call_tool, world, pawn, info):
    info['lock_on_tap_attempts'] = await _tap(call_tool, 'IA_LockOn')
    await asyncio.sleep(PREPARE_SETTLE_SECONDS)
    inst = pawn.get_editor_property('mesh').get_anim_instance()
    try:
        info['locked_on'] = bool(inst.get_editor_property('bIsLockedOn'))
    except Exception as e:
        info['locked_on'] = 'unknown: %s' % e
    if info['locked_on'] is not True:
        raise RuntimeError('lock-on did not engage: %s' % info['locked_on'])


PREPARE = {'lock_on': _prepare_lock_on}


def _find_dummy(world):
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Character):
        if 'TrainingDummy' in a.get_name():
            return a
    return None


def _find_anchor(world, anchor):
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        if anchor in a.get_name() or anchor in a.get_class().get_name():
            return a
    raise RuntimeError('no actor matching anchor %s in the PIE world' % anchor)


def _anchor_side(anchor_yaw, sun):
    # The anchor's own right or left, whichever faces the sun, so the sun stays behind the side camera.
    sun2 = _unit2(sun[:2])
    return max(((0.0, 1.0), (0.0, -1.0)), key=lambda c: _rot2(c, anchor_yaw)[0] * sun2[0] + _rot2(c, anchor_yaw)[1] * sun2[1])


def _check_path(world, pawn, direction, length):
    loc = pawn.get_actor_location()
    end = unreal.Vector(loc.x + direction[0] * length, loc.y + direction[1] * length, loc.z)
    types = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY3]
    hit = unreal.SystemLibrary.capsule_trace_single_for_objects(world, loc, end, 45.0, 50.0, types, False, [pawn], unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return None
    t = hit.to_tuple()
    return None if not t[0] else (t[9].get_name() if t[9] else 'unknown')


async def _run(*args):
    p = await asyncio.create_subprocess_exec(*args, stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.PIPE)
    out, err = await p.communicate()
    if p.returncode != 0:
        raise RuntimeError('%s failed: %s' % (args[0], err.decode()[-400:]))
    return out.decode()


async def _ffprobe_pts(path):
    out = await _run('ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries', 'frame=pts_time', '-of', 'csv=p=0', path)
    return [float(s.strip(',')) for s in out.split() if s.strip(',')]


async def _trim(src, dst, start, length):
    crop = 'crop=trunc((iw-%d)/2)*2:trunc((ih-%d)/2)*2:%d:%d' % (2 * BORDER_CROP, 2 * BORDER_CROP, BORDER_CROP, BORDER_CROP)
    await _run('ffmpeg', '-y', '-v', 'error', '-ss', '%.3f' % start, '-i', src, '-t', '%.3f' % length, '-vf', crop, '-c:v', 'libx264', '-crf', '16',
               '-preset', 'medium', '-pix_fmt', 'yuv420p', '-fps_mode', 'passthrough', '-enc_time_base', 'demux',
               '-video_track_timescale', '90000', '-an', dst)


def _gap_stats(pts):
    d = [b - a for a, b in zip(pts, pts[1:])]
    if not d:
        return {'frames': len(pts), 'mean': 0.0, 'max': 0.0, 'ratio': 0.0, 'fps': 0.0, 'max_at': None}
    mean = sum(d) / len(d)
    i = max(range(len(d)), key=lambda k: d[k])
    return {'frames': len(pts), 'mean': mean, 'max': d[i], 'ratio': d[i] / mean if mean > 0 else 0.0, 'max_at': pts[i],
            'fps': (len(pts) - 1) / (pts[-1] - pts[0]) if pts[-1] > pts[0] else 0.0}


def _dodge_long_press():
    cfg = unreal.load_asset(INPUT_CONFIG)
    return float(cfg.get_editor_property('dodge_long_press_seconds')) if cfg else 0.0


def _schedule(entries, dilation, match=None):
    match = match or {}
    real_hold = _dodge_long_press() if dilation != 1.0 else 0.0
    out = []
    for e in entries:
        start, length = e['start'], e['seconds']
        if e['action'] == 'IA_Move' and match.get('move_hold_game') is not None:
            length = match['move_hold_game']
        if e['action'] == 'IA_Dodge' and real_hold > 0.0 and length > real_hold:
            end = start + length
            if match.get('sprint_onset_game') is not None:
                start = max(start, match['sprint_onset_game'] - real_hold * dilation - match.get('onset_correction', 0.0))
            else:
                start = start + real_hold * (1.0 - dilation)
            length = end - start
        out.append(dict(e, start=start, seconds=length))
    return out


def _bone_local(mesh, bone):
    if mesh.get_bone_index(bone) < 0:
        raise ValueError('bone %s is not on %s' % (bone, mesh.get_skeletal_mesh_asset().get_name()))
    t = mesh.get_socket_transform(bone, CS_ACTOR).translation
    return (t.x, t.y, t.z)


async def _attach_camera(call_tool, pawn, capsule, pc, view, pose, world_yaw):
    # pawn is the actor that carries the camera (the PIE player, or the anchor actor); the player controller views through it.
    r = await call_tool(ADD_COMPONENT, owner={'refPath': pawn.get_path_name()},
                        componentType={'refPath': '/Script/Engine.CameraComponent'}, name='VisualReviewCamera')
    cam = unreal.load_object(None, r['refPath'] if 'refPath' in r else r['returnValue']['refPath'])
    if cam.get_attach_parent() != capsule:
        cam.attach_to_component(capsule, '', unreal.AttachmentRule.KEEP_RELATIVE, unreal.AttachmentRule.KEEP_RELATIVE,
                                unreal.AttachmentRule.KEEP_RELATIVE, False)
    _place_camera(cam, view, pose, world_yaw)
    cam.activate(True)
    pc.set_view_target_with_blend(pawn, 0.0)
    return cam


def _place_camera(cam, view, pose, world_yaw):
    # Moves the camera already attached; a second AddComponent would add another camera and the view would stay on the first.
    loc, (pitch, yaw), fov = pose
    if view == 'top':
        cam.set_absolute(False, True, False)
        cam.set_relative_location(unreal.Vector(*loc), False, False)
        cam.set_world_rotation(unreal.Rotator(roll=0.0, pitch=pitch, yaw=world_yaw), False, False)
    else:
        cam.set_relative_location_and_rotation(unreal.Vector(*loc), unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw), False, False)
    cam.set_editor_property('field_of_view', fov)


async def _measured_tan_v(pc, cam, vs):
    # Projects a point 1 m above the view axis at 10 m and reads the vertical half-angle the view really uses.
    await asyncio.sleep(0.1)
    loc, fwd, up = cam.get_world_location(), cam.get_forward_vector(), cam.get_up_vector()
    p = unreal.Vector(loc.x + fwd.x * 1000.0 + up.x * 100.0, loc.y + fwd.y * 1000.0 + up.y * 100.0, loc.z + fwd.z * 1000.0 + up.z * 100.0)
    s = unreal.GameplayStatics.project_world_to_screen(pc, p, False)
    ndc = (0.5 - s.y / vs.y) * 2.0 if s else 0.0
    return 0.1 / ndc if ndc > 1e-4 else None


async def _take(call_tool, out_dir, name, attempt, view, inputs, seconds, prepare, bone, dilation, start_override, match=None, frame='full',
                anchor=None, setup=None, action=None):
    raw_dir = os.path.join(out_dir, 'raw')
    os.makedirs(raw_dir, exist_ok=True)
    entries = _schedule(_flat(inputs), dilation, match)
    info = {'name': name, 'view': view, 'bone': bone, 'dilation': dilation, 'seconds': seconds, 'prepare': list(prepare),
            'inputs': entries, 'frame': frame if view in ('side', 'top') and (view == 'side' or frame in TOP_FRAMES) else None, 'anchor': anchor}
    editor_world = _editor().get_editor_world()
    sun = _sun_from(editor_world) or [-0.639, 0.116, 0.761]
    dummy = _find_dummy(editor_world)
    dummy_xy = (dummy.get_actor_location().x, dummy.get_actor_location().y) if dummy else (800.0, 0.0)
    pl = plan(view, entries, seconds, prepare, sun, dummy=dummy_xy)
    if start_override:
        pl['start'], pl['yaw'] = start_override
    info['plan'] = pl
    info['sun_from'] = sun
    await call_tool(APP + 'StartPIE', options={'startTransform': {'translation': {'x': pl['start'][0], 'y': pl['start'][1], 'z': 92.0},
                                                                   'rotation': {'pitch': 0.0, 'yaw': pl['yaw'], 'roll': 0.0},
                                                                   'scale3D': {'x': 1.0, 'y': 1.0, 'z': 1.0}},
                                               'warmupSeconds': WARMUP_SECONDS})
    world = _editor().get_game_world()
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    W = {'refPath': world.get_path_name()}
    mesh = pawn.get_editor_property('mesh')
    capsule = pawn.get_component_by_class(unreal.CapsuleComponent)
    movement = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    bone_local = _bone_local(mesh, bone) if bone else None
    if setup:
        setup(world, pawn)
    for step in prepare:
        await PREPARE[step](call_tool, world, pawn, info)
    carrier, carrier_root, side_local = pawn, capsule, pl['side_local']
    if anchor:
        carrier = _find_anchor(world, anchor)
        carrier_root = carrier.get_editor_property('root_component')
        side_local = _anchor_side(carrier.get_actor_rotation().yaw, sun)
        info['anchor_actor'] = carrier.get_name()
    if not pl['lock_on'] and not anchor:
        blocker = _check_path(world, pawn, _rot2(pl['move_local'], pawn.get_actor_rotation().yaw),
                              pl['speed_estimate'] * seconds + OBSTACLE_MARGIN)
        if blocker:
            raise RuntimeError('path blocked by %s' % blocker)
    vs = unreal.WidgetLayoutLibrary.get_viewport_size(world)
    floor_z = -capsule.get_scaled_capsule_half_height()
    if anchor:
        floor_z = -carrier_root.get_scaled_capsule_half_height() if isinstance(carrier_root, unreal.CapsuleComponent) else 0.0
    pose = camera_pose(view, side_local, vs.x / vs.y, bone_local, floor_z, frame)
    if pose:
        world_yaw = carrier.get_actor_rotation().yaw if anchor else pawn.get_actor_rotation().yaw + _yaw_of(pl['move_local'])
        cam = await _attach_camera(call_tool, carrier, carrier_root, pc, view, pose, world_yaw)
        info['camera'] = {'location': pose[0], 'pitch': pose[1][0], 'yaw': pose[1][1], 'fov': pose[2]}
        tan_v = await _measured_tan_v(pc, cam, vs)
        if not tan_v:
            raise RuntimeError('could not measure the %s camera field of view' % view)
        pose = camera_pose(view, side_local, vs.x / vs.y, bone_local, floor_z, frame, tan_v)
        _place_camera(cam, view, pose, world_yaw)
        square = {'side': SIDE_FRAMES[frame][0], 'top': TOP_FRAMES.get(frame, TOP_FRAME_HEIGHT),
                  'zoom': ZOOM_FRAMES[zoom_kind(bone_local, floor_z)] if bone_local else None}[view]
        info['camera'] = {'location': pose[0], 'pitch': pose[1][0], 'yaw': pose[1][1], 'fov': pose[2], 'tan_v': tan_v,
                          'expected_tan_v': side_tan_v(VIEW_FOV[view]), 'square_cm_at_aim': square}
        if view == 'side':
            info['camera']['aim_above_floor_cm'] = ANCHOR_FRAMES[frame][1] if frame in ANCHOR_FRAMES else SIDE_FRAMES[frame][1] - floor_z
        if view == 'zoom':
            info['camera']['zoom_kind'] = zoom_kind(bone_local, floor_z)
    await asyncio.sleep(0.2)
    ticks = []

    def on_tick(dt):
        a = movement.get_current_acceleration()
        ticks.append((time.perf_counter(), unreal.GameplayStatics.get_time_seconds(world), abs(a.x) + abs(a.y) > 1e-3,
                      movement.get_editor_property('max_walk_speed')))

    handle = unreal.register_slate_post_tick_callback(on_tick)
    rec_id = None
    try:
        unreal.GameplayStatics.set_global_time_dilation(world, dilation)
        content_wall = (LEAD_GAME_SECONDS + seconds) / dilation
        rec_wall = content_wall + TRIM_WALL_SECONDS + TAIL_GAME_SECONDS / dilation
        s = await call_tool(SCENE + 'StartViewportRecording', options={'source': 'GameViewport', 'world': W, 'frameRate': FRAME_RATE,
                                                                        'maxResolution': MAX_RESOLUTION, 'maxDurationSeconds': rec_wall + 10.0})
        rec_id = s['recordingId']
        rec0 = time.perf_counter()
        g_rec0 = unreal.GameplayStatics.get_time_seconds(world)
        sp = unreal.GameplayStatics.project_world_to_screen(pc, mesh.get_socket_location('pelvis'), False)
        info['pelvis_screen'] = [sp.x / vs.x, sp.y / vs.y] if sp else None
        await asyncio.sleep(TRIM_WALL_SECONDS + LEAD_GAME_SECONDS / dilation)
        start_loc = pawn.get_actor_location()
        g_in0 = unreal.GameplayStatics.get_time_seconds(world)
        in0 = time.perf_counter()

        async def press(e):
            if e['start'] > 0:
                await asyncio.sleep(e['start'] / dilation)
            await call_tool(APPLY, request={'entries': [_entry(e)], 'durationSeconds': e['seconds'] / dilation})

        tasks = [asyncio.ensure_future(press(e)) for e in entries]
        if action:
            tasks.append(asyncio.ensure_future(action(world, pawn)))
        while time.perf_counter() - rec0 < rec_wall:
            await asyncio.sleep(0.02)
        v = await call_tool(SCENE + 'StopViewportRecording', recordingId=rec_id)
        rec_id = None
        if pl['lock_on']:
            info['locked_on_end'] = bool(mesh.get_anim_instance().get_editor_property('bIsLockedOn'))
        for t in tasks:
            await t
        settle0 = time.perf_counter()
        while time.perf_counter() - settle0 < SETTLE_GAME_SECONDS / dilation:
            vel = pawn.get_velocity()
            if math.hypot(vel.x, vel.y) < 0.5:
                break
            await asyncio.sleep(0.02)
        end_loc = pawn.get_actor_location()
        info['travel_cm'] = math.hypot(end_loc.x - start_loc.x, end_loc.y - start_loc.y)
        info['start_location'] = [start_loc.x, start_loc.y, start_loc.z]
        info['end_location'] = [end_loc.x, end_loc.y, end_loc.z]
        info['recording'] = {k: v[k] for k in ('width', 'height', 'durationSeconds', 'frameCount', 'achievedFrameRate', 'droppedFrameCount', 'warnings')}
        info['input_start_wall'] = in0 - rec0
        info['input_start_game'] = g_in0 - g_rec0
        info['content_wall'] = content_wall
        raw = os.path.join(raw_dir, '%s.a%d.mp4' % (name, attempt))
        shutil.copy(v['filesystemPath'], raw)
    finally:
        unreal.unregister_slate_post_tick_callback(handle)
        if rec_id:
            try:
                await call_tool(SCENE + 'StopViewportRecording', recordingId=rec_id)
            except Exception:
                pass
        unreal.GameplayStatics.set_global_time_dilation(world, 1.0)
    held = [g for w, g, on, _ in ticks if on and w >= in0]
    info['move_hold_game'] = (held[-1] - held[0] + (held[1] - held[0] if len(held) > 1 else 0.0)) if held else None
    after = [(g, sp) for w, g, _, sp in ticks if w >= in0]
    top = max((sp for _, sp in after), default=0.0)
    onset = next((g for g, sp in after if sp >= top), None) if after and top > after[0][1] + 1.0 else None
    info['sprint_onset_game'] = onset - g_in0 if onset is not None else None
    end = next((g for g, sp in after if onset is not None and g > onset and sp < top), None)
    info['sprint_end_game'] = end - g_in0 if end is not None else None
    info['ticks'] = [(round(w - rec0, 5), round(g - g_rec0, 5)) for w, g, _, _ in ticks if w >= rec0]
    return info, raw


def _conversion_error(info):
    ticks = [(w, g) for w, g in info['ticks'] if TRIM_WALL_SECONDS <= w <= info['content_wall'] + TRIM_WALL_SECONDS]
    if len(ticks) < 2:
        return None
    w0, g0 = ticks[0]
    errs = [abs((g - g0) - (w - w0) * info['dilation']) for w, g in ticks]
    return {'max_s': max(errs), 'end_s': errs[-1], 'span_game_s': ticks[-1][1] - g0}


async def _finish(out_dir, name, info, raw):
    rec = info['recording']
    reasons = []
    if rec['achievedFrameRate'] < MIN_ACHIEVED_FPS:
        reasons.append('achievedFrameRate %.1f < %.0f' % (rec['achievedFrameRate'], MIN_ACHIEVED_FPS))
    if rec['droppedFrameCount'] != 0:
        reasons.append('droppedFrameCount %d' % rec['droppedFrameCount'])
    out_size = ((rec['width'] - 2 * BORDER_CROP) // 2 * 2, (rec['height'] - 2 * BORDER_CROP) // 2 * 2)
    info['output_size'] = out_size
    if max(out_size) < MIN_LONG_EDGE:
        reasons.append('output resolution %dx%d' % out_size)
    tmp = os.path.splitext(raw)[0] + '.trim.mp4'
    await _trim(raw, tmp, TRIM_WALL_SECONDS, info['content_wall'])
    pts = await _ffprobe_pts(tmp)
    g = _gap_stats(pts)
    info['frames'] = g
    if g['fps'] < MIN_OUTPUT_FPS:
        reasons.append('output fps %.1f < %.0f' % (g['fps'], MIN_OUTPUT_FPS))
    if g['ratio'] > MAX_GAP_RATIO:
        reasons.append('frame gap %.4fs at %.3fs is %.2fx the mean' % (g['max'], g['max_at'], g['ratio']))
    d = info['dilation']
    info['frame_game_times'] = [round((p - pts[0]) * d, 5) for p in pts] if pts else []
    info['input_start_game_in_video'] = (info['input_start_wall'] - TRIM_WALL_SECONDS - (pts[0] if pts else 0.0)) * d
    info['time_conversion_error'] = _conversion_error(info)
    info['reasons'] = reasons
    info['trimmed'] = tmp
    info['video'] = None
    return info


def _write(out_dir, info):
    video_dir = os.path.join(out_dir, 'video')
    os.makedirs(video_dir, exist_ok=True)
    json.dump(info, open(os.path.join(video_dir, info['name'] + '.json'), 'w'), indent=1)


def _publish(out_dir, info):
    video_dir = os.path.join(out_dir, 'video')
    os.makedirs(video_dir, exist_ok=True)
    out = os.path.join(video_dir, info['name'] + '.mp4')
    if os.path.exists(out):
        os.remove(out)
    if _good(info) and info.get('trimmed') and os.path.exists(info['trimmed']):
        shutil.copy(info['trimmed'], out)
        info['video'] = out
    _write(out_dir, info)
    return info


def _summary(info):
    s = {k: info.get(k) for k in ('name', 'video', 'reasons', 'attempts', 'attempt_log', 'travel_cm', 'travel_diff_cm', 'move_hold_game',
                                  'sprint_onset_game', 'sprint_end_game', 'pelvis_screen')}
    s['recording'] = {k: info['recording'][k] for k in ('width', 'height', 'achievedFrameRate', 'droppedFrameCount')} if 'recording' in info else None
    s['frames'] = info.get('frames')
    s['locked_on'] = [info.get('locked_on'), info.get('locked_on_end')]
    s['sun_dot'] = info.get('plan', {}).get('sun_dot')
    s['time_conversion_error'] = info.get('time_conversion_error')
    return s


async def _attempt(call_tool, out_dir, take_name, attempt, view, inputs, seconds, prepare, bone, dilation, start, match, frame, extra=None):
    try:
        info, raw = await _take(call_tool, out_dir, take_name, attempt, view, inputs, seconds, prepare, bone, dilation, start, match, frame,
                                **(extra or {}))
    except Exception as e:
        info, raw = {'name': take_name, 'dilation': dilation, 'reasons': ['take failed: %s' % e], 'traceback': traceback.format_exc()}, None
    finally:
        gw = _editor().get_game_world()
        if gw is not None:
            unreal.GameplayStatics.set_global_time_dilation(gw, 1.0)
            await call_tool(APP + 'StopPIE')
    if raw:
        try:
            info = await _finish(out_dir, take_name, info, raw)
        except Exception as e:
            info['reasons'] = ['finish failed: %s' % e]
            info['traceback'] = traceback.format_exc()
    info['attempts'] = attempt
    return info


def _good(info):
    return not info.get('reasons')


def _failed_to_run(info):
    return any(r.startswith('take failed') for r in info.get('reasons', []))


async def _normal_take(call_tool, out_dir, name, view, inputs, seconds, prepare, bone, start, frame, extra=None):
    log = []
    for attempt in range(1, RETAKES + 2):
        info = await _attempt(call_tool, out_dir, name, attempt, view, inputs, seconds, prepare, bone, 1.0, start, None, frame, extra)
        log.append(info.get('reasons'))
        if _good(info) or _failed_to_run(info):
            break
    info['attempt_log'] = log
    return _publish(out_dir, info)


async def _slow_take(call_tool, out_dir, name, view, inputs, seconds, prepare, bone, start, normal, frame, extra=None):
    match = {k: normal.get(k) for k in ('move_hold_game', 'sprint_onset_game')}
    match['onset_correction'] = 0.0
    log = []
    best = None
    for attempt in range(1, RETAKES + 2):
        info = await _attempt(call_tool, out_dir, name + '_slow', attempt, view, inputs, seconds, prepare, bone, SLOW_DILATION, start, dict(match),
                              frame, extra)
        if info.get('sprint_onset_game') is not None and normal.get('sprint_onset_game') is not None:
            match['onset_correction'] += info['sprint_onset_game'] - normal['sprint_onset_game']
        if 'travel_cm' in info:
            info['travel_diff_cm'] = abs(info['travel_cm'] - normal['travel_cm'])
        log.append({k: info.get(k) for k in ('reasons', 'travel_cm', 'travel_diff_cm', 'move_hold_game', 'sprint_onset_game', 'sprint_end_game')})
        if _failed_to_run(info):
            best = info
            break
        if best is None or _slow_rank(info) < _slow_rank(best):
            best = info
        if _good(best) and _travel_ok(best):
            break
    best['attempt_log'] = log
    if _good(best) and not _travel_ok(best):
        best['reasons'] = ['travel differs from the normal take by %.2f cm > %.1f cm after %d attempts'
                           % (best['travel_diff_cm'], MAX_TRAVEL_DIFF_CM, len(log))]
    return _publish(out_dir, best)


def _travel_ok(info):
    return info.get('travel_diff_cm') is not None and info['travel_diff_cm'] <= MAX_TRAVEL_DIFF_CM


def _slow_rank(info):
    diff = info.get('travel_diff_cm')
    return (0 if _good(info) else 1, diff if diff is not None else float('inf'))


def _console(command):
    unreal.SystemLibrary.execute_console_command(_editor().get_editor_world(), command)


async def capture(call_tool, out_dir, name, view, inputs, seconds, prepare=(), bone=None, slow=False, start=None, frame='full',
                  anchor=None, setup=None, action=None):
    if view not in VIEWS:
        raise ValueError('view must be one of %s' % (VIEWS,))
    if frame not in SIDE_FRAMES:
        raise ValueError('frame must be one of %s' % (tuple(SIDE_FRAMES),))
    if (frame in ANCHOR_FRAMES) != bool(anchor):
        raise ValueError('frame %s needs an anchor actor; anchors need one of %s' % (frame, tuple(ANCHOR_FRAMES)) if frame in ANCHOR_FRAMES
                         else 'anchor needs frame in %s' % (tuple(ANCHOR_FRAMES),))
    if anchor and view not in ('side', 'top'):
        raise ValueError('an anchor works with the side and top views only')
    extra = {'anchor': anchor, 'setup': setup, 'action': action}
    if view == 'zoom' and not bone:
        raise ValueError('zoom needs a bone name')
    lock = getattr(builtins, '_bf_visual_review_lock', None)
    if lock is None:
        lock = builtins._bf_visual_review_lock = asyncio.Lock()
    async with lock:
        dirty_before = _dirty_packages()
        actors_before = _editor_actors()
        results = []
        max_fps_before = unreal.SystemLibrary.get_console_variable_float_value('t.MaxFPS')
        _console('t.MaxFPS %g' % MAX_FPS)
        try:
            normal = await _normal_take(call_tool, out_dir, name, view, inputs, seconds, prepare, bone, start, frame, extra)
            results.append(normal)
            if slow and _good(normal):
                results.append(await _slow_take(call_tool, out_dir, name, view, inputs, seconds, prepare, bone, start, normal, frame, extra))
        finally:
            gw = _editor().get_game_world()
            if gw is not None:
                unreal.GameplayStatics.set_global_time_dilation(gw, 1.0)
                await call_tool(APP + 'StopPIE')
            _console('t.MaxFPS %g' % max_fps_before)
            actors_after = _editor_actors()
            dirty_after = _dirty_packages()
            restored = {'pie_off': _editor().get_game_world() is None, 'dirty_before': dirty_before, 'dirty_after': dirty_after,
                        'dirty_unchanged': dirty_before == dirty_after, 'actors_unchanged': actors_before == actors_after,
                        'actors_added': sorted(set(actors_after) - set(actors_before)),
                        'max_fps_restored': unreal.SystemLibrary.get_console_variable_float_value('t.MaxFPS') == max_fps_before}
            builtins._bf_visual_review_last_restore = restored
        return {'takes': [_summary(r) for r in results], 'editor': restored}


def _jobs():
    if not hasattr(builtins, '_bf_visual_review_jobs'):
        builtins._bf_visual_review_jobs = {}
    return builtins._bf_visual_review_jobs


def _start_job(job_id, state, coro):
    async def run():
        try:
            await coro
            state['state'] = 'done'
        except asyncio.CancelledError:
            state['state'] = 'cancelled'
            raise
        except Exception:
            state['state'] = 'failed'
            state['error'] = traceback.format_exc()
        finally:
            state['seconds'] = time.time() - state['started']

    state['task'] = asyncio.ensure_future(run())
    _jobs()[job_id] = state
    return job_id


def launch(call_tool, **kwargs):
    job_id = '%s-%d' % (kwargs.get('name', 'take'), len(_jobs()) + 1)
    state = {'state': 'running', 'started': time.time()}

    async def go():
        state['result'] = await capture(call_tool, **kwargs)

    return _start_job(job_id, state, go())


def launch_batch(call_tool, takes):
    job_id = 'batch-%d' % (len(_jobs()) + 1)
    state = {'state': 'running', 'started': time.time(), 'results': [], 'total': len(takes)}

    async def go():
        for kw in takes:
            try:
                state['results'].append(await capture(call_tool, **kw))
            except Exception:
                state['results'].append({'name': kw.get('name'), 'error': traceback.format_exc()})

    return _start_job(job_id, state, go())


def status(job_id=None):
    jobs = _jobs()
    if job_id is None:
        return {k: v['state'] for k, v in jobs.items()}
    return {k: v for k, v in jobs[job_id].items() if k != 'task'}

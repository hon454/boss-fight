# Builds the player sword trail material in Content/_BossFight/Player/FX/SwordTrail, gives it to DA_Player_Sword and turns the
# trail on in the light attack montages.
# Run in the editor with Tools\Editor.ps1 python after make_sword_trail_mask.py has written the mask PNG:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/SwordTrail/build_sword_trail.py', encoding='utf-8').read())
#   result = await build_sword_trail(call_tool)
# The look: a pale sheet over the whole blade, visible only
# while the blade is fastest, gone LIFETIME later, no glow, the tip edge slightly brighter; its tip edge is a clean arc.
#   T_SwordTrail_Mask      R opacity, G tip edge line (make_sword_trail_mask.py).
#   M_Player_SwordTrail    translucent unlit material for UBFSwordTrailComponent's mesh. Vertex color is the sheet color,
#                          its alpha the strength. U is age (0 newest), V runs hilt (0) to tip (1).
#   DA_Player_Sword.Trail  material, color, lifetime, tip extension. The sheet spans the weapon's sweep shape (17-116 cm)
#                          and reaches TIP_EXTENSION past the tip, so the soft tip edge and its bright line sit at the steel's end.
#   Notify                 BFAnimNotifyState_SwordTrail, over the fastest run of the swing inside the hit window. The hit
#                          window also covers the slow wrist twist before the swing, which hooked the sheet (light attacks
#                          1 and 3).
# The trail is drawn in C++ (Source/BossFight/Combat/BFSwordTrailComponent) rather than as a Niagara ribbon: the blade turns
# 30-40 degrees between frames in a light attack, and a ribbon joins frames with straight chords, so its edges zigzag.
import importlib
import json
import math
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

FOLDER = '/Game/_BossFight/Player/FX/SwordTrail'
TEXTURE = FOLDER + '/T_SwordTrail_Mask'
# Under the generated sources (shared_sources.py).
MASK = 'SwordTrail/T_SwordTrail_Mask.png'
MATERIAL = FOLDER + '/M_Player_SwordTrail'
WEAPON = '/Game/_BossFight/Player/Data/DA_Player_Sword'
MONTAGES = ['/Game/_BossFight/Player/Montages/AM_Player_AttackLight_%d' % i for i in (1, 2, 3)]
NOTIFY_TRACK = 'SwordTrail'

TIP_EXTENSION = 10.0       # cm past the blade tip, set by the user in play 2026-12-17; hits keep the sweep shape
LIFETIME = 0.12            # seconds a part of the sheet stays after the blade leaves it
COLOR = unreal.LinearColor(0.55, 0.52, 0.46, 0.45)  # pale warm grey; alpha scales the whole sheet
EDGE_BOOST = 1.5           # tip edge brightness on top of the sheet color
EDGE_OPACITY = 0.5         # tip edge opacity on top of the sheet
FAST_FRACTION = 0.5        # the notify covers the run around the peak where the blade turns at least this share of its peak rate
END_PAD_SECONDS = 1.0 / 30.0  # one 30 fps frame past the run, while the blade has nearly stopped, so a
                           # short swing still gets two samples at low frame rates
SAMPLE_RATE = 120.0        # samples per second when measuring the blade's turn rate
WEAPON_SOCKET = 'weapon_r'
BODY_MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'

def _import_texture(call_tool):
    return call_tool('EditorToolset.TextureToolset.ImportFile', folderPath=FOLDER, assetName='T_SwordTrail_Mask',
                     sourceFile=shared_sources.generated([MASK])[0],
                     bReplaceExisting=True, bSave=False)


def _finish_texture():
    # Freshly replaced textures can be missing from the asset registry until saved, so load by object path.
    texture = unreal.load_object(None, TEXTURE + '.' + TEXTURE.rsplit('/', 1)[1])
    texture.set_editor_property('srgb', False)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    texture.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    unreal.EditorAssetLibrary.save_asset(TEXTURE, False)
    return texture


def _build_material(texture):
    mel = unreal.MaterialEditingLibrary
    assets = unreal.EditorAssetLibrary
    material = unreal.load_asset(MATERIAL)  # not does_asset_exist: the registry can miss this folder while the file is there
    if material:
        mel.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(MATERIAL.rsplit('/', 1)[1], FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property('two_sided', True)

    def node(cls, x, y):
        return mel.create_material_expression(material, cls, x, y)

    def scalar(name, value, x, y):
        n = node(unreal.MaterialExpressionScalarParameter, x, y)
        n.set_editor_property('parameter_name', name)
        n.set_editor_property('default_value', value)
        return n

    # UV flips are parameters so the sheet can be turned around without rebuilding if the ribbon's U or V runs the other way.
    uv = node(unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    flip_u = scalar('FlipU', 0.0, -1400, 120)
    flip_v = scalar('FlipV', 0.0, -1400, 200)
    split = node(unreal.MaterialExpressionComponentMask, -1200, 0)
    split.set_editor_properties({'r': True, 'g': False, 'b': False, 'a': False})
    split_v = node(unreal.MaterialExpressionComponentMask, -1200, 100)
    split_v.set_editor_properties({'r': False, 'g': True, 'b': False, 'a': False})
    mel.connect_material_expressions(uv, '', split, '')
    mel.connect_material_expressions(uv, '', split_v, '')
    one_minus_u = node(unreal.MaterialExpressionOneMinus, -1050, 0)
    one_minus_v = node(unreal.MaterialExpressionOneMinus, -1050, 100)
    mel.connect_material_expressions(split, '', one_minus_u, '')
    mel.connect_material_expressions(split_v, '', one_minus_v, '')
    lerp_u = node(unreal.MaterialExpressionLinearInterpolate, -900, 0)
    lerp_v = node(unreal.MaterialExpressionLinearInterpolate, -900, 100)
    mel.connect_material_expressions(split, '', lerp_u, 'A')
    mel.connect_material_expressions(one_minus_u, '', lerp_u, 'B')
    mel.connect_material_expressions(flip_u, '', lerp_u, 'Alpha')
    mel.connect_material_expressions(split_v, '', lerp_v, 'A')
    mel.connect_material_expressions(one_minus_v, '', lerp_v, 'B')
    mel.connect_material_expressions(flip_v, '', lerp_v, 'Alpha')
    append = node(unreal.MaterialExpressionAppendVector, -750, 50)
    mel.connect_material_expressions(lerp_u, '', append, 'A')
    mel.connect_material_expressions(lerp_v, '', append, 'B')

    sample = node(unreal.MaterialExpressionTextureSampleParameter2D, -550, 50)
    sample.set_editor_property('parameter_name', 'Mask')
    sample.set_editor_property('texture', texture)
    sample.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mel.connect_material_expressions(append, '', sample, 'UVs')

    particle = node(unreal.MaterialExpressionVertexColor, -550, -250)
    edge_boost = scalar('EdgeBoost', EDGE_BOOST, -550, 300)
    edge_opacity = scalar('EdgeOpacity', EDGE_OPACITY, -550, 380)

    # Emissive = vertex rgb * (1 + edge * EdgeBoost)
    edge_bright = node(unreal.MaterialExpressionMultiply, -300, 200)
    mel.connect_material_expressions(sample, 'G', edge_bright, 'A')
    mel.connect_material_expressions(edge_boost, '', edge_bright, 'B')
    plus_one = node(unreal.MaterialExpressionAdd, -150, 200)
    plus_one.set_editor_property('const_b', 1.0)
    mel.connect_material_expressions(edge_bright, '', plus_one, 'A')
    emissive = node(unreal.MaterialExpressionMultiply, 50, -200)
    mel.connect_material_expressions(particle, '', emissive, 'A')
    mel.connect_material_expressions(plus_one, '', emissive, 'B')

    # Opacity = saturate((mask + edge * EdgeOpacity) * vertex alpha) * depth fade
    edge_alpha = node(unreal.MaterialExpressionMultiply, -300, 380)
    mel.connect_material_expressions(sample, 'G', edge_alpha, 'A')
    mel.connect_material_expressions(edge_opacity, '', edge_alpha, 'B')
    sheet = node(unreal.MaterialExpressionAdd, -150, 300)
    mel.connect_material_expressions(sample, 'R', sheet, 'A')
    mel.connect_material_expressions(edge_alpha, '', sheet, 'B')
    with_alpha = node(unreal.MaterialExpressionMultiply, 0, 300)
    mel.connect_material_expressions(sheet, '', with_alpha, 'A')
    mel.connect_material_expressions(particle, 'A', with_alpha, 'B')
    clamp = node(unreal.MaterialExpressionSaturate, 150, 300)
    mel.connect_material_expressions(with_alpha, '', clamp, '')
    depth_fade = node(unreal.MaterialExpressionDepthFade, 300, 300)
    depth_fade.set_editor_property('fade_distance_default', 20.0)
    mel.connect_material_expressions(clamp, '', depth_fade, 'Opacity')

    mel.connect_material_property(emissive, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(depth_fade, '', unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(material)
    assets.save_asset(MATERIAL, False)
    return material


def _set_weapon(material):
    weapon = unreal.load_asset(WEAPON)
    trail = weapon.get_editor_property('trail')
    trail.set_editor_property('material', material)
    trail.set_editor_property('color', COLOR)
    trail.set_editor_property('lifetime', LIFETIME)
    trail.set_editor_property('tip_extension', TIP_EXTENSION)
    weapon.set_editor_property('trail', trail)
    unreal.EditorAssetLibrary.save_asset(WEAPON, False)
    shape = weapon.get_editor_property('sweep_shape')
    return {'start': str(shape.get_editor_property('start')), 'end': str(shape.get_editor_property('end'))}


def _blade_direction(montage, time, socket):
    # The blade axis (weapon Z) in component space at montage time, from the single segment's sequence.
    segments = [s for t in montage.get_editor_property('slot_anim_tracks') for s in t.get_editor_property('anim_track').get_editor_property('anim_segments')]
    if len(segments) != 1:
        raise RuntimeError('%s has %d segments' % (montage.get_path_name(), len(segments)))
    segment = segments[0]
    local = segment.get_editor_property('anim_start_time') + (time - segment.get_editor_property('start_pos')) * segment.get_editor_property('anim_play_rate')
    pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(segment.get_editor_property('anim_reference'), local, unreal.AnimPoseEvaluationOptions())
    bone = unreal.AnimPoseExtensions.get_bone_pose(pose, str(socket.get_editor_property('bone_name')), unreal.AnimPoseSpaces.WORLD)
    relative = unreal.Transform(socket.get_editor_property('relative_location'), socket.get_editor_property('relative_rotation'), socket.get_editor_property('relative_scale'))
    weapon = relative * bone
    return (weapon.transform_location(unreal.Vector(0, 0, 100)) - weapon.transform_location(unreal.Vector(0, 0, 0))).normal()


def _fast_window(montage, start, end):
    # The run of samples around the fastest turn whose rate stays at or above FAST_FRACTION of the peak.
    socket = unreal.load_asset(BODY_MESH).find_socket(WEAPON_SOCKET)
    count = max(2, int(round((end - start) * SAMPLE_RATE)))
    times = [start + (end - start) * i / count for i in range(count + 1)]
    axes = [_blade_direction(montage, t, socket) for t in times]
    rates = [math.degrees(math.acos(max(-1.0, min(1.0, axes[i].dot(axes[i + 1]))))) / (times[i + 1] - times[i]) for i in range(count)]
    peak = max(range(count), key=lambda i: rates[i])
    first = last = peak
    while first > 0 and rates[first - 1] >= FAST_FRACTION * rates[peak]:
        first -= 1
    while last < count - 1 and rates[last + 1] >= FAST_FRACTION * rates[peak]:
        last += 1
    return times[first], min(end, times[last + 1] + END_PAD_SECONDS)


def _set_notifies():
    library = unreal.AnimationLibrary
    result = {}
    for path in MONTAGES:
        montage = unreal.load_asset(path)
        if library.is_valid_anim_notify_track_name(montage, NOTIFY_TRACK):
            library.remove_animation_notify_events_by_track(montage, NOTIFY_TRACK)
        else:
            library.add_animation_notify_track(montage, NOTIFY_TRACK, unreal.LinearColor(0.8, 0.75, 0.6, 1.0))
        hit = [e for e in library.get_animation_notify_events(montage)
               if e.get_editor_property('notify_state_class') and e.get_editor_property('notify_state_class').get_class().get_name() == 'BFAnimNotifyState_HitWindow']
        if len(hit) != 1:
            raise RuntimeError('%s has %d hit windows' % (path, len(hit)))
        start = library.get_anim_notify_event_trigger_time(hit[0])
        end = start + library.get_anim_notify_event_duration(hit[0])
        trail_start, trail_end = _fast_window(montage, start, end)
        library.add_animation_notify_state_event(montage, NOTIFY_TRACK, trail_start, trail_end - trail_start, unreal.BFAnimNotifyState_SwordTrail)
        unreal.EditorAssetLibrary.save_asset(path, False)
        result[path.rsplit('/', 1)[1]] = {'hit': [round(start, 3), round(end, 3)], 'trail': [round(trail_start, 3), round(trail_end, 3)]}
    return result


async def build_sword_trail(call_tool):
    shared_sources.generated([MASK])
    await _import_texture(call_tool)
    texture = _finish_texture()
    material = _build_material(texture)
    notifies = _set_notifies()
    weapon = _set_weapon(material)
    return {'notifies': notifies, 'weapon_blade': weapon}

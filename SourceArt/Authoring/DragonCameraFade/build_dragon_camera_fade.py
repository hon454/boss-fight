# Builds the dragon's camera fade (spec 2026-12-12-boss-close-range-camera AC9).
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/DragonCameraFade/build_dragon_camera_fade.py', encoding='utf-8').read())
#   result = await build_dragon_camera_fade(call_tool)
# Dragon surfaces closer to the camera than Hidden Distance are not drawn. Between Hidden Distance and Fade Start Distance
# they are dithered in by pixel depth. The two distances live in MPC_DragonCameraFade. The shadow pass ignores the fade,
# so the dragon's shadow stays whole.
# The graph is the player's (build_player_camera_fade.py builds both) with the dragon's own collection, so the player's
# MF_CameraFade and MPC_PlayerCameraFade are not touched. M_Dragon turns Masked and takes the dithered mask as its
# opacity mask. MI_Dragon_Body and MI_Dragon_Wing inherit it.
# Every step checks what is already there, so the script can run again.
import unreal

exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/PlayerCameraFade/build_player_camera_fade.py', encoding='utf-8').read())

DRAGON_FOLDER = '/Game/_BossFight/Dragon/Materials'
DRAGON_FUNCTION = 'MF_DragonCameraFade'
DRAGON_COLLECTION = 'MPC_DragonCameraFade'
# Keys must match DISTANCES in the player script: the function reads these parameter names.
DRAGON_DISTANCES = {'Hidden Distance': 50.0, 'Fade Start Distance': 150.0}
DRAGON_MATERIAL = 'M_Dragon'
DRAGON_INSTANCES = ['MI_Dragon_Body', 'MI_Dragon_Wing']
DRAGON_DESCRIPTION = 'Fades dragon surfaces near the camera: hidden inside Hidden Distance, dithered in up to Fade Start Distance (MPC_DragonCameraFade). Shadows ignore it.'


async def _fade_dragon_material(call_tool, function):
    material = unreal.load_asset('%s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    if not material:
        raise RuntimeError('missing %s/%s' % (DRAGON_FOLDER, DRAGON_MATERIAL))
    if material.get_editor_property('use_material_attributes'):
        raise RuntimeError(DRAGON_MATERIAL + ' uses material attributes')
    current = MEL.get_material_property_input_node(material, unreal.MaterialProperty.MP_OPACITY_MASK)
    calls = await _calls(call_tool, material, DRAGON_FUNCTION)
    if current and current not in calls:
        raise RuntimeError('%s already has an opacity mask %s' % (DRAGON_MATERIAL, current.get_name()))
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    call, state = await _fade_call(call_tool, material, function, -400, 900)
    if not MEL.connect_material_property(call, 'Dithered Mask', unreal.MaterialProperty.MP_OPACITY_MASK):
        raise RuntimeError('could not connect the camera fade to ' + DRAGON_MATERIAL)
    _save(material)
    return [DRAGON_MATERIAL, 'masked ' + state]


def _instances():
    # An instance that overrides the blend mode would keep the dragon Opaque.
    report = {}
    for name in DRAGON_INSTANCES:
        mi = unreal.load_asset('%s/%s' % (DRAGON_FOLDER, name))
        overrides = mi.get_editor_property('base_property_overrides')
        if overrides.get_editor_property('override_blend_mode'):
            raise RuntimeError(name + ' overrides the blend mode')
        report[name] = {'parent': mi.get_editor_property('parent').get_name(), 'blend_mode': str(mi.get_blend_mode())}
    return report


async def build_dragon_camera_fade(call_tool):
    collection = _collection(DRAGON_FOLDER, DRAGON_COLLECTION, DRAGON_DISTANCES)
    function = await _build_function(call_tool, collection, DRAGON_FOLDER, DRAGON_FUNCTION, DRAGON_DESCRIPTION)
    report = {'collection': collection.get_path_name(),
              'distances': {str(p.get_editor_property('parameter_name')): p.get_editor_property('default_value')
                            for p in collection.get_editor_property('scalar_parameters')},
              'function': function.get_path_name()}
    report['material'] = await _fade_dragon_material(call_tool, function)
    report['instances'] = _instances()
    return report

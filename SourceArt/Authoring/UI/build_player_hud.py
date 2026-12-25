# Builds the player HUD: DA_PlayerHealthBar, DA_PlayerStaminaBar, M_UI_LockOnReticle, DA_LockOnReticle, WBP_PlayerHUD with its MVVM bindings, BP_HUD, and sets
# BP_GameMode's HUD class (spec 2026-12-09-player-hit-reaction-death-hp-bar AC6, AC7; spec 2026-12-09-flask-stamina-bar AC7, AC8).
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_player_hud.py', encoding='utf-8').read())
#   result = await build_player_hud(call_tool)
# The widget tree is made again on every run so a rerun gives the same tree and the same bindings.
# Layout follows the HP bar of the Dark Fantasy UI WBP_UI_Battle: the frame T_UI_Battle_BarFrameL is 500x20 and the fill
# sits inside it 19 px from the left and right, 6 px from the top and 4 px from the bottom (5 px left a see-through line under it): the opaque rim of the frame
# texture ends at column 18 and starts again at column 481, so the fill meets the rim with no gap. The frame is a
# Box brush with 21/500 side margins so its end caps keep their size when the bar length changes. The frame sits below
# the fills. The delayed fill is drawn under the HP fill in a plain colour.
# The Stamina bar sits under the HP bar with the same frame (T_UI_Battle_BarFrameL, Box margins 21/500) and the same fill
# padding, so the left ends of the two frames and fills line up and only the fill colour differs (user 2026-12-10, spec
# 2026-12-10-flask-draw-drink-stow AC7). Its fill is MI_UI_PlayerStaminaFill, a child of the Fab MI_UI_Battle_SP (left unchanged)
# that sets its Tint parameter to STAMINA_FILL_TINT: the gauge colour is in the fill texture, so the tint turns its yellow green.
# Length is MaxStamina x 3.0 px (DA_PlayerStaminaBar).
# Layout: an empty square frame
# (T_UI_Battle_Special, the frame WBP_UI_Battle puts left of its bars) at the top left with the HP and Stamina bars to its right, and a
# cross of equipment boxes at the bottom left (shield left, sword right, Flask below, an empty box above, no centre box).
# The cross boxes are T_UI_Battle_WeaponBox* (164x182 with a transparent rim: the opaque frame starts 2 px in and the dark box 38 px in), drawn at
# CROSS_SCALE. The Flask count is the only text of the HUD, at the lower right of the lower box. The Flask picture shows the bottle full,
# half, a quarter or empty (UBFFlaskViewModel::Icon from DA_PlayerFlaskIcons, bound to SetBrushResourceObject of one image; 2026-12-15).
# The four textures are imported from SourceArt/Generated/PlayerHudIcons/out on every run.
# The ViewModels are Manual: ABFHUD creates them and sets them on the widget with UMVVMView::SetViewModelByClass. HP and Stamina
# use two classes of the same gauge ViewModel, so each class appears once in the widget.
# The lock-on reticle (spec 2026-12-14-lock-on-reticle) is one image under every other HUD element. M_UI_LockOnReticle draws the core and
# the halo from parameters, and DA_LockOnReticle holds every value: UBFLockOnReticleViewModel puts them on a dynamic instance of the material.
# The size box is centred on the canvas origin, so its render translation is the screen position. Pixel snapping is off: snapping would
# step the reticle while the point moves.
# The boss health bar (spec 2026-12-15-boss-health-bar-and-hud-tuning) sits at the bottom centre: the frame T_UI_Battle_BarFrameEnemy (942x35, the
# opaque rim ends at column 18 and row 4) under the delayed fill and the fill MI_UI_Battle_EnemyHP, with the boss name above its left end. The
# user chose every value on the HTML mock-up G:/BossFightShared/Review/2026-12-15-boss-health-bar-and-hud-mock/hud-mock.html (preset A).
# The bar has a fixed length. UBFBossHealthBarViewModel gives the fills, the name, the opacity and the visibility; DA_BossHealthBar holds the
# height, the delayed fill times and the fade time.
import json

import unreal

UI_FOLDER = '/Game/_BossFight/UI'
GAME_MODE = '/Game/_BossFight/Player/BP_GameMode'
FRAME_TEXTURE = '/Game/Fab/DarkFantasyUI/Textures/Battle/T_UI_Battle_BarFrameL'
FILL_MATERIAL = '/Game/Fab/DarkFantasyUI/Materials/Gauges/MI_UI_Battle_HP'
VIEW_MODEL_CLASS = '/Script/BossFight.BFHealthBarViewModel'
STAMINA_VIEW_MODEL_CLASS = '/Script/BossFight.BFStaminaBarViewModel'
FLASK_VIEW_MODEL_CLASS = '/Script/BossFight.BFFlaskViewModel'
RETICLE_VIEW_MODEL_CLASS = '/Script/BossFight.BFLockOnReticleViewModel'
BOSS_VIEW_MODEL_CLASS = '/Script/BossFight.BFBossHealthBarViewModel'
STAMINA_FILL_SOURCE = '/Game/Fab/DarkFantasyUI/Materials/Gauges/MI_UI_Battle_SP'
STAMINA_FILL = 'MI_UI_PlayerStaminaFill'
# Linear Tint multiplied into the yellow T_UI_Battle_SPFill.
# A starting value the user tunes.
STAMINA_FILL_TINT = (0.12, 1.0, 0.22, 1.0)
BATTLE_TEXTURES = '/Game/Fab/DarkFantasyUI/Textures/Battle/'
SQUARE_FRAME_TEXTURE = BATTLE_TEXTURES + 'T_UI_Battle_Special'
ICON_SHIELD = UI_FOLDER + '/T_UI_Icon_Shield'
ICON_SWORD = UI_FOLDER + '/T_UI_Icon_Sword'
FLASK_FILLS = ('Full', 'Half', 'Quarter', 'Empty')
ICON_FLASK = UI_FOLDER + '/T_UI_Icon_Flask_Full'
FLASK_ICON_SOURCE = 'SourceArt/Generated/PlayerHudIcons/out/'
FLASK_ICON_SETTINGS = 'DA_PlayerFlaskIcons'

SETTINGS = 'DA_PlayerHealthBar'
SETTINGS_VALUES = {
    'LengthPerPoint': 0.745,
    'BarHeight': 20.0,
    'MaxBarLength': 960.0,
    'DelayedHoldSeconds': 0.5,
    'DelayedDrainPerSecond': 0.5,
}
STAMINA_SETTINGS = 'DA_PlayerStaminaBar'
STAMINA_SETTINGS_VALUES = {
    'LengthPerPoint': 3.0,
    'BarHeight': 20.0,
    'MaxBarLength': 960.0,
    'DelayedHoldSeconds': 0.5,
    'DelayedDrainPerSecond': 0.5,
}
BOSS_SETTINGS = 'DA_BossHealthBar'
BOSS_BAR_LENGTH = 960.0
BOSS_SETTINGS_VALUES = {
    'LengthPerPoint': 0.0,  # not used: the widget fixes the length
    'BarHeight': 35.0,
    'MaxBarLength': BOSS_BAR_LENGTH,
    'DelayedHoldSeconds': 0.5,
    'DelayedDrainPerSecond': 0.5,
    'FadeInSeconds': 0.5,
}
# Top left corner of the bar in 1920x1080. The bar is anchored to the bottom centre, so x stays centred on other aspect ratios.
BOSS_BAR_POSITION = (960.0 - BOSS_BAR_LENGTH * 0.5, 968.0)
BOSS_FRAME_TEXTURE = BATTLE_TEXTURES + 'T_UI_Battle_BarFrameEnemy'
BOSS_FRAME_SIZE = (942.0, 35.0)
BOSS_FRAME_SIDE_MARGIN = 21.0 / 942.0
BOSS_FILL_MATERIAL = '/Game/Fab/DarkFantasyUI/Materials/Gauges/MI_UI_Battle_EnemyHP'
BOSS_FILL_PADDING = (22.0, 5.0, 22.0, 5.0)  # fitted in the engine: the fill ends where the end caps start
BOSS_DELAYED_FILL_COLOR = (0.417, 0.293, 0.031, 1.0)  # the same as the player bars
BOSS_NAME_FONT_SIZE = 20
BOSS_NAME_GAP = 2.0  # between the bottom of the name and the top of the bar
BOSS_NAME_COLOR = (0xE8, 0xE2, 0xD0)  # sRGB
BOSS_NAME_SHADOW_OFFSET = (1.0, 1.0)
RETICLE_MATERIAL = 'M_UI_LockOnReticle'
RETICLE_SETTINGS = 'DA_LockOnReticle'
# The user confirmed these values (2026-12-14). CoreEdgeSoftness follows the mock-up, which blends the core
# into the halo around the core edge.
RETICLE_CORE_COLOR = (255, 255, 255)  # sRGB
RETICLE_HALO_COLOR = (190, 215, 255)  # sRGB
RETICLE_SETTINGS_VALUES = {
    'CoreDiameter': 11.0,
    'HaloDiameter': 24.0,
    'CoreEdgeSoftness': 0.2,
    'CoreColor': RETICLE_CORE_COLOR,
    'HaloColor': RETICLE_HALO_COLOR,
    'HaloOpacity': 0.45,
    'AcquireSeconds': 0.17,
    'AcquireStartScale': 2.3,
    'AcquireStartOpacity': 0.35,
    'AcquireEaseExponent': 3.0,
    'ReleaseSeconds': 0.07,
}
# Graph positions before the layout tool runs.
NODE_COLUMN = 400
NODE_ROW = 250

WIDGET = 'WBP_PlayerHUD'
HUD = 'BP_HUD'

SQUARE_FRAME_POSITION = (48.0, 24.0)
SQUARE_FRAME_SIZE = (89.0, 94.0)  # the texture is 94x99
BAR_POSITION = (142.0, 48.0)
FRAME_SIDE_MARGIN = 21.0 / 500.0
FILL_PADDING = (19.0, 6.0, 19.0, 4.0)
# Linear colour of the delayed fill: the mustard yellow (2026-12-11). First try (0.3208, 0.2251, 0.0237) drew 12% darker in PIE (the frame shading sits over the fill), so it is raised by 1.3x.
DELAYED_FILL_COLOR = (0.417, 0.293, 0.031, 1.0)
FP_BAR_POSITION = (142.0, 66.0)
FP_BAR_LENGTH = 220.0  # about 58% of the Stamina bar in play (378)
FP_FILL_MATERIAL = '/Game/Fab/DarkFantasyUI/Materials/Gauges/MI_UI_Battle_MP'
STAMINA_BAR_POSITION = (142.0, 84.0)
FRAME_SIZE = (500.0, 20.0)
CROSS_TEXTURE_SIZE = (164.0, 182.0)
CROSS_SCALE = 0.95
CROSS_RIM = 38.0  # transparent rim of the box textures, in texture pixels
# Top left corner of the dark box of each cell in 1920x1080, and the icon size drawn in it.
CROSS_CELLS = {
    'Up': ('T_UI_Battle_WeaponBoxUp', (144.0, 805.0), None, None),
    'Left': ('T_UI_Battle_WeaponBoxLeft', (50.0, 857.0), ICON_SHIELD, (83.0, 83.0)),
    'Right': ('T_UI_Battle_WeaponBoxRight', (238.0, 857.0), ICON_SWORD, (94.0, 94.0)),
    'Down': ('T_UI_Battle_WeaponBoxDown', (144.0, 912.0), ICON_FLASK, (84.0, 84.0)),
}
CROSS_BOX_SIZE = (84.0, 102.0)  # dark box of one cell
FLASK_FONT_SIZE = 22
FLASK_FONT = '/Game/Fab/DarkFantasyUI/Fonts/FF_EBGaramond_Bold_Font'  # Fab font, referenced only
FLASK_FONT_OUTLINE = 1  # px, black; keeps the digit readable on the bright part of the gold bottle
FLASK_SHADOW_OFFSET = (1.0, 1.0)
FLASK_COUNT_SIZE = (44.0, 28.0)
FLASK_COUNT_MARGIN = (1.0, 5.0)  # right, bottom, from the dark box of the lower cell

BINDINGS = [
    ('FillPercent', 'ProgressBar_HP', 'Percent'),
    ('DelayedFillPercent', 'ProgressBar_Delayed', 'Percent'),
    ('BarLength', 'SizeBox_HealthBar', 'WidthOverride'),
    ('BarHeight', 'SizeBox_HealthBar', 'HeightOverride'),
]
STAMINA_BINDINGS = [
    ('FillPercent', 'ProgressBar_Stamina', 'Percent'),
    ('DelayedFillPercent', 'ProgressBar_StaminaDelayed', 'Percent'),
    ('BarLength', 'SizeBox_StaminaBar', 'WidthOverride'),
    ('BarHeight', 'SizeBox_StaminaBar', 'HeightOverride'),
]
FLASK_BINDINGS = [
    ('ChargesText', 'TextBlock_FlaskCount', 'Text', ''),
    ('Icon', 'Image_IconFlask', 'SetBrushResourceObject'),
]

BOSS_BINDINGS = [
    ('FillPercent', 'ProgressBar_Boss', 'Percent'),
    ('DelayedFillPercent', 'ProgressBar_BossDelayed', 'Percent'),
    # The delayed fill lies under the whole fill and would show through it while the bar fades.
    ('bDelayedFillVisible', 'ProgressBar_BossDelayed', 'Visibility', 'Conv_BoolToSlateVisibility'),
    ('BarHeight', 'SizeBox_BossBar', 'HeightOverride'),
    ('Opacity', 'SizeBox_BossBar', 'RenderOpacity'),
    ('bVisible', 'SizeBox_BossBar', 'Visibility', 'Conv_BoolToSlateVisibility'),
    ('BossName', 'TextBlock_BossName', 'Text', ''),
    ('Opacity', 'TextBlock_BossName', 'RenderOpacity'),
    ('bVisible', 'TextBlock_BossName', 'Visibility', 'Conv_BoolToSlateVisibility'),
]

RETICLE_BINDINGS = [
    ('Diameter', 'SizeBox_LockOnReticle', 'WidthOverride'),
    ('Diameter', 'SizeBox_LockOnReticle', 'HeightOverride'),
    ('ScreenPosition', 'SizeBox_LockOnReticle', 'SetRenderTranslation'),
    ('Scale', 'SizeBox_LockOnReticle', 'SetRenderScale'),
    ('Opacity', 'SizeBox_LockOnReticle', 'RenderOpacity'),
    ('Material', 'Image_LockOnReticle', 'SetBrushFromMaterial'),
    ('bVisible', 'Image_LockOnReticle', 'Visibility', 'Conv_BoolToSlateVisibility'),
]


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


def _color_json(srgb):
    # ObjectToolset reads the channels of a colour as 0 to 1.
    return {'r': srgb[0] / 255.0, 'g': srgb[1] / 255.0, 'b': srgb[2] / 255.0, 'a': 1.0}


def _find_or_create_settings(name=SETTINGS, data_class=None):
    data_class = data_class or unreal.BFHealthBarSettings
    path = '%s/%s' % (UI_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', data_class)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, UI_FOLDER, data_class, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


async def _find_or_create_widget(call_tool):
    path = '%s/%s' % (UI_FOLDER, WIDGET)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    result = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint', folderPath=UI_FOLDER, assetName=WIDGET,
                             parentClass={'refPath': '/Script/UMG.UserWidget'})
    return unreal.load_asset(result['refPath'])


async def _widgets(call_tool, widget):
    result = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.GetWidgets', widgetBlueprint={'refPath': widget.get_path_name()})
    return result['widgets'] if 'widgets' in result else result


async def _remove_bindings(call_tool, widget):
    bp = {'refPath': widget.get_path_name()}
    for binding in await call_tool('MVVMToolset.MVVMToolset.ListWidgetViewBindings', widgetBlueprint=bp) or []:
        await call_tool('MVVMToolset.MVVMToolset.RemoveWidgetViewBinding', widgetBlueprint=bp, bindingId=binding['bindingId'])


async def _clear_tree(call_tool, widget):
    widgets = await _widgets(call_tool, widget)
    if widgets:
        await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.RemoveWidget', widgetBlueprint={'refPath': widget.get_path_name()},
                        widget={'refPath': widgets[0]['widget']['refPath']})


async def _add(call_tool, widget, widget_class, name, parent=None):
    arguments = {'widgetBlueprint': {'refPath': widget.get_path_name()}, 'widgetClass': {'refPath': widget_class}, 'widgetDisplayName': name}
    if parent:
        arguments['parentWidget'] = {'refPath': parent['widget']['refPath']}
    info = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CreateAndAddWidget', **arguments)
    if info['widgetName'] != name:
        await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.RenameWidget', widgetBlueprint={'refPath': widget.get_path_name()},
                        widget={'refPath': info['widget']['refPath']}, newDisplayName=name)
        info = next(w for w in await _widgets(call_tool, widget)
                    if w['widgetName'] == name)
    return info


def _obj(info, key='widget'):
    return unreal.find_object(None, info[key]['refPath'])


def _fill_both(slot):
    slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_FILL)
    slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_FILL)


def _find_or_create_stamina_fill():
    path = '%s/%s' % (UI_FOLDER, STAMINA_FILL)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.load_asset(path)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(STAMINA_FILL, UI_FOLDER, unreal.MaterialInstanceConstant,
                                                                           unreal.MaterialInstanceConstantFactoryNew())
        if not material:
            raise RuntimeError('could not create ' + path)
    unreal.MaterialEditingLibrary.set_material_instance_parent(material, unreal.load_asset(STAMINA_FILL_SOURCE))
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(material, 'Tint', unreal.LinearColor(*STAMINA_FILL_TINT))
    unreal.MaterialEditingLibrary.update_material_instance(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material, False)
    return material


def _style_progress_bar(bar, fill_resource, fill_tint):
    style = bar.get_editor_property('widget_style')
    background = style.get_editor_property('background_image')
    background.set_editor_property('draw_as', unreal.SlateBrushDrawType.NO_DRAW_TYPE)
    style.set_editor_property('background_image', background)
    fill = style.get_editor_property('fill_image')
    fill.set_editor_property('resource_object', fill_resource)
    fill.set_editor_property('draw_as', unreal.SlateBrushDrawType.IMAGE)
    fill.set_editor_property('tint_color', unreal.SlateColor(specified_color=unreal.LinearColor(*fill_tint)))
    style.set_editor_property('fill_image', fill)
    bar.set_editor_property('widget_style', style)
    bar.set_editor_property('bar_fill_type', unreal.ProgressBarFillType.LEFT_TO_RIGHT)
    bar.set_editor_property('bar_fill_style', unreal.ProgressBarFillStyle.SCALE)
    bar.set_editor_property('fill_color_and_opacity', unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    bar.set_editor_property('percent', 1.0)


def _solid_fill(bar, fill_tint):
    # The default fill brush keeps the engine's fill texture when its resource object is cleared, and that texture gets transparent toward its
    # right end: a small delayed fill is then almost invisible. A new brush has no texture and draws the plain colour, as the mock-up does.
    style = bar.get_editor_property('widget_style')
    fill = unreal.SlateBrush()
    fill.set_editor_property('draw_as', unreal.SlateBrushDrawType.IMAGE)
    fill.set_editor_property('tint_color', unreal.SlateColor(specified_color=unreal.LinearColor(*fill_tint)))
    style.set_editor_property('fill_image', fill)
    bar.set_editor_property('widget_style', style)


def _link(source, target, target_input):
    if not unreal.MaterialEditingLibrary.connect_material_expressions(source, '', target, target_input):
        raise RuntimeError('could not connect %s to %s.%s' % (source.get_name(), target.get_name(), target_input))


def _build_reticle_material():
    mel = unreal.MaterialEditingLibrary
    path = '%s/%s' % (UI_FOLDER, RETICLE_MATERIAL)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.load_asset(path)
        mel.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(RETICLE_MATERIAL, UI_FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        if not material:
            raise RuntimeError('could not create ' + path)
    material.set_editor_property('material_domain', unreal.MaterialDomain.MD_UI)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)

    # MaterialToolset.LayoutExpressions stacks the two tall colour parameters on top of each other, so every node has its own cell here.
    def node(kind, column, row, **properties):
        expression = mel.create_material_expression(material, getattr(unreal, 'MaterialExpression' + kind), column * NODE_COLUMN, row * NODE_ROW)
        for name, value in properties.items():
            expression.set_editor_property(name, value)
        return expression

    def scalar(name, column, row, value):
        return node('ScalarParameter', column, row, parameter_name=name, default_value=value)

    def color(name, column, row, value):
        srgb = unreal.Color(r=value[0], g=value[1], b=value[2], a=255)
        return node('VectorParameter', column, row, parameter_name=name, default_value=unreal.MathLibrary.conv_color_to_linear_color(srgb))

    values = RETICLE_SETTINGS_VALUES
    # Distance from the centre: 0 in the middle, 1 at the halo edge.
    uv = node('TextureCoordinate', -8, 4)
    centre = node('Constant2Vector', -8, 5, r=0.5, g=0.5)
    distance = node('Distance', -7, 4)
    _link(uv, distance, 'A')
    _link(centre, distance, 'B')
    radius = node('Multiply', -6, 4, const_b=2.0)
    _link(distance, radius, 'A')

    core_ratio = scalar('Core Ratio', -6, 1, values['CoreDiameter'] / values['HaloDiameter'])
    softness = scalar('Core Edge Softness', -6, 2, values['CoreEdgeSoftness'])
    # Keeps the wire to the outer edge clear of the two share nodes.
    core_ratio_reroute = node('Reroute', -5, 1)
    _link(core_ratio, core_ratio_reroute, '')
    inner_share = node('OneMinus', -5, 2)
    _link(softness, inner_share, '')
    outer_share = node('Add', -5, 3, const_b=1.0)
    _link(softness, outer_share, 'A')
    inner = node('Multiply', -4, 1)
    _link(core_ratio_reroute, inner, 'A')
    _link(inner_share, inner, 'B')
    outer = node('Multiply', -4, 2)
    _link(core_ratio_reroute, outer, 'A')
    _link(outer_share, outer, 'B')
    outside_core = node('SmoothStep', -3, 4)
    _link(inner, outside_core, 'Min')
    _link(outer, outside_core, 'Max')
    _link(radius, outside_core, 'Value')
    core = node('OneMinus', -2, 4)
    _link(outside_core, core, '')

    to_edge = node('OneMinus', -5, 5)
    _link(radius, to_edge, '')
    halo_width = node('OneMinus', -5, 6)
    _link(core_ratio, halo_width, '')
    fade = node('Divide', -4, 5)
    _link(to_edge, fade, 'A')
    _link(halo_width, fade, 'B')
    fade_clamped = node('Saturate', -3, 5)
    _link(fade, fade_clamped, '')
    halo_opacity = scalar('Halo Opacity', -3, 6, values['HaloOpacity'])
    halo = node('Multiply', -2, 5)
    _link(fade_clamped, halo, 'A')
    _link(halo_opacity, halo, 'B')

    halo_color = color('Halo Color', -2, 0, values['HaloColor'])
    core_color = color('Core Color', -2, 2, values['CoreColor'])
    final_color = node('LinearInterpolate', -1, 0)
    _link(halo_color, final_color, 'A')
    _link(core_color, final_color, 'B')
    _link(core, final_color, 'Alpha')
    final_opacity = node('LinearInterpolate', -1, 4, const_b=1.0)
    _link(halo, final_opacity, 'A')
    _link(core, final_opacity, 'Alpha')
    if not mel.connect_material_property(final_color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('could not connect the reticle color')
    if not mel.connect_material_property(final_opacity, '', unreal.MaterialProperty.MP_OPACITY):
        raise RuntimeError('could not connect the reticle opacity')
    mel.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material, False)
    return material


async def _build_reticle(call_tool, widget, root):
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_LockOnReticle', root)
    image = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_LockOnReticle', size_box)
    diameter = RETICLE_SETTINGS_VALUES['HaloDiameter']

    slot = _obj(size_box, 'slot')
    slot.set_auto_size(True)
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(0.0, 0.0)))
    slot.set_alignment(unreal.Vector2D(0.5, 0.5))
    slot.set_position(unreal.Vector2D(0.0, 0.0))
    size_box_obj = _obj(size_box)
    size_box_obj.set_width_override(diameter)
    size_box_obj.set_height_override(diameter)
    size_box_obj.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    size_box_obj.set_editor_property('pixel_snapping', unreal.WidgetPixelSnapping.DISABLED)
    _fill_both(_obj(image, 'slot'))
    _obj(image).set_editor_property('pixel_snapping', unreal.WidgetPixelSnapping.DISABLED)
    _set_image(_obj(image), '%s/%s' % (UI_FOLDER, RETICLE_MATERIAL), (diameter, diameter))
    return {'SizeBox_LockOnReticle': size_box, 'Image_LockOnReticle': image}


async def _build_tree(call_tool, widget):
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')
    reticle = await _build_reticle(call_tool, widget, root)
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_HealthBar', root)
    overlay = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_HealthBar', size_box)
    frame = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_Frame', overlay)
    fills = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Fills', overlay)
    delayed = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_Delayed', fills)
    hp = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_HP', fills)

    size_box_slot = _obj(size_box, 'slot')
    size_box_slot.set_auto_size(True)
    size_box_slot.set_position(unreal.Vector2D(*BAR_POSITION))
    size_box_slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(0.0, 0.0)))
    size_box_obj = _obj(size_box)
    size_box_obj.set_width_override(500.0)
    size_box_obj.set_height_override(SETTINGS_VALUES['BarHeight'])

    frame_obj = _obj(frame)
    brush = frame_obj.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(FRAME_TEXTURE))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property('margin', unreal.Margin(FRAME_SIDE_MARGIN, 0.0, FRAME_SIDE_MARGIN, 0.0))
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*FRAME_SIZE))
    frame_obj.set_editor_property('brush', brush)
    _fill_both(_obj(frame, 'slot'))

    fills_slot = _obj(fills, 'slot')
    _fill_both(fills_slot)
    fills_slot.set_editor_property('padding', unreal.Margin(*FILL_PADDING))

    _style_progress_bar(_obj(delayed), None, DELAYED_FILL_COLOR)
    _solid_fill(_obj(delayed), DELAYED_FILL_COLOR)
    _fill_both(_obj(delayed, 'slot'))
    _style_progress_bar(_obj(hp), unreal.load_asset(FILL_MATERIAL), (1.0, 1.0, 1.0, 1.0))
    _fill_both(_obj(hp, 'slot'))

    stamina = await _build_stamina_bar(call_tool, widget, root)
    fp = await _build_fp_bar(call_tool, widget, root)
    await _build_square_frame(call_tool, widget, root)
    flask = await _build_equipment_cross(call_tool, widget, root)
    boss = await _build_boss_bar(call_tool, widget, root)
    targets = {'SizeBox_HealthBar': size_box, 'ProgressBar_Delayed': delayed, 'ProgressBar_HP': hp}
    targets.update(stamina)
    targets.update(fp)
    targets.update(flask)
    targets.update(reticle)
    targets.update(boss)
    for info in targets.values():
        if not info['bIsVariable']:
            await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.ToggleWidgetAsVariable', widgetBlueprint={'refPath': widget.get_path_name()},
                            widget={'refPath': info['widget']['refPath']}, bIsVariable=True)
    return targets


async def _build_stamina_bar(call_tool, widget, root):
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_StaminaBar', root)
    overlay = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_StaminaBar', size_box)
    frame = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_StaminaFrame', overlay)
    fills = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_StaminaFills', overlay)
    delayed = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_StaminaDelayed', fills)
    stamina = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_Stamina', fills)

    size_box_slot = _obj(size_box, 'slot')
    size_box_slot.set_auto_size(True)
    size_box_slot.set_position(unreal.Vector2D(*STAMINA_BAR_POSITION))
    size_box_slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(0.0, 0.0)))
    size_box_obj = _obj(size_box)
    size_box_obj.set_width_override(315.0)
    size_box_obj.set_height_override(STAMINA_SETTINGS_VALUES['BarHeight'])

    frame_obj = _obj(frame)
    brush = frame_obj.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(FRAME_TEXTURE))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property('margin', unreal.Margin(FRAME_SIDE_MARGIN, 0.0, FRAME_SIDE_MARGIN, 0.0))
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*FRAME_SIZE))
    frame_obj.set_editor_property('brush', brush)
    _fill_both(_obj(frame, 'slot'))

    fills_slot = _obj(fills, 'slot')
    _fill_both(fills_slot)
    fills_slot.set_editor_property('padding', unreal.Margin(*FILL_PADDING))
    _style_progress_bar(_obj(delayed), None, DELAYED_FILL_COLOR)
    _solid_fill(_obj(delayed), DELAYED_FILL_COLOR)
    _fill_both(_obj(delayed, 'slot'))
    _style_progress_bar(_obj(stamina), _find_or_create_stamina_fill(), (1.0, 1.0, 1.0, 1.0))
    _fill_both(_obj(stamina, 'slot'))
    return {'SizeBox_StaminaBar': size_box, 'ProgressBar_StaminaDelayed': delayed, 'ProgressBar_Stamina': stamina}


async def _build_fp_bar(call_tool, widget, root):
    # Placeholder for the FP gauge (2026-12-11): same structure as the Stamina bar, fixed length, full fill, no ViewModel and no bindings.
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_FPBar', root)
    overlay = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_FPBar', size_box)
    frame = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_FPFrame', overlay)
    fills = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_FPFills', overlay)
    delayed = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_FPDelayed', fills)
    fp = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_FP', fills)

    size_box_slot = _obj(size_box, 'slot')
    size_box_slot.set_auto_size(True)
    size_box_slot.set_position(unreal.Vector2D(*FP_BAR_POSITION))
    size_box_slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(0.0, 0.0)))
    size_box_obj = _obj(size_box)
    size_box_obj.set_width_override(FP_BAR_LENGTH)
    size_box_obj.set_height_override(STAMINA_SETTINGS_VALUES['BarHeight'])

    frame_obj = _obj(frame)
    brush = frame_obj.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(FRAME_TEXTURE))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property('margin', unreal.Margin(FRAME_SIDE_MARGIN, 0.0, FRAME_SIDE_MARGIN, 0.0))
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*FRAME_SIZE))
    frame_obj.set_editor_property('brush', brush)
    _fill_both(_obj(frame, 'slot'))

    fills_slot = _obj(fills, 'slot')
    _fill_both(fills_slot)
    fills_slot.set_editor_property('padding', unreal.Margin(*FILL_PADDING))
    _style_progress_bar(_obj(delayed), None, DELAYED_FILL_COLOR)
    _obj(delayed).set_editor_property('percent', 0.0)
    _fill_both(_obj(delayed, 'slot'))
    _style_progress_bar(_obj(fp), unreal.load_asset(FP_FILL_MATERIAL), (1.0, 1.0, 1.0, 1.0))
    _fill_both(_obj(fp, 'slot'))
    return {'SizeBox_FPBar': size_box, 'ProgressBar_FPDelayed': delayed, 'ProgressBar_FP': fp}


async def _build_boss_bar(call_tool, widget, root):
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_BossBar', root)
    overlay = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_BossBar', size_box)
    frame = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_BossFrame', overlay)
    fills = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_BossFills', overlay)
    delayed = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_BossDelayed', fills)
    boss = await _add(call_tool, widget, '/Script/UMG.ProgressBar', 'ProgressBar_Boss', fills)
    name = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'TextBlock_BossName', root)

    bottom_centre = unreal.Anchors(minimum=unreal.Vector2D(0.5, 1.0), maximum=unreal.Vector2D(0.5, 1.0))
    left = BOSS_BAR_POSITION[0] - 960.0
    size_box_slot = _obj(size_box, 'slot')
    size_box_slot.set_auto_size(True)
    size_box_slot.set_anchors(bottom_centre)
    size_box_slot.set_position(unreal.Vector2D(left, BOSS_BAR_POSITION[1] - 1080.0))
    size_box_obj = _obj(size_box)
    size_box_obj.set_width_override(BOSS_BAR_LENGTH)
    size_box_obj.set_height_override(BOSS_SETTINGS_VALUES['BarHeight'])

    frame_obj = _obj(frame)
    brush = frame_obj.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(BOSS_FRAME_TEXTURE))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property('margin', unreal.Margin(BOSS_FRAME_SIDE_MARGIN, 0.0, BOSS_FRAME_SIDE_MARGIN, 0.0))
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*BOSS_FRAME_SIZE))
    frame_obj.set_editor_property('brush', brush)
    _fill_both(_obj(frame, 'slot'))

    fills_slot = _obj(fills, 'slot')
    _fill_both(fills_slot)
    fills_slot.set_editor_property('padding', unreal.Margin(*BOSS_FILL_PADDING))
    _style_progress_bar(_obj(delayed), None, BOSS_DELAYED_FILL_COLOR)
    _solid_fill(_obj(delayed), BOSS_DELAYED_FILL_COLOR)
    _fill_both(_obj(delayed, 'slot'))
    _style_progress_bar(_obj(boss), unreal.load_asset(BOSS_FILL_MATERIAL), (1.0, 1.0, 1.0, 1.0))
    _fill_both(_obj(boss, 'slot'))

    # The name's lower left corner sits BOSS_NAME_GAP above the bar, where the fill starts.
    name_slot = _obj(name, 'slot')
    name_slot.set_auto_size(True)
    name_slot.set_anchors(bottom_centre)
    name_slot.set_alignment(unreal.Vector2D(0.0, 1.0))
    name_slot.set_position(unreal.Vector2D(left + BOSS_FILL_PADDING[0], BOSS_BAR_POSITION[1] - BOSS_NAME_GAP - 1080.0))
    text = _obj(name)
    font = text.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(FLASK_FONT))
    font.set_editor_property('size', BOSS_NAME_FONT_SIZE)
    text.set_editor_property('font', font)
    colour = unreal.MathLibrary.conv_color_to_linear_color(unreal.Color(r=BOSS_NAME_COLOR[0], g=BOSS_NAME_COLOR[1], b=BOSS_NAME_COLOR[2], a=255))
    text.set_editor_property('color_and_opacity', unreal.SlateColor(specified_color=colour))
    text.set_editor_property('shadow_offset', unreal.Vector2D(*BOSS_NAME_SHADOW_OFFSET))
    text.set_editor_property('shadow_color_and_opacity', unreal.LinearColor(0.0, 0.0, 0.0, 0.8))
    text.set_editor_property('text', unreal.Text('Boss Name'))
    return {'SizeBox_BossBar': size_box, 'ProgressBar_BossDelayed': delayed, 'ProgressBar_Boss': boss, 'TextBlock_BossName': name}


async def _anchor_bottom_left(slot, position, size):
    slot.set_auto_size(False)
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 1.0), maximum=unreal.Vector2D(0.0, 1.0)))
    slot.set_position(unreal.Vector2D(position[0], position[1] - 1080.0))
    slot.set_size(unreal.Vector2D(*size))


def _set_image(obj, texture_path, size):
    brush = obj.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(texture_path))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.IMAGE)
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*size))
    obj.set_editor_property('brush', brush)


async def _build_square_frame(call_tool, widget, root):
    frame = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_SquareFrame', root)
    slot = _obj(frame, 'slot')
    slot.set_auto_size(False)
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(0.0, 0.0)))
    slot.set_position(unreal.Vector2D(*SQUARE_FRAME_POSITION))
    slot.set_size(unreal.Vector2D(*SQUARE_FRAME_SIZE))
    _set_image(_obj(frame), SQUARE_FRAME_TEXTURE, SQUARE_FRAME_SIZE)
    return {}


async def _build_equipment_cross(call_tool, widget, root):
    box_size = (CROSS_TEXTURE_SIZE[0] * CROSS_SCALE, CROSS_TEXTURE_SIZE[1] * CROSS_SCALE)
    rim = CROSS_RIM * CROSS_SCALE
    targets = {}
    for cell, (texture, (box_x, box_y), icon, icon_size) in CROSS_CELLS.items():
        box = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_Box%s' % cell, root)
        await _anchor_bottom_left(_obj(box, 'slot'), (box_x - rim, box_y - rim), box_size)
        _set_image(_obj(box), BATTLE_TEXTURES + texture, box_size)
    for cell, (texture, (box_x, box_y), icon, icon_size) in CROSS_CELLS.items():
        if not icon:
            continue
        centre = (box_x + CROSS_BOX_SIZE[0] * 0.5, box_y + CROSS_BOX_SIZE[1] * 0.5)
        names = [('Image_IconFlask', icon)] if cell == 'Down' else [('Image_Icon%s' % cell, icon)]
        for name, texture_path in names:
            image = await _add(call_tool, widget, '/Script/UMG.Image', name, root)
            await _anchor_bottom_left(_obj(image, 'slot'), (centre[0] - icon_size[0] * 0.5, centre[1] - icon_size[1] * 0.5), icon_size)
            _set_image(_obj(image), texture_path, icon_size)
            if cell == 'Down':
                targets[name] = image
    down = CROSS_CELLS['Down']
    count = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'TextBlock_FlaskCount', root)
    count_position = (down[1][0] + CROSS_BOX_SIZE[0] - FLASK_COUNT_SIZE[0] - FLASK_COUNT_MARGIN[0],
                      down[1][1] + CROSS_BOX_SIZE[1] - FLASK_COUNT_SIZE[1] - FLASK_COUNT_MARGIN[1])
    await _anchor_bottom_left(_obj(count, 'slot'), count_position, FLASK_COUNT_SIZE)
    text = _obj(count)
    font = text.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(FLASK_FONT))
    font.set_editor_property('size', FLASK_FONT_SIZE)
    outline = font.get_editor_property('outline_settings')
    outline.set_editor_property('outline_size', FLASK_FONT_OUTLINE)
    outline.set_editor_property('outline_color', unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
    font.set_editor_property('outline_settings', outline)
    text.set_editor_property('font', font)
    text.set_editor_property('justification', unreal.TextJustify.RIGHT)
    text.set_editor_property('shadow_offset', unreal.Vector2D(*FLASK_SHADOW_OFFSET))
    text.set_editor_property('shadow_color_and_opacity', unreal.LinearColor(0.0, 0.0, 0.0, 0.8))
    text.set_editor_property('text', unreal.Text('4'))
    _obj(count, 'slot')
    targets['TextBlock_FlaskCount'] = count
    return targets


async def _bind(call_tool, widget, targets):
    created = {}
    for view_model_class, bindings in ((VIEW_MODEL_CLASS, BINDINGS), (STAMINA_VIEW_MODEL_CLASS, STAMINA_BINDINGS), (FLASK_VIEW_MODEL_CLASS, FLASK_BINDINGS),
                                      (RETICLE_VIEW_MODEL_CLASS, RETICLE_BINDINGS), (BOSS_VIEW_MODEL_CLASS, BOSS_BINDINGS)):
        created.update(await _bind_view_model(call_tool, widget, targets, view_model_class, bindings))
    return created


async def _bind_view_model(call_tool, widget, targets, view_model_class, bindings):
    bp = {'refPath': widget.get_path_name()}
    view_models = await call_tool('MVVMToolset.MVVMToolset.ListWidgetViewModels', widgetBlueprint=bp)
    if not any(view_model_class in json.dumps(entry) for entry in (view_models or [])):
        await call_tool('MVVMToolset.MVVMToolset.AddViewModelToWidget', widgetBlueprint=bp, viewModelClass={'refPath': view_model_class})
    created = {}
    for source, target, destination, *conversion in bindings:
        guid = await call_tool('MVVMToolset.MVVMToolset.CreateViewBinding', widgetBlueprint=bp, sourceContext={'refPath': view_model_class},
                               sourcePropertyPath=source, destinationContext={'refPath': targets[target]['widget']['refPath']},
                               destinationPropertyPath=destination, conversionName=conversion[0] if conversion else '')
        if not guid or guid.startswith('00000000'):
            raise RuntimeError('could not bind %s to %s.%s' % (source, target, destination))
        created['%s -> %s.%s' % (source, target, destination)] = guid
    return created


async def _import_flask_icons(call_tool):
    # UI textures: UserInterface2D compression, no mips, UI group, as the other HUD icons.
    source = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + FLASK_ICON_SOURCE
    icons = {}
    for fill in FLASK_FILLS:
        name = 'T_UI_Icon_Flask_' + fill
        await call_tool('EditorToolset.TextureToolset.ImportFile', folderPath=UI_FOLDER, assetName=name, sourceFile=source + name + '.png',
                        bReplaceExisting=True)
        texture = unreal.load_asset('%s/%s' % (UI_FOLDER, name))
        texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
        icons[fill] = texture
    return icons


def _find_or_create_hud():
    path = '%s/%s' % (UI_FOLDER, HUD)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.BFHUD)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(HUD, UI_FOLDER, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


async def build_player_hud(call_tool):
    saved = []
    report = {}

    settings = _find_or_create_settings()
    await _set(call_tool, settings.get_path_name(), SETTINGS_VALUES)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(settings, False))
    report[SETTINGS] = {name: settings.get_editor_property(name) for name in
                        ('length_per_point', 'bar_height', 'max_bar_length', 'delayed_hold_seconds', 'delayed_drain_per_second')}

    stamina_settings = _find_or_create_settings(STAMINA_SETTINGS)
    await _set(call_tool, stamina_settings.get_path_name(), STAMINA_SETTINGS_VALUES)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(stamina_settings, False))
    report[STAMINA_SETTINGS] = {name: stamina_settings.get_editor_property(name) for name in
                                ('length_per_point', 'bar_height', 'max_bar_length', 'delayed_hold_seconds', 'delayed_drain_per_second')}

    reticle_material = _build_reticle_material()
    reticle_settings = _find_or_create_settings(RETICLE_SETTINGS, unreal.BFLockOnReticleSettings)
    reticle_values = {name: _color_json(value) if isinstance(value, tuple) else value for name, value in RETICLE_SETTINGS_VALUES.items()}
    await _set(call_tool, reticle_settings.get_path_name(), dict(reticle_values, Material={'refPath': reticle_material.get_path_name()}))
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(reticle_settings, False))
    report[RETICLE_SETTINGS] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': reticle_settings.get_path_name()},
                                                          properties=list(RETICLE_SETTINGS_VALUES) + ['Material']))

    boss_settings = _find_or_create_settings(BOSS_SETTINGS, unreal.BFBossHealthBarSettings)
    await _set(call_tool, boss_settings.get_path_name(), BOSS_SETTINGS_VALUES)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(boss_settings, False))
    report[BOSS_SETTINGS] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': boss_settings.get_path_name()},
                                                       properties=list(BOSS_SETTINGS_VALUES)))

    flask_icons = await _import_flask_icons(call_tool)
    flask_settings = _find_or_create_settings(FLASK_ICON_SETTINGS, unreal.BFFlaskIconSettings)
    await _set(call_tool, flask_settings.get_path_name(), {fill + 'Icon': {'refPath': texture.get_path_name()} for fill, texture in flask_icons.items()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(flask_settings, False))

    widget = await _find_or_create_widget(call_tool)
    targets = await _build_tree(call_tool, widget)
    report['bindings'] = await _bind(call_tool, widget, targets)
    report['compiled'] = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(widget, False))

    hud = _find_or_create_hud()
    hud_cdo = '%s/%s.Default__%s_C' % (UI_FOLDER, HUD, HUD)
    await _set(call_tool, hud_cdo, {'PlayerHUDWidgetClass': {'refPath': '%s/%s.%s_C' % (UI_FOLDER, WIDGET, WIDGET)},
                                    'PlayerHealthBarSettings': {'refPath': settings.get_path_name()},
                                    'PlayerStaminaBarSettings': {'refPath': stamina_settings.get_path_name()},
                                    'FlaskIconSettings': {'refPath': flask_settings.get_path_name()},
                                    'LockOnReticleSettings': {'refPath': reticle_settings.get_path_name()},
                                    'BossHealthBarSettings': {'refPath': boss_settings.get_path_name()}})
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': hud.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(hud, False))

    game_mode_cdo = '%s.Default__BP_GameMode_C' % GAME_MODE
    await _set(call_tool, game_mode_cdo, {'HUDClass': {'refPath': '%s/%s.%s_C' % (UI_FOLDER, HUD, HUD)}})
    game_mode = unreal.load_asset(GAME_MODE)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': game_mode.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(game_mode, False))

    report['widgets'] = [(w['widgetName'], w['widgetClassPath']['refPath']) for w in
                         await _widgets(call_tool, widget)]
    report['view_models'] = await call_tool('MVVMToolset.MVVMToolset.ListWidgetViewModels', widgetBlueprint={'refPath': widget.get_path_name()})
    report['hud'] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': hud_cdo},
                                               properties=['PlayerHUDWidgetClass', 'PlayerHealthBarSettings', 'PlayerStaminaBarSettings', 'FlaskIconSettings',
                                                           'LockOnReticleSettings', 'BossHealthBarSettings']))
    report['game_mode_hud'] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': game_mode_cdo}, properties=['HUDClass']))
    report['saved'] = saved
    return report

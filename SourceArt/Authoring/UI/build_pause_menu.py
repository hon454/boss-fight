# Builds the pause menu and its controls guide (spec Q-007-pause-menu): DA_PauseMenu, WBP_PauseButton and WBP_PauseBackButton with their
# button styles, WBP_KeyGlyph, WBP_KeyText, WBP_ControlsGuideRow, WBP_PauseMenu, WBP_ControlsGuide, and points BP_HUD at them.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built and SourceArt/Authoring/Input/add_pause_input.py has run:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_pause_menu.py', encoding='utf-8').read())
#   result = await build_pause_menu(call_tool)
# build_pause_menu(call_tool, set_hud=False) leaves BP_HUD alone when it already points at these assets.
# The widget trees are made again on every run so a rerun gives the same trees and the same bindings.
# The generic widget helpers come from build_result_screen.py, which defines only constants and functions when it is run.
# BP_HUD lies outside Content/_BossFight/UI/Pause/; this script sets only its three pause properties.
#
# The other pictures come from the Dark Fantasy UI kit, referenced and left unchanged. The layout follows the kit's own widgets on a
# 1920 x 1080 canvas (context/out/pause-kit/kit-widgets.json):
# - The pause menu is the kit's WBP_UI_Menu over the running game: T_UI_Menu_MenuBg darkens the left side, T_UI_Menu_TitleShadow and
#   T_UI_Menu_IconMenu carry the scene title, and the entries are stacked about 70 px apart from y 176 with MI_UI_Menu_ActiveLightPulse
#   under the focused or hovered one. The kit's grey T_UI_Menu_Background stands in for the game, so the menu leaves it out and dims the
#   game with a plain black fill.
# - The controls guide is the kit's WBP_UI_System: T_UI_System_SystemBackground02 over the game, T_UI_System_WindowBase at (247, 145),
#   the page title over T_UI_System_Line, the rows where the kit has its setting rows, and the back button in the kit's square button.
# - Keys are drawn with the input icons cut from sheet A (spec Q-017, SourceArt/Authoring/UI/build_input_icons.py), imported here into
#   Content/_BossFight/UI/Icons/Input/ as UI textures. Gamepad buttons stand on their icons with the Xbox letter written over the blank
#   bases in EB Garamond (A, B, X, Y, LB, RB, LT, RT, L, R, LS, RS); Menu, View, the d-pad (one texture per direction, its arrow white)
#   and the mouse keys are their icons with no letter.
#   Keyboard keys stand on the blank key cap, drawn as a box that stretches with its label. A mouse key the table gives no icon is
#   written as plain text the size of the action names (WBP_KeyText); BFControlsGuideRules::GetGlyph decides which keys those are.
# - All gamepad icons share one scale, the face button 40 px high; the mouse icons are scaled to 40 px high so they stay in the 44 px
#   row (the user's choice C, 2026-12-21).
# - Text is English in the kit's EB Garamond (spec Q-015): Regular, as the kit's menu entries and setting names are, and SemiBold for the
#   pause menu's title, as the kit's WBP_UI_Menu has its menu name.
import json
import os

import unreal

_RESULT_SCRIPT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/UI/build_result_screen.py'
_HELPERS = {}
exec(open(_RESULT_SCRIPT, encoding='utf-8').read(), _HELPERS)
_set = _HELPERS['_set']
_get = _HELPERS['_get']
_add = _HELPERS['_add']
_widgets = _HELPERS['_widgets']
_clear_tree = _HELPERS['_clear_tree']
_remove_bindings = _HELPERS['_remove_bindings']
_bind = _HELPERS['_bind']
_obj = _HELPERS['_obj']
_centre = _HELPERS['_centre']
_fill_both = _HELPERS['_fill_both']
_explicit_navigation = _HELPERS['_explicit_navigation']

PAUSE_FOLDER = '/Game/_BossFight/UI/Pause'
HUD_BLUEPRINT = '/Game/_BossFight/UI/BP_HUD'
SETTINGS = 'DA_PauseMenu'
BUTTON = 'WBP_PauseButton'
BUTTON_STYLE = 'BP_PauseButtonStyle'
BACK_BUTTON = 'WBP_PauseBackButton'
BACK_BUTTON_STYLE = 'BP_PauseBackButtonStyle'
GLYPH = 'WBP_KeyGlyph'
TEXT_KEY = 'WBP_KeyText'
ROW = 'WBP_ControlsGuideRow'
MENU = 'WBP_PauseMenu'
GUIDE = 'WBP_ControlsGuide'
VIEW_MODEL_CLASS = '/Script/BossFight.BFPauseMenuViewModel'
BUTTON_CLASS = '/Script/BossFight.BFTextButton'
GLYPH_CLASS = '/Script/BossFight.BFKeyGlyphWidget'
ROW_CLASS = '/Script/BossFight.BFControlsGuideRowWidget'
MENU_CLASS = '/Script/BossFight.BFPauseMenuWidget'
GUIDE_CLASS = '/Script/BossFight.BFControlsGuideWidget'

TEXTS = {
    'MenuTitle': 'Paused',
    'ContinueLabel': 'Continue',
    'RestartLabel': 'Restart',
    'ControlsLabel': 'Controls',
    'TitleLabel': 'Return to Title',
    'ControlsTitle': 'Controls',
    'ActionHeader': 'Action',
    'KeyboardHeader': 'Keyboard & Mouse',
    'GamepadHeader': 'Gamepad',
    'BackLabel': 'Back',
}
# Designer preview values of the bound texts. They differ from the data asset's, so a test that reads the data asset's value off a running
# widget knows the binding set it.
PREVIEW_TEXT = 'TEXT'
PREVIEW_LABEL = 'BUTTON'

KIT = '/Game/Fab/DarkFantasyUI/'
MENU_BG = KIT + 'Textures/Menu/T_UI_Menu_MenuBg'
MENU_TITLE_SHADOW = KIT + 'Textures/Menu/T_UI_Menu_TitleShadow'
MENU_ICON = KIT + 'Textures/Menu/T_UI_Menu_IconMenu'
MENU_ACTIVE_LIGHT = KIT + 'Materials/SelectionLights/MI_UI_Menu_ActiveLightPulse'
SYSTEM_BACKGROUND = KIT + 'Textures/System/T_UI_System_SystemBackground02'
SYSTEM_WINDOW = KIT + 'Textures/System/T_UI_System_WindowBase'
SYSTEM_LINE = KIT + 'Textures/System/T_UI_System_Line'
SQUARE_BUTTON = KIT + 'Textures/System/T_UI_System_SquareButton'
SQUARE_BUTTON_ACTIVE = KIT + 'Textures/System/T_UI_System_SquareButtonActive'
REGULAR_FONT = KIT + 'Fonts/FF_EBGaramond_Regular_Font'
TITLE_FONT = KIT + 'Fonts/FF_EBGaramond_SemiBold_Font'
TEXT_COLOR = (0xE8, 0xE2, 0xD0)  # sRGB, the result and title menus' colour
HEADER_COLOR = (0xA8, 0xA2, 0x92)  # sRGB, a dimmer shade of the same colour for the column headers
DIM_COLOR = (0.0, 0.0, 0.0, 0.45)  # linear, the black over the game behind the pause menu

# The pause menu, on a 1920 x 1080 screen: (x, y, width, height) from the top left.
MENU_BG_BOX = (0.0, 0.0, 964.0, 0.0)  # full height
MENU_TITLE_SHADOW_BOX = (0.0, 0.0, 792.0, 113.0)
MENU_ICON_BOX = (80.0, 34.0, 32.0, 26.0)
MENU_TITLE_POSITION = (124.0, 47.0)  # left end, vertical centre
MENU_TITLE_FONT_SIZE = 30
MENU_TOP_LEFT = (90.0, 176.0)
MENU_BUTTON_SIZE = (433.0, 53.0)
MENU_BUTTON_GAP = 17.0
MENU_LABEL_INDENT = 117.0
MENU_LABEL_FONT_SIZE = 24

# The controls guide.
GUIDE_WINDOW_BOX = (247.0, 145.0, 1426.0, 790.0)
GUIDE_TITLE_POSITION = (454.0, 254.0)  # left end, vertical centre
GUIDE_TITLE_FONT_SIZE = 28
GUIDE_LINE_BOX = (454.0, 288.0, 979.0, 6.0)
GUIDE_HEADER_TOP = 300.0
GUIDE_ROWS_TOP = 336.0
GUIDE_LEFT = 454.0
GUIDE_COLUMNS = (366.0, 360.0, 253.0)  # action, keyboard and mouse, gamepad
GUIDE_HEADER_FONT_SIZE = 18
GUIDE_ROW_HEIGHT = 44.0
GUIDE_ACTION_FONT_SIZE = 22
# The back button sits inside the window's lower edge, below the last row (spec Q-015 AC3). The window picture is solid from y 65 to 725
# of its 790 px (context/out/back-button/), so its edge is at 145 + 725 = 870; the rows end at 336 + 10 x 44 = 776. The button picture's
# body is y 39 to 86 of its 126 px, 48 px high, so a top of 760 puts the body at 799 to 847, 23 px from the rows and from the edge.
GUIDE_BACK_TOP = 760.0
BACK_BUTTON_SIZE = (309.0, 126.0)  # the kit's square button, its glow included
BACK_LABEL_FONT_SIZE = 22

# The key glyph: a label on a picture. An icon keeps its shape; the key cap stretches with its label, which keeps
# GLYPH_LABEL_PADDING from the cap's sides.
GLYPH_HEIGHT = 40.0  # the face button's height, and the mouse icons' and the key cap's
GLYPH_LABEL_FONT_SIZE = 14  # the kit's own button letters are EB Garamond Regular 14
GLYPH_FONT = REGULAR_FONT
GLYPH_LABEL_PADDING = 13.0
KEY_SPACING = 6.0

ICON_FOLDER = '/Game/_BossFight/UI/Icons/Input'
ICON_SOURCE = 'SourceArt/UI/Icons/Input/'
ICON_NAMES = ['A', 'B', 'X', 'Y', 'Menu', 'LB', 'RB', 'LT', 'RT', 'View', 'LeftStick', 'RightStick', 'LeftStickPress', 'RightStickPress',
              'DPadUp', 'DPadDown', 'DPadLeft', 'DPadRight', 'MouseLeft', 'MouseRight', 'MouseMove', 'MouseWheel', 'KeyCap']
FACE_ICON = 'A'
MOUSE_ICONS = ('MouseLeft', 'MouseRight', 'MouseMove', 'MouseWheel')
KEY_CAP_ICON = 'KeyCap'

# Key name, label, icon, whether the label is written on the icon, the label's offset from the icon's middle in px. Gamepad buttons
# carry Xbox labels. The offsets put the letters where the sheet had them: under the press arrow inside the stick's ring for LS and RS,
# low in the triggers and the bumpers.
KEY_GLYPHS = [
    ('Gamepad_FaceButton_Bottom', 'A', 'A', True, (0.0, 0.0)),
    ('Gamepad_FaceButton_Right', 'B', 'B', True, (0.0, 0.0)),
    ('Gamepad_FaceButton_Left', 'X', 'X', True, (0.0, 0.0)),
    ('Gamepad_FaceButton_Top', 'Y', 'Y', True, (0.0, 0.0)),
    ('Gamepad_LeftShoulder', 'LB', 'LB', True, (0.0, 2.0)),
    ('Gamepad_RightShoulder', 'RB', 'RB', True, (0.0, 2.0)),
    ('Gamepad_LeftTrigger', 'LT', 'LT', True, (0.0, 4.0)),
    ('Gamepad_RightTrigger', 'RT', 'RT', True, (0.0, 4.0)),
    ('Gamepad_LeftThumbstick', 'LS', 'LeftStickPress', True, (0.0, 3.5)),
    ('Gamepad_RightThumbstick', 'RS', 'RightStickPress', True, (0.0, 3.5)),
    ('Gamepad_Left2D', 'L', 'LeftStick', True, (0.0, 0.0)),
    ('Gamepad_Right2D', 'R', 'RightStick', True, (0.0, 0.0)),
    ('Gamepad_Special_Right', 'Menu', 'Menu', False, (0.0, 0.0)),
    ('Gamepad_Special_Left', 'View', 'View', False, (0.0, 0.0)),
    ('Gamepad_DPad_Up', '↑', 'DPadUp', False, (0.0, 0.0)),
    ('Gamepad_DPad_Down', '↓', 'DPadDown', False, (0.0, 0.0)),
    ('Gamepad_DPad_Left', '←', 'DPadLeft', False, (0.0, 0.0)),
    ('Gamepad_DPad_Right', '→', 'DPadRight', False, (0.0, 0.0)),
    ('LeftMouseButton', 'Left Mouse', 'MouseLeft', False, (0.0, 0.0)),
    ('RightMouseButton', 'Right Mouse', 'MouseRight', False, (0.0, 0.0)),
    ('MiddleMouseButton', 'Mouse Wheel', 'MouseWheel', False, (0.0, 0.0)),
    ('Mouse2D', 'Mouse Move', 'MouseMove', False, (0.0, 0.0)),
    ('SpaceBar', 'Space', KEY_CAP_ICON, True, (0.0, 0.0)),
    ('LeftAlt', 'Alt', KEY_CAP_ICON, True, (0.0, 0.0)),
    ('LeftShift', 'Shift', KEY_CAP_ICON, True, (0.0, 0.0)),
    ('LeftControl', 'Ctrl', KEY_CAP_ICON, True, (0.0, 0.0)),
    ('Escape', 'Esc', KEY_CAP_ICON, True, (0.0, 0.0)),
    ('Tab', 'Tab', KEY_CAP_ICON, True, (0.0, 0.0)),
    ('Enter', 'Enter', KEY_CAP_ICON, True, (0.0, 0.0)),
]
# Labels with their own font size: LS and RS, whose letters fit under the press arrow, inside the inner ring, only smaller than the face
# buttons' letters.
LABEL_SIZES = {'Gamepad_LeftThumbstick': 9, 'Gamepad_RightThumbstick': 9}
KEYBOARD_FALLBACK = KEY_CAP_ICON
GAMEPAD_FALLBACK = FACE_ICON

MENU_BINDINGS = [
    ('MenuTitle', 'TextBlock_Title', 'Text', ''),
    ('ContinueLabel', 'ContinueButton', 'SetLabel'),
    ('RestartLabel', 'RestartButton', 'SetLabel'),
    ('ControlsLabel', 'ControlsButton', 'SetLabel'),
    ('TitleLabel', 'TitleButton', 'SetLabel'),
]
GUIDE_BINDINGS = [
    ('ControlsTitle', 'TextBlock_Title', 'Text', ''),
    ('ActionHeader', 'TextBlock_ActionHeader', 'Text', ''),
    ('KeyboardHeader', 'TextBlock_KeyboardHeader', 'Text', ''),
    ('GamepadHeader', 'TextBlock_GamepadHeader', 'Text', ''),
    ('BackLabel', 'BackButton', 'SetLabel'),
]


def _asset_path(name):
    return '%s/%s' % (PAUSE_FOLDER, name)


def _class_ref(name):
    return {'refPath': '%s/%s.%s_C' % (PAUSE_FOLDER, name, name)}


def _object_ref(path):
    return {'refPath': path + '.' + path.rsplit('/', 1)[1]}


def _colour(srgb):
    return unreal.MathLibrary.conv_color_to_linear_color(unreal.Color(r=srgb[0], g=srgb[1], b=srgb[2], a=255))


def _icon_path(name):
    return '%s/T_UI_Input_%s' % (ICON_FOLDER, name)


def _icon_report():
    # The cutting script's report: texture sizes, the visible icon inside each, and the key cap's box margins.
    return json.load(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + ICON_SOURCE + 'input_icons.json',
                          encoding='utf-8'))


def _icon_sizes():
    report = _icon_report()
    sizes = {name: (info['texture_size'], info['visible_box_in_texture']) for name, info in report['icons'].items()}
    # The key cap's corners as fractions of its texture: the padding, its rounding and a pixel more.
    sizes['_key_cap_margin'] = report['key_cap_box']['margin']
    return sizes


def _brush_json(icon, sizes):
    texture, visible = sizes[icon]
    # One scale for every icon, the face button GLYPH_HEIGHT high; the mouse icons and the key cap are GLYPH_HEIGHT high themselves.
    reference = visible if icon in MOUSE_ICONS or icon == KEY_CAP_ICON else sizes[FACE_ICON][1]
    scale = GLYPH_HEIGHT / reference[3]
    brush = {'ResourceObject': _object_ref(_icon_path(icon)), 'ImageSize': {'x': round(texture[0] * scale, 2), 'y': round(texture[1] * scale, 2)}}
    if icon == KEY_CAP_ICON:
        brush['DrawAs'] = 'Box'
        margin = sizes['_key_cap_margin']
        brush['Margin'] = {'Left': margin['left'], 'Top': margin['top'], 'Right': margin['right'], 'Bottom': margin['bottom']}
    else:
        brush['DrawAs'] = 'Image'
    return brush


async def _import_icons(call_tool):
    # UI textures: UserInterface2D compression, no mips, UI group, as the other HUD icons.
    source = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + ICON_SOURCE
    report = {}
    for name in ICON_NAMES:
        asset = 'T_UI_Input_' + name
        await call_tool('EditorToolset.TextureToolset.ImportFile', folderPath=ICON_FOLDER, assetName=asset, sourceFile=source + asset + '.png',
                        bReplaceExisting=True)
        texture = unreal.load_asset(_icon_path(name))
        texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
        unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
        report[name] = [texture.blueprint_get_size_x(), texture.blueprint_get_size_y()]
    return report


def _find_or_create_settings():
    path = _asset_path(SETTINGS)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFPauseMenuSettings)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, PAUSE_FOLDER, unreal.BFPauseMenuSettings, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


async def _build_settings(call_tool):
    settings = _find_or_create_settings()
    values = dict(TEXTS)
    sizes = _icon_sizes()
    values['KeyGlyphs'] = [{'Key': {'KeyName': key}, 'Label': label, 'Brush': _brush_json(icon, sizes), 'bShowLabel': show,
                            'LabelOffset': {'x': offset[0], 'y': offset[1]}, 'LabelSize': LABEL_SIZES.get(key, 0)}
                           for key, label, icon, show, offset in KEY_GLYPHS]
    values['KeyboardKeyBrush'] = _brush_json(KEYBOARD_FALLBACK, sizes)
    values['GamepadKeyBrush'] = _brush_json(GAMEPAD_FALLBACK, sizes)
    await _set(call_tool, settings.get_path_name(), {'KeyGlyphs': []})
    await _set(call_tool, settings.get_path_name(), values)
    unreal.EditorAssetLibrary.save_loaded_asset(settings, False)
    glyphs = settings.get_editor_property('key_glyphs')
    return settings, {
        'texts': await _get(call_tool, settings.get_path_name(), list(TEXTS)),
        'glyphs': [(str(g.get_editor_property('key').get_editor_property('key_name')), str(g.get_editor_property('label')),
                    g.get_editor_property('brush').get_editor_property('resource_object').get_name()
                    if g.get_editor_property('brush').get_editor_property('resource_object') else None) for g in glyphs],
    }


def _find_or_create_blueprint(name, parent_class):
    path = _asset_path(name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent_class)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PAUSE_FOLDER, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


async def _compile(call_tool, blueprint):
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})


async def _find_or_create_widget(call_tool, name, parent_class):
    path = _asset_path(name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    result = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint', folderPath=PAUSE_FOLDER, assetName=name,
                             parentClass={'refPath': parent_class})
    return unreal.load_asset(result['refPath'])


async def _compile_widget(call_tool, widget):
    return await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})


def _set_font(text_obj, size, font_path):
    # Each EB Garamond font of the kit has one typeface, so the typeface name stays empty.
    font = text_obj.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(font_path))
    font.set_editor_property('typeface_font_name', '')
    font.set_editor_property('size', size)
    text_obj.set_editor_property('font', font)


def _style_text(text_obj, text, size, colour=TEXT_COLOR, font_path=REGULAR_FONT):
    text_obj.set_editor_property('text', unreal.Text(text))
    _set_font(text_obj, size, font_path)
    text_obj.set_editor_property('color_and_opacity', unreal.SlateColor(specified_color=_colour(colour)))
    text_obj.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)


def _place(slot, box, alignment=(0.0, 0.0), auto_size=False, centred=False):
    # Positions are on a 1920 x 1080 screen. A centred widget is anchored to the middle of the screen, so it stays together on other
    # aspect ratios; the others are anchored to the top left.
    anchor = 0.5 if centred else 0.0
    x, y = (box[0] - 960.0, box[1] - 540.0) if centred else (box[0], box[1])
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(anchor, anchor), maximum=unreal.Vector2D(anchor, anchor)))
    slot.set_alignment(unreal.Vector2D(*alignment))
    slot.set_offsets(unreal.Margin(x, y, box[2] if len(box) > 2 else 0.0, box[3] if len(box) > 3 else 0.0))
    slot.set_auto_size(auto_size)


def _fill_screen(slot):
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(1.0, 1.0)))
    slot.set_offsets(unreal.Margin(0.0, 0.0, 0.0, 0.0))


def _image(image_info, texture=None, colour=None):
    image = _obj(image_info)
    brush = image.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(texture) if texture else None)
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.IMAGE)
    image.set_editor_property('brush', brush)
    if colour:
        image.set_editor_property('color_and_opacity', unreal.LinearColor(*colour))
    image.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    return image


async def _build_button_style(call_tool, name, normal, active):
    blueprint = _find_or_create_blueprint(name, unreal.CommonButtonStyle)
    await _compile(call_tool, blueprint)
    cdo = '%s.Default__%s_C' % (_asset_path(name), name)
    await _set(call_tool, cdo, {'NormalBase': normal, 'NormalHovered': active, 'NormalPressed': active, 'SelectedBase': active,
                                'SelectedHovered': active, 'SelectedPressed': active, 'Disabled': normal})
    await _compile(call_tool, blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return blueprint


async def _build_button(call_tool, name, style_name, size, font_size, left_indent):
    widget = await _find_or_create_widget(call_tool, name, BUTTON_CLASS)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Root')
    label = await _add(call_tool, widget, '/Script/CommonUI.CommonTextBlock', 'Label', root)
    slot = _obj(label, 'slot')
    if left_indent is None:
        _centre(slot)
    else:
        slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_LEFT)
        slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
        slot.set_editor_property('padding', unreal.Margin(left_indent, 0.0, 0.0, 0.0))
    _style_text(_obj(label), PREVIEW_LABEL, font_size)
    await _compile_widget(call_tool, widget)
    cdo = '%s.Default__%s_C' % (_asset_path(name), name)
    await _set(call_tool, cdo, {'Style': _class_ref(style_name), 'MinWidth': int(size[0]), 'MinHeight': int(size[1])})
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['Style', 'MinWidth', 'MinHeight'])}


async def _build_glyph(call_tool):
    # The overlay takes the picture's size: an icon is drawn at its own size, a key cap grows with its label. BFKeyGlyphWidget sets the
    # picture's alignment and the label's padding from the brush.
    widget = await _find_or_create_widget(call_tool, GLYPH, GLYPH_CLASS)
    await _clear_tree(call_tool, widget)
    overlay = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Root')
    background = await _add(call_tool, widget, '/Script/UMG.Image', 'Background', overlay)
    _fill_both(_obj(background, 'slot'))
    _image(background, _icon_path(KEY_CAP_ICON))
    label = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'Label', overlay)
    _centre(_obj(label, 'slot'))
    _style_text(_obj(label), 'K', GLYPH_LABEL_FONT_SIZE, font_path=GLYPH_FONT)
    _obj(label).set_editor_property('justification', unreal.TextJustify.CENTER)
    await _compile_widget(call_tool, widget)
    cdo = '%s.Default__%s_C' % (_asset_path(GLYPH), GLYPH)
    await _set(call_tool, cdo, {'BoxLabelPadding': {'Left': GLYPH_LABEL_PADDING, 'Top': 0.0, 'Right': GLYPH_LABEL_PADDING, 'Bottom': 0.0}})
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['BoxLabelPadding'])}


async def _build_text_key(call_tool):
    # A key written as plain text: the label alone, in the font, size and colour of the action names, as high as a glyph.
    widget = await _find_or_create_widget(call_tool, TEXT_KEY, GLYPH_CLASS)
    await _clear_tree(call_tool, widget)
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_Root')
    _obj(size_box).set_height_override(GLYPH_HEIGHT)
    label = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'Label', size_box)
    label_slot = _obj(label, 'slot')
    label_slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_LEFT)
    label_slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
    _style_text(_obj(label), 'Key', GUIDE_ACTION_FONT_SIZE)
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'compiled': compiled}


async def _build_row(call_tool, glyph):
    widget = await _find_or_create_widget(call_tool, ROW, ROW_CLASS)
    await _clear_tree(call_tool, widget)
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_Root')
    _obj(size_box).set_height_override(GUIDE_ROW_HEIGHT)
    row = await _add(call_tool, widget, '/Script/UMG.HorizontalBox', 'HorizontalBox_Row', size_box)
    columns = []
    for name, width in zip(('Action', 'Keyboard', 'Gamepad'), GUIDE_COLUMNS):
        column = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_' + name, row)
        _obj(column).set_width_override(width)
        _obj(column, 'slot').set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
        columns.append(column)
    action = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'ActionText', columns[0])
    _style_text(_obj(action), PREVIEW_TEXT, GUIDE_ACTION_FONT_SIZE)
    for name, column in (('KeyboardKeys', columns[1]), ('GamepadKeys', columns[2])):
        await _add(call_tool, widget, '/Script/UMG.HorizontalBox', name, column)
    await _compile_widget(call_tool, widget)
    cdo = '%s.Default__%s_C' % (_asset_path(ROW), ROW)
    await _set(call_tool, cdo, {'GlyphClass': _class_ref(GLYPH), 'TextKeyClass': _class_ref(TEXT_KEY), 'KeySpacing': KEY_SPACING})
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['GlyphClass', 'TextKeyClass', 'KeySpacing'])}


async def _build_menu(call_tool):
    widget = await _find_or_create_widget(call_tool, MENU, MENU_CLASS)
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')

    dim = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_Dim', root)
    _image(dim, None, DIM_COLOR)
    _fill_screen(_obj(dim, 'slot'))
    menu_bg = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_MenuBg', root)
    _image(menu_bg, MENU_BG)
    menu_bg_slot = _obj(menu_bg, 'slot')
    menu_bg_slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(0.0, 1.0)))
    menu_bg_slot.set_offsets(unreal.Margin(*MENU_BG_BOX))
    for name, texture, box in (('Image_TitleShadow', MENU_TITLE_SHADOW, MENU_TITLE_SHADOW_BOX), ('Image_Icon', MENU_ICON, MENU_ICON_BOX)):
        info = await _add(call_tool, widget, '/Script/UMG.Image', name, root)
        _image(info, texture)
        _place(_obj(info, 'slot'), box)

    title = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'TextBlock_Title', root)
    _place(_obj(title, 'slot'), MENU_TITLE_POSITION, alignment=(0.0, 0.5), auto_size=True)
    _style_text(_obj(title), PREVIEW_TEXT, MENU_TITLE_FONT_SIZE, font_path=TITLE_FONT)

    box = await _add(call_tool, widget, '/Script/UMG.VerticalBox', 'VerticalBox_Menu', root)
    _place(_obj(box, 'slot'), MENU_TOP_LEFT, auto_size=True)
    button_class = '%s.%s_C' % (_asset_path(BUTTON), BUTTON)
    names = ('ContinueButton', 'RestartButton', 'ControlsButton', 'TitleButton')
    buttons = {}
    for index, name in enumerate(names):
        info = await _add(call_tool, widget, button_class, name, box)
        _obj(info, 'slot').set_editor_property('padding', unreal.Margin(0.0, MENU_BUTTON_GAP if index else 0.0, 0.0, 0.0))
        buttons[name] = info
    for index, name in enumerate(names):
        targets = {}
        if index > 0:
            targets['up'] = names[index - 1]
        if index < len(names) - 1:
            targets['down'] = names[index + 1]
        _explicit_navigation(_obj(buttons[name]), targets)

    bindings = await _bind(call_tool, widget, dict(buttons, TextBlock_Title=title), VIEW_MODEL_CLASS, MENU_BINDINGS)
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'bindings': bindings, 'compiled': compiled}


async def _build_guide(call_tool):
    widget = await _find_or_create_widget(call_tool, GUIDE, GUIDE_CLASS)
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')

    background = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_Background', root)
    _image(background, SYSTEM_BACKGROUND)
    _fill_screen(_obj(background, 'slot'))
    for name, texture, box in (('Image_Window', SYSTEM_WINDOW, GUIDE_WINDOW_BOX), ('Image_Line', SYSTEM_LINE, GUIDE_LINE_BOX)):
        info = await _add(call_tool, widget, '/Script/UMG.Image', name, root)
        _image(info, texture)
        _place(_obj(info, 'slot'), box, centred=True)

    texts = {}
    title = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'TextBlock_Title', root)
    _place(_obj(title, 'slot'), GUIDE_TITLE_POSITION, alignment=(0.0, 0.5), auto_size=True, centred=True)
    _style_text(_obj(title), PREVIEW_TEXT, GUIDE_TITLE_FONT_SIZE)
    texts['TextBlock_Title'] = title
    left = GUIDE_LEFT
    for name, width in zip(('TextBlock_ActionHeader', 'TextBlock_KeyboardHeader', 'TextBlock_GamepadHeader'), GUIDE_COLUMNS):
        header = await _add(call_tool, widget, '/Script/UMG.TextBlock', name, root)
        _place(_obj(header, 'slot'), (left, GUIDE_HEADER_TOP), auto_size=True, centred=True)
        _style_text(_obj(header), PREVIEW_TEXT, GUIDE_HEADER_FONT_SIZE, HEADER_COLOR)
        texts[name] = header
        left += width

    rows = await _add(call_tool, widget, '/Script/UMG.VerticalBox', 'RowsBox', root)
    _place(_obj(rows, 'slot'), (GUIDE_LEFT, GUIDE_ROWS_TOP), auto_size=True, centred=True)

    back = await _add(call_tool, widget, '%s.%s_C' % (_asset_path(BACK_BUTTON), BACK_BUTTON), 'BackButton', root)
    _place(_obj(back, 'slot'), (960.0, GUIDE_BACK_TOP), alignment=(0.5, 0.0), auto_size=True, centred=True)

    bindings = await _bind(call_tool, widget, dict(texts, BackButton=back), VIEW_MODEL_CLASS, GUIDE_BINDINGS)
    await _compile_widget(call_tool, widget)
    cdo = '%s.Default__%s_C' % (_asset_path(GUIDE), GUIDE)
    await _set(call_tool, cdo, {'RowClass': _class_ref(ROW)})
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'bindings': bindings, 'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['RowClass'])}


async def build_pause_menu(call_tool, set_hud=True):
    report = {}
    report['icons'] = await _import_icons(call_tool)
    settings, report['settings'] = await _build_settings(call_tool)
    none = {'DrawAs': 'NoDrawType'}
    light = {'ResourceObject': _object_ref(MENU_ACTIVE_LIGHT), 'DrawAs': 'Image', 'ImageSize': {'x': MENU_BUTTON_SIZE[0], 'y': MENU_BUTTON_SIZE[1]}}
    await _build_button_style(call_tool, BUTTON_STYLE, none, light)
    square = {'ResourceObject': _object_ref(SQUARE_BUTTON), 'DrawAs': 'Image', 'ImageSize': {'x': BACK_BUTTON_SIZE[0], 'y': BACK_BUTTON_SIZE[1]}}
    square_active = dict(square, ResourceObject=_object_ref(SQUARE_BUTTON_ACTIVE))
    await _build_button_style(call_tool, BACK_BUTTON_STYLE, square, square_active)
    _, report['button'] = await _build_button(call_tool, BUTTON, BUTTON_STYLE, MENU_BUTTON_SIZE, MENU_LABEL_FONT_SIZE, MENU_LABEL_INDENT)
    _, report['back_button'] = await _build_button(call_tool, BACK_BUTTON, BACK_BUTTON_STYLE, BACK_BUTTON_SIZE, BACK_LABEL_FONT_SIZE, None)
    glyph, report['glyph'] = await _build_glyph(call_tool)
    text_key, report['text_key'] = await _build_text_key(call_tool)
    row, report['row'] = await _build_row(call_tool, glyph)
    menu, report['menu'] = await _build_menu(call_tool)
    guide, report['guide'] = await _build_guide(call_tool)
    for name, widget in (('menu', menu), ('guide', guide), ('row', row), ('glyph', glyph), ('text_key', text_key)):
        report[name + '_widgets'] = [(w['widgetName'], w['widgetClassPath']['refPath']) for w in await _widgets(call_tool, widget)]

    hud = unreal.load_asset(HUD_BLUEPRINT)
    hud_cdo = '%s.Default__BP_HUD_C' % HUD_BLUEPRINT
    if set_hud:
        await _set(call_tool, hud_cdo, {'PauseMenuClass': _class_ref(MENU), 'ControlsGuideClass': _class_ref(GUIDE),
                                        'PauseSettings': {'refPath': settings.get_path_name()}})
        await _compile(call_tool, hud)
        unreal.EditorAssetLibrary.save_loaded_asset(hud, False)
    report['hud'] = await _get(call_tool, hud_cdo, ['PauseMenuClass', 'ControlsGuideClass', 'PauseSettings', 'ResultMenuClass', 'PlayerHUDWidgetClass'])

    out = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_pause_menu/'
    os.makedirs(out, exist_ok=True)
    open(out + 'report.json', 'w', encoding='utf-8').write(json.dumps(report, indent=1, ensure_ascii=False, default=str))
    return report

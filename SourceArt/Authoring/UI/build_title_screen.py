# Builds the title screen (spec Q-006-title-screen-and-default-map): DA_TitleScreen, WBP_TitleButton with its button style, WBP_TitleScreen,
# BP_TitleHUD, BP_TitleGameMode and the Title map that uses that game mode.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_title_screen.py', encoding='utf-8').read())
#   result = await build_title_screen(call_tool)
# build_title_screen(call_tool, set_map=False) leaves BP_TitleGameMode and the Title map alone when they already exist.
# The widget trees are made again on every run so a rerun gives the same trees and the same bindings. The map is made once; a rerun only
# sets its game mode again.
# The generic widget helpers come from build_result_screen.py, which defines only constants and functions when it is run.
# Pictures come only from the Dark Fantasy UI kit (user 2026-12-19), referenced and left unchanged. The layout follows the kit's own
# WBP_UI_Title, measured on its 3840 x 2160 canvas and halved for a 1920 x 1080 screen (context/out/build_title_screen/kit-wbp-ui-title.json):
# - T_UI_Title_Background fills the screen. T_UI_Title_LightCopy lights the top, T_UI_Title_Smoke and T_UI_Title_Light lie along the bottom.
# - The name sits above T_UI_Title_Line in EB Garamond SemiBold, as the kit's logo does. The line is lower than the kit's, under the descenders.
# - The buttons are stacked in the middle of the lower half. The focused or hovered one shows MI_UI_Title_ActiveLightPulse, the kit's glow
#   under the chosen title entry. The labels are English in the kit's EB Garamond Regular, the font of the kit's own title entries
#   (spec Q-015).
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

TITLE_FOLDER = '/Game/_BossFight/UI/Title'
MAP_FOLDER = '/Game/_BossFight/Maps/Title'
MAP = MAP_FOLDER + '/Title'
FIGHT_MAP = '/Game/_BossFight/Maps/Arena.Arena'
SETTINGS = 'DA_TitleScreen'
BUTTON = 'WBP_TitleButton'
BUTTON_STYLE = 'BP_TitleButtonStyle'
SCREEN = 'WBP_TitleScreen'
HUD = 'BP_TitleHUD'
GAME_MODE = 'BP_TitleGameMode'
VIEW_MODEL_CLASS = '/Script/BossFight.BFTitleScreenViewModel'
BUTTON_CLASS = '/Script/BossFight.BFTextButton'
SCREEN_CLASS = '/Script/BossFight.BFTitleScreenWidget'
HUD_CLASS = unreal.BFTitleHUD
GAME_MODE_CLASS = unreal.BFTitleGameMode

GAME_NAME = 'BossFight'
START_LABEL = 'Start'
QUIT_LABEL = 'Quit'
# Designer preview values of the bound texts. They differ from the data asset's, so a test that reads the data asset's value off a running
# widget knows the binding set it.
PREVIEW_NAME = 'GAME NAME'
PREVIEW_LABEL = 'BUTTON'

KIT = '/Game/Fab/DarkFantasyUI/'
BACKGROUND = KIT + 'Textures/Title/T_UI_Title_Background'
TOP_LIGHT = KIT + 'Textures/Title/T_UI_Title_LightCopy'
SMOKE = KIT + 'Textures/Title/T_UI_Title_Smoke'
BOTTOM_LIGHT = KIT + 'Textures/Title/T_UI_Title_Light'
LINE = KIT + 'Textures/Title/T_UI_Title_Line'
ACTIVE_LIGHT = KIT + 'Materials/SelectionLights/MI_UI_Title_ActiveLightPulse'
NAME_FONT = KIT + 'Fonts/FF_EBGaramond_SemiBold_Font'
LABEL_FONT = KIT + 'Fonts/FF_EBGaramond_Regular_Font'

# Positions and sizes on a 1920 x 1080 screen: (x offset from the anchor, y offset from the anchor, width, height). x is from the centre.
TOP_LIGHT_BOX = (0.0, 160.0, 1730.0, 381.0)
SMOKE_BOX = (0.0, 0.0, 1881.0, 156.0)  # anchored to the bottom edge
BOTTOM_LIGHT_BOX = (0.0, 0.0, 1699.0, 155.0)  # anchored to the bottom edge
NAME_CENTRE_Y = 250.0
NAME_FONT_SIZE = 120
NAME_SHADOW = (3.0, 3.0)
LINE_BOX = (0.0, 395.0, 1540.0, 5.0)  # below the descenders of the name
MENU_TOP = 682.0
BUTTON_SIZE = (760.0, 52.0)
BUTTON_GAP = 8.0
LABEL_FONT_SIZE = 28
TEXT_COLOR = (0xE8, 0xE2, 0xD0)  # sRGB, the boss name's and the result button's colour

SCREEN_BINDINGS = [
    ('GameName', 'TextBlock_GameName', 'Text', ''),
    ('StartLabel', 'StartButton', 'SetLabel'),
    ('QuitLabel', 'QuitButton', 'SetLabel'),
]


def _asset_path(folder, name):
    return '%s/%s' % (folder, name)


def _class_ref(folder, name):
    return {'refPath': '%s/%s.%s_C' % (folder, name, name)}


def _colour(srgb):
    return unreal.MathLibrary.conv_color_to_linear_color(unreal.Color(r=srgb[0], g=srgb[1], b=srgb[2], a=255))


def _find_or_create_settings():
    path = _asset_path(TITLE_FOLDER, SETTINGS)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFTitleSettings)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, TITLE_FOLDER, unreal.BFTitleSettings, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


async def _build_settings(call_tool):
    settings = _find_or_create_settings()
    await _set(call_tool, settings.get_path_name(), {'GameName': GAME_NAME, 'StartLabel': START_LABEL, 'QuitLabel': QUIT_LABEL, 'FightMap': FIGHT_MAP})
    unreal.EditorAssetLibrary.save_loaded_asset(settings, False)
    return settings, await _get(call_tool, settings.get_path_name(), ['GameName', 'StartLabel', 'QuitLabel', 'FightMap'])


def _find_or_create_blueprint(folder, name, parent_class):
    path = _asset_path(folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent_class)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


async def _compile(call_tool, blueprint):
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})


async def _find_or_create_widget(call_tool, name, parent_class):
    path = _asset_path(TITLE_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    result = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint', folderPath=TITLE_FOLDER, assetName=name,
                             parentClass={'refPath': parent_class})
    return unreal.load_asset(result['refPath'])


async def _compile_widget(call_tool, widget):
    return await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})


async def _build_button_style(call_tool):
    blueprint = _find_or_create_blueprint(TITLE_FOLDER, BUTTON_STYLE, unreal.CommonButtonStyle)
    await _compile(call_tool, blueprint)
    cdo = '%s.Default__%s_C' % (_asset_path(TITLE_FOLDER, BUTTON_STYLE), BUTTON_STYLE)
    none = {'DrawAs': 'NoDrawType'}
    active = {'ResourceObject': {'refPath': ACTIVE_LIGHT + '.' + ACTIVE_LIGHT.rsplit('/', 1)[1]}, 'DrawAs': 'Image',
              'ImageSize': {'x': BUTTON_SIZE[0], 'y': BUTTON_SIZE[1]}}
    await _set(call_tool, cdo, {'NormalBase': none, 'NormalHovered': active, 'NormalPressed': active, 'SelectedBase': active,
                                'SelectedHovered': active, 'SelectedPressed': active, 'Disabled': none})
    await _compile(call_tool, blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return blueprint


def _set_font(text_obj, font_path, size):
    font = text_obj.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(font_path))
    font.set_editor_property('size', size)
    text_obj.set_editor_property('font', font)


async def _build_button(call_tool, style):
    widget = await _find_or_create_widget(call_tool, BUTTON, BUTTON_CLASS)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Root')
    label = await _add(call_tool, widget, '/Script/CommonUI.CommonTextBlock', 'Label', root)
    _centre(_obj(label, 'slot'))
    label_obj = _obj(label)
    label_obj.set_editor_property('justification', unreal.TextJustify.CENTER)
    label_obj.set_editor_property('text', unreal.Text(PREVIEW_LABEL))
    _set_font(label_obj, LABEL_FONT, LABEL_FONT_SIZE)
    label_obj.set_editor_property('color_and_opacity', unreal.SlateColor(specified_color=_colour(TEXT_COLOR)))
    await _compile_widget(call_tool, widget)
    cdo = '%s.Default__%s_C' % (_asset_path(TITLE_FOLDER, BUTTON), BUTTON)
    await _set(call_tool, cdo, {'Style': _class_ref(TITLE_FOLDER, BUTTON_STYLE), 'MinWidth': int(BUTTON_SIZE[0]), 'MinHeight': int(BUTTON_SIZE[1])})
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['Style', 'MinWidth', 'MinHeight'])}


def _place(slot, anchor, alignment, box):
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(*anchor), maximum=unreal.Vector2D(*anchor)))
    slot.set_alignment(unreal.Vector2D(*alignment))
    slot.set_offsets(unreal.Margin(box[0], box[1], box[2], box[3]))


def _image(image_info, texture):
    image = _obj(image_info)
    brush = image.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(texture))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.IMAGE)
    image.set_editor_property('brush', brush)
    image.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    return image


async def _build_screen(call_tool, button):
    widget = await _find_or_create_widget(call_tool, SCREEN, SCREEN_CLASS)
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')

    background = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_Background', root)
    _image(background, BACKGROUND)
    slot = _obj(background, 'slot')
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(1.0, 1.0)))
    slot.set_offsets(unreal.Margin(0.0, 0.0, 0.0, 0.0))
    for name, texture, anchor, alignment, box in (('Image_TopLight', TOP_LIGHT, (0.5, 0.0), (0.5, 0.0), TOP_LIGHT_BOX),
                                                  ('Image_Smoke', SMOKE, (0.5, 1.0), (0.5, 1.0), SMOKE_BOX),
                                                  ('Image_BottomLight', BOTTOM_LIGHT, (0.5, 1.0), (0.5, 1.0), BOTTOM_LIGHT_BOX),
                                                  ('Image_Line', LINE, (0.5, 0.0), (0.5, 0.0), LINE_BOX)):
        info = await _add(call_tool, widget, '/Script/UMG.Image', name, root)
        _image(info, texture)
        _place(_obj(info, 'slot'), anchor, alignment, box)

    name = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'TextBlock_GameName', root)
    name_slot = _obj(name, 'slot')
    _place(name_slot, (0.5, 0.0), (0.5, 0.5), (0.0, NAME_CENTRE_Y, 0.0, 0.0))
    name_slot.set_auto_size(True)
    name_obj = _obj(name)
    name_obj.set_editor_property('justification', unreal.TextJustify.CENTER)
    name_obj.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    name_obj.set_editor_property('text', unreal.Text(PREVIEW_NAME))
    _set_font(name_obj, NAME_FONT, NAME_FONT_SIZE)
    name_obj.set_editor_property('color_and_opacity', unreal.SlateColor(specified_color=_colour(TEXT_COLOR)))
    name_obj.set_editor_property('shadow_offset', unreal.Vector2D(*NAME_SHADOW))
    name_obj.set_editor_property('shadow_color_and_opacity', unreal.LinearColor(0.0, 0.0, 0.0, 0.75))

    menu = await _add(call_tool, widget, '/Script/UMG.VerticalBox', 'VerticalBox_Menu', root)
    menu_slot = _obj(menu, 'slot')
    _place(menu_slot, (0.5, 0.0), (0.5, 0.0), (0.0, MENU_TOP, 0.0, 0.0))
    menu_slot.set_auto_size(True)
    button_class = '%s.%s_C' % (_asset_path(TITLE_FOLDER, BUTTON), BUTTON)
    buttons = {}
    for index, button_name in enumerate(('StartButton', 'QuitButton')):
        info = await _add(call_tool, widget, button_class, button_name, menu)
        button_slot = _obj(info, 'slot')
        button_slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_CENTER)
        button_slot.set_editor_property('padding', unreal.Margin(0.0, BUTTON_GAP if index else 0.0, 0.0, 0.0))
        buttons[button_name] = info

    _explicit_navigation(_obj(buttons['StartButton']), {'down': 'QuitButton'})
    _explicit_navigation(_obj(buttons['QuitButton']), {'up': 'StartButton'})
    bindings = await _bind(call_tool, widget, dict(buttons, TextBlock_GameName=name), VIEW_MODEL_CLASS, SCREEN_BINDINGS)
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'bindings': bindings, 'compiled': compiled}


async def _build_hud(call_tool, settings):
    blueprint = _find_or_create_blueprint(TITLE_FOLDER, HUD, HUD_CLASS)
    await _compile(call_tool, blueprint)
    cdo = '%s.Default__%s_C' % (_asset_path(TITLE_FOLDER, HUD), HUD)
    await _set(call_tool, cdo, {'TitleScreenClass': _class_ref(TITLE_FOLDER, SCREEN), 'TitleSettings': {'refPath': settings.get_path_name()}})
    await _compile(call_tool, blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return blueprint, await _get(call_tool, cdo, ['TitleScreenClass', 'TitleSettings'])


async def _build_game_mode(call_tool):
    blueprint = _find_or_create_blueprint(MAP_FOLDER, GAME_MODE, GAME_MODE_CLASS)
    await _compile(call_tool, blueprint)
    cdo = '%s.Default__%s_C' % (_asset_path(MAP_FOLDER, GAME_MODE), GAME_MODE)
    await _set(call_tool, cdo, {'HUDClass': _class_ref(TITLE_FOLDER, HUD)})
    await _compile(call_tool, blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return blueprint, await _get(call_tool, cdo, ['HUDClass', 'DefaultPawnClass', 'SpectatorClass', 'PlayerControllerClass'])


def _build_map(game_mode):
    level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP):
        if not level_editor.load_level(MAP):
            raise RuntimeError('could not open ' + MAP)
        created = False
    else:
        if not level_editor.new_level(MAP, False):
            raise RuntimeError('could not create ' + MAP)
        created = True
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world_settings = world.get_world_settings()
    world_settings.set_editor_property('default_game_mode', game_mode.generated_class())
    if not level_editor.save_current_level():
        raise RuntimeError('could not save ' + MAP)
    actors = [a.get_class().get_name() for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()]
    return {'created': created, 'world': world.get_path_name(), 'game_mode': world_settings.get_editor_property('default_game_mode').get_path_name(),
            'actors': actors}


async def build_title_screen(call_tool, set_map=True):
    report = {}
    settings, report['settings'] = await _build_settings(call_tool)
    style = await _build_button_style(call_tool)
    button, report['button'] = await _build_button(call_tool, style)
    screen, report['screen'] = await _build_screen(call_tool, button)
    report['screen_widgets'] = [(w['widgetName'], w['widgetClassPath']['refPath']) for w in await _widgets(call_tool, screen)]
    hud, report['hud'] = await _build_hud(call_tool, settings)
    if set_map:
        game_mode, report['game_mode'] = await _build_game_mode(call_tool)
        report['map'] = _build_map(game_mode)
    out = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_title_screen/'
    os.makedirs(out, exist_ok=True)
    open(out + 'report.json', 'w', encoding='utf-8').write(json.dumps(report, indent=1, ensure_ascii=False, default=str))
    return report

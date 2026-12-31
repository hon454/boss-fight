# Builds the title screen (Q-006): DA_TitleScreen, WBP_TitleButton with its button style, WBP_TitleScreen,
# BP_TitleHUD, BP_TitleGameMode and the Title map that uses that game mode.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_title_screen.py', encoding='utf-8').read())
#   result = await build_title_screen(call_tool)
# build_title_screen(call_tool, set_map=False) leaves BP_TitleGameMode and the Title map alone when they already exist.
# build_title_screen(call_tool, layout=(0.90, 0.45, 18)) builds with another logo width, logo centre and label size than the constants below,
# for the layout candidates of Q-019.
# The widget trees are made again on every run so a rerun gives the same trees and the same bindings. The map is made once; a rerun only
# sets its game mode again.
# The generic widget helpers come from build_result_screen.py, which defines only constants and functions when it is run.
# The screen is plain black with the logo and the menu (user 2026-12-21, Q-016):
# - A black image fills the screen. The Title map draws nothing behind it. The kit's background picture and its lights, smoke and line are gone.
# - The logo T_UI_Title_Logo stands where the name was. It is a generated picture (ElevenLabs, user 2026-12-21), imported from
#   the generated sources (shared_sources.py) on every run.
# - The logo is wide and a little above the middle, and the menu stands close under it in small, tight lines (Q-019).
# - The focused button shows MI_UI_Title_ActiveLightPulse, the kit's glow under the chosen title entry, a band that spreads
#   sideways. Its label turns from a dim to a bright colour through the button style's text styles.
#   The labels are English in the kit's EB Garamond Regular, the font of the kit's own title entries (Q-015).
# capture_title(call_tool, out_dir, name, size) starts PIE in a floating window of that size and saves the screen with its UI to a PNG.
import base64
import importlib
import json
import os
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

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
NORMAL_TEXT_STYLE = 'BP_TitleTextStyle_Normal'
FOCUS_TEXT_STYLE = 'BP_TitleTextStyle_Focus'
SCREEN = 'WBP_TitleScreen'
HUD = 'BP_TitleHUD'
GAME_MODE = 'BP_TitleGameMode'
VIEW_MODEL_CLASS = '/Script/BossFight.BFTitleScreenViewModel'
BUTTON_CLASS = '/Script/BossFight.BFTextButton'
SCREEN_CLASS = '/Script/BossFight.BFTitleScreenWidget'
HUD_CLASS = unreal.BFTitleHUD
GAME_MODE_CLASS = unreal.BFTitleGameMode

# The game's name stays in the data asset for the title HUD's log line. The screen shows the logo instead (Q-016).
GAME_NAME = 'BossFight'
START_LABEL = 'Start'
QUIT_LABEL = 'Quit'
# Q-104: the title clears from black, and Start closes it as long as the fight closes on the way back.
OPENING_FADE_SECONDS = 0.6
CLOSING_FADE_SECONDS = _HELPERS['CLOSING_FADE_SECONDS']
# Designer preview value of the bound labels. It differs from the data asset's, so a test that reads the data asset's value off a running
# widget knows the binding set it.
PREVIEW_LABEL = 'BUTTON'

KIT = '/Game/_ThirdParty/DarkFantasyUI/'
ACTIVE_LIGHT = KIT + 'Materials/SelectionLights/MI_UI_Title_ActiveLightPulse'
LABEL_FONT = KIT + 'Fonts/FF_EBGaramond_Regular_Font'

# Positions and sizes on a 1920 x 1080 screen: (x offset from the anchor, y offset from the anchor, width, height). x is from the centre.
SCREEN_SIZE = (1920.0, 1080.0)
BACKGROUND_COLOR = (0.0, 0.0, 0.0, 1.0)  # linear, plain black
LOGO = 'T_UI_Title_Logo'
LOGO_SOURCE = 'TitleLogo/T_UI_Title_Logo.png'
# The logo's width as a fraction of the screen's width and its centre as a fraction of the screen's height. Its height follows the picture's
# aspect: 1632 x 229.5 on a 1920 x 1080 screen. The picture is 2560 x 360, made from the 2x upscale of the generated logo (user 2026-12-21,
# Q-019), so it is drawn smaller than its pixels up to a 2560 x 1440 screen (0.85 times there).
LOGO_WIDTH_FRACTION = 0.85
LOGO_CENTRE_FRACTION = 0.43
# From the logo picture's bottom edge to the menu's top. The picture's lowest sixth is glow and margin under the letters.
MENU_GAP = 90.0
# A button is the focus band's size. The band keeps nearly the kit picture's long shape (2026 x 103) so it spreads sideways.
BUTTON_SIZE = (720.0, 40.0)
BUTTON_GAP = 4.0
LABEL_FONT_SIZE = 20
NORMAL_TEXT_COLOR = (0x9A, 0x95, 0x88)  # sRGB, a dim stone grey
FOCUS_TEXT_COLOR = (0xFF, 0xF8, 0xE6)  # sRGB, a warm white

SCREEN_BINDINGS = [
    ('StartLabel', 'StartButton', 'SetLabel'),
    ('QuitLabel', 'QuitButton', 'SetLabel'),
]
CAPTURE_WARMUP_SECONDS = 3.0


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
    values = {'GameName': GAME_NAME, 'StartLabel': START_LABEL, 'QuitLabel': QUIT_LABEL, 'FightMap': FIGHT_MAP,
              'OpeningFadeSeconds': OPENING_FADE_SECONDS, 'ClosingFadeSeconds': CLOSING_FADE_SECONDS}
    await _set(call_tool, settings.get_path_name(), values)
    unreal.EditorAssetLibrary.save_loaded_asset(settings, False)
    return settings, await _get(call_tool, settings.get_path_name(), list(values))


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


async def _build_text_style(call_tool, name, font_size, srgb):
    blueprint = _find_or_create_blueprint(TITLE_FOLDER, name, unreal.CommonTextStyle)
    await _compile(call_tool, blueprint)
    cdo = unreal.get_default_object(blueprint.generated_class())
    font = cdo.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(LABEL_FONT))
    font.set_editor_property('size', font_size)
    cdo.set_editor_property('font', font)
    cdo.set_editor_property('color', _colour(srgb))
    await _compile(call_tool, blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return blueprint


async def _build_button_style(call_tool, font_size):
    # A dim label on nothing; the focused or pressed one is bright on the kit's glow. A hovered button looks as it does without the mouse:
    # the mouse gives the focus to the button it moves onto, and only the button with the focus is highlighted (Q-022).
    await _build_text_style(call_tool, NORMAL_TEXT_STYLE, font_size, NORMAL_TEXT_COLOR)
    await _build_text_style(call_tool, FOCUS_TEXT_STYLE, font_size, FOCUS_TEXT_COLOR)
    blueprint = _find_or_create_blueprint(TITLE_FOLDER, BUTTON_STYLE, unreal.CommonButtonStyle)
    await _compile(call_tool, blueprint)
    cdo = '%s.Default__%s_C' % (_asset_path(TITLE_FOLDER, BUTTON_STYLE), BUTTON_STYLE)
    # The whole brush: a brush set by its draw type alone keeps the picture it had.
    none = {'ResourceObject': None, 'DrawAs': 'NoDrawType', 'ImageSize': {'x': 32, 'y': 32}}
    active = {'ResourceObject': {'refPath': ACTIVE_LIGHT + '.' + ACTIVE_LIGHT.rsplit('/', 1)[1]}, 'DrawAs': 'Image',
              'ImageSize': {'x': BUTTON_SIZE[0], 'y': BUTTON_SIZE[1]}}
    normal_text = _class_ref(TITLE_FOLDER, NORMAL_TEXT_STYLE)
    focus_text = _class_ref(TITLE_FOLDER, FOCUS_TEXT_STYLE)
    await _set(call_tool, cdo, {'NormalBase': none, 'NormalHovered': none, 'NormalPressed': active, 'SelectedBase': active,
                                'SelectedHovered': active, 'SelectedPressed': active, 'Disabled': none,
                                'NormalTextStyle': normal_text, 'NormalHoveredTextStyle': normal_text, 'SelectedTextStyle': focus_text,
                                'SelectedHoveredTextStyle': focus_text, 'DisabledTextStyle': normal_text})
    await _compile(call_tool, blueprint)
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return blueprint, await _get(call_tool, cdo, ['NormalTextStyle', 'NormalHoveredTextStyle', 'SelectedTextStyle', 'SelectedHoveredTextStyle',
                                                  'DisabledTextStyle'])


def _set_font(text_obj, font_path, size):
    font = text_obj.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(font_path))
    font.set_editor_property('size', size)
    text_obj.set_editor_property('font', font)


async def _build_button(call_tool, style, font_size):
    widget = await _find_or_create_widget(call_tool, BUTTON, BUTTON_CLASS)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Root')
    label = await _add(call_tool, widget, '/Script/CommonUI.CommonTextBlock', 'Label', root)
    _centre(_obj(label, 'slot'))
    label_obj = _obj(label)
    label_obj.set_editor_property('justification', unreal.TextJustify.CENTER)
    label_obj.set_editor_property('text', unreal.Text(PREVIEW_LABEL))
    # The designer's look of an unfocused label. At run time the button gives the label its style's text style.
    _set_font(label_obj, LABEL_FONT, font_size)
    label_obj.set_editor_property('color_and_opacity', unreal.SlateColor(specified_color=_colour(NORMAL_TEXT_COLOR)))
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


def _image(image_info, texture, size):
    image = _obj(image_info)
    brush = image.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(texture))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.IMAGE)
    brush.set_editor_property('image_size', unreal.Vector2D(*size))
    image.set_editor_property('brush', brush)
    image.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    return image


async def _import_logo(call_tool):
    # A UI texture: UserInterface2D compression, no mips, UI group, as the HUD icons.
    source = shared_sources.generated([LOGO_SOURCE])[0]
    await call_tool('EditorToolset.TextureToolset.ImportFile', folderPath=TITLE_FOLDER, assetName=LOGO, sourceFile=source, bReplaceExisting=True)
    texture = unreal.load_asset(_asset_path(TITLE_FOLDER, LOGO))
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    return texture, {'path': texture.get_path_name(), 'size': (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()),
                     'compression': str(texture.get_editor_property('compression_settings')),
                     'mips': str(texture.get_editor_property('mip_gen_settings')), 'group': str(texture.get_editor_property('lod_group'))}


async def _build_screen(call_tool, button, logo, logo_width_fraction, logo_centre_fraction):
    widget = await _find_or_create_widget(call_tool, SCREEN, SCREEN_CLASS)
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')

    # A plain black image without a picture fills the screen.
    background = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_Black', root)
    background_obj = _obj(background)
    background_obj.set_editor_property('color_and_opacity', unreal.LinearColor(*BACKGROUND_COLOR))
    background_obj.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    slot = _obj(background, 'slot')
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(1.0, 1.0)))
    slot.set_offsets(unreal.Margin(0.0, 0.0, 0.0, 0.0))

    logo_width = SCREEN_SIZE[0] * logo_width_fraction
    logo_size = (logo_width, logo_width * logo.blueprint_get_size_y() / logo.blueprint_get_size_x())
    logo_centre_y = SCREEN_SIZE[1] * logo_centre_fraction
    logo_info = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_Logo', root)
    _image(logo_info, logo.get_path_name(), logo_size)
    _place(_obj(logo_info, 'slot'), (0.5, 0.0), (0.5, 0.5), (0.0, logo_centre_y, logo_size[0], logo_size[1]))

    menu_top = logo_centre_y + logo_size[1] / 2.0 + MENU_GAP
    menu = await _add(call_tool, widget, '/Script/UMG.VerticalBox', 'VerticalBox_Menu', root)
    menu_slot = _obj(menu, 'slot')
    _place(menu_slot, (0.5, 0.0), (0.5, 0.0), (0.0, menu_top, 0.0, 0.0))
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
    bindings = await _bind(call_tool, widget, buttons, VIEW_MODEL_CLASS, SCREEN_BINDINGS)
    compiled = await _compile_widget(call_tool, widget)
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'bindings': bindings, 'compiled': compiled, 'logo_size': logo_size, 'logo_centre_y': logo_centre_y, 'menu_top': menu_top}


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


async def _pie_world(call_tool):
    worlds = await call_tool('SceneCaptureToolset.SceneCaptureToolset.ListWorlds')
    for entry in worlds.get('worlds', []) if isinstance(worlds, dict) else worlds:
        if entry.get('worldType') == 'PIE':
            return entry['world']
    return None


def _focus_start():
    # The editor leaves a floating PIE window behind its own, and CommonUI gives the title screen's start button the focus only when the PIE
    # viewport is in the focus path (2026-12-21: not selected after a 3 s warmup). The game's window is in front, so the shot gives the start
    # button the focus as the game does. Returns whether it is selected, which draws the focus band and the bright label.
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    screens = unreal.WidgetLibrary.get_all_widgets_of_class(world, unreal.BFTitleScreenWidget, False)
    for screen in screens:
        screen.get_editor_property('StartButton').set_focus()
    return bool(screens) and all(screen.get_editor_property('StartButton').get_selected() for screen in screens)


async def capture_title(call_tool, out_dir, name, size=(1600, 900)):
    # Starts PIE on the Title map in a floating window of the given size, focuses the start button and saves the screen with its UI to
    # <out_dir>/<name>.png. The floating window's viewport can differ from the window size by its frame; a shot of the wrong size is taken
    # again once with the window corrected by the difference. The editor's play settings are put back afterwards.
    await call_tool('EditorToolset.LevelToolset.LoadLevel', levelPath=MAP, unsavedChangesPolicy='Fail')
    settings = unreal.get_default_object(unreal.LevelEditorPlaySettings)
    before = {p: settings.get_editor_property(p) for p in ('new_window_width', 'new_window_height', 'center_new_window')}
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, name + '.png')
    window = list(size)
    try:
        for _ in range(2):
            settings.set_editor_property('new_window_width', window[0])
            settings.set_editor_property('new_window_height', window[1])
            settings.set_editor_property('center_new_window', True)
            await call_tool('EditorToolset.EditorAppToolset.StartPIE', options={'playMode': 'PlayMode_InEditorFloating', 'warmupSeconds': CAPTURE_WARMUP_SECONDS})
            try:
                world = await _pie_world(call_tool)
                if not world:
                    raise RuntimeError('no PIE world')
                start_selected = _focus_start()
                shot = await call_tool('SceneCaptureToolset.SceneCaptureToolset.CaptureGameViewport', world=world, maxResolution=max(size) + 64)
            finally:
                await call_tool('EditorToolset.EditorAppToolset.StopPIE')
            if (shot['width'], shot['height']) == tuple(size):
                break
            window = [window[0] + size[0] - shot['width'], window[1] + size[1] - shot['height']]
        open(path, 'wb').write(base64.b64decode(shot['image']['data']))
    finally:
        for key, value in before.items():
            settings.set_editor_property(key, value)
    return {'path': path, 'width': shot['width'], 'height': shot['height'], 'window': window, 'start_selected': start_selected,
            'warnings': shot.get('warnings')}


async def build_title_screen(call_tool, set_map=True, layout=None):
    shared_sources.generated([LOGO_SOURCE])
    # layout: (logo width fraction, logo centre fraction, label font size). None builds with the constants above.
    logo_width_fraction, logo_centre_fraction, font_size = layout or (LOGO_WIDTH_FRACTION, LOGO_CENTRE_FRACTION, LABEL_FONT_SIZE)
    report = {'layout': (logo_width_fraction, logo_centre_fraction, font_size)}
    settings, report['settings'] = await _build_settings(call_tool)
    style, report['button_style'] = await _build_button_style(call_tool, font_size)
    button, report['button'] = await _build_button(call_tool, style, font_size)
    logo, report['logo'] = await _import_logo(call_tool)
    screen, report['screen'] = await _build_screen(call_tool, button, logo, logo_width_fraction, logo_centre_fraction)
    report['screen_widgets'] = [(w['widgetName'], w['widgetClassPath']['refPath']) for w in await _widgets(call_tool, screen)]
    hud, report['hud'] = await _build_hud(call_tool, settings)
    if set_map:
        game_mode, report['game_mode'] = await _build_game_mode(call_tool)
        report['map'] = _build_map(game_mode)
    out = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_title_screen/'
    os.makedirs(out, exist_ok=True)
    open(out + 'report.json', 'w', encoding='utf-8').write(json.dumps(report, indent=1, ensure_ascii=False, default=str))
    return report

# Builds the result screens (Q-005): DA_ResultScreen, WBP_ResultBanner, WBP_ResultButton with its button style,
# WBP_ResultMenu, and points BP_HUD at them. The menu's title button and its map are Q-006's. The menu's blackout and its prompt band
# low on the screen are Q-021's.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_result_screen.py', encoding='utf-8').read())
#   result = await build_result_screen(call_tool)
# build_result_screen(call_tool, set_hud=False) leaves BP_HUD alone when it already points at these assets.
# To make only the banners' sounds and the data asset: result = await build_result_sounds(call_tool)
# To try a candidate in PIE without saving it: result = await apply_candidate(call_tool, 'B', save=False)
# To shoot the result menu after a victory in a floating PIE window (Arena map, bf.Cheat.KillBoss):
#   result = await capture_result_menu(call_tool, out_dir, 'name', size=(1920, 1080), prompt='What will you do?')
# The prompt is set on the data asset for the shot without saving it, and the saved value is put back afterwards.
# The widget trees are made again on every run so a rerun gives the same trees and the same bindings.
# Pictures come only from the Dark Fantasy UI kit (user 2026-12-19), referenced and left unchanged:
# - The band is T_UI_Elements_Shadow, a black strip whose edges fade. Its alpha peaks at 0.5, so the band draws it twice: the band's
#   colour alpha a gives an opacity of 1 - (1 - a / 2)^2, at most 0.75. It is a Box brush with side margins only, so the faded ends keep
#   their width across the screen while the top and bottom fades scale with the band height.
# - The button is T_UI_System_SquareButton, with T_UI_System_SquareButtonActive when focused. It is drawn as a box whose corners
#   keep their size, so the button is wider than the picture and its frame stays thin.
# - The result menu's prompt band (Q-021) is T_UI_System_ActiveLight, a white strip at an alpha of 38/255 whose ends fade, tinted warm
#   grey, between two T_UI_System_Line lines whose ends fade. T_UI_Elements_Shadow is black and does not show on the black screen.
#   The blackout behind it is a plain black image.
# - The banner text is the kit's EB Garamond Bold. The menu labels are the kit's EB Garamond Regular, as the kit's own menus are; screen text
#   is English (Q-015, docs/game-rules.md "UI").
# The banners' sounds (Q-024) are the files the user picked on 2026-12-21, unchanged.
# BP_HUD lies outside Content/_BossFight/UI/Result/; this script sets only its three result properties.
#
# The banner values are candidates, and the user picked one of them (RECOMMENDED).
# The death banner had to end within about 6 s of the death: until Q-025 (2026-12-21) the player stood up on its own then. Since then
# the result menu follows it, as it follows the victory banner.
import asyncio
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

RESULT_FOLDER = '/Game/_BossFight/UI/Result'
HUD_BLUEPRINT = '/Game/_BossFight/UI/BP_HUD'
SETTINGS = 'DA_ResultScreen'
BANNER = 'WBP_ResultBanner'
BUTTON = 'WBP_ResultButton'
BUTTON_STYLE = 'BP_ResultButtonStyle'
MENU = 'WBP_ResultMenu'
BANNER_VIEW_MODEL_CLASS = '/Script/BossFight.BFResultBannerViewModel'
MENU_VIEW_MODEL_CLASS = '/Script/BossFight.BFResultMenuViewModel'
BUTTON_CLASS = '/Script/BossFight.BFTextButton'
MENU_CLASS = '/Script/BossFight.BFResultMenuWidget'

KIT = '/Game/_ThirdParty/DarkFantasyUI/'
BAND_TEXTURE = KIT + 'Textures/Elements/T_UI_Elements_Shadow'
BAND_TEXTURE_SIZE = (508.0, 46.0)
# Where the alpha of the band texture reaches its peak, as shares of its width: the left end fades over 80 px, the right end over 190 px.
BAND_SIDE_MARGINS = (80.0 / 508.0, 190.0 / 508.0)
BUTTON_TEXTURE = KIT + 'Textures/System/T_UI_System_SquareButton'
BUTTON_ACTIVE_TEXTURE = KIT + 'Textures/System/T_UI_System_SquareButtonActive'
BUTTON_TEXTURE_SIZE = (309.0, 126.0)
BANNER_FONT = KIT + 'Fonts/FF_EBGaramond_Bold_Font'
LABEL_FONT = KIT + 'Fonts/FF_EBGaramond_Regular_Font'
LABEL_FONT_SIZE = 17
LABEL_COLOR = (0xE8, 0xE2, 0xD0)  # sRGB, the boss name's colour
# The prompt band (Q-021), as shares of the screen: left and top, right and bottom.
PROMPT_BAND_ANCHORS = ((0.24, 0.73), (0.76, 0.85))
BAND_FILL_TEXTURE = KIT + 'Textures/System/T_UI_System_ActiveLight'
# The fill's alpha reaches its peak 160 px in from each end and 22 px in from the top and the bottom of the 953x67 picture. Slate draws a box
# brush's margins at the texture's own pixel size (ElementBatcher.cpp, AddBoxElement), so the ends fade over about 160 units on a 1080 high
# screen, and the top and bottom over about 22.
BAND_FILL_TEXTURE_SIZE = (953.0, 67.0)
BAND_FILL_MARGINS = (160.0 / 953.0, 22.0 / 67.0, 160.0 / 953.0, 22.0 / 67.0)
BAND_FILL_COLOR = (160, 150, 128, 1.0)  # sRGB with an alpha
BAND_LINE_TEXTURE = KIT + 'Textures/System/T_UI_System_Line'
# The line fades over about 100 px at each end of its 979 px.
BAND_LINE_TEXTURE_SIZE = (979.0, 6.0)
BAND_LINE_MARGINS = (100.0 / 979.0, 0.0, 100.0 / 979.0, 0.0)
BAND_LINE_COLOR = (110, 103, 85, 1.0)  # sRGB with an alpha
BLACKOUT_COLOR = (0.0, 0.0, 0.0, 1.0)
# The button picture's frame: the shadow around it is 48 px on the left, 33 px on the right and 40 px above and below.
BUTTON_SHADOW = (48.0, 40.0, 33.0, 40.0)
# The button's box margins, as shares of the picture: everything outside the middle columns and rows keeps its size. The frame lies 40 px
# in from the top and the bottom of the 126 px picture, inside the top and bottom 50 px, so the 26 middle rows shrink to 20 when the button
# is BUTTON_HEIGHT high and the frame stands 40 units high.
BUTTON_BOX_MARGINS = (0.25, 50.0 / 126.0, 0.25, 50.0 / 126.0)
BUTTON_HEIGHT = 120
# The button frames are about 305 units wide.
BUTTON_WIDTH = 386
# The prompt and the button labels. At 26 pt the capitals stood about 25 px high and filled the frame (user, 2026-12-21: the letters looked
# pressed into the frame).
PROMPT_FONT_SIZE = 17
# Between the prompt's line and the button frames.
PROMPT_GAP = 11.0
# The prompt and the buttons sit this much above the band's middle (as the column's bottom padding, which the band's centring takes in
# whole), so the baseline is at about 832 and the frames at 851-891 on a 1080 high screen.
PROMPT_COLUMN_RAISE = 3.0

DEATH_TEXT = 'YOU DIED'
VICTORY_TEXT = 'VICTORY ACHIEVED'
RETRY_LABEL = 'Restart'
TITLE_LABEL = 'Return to Title'
TITLE_MAP = '/Game/_BossFight/Maps/Title/Title.Title'
ARENA_MAP = '/Game/_BossFight/Maps/Arena'
CAPTURE_WARMUP_SECONDS = 3.0
# Between the two button frames, 135 units on a 1080 high screen; the shadows of the two pictures take part of it.
MENU_BUTTON_GAP = 135.0 - BUTTON_SHADOW[2] - BUTTON_SHADOW[0]
# Designer preview values of the bound properties. They differ from every data asset value, so a test that reads the data asset's value
# off a running widget knows the binding set it.
PREVIEW_TEXT = 'RESULT TEXT'
PREVIEW_FONT_SIZE = 24
PREVIEW_BAND_HEIGHT = 64.0
PREVIEW_LABEL = 'BUTTON'
PREVIEW_PROMPT = 'PROMPT PREVIEW'
MENU_DELAY_SECONDS = 0.5
# Q-021: the blackout after the victory banner, then the band's fade-in. Start values.
BLACKOUT_SECONDS = 1.0
PROMPT_FADE_IN_SECONDS = 0.4
# Q-075: the first start and every retry open on black, which holds and then clears. The fade is the recommended one of 0.4, 0.6, 1.0.
OPENING_BLACK_SECONDS = 0.1
OPENING_FADE_SECONDS = 0.6
# Q-104: the screen closes to black over this before another map opens, from the fight and from the title. The candidates were 0.6 and 1.0.
CLOSING_FADE_SECONDS = 0.6
# Q-021: the prompt's candidates for the user's choice; the first is the start value.
PROMPT_CANDIDATES = ['Choose where to go', 'What will you do?', 'The Dragon is slain. Choose your path']
PROMPT_TEXT = PROMPT_CANDIDATES[0]

SOUND_FOLDER = '/Game/_BossFight/UI/Audio'
# Under the generated sources (shared_sources.py).
SOUND_SOURCE_FOLDER = 'ResultSounds/'
BANNER_SOUNDS = {'DeathBanner': 'SW_UI_Result_Death', 'VictoryBanner': 'SW_UI_Result_Victory'}
# Starting values, to be judged in the playtest.
SOUND_VOLUMES = {'DeathBanner': 0.5, 'VictoryBanner': 0.5}
SOUND_FADE_OUT_SECONDS = 0.5
# The whole wave loads with the HUD, so the first play starts as promptly as the later ones (build_menu_sounds.py has the measurement).
SOUND_LOADING = unreal.SoundWaveLoadingBehavior.FORCE_INLINE

# Colours are sRGB with an alpha. Times are seconds. The band height is a share of the screen height; the font size is in points on a 1080 high screen.
CANDIDATES = {
    # A: the death delay is short enough for the banner to end inside the dissolve.
    'A': {
        'DeathBanner': {'FontSize': 60, 'TextColor': (140, 18, 24, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.1, 'BandColor': (0, 0, 0, 1.0),
                        'BandHeight': 0.16, 'DelaySeconds': 1.5, 'FadeInSeconds': 1.0, 'HoldSeconds': 1.2, 'FadeOutSeconds': 0.8},
        'VictoryBanner': {'FontSize': 60, 'TextColor': (216, 193, 90, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.05, 'BandColor': (0, 0, 0, 1.0),
                          'BandHeight': 0.16, 'DelaySeconds': 2.0, 'FadeInSeconds': 0.3, 'HoldSeconds': 2.0, 'FadeOutSeconds': 0.4},
    },
    # B: larger and longer: the text comes sooner and stays longer, the band is taller. Its victory waits until the dragon lies on the
    # ground (user 2026-12-22, Q-029): the body is down 6.2 s after the killing blow (measured 2026-12-22 on AM_Dragon_Death), and at
    # 1.0 s the band covered the dragon while it still stood. BossFight.Dragon.AI.DeathFallsBeforeVictoryBanner compares the two.
    'B': {
        'DeathBanner': {'FontSize': 72, 'TextColor': (160, 20, 24, 1.0), 'TextStartScale': 0.95, 'TextEndScale': 1.1, 'BandColor': (0, 0, 0, 1.0),
                        'BandHeight': 0.19, 'DelaySeconds': 1.0, 'FadeInSeconds': 1.2, 'HoldSeconds': 1.8, 'FadeOutSeconds': 1.0},
        'VictoryBanner': {'FontSize': 72, 'TextColor': (230, 200, 100, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.08, 'BandColor': (0, 0, 0, 1.0),
                          'BandHeight': 0.19, 'DelaySeconds': 6.5, 'FadeInSeconds': 0.5, 'HoldSeconds': 3.0, 'FadeOutSeconds': 0.6},
    },
    # C: smaller and quicker, with a lighter band.
    'C': {
        'DeathBanner': {'FontSize': 52, 'TextColor': (120, 16, 24, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.05, 'BandColor': (0, 0, 0, 0.8),
                        'BandHeight': 0.15, 'DelaySeconds': 2.0, 'FadeInSeconds': 0.6, 'HoldSeconds': 1.0, 'FadeOutSeconds': 0.6},
        'VictoryBanner': {'FontSize': 52, 'TextColor': (205, 180, 85, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.0, 'BandColor': (0, 0, 0, 0.8),
                          'BandHeight': 0.15, 'DelaySeconds': 2.5, 'FadeInSeconds': 0.3, 'HoldSeconds': 1.6, 'FadeOutSeconds': 0.3},
    },
}
# The user chose B on 2026-12-21 (needs-human questionnaire, Q-015).
RECOMMENDED = 'B'

BANNER_BINDINGS = [
    ('Text', 'TextBlock_Result', 'Text', ''),
    ('Font', 'TextBlock_Result', 'Font'),
    ('TextColor', 'TextBlock_Result', 'ColorAndOpacity'),
    ('TextScale', 'TextBlock_Result', 'SetRenderScale'),
    ('BandColor', 'Image_Band', 'ColorAndOpacity'),
    ('BandColor', 'Image_BandInner', 'ColorAndOpacity'),
    ('BandHeight', 'SizeBox_Band', 'HeightOverride'),
    ('Opacity', 'SizeBox_Band', 'RenderOpacity'),
    ('bVisible', 'SizeBox_Band', 'Visibility', 'Conv_BoolToSlateVisibility'),
]
MENU_BINDINGS = [
    ('RetryLabel', 'RetryButton', 'SetLabel'),
    ('TitleLabel', 'TitleButton', 'SetLabel'),
    ('PromptText', 'PromptTextBlock', 'Text'),
    ('BlackoutOpacity', 'BlackoutImage', 'RenderOpacity'),
    ('PromptOpacity', 'PromptBand', 'RenderOpacity'),
]


def _linear(srgb_alpha):
    def channel(value):
        c = value / 255.0
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    r, g, b, a = srgb_alpha
    return {'r': channel(r), 'g': channel(g), 'b': channel(b), 'a': a}


async def _set(call_tool, path, values):
    result = await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))
    if result is False or (isinstance(result, dict) and result.get('returnValue') is False):
        raise RuntimeError('could not set %s on %s' % (list(values), path))


async def _get(call_tool, path, properties):
    return json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': path}, properties=properties))


def _asset_path(name):
    return '%s/%s' % (RESULT_FOLDER, name)


def _find_or_create_settings():
    path = _asset_path(SETTINGS)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFResultSettings)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, RESULT_FOLDER, unreal.BFResultSettings, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _banner_values(prefix, text, values):
    return {
        prefix + '.Text': text,
        prefix + '.Font.FontObject': {'refPath': BANNER_FONT + '.' + BANNER_FONT.rsplit('/', 1)[1]},
        prefix + '.Font.Size': values['FontSize'],
        prefix + '.TextColor': _linear(values['TextColor']),
        prefix + '.TextStartScale': values['TextStartScale'],
        prefix + '.TextEndScale': values['TextEndScale'],
        prefix + '.BandColor': _linear(values['BandColor']),
        prefix + '.BandHeight': values['BandHeight'],
        prefix + '.DelaySeconds': values['DelaySeconds'],
        prefix + '.FadeInSeconds': values['FadeInSeconds'],
        prefix + '.HoldSeconds': values['HoldSeconds'],
        prefix + '.FadeOutSeconds': values['FadeOutSeconds'],
    }


async def _import_sounds(call_tool):
    sources = shared_sources.generated([SOUND_SOURCE_FOLDER + name + '.wav' for name in BANNER_SOUNDS.values()])
    for name, source in zip(BANNER_SOUNDS.values(), sources):
        await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=SOUND_FOLDER, assetName=name, sourceFile=source, bReplaceExisting=True, bSave=False)
        wave = unreal.load_asset(SOUND_FOLDER + '/' + name)
        wave.set_editor_property('loading_behavior', SOUND_LOADING)
        if not unreal.EditorLoadingAndSavingUtils.save_packages([wave.get_outermost()], False):
            raise RuntimeError('could not save ' + name)


async def build_result_sounds(call_tool):
    await _import_sounds(call_tool)
    return await apply_candidate(call_tool, RECOMMENDED)


def _sound_values():
    values = {'SoundFadeOutSeconds': SOUND_FADE_OUT_SECONDS}
    for banner, name in BANNER_SOUNDS.items():
        values[banner + '.Sound'] = {'refPath': '%s/%s.%s' % (SOUND_FOLDER, name, name)}
        values[banner + '.SoundVolume'] = SOUND_VOLUMES[banner]
    return values


async def apply_candidate(call_tool, name, save=True):
    settings = _find_or_create_settings()
    candidate = CANDIDATES[name]
    values = {'MenuDelaySeconds': MENU_DELAY_SECONDS, 'BlackoutSeconds': BLACKOUT_SECONDS, 'PromptFadeInSeconds': PROMPT_FADE_IN_SECONDS,
              'PromptText': PROMPT_TEXT, 'RetryLabel': RETRY_LABEL, 'TitleLabel': TITLE_LABEL, 'TitleMap': TITLE_MAP,
              'OpeningBlackSeconds': OPENING_BLACK_SECONDS, 'OpeningFadeSeconds': OPENING_FADE_SECONDS,
              'ClosingFadeSeconds': CLOSING_FADE_SECONDS}
    values.update(_banner_values('DeathBanner', DEATH_TEXT, candidate['DeathBanner']))
    values.update(_banner_values('VictoryBanner', VICTORY_TEXT, candidate['VictoryBanner']))
    values.update(_sound_values())
    await _set(call_tool, settings.get_path_name(), values)
    if save:
        unreal.EditorAssetLibrary.save_loaded_asset(settings, False)
    return {'candidate': name, 'saved': save, 'values': await _get(call_tool, settings.get_path_name(), ['DeathBanner', 'VictoryBanner', 'MenuDelaySeconds',
            'BlackoutSeconds', 'PromptFadeInSeconds', 'PromptText', 'RetryLabel', 'TitleLabel', 'TitleMap', 'SoundFadeOutSeconds', 'OpeningBlackSeconds', 'OpeningFadeSeconds',
            'ClosingFadeSeconds'])}


async def _find_or_create_widget(call_tool, name, parent_class):
    path = _asset_path(name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    result = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint', folderPath=RESULT_FOLDER, assetName=name,
                             parentClass={'refPath': parent_class})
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
        info = next(w for w in await _widgets(call_tool, widget) if w['widgetName'] == name)
    return info


def _obj(info, key='widget'):
    return unreal.find_object(None, info[key]['refPath'])


def _fill_both(slot):
    slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_FILL)
    slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_FILL)


def _centre(slot):
    slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_CENTER)
    slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)


def _explicit_navigation(widget_obj, targets):
    # Arrow keys and the gamepad's d-pad move between the named widgets. Slate's own search for the next widget reads the hit-test grid
    # that painting fills; explicit rules name the next button and do not depend on it.
    navigation = unreal.new_object(unreal.WidgetNavigation, widget_obj)
    for direction, target in targets.items():
        navigation.set_editor_property(direction, unreal.WidgetNavigationData(rule=unreal.UINavigationRule.EXPLICIT, widget_to_focus=target))
    widget_obj.set_editor_property('navigation', navigation)


def _band_brush(image):
    brush = image.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(BAND_TEXTURE))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*BAND_TEXTURE_SIZE))
    brush.set_editor_property('margin', unreal.Margin(BAND_SIDE_MARGINS[0], 0.0, BAND_SIDE_MARGINS[1], 0.0))
    image.set_editor_property('brush', brush)
    image.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)


def _stretch_across_middle(slot, height):
    # Spans the screen width and is centred on its middle; the height is the size box's.
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.5), maximum=unreal.Vector2D(1.0, 0.5)))
    slot.set_alignment(unreal.Vector2D(0.0, 0.5))
    slot.set_offsets(unreal.Margin(0.0, 0.0, 0.0, height))
    slot.set_auto_size(True)


async def _band(call_tool, widget, parent, prefix):
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_' + prefix, parent)
    overlay = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_' + prefix, size_box)
    images = {}
    for name in ('Image_' + prefix, 'Image_%sInner' % prefix):
        image = await _add(call_tool, widget, '/Script/UMG.Image', name, overlay)
        _fill_both(_obj(image, 'slot'))
        _band_brush(_obj(image))
        images[name] = image
    return size_box, overlay, images


async def _build_banner(call_tool):
    widget = await _find_or_create_widget(call_tool, BANNER, '/Script/UMG.UserWidget')
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')
    _obj(root).set_editor_property('visibility', unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
    size_box, overlay, images = await _band(call_tool, widget, root, 'Band')
    _stretch_across_middle(_obj(size_box, 'slot'), 0.0)
    _obj(size_box).set_height_override(PREVIEW_BAND_HEIGHT)
    text = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'TextBlock_Result', overlay)
    _centre(_obj(text, 'slot'))
    text_obj = _obj(text)
    text_obj.set_editor_property('justification', unreal.TextJustify.CENTER)
    text_obj.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    text_obj.set_editor_property('text', unreal.Text(PREVIEW_TEXT))
    font = text_obj.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(BANNER_FONT))
    font.set_editor_property('size', PREVIEW_FONT_SIZE)
    text_obj.set_editor_property('font', font)
    # Hidden until the view model shows it, so the designer's preview text never flashes on screen.
    _obj(size_box).set_editor_property('visibility', unreal.SlateVisibility.COLLAPSED)
    targets = dict(images, SizeBox_Band=size_box, TextBlock_Result=text)
    bindings = await _bind(call_tool, widget, targets, BANNER_VIEW_MODEL_CLASS, BANNER_BINDINGS)
    compiled = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'bindings': bindings, 'compiled': compiled}


def _button_brush(texture):
    left, top, right, bottom = BUTTON_BOX_MARGINS
    return {'ResourceObject': {'refPath': texture + '.' + texture.rsplit('/', 1)[1]}, 'DrawAs': 'Box',
            'ImageSize': {'x': BUTTON_TEXTURE_SIZE[0], 'y': BUTTON_TEXTURE_SIZE[1]},
            'Margin': {'left': left, 'top': top, 'right': right, 'bottom': bottom}}


async def _build_button_style(call_tool):
    path = _asset_path(BUTTON_STYLE)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        blueprint = unreal.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.CommonButtonStyle)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(BUTTON_STYLE, RESULT_FOLDER, unreal.Blueprint, factory)
        if not blueprint:
            raise RuntimeError('could not create ' + path)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})
    cdo = '%s.Default__%s_C' % (path, BUTTON_STYLE)
    normal = _button_brush(BUTTON_TEXTURE)
    active = _button_brush(BUTTON_ACTIVE_TEXTURE)
    # A hovered button looks as it does without the mouse: only the button with the focus is highlighted (Q-022).
    await _set(call_tool, cdo, {'NormalBase': normal, 'NormalHovered': normal, 'NormalPressed': active, 'SelectedBase': active,
                                'SelectedHovered': active, 'SelectedPressed': active, 'Disabled': normal})
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})
    unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return blueprint


async def _build_button(call_tool, style):
    widget = await _find_or_create_widget(call_tool, BUTTON, BUTTON_CLASS)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Root')
    label = await _add(call_tool, widget, '/Script/CommonUI.CommonTextBlock', 'Label', root)
    _centre(_obj(label, 'slot'))
    label_obj = _obj(label)
    label_obj.set_editor_property('justification', unreal.TextJustify.CENTER)
    label_obj.set_editor_property('text', unreal.Text(PREVIEW_LABEL))
    font = label_obj.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(LABEL_FONT))
    font.set_editor_property('size', LABEL_FONT_SIZE)
    label_obj.set_editor_property('font', font)
    colour = unreal.MathLibrary.conv_color_to_linear_color(unreal.Color(r=LABEL_COLOR[0], g=LABEL_COLOR[1], b=LABEL_COLOR[2], a=255))
    label_obj.set_editor_property('color_and_opacity', unreal.SlateColor(specified_color=colour))
    compiled = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    cdo = '%s.Default__%s_C' % (widget.get_path_name().rsplit('.', 1)[0], BUTTON)
    await _set(call_tool, cdo, {'Style': {'refPath': '%s.%s_C' % (style.get_path_name().rsplit('.', 1)[0], BUTTON_STYLE)},
                                'MinWidth': BUTTON_WIDTH, 'MinHeight': BUTTON_HEIGHT})
    compiled = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['Style', 'MinWidth', 'MinHeight'])}


def _strip_brush(image, texture, size, margins, srgb_alpha):
    # A strip whose ends fade: a box brush, so the faded ends keep their width at any length.
    brush = image.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(texture))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*size))
    brush.set_editor_property('margin', unreal.Margin(*margins))
    image.set_editor_property('brush', brush)
    colour = _linear(srgb_alpha)
    image.set_editor_property('color_and_opacity', unreal.LinearColor(colour['r'], colour['g'], colour['b'], colour['a']))
    image.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)


async def _build_menu(call_tool, button):
    widget = await _find_or_create_widget(call_tool, MENU, MENU_CLASS)
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')

    # The blackout covers the screen.
    blackout = await _add(call_tool, widget, '/Script/UMG.Image', 'BlackoutImage', root)
    slot = _obj(blackout, 'slot')
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 0.0), maximum=unreal.Vector2D(1.0, 1.0)))
    slot.set_offsets(unreal.Margin(0.0, 0.0, 0.0, 0.0))
    blackout_obj = _obj(blackout)
    blackout_obj.set_editor_property('color_and_opacity', unreal.LinearColor(*BLACKOUT_COLOR))
    blackout_obj.set_editor_property('render_opacity', 0.0)

    band = await _add(call_tool, widget, '/Script/UMG.Overlay', 'PromptBand', root)
    slot = _obj(band, 'slot')
    (left, top), (right, bottom) = PROMPT_BAND_ANCHORS
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(left, top), maximum=unreal.Vector2D(right, bottom)))
    slot.set_offsets(unreal.Margin(0.0, 0.0, 0.0, 0.0))
    band_obj = _obj(band)
    # UBFResultMenuWidget lets the band take the pointer once it is fully shown.
    band_obj.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    band_obj.set_editor_property('render_opacity', 0.0)
    fill = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_BandFill', band)
    _fill_both(_obj(fill, 'slot'))
    _strip_brush(_obj(fill), BAND_FILL_TEXTURE, BAND_FILL_TEXTURE_SIZE, BAND_FILL_MARGINS, BAND_FILL_COLOR)
    for name, alignment in (('Image_BandLineTop', unreal.VerticalAlignment.V_ALIGN_TOP), ('Image_BandLineBottom', unreal.VerticalAlignment.V_ALIGN_BOTTOM)):
        line = await _add(call_tool, widget, '/Script/UMG.Image', name, band)
        line_slot = _obj(line, 'slot')
        line_slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_FILL)
        line_slot.set_editor_property('vertical_alignment', alignment)
        _strip_brush(_obj(line), BAND_LINE_TEXTURE, BAND_LINE_TEXTURE_SIZE, BAND_LINE_MARGINS, BAND_LINE_COLOR)

    column = await _add(call_tool, widget, '/Script/UMG.VerticalBox', 'VerticalBox_Prompt', band)
    column_slot = _obj(column, 'slot')
    _centre(column_slot)
    column_slot.set_editor_property('padding', unreal.Margin(0.0, 0.0, 0.0, PROMPT_COLUMN_RAISE))
    prompt = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'PromptTextBlock', column)
    prompt_slot = _obj(prompt, 'slot')
    prompt_slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_CENTER)
    prompt_slot.set_editor_property('padding', unreal.Margin(0.0, 0.0, 0.0, PROMPT_GAP))
    prompt_obj = _obj(prompt)
    prompt_obj.set_editor_property('justification', unreal.TextJustify.CENTER)
    prompt_obj.set_editor_property('visibility', unreal.SlateVisibility.HIT_TEST_INVISIBLE)
    prompt_obj.set_editor_property('text', unreal.Text(PREVIEW_PROMPT))
    font = prompt_obj.get_editor_property('font')
    font.set_editor_property('font_object', unreal.load_asset(LABEL_FONT))
    font.set_editor_property('size', PROMPT_FONT_SIZE)
    prompt_obj.set_editor_property('font', font)
    colour = unreal.MathLibrary.conv_color_to_linear_color(unreal.Color(r=LABEL_COLOR[0], g=LABEL_COLOR[1], b=LABEL_COLOR[2], a=255))
    prompt_obj.set_editor_property('color_and_opacity', unreal.SlateColor(specified_color=colour))

    # The row takes the height of the button frames only: the pictures' shadows above and below hang over the prompt and the band's edge.
    row = await _add(call_tool, widget, '/Script/UMG.HorizontalBox', 'HorizontalBox_Buttons', column)
    row_slot = _obj(row, 'slot')
    row_slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_CENTER)
    row_slot.set_editor_property('padding', unreal.Margin(0.0, -BUTTON_SHADOW[1], 0.0, -BUTTON_SHADOW[3]))
    button_class = '%s.%s_C' % (button.get_path_name().rsplit('.', 1)[0], BUTTON)
    buttons = {}
    for index, name in enumerate(('RetryButton', 'TitleButton')):
        buttons[name] = await _add(call_tool, widget, button_class, name, row)
        slot = _obj(buttons[name], 'slot')
        slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
        slot.set_editor_property('padding', unreal.Margin(MENU_BUTTON_GAP if index else 0.0, 0.0, 0.0, 0.0))
    _explicit_navigation(_obj(buttons['RetryButton']), {'right': 'TitleButton'})
    _explicit_navigation(_obj(buttons['TitleButton']), {'left': 'RetryButton'})
    targets = dict(buttons, PromptTextBlock=prompt, BlackoutImage=blackout, PromptBand=band)
    bindings = await _bind(call_tool, widget, targets, MENU_VIEW_MODEL_CLASS, MENU_BINDINGS)
    compiled = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'bindings': bindings, 'compiled': compiled}


async def _bind(call_tool, widget, targets, view_model_class, bindings):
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


async def build_result_screen(call_tool, candidate=RECOMMENDED, set_hud=True):
    await _import_sounds(call_tool)
    report = {'settings': await apply_candidate(call_tool, candidate)}
    banner, report['banner'] = await _build_banner(call_tool)
    style = await _build_button_style(call_tool)
    button, report['button'] = await _build_button(call_tool, style)
    menu, report['menu'] = await _build_menu(call_tool, button)

    hud = unreal.load_asset(HUD_BLUEPRINT)
    hud_cdo = '%s.Default__BP_HUD_C' % HUD_BLUEPRINT
    if set_hud:
        await _set(call_tool, hud_cdo, {'ResultBannerWidgetClass': {'refPath': '%s.%s_C' % (_asset_path(BANNER), BANNER)},
                                        'ResultMenuClass': {'refPath': '%s.%s_C' % (_asset_path(MENU), MENU)},
                                        'ResultSettings': {'refPath': '%s.%s' % (_asset_path(SETTINGS), SETTINGS)}})
        await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': hud.get_path_name()})
        unreal.EditorAssetLibrary.save_loaded_asset(hud, False)
    report['hud'] = await _get(call_tool, hud_cdo, ['ResultBannerWidgetClass', 'ResultMenuClass', 'ResultSettings', 'PlayerHUDWidgetClass'])
    report['menu_widgets'] = [(w['widgetName'], w['widgetClassPath']['refPath']) for w in await _widgets(call_tool, menu)]
    report['banner_widgets'] = [(w['widgetName'], w['widgetClassPath']['refPath']) for w in await _widgets(call_tool, banner)]
    report['button_widgets'] = [(w['widgetName'], w['widgetClassPath']['refPath']) for w in await _widgets(call_tool, button)]
    return report


async def _pie_world(call_tool):
    worlds = await call_tool('SceneCaptureToolset.SceneCaptureToolset.ListWorlds')
    for entry in worlds.get('worlds', []) if isinstance(worlds, dict) else worlds:
        if entry.get('worldType') == 'PIE':
            return entry['world']
    return None


def _focus_retry():
    # The editor leaves a floating PIE window behind its own, and CommonUI gives the menu's retry button the focus only when the PIE viewport
    # is in the focus path. The shot gives it the focus as the game does. Returns whether it is selected, which draws its bright frame.
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    menus = unreal.WidgetLibrary.get_all_widgets_of_class(world, unreal.BFResultMenuWidget, False)
    for menu in menus:
        menu.get_editor_property('RetryButton').set_focus()
    return bool(menus) and all(menu.get_editor_property('RetryButton').get_selected() for menu in menus)


def _menu_seconds(settings):
    banner = settings.get_editor_property('victory_banner')
    return (banner.get_editor_property('delay_seconds') + banner.get_editor_property('fade_in_seconds') + banner.get_editor_property('hold_seconds')
            + banner.get_editor_property('fade_out_seconds') + settings.get_editor_property('menu_delay_seconds'))


async def capture_result_menu(call_tool, out_dir, name, size=(1920, 1080), prompt=None, settle_seconds=1.0):
    # Starts PIE on the Arena map in a floating window of the given size, kills the dragon with bf.Cheat.KillBoss, waits for the victory
    # banner, the blackout and the band, focuses the retry button and saves the screen with its UI to <out_dir>/<name>.png. A shot of the
    # wrong size is taken again once with the window corrected by the difference. The prompt, when given, is set on the data asset for the
    # shot and put back after it as the same text the asset held; a data asset that was clean before is loaded again from disk, so it is not
    # left dirty. The editor's play settings are put back too. Nothing is saved.
    await call_tool('EditorToolset.LevelToolset.LoadLevel', levelPath=ARENA_MAP, unsavedChangesPolicy='Fail')
    play = unreal.get_default_object(unreal.LevelEditorPlaySettings)
    before = {p: play.get_editor_property(p) for p in ('new_window_width', 'new_window_height', 'center_new_window')}
    settings = unreal.load_asset(_asset_path(SETTINGS))
    saved_prompt = settings.get_editor_property('prompt_text')
    package = settings.get_outermost()
    was_dirty = _is_dirty(package)
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, name + '.png')
    window = list(size)
    wait = _menu_seconds(settings) + settings.get_editor_property('blackout_seconds') + settings.get_editor_property('prompt_fade_in_seconds') + settle_seconds
    try:
        if prompt is not None:
            await _set(call_tool, settings.get_path_name(), {'PromptText': prompt})
        for _ in range(2):
            play.set_editor_property('new_window_width', window[0])
            play.set_editor_property('new_window_height', window[1])
            play.set_editor_property('center_new_window', True)
            await call_tool('EditorToolset.EditorAppToolset.StartPIE', options={'playMode': 'PlayMode_InEditorFloating', 'warmupSeconds': CAPTURE_WARMUP_SECONDS})
            try:
                world = await _pie_world(call_tool)
                if not world:
                    raise RuntimeError('no PIE world')
                game_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
                unreal.SystemLibrary.execute_console_command(game_world, 'bf.Cheat.KillBoss')
                await asyncio.sleep(wait)
                retry_selected = _focus_retry()
                await asyncio.sleep(0.2)
                shot = await call_tool('SceneCaptureToolset.SceneCaptureToolset.CaptureGameViewport', world=world, maxResolution=max(size) + 64)
            finally:
                await call_tool('EditorToolset.EditorAppToolset.StopPIE')
            if (shot['width'], shot['height']) == tuple(size):
                break
            window = [window[0] + size[0] - shot['width'], window[1] + size[1] - shot['height']]
        open(path, 'wb').write(base64.b64decode(shot['image']['data']))
    finally:
        if prompt is not None:
            settings.set_editor_property('prompt_text', saved_prompt)
            if not was_dirty and _is_dirty(package):
                unreal.EditorLoadingAndSavingUtils.reload_packages([package], unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE)
        for key, value in before.items():
            play.set_editor_property(key, value)
    settings = unreal.load_asset(_asset_path(SETTINGS))
    return {'path': path, 'width': shot['width'], 'height': shot['height'], 'window': window, 'retry_selected': retry_selected,
            'prompt': prompt if prompt is not None else str(saved_prompt), 'warnings': shot.get('warnings'),
            'settings_prompt_after': str(settings.get_editor_property('prompt_text')), 'settings_dirty_after': _is_dirty(settings.get_outermost())}


def _is_dirty(package):
    return any(p.get_name() == package.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())

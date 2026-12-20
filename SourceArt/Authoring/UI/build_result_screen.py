# Builds the result screens (spec Q-005-victory-and-result-screen): DA_ResultScreen, WBP_ResultBanner, WBP_ResultButton with its button style,
# WBP_ResultMenu, and points BP_HUD at them. The menu's title button and its map are spec Q-006's.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_result_screen.py', encoding='utf-8').read())
#   result = await build_result_screen(call_tool)
# build_result_screen(call_tool, set_hud=False) leaves BP_HUD alone when it already points at these assets.
# To try a candidate in PIE without saving it: result = await apply_candidate(call_tool, 'B', save=False)
# The widget trees are made again on every run so a rerun gives the same trees and the same bindings.
# Pictures come only from the Dark Fantasy UI kit (user 2026-12-19), referenced and left unchanged:
# - The band is T_UI_Elements_Shadow, a black strip whose edges fade. Its alpha peaks at 0.5, so the band draws it twice: the band's
#   colour alpha a gives an opacity of 1 - (1 - a / 2)^2, at most 0.75. It is a Box brush with side margins only, so the faded ends keep
#   their width across the screen while the top and bottom fades scale with the band height.
# - The button is T_UI_System_SquareButton, with T_UI_System_SquareButtonActive when hovered or focused.
# - The banner text is the kit's EB Garamond Bold. The menu labels are the kit's EB Garamond Regular, as the kit's own menus are; screen text
#   is English (spec Q-015, docs/game-rules.md "UI").
# BP_HUD lies outside Content/_BossFight/UI/Result/; this script sets only its three result properties.
#
# The death banner here has to end before the retry stands the player up, 5.99 s after the death (UBFDeathAbility).
import json

import unreal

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

KIT = '/Game/Fab/DarkFantasyUI/'
BAND_TEXTURE = KIT + 'Textures/Elements/T_UI_Elements_Shadow'
BAND_TEXTURE_SIZE = (508.0, 46.0)
# Where the alpha of the band texture reaches its peak, as shares of its width: the left end fades over 80 px, the right end over 190 px.
BAND_SIDE_MARGINS = (80.0 / 508.0, 190.0 / 508.0)
BUTTON_TEXTURE = KIT + 'Textures/System/T_UI_System_SquareButton'
BUTTON_ACTIVE_TEXTURE = KIT + 'Textures/System/T_UI_System_SquareButtonActive'
BUTTON_TEXTURE_SIZE = (309.0, 126.0)
BANNER_FONT = KIT + 'Fonts/FF_EBGaramond_Bold_Font'
LABEL_FONT = KIT + 'Fonts/FF_EBGaramond_Regular_Font'
LABEL_FONT_SIZE = 26
LABEL_COLOR = (0xE8, 0xE2, 0xD0)  # sRGB, the boss name's colour
MENU_BAND_HEIGHT = 200.0
MENU_BAND_COLOR = (0.0, 0.0, 0.0, 1.0)

DEATH_TEXT = 'YOU DIED'
VICTORY_TEXT = 'VICTORY ACHIEVED'
RETRY_LABEL = 'Fight Again'
TITLE_LABEL = 'Return to Title'
TITLE_MAP = '/Game/_BossFight/Maps/Title/Title.Title'
MENU_BUTTON_GAP = 40.0
# Designer preview values of the bound properties. They differ from every data asset value, so a test that reads the data asset's value
# off a running widget knows the binding set it.
PREVIEW_TEXT = 'RESULT TEXT'
PREVIEW_FONT_SIZE = 24
PREVIEW_BAND_HEIGHT = 64.0
PREVIEW_LABEL = 'BUTTON'
MENU_DELAY_SECONDS = 0.5

# Colours are sRGB with an alpha. Times are seconds. The band height is a share of the screen height; the font size is in points on a 1080 high screen.
CANDIDATES = {
    # A: the death delay is cut so the banner ends inside the dissolve.
    'A': {
        'DeathBanner': {'FontSize': 60, 'TextColor': (140, 18, 24, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.1, 'BandColor': (0, 0, 0, 1.0),
                        'BandHeight': 0.16, 'DelaySeconds': 1.5, 'FadeInSeconds': 1.0, 'HoldSeconds': 1.2, 'FadeOutSeconds': 0.8},
        'VictoryBanner': {'FontSize': 60, 'TextColor': (216, 193, 90, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.05, 'BandColor': (0, 0, 0, 1.0),
                          'BandHeight': 0.16, 'DelaySeconds': 2.0, 'FadeInSeconds': 0.3, 'HoldSeconds': 2.0, 'FadeOutSeconds': 0.4},
    },
    # B: larger and longer: the text comes sooner and stays longer, the band is taller.
    'B': {
        'DeathBanner': {'FontSize': 72, 'TextColor': (160, 20, 24, 1.0), 'TextStartScale': 0.95, 'TextEndScale': 1.1, 'BandColor': (0, 0, 0, 1.0),
                        'BandHeight': 0.19, 'DelaySeconds': 1.0, 'FadeInSeconds': 1.2, 'HoldSeconds': 1.8, 'FadeOutSeconds': 1.0},
        'VictoryBanner': {'FontSize': 72, 'TextColor': (230, 200, 100, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.08, 'BandColor': (0, 0, 0, 1.0),
                          'BandHeight': 0.19, 'DelaySeconds': 1.0, 'FadeInSeconds': 0.5, 'HoldSeconds': 3.0, 'FadeOutSeconds': 0.6},
    },
    # C: smaller and quicker, with a lighter band.
    'C': {
        'DeathBanner': {'FontSize': 52, 'TextColor': (120, 16, 24, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.05, 'BandColor': (0, 0, 0, 0.8),
                        'BandHeight': 0.15, 'DelaySeconds': 2.0, 'FadeInSeconds': 0.6, 'HoldSeconds': 1.0, 'FadeOutSeconds': 0.6},
        'VictoryBanner': {'FontSize': 52, 'TextColor': (205, 180, 85, 1.0), 'TextStartScale': 1.0, 'TextEndScale': 1.0, 'BandColor': (0, 0, 0, 0.8),
                          'BandHeight': 0.15, 'DelaySeconds': 2.5, 'FadeInSeconds': 0.3, 'HoldSeconds': 1.6, 'FadeOutSeconds': 0.3},
    },
}
# The user chose B on 2026-12-21 (needs-human questionnaire, spec Q-015 AC4).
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


async def apply_candidate(call_tool, name, save=True):
    settings = _find_or_create_settings()
    candidate = CANDIDATES[name]
    values = {'MenuDelaySeconds': MENU_DELAY_SECONDS, 'RetryLabel': RETRY_LABEL, 'TitleLabel': TITLE_LABEL, 'TitleMap': TITLE_MAP}
    values.update(_banner_values('DeathBanner', DEATH_TEXT, candidate['DeathBanner']))
    values.update(_banner_values('VictoryBanner', VICTORY_TEXT, candidate['VictoryBanner']))
    await _set(call_tool, settings.get_path_name(), values)
    if save:
        unreal.EditorAssetLibrary.save_loaded_asset(settings, False)
    return {'candidate': name, 'saved': save, 'values': await _get(call_tool, settings.get_path_name(), ['DeathBanner', 'VictoryBanner', 'MenuDelaySeconds', 'RetryLabel', 'TitleLabel', 'TitleMap'])}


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
    return {'ResourceObject': {'refPath': texture + '.' + texture.rsplit('/', 1)[1]}, 'DrawAs': 'Image',
            'ImageSize': {'x': BUTTON_TEXTURE_SIZE[0], 'y': BUTTON_TEXTURE_SIZE[1]}}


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
    await _set(call_tool, cdo, {'NormalBase': normal, 'NormalHovered': active, 'NormalPressed': active, 'SelectedBase': active,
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
                                'MinWidth': int(BUTTON_TEXTURE_SIZE[0]), 'MinHeight': int(BUTTON_TEXTURE_SIZE[1])})
    compiled = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    unreal.EditorAssetLibrary.save_loaded_asset(widget, False)
    return widget, {'compiled': compiled, 'defaults': await _get(call_tool, cdo, ['Style', 'MinWidth', 'MinHeight'])}


async def _build_menu(call_tool, button):
    widget = await _find_or_create_widget(call_tool, MENU, MENU_CLASS)
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')
    size_box, overlay, images = await _band(call_tool, widget, root, 'MenuBand')
    _stretch_across_middle(_obj(size_box, 'slot'), 0.0)
    _obj(size_box).set_height_override(MENU_BAND_HEIGHT)
    for image in images.values():
        _obj(image).set_editor_property('color_and_opacity', unreal.LinearColor(*MENU_BAND_COLOR))
    row = await _add(call_tool, widget, '/Script/UMG.HorizontalBox', 'HorizontalBox_Buttons', overlay)
    _centre(_obj(row, 'slot'))
    button_class = '%s.%s_C' % (button.get_path_name().rsplit('.', 1)[0], BUTTON)
    buttons = {}
    for index, name in enumerate(('RetryButton', 'TitleButton')):
        buttons[name] = await _add(call_tool, widget, button_class, name, row)
        slot = _obj(buttons[name], 'slot')
        slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
        slot.set_editor_property('padding', unreal.Margin(MENU_BUTTON_GAP if index else 0.0, 0.0, 0.0, 0.0))
    _explicit_navigation(_obj(buttons['RetryButton']), {'right': 'TitleButton'})
    _explicit_navigation(_obj(buttons['TitleButton']), {'left': 'RetryButton'})
    bindings = await _bind(call_tool, widget, buttons, MENU_VIEW_MODEL_CLASS, MENU_BINDINGS)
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

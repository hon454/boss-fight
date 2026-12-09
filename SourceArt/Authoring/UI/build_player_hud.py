# Builds the player HUD: DA_PlayerHealthBar, WBP_PlayerHUD with its MVVM bindings, BP_HUD, and sets BP_GameMode's HUD class
# (spec 2026-12-09-player-hit-reaction-death-hp-bar AC6, AC7).
# Run through unreal-mcp execute_python after the editor target is built:
#   exec(open(r'G:/BossFight/SourceArt/Authoring/UI/build_player_hud.py', encoding='utf-8').read())
#   result = await build_player_hud(call_tool)
# The widget tree is made again on every run so a rerun gives the same tree and the same bindings.
# Layout follows the HP bar of the Dark Fantasy UI WBP_UI_Battle: the frame T_UI_Battle_BarFrameL is 500x20 and the fill
# sits inside it 19 px from the left and right, 6 px from the top and 5 px from the bottom: the opaque rim of the frame
# texture ends at column 18 and starts again at column 481, so the fill meets the rim with no gap. The frame is a
# Box brush with 21/500 side margins so its end caps keep their size when the bar length changes. The frame sits below
# the fills. The delayed fill is drawn under the HP fill in a plain colour.
# The ViewModel is Manual: ABFHUD creates it and sets it on the widget with UMVVMView::SetViewModelByClass.
import json

import unreal

UI_FOLDER = '/Game/_BossFight/UI'
GAME_MODE = '/Game/_BossFight/Player/BP_GameMode'
FRAME_TEXTURE = '/Game/Fab/DarkFantasyUI/Textures/Battle/T_UI_Battle_BarFrameL'
FILL_MATERIAL = '/Game/Fab/DarkFantasyUI/Materials/Gauges/MI_UI_Battle_HP'
VIEW_MODEL_CLASS = '/Script/BossFight.BFHealthBarViewModel'

SETTINGS = 'DA_PlayerHealthBar'
SETTINGS_VALUES = {
    'LengthPerPoint': 0.745,
    'BarHeight': 20.0,
    'MaxBarLength': 960.0,
    'DelayedHoldSeconds': 0.5,
    'DelayedDrainPerSecond': 0.5,
}
WIDGET = 'WBP_PlayerHUD'
HUD = 'BP_HUD'

BAR_POSITION = (60.0, 48.0)
FRAME_SIDE_MARGIN = 21.0 / 500.0
FILL_PADDING = (19.0, 6.0, 19.0, 5.0)
DELAYED_FILL_COLOR = (1.0, 0.78, 0.45, 0.85)

BINDINGS = [
    ('FillPercent', 'ProgressBar_HP', 'Percent'),
    ('DelayedFillPercent', 'ProgressBar_Delayed', 'Percent'),
    ('BarLength', 'SizeBox_HealthBar', 'WidthOverride'),
    ('BarHeight', 'SizeBox_HealthBar', 'HeightOverride'),
]


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


def _find_or_create_settings():
    path = '%s/%s' % (UI_FOLDER, SETTINGS)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFHealthBarSettings)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, UI_FOLDER, unreal.BFHealthBarSettings, factory)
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


async def _build_tree(call_tool, widget):
    await _remove_bindings(call_tool, widget)
    await _clear_tree(call_tool, widget)
    root = await _add(call_tool, widget, '/Script/UMG.CanvasPanel', 'CanvasPanel_Root')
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
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(500.0, 20.0))
    frame_obj.set_editor_property('brush', brush)
    _fill_both(_obj(frame, 'slot'))

    fills_slot = _obj(fills, 'slot')
    _fill_both(fills_slot)
    fills_slot.set_editor_property('padding', unreal.Margin(*FILL_PADDING))

    _style_progress_bar(_obj(delayed), None, DELAYED_FILL_COLOR)
    _fill_both(_obj(delayed, 'slot'))
    _style_progress_bar(_obj(hp), unreal.load_asset(FILL_MATERIAL), (1.0, 1.0, 1.0, 1.0))
    _fill_both(_obj(hp, 'slot'))

    for info in (size_box, delayed, hp):
        if not info['bIsVariable']:
            await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.ToggleWidgetAsVariable', widgetBlueprint={'refPath': widget.get_path_name()},
                            widget={'refPath': info['widget']['refPath']}, bIsVariable=True)
    return {'SizeBox_HealthBar': size_box, 'ProgressBar_Delayed': delayed, 'ProgressBar_HP': hp}


async def _bind(call_tool, widget, targets):
    bp = {'refPath': widget.get_path_name()}
    view_models = await call_tool('MVVMToolset.MVVMToolset.ListWidgetViewModels', widgetBlueprint=bp)
    if not any(VIEW_MODEL_CLASS in json.dumps(entry) for entry in (view_models or [])):
        await call_tool('MVVMToolset.MVVMToolset.AddViewModelToWidget', widgetBlueprint=bp, viewModelClass={'refPath': VIEW_MODEL_CLASS})
    created = {}
    for source, target, destination in BINDINGS:
        guid = await call_tool('MVVMToolset.MVVMToolset.CreateViewBinding', widgetBlueprint=bp, sourceContext={'refPath': VIEW_MODEL_CLASS},
                               sourcePropertyPath=source, destinationContext={'refPath': targets[target]['widget']['refPath']},
                               destinationPropertyPath=destination, conversionName='')
        if not guid or guid.startswith('00000000'):
            raise RuntimeError('could not bind %s to %s.%s' % (source, target, destination))
        created['%s -> %s.%s' % (source, target, destination)] = guid
    return created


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

    widget = await _find_or_create_widget(call_tool)
    targets = await _build_tree(call_tool, widget)
    report['bindings'] = await _bind(call_tool, widget, targets)
    report['compiled'] = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(widget, False))

    hud = _find_or_create_hud()
    hud_cdo = '%s/%s.Default__%s_C' % (UI_FOLDER, HUD, HUD)
    await _set(call_tool, hud_cdo, {'PlayerHUDWidgetClass': {'refPath': '%s/%s.%s_C' % (UI_FOLDER, WIDGET, WIDGET)},
                                    'PlayerHealthBarSettings': {'refPath': settings.get_path_name()}})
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
                                               properties=['PlayerHUDWidgetClass', 'PlayerHealthBarSettings']))
    report['game_mode_hud'] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': game_mode_cdo}, properties=['HUDClass']))
    report['saved'] = saved
    return report

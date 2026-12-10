# Builds the player HUD: DA_PlayerHealthBar, DA_PlayerStaminaBar, WBP_PlayerHUD with its MVVM bindings, BP_HUD, and sets
# BP_GameMode's HUD class (spec 2026-12-09-player-hit-reaction-death-hp-bar AC6, AC7; spec 2026-12-09-flask-stamina-bar AC7, AC8).
# Run through unreal-mcp execute_python after the editor target is built:
#   exec(open(r'G:/BossFight/SourceArt/Authoring/UI/build_player_hud.py', encoding='utf-8').read())
#   result = await build_player_hud(call_tool)
# The widget tree is made again on every run so a rerun gives the same tree and the same bindings.
# Layout follows the HP bar of the Dark Fantasy UI WBP_UI_Battle: the frame T_UI_Battle_BarFrameL is 500x20 and the fill
# sits inside it 19 px from the left and right, 6 px from the top and 5 px from the bottom: the opaque rim of the frame
# texture ends at column 18 and starts again at column 481, so the fill meets the rim with no gap. The frame is a
# Box brush with 21/500 side margins so its end caps keep their size when the bar length changes. The frame sits below
# the fills. The delayed fill is drawn under the HP fill in a plain colour.
# The Stamina bar sits under the HP bar and is built the same way from MI_UI_PlayerStaminaFill and the frame T_UI_Battle_BarFrameS (132x20).
# MI_UI_PlayerStaminaFill is a child of the Fab MI_UI_Battle_SP (left unchanged) that sets its Tint parameter to STAMINA_FILL_TINT:
# the gauge colour is in the fill texture, so the tint turns its yellow green.
# Its end decoration covers columns 0-18 and 113-131, so the Box margin is 18/132 and the decoration never stretches. The texture
# reports 32x32 to code (streaming mip), so its size is the constant STAMINA_FRAME_SIZE, not read. Its translucent inside spans
# columns 16-115 and rows 5-15, which gives the fill padding. Length is MaxStamina x 3.0 px (DA_PlayerStaminaBar).
# The Flask count is a number on T_UI_Battle_ConsumableBoxSingle at the bottom left. The box has no Flask picture yet (M4).
# The ViewModels are Manual: ABFHUD creates them and sets them on the widget with UMVVMView::SetViewModelByClass. HP and Stamina
# use two classes of the same gauge ViewModel, so each class appears once in the widget.
import json

import unreal

UI_FOLDER = '/Game/_BossFight/UI'
GAME_MODE = '/Game/_BossFight/Player/BP_GameMode'
FRAME_TEXTURE = '/Game/Fab/DarkFantasyUI/Textures/Battle/T_UI_Battle_BarFrameL'
FILL_MATERIAL = '/Game/Fab/DarkFantasyUI/Materials/Gauges/MI_UI_Battle_HP'
VIEW_MODEL_CLASS = '/Script/BossFight.BFHealthBarViewModel'
STAMINA_VIEW_MODEL_CLASS = '/Script/BossFight.BFStaminaBarViewModel'
FLASK_VIEW_MODEL_CLASS = '/Script/BossFight.BFFlaskViewModel'
STAMINA_FRAME_TEXTURE = '/Game/Fab/DarkFantasyUI/Textures/Battle/T_UI_Battle_BarFrameS'
STAMINA_FILL_SOURCE = '/Game/Fab/DarkFantasyUI/Materials/Gauges/MI_UI_Battle_SP'
STAMINA_FILL = 'MI_UI_PlayerStaminaFill'
# Linear Tint multiplied into the yellow T_UI_Battle_SPFill.
# A starting value the user tunes.
STAMINA_FILL_TINT = (0.12, 1.0, 0.22, 1.0)
FLASK_BOX_TEXTURE = '/Game/Fab/DarkFantasyUI/Textures/Battle/T_UI_Battle_ConsumableBoxSingle'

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
WIDGET = 'WBP_PlayerHUD'
HUD = 'BP_HUD'

BAR_POSITION = (60.0, 48.0)
FRAME_SIDE_MARGIN = 21.0 / 500.0
FILL_PADDING = (19.0, 6.0, 19.0, 5.0)
DELAYED_FILL_COLOR = (1.0, 0.78, 0.45, 0.85)
STAMINA_BAR_POSITION = (60.0, 74.0)
STAMINA_FRAME_SIZE = (132.0, 20.0)
STAMINA_FRAME_SIDE_MARGIN = 18.0 / 132.0
STAMINA_FILL_PADDING = (16.0, 5.0, 16.0, 4.0)
FLASK_BOX_SIZE = (96.0, 96.0)  # the texture is 57x57
FLASK_BOX_POSITION = (60.0, -156.0)
FLASK_FONT_SIZE = 30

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
    ('ChargesText', 'TextBlock_FlaskCount', 'Text'),
]


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


def _find_or_create_settings(name=SETTINGS):
    path = '%s/%s' % (UI_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFHealthBarSettings)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, UI_FOLDER, unreal.BFHealthBarSettings, factory)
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

    stamina = await _build_stamina_bar(call_tool, widget, root)
    flask = await _build_flask_box(call_tool, widget, root)
    targets = {'SizeBox_HealthBar': size_box, 'ProgressBar_Delayed': delayed, 'ProgressBar_HP': hp}
    targets.update(stamina)
    targets.update(flask)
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
    brush.set_editor_property('resource_object', unreal.load_asset(STAMINA_FRAME_TEXTURE))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.BOX)
    brush.set_editor_property('margin', unreal.Margin(STAMINA_FRAME_SIDE_MARGIN, 0.0, STAMINA_FRAME_SIDE_MARGIN, 0.0))
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*STAMINA_FRAME_SIZE))
    frame_obj.set_editor_property('brush', brush)
    _fill_both(_obj(frame, 'slot'))

    fills_slot = _obj(fills, 'slot')
    _fill_both(fills_slot)
    fills_slot.set_editor_property('padding', unreal.Margin(*STAMINA_FILL_PADDING))
    _style_progress_bar(_obj(delayed), None, DELAYED_FILL_COLOR)
    _fill_both(_obj(delayed, 'slot'))
    _style_progress_bar(_obj(stamina), _find_or_create_stamina_fill(), (1.0, 1.0, 1.0, 1.0))
    _fill_both(_obj(stamina, 'slot'))
    return {'SizeBox_StaminaBar': size_box, 'ProgressBar_StaminaDelayed': delayed, 'ProgressBar_Stamina': stamina}


async def _build_flask_box(call_tool, widget, root):
    size_box = await _add(call_tool, widget, '/Script/UMG.SizeBox', 'SizeBox_Flask', root)
    overlay = await _add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Flask', size_box)
    box = await _add(call_tool, widget, '/Script/UMG.Image', 'Image_FlaskBox', overlay)
    count = await _add(call_tool, widget, '/Script/UMG.TextBlock', 'TextBlock_FlaskCount', overlay)

    slot = _obj(size_box, 'slot')
    slot.set_auto_size(True)
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(0.0, 1.0), maximum=unreal.Vector2D(0.0, 1.0)))
    slot.set_position(unreal.Vector2D(*FLASK_BOX_POSITION))
    size_box_obj = _obj(size_box)
    size_box_obj.set_width_override(FLASK_BOX_SIZE[0])
    size_box_obj.set_height_override(FLASK_BOX_SIZE[1])

    box_obj = _obj(box)
    brush = box_obj.get_editor_property('brush')
    brush.set_editor_property('resource_object', unreal.load_asset(FLASK_BOX_TEXTURE))
    brush.set_editor_property('draw_as', unreal.SlateBrushDrawType.IMAGE)
    brush.set_editor_property('image_size', unreal.DeprecateSlateVector2D(*FLASK_BOX_SIZE))
    box_obj.set_editor_property('brush', brush)
    _fill_both(_obj(box, 'slot'))

    text = _obj(count)
    font = text.get_editor_property('font')
    font.set_editor_property('size', FLASK_FONT_SIZE)
    text.set_editor_property('font', font)
    text.set_editor_property('justification', unreal.TextJustify.CENTER)
    text.set_editor_property('text', unreal.Text('4'))
    count_slot = _obj(count, 'slot')
    count_slot.set_editor_property('horizontal_alignment', unreal.HorizontalAlignment.H_ALIGN_CENTER)
    count_slot.set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
    return {'SizeBox_Flask': size_box, 'TextBlock_FlaskCount': count}


async def _bind(call_tool, widget, targets):
    created = {}
    for view_model_class, bindings in ((VIEW_MODEL_CLASS, BINDINGS), (STAMINA_VIEW_MODEL_CLASS, STAMINA_BINDINGS), (FLASK_VIEW_MODEL_CLASS, FLASK_BINDINGS)):
        created.update(await _bind_view_model(call_tool, widget, targets, view_model_class, bindings))
    return created


async def _bind_view_model(call_tool, widget, targets, view_model_class, bindings):
    bp = {'refPath': widget.get_path_name()}
    view_models = await call_tool('MVVMToolset.MVVMToolset.ListWidgetViewModels', widgetBlueprint=bp)
    if not any(view_model_class in json.dumps(entry) for entry in (view_models or [])):
        await call_tool('MVVMToolset.MVVMToolset.AddViewModelToWidget', widgetBlueprint=bp, viewModelClass={'refPath': view_model_class})
    created = {}
    for source, target, destination in bindings:
        guid = await call_tool('MVVMToolset.MVVMToolset.CreateViewBinding', widgetBlueprint=bp, sourceContext={'refPath': view_model_class},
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

    stamina_settings = _find_or_create_settings(STAMINA_SETTINGS)
    await _set(call_tool, stamina_settings.get_path_name(), STAMINA_SETTINGS_VALUES)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(stamina_settings, False))
    report[STAMINA_SETTINGS] = {name: stamina_settings.get_editor_property(name) for name in
                                ('length_per_point', 'bar_height', 'max_bar_length', 'delayed_hold_seconds', 'delayed_drain_per_second')}

    widget = await _find_or_create_widget(call_tool)
    targets = await _build_tree(call_tool, widget)
    report['bindings'] = await _bind(call_tool, widget, targets)
    report['compiled'] = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CompileWidgetBlueprint', widgetBlueprint={'refPath': widget.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(widget, False))

    hud = _find_or_create_hud()
    hud_cdo = '%s/%s.Default__%s_C' % (UI_FOLDER, HUD, HUD)
    await _set(call_tool, hud_cdo, {'PlayerHUDWidgetClass': {'refPath': '%s/%s.%s_C' % (UI_FOLDER, WIDGET, WIDGET)},
                                    'PlayerHealthBarSettings': {'refPath': settings.get_path_name()},
                                    'PlayerStaminaBarSettings': {'refPath': stamina_settings.get_path_name()}})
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
                                               properties=['PlayerHUDWidgetClass', 'PlayerHealthBarSettings', 'PlayerStaminaBarSettings']))
    report['game_mode_hud'] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': game_mode_cdo}, properties=['HUDClass']))
    report['saved'] = saved
    return report

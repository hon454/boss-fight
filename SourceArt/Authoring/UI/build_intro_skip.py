# Builds the skip line of the boss intro (spec Q-008-intro-minimum AC3): WBP_IntroSkip, and points BP_HUD at it.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built and build_pause_menu.py has run:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/UI/build_intro_skip.py', encoding='utf-8').read())
#   result = await build_intro_skip(call_tool)
# The widget tree is made again on every run. BP_HUD lies outside Content/_BossFight/UI/Intro/; this script sets only its IntroSkipWidgetClass.
#
# The line sits in the lower right corner: the key of the device in use, then Skip. The keys are the controls guide's widgets (WBP_KeyGlyph,
# WBP_KeyText) and their pictures come from DA_PauseMenu's table, so a key looks the same in both places. The takes put sky and a light floor
# behind the line, so it lies on the kit's faded black strip, the one the result banner uses.
import unreal

_PAUSE_SCRIPT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/UI/build_pause_menu.py'
_PAUSE = {}
exec(open(_PAUSE_SCRIPT, encoding='utf-8').read(), _PAUSE)

INTRO_FOLDER = '/Game/_BossFight/UI/Intro'
SKIP = 'WBP_IntroSkip'
SKIP_CLASS = '/Script/BossFight.BFIntroSkipWidget'
SKIP_LABEL = 'Skip'
SKIP_FONT_SIZE = 20
SKIP_CORNER = (-56.0, -44.0)  # the strip's lower right corner from the screen's, on a 1920 x 1080 screen
SKIP_GAP = 10.0  # between the key and the word
STRIP_TEXTURE = '/Game/_ThirdParty/DarkFantasyUI/Textures/Elements/T_UI_Elements_Shadow'
STRIP_SIZE = (230.0, 58.0)


async def build_intro_skip(call_tool):
    add, obj, set_values = _PAUSE['_add'], _PAUSE['_obj'], _PAUSE['_set']
    path = '%s/%s' % (INTRO_FOLDER, SKIP)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        widget = unreal.load_asset(path)
    else:
        made = await call_tool('UMGEditor.WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint', folderPath=INTRO_FOLDER, assetName=SKIP, parentClass={'refPath': SKIP_CLASS})
        widget = unreal.load_asset(made['refPath'])
    await _PAUSE['_clear_tree'](call_tool, widget)

    canvas = await add(call_tool, widget, '/Script/UMG.CanvasPanel', 'Canvas_Root')
    strip = await add(call_tool, widget, '/Script/UMG.Overlay', 'Overlay_Strip', canvas)
    slot = obj(strip, 'slot')
    slot.set_anchors(unreal.Anchors(minimum=unreal.Vector2D(1.0, 1.0), maximum=unreal.Vector2D(1.0, 1.0)))
    slot.set_alignment(unreal.Vector2D(1.0, 1.0))
    slot.set_offsets(unreal.Margin(SKIP_CORNER[0], SKIP_CORNER[1], STRIP_SIZE[0], STRIP_SIZE[1]))
    shadow = await add(call_tool, widget, '/Script/UMG.Image', 'Image_Strip', strip)
    _PAUSE['_fill_both'](obj(shadow, 'slot'))
    _PAUSE['_image'](shadow, STRIP_TEXTURE)

    line = await add(call_tool, widget, '/Script/UMG.HorizontalBox', 'HorizontalBox_Line', strip)
    _PAUSE['_centre'](obj(line, 'slot'))
    for name, key_class in (('PictureKey', _PAUSE['GLYPH']), ('TextKey', _PAUSE['TEXT_KEY'])):
        key = await add(call_tool, widget, _PAUSE['_class_ref'](key_class)['refPath'], name, line)
        obj(key, 'slot').set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
    text = await add(call_tool, widget, '/Script/UMG.TextBlock', 'SkipText', line)
    obj(text, 'slot').set_editor_property('vertical_alignment', unreal.VerticalAlignment.V_ALIGN_CENTER)
    obj(text, 'slot').set_editor_property('padding', unreal.Margin(SKIP_GAP, 0.0, 0.0, 0.0))
    _PAUSE['_style_text'](obj(text), SKIP_LABEL, SKIP_FONT_SIZE)
    compiled = await _PAUSE['_compile_widget'](call_tool, widget)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(widget, False)

    hud = unreal.load_asset(_PAUSE['HUD_BLUEPRINT'])
    defaults = '%s.Default__BP_HUD_C' % _PAUSE['HUD_BLUEPRINT']
    await set_values(call_tool, defaults, {'IntroSkipWidgetClass': {'refPath': '%s.%s_C' % (path, SKIP)}})
    await _PAUSE['_compile'](call_tool, hud)
    return {'compiled': compiled, 'saved': [saved, unreal.EditorAssetLibrary.save_loaded_asset(hud, False)],
            'hud': await _PAUSE['_get'](call_tool, defaults, ['IntroSkipWidgetClass', 'PauseSettings', 'PlayerHUDWidgetClass'])}

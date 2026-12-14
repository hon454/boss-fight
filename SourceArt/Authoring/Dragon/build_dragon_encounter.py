# Builds the montages of the dragon's encounter states (docs/specs/archive/2026-12-14-dragon-combat-ai.md): Dormant, Awaken and Dead of
# ST_Dragon play them. Run it before build_dragon_statetree.py, which points the states at them.
# Run in the editor (execute_python):
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()   -> builds and saves the montages, returns their values
#
# The montages play the original clips. Their root does not move, so there is no root motion copy as the attacks have.
# Measured on 2026-12-14 (mean and maximum distance between the bones of two poses):
#   Stand    4.958 s  coiled and breathing. Its first and last pose are the first pose of Equip.
#   Equip   12.125 s  uncoils, rises and roars. Its last pose is the first pose of BattleReady, the idle clip of ABP_Dragon.
#   Death    7.083 s  starts in the first pose of BattleReady and ends on the ground.
#   sleep    5.125 s  not used: it lies down from standing to coiled. First against last pose: 806 cm mean, 3249 cm maximum.
import unreal

EAL = unreal.EditorAssetLibrary
CLIPS = '/Game/Fab/UltimateDragonBoss/Animations/AS_Dragon_'
MONTAGES = '/Game/_BossFight/Dragon/Montages'
# clip, auto blend out. Death has none: the montage stops on its last pose.
ENCOUNTER = [('Stand', True), ('Equip', True), ('Death', False)]


def montage(clip, auto_blend_out):
    name = 'AM_Dragon_' + clip
    path = MONTAGES + '/' + name
    if EAL.does_asset_exist(path):
        m = EAL.load_asset(path)
    else:
        seq = unreal.load_asset(CLIPS + clip)
        f = unreal.AnimMontageFactory()
        f.set_editor_property('source_animation', seq)
        f.set_editor_property('target_skeleton', seq.get_editor_property('skeleton'))
        m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MONTAGES, unreal.AnimMontage, f)
    m.set_editor_property('enable_auto_blend_out', auto_blend_out)
    return m


def build():
    res = {}
    for clip, auto_blend_out in ENCOUNTER:
        m = montage(clip, auto_blend_out)
        res[m.get_name()] = {
            'length': m.get_play_length(), 'auto_blend_out': m.get_editor_property('enable_auto_blend_out'),
            'blend_in': m.get_editor_property('blend_in').get_editor_property('blend_time'),
            'blend_out': m.get_editor_property('blend_out').get_editor_property('blend_time'),
            'slots': [str(t.get_editor_property('slot_name')) for t in m.get_editor_property('slot_anim_tracks')],
            'saved': EAL.save_loaded_asset(m, False)}
    return res

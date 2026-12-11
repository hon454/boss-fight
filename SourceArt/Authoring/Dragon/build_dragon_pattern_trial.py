# Trial montages for the two owned-clip patterns of the 2026-12-10 night (S3): front claw swipe (Skill2_1_Single) and spinning
# sweep (Skill4). Trial only: not a decision on question 12 (root motion flag) or on the attack spec.
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_pattern_trial.py', encoding='utf-8').read())
#   result = build_pattern_trial()
# Option A of question 12 (the Fab sequence's own flag) is not saved here: set it in memory during a take and reload afterwards.
# Option B: a copy of the sequence in Trial/ with enable_root_motion on, wrapped by its own montage.
import unreal

FAB_ANIM = '/Game/Fab/UltimateDragonBoss/Animations/'
TRIAL = '/Game/_BossFight/Dragon/Trial/Pattern'
SKELETON = '/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon_Skeleton'
CLIPS = ['AS_Dragon_Skill2_1_Single', 'AS_Dragon_Skill4']


def _montage(name, sequence):
    path = TRIAL + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property('source_animation', sequence)
    factory.set_editor_property('target_skeleton', unreal.load_asset(SKELETON))
    montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, TRIAL, unreal.AnimMontage, factory)
    unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
    return montage


def build_pattern_trial():
    made = {}
    for clip in CLIPS:
        source = unreal.load_asset(FAB_ANIM + clip)
        short = clip.replace('AS_Dragon_', '')
        # Option A: the montage wraps the Fab sequence (its flag stays off on disk).
        a = _montage('AM_Dragon_%s_FabSeq' % short, source)
        # Option B: a copy with the flag on.
        copy_path = TRIAL + '/' + clip + '_RootMotion'
        if not unreal.EditorAssetLibrary.does_asset_exist(copy_path):
            unreal.EditorAssetLibrary.duplicate_asset(FAB_ANIM + clip, copy_path)
        copy = unreal.load_asset(copy_path)
        copy.set_editor_property('enable_root_motion', True)
        unreal.EditorAssetLibrary.save_loaded_asset(copy, False)
        b = _montage('AM_Dragon_%s_Copy' % short, copy)
        made[short] = {'fab_seq_montage': a.get_path_name(), 'copy': copy.get_path_name(), 'copy_montage': b.get_path_name(),
                       'length': a.get_play_length(), 'fab_flag_on_disk': source.get_editor_property('enable_root_motion')}
    return made

# Removes the Soulslike Action RPG duplicates that the Essential Sword & Shield Animation clips replaced,
# the montage built on them, the Soulslike retarget research in Scratch, the BR and BL walk and jog duplicates
# that the lock-on strafe no longer uses, and the untracked trial folders.
# AS_Player_Idle is not in the list: duplicate_player_clips.py replaced it with the Essential Idle.
# Run in the editor with Tools\Editor.ps1 python after build_player_locomotion.py and build_player_dodge.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAnimation/remove_old_player_clips.py', encoding='utf-8').read())
#   result = remove_old_player_clips()
import unreal

CLIP_FOLDER = '/Game/_BossFight/Player/Animation'
TRIAL_FOLDERS = [CLIP_FOLDER + '/Trial', '/Game/_BossFight/Trial', '/Game/_BossFight/Scratch/PlayerAnim/A']

OLD_CLIPS = [
    'WalkForward', 'WalkForwardLeft', 'WalkForwardRight', 'WalkLeft', 'WalkRight', 'WalkBackLeft', 'WalkBackRight', 'WalkBackwards',
    'RunForward', 'RunForwardLeft', 'RunForwardRight', 'RunLeft', 'RunRight', 'RunBackLeft', 'RunBackRight', 'RunBack',
    'Sprint', 'Roll', 'StepBack',
    'Walk_Loop_BR', 'Walk_Loop_BL', 'Jog_Loop_BR', 'Jog_Loop_BL',
]
OLD_MONTAGES = ['AM_Player_DodgeRoll']


def remove_old_player_clips():
    assets = unreal.EditorAssetLibrary
    paths = ['%s/%s' % (CLIP_FOLDER, name) for name in OLD_MONTAGES] + ['%s/AS_Player_%s' % (CLIP_FOLDER, clip) for clip in OLD_CLIPS]
    removed = []
    blocked = {}
    for path in paths:
        if not assets.does_asset_exist(path):
            continue
        referencers = [str(r) for r in assets.find_package_referencers_for_asset(path, False) if str(r) not in paths]
        if referencers:
            blocked[path] = referencers
            continue
        if assets.delete_asset(path):
            removed.append(path)
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(TRIAL_FOLDERS, True)
    folders = {folder: bool(assets.does_directory_exist(folder) and assets.delete_directory(folder)) for folder in TRIAL_FOLDERS}
    return {'removed': removed, 'blocked': blocked, 'folders_removed': folders}

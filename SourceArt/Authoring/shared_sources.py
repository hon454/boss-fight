# Finds the source files that the build scripts read from outside the repository: clips, sounds and pictures that are not published.
# Plain Python without the unreal module, so that scripts run in the editor, in Blender and in system Python all use it.
# The shared folder is the environment variable BOSSFIGHT_SHARED, or BossFightShared beside the workspace that holds this file.
# The variable is read at every call, so a running editor sees a change in os.environ.
#   path = shared(['Clips/Dragon/RushCombo/fbx/AS_Dragon_RushCombo_v11A.fbx'])[0]
#   paths = generated(['MenuSounds/SW_UI_Menu_Open.wav', 'MenuSounds/SW_UI_Menu_Move.wav'])
# A script asks for all of its files before it changes the first asset. Missing files stop it with one error that names them all.
import os

# <workspace>/SourceArt/Authoring, and then beside the workspace. The same default is in Tools/lib/BossFightTools.ps1.
DEFAULT_SHARED_ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../BossFightShared'))
# The sources that the project's own tools and generative AI made, a folder for each asset.
GENERATED = 'Private/SourceArt/Generated/'


def shared_root():
    return (os.environ.get('BOSSFIGHT_SHARED') or DEFAULT_SHARED_ROOT).replace('\\', '/').rstrip('/')


def check(paths):
    """The same paths, when every file is there. The error names all that are not."""
    missing = sorted({path for path in paths if not os.path.isfile(path)})
    if missing:
        raise FileNotFoundError('missing source files (the shared folder is BOSSFIGHT_SHARED): ' + ', '.join(missing))
    return paths


def shared(names):
    """The full paths of files in the shared folder, in the order of names."""
    return check(['%s/%s' % (shared_root(), name) for name in names])


def generated(names):
    """The full paths of generated source files. names begin with the asset's folder."""
    return shared([GENERATED + name for name in names])


def generated_path(name):
    """The path of a folder or a file of the generated sources, whether it is there or not."""
    return '%s/%s%s' % (shared_root(), GENERATED, name)


def generated_folder(folder):
    """The same for a script that writes the sources: makes the folder."""
    path = generated_path(folder)
    os.makedirs(path, exist_ok=True)
    return path

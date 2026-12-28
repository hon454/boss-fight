# Builds the camera shake of the dragon's strikes on the ground (spec Q-054) in Content/_BossFight/Dragon: Cues/CS_Dragon_Impact. Four cues play it
# with their share and distances: GC_Dragon_ClawSlam and GC_Dragon_ClawSlamPress (build_dragon_slam_fx.py), GC_Dragon_RearingFireballsLanding
# (build_dragon_landing_fx.py) and GC_Dragon_FireballExplosion (build_dragon_patterns_phase1.py). Run this script before those.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()
# A rerun fills the same asset again.
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_dive_fx as dive

importlib.reload(dive)

SHAKE = 'CS_Dragon_Impact'

# --- Values. STRENGTH is how far the camera turns, as a share of the dive's shake, and the one value to change. The asset has it as its rotation
# amplitude multiplier. Below 1 the strikes stay weaker than the dive. The shake has no move, and is a single instance: a strike during the
# shake of another starts it over, so two never add up.
STRENGTH = 0.45
VALUES = {'duration': 0.45, 'blend_in_time': 0.02, 'blend_out_time': 0.4, 'single': True, **{axis: dive.SHAKE_VALUES[axis] for axis in ('pitch', 'yaw', 'roll')}}


def build(strength=STRENGTH):
    if not 0.0 < strength < 1.0:
        raise RuntimeError('the strength has to be between 0 and 1, the dive')
    return dive.intro.build_shake(dive.patterns.CUES, SHAKE, {**VALUES, 'rotation': strength})

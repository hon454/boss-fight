# Writes the dragon claw trail mask to the generated sources (shared_sources.py). Run with system Python (numpy, Pillow):
#   python SourceArt/Authoring/ClawTrail/make_claw_trail_mask.py
# The mask is the opacity of the sheet behind one claw.
# U (x) runs along the trail: 0 is the newest edge at the claw, 1 is the tail.
# V (y) runs across it: row 0 is the thumb's side. The claw's tip is near the last row.
import pathlib
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import shared_sources

WIDTH, HEIGHT = 512, 128
# The look (Q-057): a line that is sharp on the outside of the claw's tip and
# a faint veil behind it that fades first. width, margin: cm of sheet inside and past the tip, ClawSheetWidth and SheetMargin in
# build_claw_trail.py. line: cm the line reaches inside the tip at the claw and at the tail. cut: cm past the tip where nothing is left.
# reach: cm the veil reaches at the claw and when it is gone. fades: strength over the seconds since the claw passed, over the whole lifetime.
# Both start weak at the claw, or the sheet shows a straight end there. The veil is weak because the tone curve lifts it more than the line.
CLAW = dict(width=70.0, margin=10.0, line=(14.0, 5.0), cut=4.0, reach=(68.0, 40.0), lifetime=0.2,
    line_fade=((0.0, 0.2), (0.017, 0.87), (0.033, 1.0), (0.05, 0.93), (0.067, 0.86), (0.083, 0.71), (0.1, 0.64), (0.117, 0.55), (0.133, 0.43), (0.15, 0.35), (0.167, 0.27), (0.183, 0.14), (0.2, 0.0)),
    veil_fade=((0.0, 0.0), (0.017, 0.2), (0.033, 0.18), (0.05, 0.14), (0.067, 0.09), (0.083, 0.05), (0.1, 0.02), (0.117, 0.0)))


def smoothstep(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def claw(width, margin, line, cut, reach, lifetime, line_fade, veil_fade):
    u, v = np.meshgrid((np.arange(WIDTH) + 0.5) / WIDTH, (np.arange(HEIGHT) + 0.5) / HEIGHT)
    seconds = u * lifetime
    inside = width - v * (width + margin)  # cm from the tip toward the thumb, below 0 past the tip
    outside = smoothstep(-cut, 0.0, inside)
    thin = line[0] + (line[1] - line[0]) * u
    streak = np.where(inside > 0.0, np.exp(-(inside / thin) ** 2), 1.0) * np.interp(seconds, *zip(*line_fade))
    gone = veil_fade[-1][0]
    far = reach[0] + (reach[1] - reach[0]) * np.clip(seconds / gone, 0.0, 1.0)
    veil = (1.0 - smoothstep(0.35, 1.0, inside / far)) * np.interp(seconds, *zip(*veil_fade))
    return np.maximum(streak, veil) * outside


if __name__ == '__main__':
    path = shared_sources.generated_folder('ClawTrail') + '/T_Dragon_ClawTrail.png'
    Image.fromarray(np.round(np.clip(claw(**CLAW), 0.0, 1.0) * 255.0).astype(np.uint8), 'L').convert('RGB').save(path)
    print(path)

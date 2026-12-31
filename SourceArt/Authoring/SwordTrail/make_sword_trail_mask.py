# Writes the sword trail mask T_SwordTrail_Mask.png to the generated sources (shared_sources.py). Run with system Python (numpy, Pillow):
#   python SourceArt/Authoring/SwordTrail/make_sword_trail_mask.py
# U (x) runs along the ribbon: 0 is the newest edge at the blade, 1 is the tail. V (y) runs across the blade:
# row 0 is the hilt side, the last row is the tip side.
#   R  opacity. Covers the whole blade from just above the hilt to the tip, a little stronger toward the tip. Thin streaks run along U
#      and the tail breaks up into ragged ends instead of a straight fade.
#   G  tip edge line. A thin bright band just inside the tip edge.
import pathlib
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import shared_sources

WIDTH, HEIGHT = 256, 64
TAIL_POWER = 1.3        # how fast the sheet fades toward the tail
HILT_FADE = 0.05        # V below this fades to zero at the hilt
HILT_LEVEL = 0.75       # opacity at the hilt side relative to the tip side
STREAK = 0.25           # how deep the streaks along U cut into the sheet
RAGGED = 0.35           # how far, in U, the tail ends of different rows differ
SEED = 17
TIP_SOFTEN = 0.03       # V above 1 - this softens to zero at the tip edge
EDGE_CENTER = 0.93      # where the bright edge line sits across the blade
EDGE_WIDTH = 0.045


def smoothstep(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def build():
    u = (np.arange(WIDTH) + 0.5) / WIDTH
    v = (np.arange(HEIGHT) + 0.5) / HEIGHT
    uu, vv = np.meshgrid(u, v)
    rng = np.random.default_rng(SEED)
    rows = np.convolve(rng.random(HEIGHT + 4), np.ones(3) / 3.0, mode='same')[2:HEIGHT + 2]
    rows = (rows - rows.min()) / (rows.max() - rows.min())
    end = 1.0 - RAGGED * rows[:, None]  # where each row's tail reaches zero
    along = np.clip(1.0 - uu / end, 0.0, 1.0) ** TAIL_POWER
    streak = 1.0 - STREAK * (0.5 + 0.5 * np.sin(vv * 2.0 * np.pi * 9.0 + rows[:, None] * 3.0))
    across = (HILT_LEVEL + (1.0 - HILT_LEVEL) * vv) * smoothstep(0.0, HILT_FADE, vv) * (1.0 - smoothstep(1.0 - TIP_SOFTEN, 1.0, vv))
    opacity = along * across * streak
    edge = np.exp(-((vv - EDGE_CENTER) / EDGE_WIDTH) ** 2) * along ** 0.7
    rgb = np.zeros((HEIGHT, WIDTH, 3), dtype=np.float64)
    rgb[..., 0] = opacity
    rgb[..., 1] = edge
    return Image.fromarray(np.round(np.clip(rgb, 0.0, 1.0) * 255.0).astype(np.uint8), 'RGB')


if __name__ == '__main__':
    out = shared_sources.generated_folder('SwordTrail') + '/T_SwordTrail_Mask.png'
    build().save(out)
    print(out)

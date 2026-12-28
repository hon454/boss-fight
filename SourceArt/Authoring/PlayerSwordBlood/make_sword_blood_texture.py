# Computes T_Player_SwordBlood (Q-112). Step 1 of 2, see build_sword_blood.py. Run with system Python (numpy, scipy, Pillow):
#   python SourceArt/Authoring/PlayerSwordBlood/make_sword_blood_texture.py
# Writes the picture to context/out/build_sword_blood/. The same input gives the same bytes.
# u runs along the blade from the guard to the point, v across it. The upper half of the picture is one face of the blade, the lower half the other.
# R: 1 - the level at which the texel is bloody. The material parameter Blood Amount is that level, so thin blood goes first when it falls
# from 1 to 0. G is the thickness of the blood. B is empty.
import pathlib

import numpy as np
from PIL import Image
from scipy import ndimage

FOLDER = pathlib.Path(__file__).resolve().parents[3] / 'context/out/build_sword_blood'
LENGTH, WIDTH = 1024, 256
CM = (108 / LENGTH, 7 / WIDTH)      # START, END and HALF_WIDTH in build_sword_blood.py


def smooth(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0, 1)
    return t * t * (3 - 2 * t)


def noise(random, along, across):
    # 0 to 1, even spread. Sizes in cm.
    image = ndimage.gaussian_filter(random.randn(WIDTH, LENGTH), (across / CM[1], along / CM[0]), mode='reflect')
    order = image.ravel().argsort().argsort()
    return (order / order.size).reshape(image.shape)


def runs(random, count, start, reach):
    # Thin streams from the bloody part toward the guard, each with a drop at its end.
    u, v = np.meshgrid(np.arange(LENGTH) * CM[0], (np.arange(WIDTH) + 0.5) * CM[1])
    image = np.zeros((WIDTH, LENGTH))
    for _ in range(count):
        place, length, width = random.uniform(1.2, 5.8), random.uniform(*reach), random.uniform(0.16, 0.42)
        end = random.uniform(*start)
        way = place + 0.25 * np.sin(u / random.uniform(3, 7) + random.uniform(0, 6))
        inside = smooth(end - length - 1, end - length, u) * smooth(end + 2, end, u)
        drop = np.exp(-(((u - end + length) / 1.1) ** 2 + ((v - way) / (width * 1.7)) ** 2))
        image = np.maximum(image, np.maximum(inside * np.exp(-((v - way) / width) ** 2), drop))
    return image


def face(seed):
    random = np.random.RandomState(seed)
    u, v = np.meshgrid(np.linspace(0, 1, LENGTH), np.linspace(-1, 1, WIDTH))
    blade = np.interp(u, [0, 0.1, 0.35, 0.8, 0.9, 0.97, 1], [1.15, 1.1, 0.86, 0.72, 0.75, 0.45, 0.2])    # half width of the blade in half widths of the picture
    edge = np.clip(np.abs(v) / blade, 0, 1)
    smear, blot, grain = noise(random, 7, 0.45), noise(random, 1.6, 0.6), noise(random, 0.5, 0.2)
    mixed = 0.5 * smear + 0.33 * blot + 0.17 * grain
    # Coverage from 0 (clean) to 1: noise under it is bloody.
    cover = np.maximum(smooth(0.22, 0.50, u) * 0.68 + smooth(0.7, 1, u) * 0.18, smooth(0.6, 0.95, edge) * smooth(0.08, 0.35, u) * 0.62)
    blood = np.maximum(np.clip((cover - mixed) * 3.6, 0, 1), runs(random, 6, (30, 55), (8, 26)) * 0.8)
    random.rand(66)     # so that the streams below are the ones in the draft the user chose
    thick = np.clip(0.25 + 0.5 * blot + 0.35 * (grain - 0.5) + 0.5 * runs(random, 9, (20, 100), (10, 40)), 0, 1)
    return [blood, thick, np.zeros_like(blood)]


if __name__ == '__main__':
    FOLDER.mkdir(parents=True, exist_ok=True)
    pixels = np.dstack([np.concatenate(pair, 0) for pair in zip(face(3), face(8))])
    Image.fromarray(np.round(pixels * 255).astype(np.uint8)).save(FOLDER / 'T_Player_SwordBlood.png')
    print('coverage, %:', [round(100 * float((half[..., 0] > 0.06).mean())) for half in np.split(pixels, 2)])

# Cuts sheet A of the input icons into 20 icons, rubs out the letters drawn on the gamepad bases, and repaints every icon in three flat
# colours: fill, border and symbol. Runs without the engine: python -I build_input_icons.py [--source <png>] [--out <dir>] [--check <dir>].
#
# Q-017. The sheet is SourceArt/Generated/InputIcons/icons-A-source.png (GPT Image 2 through ElevenLabs; the prompt is prompt.md beside
# it). It holds 5 columns by 4 rows:
#   A, B, X, Y, Menu / LB, RB, LT, RT, View / left stick, right stick, LS, RS, d-pad / mouse left, mouse right, mouse move, mouse wheel,
#   blank key cap.
#
# How it works:
# - The background is a flat grey, about (96, 95, 95) on the sheet, not the #5a5a5a the spec guessed. An icon is a connected part that
#   differs from it by more than 25; its holes are filled, and its alpha comes from that outline alone. Alpha is never taken from the
#   distance to the grey, because the soft edge between a white symbol and the black fill passes through the grey.
# - Each pixel inside an icon is read as olive (warm: red minus blue), symbol (bright and grey) or fill (everything else). The nearest
#   of three colours would not do: the soft edge between white and black is closest to olive.
# - The letters are whole connected parts of the symbol mask, so they are rubbed out by dropping those parts (LETTER_PARTS). Nothing is
#   painted over them, so no trace of a letter can stay.
# - The icon is drawn again at UP times the sheet's size: the outline, a border of one width for all 20 icons measured from the sheet's
#   olive rings, the olive lines inside the mouse, and the symbols. Each takes one of the three colours measured on the sheet, and the
#   picture is boxed down to the texture's size (FACE_TEXTURE_HEIGHT). Colours other than the three are left only where two of them meet.
# - The sticks get their thumb disc back as a ring in the border colour, so they differ from the face buttons (user, 2026-12-21).
# - The d-pad is written out four times, one per direction (DPadUp, DPadDown, DPadLeft, DPadRight), with only that direction's arrow
#   left white and the other three rubbed out like the letters. The guide draws no letter over it (spec AC2).
# - All icons share one scale, so a border is as thick in one as in another. Each texture is the icon cut close and widened to a
#   multiple of four; the check pictures put every icon in the middle of one square cell. The key cap is drawn as a box; its corner
#   margins, as fractions of its texture, are in input_icons.json (key_cap_box.margin).
# - A colour other than the three away from where two of them meet stops the script (soft_edge_pixels_not_at_a_meeting).
#
# Writes SourceArt/UI/Icons/Input/T_UI_Input_<name>.png and input_icons.json, and the check pictures in context/out/build_input_icons/.
# SourceArt/**/*.png is ignored by git, so new PNGs there are added with git add -f.

import argparse
import json
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage as ndi

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
OUT_DIR = os.path.join(PROJECT, 'SourceArt', 'UI', 'Icons', 'Input')
SOURCE = os.path.join(PROJECT, 'SourceArt', 'Generated', 'InputIcons', 'icons-A-source.png')
CHECK_DIR = os.path.join(PROJECT, 'context', 'out', 'build_input_icons')

# Names in the sheet's reading order.
NAMES = [
    'A', 'B', 'X', 'Y', 'Menu',
    'LB', 'RB', 'LT', 'RT', 'View',
    'LeftStick', 'RightStick', 'LeftStickPress', 'RightStickPress', 'DPad',
    'MouseLeft', 'MouseRight', 'MouseMove', 'MouseWheel', 'KeyCap',
]
# Which white parts are letters. 'all' drops every part; 'below_top' keeps the topmost part (the press arrow) and drops the rest.
LETTER_PARTS = {
    'A': 'all', 'B': 'all', 'X': 'all', 'Y': 'all',
    'LB': 'all', 'RB': 'all', 'LT': 'all', 'RT': 'all',
    'LeftStick': 'all', 'RightStick': 'all',
    'LeftStickPress': 'below_top', 'RightStickPress': 'below_top',
}
STICKS = ('LeftStick', 'RightStick', 'LeftStickPress', 'RightStickPress')
# The d-pad's textures, each keeping the one arrow that points its way (row, column direction from the middle).
DPAD_DIRECTIONS = {'DPadUp': (-1, 0), 'DPadDown': (1, 0), 'DPadLeft': (0, -1), 'DPadRight': (0, 1)}
# The textures written, in the check pictures' order: the sheet's icons, with the d-pad as its four directions.
TEXTURES = NAMES[:NAMES.index('DPad')] + list(DPAD_DIRECTIONS) + NAMES[NAMES.index('DPad') + 1:]

UP = 4                   # drawing scale
ICON_THRESHOLD = 25.0    # difference from the background that starts an icon
WARM_OLIVE = 30.0        # red minus blue above which a pixel is olive
SYMBOL_LUMA = 130.0      # half way between the fill and the white
SYMBOL_WARM_MAX = 25.0
MIN_PART = 3             # smaller olive or white specks are noise
LINE_JOIN = 2.5          # gap, in sheet pixels, closed between an inner olive line and the ring
CELL_PAD = 3             # transparent pixels around the largest icon, at the texture's scale
# The texture's scale: a face button 80 px high, twice the guide's 40 px at 1080. The HUD draws textures with no mips and reads only
# the 2 x 2 texels around each screen pixel, so a 3.4 px ring at the sheet's scale breaks up when shrunk four or five times; at twice
# the screen size it is read whole at 1080 and pixel for pixel at 2160. The sheet's scale is written beside the checks for comparing.
FACE_TEXTURE_HEIGHT = 80
CHECK_ZOOM = 8


def _luma(img):
    return img.mean(-1)


def _warm(img):
    return img[..., 0] - img[..., 2]


def _upsample(mask_soft, shape_hi):
    # Bilinear, then a slight blur so the outline is smooth rather than stepped, then a cut at a half.
    hi = ndi.zoom(mask_soft.astype(np.float64), UP, order=1, mode='nearest')[:shape_hi[0], :shape_hi[1]]
    hi = ndi.gaussian_filter(hi, sigma=UP * 0.35)
    return hi > 0.5


def _parts(mask):
    lab, n = ndi.label(mask, structure=np.ones((3, 3)))
    return lab, n


def find_icons(sheet, bg):
    diff = np.abs(sheet - bg).max(-1)
    lab, n = _parts(diff > ICON_THRESHOLD)
    sizes = ndi.sum(np.ones_like(diff), lab, index=np.arange(1, n + 1))
    keep = [i + 1 for i, s in enumerate(sizes) if s > 500]
    if len(keep) != 20:
        raise RuntimeError(f'expected 20 icons on the sheet, found {len(keep)}')
    boxes = ndi.find_objects(lab)
    found = [(boxes[i - 1], i) for i in keep]
    # Rows first (by centre height, about 190 px apart), then columns.
    found.sort(key=lambda t: (round(((t[0][0].start + t[0][0].stop) / 2) / 190.0), (t[0][1].start + t[0][1].stop) / 2))
    return lab, diff, found


def measure_colours(sheet, lab, diff, found):
    luma, warm = _luma(sheet), _warm(sheet)
    inside = np.zeros(diff.shape, bool)
    for _, i in found:
        inside |= ndi.binary_fill_holes(lab == i)
    olive = inside & (warm > WARM_OLIVE)
    symbol = inside & (luma > SYMBOL_LUMA) & (warm < SYMBOL_WARM_MAX)
    fill = inside & ~olive & ~symbol
    # A colour's core: its pixels two away from any other colour, so the soft edges do not pull the median.
    core = lambda m: ndi.binary_erosion(m, iterations=2) & ndi.binary_erosion(inside, iterations=4)
    colours = {}
    for name, m in (('fill', fill), ('border', olive), ('symbol', symbol)):
        c = core(m)
        if name == 'border':
            c = ndi.binary_erosion(m, iterations=1) & inside  # the rings are about three pixels wide
        colours[name] = [int(round(v)) for v in np.median(sheet[c], 0)]
    return colours


def border_width(sheet, lab, found):
    # The outer olive ring's width: olive pixels near the outline over the outline's length, per icon.
    warm = _warm(sheet)
    widths = []
    for box, i in found:
        sil = ndi.binary_fill_holes(lab[box] == i)
        edt = ndi.distance_transform_edt(np.pad(sil, 1))[1:-1, 1:-1]
        # A soft olive pixel counts by how olive it is.
        weight = np.clip((warm[box] - 5.0) / (WARM_OLIVE * 1.8 - 5.0), 0, 1)
        outline = sil & ~ndi.binary_erosion(sil)
        widths.append(float((weight * (sil & (edt <= 8))).sum() / outline.sum()))
    return widths


def stick_ring_radius(sheet, sil, symbol):
    # The thumb disc's rim is the brightest ring of the dark grey between 40 % and 85 % of the radius.
    luma = _luma(sheet)
    ys, xs = np.nonzero(sil)
    cy, cx = ys.mean(), xs.mean()
    r_out = np.sqrt(sil.sum() / np.pi)
    yy, xx = np.indices(sil.shape)
    rr = np.hypot(yy - cy, xx - cx)
    use = sil & ~ndi.binary_dilation(symbol, iterations=2)
    radii = np.arange(int(r_out * 0.4), int(r_out * 0.85))
    prof = [luma[use & (np.abs(rr - r) < 0.5)].mean() for r in radii]
    return float(radii[int(np.argmax(prof))]), (cy, cx), float(r_out)


def build_icon(sheet, bg, lab, box, index, name, colours, width, scale, stick_ring=False, keep_direction=None):
    y0, y1, x0, x1 = box[0].start - 2, box[0].stop + 2, box[1].start - 2, box[1].stop + 2
    img = sheet[y0:y1, x0:x1]
    own = lab[y0:y1, x0:x1] == index
    luma, warm = _luma(img), _warm(img)
    diff = np.abs(img - bg).max(-1)

    sil_hard = ndi.binary_fill_holes(own)
    inner = ndi.binary_erosion(sil_hard, iterations=2)
    # Soft outline: the difference from the grey across the outer edge, solid inside.
    sil_soft = np.clip(diff / 55.0, 0, 1) * ndi.binary_dilation(sil_hard, iterations=1)
    sil_soft[inner] = 1.0

    symbol_hard = sil_hard & (luma > SYMBOL_LUMA) & (warm < SYMBOL_WARM_MAX)
    slab, sn = _parts(symbol_hard)
    sboxes = ndi.find_objects(slab)
    parts = [(k + 1, sboxes[k]) for k in range(sn) if (slab == k + 1).sum() >= MIN_PART]
    rule = LETTER_PARTS.get(name)
    if keep_direction:
        # Keep the part lying furthest the given way from the icon's middle.
        ys, xs = np.nonzero(sil_hard)
        cy, cx = ys.mean(), xs.mean()
        def reach(part):
            py, px = ndi.center_of_mass(slab == part)
            return (py - cy) * keep_direction[0] + (px - cx) * keep_direction[1]
        best = max(parts, key=lambda t: reach(t[0]))[0]
        drop = [k for k, _ in parts if k != best]
    elif rule == 'all':
        drop = [k for k, _ in parts]
    elif rule == 'below_top':
        top = min(parts, key=lambda t: t[1][0].start)[0]
        drop = [k for k, _ in parts if k != top]
    else:
        drop = []
    keep = [k for k, _ in parts if k not in drop]
    kept = np.isin(slab, keep)
    # Soft symbol: how far from the fill toward the white, within a pixel of a kept part.
    symbol_soft = np.clip((luma - colours['fill'][0]) / float(colours['symbol'][0] - colours['fill'][0]), 0, 1)
    symbol_soft *= ndi.binary_dilation(kept, iterations=1) & (warm < SYMBOL_WARM_MAX + 10)

    # Olive inside the icon, away from the outer ring: the mouse's button lines, the wheel's rim, the line on the mouse's top.
    edt_src = ndi.distance_transform_edt(np.pad(sil_hard, 1))[1:-1, 1:-1]
    olive_hard = sil_hard & (warm > WARM_OLIVE) & (edt_src > width + 2.0)
    olab, on = _parts(olive_hard)
    olive_hard = np.isin(olab, [k + 1 for k in range(on) if (olab == k + 1).sum() >= MIN_PART])
    olive_soft = np.clip((warm - 5.0) / (WARM_OLIVE * 1.8 - 5.0), 0, 1) * ndi.binary_dilation(olive_hard, iterations=1)

    shape_hi = (img.shape[0] * UP, img.shape[1] * UP)
    sil_hi = _upsample(sil_soft, shape_hi)
    edt_hi = ndi.distance_transform_edt(np.pad(sil_hi, 1))[1:-1, 1:-1]
    border_hi = sil_hi & (edt_hi <= width * UP)
    symbol_hi = _upsample(symbol_soft, shape_hi) & sil_hi & ~border_hi
    olive_hi = _upsample(olive_soft, shape_hi) & sil_hi
    if olive_hi.any():
        # The inner lines are about two sheet pixels wide, too thin to keep a solid pixel at the texture's scale. Draw them again along
        # their middle at the ring's width, so every olive line in the set is one width.
        depth = ndi.distance_transform_edt(np.pad(olive_hi, 1))[1:-1, 1:-1]
        middle = (depth >= 1) & (depth >= ndi.maximum_filter(depth, size=3))
        olive_hi = (ndi.distance_transform_edt(~middle) <= width * UP / 2.0) & sil_hi
        # The sheet draws a dark line between the inner olive lines and the ring, so the lines stop short of it. Closing the lines and
        # the ring together with a small disc joins them; only pixels near an inner line may change.
        r = int(round(LINE_JOIN * UP))
        disc = np.hypot(*np.indices((2 * r + 1, 2 * r + 1)) - r) <= r
        union = np.pad(olive_hi | border_hi, r)
        closed = ndi.binary_closing(union, structure=disc)[r:-r, r:-r]
        near = ndi.distance_transform_edt(~olive_hi) <= 2 * r
        olive_hi |= closed & near & sil_hi & ~border_hi & ~symbol_hi

    ring = None
    if stick_ring:
        radius, (cy, cx), r_out = stick_ring_radius(img, sil_hard, symbol_hard)
        yy, xx = np.indices(shape_hi)
        rr = np.hypot(yy - (cy + 0.5) * UP + 0.5, xx - (cx + 0.5) * UP + 0.5)
        olive_hi |= sil_hi & (np.abs(rr - radius * UP) <= width * UP / 2.0)
        ring = {'radius': radius, 'outer_radius': r_out}

    # 0 fill, 1 border, 2 symbol. The symbol goes over the inner olive (the arrow over a stick's ring).
    label_hi = np.zeros(shape_hi, np.uint8)
    label_hi[olive_hi] = 1
    label_hi[symbol_hi] = 2
    label_hi[border_hi] = 1
    palette = np.array([colours['fill'], colours['border'], colours['symbol']], np.float64)
    rgb_hi = palette[label_hi] * sil_hi[..., None]

    out_shape = (max(1, round(img.shape[0] * scale)), max(1, round(img.shape[1] * scale)))
    alpha = _shrink(sil_hi.astype(np.float64), out_shape)
    rgb_sum = np.dstack([_shrink(rgb_hi[..., c], out_shape) for c in range(3)])
    rgb = np.where(alpha[..., None] > 0, rgb_sum / np.maximum(alpha, 1e-9)[..., None], np.array(colours['border'], np.float64))
    # The label each final pixel mostly covers, for the colour check.
    votes = np.stack([_shrink(((label_hi == c) & sil_hi).astype(np.float64), out_shape) for c in range(3)], -1)
    label = np.where(alpha > 0, votes.argmax(-1), 255).astype(np.uint8)

    rgba = np.dstack([np.clip(np.round(rgb), 0, 255), np.clip(np.round(alpha * 255), 0, 255)]).astype(np.uint8)
    info = {'sheet_box': [int(x0), int(y0), int(x1), int(y1)], 'symbol_parts': len(parts), 'letter_parts_dropped': len(drop)}
    if ring:
        info['stick_ring'] = ring
    return rgba, label, info


def _shrink(hi, out_shape):
    # Area average from the drawing scale down to the texture's size.
    img = Image.fromarray(hi.astype(np.float32), 'F').resize((out_shape[1], out_shape[0]), Image.BOX)
    return np.asarray(img, np.float64)


def tight(rgba):
    ys, xs = np.nonzero(rgba[..., 3])
    return rgba[ys.min():ys.max() + 1, xs.min():xs.max() + 1]


def in_cell(rgba, size, fill_rgb):
    t = tight(rgba)
    cell = np.zeros((size, size, 4), np.uint8)
    cell[..., :3] = fill_rgb
    oy, ox = (size - t.shape[0]) // 2, (size - t.shape[1]) // 2
    cell[oy:oy + t.shape[0], ox:ox + t.shape[1]] = t
    return cell


def colour_check(rgba, colours):
    # Pixels whose colour is exactly one of the three, against pixels of any other colour (the soft edges). Every other colour must
    # sit within two pixels of where two of the three, or one of them and the transparent outside, meet.
    rgb, a = rgba[..., :3].astype(int), rgba[..., 3]
    exact = [np.all(rgb == np.array(c), -1) & (a == 255) for c in (colours['fill'], colours['border'], colours['symbol'])]
    regions = exact + [a == 0]
    other = (a > 0) & ~np.any(exact, 0)
    near = np.sum([ndi.binary_dilation(m, structure=np.ones((5, 5))) for m in regions], 0)
    stray = other & (near < 2)
    solid = (a == 255) & ~other
    return {
        'colours_in_opaque_solid_pixels': int(len(np.unique(rgb[solid], axis=0))),
        'opaque_pixels': int((a == 255).sum()),
        'soft_edge_pixels': int(other.sum()),
        'soft_edge_pixels_not_at_a_meeting': int(stray.sum()),
    }


def core_check(rgba, label, colours):
    # Each class shrunk past its soft edge holds exactly its one colour: two pixels for the fill and the symbols, one for the olive,
    # which is about two pixels wide in the texture.
    rgb = rgba[..., :3].astype(int)
    out = {}
    for c, name in enumerate(('fill', 'border', 'symbol')):
        core = ndi.binary_erosion(label == c, iterations=1 if name == 'border' else 2)
        u = np.unique(rgb[core & (rgba[..., 3] == 255)], axis=0)
        out[name] = [list(map(int, x)) for x in u]
    return out


def check_sheet(cells, background, zoom):
    size = cells[0].shape[0]
    sheet = np.zeros((-(-len(cells) // 5) * size, 5 * size, 3), np.float64)
    sheet[...] = background
    for i, cell in enumerate(cells):
        r, c = divmod(i, 5)
        a = cell[..., 3:4] / 255.0
        region = sheet[r * size:(r + 1) * size, c * size:(c + 1) * size]
        region[...] = cell[..., :3] * a + region * (1 - a)
    img = Image.fromarray(np.round(sheet).astype(np.uint8))
    return img.resize((img.width * zoom, img.height * zoom), Image.NEAREST)


def gpu_bilinear(rgba, scale):
    # What the HUD draws from a texture with no mips: each screen pixel reads the 2 x 2 texels around its centre, nothing wider.
    # PIL's resize filters across the whole footprint when it shrinks, which a GPU does not do.
    src = rgba.astype(np.float64) / 255.0
    pre = np.dstack([src[..., :3] * src[..., 3:4], src[..., 3]])
    h, w = max(1, round(rgba.shape[0] * scale)), max(1, round(rgba.shape[1] * scale))
    yy, xx = np.indices((h, w)).astype(np.float64)
    ys, xs = (yy + 0.5) / scale - 0.5, (xx + 0.5) / scale - 0.5
    out = np.dstack([ndi.map_coordinates(pre[..., c], [ys, xs], order=1, mode='constant', cval=0.0) for c in range(4)])
    a = out[..., 3:4]
    rgb = np.where(a > 0, out[..., :3] / np.maximum(a, 1e-9), 0)
    return np.round(np.dstack([rgb, a]) * 255).astype(np.uint8)


def actual_size_strip(cells, background, scale, row_height):
    # Every cell shrunk by one scale, as the guide would draw them, on one row with the 44 px row pitch marked by its height.
    pics = [Image.fromarray(gpu_bilinear(c, scale)) for c in cells]
    pad = 6
    height = max(row_height, max(p.height for p in pics))
    strip = Image.new('RGB', (sum(p.width for p in pics) + pad * (len(pics) + 1), height + 2 * pad), background)
    x = pad
    for p in pics:
        strip.paste(p, (x, pad + (height - p.height) // 2), p)
        x += p.width + pad
    return strip


def preview_rows(cells, background, size, face_height):
    # Two ways to read AC2's 40 px: the whole cell is 40 px high, or the face button is. At 1080 and at 720 (two thirds).
    rows = []
    for label_scale in (40.0 / size, 40.0 / face_height):
        for res in (1.0, 2.0 / 3.0):
            rows.append(actual_size_strip(cells, background, label_scale * res, round(44 * res)))
    w = max(r.width for r in rows)
    out = Image.new('RGB', (w, sum(r.height for r in rows) + 4 * (len(rows) - 1)), (128, 128, 128))
    y = 0
    for r in rows:
        out.paste(r, (0, y))
        y += r.height + 4
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--source', default=SOURCE)
    ap.add_argument('--out', default=OUT_DIR)
    ap.add_argument('--check', default=CHECK_DIR)
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)

    sheet = np.asarray(Image.open(args.source).convert('RGB')).astype(np.float64)
    edge = np.concatenate([sheet[:20].reshape(-1, 3), sheet[-20:].reshape(-1, 3), sheet[:, :20].reshape(-1, 3), sheet[:, -20:].reshape(-1, 3)])
    bg = np.median(edge, 0)
    lab, diff, found = find_icons(sheet, bg)
    colours = measure_colours(sheet, lab, diff, found)
    widths = border_width(sheet, lab, found)
    width = float(np.median(widths))

    face_on_sheet = found[0][0][0].stop - found[0][0][0].start
    texture_scale = FACE_TEXTURE_HEIGHT / float(face_on_sheet)
    dark, light = (16, 16, 18), (232, 232, 228)

    report = {
        'source': os.path.relpath(args.source, PROJECT).replace('\\', '/'),
        'background_measured': [round(float(v), 1) for v in bg],
        'colours': colours,
        'outer_border_width_px_on_sheet': round(width, 2),
        'outer_border_widths_per_icon': {n: round(w, 2) for n, w in zip(NAMES, widths)},
        'draw_scale': UP,
        'texture_scale': round(texture_scale, 4),
        'outer_border_width_px_in_texture': round(width * texture_scale, 2),
    }
    texture = export(sheet, bg, lab, found, colours, width, widths, texture_scale, args.out, args.check, report)
    sheet_scale = export(sheet, bg, lab, found, colours, width, widths, 1.0, None, os.path.join(args.check, 'sheet-scale'), {})

    # Actual size: each set shrunk as the HUD would, the two readings of AC2's 40 px, at 1080 and 720.
    for tag, bgc in (('dark', dark), ('light', light)):
        for set_name, (cells, size, face) in (('texture', texture), ('sheet-scale', sheet_scale)):
            preview = preview_rows(cells, bgc, size, face)
            preview.save(os.path.join(args.check, f'icons-actual-{set_name}-{tag}.png'))
            preview.resize((preview.width * 4, preview.height * 4), Image.NEAREST).save(
                os.path.join(args.check, f'icons-actual-{set_name}-x4-{tag}.png'))

    with open(os.path.join(args.out, 'input_icons.json'), 'w', encoding='utf-8') as f:
        json.dump(report, f, indent=1)
    with open(os.path.join(args.check, 'measure.json'), 'w', encoding='utf-8') as f:
        json.dump(report, f, indent=1)
    print(json.dumps({k: report[k] for k in ('background_measured', 'colours', 'outer_border_width_px_on_sheet', 'texture_scale',
                                             'outer_border_width_px_in_texture', 'cell_size', 'key_cap_box')}))
    for n, i in report['icons'].items():
        print(n, i['size'], i['symbol_parts'], i['letter_parts_dropped'], i['colour_check'], {k: len(v) for k, v in i['class_cores'].items()})
    return 0


def padded(rgba, multiple=4):
    # The icon cut to its outline, then widened with transparent pixels to a multiple of four on each side, the block size of the
    # texture compression. The extra pixels are split evenly, so the icon stays in the middle.
    t = tight(rgba)
    h, w = t.shape[:2]
    H, W = -(-h // multiple) * multiple, -(-w // multiple) * multiple
    out = np.zeros((H, W, 4), np.uint8)
    oy, ox = (H - h) // 2, (W - w) // 2
    out[oy:oy + h, ox:ox + w] = t
    return out, (int(ox), int(oy), int(w), int(h))


def export(sheet, bg, lab, found, colours, width, widths, scale, out_dir, check_dir, report):
    # Builds the 20 icons at one scale, writes them (out_dir None writes only the checks) and their check pictures. The sticks carry their
    # thumb disc again as a ring in the border colour (the user's choice B, 2026-12-21), so they differ from the face buttons.
    os.makedirs(os.path.join(check_dir, 'zoom'), exist_ok=True)
    dark, light = (16, 16, 18), (232, 232, 228)
    icons, labels, infos = [], [], {}
    for name in TEXTURES:
        sheet_name = 'DPad' if name in DPAD_DIRECTIONS else name
        box, index = found[NAMES.index(sheet_name)]
        rgba, label, info = build_icon(sheet, bg, lab, box, index, sheet_name, colours, width, scale, stick_ring=name in STICKS,
                                       keep_direction=DPAD_DIRECTIONS.get(name))
        icons.append(rgba)
        labels.append(label)
        info['outer_border_width_on_sheet'] = round(widths[NAMES.index(sheet_name)], 2)
        infos[name] = info

    size = max(max(tight(i).shape[:2]) for i in icons) + 2 * CELL_PAD
    size += size % 2
    cells = [in_cell(i, size, colours['border']) for i in icons]
    for name, cell, rgba, label in zip(TEXTURES, cells, icons, labels):
        texture, visible = padded(rgba)
        if out_dir:
            # The texture is the icon cut close; the square cells are for the check pictures, where every icon is at one scale.
            texture_rgb = texture.copy()
            texture_rgb[texture[..., 3] == 0, :3] = colours['border']
            Image.fromarray(texture_rgb).save(os.path.join(out_dir, f'T_UI_Input_{name}.png'))
        infos[name]['size'] = [visible[2], visible[3]]
        infos[name]['texture_size'] = [int(texture.shape[1]), int(texture.shape[0])]
        infos[name]['visible_box_in_texture'] = list(visible)
        infos[name]['colour_check'] = colour_check(cell, colours)
        if out_dir and infos[name]['colour_check']['soft_edge_pixels_not_at_a_meeting']:
            raise RuntimeError(f'{name}: colours other than the three away from where two meet: {infos[name]["colour_check"]}')
        infos[name]['class_cores'] = core_check(rgba, label, colours)
    key = tight(icons[TEXTURES.index('KeyCap')])
    # The key cap's corner, for drawing it as a box: the first row from the top that is solid across all but its rounding.
    key_alpha = key[..., 3] == 255
    corner = next(r for r in range(key.shape[0]) if key_alpha[r, :].sum() >= key.shape[1] - 2)
    # The box margins as fractions of the texture, which pads the key cap: the padding, the rounding and one pixel more, so the stretched
    # middle never holds a curve.
    kx, ky, _, _ = infos['KeyCap']['visible_box_in_texture']
    kw, kh = infos['KeyCap']['texture_size']
    report['cell_size'] = size
    report['key_cap_box'] = {'size': [int(key.shape[1]), int(key.shape[0])], 'corner_rows': int(corner),
                             'margin': {'left': round((kx + corner + 1) / kw, 4), 'top': round((ky + corner + 1) / kh, 4),
                                        'right': round((kw - kx - key.shape[1] + corner + 1) / kw, 4),
                                        'bottom': round((kh - ky - key.shape[0] + corner + 1) / kh, 4)}}
    report['icons'] = infos

    check_sheet(cells, dark, CHECK_ZOOM).save(os.path.join(check_dir, 'icons-x8-dark.png'))
    check_sheet(cells, light, CHECK_ZOOM).save(os.path.join(check_dir, 'icons-x8-light.png'))
    for name, cell in zip(TEXTURES, cells):
        for tag, bgc in (('dark', dark), ('light', light)):
            z = check_sheet([cell], bgc, CHECK_ZOOM).crop((0, 0, size * CHECK_ZOOM, size * CHECK_ZOOM))
            z.save(os.path.join(check_dir, 'zoom', f'{name}-{tag}.png'))
        # The sheet's own crop, for comparing.
        x0, y0, x1, y1 = infos[name]['sheet_box']
        Image.fromarray(sheet[y0:y1, x0:x1].astype(np.uint8)).resize(((x1 - x0) * CHECK_ZOOM, (y1 - y0) * CHECK_ZOOM), Image.NEAREST).save(
            os.path.join(check_dir, 'zoom', f'{name}-sheet.png'))
    return cells, size, infos['A']['size'][1]


if __name__ == '__main__':
    sys.exit(main())

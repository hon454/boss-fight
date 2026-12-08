# Builds review media from capture.py videos, outside the editor (ffmpeg on PATH, Pillow).
#   python compose.py compare BEFORE.mp4 AFTER.mp4 --ac AC10 --move run --view side --title "..." --caption "..."
#   python compose.py still VIDEO.mp4 --at 1.2 --out still.png [--square]
#   python compose.py sheet VIDEO.mp4 --start 0.5 --step 0.1 --count 8 --out sheet.png [--square]
# --square keeps only the centre square (side = video height), as a viewer that crops the video to a square shows it.
# Times are game seconds from the first input press, read from the JSON that capture.py writes next to each video.
import argparse
import json
import os
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

FONT_PATH = 'C:/Windows/Fonts/malgun.ttf'
FONT_BOLD_PATH = 'C:/Windows/Fonts/malgunbd.ttf'
OUTPUT_FPS = 60
PANEL_WIDTH = 960
TITLE_HEIGHT = 56
LABEL_HEIGHT = 34
CAPTION_HEIGHT = 44
SHEET_TILE_WIDTH = 480
BACKGROUND = (24, 24, 24)
TEXT = (240, 240, 240)
ACCENT = (255, 214, 90)


def font(size, bold=False):
    path = FONT_BOLD_PATH if bold and os.path.exists(FONT_BOLD_PATH) else FONT_PATH
    return ImageFont.truetype(path, size)


def sidecar(video):
    path = os.path.splitext(video)[0] + '.json'
    if not os.path.exists(path):
        raise SystemExit('no capture JSON next to %s' % video)
    return json.load(open(path))


class Clip:
    def __init__(self, video):
        self.video = video
        self.info = sidecar(video)
        self.dilation = self.info['dilation']
        self.input_start = self.info['input_start_game_in_video']
        times = self.info['frame_game_times']
        self.game_length = times[-1] if times else 0.0
        self.width, self.height = self.info.get('output_size') or (self.info['recording']['width'], self.info['recording']['height'])

    def frames(self, game_from, game_to, play_dilation, width):
        p_start = max(0.0, game_from / self.dilation)
        k = self.dilation / play_dilation
        height = int(round(self.height * width / self.width / 2.0)) * 2
        out_len = (game_to - game_from) / play_dilation
        cmd = ['ffmpeg', '-v', 'error', '-i', self.video, '-vf',
               'trim=start=%.5f,setpts=(PTS-STARTPTS)*%.6f,fps=%d,scale=%d:%d:flags=lanczos' % (p_start, k, OUTPUT_FPS, width, height),
               '-t', '%.5f' % out_len, '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']
        proc = subprocess.Popen(cmd, stdout=subprocess.PIPE)
        size = width * height * 3
        while True:
            buf = proc.stdout.read(size)
            if len(buf) < size:
                break
            yield Image.frombytes('RGB', (width, height), buf)
        proc.wait()


def encoder(path, size):
    return subprocess.Popen(['ffmpeg', '-y', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '%dx%d' % size,
                             '-r', str(OUTPUT_FPS), '-i', '-', '-c:v', 'libx264', '-crf', '18', '-pix_fmt', 'yuv420p', path],
                            stdin=subprocess.PIPE)


def compare(before, after, out, title, label_before, label_after, caption):
    a, b = Clip(before), Clip(after)
    play = a.dilation
    lead = min(a.input_start, b.input_start)
    length = min(a.game_length - (a.input_start - lead), b.game_length - (b.input_start - lead))
    fa = a.frames(a.input_start - lead, a.input_start - lead + length, play, PANEL_WIDTH)
    fb = b.frames(b.input_start - lead, b.input_start - lead + length, play, PANEL_WIDTH)
    first_a = next(fa)
    ph = first_a.height
    size = (PANEL_WIDTH * 2, TITLE_HEIGHT + LABEL_HEIGHT + ph + CAPTION_HEIGHT)
    size = (size[0], size[1] + size[1] % 2)
    f_title, f_label, f_caption = font(28, True), font(20), font(20)
    enc = encoder(out, size)
    n = 0

    def frame_pairs():
        yield first_a, next(fb)
        for x, y in zip(fa, fb):
            yield x, y

    for ia, ib in frame_pairs():
        canvas = Image.new('RGB', size, BACKGROUND)
        d = ImageDraw.Draw(canvas)
        d.text((16, 12), title, fill=TEXT, font=f_title)
        game_t = n / OUTPUT_FPS * play - lead
        stamp = '게임 시간 %+.2f s%s' % (game_t, '  (%.2f배 재생)' % play if play != 1.0 else '')
        sw = d.textlength(stamp, font=f_label)
        d.text((size[0] - sw - 16, 18), stamp, fill=ACCENT, font=f_label)
        y0 = TITLE_HEIGHT
        d.text((16, y0 + 5), label_before or '이전', fill=TEXT, font=f_label)
        d.text((PANEL_WIDTH + 16, y0 + 5), label_after or '이후', fill=TEXT, font=f_label)
        canvas.paste(ia, (0, y0 + LABEL_HEIGHT))
        canvas.paste(ib, (PANEL_WIDTH, y0 + LABEL_HEIGHT))
        d.line([(PANEL_WIDTH, y0), (PANEL_WIDTH, y0 + LABEL_HEIGHT + ph)], fill=BACKGROUND, width=4)
        d.text((16, y0 + LABEL_HEIGHT + ph + 9), caption, fill=TEXT, font=f_caption)
        enc.stdin.write(canvas.tobytes())
        n += 1
    enc.stdin.close()
    enc.wait()
    return {'out': out, 'frames': n, 'seconds': n / OUTPUT_FPS, 'game_seconds': length}


def _frame_at(clip, game_t, width):
    g = clip.input_start + game_t
    if g < 0 or g > clip.game_length:
        raise SystemExit('time %.3f is outside the video (%.3f..%.3f)' % (game_t, -clip.input_start, clip.game_length - clip.input_start))
    p = g / clip.dilation
    height = int(round(clip.height * width / clip.width / 2.0)) * 2
    cmd = ['ffmpeg', '-v', 'error', '-i', clip.video, '-vf', 'trim=start=%.5f,scale=%d:%d:flags=lanczos' % (p, width, height),
           '-frames:v', '1', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']
    buf = subprocess.run(cmd, stdout=subprocess.PIPE, check=True).stdout
    return Image.frombytes('RGB', (width, height), buf[:width * height * 3])


def _square(im):
    x0 = (im.width - im.height) // 2
    return im.crop((x0, 0, x0 + im.height, im.height)) if x0 > 0 else im


def still(video, at, out, label=None, square=False):
    clip = Clip(video)
    im = _frame_at(clip, at, clip.width)
    if square:
        im = _square(im)
    d = ImageDraw.Draw(im)
    text = (label + '  ' if label else '') + '게임 시간 %+.2f s' % at
    f = font(22)
    d.rectangle([0, 0, d.textlength(text, font=f) + 20, 36], fill=BACKGROUND)
    d.text((10, 4), text, fill=ACCENT, font=f)
    im.save(out)
    return {'out': out, 'size': im.size}


def sheet(video, start, step, count, out, label=None, square=False):
    clip = Clip(video)
    if square:
        width = int(round(clip.width * SHEET_TILE_WIDTH / clip.height / 2.0)) * 2
        tiles = [_square(_frame_at(clip, start + i * step, width)) for i in range(count)]
    else:
        tiles = [_frame_at(clip, start + i * step, SHEET_TILE_WIDTH) for i in range(count)]
    h = tiles[0].height
    head = 34 if label else 0
    canvas = Image.new('RGB', (SHEET_TILE_WIDTH * count, h + head + 28), BACKGROUND)
    d = ImageDraw.Draw(canvas)
    f = font(18)
    if label:
        d.text((10, 6), label, fill=TEXT, font=font(20))
    for i, t in enumerate(tiles):
        canvas.paste(t, (i * SHEET_TILE_WIDTH, head))
        d.text((i * SHEET_TILE_WIDTH + 8, head + h + 4), '%+.2f s' % (start + i * step), fill=ACCENT, font=f)
    canvas.save(out)
    return {'out': out, 'size': canvas.size}


def main(argv=None):
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='cmd', required=True)
    c = sub.add_parser('compare')
    c.add_argument('before')
    c.add_argument('after')
    c.add_argument('--ac', required=True)
    c.add_argument('--move', required=True)
    c.add_argument('--view', required=True)
    c.add_argument('--title', required=True)
    c.add_argument('--caption', required=True)
    c.add_argument('--label-before', default='')
    c.add_argument('--label-after', default='')
    c.add_argument('--out-dir')
    s = sub.add_parser('still')
    s.add_argument('video')
    s.add_argument('--at', type=float, required=True)
    s.add_argument('--out', required=True)
    s.add_argument('--label')
    s.add_argument('--square', action='store_true')
    h = sub.add_parser('sheet')
    h.add_argument('video')
    h.add_argument('--start', type=float, required=True)
    h.add_argument('--step', type=float, required=True)
    h.add_argument('--count', type=int, required=True)
    h.add_argument('--out', required=True)
    h.add_argument('--label')
    h.add_argument('--square', action='store_true')
    a = ap.parse_args(argv)
    if a.cmd == 'compare':
        out_dir = a.out_dir or os.path.dirname(os.path.abspath(a.after))
        out = os.path.join(out_dir, '%s_before_after_%s_%s.mp4' % (a.ac, a.move, a.view))
        r = compare(a.before, a.after, out, a.title, a.label_before, a.label_after, a.caption)
    elif a.cmd == 'still':
        r = still(a.video, a.at, a.out, a.label, a.square)
    else:
        r = sheet(a.video, a.start, a.step, a.count, a.out, a.label, a.square)
    print(json.dumps(r, ensure_ascii=False))


if __name__ == '__main__':
    main()

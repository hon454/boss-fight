# Makes the sounds of an unguarded blow on the player from the raw takes in PlayerHit/raw of the generated sources (shared_sources.py): three waves for each hit grade.
# Run in a shell, with ffmpeg on the path and numpy and scipy in Python:
#   python SourceArt/Authoring/PlayerHit/process_player_hit_audio.py
# It writes SW_Player_Hit_<Grade>_<nn>.wav to PlayerHit and prints the measured values. build_player_hit_sfx.py imports the waves.
#
# Each wave is an armor impact, a short low tone under it and a pain voice after it. The user chose the 01 of every grade by ear on 2026-12-29
# (Q-151), with its loudness, its low tone and its voice. The others get the same steps, so every value below belongs to that choice.
# The files have the level at which the game plays them: build_player_hit_sfx.py gives them the volume 1.
import pathlib
import subprocess
import sys

import numpy as np
from scipy.io import wavfile
from scipy.signal import lfilter, resample_poly

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import shared_sources

ROOT = pathlib.Path(shared_sources.generated_path('PlayerHit'))
RATE = 48000

# loudness: the loudest 0.1 s of the wave, K-weighted, in dB. low_tone: dB against the impact. voice_ms: where the voice starts.
GRADES = {
    'Stagger': {'loudness': -14.82, 'low_tone': -12.0, 'voice_ms': 80},
    'SmallBlow': {'loudness': -13.12, 'low_tone': -9.0, 'voice_ms': 90},
    'LargeBlow': {'loudness': -11.22, 'low_tone': -6.0, 'voice_ms': 100},
}
# (impact, its speed, voice, its speed). The speed changes the pitch: 0.95 is 5% slower and lower. The takes left out ring like a blade or a bell
# (heavy/v1) or crack like a shell (light/v1, light/v4), told by ear against the 01.
VARIATIONS = {
    'Stagger': [('light/v3', 1.0, 'grunt/light/v1', 1.0), ('light/v2', 1.0, 'grunt/light/v3', 1.0), ('light/v3', 0.95, 'grunt/light/v2', 1.0)],
    'SmallBlow': [('heavy/v2', 1.0, 'grunt/pain/v3', 1.0), ('heavy/v4', 1.0, 'grunt/pain/v3', 1.03), ('heavy/v2', 0.95, 'grunt/pain/v3', 0.95)],
    'LargeBlow': [('heavy/v3', 1.0, 'grunt/heavy/v3', 1.0), ('heavy/v4', 1.0, 'grunt/heavy/v3', 1.03), ('heavy/v3', 0.95, 'grunt/heavy/v3', 0.95)],
}
CEILING = 0.89


def samples(ms):
    return int(ms * RATE / 1000)


def gain(db):
    return 10 ** (db / 20)


def decibels(value):
    return 20 * np.log10(max(float(value), 1e-9))


def k_weighted(x):
    x = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], x)
    return lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], x)


def loudest(x, step=1):
    # the mean square of the loudest 0.1 s
    n = samples(100)
    total = np.cumsum(np.concatenate([[0.0], np.pad(x, (0, n)) ** 2]))
    starts = np.arange(0, len(total) - n, step)
    return ((total[starts + n] - total[starts]) / n).max()


def loudness(x):
    return -0.691 + 10 * np.log10(loudest(k_weighted(x), samples(5)) + 1e-12)


def envelope(x, ms):
    n = samples(ms)
    return np.sqrt(np.convolve(x ** 2, np.ones(n) / n, 'same'))


def read_take(name, speed):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', str(ROOT / 'raw' / (name + '.mp3')), '-ac', '1', '-ar', str(RATE), '-f', 'f32le', '-'],
                         check=True, capture_output=True).stdout
    take = np.frombuffer(raw, np.float32).astype(float)
    return take if speed == 1.0 else resample_poly(take, 100, round(100 * speed))


def cut_to_onset(take):
    # starts 2 ms before the take first comes within 16 dB of its peak, at a loudness of 0
    level = envelope(take, 2)
    start = max(0, int(np.argmax(level > level.max() * gain(-16))) - samples(2))
    out = take[start:].copy()
    out[:samples(1)] *= np.linspace(0, 1, samples(1))
    return out / gain(loudness(out))


def punch(impact):
    # the first 20 ms stay and the rest goes down 5 dB by 40 ms, so the blow is loudest where it starts
    ms = np.arange(len(impact)) * 1000 / RATE
    return impact * gain(-5 * np.clip((ms - 20) / 20, 0, 1))


def low_tone(level):
    # 0.12 s that falls from 120 Hz to 60 Hz. level: its loudest 0.1 s, unweighted, in dB
    t = np.arange(samples(120)) / RATE
    tone = np.sin(2 * np.pi * np.cumsum(60 + 60 * np.exp(-t / 0.03)) / RATE)
    tone *= np.exp(-t / 0.045) * np.minimum(t / 0.003, 1) * np.minimum((0.12 - t) / 0.02, 1)
    return tone * gain(level - 10 * np.log10(loudest(tone)))


def add(*parts):
    out = np.zeros(max(start + len(x) for x, start in parts))
    for x, start in parts:
        out[start:start + len(x)] += x
    return out


def under_ceiling(x):
    # nothing changes under 70% of the ceiling; the rest bends under it
    knee = 0.7 * CEILING
    size = np.abs(x)
    return np.where(size <= knee, x, np.sign(x) * (knee + (CEILING - knee) * np.tanh((size - knee) / (CEILING - knee))))


def make(grade, impact, impact_speed, voice, voice_speed):
    values = GRADES[grade]
    armor = punch(cut_to_onset(read_take(impact, impact_speed)))
    armor /= gain(loudness(armor))
    blow = add((armor, 0), (low_tone(10 * np.log10(loudest(armor)) + values['low_tone']), 0))
    cry = cut_to_onset(read_take(voice, voice_speed))
    mix = add((blow, 0), (cry, samples(values['voice_ms'])))
    level = gain(values['loudness'] - loudness(mix))
    for _ in range(12):
        level *= gain(values['loudness'] - loudness(under_ceiling(mix * level)))
    wave = under_ceiling(mix * level)
    # ends where it stays under -56 dBFS
    wave = wave[:np.nonzero(envelope(wave, 10) > gain(-50) / 2)[0][-1] + 1].copy()
    fade = samples(30)
    wave[-fade:] *= np.linspace(1, 0, fade)
    blow *= level
    spectrum = np.abs(np.fft.rfft(wave)) ** 2
    low = spectrum[np.fft.rfftfreq(len(wave), 1 / RATE) < 150].sum() / spectrum.sum()
    return wave, {
        'first 10 ms': decibels(np.sqrt(np.mean(blow[:samples(10)] ** 2))), 'first 40 ms': decibels(np.sqrt(np.mean(wave[:samples(40)] ** 2))),
        'impact peak ms': np.argmax(np.abs(blow)) * 1000 / RATE, 'loudest 0.1 s': loudness(wave), 'impact': loudness(blow), 'voice': loudness(cry * level),
        'under 150 Hz': 10 * np.log10(low), 'peak': decibels(np.abs(wave).max()), 'bent': decibels(np.abs(mix * level).max()) - decibels(np.abs(wave).max()),
        'seconds': len(wave) / RATE}


def main():
    shared_sources.generated(['PlayerHit/raw/%s.mp3' % take for variations in VARIATIONS.values() for impact, _, voice, _ in variations for take in (impact, voice)])
    for grade, variations in VARIATIONS.items():
        for number, takes in enumerate(variations, 1):
            wave, measured = make(grade, *takes)
            name = 'SW_Player_Hit_%s_%02d' % (grade, number)
            wavfile.write(ROOT / (name + '.wav'), RATE, np.round(wave * 32767).astype(np.int16))
            print(name, *takes, '|', ', '.join('%s %.1f' % item if item[0] != 'seconds' else 'seconds %.3f' % item[1] for item in measured.items()))


if __name__ == '__main__':
    main()

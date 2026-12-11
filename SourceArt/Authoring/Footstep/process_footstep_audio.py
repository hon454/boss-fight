# Trims the ElevenLabs footstep downloads for import. Run with the system Python from the repository root:
#   python SourceArt/Authoring/Footstep/process_footstep_audio.py
# Reads SourceArt/Generated/PlayerFootstep/raw/<Cell>_v<n>.wav and writes processed/SW_Player_Footstep_<Cell>_<nn>.wav plus
# processed/measurements.json. Each file is mixed to mono, has leading and trailing silence below SILENCE_DB removed, gets a
# FADE_OUT_SECONDS fade, and is scaled so its peak sits at the target of its strength. Heavy aims at -1.1dBFS to leave room
# for 16-bit rounding under the -1dBFS limit. The targets keep Light quieter than
# Heavy because the cue applies one volume per layer. Spec 2026-12-11-knight-footstep-vfx-sfx AC8: lead silence <= 10ms,
# peak <= -1dBFS.
import json
import pathlib
import re
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[3]
RAW = ROOT / 'SourceArt/Generated/PlayerFootstep/raw'
PROCESSED = ROOT / 'SourceArt/Generated/PlayerFootstep/processed'

SILENCE_DB = -50
FADE_OUT_SECONDS = 0.03
PEAK_TARGET_DB = {'Heavy': -1.1, 'Medium': -4.0, 'Light': -7.0}
PEAK_LIMIT_DB = -1.0
SAMPLE_RATE = 48000


def _run(args):
    return subprocess.run(args, capture_output=True, text=True, check=True)


def _peak_db(path):
    # astats gives the peak to 0.001dB. volumedetect rounds to 0.1dB, which let 16-bit files land just above -1dBFS.
    output = _run(['ffmpeg', '-hide_banner', '-i', str(path), '-af', 'astats=measure_perchannel=none:measure_overall=Peak_level', '-f', 'null', '-']).stderr
    return float(re.findall(r'Peak level dB: (-?[\d.]+|-inf)', output)[-1])


def _lead_silence_seconds(path):
    output = _run(['ffmpeg', '-hide_banner', '-i', str(path), '-af', 'silencedetect=noise=%ddB:d=0.001' % SILENCE_DB, '-f', 'null', '-']).stderr
    start = re.search(r'silence_start: (-?[\d.e-]+)', output)
    end = re.search(r'silence_end: ([\d.e-]+)', output)
    if start and float(start.group(1)) <= 0.0005 and end:
        return float(end.group(1))
    return 0.0


def _duration(path):
    output = _run(['ffprobe', '-v', 'error', '-show_entries', 'stream=duration,sample_rate,channels,bits_per_sample', '-of', 'json', str(path)]).stdout
    return json.loads(output)['streams'][0]


def process(raw):
    cell, variant = re.match(r'(\w+?)_v(\d+)\.wav', raw.name).groups()
    strength = cell.split('_')[1]
    out = PROCESSED / ('SW_Player_Footstep_%s_%02d.wav' % (cell, int(variant)))
    trim = ('pan=mono|c0=0.5*c0+0.5*c1,'
            'silenceremove=start_periods=1:start_threshold=%ddB,areverse,'
            'silenceremove=start_periods=1:start_threshold=%ddB,areverse' % (SILENCE_DB, SILENCE_DB))
    trimmed = out.with_suffix('.tmp.wav')
    _run(['ffmpeg', '-hide_banner', '-y', '-i', str(raw), '-af', trim, '-ar', str(SAMPLE_RATE), '-c:a', 'pcm_s16le', str(trimmed)])
    length = float(_duration(trimmed)['duration'])
    gain = PEAK_TARGET_DB[strength] - _peak_db(trimmed)
    fade = 'volume=%.2fdB,afade=t=out:st=%.4f:d=%.3f' % (gain, max(0.0, length - FADE_OUT_SECONDS), FADE_OUT_SECONDS)
    _run(['ffmpeg', '-hide_banner', '-y', '-i', str(trimmed), '-af', fade, '-ar', str(SAMPLE_RATE), '-c:a', 'pcm_s16le', str(out)])
    trimmed.unlink()
    stream = _duration(out)
    return {'raw': raw.name, 'file': out.name, 'raw_peak_db': _peak_db(raw), 'raw_lead_silence_s': _lead_silence_seconds(raw),
            'peak_db': _peak_db(out), 'lead_silence_s': _lead_silence_seconds(out), 'duration_s': float(stream['duration']),
            'sample_rate': int(stream['sample_rate']), 'channels': int(stream['channels']), 'bits': int(stream['bits_per_sample'])}


def main():
    PROCESSED.mkdir(parents=True, exist_ok=True)
    rows = [process(raw) for raw in sorted(RAW.glob('*_v*.wav'))]
    (PROCESSED / 'measurements.json').write_text(json.dumps(rows, indent=1), encoding='utf-8')
    failed = [row['file'] for row in rows if row['lead_silence_s'] > 0.010 or row['peak_db'] > PEAK_LIMIT_DB]
    print(json.dumps({'files': len(rows), 'failed': failed}))


if __name__ == '__main__':
    main()

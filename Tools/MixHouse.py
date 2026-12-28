"""Bake The Giant foley. Python 3.10+, NumPy, ffmpeg. See Art/HouseAudio/SOURCES.md."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import urllib.request
import wave

import numpy as np


RATE = 48_000
DEST = Path(__file__).resolve().parents[1] / 'Art' / 'Audio'

# Freesound CC0 HQ previews, with pinned file hashes for reproducibility.
FILES = {
    110011: (1537422, '2890268279c76f06dc0b7c2b59313becf63a152a1addcede5ee5161cee9eb45a'),
    128103: (2338419, '56e29c14ca0ec3c6ed7c13117ef7647d9b721c84027eafb73bc02a04d7cca738'),
    170869: (1038806, 'e975adb55c8500de07613554fed7726c5f249e4acd1443c23dfa573e8d3b2cc1'),
    342543: (6148875, 'd68dedf7c23e2b284a763c34426def80000c1e938c810aced94d8393317c24cf'),
    361401: (1481531, 'b78afaa05923aaa709edf2e1cf73c66877c93f4678247b0982889f13be163292'),
    388018: (7280678, 'fe11e119b8c80566ffd35a80862b6a3049de7a043ce082513fbeed2c32dbb1ed'),
    437341: (1738686, 'ac71bf1e29fe569b522002d88e0e47b876a20c4339a368bbf45044cfbaa3bcfc'),
    481075: (6652872, '9b7e5537e661d7a561fc462d9363febd8b68956ae1b252af8b672953468b66e1'),
    563457: (10415593, '56a695a5ecaa0fa55a5c10517aedf6915adcf7addf66491b7f03aa486aff3820'),
    732163: (15889796, '32d0268bb7ca37874941b8d7413220f3a0c17dafee9fc99d00f964c419763227'),
    843098: (17358115, '3f437bc841cdaecda5ea62c1d82387e1afdf02aff13aa599e29b130738d5c8ae'),
}


def prepare(cache, fetch):
    for asset, (author, sha) in FILES.items():
        path = cache / f'{asset}.mp3'
        if not path.exists() and fetch:
            url = f'https://cdn.freesound.org/previews/{asset // 1000}/{asset}_{author}-hq.mp3'
            with urllib.request.urlopen(url, timeout=60) as response:
                raw = response.read()
            if hashlib.sha256(raw).hexdigest() != sha:
                raise ValueError(f'Source changed: {asset}. Recheck recording and license before use.')
            path.write_bytes(raw)
        if hashlib.sha256(path.read_bytes()).hexdigest() != sha:
            raise ValueError(f'Wrong input: {path}')


def take(cache, asset, start, stop, speed, low, high, gain, offset=0., attack=.004, tail=.05):
    # Time offsets refer to the original recording. Cut before changing speed.
    filters = (f'aresample={RATE},asetrate={round(RATE*speed)},aresample={RATE},'
               f'highpass=f={low},lowpass=f={high}')
    data = subprocess.check_output([
        'ffmpeg', '-loglevel', 'error', '-nostdin', '-ss', str(start), '-i', str(cache / f'{asset}.mp3'),
        '-af', filters, '-ac', '1', '-t', str((stop-start)/speed), '-f', 'f32le', '-'])
    x = np.frombuffer(data, dtype='<f4').astype(np.float64)
    if abs(len(x) - round((stop-start)*RATE/speed)) > 960:
        raise ValueError(f'Incomplete clip {asset} at {start}')
    x -= x.mean()
    x *= gain / np.max(np.abs(x))
    for a, length in ((x, attack), (x[::-1], tail)):
        n = round(length * RATE)
        if n:
            a[:n] *= .5 - .5 * np.cos(np.linspace(0, np.pi, n))
    return np.pad(x, (round(offset * RATE), 0))


def write(name, *layers, peak=.79, loop=0., drive=1.2):
    n = max(map(len, layers))
    track = sum(np.pad(x, (0, n-len(x))) for x in layers)
    if loop:
        # Join the end to the start *inside* the loop, leaving contiguous PCM
        # at the actual end-to-start boundary used by Unreal.
        fade = round(RATE * loop)
        theta = np.linspace(0, np.pi/2, fade)
        theta = (np.sin(theta)**2) * np.pi/2
        bridge = track[-fade:] * np.cos(theta) + track[:fade] * np.sin(theta)
        track = np.concatenate((track[fade:-fade], bridge))
    track = np.tanh(track * drive)
    track *= peak / np.max(np.abs(track))
    pcm = np.rint(track * 32767).astype('<i2')
    if loop and abs(int(pcm[-1]) - int(pcm[0])) > np.max(np.abs(np.diff(pcm.astype(int)))):
        raise ValueError(f'Loop boundary discontinuity in {name}')
    with wave.open(str(DEST / f'{name}.wav'), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        f.writeframes(pcm.tobytes())
    rms = 10 * np.log10(np.mean(track**2))
    print(f'{name:13s} {len(pcm)/RATE:6.3f} s  {rms:5.1f} dBFS RMS  {20*np.log10(peak):.1f} dBFS peak')


def mix(cache):
    def cut(*args, **kwargs):
        return take(cache, *args, **kwargs)

    # Two different heel/sole contacts, board flex and distant bass tails.
    write('HouseStep1',
          cut(342543, .817, 1.203, .86, 55, 10400, .8),
          cut(128103, .531, .933, .67, 39, 860, .65, .006),
          cut(361401, 241.02, 241.80, 1.22, 35, 128, .29, .033, .036, .30),
          cut(481075, .344, .880, 1.04, 230, 5400, .053, .024, .086, .12),
          peak=.90, drive=1.5)
    write('HouseStep2',
          cut(342543, 1.274, 1.673, .82, 58, 9700, .86),
          cut(128103, 9.965, 10.307, .71, 41, 665, .57, .009, .004, .18),
          cut(361401, 239.60, 240.45, 1.30, 36, 130, .31, .028, .037, .33),
          cut(481075, 1.77, 2.26, .95, 250, 5100, .054, .03, .080, .11),
          peak=.89, drive=1.5)
    write('HouseRumble',
          cut(361401, 240.16, 242.91, 1.32, 31, 185, .8, 0., .11, .62),
          cut(128103, 9.950, 10.454, .43, 40, 410, .45, .076, .012, .23),
          peak=.66)
    write('DoorOpen',
          cut(388018, 12.44, 13.42, .71, 65, 12000, .98),
          cut(128103, .545, .863, .78, 65, 480, .23, .065),
          peak=.85, drive=2.05)
    write('HouseCloth',
          cut(481075, 3.02, 3.91, .86, 125, 9800, .91, 0., .12, .19),
          peak=.65)
    write('SeatCreak',
          cut(732163, .94, 2.19, .86, 63, 9600, 1., 0., .08, .24),
          cut(481075, .29, 1.36, .75, 120, 9000, .19, 0., .1, .22),
          peak=.81)
    write('HouseFall',
          cut(563457, .78, 1.26, .87, 65, 13200, 1.),
          cut(128103, 9.975, 10.44, .61, 47, 980, .60, .026),
          peak=.88, drive=1.54)
    write('CatCall',
          cut(110011, .11, 1.35, .981, 325, 12100, .98, 0., .06, .19),
          peak=.57, drive=.92)
    # Preserve three complete breaths. Crossfade at quiet inhalations.
    write('CatPurr',
          cut(843098, 6.25, 15.23, 1., 38, 1000, 1., 0., 0., 0.),
          peak=.53, loop=.55, drive=.98)
    write('FanLoop',
          cut(437341, 31.3, 44.9, 1., 55, 10600, .80, 0., 0., 0.),
          cut(170869, 6.3, 19.9, 1., 39, 3100, .36, 0., 0., 0.),
          peak=.31, loop=1.60, drive=.93)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cache', type=Path, help='Directory of CC0 previews named by Freesound ID')
    parser.add_argument('--fetch', action='store_true', help='Fetch missing CC0 previews from Freesound')
    args = parser.parse_args()
    args.cache.mkdir(parents=True, exist_ok=True)
    prepare(args.cache, args.fetch)
    mix(args.cache)

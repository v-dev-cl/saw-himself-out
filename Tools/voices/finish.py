"""Turns the best takes into the sounds of the game: cuts the silence, and makes a telephone, a radio, a shout or a whisper of them.

  <voices folder>/env/Scripts/python.exe finish.py lines.json <folder with the takes>
Writes Art/Voices/Lines/<name>.wav. Run listen.py first, which picks the takes.
"""
import json
import os
import sys

import librosa
import numpy as np
import soundfile as sf
from scipy.signal import butter, lfilter, sosfilt

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Voices", "Lines")
rng = np.random.default_rng(1)


def whisper(wav, rate):
    """Keeps the shape of the mouth and swaps the voice for breath, which the model can't do."""
    size, step = int(0.024 * rate), int(0.006 * rate)
    window = np.hanning(size)
    order = int(rate / 1000) + 4
    sharp = lfilter([1, -0.95], [1], wav)
    out, total = np.zeros(len(wav) + size), np.zeros(len(wav) + size)
    for at in range(0, len(wav) - size, step):
        piece = sharp[at:at + size] * window
        if np.abs(piece).max() < 1e-5:
            continue
        shape = librosa.lpc(piece + 1e-7 * rng.standard_normal(size), order=order)
        # A whisper's throat is open, which makes the peaks of each vowel a bit wider.
        shape = shape * 0.985 ** np.arange(order + 1)
        left = lfilter(shape, [1], piece)
        breath = lfilter([1], shape, rng.standard_normal(size) * np.sqrt(np.mean(left ** 2)))
        out[at:at + size] += breath * window
        total[at:at + size] += window ** 2
    out = out[:len(wav)] / np.maximum(total[:len(wav)], 0.1)
    # Less low end than a voice, and quieter vowels compared to the s and t sounds.
    return sosfilt(butter(2, 350, "high", fs=rate, output="sos"), lfilter([1], [1, -0.55], out))


def band(wav, rate, low, high, order=4):
    return sosfilt(butter(order, (low, high), "band", fs=rate, output="sos"), wav)


def loudness(wav, rate):
    """Of the parts where somebody is talking."""
    n = int(0.05 * rate)
    power = np.array([np.mean(wav[i:i + n] ** 2) for i in range(0, max(1, len(wav) - n), n)])
    return 10 * np.log10(np.mean(power[power > power.max() * 0.03]) + 1e-12)


def settle(wav, rate, level):
    """The same loudness for every line, with the highest peaks pressed down softly."""
    wav = wav * 10 ** ((level - loudness(wav, rate)) / 20)
    return np.where(np.abs(wav) > 0.7, np.sign(wav) * (0.7 + 0.25 * np.tanh((np.abs(wav) - 0.7) / 0.25)), wav)


def telephone(wav, rate):
    thin = band(wav, rate, 380, 3300)
    thin = np.tanh(2.2 * thin / np.abs(thin).max()) * 0.8
    return band(thin, rate, 330, 3500)


def radio(wav, rate):
    """A police radio: narrow, too loud for its little speaker, with a click before and noise after."""
    thin = band(wav, rate, 520, 2700)
    thin = np.tanh(5 * thin / np.abs(thin).max()) * 0.6
    hiss = band(rng.standard_normal(len(thin) + int(0.55 * rate)), rate, 700, 2900)
    hiss *= 0.035 / np.sqrt(np.mean(hiss ** 2))
    out = np.concatenate([np.zeros(int(0.22 * rate)), thin, np.zeros(int(0.33 * rate))]) + hiss
    for at in (int(0.05 * rate), len(out) - int(0.13 * rate)):
        burst = rng.standard_normal(int(0.05 * rate)) * np.exp(-np.linspace(0, 5, int(0.05 * rate)))
        out[at:at + len(burst)] += band(burst, rate, 700, 2900) * 0.6
    return band(out, rate, 480, 2900)


def shout(wav, rate):
    """Outside: some of it comes back from the trees."""
    out = np.concatenate([wav * 1.0, np.zeros(int(0.7 * rate))])
    for delay, much in ((0.11, 0.16), (0.23, 0.10), (0.38, 0.06)):
        n = int(delay * rate)
        out[n:n + len(wav)] += sosfilt(butter(2, 2200, "low", fs=rate, output="sos"), wav) * much
    return out


def hush(wav, rate):
    """Nearly a whisper, by someone who doesn't need to be heard twice."""
    breath = whisper(wav, rate)
    return 0.6 * wav / np.abs(wav).max() + 0.4 * breath / np.abs(breath).max()


# How each is made, and how loud it ends up.
SOUNDS = {"": (lambda w, r: w, -20), "phone": (telephone, -21), "radio": (radio, -20), "shout": (shout, -17), "whisper": (whisper, -25), "hush": (hush, -21)}

if __name__ == "__main__":
    with open(sys.argv[1], encoding="utf-8") as f:
        lines = json.load(f)["lines"]
    with open(os.path.join(sys.argv[2], "picked.json"), encoding="utf-8") as f:
        picked = json.load(f)
    os.makedirs(OUT, exist_ok=True)
    seconds = 0
    for line in lines:
        wav, rate = sf.read(os.path.join(sys.argv[2], picked[line["name"]]))
        loud = np.flatnonzero(np.abs(librosa.util.normalize(wav)) > 0.02)
        wav = wav[max(0, loud[0] - int(0.05 * rate)):loud[-1] + int(0.14 * rate)]
        ends = int(0.02 * rate)
        wav[:ends] *= np.linspace(0, 1, ends)
        wav[-ends:] *= np.linspace(1, 0, ends)
        make, level = SOUNDS[line.get("sound", "")]
        wav = settle(make(wav, rate), rate, level)
        sf.write(os.path.join(OUT, line["name"] + ".wav"), wav, rate, subtype="PCM_16")
        seconds += len(wav) / rate
    print(f"FINISHED {len(lines)} lines, {seconds:.0f} s")

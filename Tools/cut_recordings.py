"""Cuts real recordings from Art/Recordings into the single sounds the game plays, and saves them in Art/Sounds.

    blender --background --factory-startup --python Tools/cut_recordings.py

Each step keeps its own character, but every step in a set is brought to the same loudness. ASSETS.md says who recorded them.
"""
import os
import wave

import numpy as np

RATE = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
RECORDINGS, OUT = os.path.join(HERE, "..", "Art", "Recordings"), os.path.join(HERE, "..", "Art", "Sounds")
rng = np.random.default_rng(1014)
loaded = {}


def read(name):
    if name not in loaded:
        with wave.open(os.path.join(RECORDINGS, name + ".wav"), "rb") as w:
            data, wide, channels, rate = w.readframes(w.getnframes()), w.getsampwidth(), w.getnchannels(), w.getframerate()
        if wide == 3:
            raw = np.frombuffer(data, np.uint8).reshape(-1, 3).astype(np.int32)
            x = (raw[:, 0] << 8 | raw[:, 1] << 16 | raw[:, 2] << 24) / 2 ** 31
        else:
            x = np.frombuffer(data, {2: "<i2", 4: "<i4"}[wide]) / 2.0 ** (8 * wide - 1)
        x = x.reshape(-1, channels).mean(axis=1)
        if rate != RATE:
            x = np.interp(np.arange(0, len(x), rate / RATE), np.arange(len(x)), x)
        loaded[name] = quieten(x)
    return loaded[name]


def quieten(x, size=1024):
    """Takes out the steady background: whatever each pitch sounds like when nothing happens."""
    hop, window = size // 4, np.hanning(size)
    x = np.pad(x, size)
    frames = np.stack([x[i:i + size] * window for i in range(0, len(x) - size, hop)])
    spectrum = np.fft.rfft(frames, axis=1)
    loud = np.abs(spectrum)
    floor = np.percentile(loud, 25, axis=0) * 1.6
    gain = np.clip(1 - (floor / (loud + 1e-9)) ** 1.5, 0.06, 1)
    # Smooth over time and pitch, or it would leave behind little whistles.
    gain = np.apply_along_axis(lambda g: np.convolve(g, np.ones(5) / 5, "same"), 1, gain)
    gain = np.maximum(gain, np.vstack([gain[1:], gain[-1:]]) * 0.7)
    back = np.fft.irfft(spectrum * gain, size, axis=1) * window
    out = np.zeros(len(x))
    for i, frame in enumerate(back):
        out[i * hop:i * hop + size] += frame
    return out[size:-size] / 1.5


def shape(x, gains):
    """An equaliser: gains in dB at some pitches, and smooth in between."""
    spectrum = np.fft.rfft(x)
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1)
    pitch, db = zip(*sorted(gains.items()))
    return np.fft.irfft(spectrum * 10 ** (np.interp(np.log(f), np.log(pitch), db) / 20), len(x))


def cut(name, start, length=0.42, slower=1.0, attack=0.004, fade=0.6):
    x = read(name)
    n = int(length * RATE)
    where = start * RATE + np.arange(int(n * slower)) / slower
    piece = np.interp(where, np.arange(len(x)), x)
    ramp = int(attack * RATE)
    piece[:ramp] *= np.linspace(0, 1, ramp)
    tail = int(len(piece) * fade)
    piece[-tail:] *= np.cos(np.linspace(0, np.pi / 2, tail)) ** 2
    return piece


def room(x, seconds=0.28, amount=0.16, bright=2600):
    """A small bare room."""
    n = int(seconds * RATE)
    echo = rng.standard_normal(n) * np.exp(-np.arange(n) / (n / 5.5))
    echo = shape(echo, {60: -20, 160: -3, 500: 0, bright: -4, 9000: -24})
    echo[: int(0.006 * RATE)] = 0
    size = len(x) + n
    wet = np.fft.irfft(np.fft.rfft(x, size) * np.fft.rfft(echo, size), size)
    dry = np.pad(x, (0, n))
    return dry + wet * amount * np.sqrt((dry ** 2).sum() / ((wet ** 2).sum() + 1e-12)) * 2


def loudness(x):
    """How loud the loudest 60 ms sounds, leaving out the deep end that small speakers can't play."""
    heard = shape(x, {40: -30, 150: -8, 400: 0, 4000: 1, 12000: -8})
    n = int(0.06 * RATE)
    return np.sqrt(np.convolve(heard ** 2, np.ones(n) / n, "same").max())


def save(name, x, level):
    x = x * level / loudness(x)
    # Sharp peaks are rounded off instead of turned down, so every step in a set sounds equally loud.
    x = np.tanh(x * 1.15) / np.tanh(1.15) if np.abs(x).max() > 0.8 else x
    data = (np.clip(x, -0.98, 0.98) * 32767).astype("<i2")
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(data.tobytes())


def add(target, piece, at):
    start = int(at * RATE)
    if start + len(piece) > len(target):
        target = np.pad(target, (0, start + len(piece) - len(target)))
    target[start:start + len(piece)] += piece
    return target


STAIRS, BRIDGE = "Wooden_stairs", "Walking_on_small_wooden_bridge"


def on_wood():
    # Ellen, in soft shoes: the heel, then the ball of the foot, both rounded off.
    light = ((STAIRS, 5.655, 9.70), (BRIDGE, 4.72, 7.31), (STAIRS, 8.115, 13.00), (BRIDGE, 18.38, 5.35), (STAIRS, 17.605, 15.39), (BRIDGE, 20.53, 3.45))
    for i, (name, heel, ball) in enumerate(light, 1):
        step = cut(name, heel - 0.006, 0.26, 1.0, 0.007)
        step = add(step / loudness(step), 0.42 * cut(name, ball - 0.006, 0.2, 1.05) / loudness(cut(name, ball - 0.006, 0.2, 1.05)), 0.105)
        save(f"Step_Ellen_{i}", room(shape(step, {50: -6, 120: 2, 300: 3, 1200: -4, 3000: -12, 9000: -26}), amount=0.14), 0.13)
    # Tom, in work boots on hollow boards: slower, deeper, with a hard heel.
    heavy = ((BRIDGE, 2.055, 2.90), (BRIDGE, 4.045, 4.72), (STAIRS, 5.655, 6.86), (BRIDGE, 17.155, 18.92), (STAIRS, 14.575, 16.12), (BRIDGE, 18.375, 19.41))
    for i, (name, heel, ball) in enumerate(heavy, 1):
        a, b = cut(name, heel - 0.006, 0.34, 1.22), cut(name, ball - 0.006, 0.3, 1.18)
        step = add(a / loudness(a), 0.5 * b / loudness(b), rng.uniform(0.125, 0.15))
        if i % 3 == 0:
            groan = cut("Squeaky_stairs_down", 0.23, 0.4, 1.35, 0.03)
            step = add(step, 0.16 * groan / loudness(groan), 0.09)
        save(f"Step_Tom_{i}", room(shape(step, {50: 2, 110: 6, 260: 5, 700: 1, 2500: -4, 8000: -14}), 0.34, 0.2), 0.30)


def creaks():
    for i, (name, at, length, slower) in enumerate((("Squeaky_stairs_down", 0.20, 0.42, 1.15), ("Squeaky_stairs_up", 1.62, 0.5, 1.1), ("Squeaky_stairs_up_2", 3.38, 0.55, 1.2)), 1):
        save(f"Floor_Creak_{i}", room(shape(cut(name, at, length, slower, 0.012), {60: -12, 200: 0, 1000: 3, 6000: -4}), 0.3, 0.2), 0.26)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    on_wood()
    creaks()
    print("CUTS_OK")

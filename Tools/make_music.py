"""Composes the music into Art/Sounds. Run with Blender's Python, which includes numpy:

    blender --background --factory-startup --python Tools/make_music.py

The four Hunt pieces are one piece of music in layers. They have the same length and start together, and the game turns
each one up as Tom gets closer. Nothing here is louder than his steps, because hearing him is how she survives.
"""
import os
import wave

import numpy as np

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Sounds")
rng = np.random.default_rng(1014)
NAMES = {"C": 0, "C#": 1, "D": 2, "Eb": 3, "E": 4, "F": 5, "F#": 6, "G": 7, "G#": 8, "A": 9, "Bb": 10, "B": 11}


def hz(note):
    return 440 * 2 ** ((NAMES[note[:-1]] + 12 * int(note[-1]) - 57) / 12)


def seconds(n):
    return np.arange(int(n * RATE)) / RATE


def tone(x, low=None, high=None, steep=2.0):
    """Keeps a range of pitches, with soft edges. Works on mono and stereo."""
    spectrum = np.fft.rfft(x, axis=0)
    f = np.maximum(np.fft.rfftfreq(len(x), 1 / RATE), 1e-3)
    gain = np.ones(len(f))
    if low:
        gain /= np.sqrt(1 + (low / f) ** (2 * steep))
    if high:
        gain /= np.sqrt(1 + (f / high) ** (2 * steep))
    return np.fft.irfft(spectrum * (gain if x.ndim == 1 else gain[:, None]), len(x), axis=0)


def wide(x, pan=0.0):
    """Mono to stereo. Pan runs from -1, left, to 1, right."""
    a = (pan + 1) * np.pi / 4
    return np.stack([x * np.cos(a), x * np.sin(a)], axis=1) * np.sqrt(2)


class Piece:
    """A stereo piece of music that repeats without a seam: whatever rings past the end carries on at the start."""

    def __init__(self, length):
        self.length, self.x = length, np.zeros((int(length * RATE), 2))

    def add(self, x, at=0.0, loud=1.0, pan=0.0):
        x = wide(x, pan) if x.ndim == 1 else x
        where = (int(at * RATE) + np.arange(len(x))) % len(self.x)
        np.add.at(self.x, where, x * loud)

    def echo(self, length, amount, bright=3500, late=0.02):
        """The sound of a big empty place."""
        n = int(length * 1.3 * RATE)
        t = np.arange(n) / RATE
        room = rng.standard_normal((n, 2)) * np.exp(-6.9 * t / length)[:, None] * np.minimum(1, t / late)[:, None]
        # High sounds die first.
        dull = tone(room, 120, 900)
        mix = np.exp(-t / (length * 0.16))[:, None]
        room = tone(room, 140, bright) * mix + dull * (1 - mix) * 1.6
        size = len(self.x)
        folded = np.zeros((size, 2))
        np.add.at(folded, np.arange(n) % size, room)
        wet = np.fft.irfft(np.fft.rfft(self.x, axis=0) * np.fft.rfft(folded, axis=0), size, axis=0)
        self.x = self.x + wet * amount * np.sqrt((self.x ** 2).mean() / ((wet ** 2).mean() + 1e-12))

    def save(self, name, loud):
        """Loud is the average level, so pieces can be compared. Peaks are rounded off."""
        x = self.x - self.x.mean(axis=0)
        x = x * loud / np.sqrt((tone(x, 150) ** 2).mean())
        x = np.tanh(x / 0.9) * 0.9
        data = (np.clip(x, -0.98, 0.98) * 32767).astype("<i2")
        with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(data.tobytes())
        print(f"MUSIC {name} {self.length:.0f}s peak={np.abs(x).max():.2f}")


def piano(note, hard=0.5, length=5.0):
    """An old upright with felt on its hammers, not quite in tune."""
    pitch, t = hz(note) * 2 ** (rng.normal(0, 3) / 1200), seconds(length)
    out = np.zeros(len(t))
    for string in (-0.7, 0.6):
        base = pitch * 2 ** (string / 1200)
        for k in range(1, 15):
            f = base * k * np.sqrt(1 + 0.00035 * k * k)
            if f > 9000:
                break
            weight = np.exp(-(k - 1) * (0.95 - 0.5 * hard)) * abs(np.sin(np.pi * k * 0.12)) * 3
            fade = (2.6 / (1 + 0.32 * k)) * (220 / pitch) ** 0.45
            out += weight * np.sin(2 * np.pi * f * t + k) * (0.75 * np.exp(-t / (fade * 0.45)) + 0.25 * np.exp(-t / (fade * 1.7)))
    felt = tone(rng.standard_normal(len(t)), 150, 1100) * np.exp(-t / 0.018)
    out = out / np.abs(out).max() + 0.10 * felt / np.abs(felt).max()
    return out * np.minimum(1, t / 0.004) * np.minimum(1, (length - t) / 0.4) * (0.35 + 0.65 * hard)


def strings(notes, length, rise=1.5, fall=1.5, bright=1400, shake=0.0, tremble=0.0, slide=0.0):
    """A few players holding the same notes, none of them perfectly together."""
    t = seconds(length)
    out = np.zeros((len(t), 2))
    for note in notes:
        pitch = hz(note) if isinstance(note, str) else note
        for player in range(5):
            wander = np.interp(t, np.linspace(0, length, 9), rng.normal(0, 7, 9))
            cents = wander + rng.normal(0, 6) + shake * np.sin(2 * np.pi * rng.uniform(4.6, 5.8) * t + rng.uniform(0, 6)) + slide * t / length
            phase = np.cumsum(pitch * 2 ** (cents / 1200)) / RATE + rng.uniform()
            bow = 2 * (phase % 1) - 1
            level = 1 + tremble * np.sin(2 * np.pi * rng.uniform(7.5, 9.5) * t + rng.uniform(0, 6))
            out += wide(bow * level, rng.uniform(-0.8, 0.8))
    out = tone(tone(out, 90), None, bright, 1.6)
    return out / np.sqrt((out ** 2).mean()) * 0.2 * (np.minimum(1, t / rise) * np.minimum(1, (length - t) / fall))[:, None] ** 1.5


def drone(length, notes, pulse=8.0):
    """Something very large and far away, breathing. Repeats exactly."""
    t = seconds(length)
    out = np.zeros((len(t), 2))
    for i, note in enumerate(notes):
        # Rounded so that a whole number of waves fits.
        for side, bend in ((-0.7, -0.22), (0.7, 0.22)):
            f = round((hz(note) + bend) * length) / length
            swell = 0.65 + 0.35 * np.sin(2 * np.pi * t / pulse + i * 1.7 + side)
            wave_ = sum(np.sin(2 * np.pi * f * k * t + k * i) / k ** 1.5 for k in (1, 2, 3, 4, 5))
            out += wide(wave_ * swell, side) / (1 + 0.25 * i)
    return out / np.sqrt((out ** 2).mean()) * 0.2


def drum(pitch=54, length=1.1, hard=0.5):
    t = seconds(length)
    skin = np.sin(2 * np.pi * np.cumsum(pitch * (1 + 1.1 * np.exp(-t / 0.028))) / RATE) * np.exp(-t / 0.26)
    # The knock is what a small speaker can play.
    knock = tone(rng.standard_normal(len(t)), 160, 700) * np.exp(-t / 0.035)
    return skin + (0.35 + 0.5 * hard) * knock / np.abs(knock).max()


def scrape(length, low, high):
    """A bow drawn slowly over metal."""
    t = seconds(length)
    out = np.zeros(len(t))
    for _ in range(9):
        f = rng.uniform(low, high)
        out += np.sin(2 * np.pi * np.cumsum(f * (1 + 0.004 * np.sin(2 * np.pi * rng.uniform(0.1, 0.5) * t + rng.uniform(0, 6)))) / RATE) * np.clip(np.interp(t, np.linspace(0, length, 14), rng.uniform(-0.6, 1, 14)), 0, 1)
    return out / (np.abs(out).max() + 1e-9) * np.sin(np.pi * t / length) ** 0.8


def title():
    """Her father's piano, in an empty house. Three beats to a bar, and near the end one note is wrong."""
    bar = 2.6
    p = Piece(bar * 20)
    p.add(drone(p.length, ("D2", "A2"), pulse=p.length / 8), loud=0.32)
    chords = ["D3 A3", "D3 F3", "Bb2 F3", "Bb2 D3", "G2 D3", "G2 Bb2", "A2 E3", "A2 C#3", "D3 A3", "C3 A3", "Bb2 F3", "G2 D3", "E3 Bb3", "A2 C#3", "D3 A3", "D3 F3", "Bb2 F3", "A2 E3", "D3 A3", "D3"]
    for i, chord in enumerate(chords):
        for j, note in enumerate(chord.split()):
            p.add(piano(note, 0.22, 6), i * bar + j * bar / 3 + rng.normal(0, 0.012), 0.55, -0.25)
    tune = ((0, 1, "A4"), (0, 2, "D5"), (1, 0, "F5"), (1, 2, "E5"), (2, 0, "D5"), (3, 1, "Bb4"), (3, 2, "D5"), (4, 0, "G5"), (4, 2, "F5"), (5, 0, "D5"), (6, 0, "E5"), (6, 2, "C#5"), (7, 1, "A4"),
            (8, 1, "A4"), (8, 2, "D5"), (9, 0, "F5"), (9, 2, "A5"), (10, 0, "Bb5"), (10, 2, "A5"), (11, 0, "G5"), (11, 1, "F5"), (12, 0, "E5"), (12, 2, "G5"), (13, 0, "C#5"), (14, 0, "D5"),
            (16, 1, "A4"), (16, 2, "D5"), (17, 0, "Eb5"), (18, 0, "D5"))
    for b, beat, note in tune:
        p.add(piano(note, rng.uniform(0.30, 0.5), 6), b * bar + beat * bar / 3 + rng.normal(0, 0.018), 0.62 if b < 16 else 0.4, 0.2)
    for at, notes in ((4, ("D4", "G4")), (6, ("C#4", "E4")), (10, ("D4", "F4")), (12, ("Bb3", "E4")), (16, ("D4", "Eb4"))):
        p.add(strings(notes, bar * 2.4, 2.4, 2.6, 900), at * bar, 0.22)
    p.echo(4.5, 0.55)
    p.save("Music_Title", 0.10)


HUNT = 32.0  # Eight bars of four seconds.


def hunt():
    low = Piece(HUNT)
    low.add(drone(HUNT, ("D2", "A2", "Eb3")), loud=1.0)
    low.add(drone(HUNT, ("D3", "Eb3"), pulse=HUNT / 5), loud=0.45)
    for at in (3, 14, 23):
        low.add(scrape(7, 280, 900), at, 0.16, rng.uniform(-0.8, 0.8))
    low.echo(5, 0.5, 2000)
    low.save("Music_Hunt_1", 0.075)

    uneasy = Piece(HUNT)
    for i, notes in enumerate((("D4", "Eb4"), ("D4", "F4"), ("C#4", "D4"), ("Bb3", "E4"))):
        uneasy.add(strings(notes, 9.5, 3, 3.5, 1100, tremble=0.35, slide=-35 if i % 2 else 25), i * 8, 0.9)
    # The tune from the title, in pieces, as if someone were trying to remember it.
    for at, note in ((1.0, "A4"), (2.6, "D5"), (4.6, "Eb5"), (13.0, "F5"), (14.8, "E5"), (17.6, "D5"), (25.0, "Bb4"), (27.0, "C#5")):
        uneasy.add(piano(note, 0.25, 6), at, 0.42, rng.uniform(-0.5, 0.5))
    uneasy.echo(4.5, 0.6)
    uneasy.save("Music_Hunt_2", 0.080)

    close = Piece(HUNT)
    for beat in range(int(HUNT)):
        close.add(drum(50, 1.0, 0.4), beat, 0.95)
        close.add(drum(46, 0.9, 0.2), beat + 0.30, 0.5)
    for i, notes in enumerate((("D5", "Eb5", "A5"), ("D5", "E5", "Bb5"), ("Eb5", "E5", "A5"), ("D5", "Eb5", "G#5"))):
        close.add(strings(notes, 9.0, 4, 2.0, 2600, tremble=0.75, slide=60), i * 8, 0.55)
    for i in range(int(HUNT * 2)):
        # Wood of the bow on the string, like a clock that is a little too fast.
        t = seconds(0.12)
        tick = np.sin(2 * np.pi * hz("D5" if i % 8 else "Eb5") * t) * np.exp(-t / 0.014) + 0.5 * tone(rng.standard_normal(len(t)), 900, 4000) * np.exp(-t / 0.006)
        close.add(tick, i * 0.5, 0.24 + 0.08 * (i % 4 == 0), -0.5 if i % 2 else 0.5)
    close.echo(2.5, 0.35)
    close.save("Music_Hunt_3", 0.085)

    chase = Piece(HUNT)
    riff = ("D2", "D2", "Eb2", "D2", "D2", "F2", "Eb2", "C#2")
    for i in range(int(HUNT * 4)):
        note = riff[(i // 2) % 8]
        for octave, loud in ((0, 1.0), (1, 0.8), (2, 0.35)):
            chase.add(strings((note[:-1] + str(int(note[-1]) + octave),), 0.24, 0.012, 0.11, 1900), i * 0.25 + rng.normal(0, 0.004), (0.95 if i % 4 == 0 else 0.6) * loud, 0)
    for bar in range(8):
        for at, pitch, hard in ((0, 52, 1), (0.75, 60, 0.6), (1.5, 52, 0.9), (2, 52, 1), (2.75, 60, 0.6), (3.25, 64, 0.7), (3.5, 64, 0.8)):
            chase.add(drum(pitch, 0.9, hard), bar * 4 + at, 1.15 * (0.5 + 0.5 * hard))
        chase.add(strings(("D5", "Eb5", "G#5", "A5") if bar % 2 else ("E5", "F5", "Bb5", "B5"), 4.2, 2.6, 0.3, 3200, tremble=0.6, slide=130), bar * 4, 0.62)
    chase.echo(1.8, 0.28)
    chase.save("Music_Hunt_4", 0.115)


def rescue():
    """The first chords that aren't afraid of anything."""
    p = Piece(32)
    for i, (low, notes) in enumerate((("Bb1", ("D4", "F4", "Bb4")), ("F2", ("C4", "F4", "A4")), ("C2", ("C4", "E4", "G4")), ("D2", ("D4", "F4", "A4")))):
        p.add(strings(notes, 9.6, 2.5, 3, 1500, shake=6), i * 8, 0.8)
        p.add(strings((low[:-1] + str(int(low[-1]) + 1),), 9.0, 2.0, 2.5, 700), i * 8, 0.7)
    for at, note in ((2, "F5"), (4, "D5"), (9, "C5"), (12, "A4"), (17, "G4"), (19, "C5"), (21, "E5"), (25, "D5"), (28, "A4")):
        p.add(piano(note, 0.35, 6), at, 0.5, 0.15)
    p.echo(4.5, 0.6)
    p.save("Music_Rescue", 0.09)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for make in (title, hunt, rescue):
        make()
    print("MUSIC_OK")

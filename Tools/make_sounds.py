"""Synthesises every sound into Art/Sounds. Run with Blender's Python, which includes numpy:

    blender --background --factory-startup --python Tools/make_sounds.py
"""
import os
import wave

import numpy as np

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Sounds")
rng = np.random.default_rng(1014)


def seconds(n):
    return np.arange(int(n * RATE)) / RATE


def band(signal, low, high, soft=0.25):
    """Keeps a range of frequencies, with soft edges."""
    spectrum = np.fft.rfft(signal)
    f = np.maximum(np.fft.rfftfreq(len(signal), 1 / RATE), 1e-3)
    gain = 1 / (1 + (low / f) ** (2 / soft)) / (1 + (f / high) ** (2 / soft))
    return np.fft.irfft(spectrum * gain, len(signal))


def noise(n):
    return rng.standard_normal(int(n * RATE))


def level(signal, peak):
    return signal / (np.abs(signal).max() + 1e-9) * peak


def add(target, signal, at):
    start = int(at * RATE)
    end = min(len(target), start + len(signal))
    target[start:end] += signal[: end - start]


def loop(signal, overlap=1.0):
    """Blends the tail into the start, so it repeats without a click."""
    n = int(overlap * RATE)
    fade = np.linspace(0, 1, n)
    body = signal[:-n].copy()
    body[:n] = body[:n] * np.sqrt(fade) + signal[-n:] * np.sqrt(1 - fade)
    return body


def save(name, signal):
    data = (np.clip(signal, -1, 1) * 32767).astype("<i2")
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data.tobytes())


def drops(length, count, low, high, decay):
    out = np.zeros(int(length * RATE))
    for _ in range(count):
        t = seconds(decay * 5)
        pitch = rng.uniform(low, high)
        drop = np.sin(2 * np.pi * pitch * t * (1 + 0.15 * np.exp(-t / decay))) * np.exp(-t / decay)
        add(out, drop * rng.uniform(0.1, 1) ** 2, rng.uniform(0, length - decay * 5))
    return out


def rain():
    n = 11
    swell = 1 + 0.12 * band(noise(n), 0.05, 0.4) / 0.004
    swell = np.clip(swell, 0.75, 1.25)
    outside = level(band(noise(n), 500, 9000), 0.5) * swell + level(drops(n, 1500, 1500, 5200, 0.006), 0.28)
    save("Rain_Outside", level(loop(outside), 0.7))
    roof = level(band(noise(n), 120, 900), 0.5) * swell + level(drops(n, 1100, 220, 900, 0.014), 0.42)
    save("Rain_Roof", level(loop(roof), 0.6))


def thud(pitch, decay, grit, peak):
    t = seconds(0.4)
    body = np.sin(2 * np.pi * pitch * t * (1 + 0.7 * np.exp(-t / 0.018))) * np.exp(-t / decay)
    scuff = band(noise(0.4), 250, 1800) * np.exp(-t / 0.03)
    return level(body + grit * scuff / (np.abs(scuff).max() + 1e-9), peak)


def creak(length, start, end, rough=0.5):
    """Dry wood sticking and slipping: a train of clicks with a changing pitch."""
    t = seconds(length)
    pitch = np.interp(t, [0, length * 0.4, length], [start, (start + end) * 0.62, end])
    pitch *= 1 + rough * 0.12 * band(noise(length), 2, 18) / 0.02
    phase = np.cumsum(np.clip(pitch, 20, 900)) / RATE
    clicks = (np.diff(np.floor(phase), prepend=0) > 0).astype(float) * rng.uniform(0.4, 1, len(t))
    wood = band(clicks, 350, 2600) + 0.6 * band(clicks, 700, 1100, 0.1)
    return level(wood * np.sin(np.pi * np.clip(t / length, 0, 1)) ** 0.6, 1)


def click(peak, pitch=2400):
    t = seconds(0.05)
    return level((np.sin(2 * np.pi * pitch * t) + 0.7 * band(noise(0.05), 1500, 8000)) * np.exp(-t / 0.004), peak)


def grains(length, count, low, high, decay, spread):
    """Many tiny knocks, as when stones or dry leaves shift under a shoe."""
    out = np.zeros(int(length * RATE))
    for at in np.clip(np.concatenate([rng.normal(0.035, spread * 0.4, count // 3), rng.normal(0.14, spread, count - count // 3)]), 0, length - decay * 6):
        t = seconds(decay * rng.uniform(3, 6))
        grain = band(rng.standard_normal(len(t)), low * rng.uniform(0.8, 1.3), high * rng.uniform(0.7, 1.2)) * np.exp(-t / (decay * rng.uniform(0.5, 1.6)))
        add(out, level(grain, rng.uniform(0.12, 1) ** 1.8), at)
    return out


def steps():
    """Steps outdoors and on tiles. Steps on wood are recordings, cut by cut_recordings.py."""
    for i in range(1, 6):
        press = thud(rng.uniform(80, 100), 0.05, 0.1, 0.35)
        gravel = level(grains(0.5, 95, 900, 5200, 0.006, 0.065), 0.8)
        add(gravel, press, 0.02)
        save(f"Step_Gravel_{i}", level(gravel, 0.6))
        leaves = level(grains(0.55, 70, 1500, 7500, 0.010, 0.085) + 0.35 * np.pad(band(noise(0.34), 1200, 5200) * np.hanning(int(0.34 * RATE)), (0, int(0.21 * RATE)))[: int(0.55 * RATE)] / 3, 0.6)
        add(leaves, press * 0.9, 0.015)
        save(f"Step_Leaves_{i}", level(leaves, 0.5))
        tile = np.zeros(int(0.5 * RATE))
        for at, loud in ((0, 1.0), (rng.uniform(0.09, 0.12), 0.45)):
            t = seconds(0.12)
            tap = sum(np.sin(2 * np.pi * p * rng.uniform(0.95, 1.05) * t) * np.exp(-t / d) * g for p, d, g in ((210, 0.016, 1.0), (520, 0.010, 0.6), (1450, 0.005, 0.35)))
            add(tile, loud * level(tap + band(noise(0.12), 700, 4500) * np.exp(-t / 0.006) * 0.5, 0.7), at)
        # Hard walls close by.
        echo = noise(0.35) * np.exp(-seconds(0.35) / 0.07)
        wet = np.convolve(tile[: int(0.2 * RATE)], band(echo, 300, 5000))[: len(tile)]
        save(f"Step_Tile_{i}", level(tile + level(wet, 0.10), 0.5))


def knock(strength):
    """Wood struck by something hard: a few short ringing tones and a crack."""
    t = seconds(0.35)
    hit = np.zeros(len(t))
    for pitch, last, loud in ((165, 0.085, 0.6), (262, 0.080, 1.0), (430, 0.060, 0.9), (735, 0.034, 0.65), (1240, 0.018, 0.4)):
        hit += loud * np.sin(2 * np.pi * pitch * rng.uniform(0.94, 1.06) * t) * np.exp(-t / last)
    crack = band(noise(0.35), 500, 4500) * np.exp(-t / 0.006)
    return strength * level(level(hit, 1.0) + level(crack, 0.45), 1.0)


def tom():
    """What gives him away: breathing through the sack, and the breath he takes when he sees her."""
    n, breath = 14.5, np.zeros(int(14.5 * RATE))
    at = 0.2
    while at < n - 4.2:
        length = rng.uniform(3.4, 4.1)
        t_in, t_out = length * 0.36, length * 0.46
        for start, last, low, high, loud in ((at, t_in, 900, 3000, 0.55), (at + t_in + 0.12, t_out, 320, 1500, 1.0)):
            t = seconds(last)
            shape = np.sin(np.pi * np.clip(t / last, 0, 1)) ** 1.3
            flutter = 1 + 0.35 * band(noise(last), 8, 26) / 0.02
            air = level(band(noise(last), low, high), 1.0) * np.clip(flutter, 0.3, 1.7)[: len(t)]
            if low < 500:
                # Something loose in his chest on the way out.
                air += 0.10 * band(np.sign(np.sin(2 * np.pi * np.cumsum(78 + 10 * np.sin(t * 5)) / RATE)), 250, 900)
            add(breath, loud * shape * air, start)
        at += length
    save("Tom_Breath", level(loop(breath, 0.4), 0.75))

    t = seconds(1.0)
    gasp = level(band(noise(1.0), 700, 4200), 1.0) * np.interp(t, [0, 0.05, 0.34, 0.42, 1], [0, 0.35, 1, 0, 0])
    voice = np.sin(2 * np.pi * np.cumsum(np.interp(t, [0, 1], [150, 92])) / RATE)
    growl = level(band(np.sign(voice) + 0.5 * noise(1.0), 180, 1300), 0.7) * np.interp(t, [0, 0.42, 0.5, 0.72, 1], [0, 0, 1, 0.7, 0])
    save("Tom_Notice", level(gasp + growl, 0.95))


def help_coming():
    """A police siren, far away and coming closer."""
    n = 16
    t = seconds(n)
    pitch = 930 - 330 * np.cos(2 * np.pi * t / 4.6)
    turn = np.cumsum(pitch) / RATE
    wail = np.sin(2 * np.pi * turn) + 0.35 * np.sin(4 * np.pi * turn) + 0.15 * np.sin(6 * np.pi * turn)
    # Trees and hills smear it.
    far = np.zeros(len(t))
    for delay, loud in ((0, 1.0), (0.11, 0.5), (0.23, 0.42), (0.41, 0.3), (0.67, 0.2)):
        add(far, loud * wail, delay)
    save("Siren", level(band(far, 350, 1700) * np.interp(t, [0, 9, 15, 16], [0, 0.35, 1, 0]), 0.7))


def doors():
    opening = np.zeros(int(1.0 * RATE))
    add(opening, click(0.5, 1500), 0)
    add(opening, 0.42 * creak(0.8, 70, 190), 0.07)
    save("Door_Open", opening)
    shut = np.zeros(int(0.7 * RATE))
    add(shut, thud(78, 0.07, 0.6, 0.8), 0.02)
    add(shut, click(0.5, 1700), 0.05)
    save("Door_Shut", shut)
    rattle = np.zeros(int(1.1 * RATE))
    for at in (0, 0.11, 0.21, 0.36, 0.45, 0.6, 0.68):
        add(rattle, thud(rng.uniform(120, 165), 0.03, 1.0, rng.uniform(0.35, 0.7)), at)
        add(rattle, click(0.35, rng.uniform(900, 1500)), at + 0.012)
    save("Door_Rattle", level(rattle, 0.8))
    broken = np.zeros(int(1.4 * RATE))
    add(broken, thud(60, 0.12, 1.2, 1.0), 0)
    add(broken, 0.5 * creak(0.35, 260, 90, 1.0), 0.03)
    for _ in range(14):
        add(broken, click(rng.uniform(0.1, 0.4), rng.uniform(700, 2600)), rng.uniform(0.02, 0.5))
    save("Door_Break", level(broken, 0.95))
    save("Lock", np.concatenate([click(0.6, 1300), np.zeros(int(0.03 * RATE)), click(0.5, 1900)]))


def house():
    save("Switch", click(0.6, 1900))
    t = seconds(1.8)
    fall = np.interp(t, [0, 0.12, 1.8], [120, 116, 18])
    hum = np.sign(np.sin(2 * np.pi * np.cumsum(fall) / RATE)) * np.exp(-t / 0.5)
    power = level(band(hum, 40, 700), 0.6)
    add(power, thud(70, 0.06, 1.0, 0.8), 0)
    save("Power_Down", level(power, 0.8))
    hatch = np.zeros(int(2.4 * RATE))
    add(hatch, 0.5 * creak(0.9, 45, 120, 1.0), 0)
    add(hatch, thud(46, 0.16, 0.9, 1.0), 0.95)
    add(hatch, thud(58, 0.10, 0.7, 0.45), 1.17)
    save("Hatch", level(hatch, 0.95))


def static():
    """What a television and a radio play when nobody is broadcasting."""
    n = 9
    t = seconds(n)
    hiss = band(noise(n), 900, 7500)
    crackle = np.zeros(len(t))
    for _ in range(70):
        add(crackle, click(rng.uniform(0.1, 0.8), rng.uniform(800, 4000)), rng.uniform(0, n - 0.1))
    waver = np.clip(1 + 0.35 * band(noise(n), 0.3, 6) / 0.02, 0.45, 1.5)
    hum = np.sin(2 * np.pi * 60 * t) + 0.5 * np.sin(2 * np.pi * 120 * t) + 0.25 * np.sin(2 * np.pi * 15734 / 2 * t) * 0.3
    save("TV_Static", level(loop(level(hiss, 0.6) * waver + 0.10 * hum + 0.25 * crackle), 0.6))

    n = 15
    t = seconds(n)
    # A small speaker, a whistle that drifts, and somewhere underneath a voice that never makes words.
    drift = 700 + 420 * band(noise(n), 0.05, 0.5) / 0.004
    whistle = np.sin(2 * np.pi * np.cumsum(np.clip(drift, 180, 2400)) / RATE) * np.clip(band(noise(n), 0.1, 0.7) / 0.006, 0, 1)
    buzz = np.sign(np.sin(2 * np.pi * np.cumsum(104 + 16 * band(noise(n), 0.5, 3) / 0.01) / RATE)) + 0.3 * noise(n)
    talking = np.clip(band(noise(n), 1.5, 5) / 0.02, 0, 1) * np.clip(0.5 + band(noise(n), 0.08, 0.35) / 0.004, 0, 1)
    voice = np.zeros(len(t))
    for low, high, speed in ((320, 720, 2.6), (950, 1900, 3.4), (2300, 2700, 1.7)):
        voice += band(buzz, low, high, 0.12) * (0.6 + 0.4 * np.sin(2 * np.pi * speed * t + low))
    radio = level(band(noise(n), 500, 4200), 0.42) * np.clip(1 + 0.4 * band(noise(n), 0.2, 4) / 0.015, 0.4, 1.6)
    radio += 0.10 * whistle + level(voice * talking, 0.30)
    save("Radio_Static", level(loop(band(radio, 380, 3600)), 0.62))

    n = 14
    gusts = np.clip(1 + 0.8 * band(noise(n), 0.05, 0.3) / 0.003, 0.25, 2.2)
    save("Wind", level(loop(level(band(noise(n), 90, 480), 0.6) * gusts + 0.25 * level(band(noise(n), 900, 3200), 0.5) * gusts ** 2), 0.55))

    clack = np.zeros(int(0.5 * RATE))
    for at, pitch in ((0, 1500), (0.09, 2100), (0.13, 900), (0.31, 1300)):
        add(clack, click(0.5, pitch), at)
    save("Battery", level(clack, 0.6))


def visitor_at_the_door():
    slow = np.zeros(int(3.2 * RATE))
    for at, loud in ((0.0, 0.9), (0.92, 1.0), (1.84, 0.95)):
        add(slow, thud(rng.uniform(88, 100), 0.05, 0.2, 0.5) * loud, at)
        add(slow, knock(loud), at)
    save("Knock_Slow", level(slow, 0.85))
    below = np.zeros(int(3.4 * RATE))
    for at, loud in ((0.0, 1.0), (1.7, 0.75)):
        add(below, loud * level(band(np.pad(knock(1.0), (0, 9000)), 70, 520), 1.0), at)
        add(below, loud * thud(58, 0.12, 0.05, 0.8), at)
    save("Knock_Below", level(below, 0.8))
    keys = np.zeros(int(1.0 * RATE))
    for at in np.concatenate([rng.uniform(0, 0.25, 9), rng.uniform(0.45, 0.6, 5)]):
        t = seconds(0.16)
        ring = sum(np.sin(2 * np.pi * p * rng.uniform(0.92, 1.08) * t) * np.exp(-t / d) for p, d in ((3400, 0.05), (5200, 0.035), (7700, 0.02)))
        add(keys, ring * rng.uniform(0.15, 1), at)
    save("Keys", level(keys, 0.4))
    for name, at in (("Box_Lift", (0.0, 0.16)), ("Box_Drop", (0.0, 0.05))):
        card = np.zeros(int(0.6 * RATE))
        for a in at:
            add(card, thud(rng.uniform(110, 140), 0.045, 0.7, 0.9 if name == "Box_Drop" else 0.35), a)
        rub = band(noise(0.35), 500, 3600) * np.hanning(int(0.35 * RATE))
        add(card, level(rub, 0.35), 0.02)
        save(name, level(card, 0.6))
    paper = band(noise(0.5), 1800, 9000) * np.clip(band(noise(0.5), 6, 40) / 0.03, 0, 2) * np.hanning(int(0.5 * RATE))
    save("Paper", level(paper, 0.4))


def bell(pitch, length, soft=1.0):
    t = seconds(length)
    return sum(np.sin(2 * np.pi * pitch * p * t) * np.exp(-t / (length * d)) * g for p, d, g in ((1, 0.28, 1), (2.0, 0.16, 0.45 * soft), (3.01, 0.09, 0.3 * soft), (5.2, 0.03, 0.15)))


def phone():
    """A cheap phone from 2010: loud, bright and a bit shrill."""
    ring = np.zeros(int(1.5 * RATE))
    for at, pitch in ((0, 1318.5), (0.11, 1661.2), (0.22, 1975.5), (0.40, 1661.2), (0.51, 1975.5)):
        add(ring, bell(pitch, 0.55), at)
    save("Phone_Ring", level(np.tanh(1.6 * level(ring, 1.0)), 0.75))
    t = seconds(0.9)
    buzz = np.sign(np.sin(2 * np.pi * 168 * t)) * ((t % 0.45) < 0.27) * (0.8 + 0.2 * np.sin(2 * np.pi * 23 * t))
    save("Phone_Buzz", level(band(buzz, 120, 1500), 0.45))
    t = seconds(2.4)
    dial = (np.sin(2 * np.pi * 440 * t) + np.sin(2 * np.pi * 480 * t)) * (t < 1.9) * np.minimum(1, t * 60)
    save("Phone_Dial", level(band(dial + 0.02 * noise(2.4), 300, 3400), 0.35))
    save("Phone_Send", level(bell(987.8, 0.3) + np.pad(bell(1480, 0.22), (int(0.08 * RATE), 0)), 0.25))


def tape():
    t = seconds(0.9)
    tear = level(band(noise(0.9), 300, 8000), 1.0) * (np.repeat(rng.uniform(0, 1, 60), len(t) // 60 + 1)[: len(t)] ** 2) * np.interp(t, [0, 0.03, 0.6, 0.9], [0, 1, 0.7, 0])
    slip = np.sin(2 * np.pi * np.cumsum(np.interp(t, [0, 0.25, 0.9], [900, 90, 300])) / RATE) * np.exp(-t / 0.3)
    save("Tape_Tear", level(tear + 0.5 * slip, 0.6))
    save("Menu_Move", click(0.16, 1500))
    save("Menu_Pick", level(np.concatenate([click(0.5, 900), np.zeros(1200), click(0.35, 1500)]), 0.35))


def police():
    """The car itself. The siren is help_coming()."""
    n = 6
    t = seconds(n)
    firing = 34 + 1.2 * band(noise(n), 0.3, 3) / 0.01
    engine = sum(np.sin(2 * np.pi * k * np.cumsum(firing) / RATE + k) / k ** 0.8 for k in range(1, 15))
    engine = level(band(engine, 40, 900), 0.6) * (1 + 0.15 * band(noise(n), 8, 30) / 0.02) + level(band(noise(n), 300, 2500), 0.10)
    save("Car_Engine", level(loop(engine, 0.5), 0.6))
    n = 7
    stones = np.zeros(int(n * RATE))
    for _ in range(2600):
        s = seconds(0.02)
        add(stones, band(rng.standard_normal(len(s)), 700, 5000) * np.exp(-s / 0.004) * rng.uniform(0.1, 1) ** 2, rng.uniform(0, n - 0.05))
    save("Car_Gravel", level(loop(stones + level(band(noise(n), 200, 1200), 0.4), 0.5), 0.6))
    t = seconds(1.3)
    skid = level(band(noise(1.3), 500, 4200), 1.0) * np.interp(t, [0, 0.1, 0.8, 1.3], [0, 1, 0.8, 0])
    save("Car_Stop", level(skid + 0.12 * np.sin(2 * np.pi * np.cumsum(np.interp(t, [0, 1.3], [1900, 1500])) / RATE) * np.interp(t, [0, 0.5, 1.1, 1.3], [0, 1, 0.6, 0]), 0.5))
    shut = np.zeros(int(0.8 * RATE))
    add(shut, thud(92, 0.05, 0.6, 0.9), 0)
    add(shut, click(0.6, 1100), 0.012)
    add(shut, thud(140, 0.03, 0.8, 0.4), 0.05)
    save("Car_Door", level(shut, 0.8))
    chatter = np.zeros(int(2.6 * RATE))
    add(chatter, level(band(noise(0.12), 900, 3200), 0.7), 0)
    t = seconds(1.9)
    buzz = np.sign(np.sin(2 * np.pi * np.cumsum(118 + 22 * band(noise(1.9), 0.8, 4) / 0.012) / RATE)) + 0.4 * noise(1.9)
    words = np.clip(band(noise(1.9), 3, 7) / 0.02, 0, 1)
    add(chatter, level(band(sum(band(buzz, lo, hi, 0.12) * (0.55 + 0.45 * np.sin(2 * np.pi * r * t + lo)) for lo, hi, r in ((380, 760, 3.1), (1000, 1900, 4.3), (2300, 2900, 2.3))) * words, 450, 2800), 0.55), 0.18)
    add(chatter, level(band(noise(0.2), 900, 3200) * np.exp(-seconds(0.2) / 0.06), 0.8), 2.2)
    save("Police_Radio", level(chatter, 0.6))
    # The siren from close by: two whole wails, so it can go round and round.
    t = seconds(9.2)
    turn = np.cumsum(930 - 330 * np.cos(2 * np.pi * t / 4.6)) / RATE
    wail = np.tanh(1.5 * (np.sin(2 * np.pi * turn) + 0.4 * np.sin(4 * np.pi * turn) + 0.25 * np.sin(6 * np.pi * turn)))
    near = wail.copy()
    for delay, loud in ((0.09, 0.35), (0.21, 0.22), (0.38, 0.14)):
        near += loud * np.roll(wail, int(delay * RATE))
    save("Siren_Near", level(band(near, 400, 5200), 0.6))


def ring(pitches, last, length=0.5):
    """Something hard and small, struck once."""
    t = seconds(length)
    return level(sum(np.sin(2 * np.pi * p * rng.uniform(0.97, 1.03) * t) * np.exp(-t / (last * rng.uniform(0.6, 1.2))) for p in pitches), 1.0)


def the_window():
    """Breaks once in the whole game, so it has to be right: the blow, the pane, and then it rains glass on wood."""
    out = np.zeros(int(3.2 * RATE))
    add(out, thud(88, 0.06, 1.2, 0.9), 0)
    t = seconds(0.5)
    add(out, level(band(noise(0.5), 1800, 14000) * np.exp(-t / 0.055), 1.0), 0.004)
    add(out, level(band(noise(0.5), 500, 3500) * np.exp(-t / 0.03), 0.7), 0.0)
    for _ in range(46):
        add(out, ring(rng.uniform(1900, 9500, 4), rng.uniform(0.02, 0.09)) * rng.uniform(0.1, 0.55), abs(rng.normal(0.02, 0.07)))
    for _ in range(150):
        at = 0.22 + rng.gamma(1.6, 0.26)
        if at < 2.7:
            loud = rng.uniform(0.05, 1) ** 2 * np.exp(-(at - 0.2) / 0.7)
            add(out, ring(rng.uniform(2400, 11000, 3), rng.uniform(0.008, 0.045), 0.3) * 0.55 * loud, at)
            add(out, thud(rng.uniform(170, 320), 0.02, 1.0, 0.16) * loud, at)
    save("Glass_Break", level(np.tanh(1.5 * level(out, 1.0)), 0.95))


def night_time():
    """Somebody who is looking for something, and takes his time."""
    for i in (1, 2, 3):
        drawer = np.zeros(int(3.4 * RATE))
        t = seconds(0.75)
        slide = band(noise(0.75), 180, 1900) * np.interp(t, [0, 0.08, 0.6, 0.75], [0, 1, 0.7, 0]) * np.clip(1 + 0.6 * band(noise(0.75), 9, 40) / 0.03, 0.2, 2)
        add(drawer, level(slide, 0.5), 0)
        add(drawer, thud(rng.uniform(100, 130), 0.04, 0.8, 0.45), 0.72)
        for _ in range(rng.integers(6, 12)):
            add(drawer, ring(rng.uniform(900, 5200, 4), rng.uniform(0.01, 0.05), 0.25) * rng.uniform(0.05, 0.3), rng.uniform(0.95, 2.3))
            add(drawer, thud(rng.uniform(140, 260), 0.02, 1.2, rng.uniform(0.05, 0.22)), rng.uniform(0.95, 2.3))
        add(drawer, level(slide[::-1], 0.42), 2.45)
        add(drawer, thud(rng.uniform(95, 115), 0.05, 0.7, 0.6), 3.12 - 0.05 * i)
        save(f"Drawer_{i}", level(drawer, 0.6))
    # A board with nothing under it. Only once, and nobody says anything.
    hollow = np.zeros(int(1.0 * RATE))
    add(hollow, thud(62, 0.13, 0.25, 1.0), 0)
    add(hollow, 0.35 * thud(93, 0.09, 0.1, 1.0), 0.004)
    add(hollow, 0.25 * creak(0.5, 80, 60, 0.6), 0.06)
    save("Hollow", level(hollow, 0.7))


def chores():
    n = 1.5
    t = seconds(n)
    pull = level(band(noise(n), 700, 9000), 1.0) * np.interp(t, [0, 0.05, 0.85, 0.95, n], [0, 0.8, 1, 0, 0]) * (1 + 0.6 * np.sign(np.sin(2 * np.pi * np.cumsum(np.interp(t, [0, 0.9, n], [150, 260, 260])) / RATE)))
    add(pull, 1.1 * click(1.0, 2600), 0.97)
    add(pull, thud(120, 0.04, 0.9, 0.3), 1.12)
    save("Tape_Rip", level(pull, 0.6))

    knob = np.zeros(int(1.2 * RATE))
    add(knob, thud(260, 0.02, 1.2, 0.5), 0)
    add(knob, click(0.6, 1500), 0.10)
    add(knob, ring((820, 1730, 2900), 0.06) * 0.35, 0.42)
    save("Stove_On", level(knob, 0.5))

    n = 7
    simmer = np.zeros(int(n * RATE))
    for _ in range(420):
        s = seconds(0.09)
        rise = np.interp(s, [0, 0.09], [rng.uniform(170, 420), rng.uniform(420, 900)])
        add(simmer, np.sin(2 * np.pi * np.cumsum(rise) / RATE) * np.sin(np.pi * s / 0.09) * rng.uniform(0.05, 1) ** 2, rng.uniform(0, n - 0.1))
    save("Soup", level(loop(level(simmer, 0.7) + level(band(noise(n), 1500, 6000), 0.10), 0.7), 0.45))

    n = 8
    t = seconds(n)
    drum = 1 + 0.45 * np.sin(2 * np.pi * 0.875 * t)
    slosh = level(band(noise(n), 250, 2200), 0.55) * drum
    motor = sum(np.sin(2 * np.pi * 58.0 * k * t + k) / k for k in range(1, 7))
    knocks = np.zeros(len(t))
    for i in range(7):
        add(knocks, thud(74, 0.07, 0.4, 0.5), i / 0.875 + 0.2)
    save("Washer", level(loop(slosh + 0.10 * motor + knocks, 0.8), 0.5))
    done = np.zeros(int(1.6 * RATE))
    add(done, thud(74, 0.08, 0.7, 0.8), 0)
    add(done, level(band(np.sign(np.sin(2 * np.pi * 118 * seconds(0.9))), 100, 1400), 0.6) * np.minimum(1, seconds(0.9) * 80), 0.35)
    save("Washer_Done", level(done, 0.55))

    n = 4.5
    t = seconds(n)
    water = level(band(noise(n), 900, 7000), 0.45) + level(drops(n, 700, 700, 3200, 0.007), 0.35)
    brush = level(band(noise(n), 2500, 8000), 0.5) * np.clip(np.sin(2 * np.pi * 3.6 * t), 0, 1) ** 0.7 * np.interp(t, [0, 1.1, 1.2, 4.1, 4.2, n], [0, 0, 1, 1, 0, 0])
    save("Brush_Teeth", level(water * np.interp(t, [0, 0.1, 1.0, 1.15, 3.9, 4.0, n], [0, 1, 1, 0.12, 0.12, 1, 0]) + brush, 0.45))

    eat = np.zeros(int(2.6 * RATE))
    for at, loud in ((0.0, 0.7), (0.55, 0.35), (1.15, 0.45), (1.9, 1.0)):
        add(eat, ring(rng.uniform(1700, 5200, 5), 0.05) * loud, at)
    save("Bowl", level(eat, 0.4))
    put = np.zeros(int(1.0 * RATE))
    add(put, thud(230, 0.03, 1.0, 0.5), 0)
    add(put, ring((1250, 2380, 3900, 5600), 0.10) * 0.8, 0.005)
    add(put, ring((1420, 2700, 4300), 0.07) * 0.5, 0.09)
    save("Bowl_Sink", level(put, 0.5))

    t = seconds(1.4)
    cloth = level(band(noise(1.4), 350, 3600), 1.0) * np.clip(band(noise(1.4), 3, 12) / 0.02, 0, 1.4) * np.sin(np.pi * t / 1.4) ** 0.7
    add(cloth, thud(70, 0.12, 0.3, 0.5), 0.25)
    save("Lie_Down", level(cloth, 0.45))
    bag = level(band(noise(0.8), 1500, 9000), 1.0) * np.clip(band(noise(0.8), 8, 45) / 0.03, 0, 1.6) * np.hanning(int(0.8 * RATE))
    add(bag, thud(120, 0.06, 0.8, 0.5), 0.35)
    save("Bag", level(bag, 0.5))
    sweep = level(band(noise(0.9), 900, 6500), 1.0) * np.interp(seconds(0.9), [0, 0.25, 0.7, 0.9], [0, 1, 0.5, 0])
    save("Broom", level(sweep, 0.35))


os.makedirs(OUT, exist_ok=True)
for make in (rain, steps, tom, doors, house, static, help_coming, visitor_at_the_door, phone, tape, police,
             the_window, night_time, chores):  # New ones go last, or all the others change.
    make()
print("SOUNDS_OK", len(os.listdir(OUT)))

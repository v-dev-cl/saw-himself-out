"""Checks spoken lines with a speech recognizer (OpenAI's Whisper), and picks the best take of each.

  <voices folder>/env/Scripts/python.exe listen.py lines.json <folder with the .wav files>
VOICES is the folder where the models were downloaded.
Writes the number of the best take of every line to picked.json in that folder. Without takes, it only checks.
"""
import glob
import json
import os
import re
import sys

import librosa
import numpy as np
import torch
from transformers import WhisperForConditionalGeneration, WhisperProcessor

HEAR = os.path.join(os.environ["VOICES"], "models", "hear")
VOICES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Voices")
FOLDER = sys.argv[2]
with open(sys.argv[1], encoding="utf-8") as f:
    script = json.load(f)
reader = WhisperProcessor.from_pretrained(HEAR)
model = WhisperForConditionalGeneration.from_pretrained(HEAR, dtype=torch.float16).to("cuda")
# The same thing, spelled another way.
SAME = {"911": "nine one one", "418": "four eighteen", "2009": "two thousand nine", "9": "nine", "ms": "miss", "mrs": "miss", "larch": "larch", "ellen's": "ellen", "okay": "ok"}


def words(text):
    text = re.sub(r"[^a-z0-9' ]", " ", text.lower().replace("-", " "))
    return " ".join(SAME.get(w, w) for w in text.split()).split()


def mistakes(a, b):
    """How many words to change to turn one into the other."""
    row = list(range(len(b) + 1))
    for i, x in enumerate(a, 1):
        last, row[0] = row[0], i
        for j, y in enumerate(b, 1):
            last, row[j] = row[j], min(row[j] + 1, row[j - 1] + 1, last + (x != y))
    return row[-1]


def hear(wav):
    with torch.no_grad():
        ids = model.generate(reader(wav, sampling_rate=16000, return_tensors="pt").input_features.to("cuda", torch.float16))
    return reader.batch_decode(ids, skip_special_tokens=True)[0].strip()


def pitch_of(wav):
    pitch, voiced, _ = librosa.pyin(wav, fmin=60, fmax=400, sr=16000)
    return float(np.nanmedian(pitch)) if voiced.mean() > 0.05 else 0.0


usual = {who: pitch_of(librosa.load(os.path.join(VOICES, who + ".wav"), sr=16000)[0]) for who in {l["who"] for l in script["lines"]}}
picked, wrong, count = {}, 0, 0
for line in script["lines"]:
    takes = sorted(glob.glob(os.path.join(FOLDER, line["name"] + "~*.wav"))) or [p for p in [os.path.join(FOLDER, line["name"] + ".wav")] if os.path.exists(p)]
    if not takes:
        continue
    count += 1
    best = None
    for path in takes:
        wav, rate = librosa.load(path, sr=16000)
        heard = hear(wav)
        bad = min(mistakes(words(heard), words(t)) for t in (line["text"], line.get("say", line["text"])))
        loud = np.flatnonzero(np.abs(wav) > 0.04 * np.abs(wav).max())
        length, pitch = (loud[-1] - loud[0]) / rate, pitch_of(wav)
        # Among good takes, the one at an ordinary speed, that sounds most like the person.
        speed = len(line["text"]) / max(length, 0.1)
        odd = abs(np.log(speed / 13)) + (abs(np.log2(pitch / usual[line["who"]])) if pitch and usual[line["who"]] else 0)
        if best is None or (bad, odd) < best[:2]:
            best = (bad, odd, path, heard, length, pitch)
    bad, odd, path, heard, length, pitch = best
    picked[line["name"]] = os.path.basename(path)
    wrong += bad > 0
    print(f"{'ok   ' if not bad else 'CHECK'} {os.path.basename(path):16s} {line['who']:14s} {length:5.2f} s, pitch {pitch:4.0f} of {usual[line['who']]:4.0f}" + ("" if not bad else f"\n        wanted: {line['text']}\n        heard:  {heard}"))
if any("~" in p for p in picked.values()):
    with open(os.path.join(FOLDER, "picked.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(picked, f, indent="\t")
print(f"LISTENED to {count} lines, {wrong} to check")

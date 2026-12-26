"""Speaks the lines of a script with Qwen3-TTS (Apache 2.0) on this PC's graphics card.

  <voices folder>/env/Scripts/python.exe speak.py lines.json <where to> [name of a line ...]
lines.json: {"voices": {"ruiz": {"like": "what he sounds like", "says": "a sentence to find the voice with"}},
             "lines": [{"name": "3.02", "who": "ruiz", "text": "Are you hurt?", "say": "the same, spelled the way it sounds, if that differs"}]}
A voice is invented once from its description, and kept in Art/Voices, so everyone keeps the same voice. Nobody real is copied.
Every line is spoken TAKES times, as <name>~1.wav, <name>~2.wav and so on. listen.py picks the best one.
"""
import json
import os
import sys
import time

import numpy as np
import soundfile as sf
import torch
from qwen_tts import Qwen3TTSModel

START = time.time()
MODELS = os.path.join(os.environ["VOICES"], "models")  # The folder where the models were downloaded.
with open(sys.argv[1], encoding="utf-8") as f:
    script = json.load(f)
out, only = sys.argv[2], sys.argv[3:]
VOICES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Art", "Voices")
TAKES, AT_ONCE = int(os.environ.get("TAKES", 2)), 8
os.makedirs(out, exist_ok=True)
os.makedirs(VOICES, exist_ok=True)


def model(name):
    return Qwen3TTSModel.from_pretrained(os.path.join(MODELS, name), device_map="cuda:0", dtype=torch.bfloat16, attn_implementation="sdpa")


def seed(text):
    torch.manual_seed(sum(text.encode()) % 100000)


missing = [w for w in script["voices"] if not os.path.exists(os.path.join(VOICES, w + ".wav"))]
if missing:
    design = model("design")
    seed(" ".join(missing))
    voices = [script["voices"][w] for w in missing]
    wavs, rate = design.generate_voice_design(text=[v["says"] for v in voices], language=["English"] * len(voices), instruct=[v["like"] for v in voices])
    for who, wav in zip(missing, wavs):
        sf.write(os.path.join(VOICES, who + ".wav"), wav, rate)
        print(f"VOICE {who}: {len(wav) / rate:.1f} s, {time.time() - START:.0f} s since the start", flush=True)
    del design
    torch.cuda.empty_cache()

base = model("base")
for who, voice in script["voices"].items():
    lines = [l for l in script["lines"] if l["who"] == who and (not only or l["name"] in only)]
    if not lines:
        continue
    prompt = base.create_voice_clone_prompt(ref_audio=os.path.join(VOICES, who + ".wav"), ref_text=voice["says"])
    # Lines of about the same length together, because a batch takes as long as its longest line.
    jobs = sorted(((l, take) for l in lines for take in range(1, TAKES + 1)), key=lambda job: (len(job[0]["text"]), job[1]))
    for at in range(0, len(jobs), AT_ONCE):
        batch = jobs[at:at + AT_ONCE]
        seed(who + os.environ.get("AGAIN", "") + str(at))
        wavs, rate = base.generate_voice_clone(text=[l.get("say", l["text"]) for l, _ in batch], language=["English"] * len(batch), voice_clone_prompt=prompt)
        for (line, take), wav in zip(batch, wavs):
            wav = np.asarray(wav, np.float32)
            sf.write(os.path.join(out, f"{line['name']}~{take}.wav"), wav * 0.8 / max(1e-4, np.abs(wav).max()), rate, subtype="PCM_16")
    print(f"LINES {who}: {len(lines)}, {time.time() - START:.0f} s since the start", flush=True)
print(f"SPOKEN_OK, {torch.cuda.max_memory_allocated() / 2**30:.1f} GB of graphics memory")

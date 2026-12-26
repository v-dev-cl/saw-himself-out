# Voices and moving mouths

`lines.json` has every line: who says it, and how it sounds (`phone`, `radio`, `shout`, `whisper` or `hush`). `say` is there when a line has to be
spelled differently to be spoken right. `Tools/test_voices.py` checks that the game and this file have the same words.

The recordings are in `Art/Voices/Lines`. To use one of your own, put it there under the same name and run the last step below.

**New recordings.** This needs an NVIDIA graphics card, the packages of [Qwen3-TTS](https://github.com/QwenLM/Qwen3-TTS), and `VOICES` set to the folder that
holds its models in `models/`. `../speech` is wherever you like.

1. `speak.py lines.json ../speech`: speaks the lines a few times each, on the graphics card. The voices were invented once from a description, and
   nobody real is copied. `Art/Voices/<who>.wav` keeps each one, so new lines sound like the old ones. Set `AGAIN=2` for other takes. Both models are
   Apache 2.0, from huggingface.co/Qwen.
2. `listen.py lines.json ../speech`: checks every word with a speech recognizer, and picks the best take of each line for `picked.json`.
3. `finish.py lines.json ../speech`: cuts the silence, and makes a telephone, a radio, a shout or a whisper of a line. Writes `Art/Voices/Lines`.

**Faces, and into the game.** `Tools\setup.ps1 -Only voices` does all of this, also after a change to a face in `Tools/make_heads.py`:

1. `hear_faces.py` in Unreal: works out how a face moves for each line of the deputies.
2. The test `SawHimselfOut.Tools.BakeFaces` in Unreal, with `FACE_OUT` set: writes those movements down.
3. `make_talk.py` in Blender, once for `Ruiz` and once for `Deputy`: puts them on our own heads, as 32 shapes, and writes `<name>.talk.json` for
   `Content/Speech`.
4. `import_talk.py` in Unreal: brings in the heads and the voices. A voice is named after the ID of its line: 3.01 becomes `V_3_01`. A name ending in
   `_w` is the whispered twin of a line, used while somebody is in the house.

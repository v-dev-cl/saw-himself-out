# Saw Himself Out

A short first-person horror game about a broken window. One house, one night, two endings.
Made with Unreal Engine 5.9 for Windows. It's a proof of concept made with an AI, not a full game in the making.

![The start screen: a house at night, with one lit window](pictures/title.jpg)

October 2011. It's Ellen's last night in her late father's house. The movers come at nine. She tapes up the last boxes, heats some soup, locks the
back door and goes to bed. At 2:47 in the morning, a window breaks.

**[Get the game on itch.io](https://v-dev-cl.itch.io/saw-himself-out)** (free, 64-bit Windows, a graphics card with DirectX 12)

**[Watch the demo video](https://youtu.be/QC0W9JEncis)** (a minute and a half, filmed in version 0.3.0, which had another story and no voices)

| | |
|---|---|
| ![A sheriff's deputy at the front door, asking whether she is hurt](pictures/the-deputy.jpg) | ![A man with a sack over his head in a hall, in the light of a flashlight](pictures/the-hunt.jpg) |
| ![The house in the rain](pictures/house.jpg) | ![Two deputies in front of their car, with its lights on](pictures/police.jpg) |

> **Spoilers:** [design/](design) and `Source/SawHimselfOut/Story` give away the whole story. Play first.

## What is in this repository

The code, the scripts, the voices and the design documents. The level, models, textures and other sounds are not here, because they take 1.4 GB
and some of them are Epic's and can't be shared as files. **One script builds them on your PC:** see
[Build it and change it](#build-it-and-change-it).

| Folder | What it holds |
|---|---|
| [Source](Source/SawHimselfOut) | The game, in C++ |
| [Tools](Tools) | Scripts that set everything up and build the house, the models, the uniforms, the music and the sounds |
| [Art/Voices](Art/Voices/Lines) | Every spoken line |
| [design](design) | The design, every line of the story, and how to work on the project |
| [pictures](pictures) | Pictures of the game |

## Where to look first

- **The man who hunts you:** [VisitorCharacter.cpp](Source/SawHimselfOut/Night/VisitorCharacter.cpp). He searches room by room, hears doors,
  steps and ringing phones, sees light from far away, and feels a flashlight on his back.
- **Suspense:** [SuspenseComponent.cpp](Source/SawHimselfOut/Night/SuspenseComponent.cpp). Four layers of music play in time with each other and
  rise as he gets closer. The picture turns into a worse tape at the same time.
- **The story:** [StoryDirector.cpp](Source/SawHimselfOut/Story/StoryDirector.cpp) is the only place that decides what happens next.
- **Faces that talk:** [TalkingHeadComponent.cpp](Source/SawHimselfOut/Night/TalkingHeadComponent.cpp) plays 32 shapes of a face in time with a
  recording. [make_talk.py](Tools/voices/make_talk.py) finds those shapes, from the movements that Unreal hears in the voice.
- **The uniforms are sewn:** [sew_uniforms.py](Tools/sew_uniforms.py) cuts them in Blender, hangs them on a body as simulated cloth, and sews on the
  pockets, badges and buttons.
- **The house is a script:** [house_layout.py](Tools/house_layout.py) is the floor plan, the furniture and the lamps as plain data, and
  [build_house.py](Tools/build_house.py) turns it into the level.
- **The music is a script too:** [make_music.py](Tools/make_music.py).
- **Tests that play the game:** [Checks](Source/SawHimselfOut/Checks). They hide in the closet, lure him with the radio, let the phone ring, and
  play the story to both endings.

## How it grew

| Grey boxes | Furniture | Now |
|---|---|---|
| ![Rooms made of plain boxes](pictures/grew-1-grey-box.jpg) | ![The same rooms with simple furniture](pictures/grew-2-furnished.jpg) | ![The same rooms with scanned furniture and old wallpaper](pictures/grew-3-realistic.jpg) |

## Build it and change it

**You need** a Windows PC with a good graphics card, 15 GB of free space besides the programs, and these three:

- [Unreal Engine 5.9](https://www.unrealengine.com/download), from the Epic Games launcher. It needs a free Epic account.
- [Visual Studio](https://visualstudio.microsoft.com/downloads/) with the workload *Game development with C++*. The free Community edition works.
- [Blender 5.3](https://www.blender.org/download/)

Then download this repository, open PowerShell in its folder, and run:

```powershell
powershell -ExecutionPolicy Bypass -File Tools\setup.ps1 -Check
powershell -ExecutionPolicy Bypass -File Tools\setup.ps1
```

The first line only tells you what is missing. The second builds the game, which took about 25 minutes on an RTX 3080 laptop. It downloads
the free scans and recordings from their own sites, copies the faces and walk animations from your own Unreal, teaches the faces to talk, makes
everything else, and plays the game's tests. If it stops, fix what it says and run it again. When it says `SETUP_OK`, open `SawHimselfOut.uproject` and press Play.

### With an AI assistant

Any assistant that can run commands on your PC can do most of this, for example Claude Code or Codex. Install the three programs yourself, open the
assistant in the folder of this repository, and ask for what you want:

> Read AGENTS.md, set the game up, and tell me when I can play it. Then make the flashlight last twice as long.

[AGENTS.md](AGENTS.md) tells it how to set up, where things are, how to check its work and what not to touch. An assistant in a web page can
read the code and suggest changes, but it can't build or run the game.

### Without Unreal

The checks of the floor plan and the script need only [Python 3](https://www.python.org/downloads/): `python -m unittest discover -s Tools`

## Made with AI

Claude, an AI, wrote the code and the text, and made the music, most sounds and some of the models with scripts. The voices are made by an AI too,
Qwen3-TTS: they were invented from written descriptions, and copy nobody real. A person decided what the game should be, played it, and said what was
wrong with it.

## Credits

- **Furniture, plants and surfaces:** scans from [Poly Haven](https://polyhaven.com), CC0
- **Footsteps:** cut from recordings by Gravity Sound, from Wikimedia Commons, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
- **Voices:** made with [Qwen3-TTS](https://github.com/QwenLM/Qwen3-TTS) by the Qwen team, Apache License 2.0
- **Walk animations, and the original of the faces and their movements:** Epic Games

The full list is in [ASSETS.md](ASSETS.md).

This game uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere.

## License

- **Code and scripts:** [MIT](LICENSE). Use them for anything.
- **Story, characters, dialogue, recordings, design documents and pictures:** change them for yourself, but don't sell them or use
  them in another game. This is also true where they appear inside the code. See [LICENSE-STORY.md](LICENSE-STORY.md).

Unreal Engine has its own license from Epic Games.

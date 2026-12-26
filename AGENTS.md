# Guide for AI coding agents

*Saw Himself Out* is a short first-person horror game for Windows, made with C++ and Python in Unreal Engine 5.9. There are no gameplay
Blueprints: the house, the models, the materials, the music and the sounds are all made by scripts, so you can change almost anything as text.
The man who hunts the player has no name in the game. In the code, the tools and this file he is called Tom.

This file tells you how to get it running, where things are, and how to check your work. [README.md](README.md) is for people.
**Spoilers:** `design/` and `Source/SawHimselfOut/Story` contain the whole story. Warn the person before you tell them any of it.

## Get it running

A fresh download has only code, scripts, voices and documents. This builds the rest:

```powershell
powershell -ExecutionPolicy Bypass -File Tools\setup.ps1 -Check
powershell -ExecutionPolicy Bypass -File Tools\setup.ps1
```

1. Run it with `-Check` first. It changes nothing, and lists what the PC still needs.
2. **Ask the person to install what is missing.** Unreal, Visual Studio and Blender are large, and have licenses that only they can accept. Unreal
   comes from the Epic Games launcher, which needs a free account.
3. Run it without `-Check`, **in the background: it takes 25 minutes on a fast laptop, and longer on others.** It downloads 400 MB,
   copies some files from the person's own Unreal, and ends with every test. If it stops, fix the reason and run it again: it carries on where it was.
4. Look for `SETUP_OK` in the last line. `SETUP_FAILED` says which log to read. The logs are in `Saved\Setup`.

It needs Windows. On a Mac, on Linux or in the cloud you can still edit the code and run the floor plan checks, but not build or run the game.

## Where things are

`Night/`, `Player/`, `UI/`, `World/` and `Checks/` are in `Source/SawHimselfOut`. The last column is what to give `Tools\setup.ps1` afterwards.

| To change | Look in | Then |
|---|---|---|
| What happens when | `Source/SawHimselfOut/Story/StoryDirector.cpp` | `-Only compile,tests` |
| What people say | The same file and `Tools/voices/lines.json`, word for word the same. See below | `-Only compile,voices,tests` |
| How Tom hunts | `Source/SawHimselfOut/Night/VisitorCharacter.*`, on top of `WalkerCharacter.*` | `-Only compile,tests` |
| The power cut, the clock, being caught or saved | `Night/NightDirector.*` and `Night/RescueScene.*` | `-Only compile,tests` |
| Music and the tape effect | `Night/SuspenseComponent.*` | `-Only compile,tests` |
| Walking, flashlight and its battery, phone | `Player/` | `-Only compile,tests` |
| Menus, subtitles, choices, everything drawn on the screen | `UI/ChapterHUD.*` | `-Only compile,tests` |
| Doors, lamps, TV, radio, rain, police car | `World/` | `-Only compile,tests` |
| Rooms, doors, furniture, lamps, trees | `Tools/house_layout.py` | floor plan checks, then `-Only house,tests,pictures` |
| Materials and how things look | `Tools/import_assets.py` | `-Only import,clothes,house,tests,pictures` |
| The shape of a model | `Tools/make_models.py`, `make_forest.py` | `-Only models,heads,import,clothes,house,tests,pictures` |
| A deputy's face | `Tools/make_heads.py` | `-Only heads,voices,import,clothes,house,tests` |
| The uniforms, or how fat the deputies are | `Tools/sew_uniforms.py`, and `UNIFORMS` in `Tools/dress_tom.py` | `-Only uniforms,clothes,tests` |
| Music and sounds | `Tools/make_music.py`, `make_sounds.py`, `cut_recordings.py` | `-Only models,heads,import,clothes,house,tests` |

After more than one kind of change, name all their steps in one go, in the order of the table below: `-Only compile,house,tests`.

**Every line has a recording** in `Art/Voices/Lines`, named after its number: `3.02` in `LOCTEXT("3.02", ...)`, in `lines.json` and in `3.02.wav`. A test
fails when the words differ. New words need a new recording, and [Tools/voices/README.md](Tools/voices/README.md) says how: it takes an NVIDIA graphics
card and a download of about 15 GB, so ask first. Or the person can record the line themselves, as a .wav file with that name. The deputies' mouths
follow whatever is in the file.

**Numbers and positions are repeated in some places.** When you change one, search for it:

- **Rules and numbers**, such as how long the battery lasts, are also in `design/design.md`. **What people say** is also in `design/script.md`.
- **Furniture:** the cameras in `Tools/views.py`, `Tools/capture_night.py` and `Checks/TourCheck.cpp` look at fixed places, and no test notices when
  they look at a bare wall. `StoryDirector.cpp` has fixed places for where people walk, and where boxes go.
- **Five clues** are hidden in the house, and nothing points at them. `design/design.md` lists them under "Five small things". Keep them when you move
  the sink, the thermostat, the closet, the hatch or the boxes.

## Build and check

**Close Unreal first.** Every step runs without a window. Run this in PowerShell, in the folder of the project:

```powershell
powershell -ExecutionPolicy Bypass -File Tools\setup.ps1 -Only compile,tests -Tests "Night.FlashlightRunsDown+Player"
```

The last line is `SETUP_OK` or `SETUP_FAILED`. Without `-Tests` it runs all of them.

| Step | What it does | Time on an RTX 3080 laptop |
|---|---|---|
| `compile` | Compiles the C++ code | 1 minute |
| `models`, `heads` | Make the models, music and sounds with Blender | 1.5 minutes |
| `voices` | Moves the deputies' mouths, and brings in the recordings. Uses up to 6 GB of memory | 7 minutes |
| `uniforms` | Sews the uniforms with Blender's cloth simulation | 2.5 minutes |
| `import` | Brings them into Unreal, and makes the materials | 1.5 to 2.5 minutes |
| `clothes` | Dresses Tom and the deputies | 0.5 minutes |
| `house` | Builds the level, and works out where Tom can walk | 0.5 minutes |
| `tests` | Plays the tests | 7 minutes for all, under 1 for a few |
| `pictures` | Takes pictures of every room, in `Saved\Views`. Look at them | 1 minute |

**The checks of the floor plan and the script** need no Unreal, and take seconds: `python -m unittest discover -s Tools`.
Without Python, use the one inside Blender:
`& "C:\Program Files\Blender Foundation\Blender 5.3\5.3\python\bin\python.exe" -m unittest discover -s Tools`

**The tests** play the real level. `-Tests` takes the start of a name, and joins several with `+`:

| Name | What it covers |
|---|---|
| `Night.TomCatches`, `Night.TomReallyWalks`, `Night.OpenDoors`, `Night.HidingInTheCloset`, `Night.BathroomLock` | Whether Tom finds her, walks everywhere, and can be escaped |
| `Night.TomFeels`, `Night.PuttingTheLightOut`, `Night.FlashlightRunsDown` | The flashlight |
| `Night.RadioLures`, `Night.LampsAndSwitches`, `Night.DeadSwitches` | TV, radio, lamps, the power cut |
| `Night.MusicRises`, `Night.StepsSound`, `Export.EverySound` | Music, sounds and voices |
| `Export.TheDeputies` | Whether the deputies' mouths move |
| `Night.TomFollows`, `Night.ThePolice` | Outside, and the police |
| `Story` | Start screen, tutorial, the whole story with both endings, the ringing phone |
| `Player`, `Door`, `Interaction` | Keys, doors, using things |
| `Tour` | Takes pictures and measures the speed. Look at them in `Saved\Tour` |

- After moving furniture, run at least `Night.OpenDoors+Night.TomReallyWalks+Night.HidingInTheCloset+Story`, and look at the pictures.
- Write new tests like those in `Source/SawHimselfOut/Checks`, with the helpers in `NightScript.h`.
- If you start `UnrealEditor-Cmd.exe` yourself, add `-unattended -RenderOffscreen -stdout -FullStdOutLogOutput`. Don't add `-nosound`: one test listens
  to the music.
- `sho.Start`, `sho.Beat` and `sho.Pace` jump to a part of the story. [design/workflow.md](design/workflow.md) explains them, and how to export the game.
- **Ask the person to play it** after a change they can see or hear. Tests can't tell whether it is scary, or whether a sound is right.

## Traps

- **Plan and Unreal axes are swapped.** The plan is in metres, x east and y north. In Unreal that point is `(y * 100, x * 100)`, in centimetres.
- **The level is rebuilt from scripts.** The `house` step replaces it, so changes made by hand in Unreal are lost. Put them in the scripts.
- **`Tools/models.json` is made by the model scripts.** Don't edit it.
- **Materials are only made when there are none.** The `import` step deletes them first. Running `import_assets.py` alone keeps the old ones.
- **Files loaded by name** are missing from an exported game unless their folder is listed in `Config/DefaultGame.ini`.
- **Tests find things by tag, not by label,** because labels don't exist in an exported game.
- **Unreal compiles several files as one,** in an exported game and in a fresh copy, so names in unnamed namespaces must differ between `.cpp` files.
- **Text on the screen needs a real font asset.** `ChapterHUD` has them. Without one, nothing is drawn and nothing complains.
- **Text people read** goes in `LOCTEXT` or `NSLOCTEXT`, so it can be translated.

## Rules

- **Never commit `Content/`, `Art/` (except `Art/Pictures` and `Art/Voices`), `Saved/` or `Builds/`.** They hold Epic's files, which
  can't be shared as files. `.gitignore` leaves them out. Don't force them in.
- **Keep the credits.** The game's Credits page and `ASSETS.md` must name Gravity Sound, Poly Haven, Qwen3-TTS and Epic. CC BY 4.0 and
  Epic's license ask for it.
- **Two licenses:** the code is MIT. The story, characters, dialogue and recordings are not, even inside the code. Read
  [LICENSE-STORY.md](LICENSE-STORY.md) before helping someone publish a changed version.
- **New files from the internet:** only from their original source, with a license that allows it. Add them to `Tools/sources.json` with a checksum and
  to `ASSETS.md`.
- If Unreal adds a `SecurityToken` to `Config/DefaultEngine.ini`, don't commit it.

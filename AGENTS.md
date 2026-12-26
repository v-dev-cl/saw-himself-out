# Guide for AI coding agents

*Saw Himself Out* is a short first-person horror game for Windows, made with C++ and Python in Unreal Engine 5.9. There are no gameplay
Blueprints: the house, the models, the materials, the music and the sounds are all made by scripts, so you can change almost anything as text.

This file tells you how to get it running, where things are, and how to check your work. [README.md](README.md) is for people.
**Spoilers:** `design/` and `Source/SawHimselfOut/Story` contain the whole story. Warn the person before you tell them any of it.

## Get it running

A fresh download has only code, scripts and documents. This builds the rest:

```powershell
powershell -ExecutionPolicy Bypass -File Tools\setup.ps1 -Check
powershell -ExecutionPolicy Bypass -File Tools\setup.ps1
```

1. Run it with `-Check` first. It changes nothing, and lists what the PC still needs.
2. **Ask the person to install what is missing.** Unreal, Visual Studio and Blender are large, and have licenses that only they can accept. Unreal
   comes from the Epic Games launcher, which needs a free account.
3. Run it without `-Check`, **in the background: it takes 15 minutes on a fast laptop, and longer on others.** It downloads 400 MB, copies some files from the person's own Unreal, and
   ends with every test. If it stops, fix the reason and run it again: it carries on where it was.
4. Look for `SETUP_OK` in the last line. `SETUP_FAILED` says which log to read. The logs are in `Saved\Setup`.

It needs Windows. On a Mac, on Linux or in the cloud you can still edit the code and run the floor plan checks, but not build or run the game.

## Where things are

| To change | Look in | Then |
|---|---|---|
| What people say, and what happens when | `Source/SawHimselfOut/Story/StoryDirector.cpp`, and keep `design/script.md` the same | compile |
| How Tom hunts | `Source/SawHimselfOut/Night/VisitorCharacter.*`, on top of `WalkerCharacter.*` | compile |
| The power cut, the clock, being caught or saved | `Night/NightDirector.*` and `Night/RescueScene.*` | compile |
| Music and the tape effect | `Night/SuspenseComponent.*` | compile |
| Walking, flashlight, phone | `Player/` | compile |
| Menus, subtitles, choices, everything drawn on the screen | `UI/ChapterHUD.*` | compile |
| Doors, lamps, TV, radio, rain, police car | `World/` | compile |
| Rooms, doors, furniture, lamps, trees | `Tools/house_layout.py` | floor plan checks, then `setup.ps1 -From house` |
| Materials and how things look | `Tools/import_assets.py` | `setup.ps1 -From import` |
| The shape of a model | `Tools/make_models.py`, `make_forest.py`, `make_heads.py` | `setup.ps1 -From models` |
| Music and sounds | `Tools/make_music.py`, `make_sounds.py`, `cut_recordings.py` | `setup.ps1 -From models` |

`setup.ps1 -From <step>` does that step and all later ones again. The steps are `download`, `mannequin`, `compile`, `faces`, `models`, `heads`,
`import`, `clothes`, `house` and `tests`. After changing only C++, `-From tests` is not enough: compile first, as shown below.

## Check your work

**Close Unreal before compiling or running any of these.** Use the engine folder that `setup.ps1 -Check` prints as `UE`, and full paths.

| What | How | Good when |
|---|---|---|
| Compile | `UE\Engine\Build\BatchFiles\Build.bat SawHimselfOutEditor Win64 Development "-Project=<path>\SawHimselfOut.uproject"` | `Result: Succeeded` |
| Floor plan, without Unreal | `python -m unittest discover -s Tools` | `OK` |
| All 30 tests | `powershell -ExecutionPolicy Bypass -File Tools\setup.ps1 -From tests` | `TESTS_OK` |
| Some tests | `UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe <project> -ExecCmds="Automation RunTests SawHimselfOut.Story;Quit" -unattended -RenderOffscreen -stdout` | `Result={Success}` for each, and no `Result={Fail}` |
| Pictures of the rooms | The same program with `-ExecCmds="py <full path>/Tools/capture_views.py"` | Look at the pictures in `Saved\Views` |

- Use `UnrealEditor-Cmd.exe` with `-unattended -RenderOffscreen`, so no window opens. Give it several minutes.
- Don't add `-nosound`: one test listens to the music.
- The tests play the real level. Write new ones like those in `Source/SawHimselfOut/Checks`, with the helpers in `NightScript.h`.
- `sho.Start`, `sho.Beat` and `sho.Pace` jump to a part of the story. [design/workflow.md](design/workflow.md) explains them, and how to export the game.
- **Ask the person to play it** after a change they can see or hear. Tests can't tell whether it is scary, or whether a sound is right.

## Traps

- **Plan and Unreal axes are swapped.** The plan is in metres, x east and y north. In Unreal that point is `(y * 100, x * 100)`, in centimetres.
- **The level is rebuilt from scripts.** `-From house` replaces it, so changes made by hand in Unreal are lost. Put them in the scripts.
- **`Tools/models.json` is made by the model scripts.** Don't edit it.
- **Materials are only made when there are none.** `-From import` deletes them first. Running `import_assets.py` alone keeps the old ones.
- **Files loaded by name** are missing from an exported game unless their folder is listed in `Config/DefaultGame.ini`.
- **Tests find things by tag, not by label,** because labels don't exist in an exported game.
- **An exported game compiles several files as one,** so names in unnamed namespaces must differ between `.cpp` files.
- **Text on the screen needs a real font asset.** `ChapterHUD` has them. Without one, nothing is drawn and nothing complains.
- **Text people read** goes in `LOCTEXT` or `NSLOCTEXT`, so it can be translated.

## Rules

- **Never commit `Content/`, `Art/` (except `Art/Pictures`), `Saved/` or `Builds/`.** They hold Epic's files, which can't be shared as files. `.gitignore`
  leaves them out. Don't force them in.
- **Keep the credits.** The game's Credits page and `ASSETS.md` must name Gravity Sound, Poly Haven and Epic. CC BY 4.0 and Epic's license ask for it.
- **Two licenses:** the code is MIT. The story, characters and dialogue are not, even inside the code. Read [LICENSE-STORY.md](LICENSE-STORY.md) before
  helping someone publish a changed version.
- **New files from the internet:** only from their original source, with a license that allows it. Add them to `Tools/sources.json` with a checksum and
  to `ASSETS.md`.
- If Unreal adds a `SecurityToken` to `Config/DefaultEngine.ini`, don't commit it.

# Working on the full project

These are the notes for the full project, which also has the folders `Content` (the level, models, textures and sounds as Unreal files) and
`Art` (what they were made from). **Neither is in the public repository,** so most of this won't run there. The floor plan checks do.

## Change things without code

Click one of these in the editor's Outliner and look at its Details panel.

| What | Where |
|---|---|
| Rain, snow or clear | `Weather`: Weather, and Drops for how heavy |
| How long the head start lasts | `NightDirector`: Head Start Seconds |
| How long the hunt lasts | `PlayHunt` in `Source/SawHimselfOut/Story/StoryDirector.cpp`: one time if she called 911, one if she asked Carol |
| What people say, and the order things happen in | The same file. [script.md](script.md) has every line |
| Which lamps start on, and how bright | Each lamp in the `Lamps` folder |
| How loud the TV and radio are to Tom | `Television` and `Radio` in the `Furniture` folder: Noise Radius |
| How bright the whole picture is | `Exposure` in the `Sky` folder: Exposure Compensation |
| How long the flashlight lasts | `BatterySeconds` in `Source/SawHimselfOut/Player/EllenCharacter.h` |

### Jump to a part of the story

Type these in the console (the key above Tab) before pressing Play in the editor, or add them to `-ExecCmds` as shown under Check.

| Command | What it does |
|---|---|
| `sho.Start 1` | Straight to the story. 0 is the start screen, 2 the tutorial, 3 just the house and Tom, -1 normal again |
| `sho.Beat 4` | With `sho.Start 1`, which part: 0 tape, 1 packing, 2 message, 3 door, 4 tour, 5 locking up, 6 realtor, 7 hunt |
| `sho.Pace 5` | People talk five times as fast |

## Check

Close the editor first. `UE` is the engine folder and `PROJECT` is the full path to the `.uproject`.

| What | How |
|---|---|
| Floor plan | `python -m unittest discover -s Tools` |
| Everything else: controls, Tom, the police, menus, the story and both endings | `UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe PROJECT -ExecCmds="Automation RunTests SawHimselfOut;Quit" -unattended -RenderOffscreen -stdout` |
| Whole house, played through | Same program, with `-ExecCmds="py Tools/walkthrough.py"` using the script's full path. Look for `WALK_OK` |
| Pictures of each room | Same again with `Tools/capture_views.py`. They go to `Saved/Views` |
| Pictures of the weather, the TV, the woods and a hunt | Same again with `Tools/capture_night.py`. They go to `Saved/Night` |

## Export for Windows

This makes a copy that runs without Unreal. Close the editor, then run:

```powershell
powershell -ExecutionPolicy Bypass -File Tools\export_windows.ps1
```

Look for `EXPORT_OK`. The game is `Builds\Saw Himself Out\SawHimselfOut.exe`. To play on another PC, copy the whole
`Saw Himself Out` folder. It needs 64-bit Windows and a graphics card with DirectX 12.

An exported game can break in ways the editor hides, so add `-Test` to make one in `Builds\Test` that can check itself. Run
`Builds\Test\SawHimselfOut\Binaries\Win64\SawHimselfOut.exe` with
`-ExecCmds="Automation RunTests SawHimselfOut;Quit" -unattended -RenderOffscreen -abslog=<full path to a new file>` and look for
`Result={Success}` in that file. `SawHimselfOut.Tour` in there also saves pictures to `Builds\Test\SawHimselfOut\Saved\Tour` and logs the
speed in each place.

- **Things loaded by name** in the code are left out of the export, unless their folder is listed in `Config/DefaultGame.ini`. Sounds go in
  `/Game/Audio` and materials in `/Game/Materials`.
- **Plants** need materials marked for many copies. `import_assets.py` stops if one isn't.
- **Tests find things by tag,** because the names in the Outliner don't exist in an exported game.
- **The first time a new copy closes,** the window goes away at once, but the program can stay in the background for up to a
  minute while the graphics driver finishes preparing effects.

## Rebuild the house

`Tools/house_layout.py` is the floor plan, the furniture and the lamps. After changing it, run these in order, with the
editor closed. They replace the whole level, so stop using them once the level is edited by hand.

| Step | How |
|---|---|
| 1. Bring in changed models, sounds or textures from `Art` | `-ExecutePythonScript=` with `Tools/import_assets.py` |
| 2. Dress Tom and the deputies again, only if step 1 remade the materials | `-EnablePlugins=GeometryScripting -ExecutePythonScript=` with `Tools/dress_tom.py`. Look for three lines with `DRESS_OK` |
| 3. Build the level | `-ExecutePythonScript=` with `Tools/build_house.py` |
| 4. Work out where Tom can walk | `-ExecCmds="py ..."` with `Tools/bake_navigation.py`. Look for `NAV_OK` |

These make what is in `Art`. Run them in Blender: `Tools/make_models.py`, `make_heads.py`, `make_forest.py`, `make_music.py`, `make_sounds.py`, and
`cut_recordings.py` right after `make_sounds.py`.
[ASSETS.md](../ASSETS.md) says where everything came from.

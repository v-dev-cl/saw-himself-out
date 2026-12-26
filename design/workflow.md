# Working on the full project

These notes need the finished project. [Tools/setup.ps1](../Tools/setup.ps1) builds it, as the [README](../README.md) explains. It makes two
folders that are not in the repository: `Content` (the level, models, textures and sounds as Unreal files) and `Art` (what they are made from).

## Change things quickly

Click one of these in the editor's Outliner and look at its Details panel. Those with a file name are in the code, so compile after changing them.

| What | Where |
|---|---|
| Rain, snow or clear | `Weather`: Weather, and Drops for how heavy |
| How long the head start lasts | `NightDirector`: Head Start Seconds |
| How long until help comes | `HelpIsComing` in `PlayWindow` and `HurryHelp` in `PlayHunt`, both in `Source/SawHimselfOut/Story/StoryDirector.cpp` |
| What people say, and the order things happen in | The same file. [script.md](script.md) has every line. A changed line needs a new recording: see [Tools/voices](../Tools/voices/README.md) |
| Which lamps start on, and how bright | Each lamp in the `Lamps` folder |
| How loud the TV and radio are to Tom | `Television` and `Radio` in the `Furniture` folder: Noise Radius |
| How bright the whole picture is | `Exposure` in the `Sky` folder: Exposure Compensation |
| How long the flashlight lasts | `BatterySeconds` in `Source/SawHimselfOut/Player/EllenCharacter.h` |

### Jump to a part of the story

Type these in the console (the key above Tab) before pressing Play in the editor, or add them to `-ExecCmds` as shown under Check.

| Command | What it does |
|---|---|
| `sho.Start 1` | Straight to the story. 0 is the start screen, 2 the tutorial, 3 just the house and Tom, -1 normal again |
| `sho.Beat 3` | With `sho.Start 1`, which part: 0 the evening, 1 the window, 2 the deputy, 3 the glass, 4 the hunt |
| `sho.Pace 5` | People talk five times as fast |

## Check

Close the editor first. `UE` is the engine folder and `PROJECT` is the full path to the `.uproject`.

| What | How |
|---|---|
| Floor plan, and that every line in the code has the same words as its recording | `python -m unittest discover -s Tools` |
| Everything else: controls, Tom, the police, menus, voices, the story and both endings | `UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe PROJECT -ExecCmds="Automation RunTests SawHimselfOut;Quit" -unattended -RenderOffscreen -stdout` |
| Whole house, played through | Same program, with `-FullStdOutLogOutput` and `-ExecCmds="py Tools/walkthrough.py"` using the script's full path. Look for `WALK_OK` |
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
`Result={Success}` in that file. Run one copy at a time, with its sound on: side by side they get so slow that tests run out of time, and one test
measures the music. `SawHimselfOut.Tour` in there also saves pictures to `Builds\Test\SawHimselfOut\Saved\Tour` and logs the
speed in each place.

- **Things loaded by name** in the code are left out of the export, unless their folder is listed in `Config/DefaultGame.ini`. Sounds go in
  `/Game/Audio` and materials in `/Game/Materials`. The movements of the mouths are plain files in `Content/Speech`, listed there too.
- **Plants** need materials marked for many copies. `import_assets.py` stops if one isn't.
- **Tests find things by tag,** because the names in the Outliner don't exist in an exported game.
- **The first time a new copy closes,** the window goes away at once, but the program can stay in the background for up to a
  minute while the graphics driver finishes preparing effects.

## Rebuild the house

`Tools/house_layout.py` is the floor plan, the furniture and the lamps. After changing it, close the editor and run the
setup again from the right step. It replaces the whole level, so stop using it once the level is edited by hand.

`Tools\setup.ps1 -From <step>` does the first of these that you need, and everything after it. `-Only house,tests` does just those.

| Step | What it does |
|---|---|
| `models` | Makes the models, the music and the sounds in `Art`, with Blender |
| `heads` | Makes the three heads in `Art`, with Blender |
| `voices` | Lets Unreal listen to the deputies, moves their faces with it, and brings in every recording |
| `uniforms` | Sews the uniforms in Blender, on bodies from Unreal |
| `import` | Brings `Art` into Unreal, and makes the materials again |
| `clothes` | Dresses Tom and the deputies |
| `house` | Builds the level from `house_layout.py`, and works out where Tom can walk |
| `tests` | Plays all the tests |

Each script says at the top how to run it by itself. To bring in only a few changed models, set `SHO_ONLY=Hat,Coat` before `import_assets.py`.

These make what is in `Art`: `Tools/make_models.py`, `make_forest.py`, `make_heads.py`, `make_cloth.py`, `sew_uniforms.py`, `make_music.py`, `make_sounds.py`,
and `cut_recordings.py` right after `make_sounds.py`.
[ASSETS.md](../ASSETS.md) says where everything came from.

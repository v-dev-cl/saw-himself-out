# Where everything came from

This is about the finished game. **Only the voices and one photo are in the public repository.** `Tools/setup.ps1`
downloads the other files, copies them from your own Unreal, or makes them. `Tools/sources.json` has the exact address and checksum of every download.

## Poly Haven

Public domain (CC0): free for any use, no credit needed. Downloaded from polyhaven.com on 25 December 2026.

**Furniture and objects**, fitted to the house by `Tools/make_models.py`:

- [ArmChair_01](https://polyhaven.com/a/ArmChair_01)
- [ClassicNightstand_01](https://polyhaven.com/a/ClassicNightstand_01)
- [CoffeeTable_01](https://polyhaven.com/a/CoffeeTable_01)
- [Shelf_01](https://polyhaven.com/a/Shelf_01)
- [Sofa_01](https://polyhaven.com/a/Sofa_01)
- [Television_01](https://polyhaven.com/a/Television_01)
- [alarm_clock_01](https://polyhaven.com/a/alarm_clock_01)
- [book_encyclopedia_set_01](https://polyhaven.com/a/book_encyclopedia_set_01)
- [boombox](https://polyhaven.com/a/boombox)
- [cardboard_box_01](https://polyhaven.com/a/cardboard_box_01)
- [covered_car](https://polyhaven.com/a/covered_car)
- [desk_lamp_arm_01](https://polyhaven.com/a/desk_lamp_arm_01)
- [dining_chair_02](https://polyhaven.com/a/dining_chair_02)
- [dining_table](https://polyhaven.com/a/dining_table)
- [drawer_cabinet](https://polyhaven.com/a/drawer_cabinet)
- [electric_stove](https://polyhaven.com/a/electric_stove)
- [hanging_picture_frame_02](https://polyhaven.com/a/hanging_picture_frame_02)
- [hanging_picture_frame_03](https://polyhaven.com/a/hanging_picture_frame_03)
- [industrial_wall_lamp](https://polyhaven.com/a/industrial_wall_lamp)
- [lightbulb_01](https://polyhaven.com/a/lightbulb_01)
- [old_bed_frame](https://polyhaven.com/a/old_bed_frame)
- [painted_wooden_cabinet](https://polyhaven.com/a/painted_wooden_cabinet)
- [plastic_broom](https://polyhaven.com/a/plastic_broom)
- [power_box_01](https://polyhaven.com/a/power_box_01)
- [pull_chain_light_socket](https://polyhaven.com/a/pull_chain_light_socket)
- [rubber_boots](https://polyhaven.com/a/rubber_boots)
- [side_table_01](https://polyhaven.com/a/side_table_01)
- [trashbag](https://polyhaven.com/a/trashbag)
- [vintage_suitcase](https://polyhaven.com/a/vintage_suitcase)
- [wall_clock](https://polyhaven.com/a/wall_clock)

**Trees and plants**, thinned out and planted by `Tools/make_forest.py`:

- [dead_tree_trunk_02](https://polyhaven.com/a/dead_tree_trunk_02)
- [dry_branches_medium_01](https://polyhaven.com/a/dry_branches_medium_01)
- [fern_02](https://polyhaven.com/a/fern_02)
- [fir_sapling](https://polyhaven.com/a/fir_sapling)
- [fir_sapling_medium](https://polyhaven.com/a/fir_sapling_medium)
- [grass_medium_02](https://polyhaven.com/a/grass_medium_02)
- [tree_stump_01](https://polyhaven.com/a/tree_stump_01)

**Scanned surfaces**, for walls, floors, ground, paint and cloth:

- [beige_wall_001](https://polyhaven.com/a/beige_wall_001)
- [decrepit_wallpaper](https://polyhaven.com/a/decrepit_wallpaper)
- [forest_leaves_02](https://polyhaven.com/a/forest_leaves_02)
- [forest_leaves_04](https://polyhaven.com/a/forest_leaves_04)
- [grey_roof_01](https://polyhaven.com/a/grey_roof_01)
- [leaf_scattered_gravel](https://polyhaven.com/a/leaf_scattered_gravel)
- [long_white_tiles](https://polyhaven.com/a/long_white_tiles)
- [old_linoleum_flooring_01](https://polyhaven.com/a/old_linoleum_flooring_01)
- [old_wooden_floor_02](https://polyhaven.com/a/old_wooden_floor_02)
- [painted_plaster_wall](https://polyhaven.com/a/painted_plaster_wall)
- [rough_linen](https://polyhaven.com/a/rough_linen)
- [square_tiles_03](https://polyhaven.com/a/square_tiles_03)
- [weathered_plank_siding](https://polyhaven.com/a/weathered_plank_siding)
- [wood_cabinet_worn_long](https://polyhaven.com/a/wood_cabinet_worn_long)
- [wood_planks_grey](https://polyhaven.com/a/wood_planks_grey)
- [wool_boucle](https://polyhaven.com/a/wool_boucle)
- [yellow_plaster](https://polyhaven.com/a/yellow_plaster)

## Gravity Sound, from Wikimedia Commons

[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/): free for any use, **but the credit must stay**. It is on the game's Credits page.
Downloaded on 25 December 2026 to `Art/Recordings`. `Tools/cut_recordings.py` cuts out single steps, cleans them and filters them.

- [Squeaky stairs down (Gravity Sound).wav](https://commons.wikimedia.org/wiki/File:Squeaky_stairs_down_(Gravity_Sound).wav)
- [Squeaky stairs up (Gravity Sound).wav](https://commons.wikimedia.org/wiki/File:Squeaky_stairs_up_(Gravity_Sound).wav)
- [Squeaky stairs up 2 (Gravity Sound).wav](https://commons.wikimedia.org/wiki/File:Squeaky_stairs_up_2_(Gravity_Sound).wav)
- [Walking on small wooden bridge (Gravity Sound).wav](https://commons.wikimedia.org/wiki/File:Walking_on_small_wooden_bridge_(Gravity_Sound).wav)
- [Wooden stairs (Gravity Sound).wav](https://commons.wikimedia.org/wiki/File:Wooden_stairs_(Gravity_Sound).wav)

## Epic Games

- The mannequin and its walk animations, from Unreal 5.9's own templates. They move Tom and the deputies. The mannequin itself is never seen.
- The head, eyes, teeth and skin detail of a MetaHuman that comes with Unreal 5.9. `Tools/make_heads.py` ages, fattens and paints it into different men.
- The movements of the deputies' mouths, which Unreal's MetaHuman Animator works out from the recordings.

They are part of the finished game under Epic's licenses.

## Voices

- Made on a PC with [Qwen3-TTS](https://github.com/QwenLM/Qwen3-TTS) by the Qwen team, Apache License 2.0. They are made by AI. The voices are invented
  from written descriptions, and copy nobody real. `Tools/voices` has every line, every description and every step.
- The recordings belong to the story, so [LICENSE-STORY.md](LICENSE-STORY.md) is about them too.

## Made for this game

- Models, by `Tools/make_models.py` and `make_forest.py`: BareBulb, Bath, Batteries, Bowl, BoxTape, BoxTapeAgain, Branches, BrokenPane, Coat, Counter, Curtains, CurtainsWide, DeadTrunk, DeputyHat, Door, Fern, FirA, FirB, FirC, FirFarA, FirFarB, Fridge, GlassShards, GrassPatch, Hat, HatchOpen, HatchRug, Key, KeyHook, LightSwitch, Mattress, PoliceCar, PoliceDoorLeft, PoliceDoorRight, PoliceWheel, Pot, RainDrop, Sink, SnowFlake, Stump, Terrain, Thermostat, Toilet, Washer
- The clothes of Tom and the sack over his head, by `Tools/dress_tom.py`
- The uniforms of the deputies, by `Tools/sew_uniforms.py`, with cloth from `Tools/make_cloth.py`. The county and its badge are invented
- The photo in the hall is the game's own house by day, taken in Unreal
- Music, by `Tools/make_music.py`
- All other sounds, by `Tools/make_sounds.py`

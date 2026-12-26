# Saw Himself Out (working title): POC design

First-person psychological horror, single-player, one chapter of about 15 minutes.
Unreal Engine 5.9, Windows. The full text of the chapter is in [script.md](script.md).

## Premise

October 2011. Ellen Pruitt spends one last night in her late father's house. The movers come at nine. It is an ordinary evening: boxes, soup,
the washer, bed. At 2:47 a window breaks, and somebody is in the house. A deputy comes, finds nobody and leaves. Then she wants to sweep up
the glass, and there is none in the kitchen. All of it is outside.

**What is really going on:** nobody broke in. A man has lived in the crawlspace since 2009, two years before her father died. He broke the window
himself, from inside, so that she would call the police, and they would come, and tell her there was nobody there.

**The rule:** everything before the glass fits an ordinary burglary. Five small things don't. Nobody mentions them and nothing points at them.

This is the second story (26 December 2026). In the first one a strange man texted, came in and was odd to her. The player knew what he was before he
knocked, and then only waited for it. [new-story.md](new-story.md) is the plan the change was made from.

## What the POC has to prove

1. **The turn works.** Players believe in the burglary, are relieved when the deputy leaves, and then see the glass.
2. **The phone mechanic works.** People who care about her call at the worst moment. Silencing it is how
   the player survives.
3. **The look and the voices work.** One small house at night, in rain, seen through a worn VHS tape, with every line spoken.

If these three land with test players, co-op and more chapters are worth discussing.

## Scope

| In | Out |
|---|---|
| One house, porch, driveway and the edge of the woods | Driving, town, other locations |
| Walk, crouch, flashlight, interact, phone | Combat, inventory, crafting |
| 2 choices, a break-in, a hunt, 2 endings | Branching storylines |
| The man, and two deputies whose mouths move | Other visible characters |
| The man searches the house, hears, sees and chases (decided 25 December 2026) | More than one hunter |
| Every line spoken, by invented voices, and subtitled (decided 26 December 2026) | Recorded actors |
| Start screen, tutorial, options | |
| Restart from last checkpoint | Save slots |
| Single-player | Co-op, voice chat, matchmaking |

## The house

Single storey, 12 × 9 m, ceilings at 2.4 m. The front door faces south, onto the porch.

```
                      N (back yard)
     0          5      6.5                  12 m
   9 +---[B]----+------+--------------------+
     |          | UTL  |                    |
 7.5 |          +-- ---+                    |
     | KITCHEN  |          ELLEN'S ROOM     |
     |                 |                    |
 6.3 |          | HALL +--------------------+
     |          |     [L]  BATHROOM         |
   5 +---  -----+      |                    |
 4.5 |          |      +--------------------+
     | LIVING          |                    |
     | ROOM     |          DAD'S ROOM       |
     |          |      |                    |
   0 +----------+-[F]--+--------------------+
                 S (porch, driveway, gate)
```

`[F]` front door, `[B]` back door, `[L]` the only inside door that locks, `UTL` utility closet.

| Space | Size (m) | Purpose |
|---|---|---|
| Hall | 1.5 × 7.5 | Spine of the house. Light switch hidden behind the bedroom door. One loud floorboard. |
| Living room | 5 × 5 | The last boxes. Window looks onto the driveway. |
| Kitchen | 5 × 4 | Stove, sink, and the window that breaks. Back door blocked by stacked boxes. |
| Utility closet | 1.5 × 1.5 | Breaker panel, washer, crawlspace hatch under a rug. |
| Dad's room | 5.5 × 4.5 | Nearly empty. The flashlight, and the closet door that won't stay shut. |
| Bathroom | 5.5 × 1.8 | The safe room. Locks from inside. |
| Ellen's room | 5.5 × 2.7 | Mattress on the floor, her bag, phone charger. |
| Outside | About 25 m of driveway | Rain, porch light, Ellen's car, gate at the road. A small porch behind the kitchen, where the glass lies. |

### Why she can't just leave

Players will try the front door straight away, so the house has to answer that fairly:

- **Front door:** an old deadbolt that needs a key from the inside too. The player locks it
  themselves and hangs the key on the hook. Later, the hook is empty.
- **Back door:** blocked by the boxes the player stacked there in the first five minutes.
- **Windows:** storm windows, screwed shut for winter. The broken one is over the sink, full of glass.

During the break-in the key is still on its hook, and she may run outside.

There is one way out during the second hunt: he drops the front door key by the hatch he came out of. Outside he follows her, and at the end of the
drive help comes sooner.

## Flow

| `sho.Beat` | Beat | Clock | Player does |
|---|---|---|---|
| 0 | An ordinary evening | 8:10 pm | Talks to Danny, tapes three boxes, does the chores, goes to bed. Learns the house without being taught |
| 1 | The window | 2:47 am | Lies in the dark. **Choice:** call 911, or text Danny. Then hides, moves, or gets to the bathroom |
| 2 | The deputy | 3:02 am | Lets Ruiz in, walks the house with him. **Choice:** the motel, or stay. He has to leave either way |
| 3 | The glass | 3:25 am | Takes the broom. Leans out of the window |
| 4 | The hunt | 3:27 am | Lights out. Hides from somebody who knows the house better than she does |
| – | Ending | – | Survived, or caught |

## Choices and flags

| Flag | Set by | Effect |
|---|---|---|
| `bCalled911` | Beat 1 | Help comes 135 s after the call if she called, 165 s after her text if she wrote to Danny |
| `bWantedMotel` | Beat 2 | She fetches her bag and he is called away, or he leaves at once |
| `Signs` (0–5) | Looking at the small things | The survived ending says how many she saw |

## The phone

The evening teaches it without saying why: the movers' text rings aloud, and she can silence the phone. Danny asks her to leave it on.

| When | Who |
|---|---|
| The break-in, 70 s before help comes | County 911 (missed call), or Danny if she only wrote to him |
| The hunt, 52 and 104 s in | Danny, who has heard from the county |

| Rule | Value |
|---|---|
| Warning before each ring | 1.5 s: the screen glows before it rings |
| A ring | He walks to where he heard it. Anyone within 26 m hears it |
| Silence control | Hold V for 0.6 s, works any time, with a small vibration sound |
| The screen | Lights her up while it glows, so he can see her |

## The same man, twice

| | The break-in | The hunt |
|---|---|---|
| What he wants | To look like a burglar: drawers, cupboards, a flashlight of his own | Her |
| How he moves | Slowly, room by room | Knows every door. Steps over the loud floorboard |
| What gives her away | Being seen or heard, as always | The same. He listens before he searches |
| The bathroom lock | Holds | Holds once, not for long |
| Help | 135 or 165 s | 170 s after her call, sooner at the end of the drive |
| What he says | Nothing | One line, through the bathroom door |

### Light and noise (decided 25 December 2026)

| Rule | Value |
|---|---|
| Flashlight | 150 s on a full battery. Dims and flickers below a quarter. Four spare pairs, 60% each |
| Television | Static, and a cold flickering light. Needs power |
| Radio | Static, and a voice that never makes words. Runs on batteries, so it works in the power cut |
| He hears either of them | Within 15 m. He walks over and turns it off |
| His steps | One sound each time a foot lands. Clearly above the rain at 5 m, through walls |
| His breath and gasp | Breathing carries about 12 m, less through walls. The gasp means he has seen her |
| His back | A third of a second of flashlight on his back makes him stop and turn round. If the light is still on, or she is close, he sees her. If it went out in time, he goes to look where it was |
| Steps | Real recordings, cut into single steps. Wood, tiles, gravel and leaves sound different. One board in the hall is loud |
| Winning | Stay hidden until help comes. A siren for the last 15 seconds, then the police |
| Losing | The morning after, the first time. Then one hint each time and the choice to try again from that part |
| Pausing | Esc opens the menu. Inside Unreal it is P |
| Dead lamps and switches | Ellen says the power is out, so it never looks like a fault |
| Outside | He follows her out. The trees turn her back at the edge of the yard |

Deputy Ruiz is fat, kind and close to retirement, and his partner Hale is on the way there. Their uniforms
are real cloth: draped, buttoned, and tight over the belly.

He always wears a linen sack over his head. He has no name in the game. In the code and the tools he is still called Tom, from the first story.

### The police (decided 25 December 2026)

The night used to end the moment the clock ran out, with nobody there. Now help is something the player sees, wherever she is hiding.

1. The siren gets closer, and flashing lights come up the drive through the trees. He is gone.
2. The car stops in front of the house, or before her if she stands in the way. Two deputies get out.
3. Ruiz calls her name and walks to her, through the house if he has to. He knocks if the bathroom is locked. The other one checks the porch
   and the yard.
4. He talks to her for about ten seconds. Then it is morning.

If something is in their way for a minute, the night ends anyway, so nobody gets stuck. After the break-in the same car comes without a siren, and only
Ruiz comes in.

## Five small things

All optional, none pointed out: no line, no sound, no music, nothing on the screen.

1. **Two bowls** in the sink. She used one.
2. **The heating** is on. She turned it off this morning, and says so on the phone.
3. **Dad's closet** is shut at night. It never stays shut, and she says that too.
4. **The rug** in the utility closet, over the hatch, has turned round while she ate.
5. **The tape.** One of the boxes she taped has been taped twice.

## Look and sound

**Look.** An old home video, with the date in the corner. The date also jumps the clock between beats.

- Light tape effect during play: soft image, slight colour bleed, grain, faint scan lines.
- Heavy effect only at the start, the end, and when he is close. It works as a proximity warning.
- Few light sources: warm lamps, a cold fridge, the porch light through rain. Real darkness between.

**Sound.** This does most of the scaring, so it gets real time in the plan.

- Voices are made on this computer from written descriptions (Qwen3-TTS), so they copy nobody. Whatever she says while somebody is in the house is
  whispered. The deputies' mouths follow their recordings. See `Tools/voices`.
- Rain on the roof all night, quieter in the middle of the house, loud by the windows.
- The house has a vocabulary: fridge hum, pipes, the one loud floorboard. Players learn it in
  beat 0 and hear it wrong in beats 3 and 4.
- **Music follows him** (decided 25 December 2026, instead of no music at all). Four layers that keep time with each other: a low drone, a pulse
  when he is near, strings when he is very near, drums when he is after her. Walls between them make it quieter. The tape effect rises
  with it.
- No loud stingers.

## Technical plan

Gameplay logic in C++, layout and look built in the editor through Epic's MCP connection. Every line
is marked as text to translate, so a Spanish version would be a translation and not a code change.

| Piece | What it does |
|---|---|
| `AEllenCharacter` | First-person movement, crouch, flashlight, footsteps by surface |
| `UInteractionComponent` + `IInteractable` | Finds the usable thing in view, and uses it |
| `ADoorActor` | Open, close, lock, chain, blocked. Reports its sounds to the story |
| `UPhoneComponent` | Message threads, replies, ringing, silence |
| `UChapterGame` | What outlives a level: options, checkpoint, her choices and clues |
| `AStoryDirector` | The order things happen in, and the title and tutorial. The only owner of story state |
| `UTalkingHeadComponent` | A head whose mouth follows a recording |
| `ANightDirector` | The break-in, the power cut, the hunt, the clock, the rescue |
| `AWalkerCharacter` | Anyone who walks: the man (`AVisitorCharacter`) and the deputies (`ADeputyCharacter`) |
| `ARescueScene`, `APoliceCarActor` | The end of the night |
| `USuspenseComponent` | The music and the tape effect, from how close he is |
| `AStoryItem` | Things in the house the story can make usable, show or hide |
| `AChapterHUD` | Everything drawn on the screen: menus, speech, choices, the phone |
| `M_Tape` | Post-process material with one strength setting |

Target: 60 fps at 1080p on an RTX 3080 laptop. Git with LFS from the first commit, because Epic
labels its MCP connection experimental.

## Build order

Steps 1 to 5 are done. Step 6 is next.

Each step ends in something playable.

1. **Grey box.** The house in plain blocks, walking, flashlight, doors.
2. **Story spine.** All beats run start to finish with text only, both endings reachable.
3. **The phone.** Messages, choices, silence, and beat 7 with a placeholder capsule as the man.
4. **The man.** Character model, idle, walk, look-at, the tour route.
5. **Look and sound.** Real assets, lighting, rain, VHS, audio, voices.
6. **Playtest.** Three to five people who haven't read this file. Watch, don't explain.

If step 3 isn't tense with grey boxes and a capsule, fix that before starting step 4.

## Assets

Scans from Poly Haven, recordings from Wikimedia Commons, and models, music and sounds made by scripts. [ASSETS.md](../ASSETS.md) lists them all.

## Title

The first idea, "The Viewing", is already the name of a game on Steam. A Steam store search on
25 December 2026 found nothing called "Saw Himself Out". That is not a trademark check, which is
worth doing before any public release.

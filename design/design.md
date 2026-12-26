# Saw Himself Out (working title): POC design

First-person psychological horror, single-player, one chapter of 10–15 minutes.
Unreal Engine 5.9, Windows. The full text of the chapter is in [script.md](script.md).

## Premise

October 2011. Ellen Pruitt is spending her last night in her late father's house, packing before
the sale. A man texts asking to see the place tonight. He comes, looks around politely, and lets
himself out. An hour later the realtor texts: the buyer cancelled that afternoon.

**What is really going on:** the man was never a buyer. He has been living in the crawlspace under
the house since 2009, two years before her father died. He took the buyer's name and Ellen's number
from the realtor's notes on the fridge. He sent the first text from under the house, and he never left.

The game never explains this in full. The clues let the player work it out, and the survived ending
confirms just enough: the oldest newspaper under the house is from 2009.

## What the POC has to prove

1. **The dread works.** Players feel uneasy during the tour, before anything has happened.
2. **The phone mechanic works.** He texts Ellen to hear where her phone rings. Silencing it is how
   the player survives.
3. **The look works.** One small house at night, in rain, seen through a worn VHS tape.

If these three land with test players, co-op and more chapters are worth discussing.

## Scope

| In | Out |
|---|---|
| One house, porch, driveway and the edge of the woods | Driving, town, other locations |
| Walk, crouch, flashlight, interact, phone | Combat, inventory, crafting |
| 3 dialogue choices, 1 survival sequence, 2 endings | Branching storylines |
| The man, and two deputies at the end (decided 25 December 2026) | Other visible characters |
| The man searches the house, hears, sees and chases (decided 25 December 2026) | More than one hunter |
| Subtitled text | Voice acting |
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
| Living room | 5 × 5 | Packing tutorial. Window looks onto the driveway. |
| Kitchen | 5 × 4 | Fridge with the realtor's notes. Back door blocked by stacked boxes. |
| Utility closet | 1.5 × 1.5 | Breaker panel, washer, crawlspace hatch under a rug. |
| Dad's room | 5.5 × 4.5 | Nearly empty. The closet door that won't stay shut. |
| Bathroom | 5.5 × 1.8 | The safe room. Locks from inside. |
| Ellen's room | 5.5 × 2.7 | Mattress on the floor, her bag, phone charger. |
| Outside | About 25 m of driveway | Rain, porch light, Ellen's car, gate at the road. |

### Why she can't just leave

Players will try the front door straight away, so the house has to answer that fairly:

- **Front door:** an old deadbolt that needs a key from the inside too. The player locks it
  themselves and hangs the key on the hook. Later, the hook is empty.
- **Back door:** blocked by the boxes the player stacked there in the first five minutes.
- **Windows:** storm windows, screwed shut for winter. Ellen comments on them early on.

There is one way out during the hunt: he drops the front door key by the hatch he came out of. Outside he follows her, and at the end of the
drive help comes sooner.

## Flow

| # | Beat | Clock | Length | Player does |
|---|---|---|---|---|
| 0 | The tape | – | 0:30 | Reads the interview opening |
| 1 | Packing | 6:40 pm | 3:00 | Learns controls, stacks boxes, may notice clues |
| 2 | The text | 7:25 pm | 1:00 | **Choice 1:** tonight, or tomorrow |
| 3 | The door | 7:50 pm | 1:00 | **Choice 2:** open, or keep the chain on |
| 4 | The tour | 7:55 pm | 3:00 | Shows the house. **Choice 3:** "Alone tonight?" |
| 5 | Goodbye | 8:15 pm | 0:45 | Hears him leave. Locks up, hangs the key |
| 6 | The realtor | 9:20 pm | 1:30 | Reads the text. Contacts 911 or Carol |
| 7 | The hunt | 9:31 pm | 3:00 | Lights out. Hide, silence the phone, wait, until the deputies find her |
| 8 | Ending | – | 0:45 | Survived, or caught |

If the player keeps the chain on, beat 4 is replaced by a short talk through the gap. He leaves
politely, and beat 5 runs as normal. He is under the house either way.

## Choices and flags

| Flag | Set by | Effect |
|---|---|---|
| `AgreedTonight` | Choice 1 | If false, he turns up anyway, "already on your road" |
| `LetHimIn` | Choice 2 | Decides tour or chain scene, and which of his later texts are used |
| `SaidAlone` | Choice 3 (or chain scene) | Decides his first text in the hunt |
| `CalledPolice` | Beat 6 | Help arrives after 160 s if true, 195 s if she only told Carol |
| `CluesFound` (0–5) | Beats 1 and 4 | Changes Ellen's line in the ending |

## The phone

The phone teaches one thing early and uses it against the player later.

- **Beat 1:** Carol sends three messages in a row while Ellen packs. Ellen mutters that the thing
  never shuts up, and the prompt shows how to silence it. The phone rings aloud again afterwards,
  because she is waiting for a call.
- **Beat 7:** the power is out and he is moving through the house. He texts. If the phone is not
  silenced, it rings, he stops, and he walks towards the sound.

| Rule | Value |
|---|---|
| His texts in beat 7 | 16, 42, 74 and 112 s after he comes out |
| Warning before each text | 1.5 s: the screen glows before it rings |
| A ring | He walks to where he heard it. Anyone within 26 m hears it |
| Silence control | Hold V for 0.6 s, works any time, with a small vibration sound |
| The screen | Lights her up while it glows, so he can see her |

The first plan was that the second ring always ends the night. With a man who really searches, being found is enough.

### Light and noise (decided 25 December 2026)

| Rule | Value |
|---|---|
| Flashlight | 150 s on a full battery. Dims and flickers below a quarter. Four spare pairs, 60% each |
| Television | Static, and a cold flickering light. Needs power |
| Radio | Static, and a voice that never makes words. Runs on batteries, so it works in the power cut |
| Tom hears either of them | Within 15 m. He walks over and turns it off |
| Tom's steps | One sound each time a foot lands. Clearly above the rain at 5 m, through walls |
| Tom's breath and gasp | Breathing carries about 12 m, less through walls. The gasp means he has seen her |
| His back | A third of a second of flashlight on his back makes him stop and turn round. If the light is still on, or she is close, he sees her. If it went out in time, he goes to look where it was |
| Steps | Real recordings, cut into single steps. Wood, tiles, gravel and leaves sound different. One board in the hall is loud |
| Winning | Stay hidden until the clock runs out. A siren for the last 15 seconds, then the police |
| Losing | The tape with Carol the first time, then one hint each time and the choice to try the night again |
| Pausing | Esc opens the menu. Inside Unreal it is P |
| Dead lamps and switches | Ellen says the power is out, so it never looks like a fault |
| Outside | Tom follows her out. The trees turn her back at the edge of the yard |

During the hunt Tom wears a linen sack over his head. On the tour he has a face.

### The police (decided 25 December 2026)

The night used to end the moment the clock ran out, with nobody there. Now help is something the player sees, wherever she is hiding.

1. The siren gets closer, and flashing lights come up the drive through the trees. Tom leaves.
2. The car stops in front of the house, or before her if she stands in the way. Two deputies get out.
3. Ruiz calls her name and walks to her, through the house if he has to. He knocks if the bathroom is locked. The other one checks the porch
   and the yard.
4. He talks to her for about ten seconds. Then the tape goes on.

If something is in their way for a minute, the night ends anyway, so nobody gets stuck.

## Clues

All optional, none highlighted. Each one adds to `CluesFound`.

1. **The sandwich.** Ellen bought two. There is one in the fridge.
2. **The thermostat.** She turned it off this morning. It is on.
3. **The closet.** Dad's closet is open again. Inside, a flattened patch of carpet and a blanket.
4. **His coat.** It is pouring outside and he is completely dry. Visible in the chain scene too.
5. **The switch.** He finds the hidden hall switch in the dark, without looking.

Clue 5 needs the tour, so a player who keeps the chain on can find four at most.

## Look and sound

**Look.** The frame is a police interview tape, which gives the VHS effect a reason to exist.

- Light tape effect during play: soft image, slight colour bleed, grain, faint scan lines.
- Heavy effect only at the start, the end, and when he is close. It works as a proximity warning.
- Few light sources: warm lamps, a cold fridge, the porch light through rain. Real darkness between.
- Timestamp in the corner, used to jump the clock between beats.

**Sound.** This does most of the scaring, so it gets real time in the plan.

- Rain on the roof all night, quieter in the middle of the house, loud by the windows.
- The house has a vocabulary: fridge hum, pipes, the one loud floorboard. Players learn it in
  beat 1 and hear it wrong in beat 7.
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
| `ANightDirector` | The power cut, the hunt, the clock, the rescue |
| `AWalkerCharacter` | Anyone who walks: Tom (`AVisitorCharacter`) and the deputies (`ADeputyCharacter`) |
| `ARescueScene`, `APoliceCarActor` | The end of the night |
| `USuspenseComponent` | The music and the tape effect, from how close Tom is |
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
5. **Look and sound.** Real assets, lighting, rain, VHS, audio.
6. **Playtest.** Three to five people who haven't read this file. Watch, don't explain.

If step 3 isn't tense with grey boxes and a capsule, fix that before starting step 4.

## Assets

Scans from Poly Haven, recordings from Wikimedia Commons, and models, music and sounds made by scripts. [ASSETS.md](../ASSETS.md) lists them all.

## Title

The first idea, "The Viewing", is already the name of a game on Steam. A Steam store search on
25 December 2026 found nothing called "Saw Himself Out". That is not a trademark check, which is
worth doing before any public release.

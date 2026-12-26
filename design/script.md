# Chapter script

Companion to [design.md](design.md). Every line has an ID so it can go straight into a string table.

**How to read it**

- `ELLEN (thought)` is a subtitle with no sound. She only comments in the moment, never looking back,
  so the opening doesn't give away who is being interviewed.
- `SMS` lines appear on the phone. `>` marks a player choice.
- **Clue** marks a line that adds to `CluesFound`. The player has to go and look to hear it.

**Characters**

| Name | Who |
|---|---|
| Ellen Pruitt, 31 | The player. Practical, tired, polite to a fault |
| "Tom Haskell", 50s | The man. Soft-spoken, considerate. Never raises his voice, never threatens |
| Carol Dietz | The realtor. Friendly, scattered, too many messages |
| Deputy Ruiz | Runs the interview. Heard, never seen |
| Dispatcher | 911 |

The man's rule: **everything odd he says has a reasonable explanation, and he offers it.**

---

## Beat 0: The tape

Black. Tape noise. Timestamp: `SAT OCT 15 2011  10:12 AM`. An empty table, a paper cup.

| ID | Who | Line |
|---|---|---|
| 0.01 | RUIZ | Tape one. Saturday the fifteenth. |
| 0.02 | RUIZ | Take your time. There's no wrong place to start. |
| 0.03 | RUIZ | Actually, start with the text message. |

The tape tears. Timestamp jumps to `FRI OCT 14 2011  6:40 PM`.

---

## Beat 1: Packing

Living room. Rain. One lamp. **Objective: Finish packing.**

| ID | Trigger | Who | Line |
|---|---|---|---|
| 1.01 | Start | ELLEN (thought) | Three more boxes. Then it's just a house. |
| 1.02 | First box taped | ELLEN (thought) | Back door's fine for these. Nobody's using it. |
| 1.03 | Looks at a window | ELLEN (thought) | He screwed the storm windows shut every October. Every single one. |
| 1.04 | Loud floorboard | ELLEN (thought) | Still there. I used to jump over that one. |
| 1.05 | Bedroom switch | ELLEN (thought) | Behind the door. Who puts a switch behind the door? |

Three messages arrive, a few seconds apart, ringing loudly each time.

| ID | Who | Line |
|---|---|---|
| 1.10 | SMS CAROL | Hi hon!! How's the packing |
| 1.11 | SMS CAROL | Left my notes on the fridge w/ buyer names + times. DON'T throw out |
| 1.12 | SMS CAROL | Also is the water heater gas or electric |
| 1.13 | ELLEN (thought) | This thing never shuts up. |

**Prompt: Hold [V] to silence the phone.** After the player does it:

| ID | Who | Line |
|---|---|---|
| 1.14 | ELLEN (thought) | Better leave it on, actually. Movers might call. |

Optional, in any order:

| ID | Trigger | Who | Line |
|---|---|---|---|
| 1.20 | Fridge, **Clue** | ELLEN (thought) | I bought two sandwiches. I'm sure I bought two. |
| 1.21 | Thermostat, **Clue** | ELLEN (thought) | I turned this off this morning. |
| 1.22 | Closet, **Clue** | ELLEN (thought) | Dad's old blanket. I thought I packed this. |
| 1.23 | Closet door | ELLEN (thought) | It never stays shut. It never has. |
| 1.24 | Dad's photo | ELLEN (thought) | He kept saying the house was noisy. I told him all old houses are noisy. |
| 1.25 | Fridge notes | *Note* | Tom Haskell, Columbus. Serious!! Wife, 2 kids. Will confirm day. / Ellen cell 555-0142 |

---

## Beat 2: The text

`7:25 PM`. The third box is stacked against the back door. The phone rings.

| ID | Who | Line |
|---|---|---|
| 2.01 | SMS UNKNOWN | Hello, this is Tom Haskell. Carol gave me your number for the house on Larch Road |
| 2.02 | SMS UNKNOWN | I am sorry for the short notice. Could I come and see it tonight |

**Choice 1**

| ID | | Line | Sets |
|---|---|---|---|
| 2.10 | > | Sure, tonight works. It's a bit of a mess. | `AgreedTonight = true` |
| 2.11 | SMS TOM | That is no trouble. Thank you Ellen | |
| 2.20 | > | Sorry, tonight's not good. Tomorrow? | `AgreedTonight = false` |
| 2.21 | SMS TOM | I understand Ellen. I am already on your road though. I will only be a minute | |

| ID | Who | Line |
|---|---|---|
| 2.30 | ELLEN (thought) | I don't think I told him my name. ...Carol must have. |

---

## Beat 3: The door

`7:50 PM`. Three slow knocks. No headlights came up the driveway.

**Choice 2: Open the door, or keep the chain on.**

### Opens the door (`LetHimIn = true`)

| ID | Who | Line |
|---|---|---|
| 3.01 | TOM | Evening. You must be Ellen. Tom. |
| 3.02 | ELLEN | Hi. Did you walk up? |
| 3.03 | TOM | Left the car down at the gate. Your drive's about washed out. |
| 3.04 | TOM | I'll take my boots off. I don't want to track anything in. |

He sets his boots side by side on the mat, facing out. Go to beat 4.

### Keeps the chain on (`LetHimIn = false`)

| ID | Who | Line |
|---|---|---|
| 3.10 | TOM | Evening. Ellen? It's Tom. |
| 3.11 | ELLEN | Hi. I'm sorry, it's just late, and I'm not really set up for this. |
| 3.12 | TOM | No, no. You're right to be careful. |
| 3.13 | TOM | Could I ask one thing? House this age, it'd have a crawlspace. |
| 3.14 | ELLEN | I think so, yeah. I've never been down there. |
| 3.15 | TOM | No. Cold, I'd think. |
| 3.16 | TOM | You all right out here on your own? |

**Choice 3** happens here, using lines 4.40 to 4.51.

| ID | Trigger | Who | Line |
|---|---|---|---|
| 3.17 | – | TOM | I'll let you get on. Goodnight, Ellen. |
| 3.18 | Looks at him, **Clue** | ELLEN (thought) | He's not even wet. |

His steps cross the porch. No sound of them on the gravel. Go to beat 5, chain version.

---

## Beat 4: The tour

`7:55 PM`. **Objective: Show him the house.** He follows a few steps behind and stops when she stops.

| ID | Trigger | Who | Line |
|---|---|---|---|
| 4.01 | Looks at coat, **Clue** | ELLEN (thought) | It's pouring. His coat's dry. |

**Living room**

| ID | Who | Line |
|---|---|---|
| 4.10 | TOM | Your dad had his chair here. Facing that way. |
| 4.11 | ELLEN | ...Yeah. How did you know? |
| 4.12 | TOM | Marks on the floor. |

There are marks in the carpet, if the player looks.

**Kitchen**

| ID | Who | Line |
|---|---|---|
| 4.15 | TOM | These all going tomorrow? |
| 4.16 | ELLEN | Movers come at nine. |
| 4.17 | TOM | Nine. That's early. |

**Hall.** He steps over the loud floorboard without looking down. If the hall light is off, he reaches
behind the bedroom door and turns it on.

| ID | Trigger | Who | Line |
|---|---|---|---|
| 4.20 | – | TOM | Funny place for a switch. |
| 4.21 | Was watching him, **Clue** | ELLEN (thought) | It took me years to stop feeling around for that. |

**Dad's room.** The closet door has drifted open. He lifts it slightly on its hinge and pushes. It clicks
shut and stays shut.

| ID | Who | Line |
|---|---|---|
| 4.30 | TOM | You have to lift it. |
| 4.31 | ELLEN | It's never done that for me. |
| 4.32 | TOM | They're all like that, these old doors. |
| 4.33 | TOM | You staying out here by yourself tonight? |

**Choice 3**

| ID | | Line | Sets |
|---|---|---|---|
| 4.40 | > | Just me. Last night in the place. | `SaidAlone = true` |
| 4.41 | TOM | Well. It's a good house to be quiet in. | |
| 4.50 | > | No, my brother's on his way. | `SaidAlone = false` |
| 4.51 | TOM | That's good. I didn't know you had a brother. | |

**Utility closet.** He stays in the hall and doesn't come in.

| ID | Who | Line |
|---|---|---|
| 4.60 | ELLEN | And that's laundry. There's a crawlspace under the rug, but you don't want to go down there. |
| 4.61 | TOM | No. Cold, I'd think. |

---

## Beat 5: Goodbye

### After the tour

| ID | Who | Line |
|---|---|---|
| 5.01 | TOM | You've been very kind. Would you have one of those flyers? For my wife. |
| 5.02 | ELLEN | Sure, they're in the kitchen. One second. |

**Objective: Get a flyer from the kitchen.** When the player picks it up, in this order: the loud
floorboard, the front door opening, the rain suddenly louder, the door closing. The hall is empty.
His boots are gone.

| ID | Who | Line |
|---|---|---|
| 5.03 | ELLEN | Tom? I've got your... |
| 5.04 | ELLEN (thought) | Okay. Goodnight, then. |

Note for staging: he stepped over that floorboard every time during the tour.

### After the chain

| ID | Who | Line |
|---|---|---|
| 5.10 | ELLEN (thought) | That was rude. Was that rude? |

A knock from under the kitchen floor. Then another, further along.

| ID | Who | Line |
|---|---|---|
| 5.11 | ELLEN (thought) | Pipes. |

### Both

**Objective: Lock up.** The player turns the key and hangs it on the hook.

| ID | Trigger | Who | Line |
|---|---|---|---|
| 5.20 | Key on hook | ELLEN (thought) | Key on the hook. Yes, Dad. |
| 5.21 | Looks out of the window | ELLEN (thought) | Can't see a car. Can't see the gate, either. |
| 5.22 | Uses mattress | ELLEN (thought) | Ten minutes. Then the bathroom boxes. |

The tape tears.

---

## Beat 6: The realtor

`9:20 PM`. Ellen's room, with the lamp on. The phone rings.

| ID | Who | Line |
|---|---|---|
| 6.01 | SMS CAROL | Sorry so late hon!! Totally forgot to say. Tom Haskell cancelled this afternoon |
| 6.02 | SMS CAROL | Wants to try again Thursday if you leave me the key |
| 6.03 | SMS ELLEN | He came tonight |
| 6.04 | SMS CAROL | Who did |
| 6.05 | SMS ELLEN | Tom |
| 6.06 | SMS CAROL | Ellen I was on the phone with Tom at 8. He's in Columbus |

**Player choice: Call 911, or ask Carol for help.**

### Calls 911 (`CalledPolice = true`)

| ID | Who | Line |
|---|---|---|
| 6.10 | DISPATCHER | 911, what's the address of your emergency? |
| 6.11 | ELLEN | 418 Larch Road. A man was here. He said he was somebody else. |
| 6.12 | DISPATCHER | Is he in the house now, ma'am? |
| 6.13 | ELLEN | No. No, he left. I heard him leave. |
| 6.14 | DISPATCHER | Did you see him leave? |

Four seconds of rain. No prompt, no answer.

| ID | Who | Line |
|---|---|---|
| 6.15 | DISPATCHER | Ma'am? Is there a room there with a lock on it? |
| 6.16 | ELLEN | The bathroom. |
| 6.17 | DISPATCHER | I have a deputy at the Route 9 crossing. Go in there, lock it, and keep your ph... |

### Asks Carol (`CalledPolice = false`)

| ID | Who | Line |
|---|---|---|
| 6.20 | SMS ELLEN | Someone was here. He said he was Tom |
| 6.21 | SMS CAROL | Is he gone |
| 6.22 | SMS ELLEN | Yes. I heard the door |
| 6.23 | SMS CAROL | Did you SEE him go |
| 6.24 | SMS CAROL | Ellen lock yourself in the bathroom. I'm calling the sheriff right now |

**Chain version:** 6.13 becomes "He left. I heard him on the porch." and 6.22 becomes "Yes. I heard him
on the porch".

### Both

| ID | Who | Line |
|---|---|---|
| 6.30 | SMS TOM | It's not that cold down here |

One second. Every light in the house goes out.

---

## Beat 7: The phone

`9:31 PM`. **Objective: Hide.** The hatch in the utility closet bangs open once. After that, he is quiet.

If the player tries to leave:

| ID | Trigger | Who | Line |
|---|---|---|---|
| 7.01 | Front door | ELLEN (thought) | The key. It was on the hook. I put it on the hook. |
| 7.02 | Back door | ELLEN (thought) | The boxes. I'd never move them quietly. |
| 7.03 | Window | ELLEN (thought) | Screwed shut. Every October. Every single one. |
| – | Takes the key from the floor by the hatch | ELLEN (thought) | He had it with him. The front door. The road. |
| – | Reaches the end of the drive | ELLEN (thought) | The gate. There's no car at the gate. There never was. |

The key on the floor is the only other way out. At the end of the drive, help comes sooner.

His messages. Each one makes the screen glow for 1.5 seconds, then rings if the phone is not silenced.

| ID | When | Line |
|---|---|---|
| 7.10 | 16 s, `SaidAlone` | You said it was just you |
| 7.11 | 16 s, not `SaidAlone` | What time does your brother get here |
| 7.12 | 42 s, phone silenced | I can't hear your phone Ellen |
| 7.12b | 42 s, phone not silenced | I like your ringtone Ellen |
| 7.13 | 74 s, flashlight off | Your dad never locked that door |
| 7.14 | 74 s, flashlight on | You can put the light out. I know where everything is |
| 7.15 | 112 s | He used to talk to me through the floor. He thought I was the pipes |

If the phone rings, he walks to where he heard it. If he reaches her, go to **Caught**.

### The police

When the clock runs out, blue and red lights come up the drive and Tom is gone.

| ID | Who | Line |
|---|---|---|
| – | ELLEN (thought) | Blue lights. In the trees. They're here. |
| – | RUIZ | Sheriff's department! Ellen Pruitt? |
| – | RUIZ, 13 s later | Ellen? It's the police! Come on out, you're safe! |
| – | RUIZ, at a locked bathroom | Ma'am? Sheriff's department. It's all right. You can open the door. |
| – | RUIZ, 9 s later | All right, ma'am. I'm coming in. |

When he finds her:

| ID | Who | Line |
|---|---|---|
| – | RUIZ | Hey. Hey, it's all right. You're Ellen? |
| – | ELLEN | He was under the house. The whole time, he was under the house. |
| – | RUIZ | Stay with me. Don't go back in there. |

---

## Ending A: Survived

The tape tears. `SAT OCT 15 2011  10:58 AM`. The same table.

| ID | Who | Line |
|---|---|---|
| 8.01 | RUIZ | We went under the house this morning. |
| 8.02 | RUIZ | There's a bed down there. Cans. A lot of newspapers. |
| 8.03 | ELLEN | It's been empty since April. Since Dad died. |
| 8.04 | RUIZ | The oldest one's from 2009. |

Her last line depends on `CluesFound`:

| ID | Clues | Line |
|---|---|---|
| 8.10 | 0–1 | I didn't notice anything. He was nice. He was really nice. |
| 8.11 | 2–3 | There were things. I told myself they were nothing. |
| 8.12 | 4–5 | I knew. Some part of me knew. And I was polite to him. |

Black. `THREE WEEKS LATER`. A phone rings, in a different room, with no rain.

| ID | Who | Line |
|---|---|---|
| 8.20 | SMS UNKNOWN | This place is warmer |

Title.

---

## Ending B: Caught

He reaches her. Black.

| ID | Who | Line |
|---|---|---|
| 9.01 | TOM | There you are. |

The first time, the tape tears. `SAT OCT 15 2011  10:58 AM`. The same table. It was Carol on the tape the whole time.
After that, only one hint and the choice to try the night again.

| ID | Who | Line |
|---|---|---|
| 9.10 | RUIZ | And after 9:41 she didn't answer. |
| 9.11 | CAROL | No. |
| 9.12 | RUIZ | Nothing since? |
| 9.13 | CAROL | I got one this morning. From her phone. |
| 9.14 | RUIZ | What did it say? |
| 9.15 | CAROL | It said the house is off the market. |

Title.

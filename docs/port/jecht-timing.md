# Jecht timing

> 27 and 28 November 2026. Built: one switch, the times and a live counter in the battle's top-left lines, tried by
> the owner on the Steam Deck. 29 November: Square's time in the finisher after two strong hits, the HP link. USA disc,
> `obj/p_ten200.objx` and `battle.bin` (inside `general_archive/main/main.bin`) read from the game image; the game's
> code read in the battle overlay and main; trials in the port (`D012_TRACE_JECHT=1`, [Checked in the
> game](#checked-in-the-game)).

The owner asked for a cheat that helps the player time Jecht's Bravery attacks, at first at two levels:

1. **Times**: a small panel that gives the timing in milliseconds.
2. **Times and cue**: the same, and a picture that shows when to press the Bravery button.

Both were built (the cue as the owner's live counter); after trying them on the Deck the owner chose one level
(28 November): the row is off, or on with the times and the counter.

V = read in the code or the data. T = seen in the game's trials. I = inferred.

## How Jecht's Bravery attacks work

Jecht's Bravery attacks are **Jecht Rush** on the ground (ability command 500) and in the air (command 520). Each
is a chain of up to three hits. The game's own line for him: "His ferocious melee strikes can be charged to savage
extremes." Two timings matter.

**When the button is pressed during a hit picks the next hit (V, T).** For each press, main `0x08848160` (the attack
selector) goes through Jecht's attack records in their order and asks battle `0x08AB81E0` about each follow-up: it
accepts one when the current attack (`*(char+0x101C)`) is the stage before it in a `comb` entry and the current
motion's frame, `char+0x1A8`, is in the stage's `[min_frame, max_frame)`. The first attack accepted comes out. Jecht's
`comb` has 18 entries for the ground rush and 10 for the air rush, all on when Jecht Rush is equipped (`alt_command`
500 or 520). Each hit has three windows inside its follow-up window (ranged event `0x01`): early, middle and late.
Early and late give the weak hit again; the middle one gives the `MIDDLE` or `HIGH` hit, the strong one (I: by name,
and its stage starts effect 51 where the weak ones start 52).

**Where the windows touch, the weak hit wins (T).** The weak hits come first in Jecht's attack records, so on a frame
that is in both, the selector takes the weak one. The strong window is therefore the middle window without its first
two frames and its last two.

**A press before the window is dropped (T).** Nothing keeps it for later (the follow-up event's buffer is 0). A press
from the cancel window on (frame 36 of a ground punch, 56 of an air punch) starts a new combo instead.

**The hit must land, except in EX Mode (V, T).** The selector only asks for a follow-up when battle `0x08B2FD90` agrees:
the fighter's follow-up flag (`char+0x380 & 8`) and the punch has connected (`char+0x380 & 0x1000`, or
`char+0x384 & 0x08000000`). In the trials, presses in the window after a missed punch were never checked. In EX Mode,
Jecht's feature bit `0x4` (battle `0x08B343D0`) lets battle `0x08B2FEA0` answer instead, without the hit: his rush goes
on after a miss. The windows are the same.

**How long the button is held at the start of a weak hit sets its strength (V, T).** The weak hits (`LOW` and
`AIR_LOW`) have `plya` flag `0x800`: they are charge actions, records in `battle.bin`'s `chrg` chunk (106 records of
`0x6C` bytes, looked up by main `0x08811A24`, started by main `0x08811768`). While the Bravery button is held, Jecht
winds up (motion 10000 on the ground, 10010 in the air); the charge state at `char+0xD40` counts the frames held at
`+0x08`. On release the punch starts, one of three variants with stronger hit records: under 16 frames held, the first;
from 16 frames (267 ms), the second; from 32 frames (533 ms), the third. The wind-up flashes at 16 (effect 23) and 32
(effect 87). Holding longer keeps the wind-up going. The strong hits (`MIDDLE`, `HIGH`) have no wind-up.

**The up and down versions follow the stick (T).** `LAND_MIDDLE_UP_`, `LAND_HIGH_UP` and `AIR_HIGH_DOWN` need a
selector bit (`plya` flags `0x200000`, `0x400000` against selector `+0x78`), and they share their plain version's
window. With the stick held up at the press, the finisher came out as `LAND_HIGH_UP` (29 November), and the guide a
player linked names each combo by the stick at each strong press (neutral, up, down). With the stick left alone, a
strong finisher came out as `LAND_HIGH_UP` once, against a Lightning that was probably in the air (I: the game may
choose by height too), and as `LAND_HIGH` against one standing. The cheat names the window, not the version.

### The strong windows

Frames are the hit's own motion clock (`char+0x1A8`), from the punch's start (after the wind-up) or from the strong
hit's start: 60 to a second of game time. A battle updates 30 times a second, 2 frames each, and the game checks a
press at the frame its update reaches, so a 6-frame window is 3 updates, 100 ms. Milliseconds are frame × 16.7.

| During | Strong window (frames) | (ms) | Strong hit | Measured |
| --- | --- | --- | --- | --- |
| Ground punch 1 or 2 (`LAND_LOW_1`, `LAND_LOW_2`) | **20–25** | **333–433** | `LAND_MIDDLE_2`, `LAND_MIDDLE_3` | T: 20, 22, 24 strong; 8–18 and 26–34 weak; 36 a new combo |
| Ground `LAND_MIDDLE_2` | **38–43** | **633–733** | `LAND_HIGH` (or `_UP`) | T: 38, 42 strong; 26–36 and 44–54 `MIDDLE_3` |
| Ground `LAND_MIDDLE_UP_` | 46–51 | 767–867 | `AIR_HIGH` (or `_DOWN`) | I: from the data, not seen |
| Air punch 1 or 2 (`AIR_LOW_1`, `AIR_LOW_2`) | **40–45** | **667–767** | `AIR_MIDDLE_2`, `AIR_MIDDLE_3` | T: 40, 42, 44 strong; 28–38 and 46–54 weak; 56 a new combo |
| Air `AIR_MIDDLE_2` | **54–59** | **900–1000** | `AIR_HIGH` | T: 54, 56, 58 strong; 44–52 and 62 `MIDDLE_3` |
| A weak hit's wind-up, held | 16 / 32 | 267 / 533 | the punch's second / third strength | T: held 1 to 7 updates, first; 8 to 15, second; 16 or more, third |

The table is what the cheat works out from the game's data (below); it is here to check it against.

### Square after two strong hits: the HP link

> 29 November 2026. A player asked for the timing of the HP link (Circle, Circle, Square) after the cheat came out,
> with a guide video (Muggshotter, "DDFF - A brief guide on timing Jecht combos", 2020, an input display on screen).
> The first write-up put it after a weak hit, at the weak hit's late cancel window; the owner corrected it the same
> evening: it comes after two strong hits, and both must be strong. The guide agrees: every combo in it is a Rush,
> two strong follow-ups named by the stick (neutral, up, down), then the HP. USA disc, the event tracks of
> `obj/p_ten200.objx` (`tools/moveset.py decompile`); trials in the port, Player vs Player against an idle player 2
> (`build/port/jecht/l_*`, `u*`, `h2`, `hplink.py`, on `tools/local/port/build-d012-jecht`; the test notes in
> [Checked in the game](#checked-in-the-game) say why that build).

**Square is not a follow-up (V).** Jecht's `comb` table has no HP attack after any Rush stage; its only HP entries
(commands 992 and 993, Jecht Beam on the ground and in the air) start a combo.

**The finishers have an HP link window (V, T).** Jecht's strong finishers, the hit after two strong ones, have ranged
event `0x37` in their event tracks (main `0x0882B7B4`: motion `+0x65 |= 1`), right after a blow. A Square press
checked in it starts an HP attack at once, in place of the rest of the hit. No other Rush hit has the event. (The code
that reads the bit was not found; the window was measured to the frame, and in the trace the bit was set from frame
42 of `LAND_HIGH`.)

| During | Square at (frames) | (ms) | Measured |
| --- | --- | --- | --- |
| `LAND_HIGH` and `AIR_HIGH`, the neutral finisher (track 48) | **42–50** | **700–833** | T: a press checked at 40 nothing; at 42, 44, 46 and 48 the HP attack at once; at 50, 54 and 72 nothing |
| `LAND_HIGH_UP`, the finisher with the stick up (track 49) | **56–66** | **933–1100** | T: checked at 60, the HP attack at once |
| `AIR_HIGH_DOWN`, the downward finisher in the air (track 53) | **34–44** | **567–733** | I: from the data, not tried |
| Every other Rush hit: the weak ones, `LAND_MIDDLE_2`, `MIDDLE_UP_`, `AIR_MIDDLE_2` | none | | T: during `LAND_MIDDLE_2`, Square every 3 updates from frame 30 to 146 ignored |

Frames are the hit's own clock and the frame a press is checked at, as in the Circle table above. The window opens as
a blow ends (`LAND_HIGH`'s second blow is at 36–42, `LAND_HIGH_UP`'s third at 50–74), which is where the guide says
to press: as the finisher's last Bravery blow connects, or with the second blow of the downward one.

**Press once: an early press spends the link (T).** Square checked at 34 in `LAND_HIGH`, or at 38 in `LAND_HIGH_UP`,
and again in the window (44, 60): no HP attack, and Jecht finished the hit. An early Circle press is dropped and the
player can press again; an early Square press here is not. A late one does nothing.

**The HP attack is the one for where Jecht is (T).** `LAND_HIGH` is in the air (its `airborne` event, 0–146), so its
link gave the air HP attack (Triumphant Grasp in the test save); `LAND_HIGH_UP` is on the ground until 94, so Jecht
Blade. The guide says the timing is the same whatever the HP attack.

**The weak hits' late cancel is something else (V, T).** A weak hit has a cancel window from frame 76 (air 100) to
its end (event `0x1E`, main `0x0882AF34`, with `any` set: it lets any attack in), so a Square press there starts an
HP attack at once too (trials `hp1` to `hp6`: checked at 74 nothing, at 76 and 80 an HP attack; landed or missed, in
and out of EX Mode; an early press is dropped). It is a cancel late in the hit, more than a second in, not the link,
and the cheat does not show it. The weak hits' second window (event `0x7A`: 36–48, air 56–66, only while the hit has
not landed) lets only a new Rush in.

**Where the cheat reads it (V).** The timing is not Circle's, so the cheat gives Square a time of its own, from the
current motion's event track as the game keeps it: main `0x0882F30C` takes it from motion `+0x94` (the motion at
`char+0x130`) and hands it to the event walker, main `0x08828E94`, which reads the ranged events' count at `+0x02` and
the events from `+0x08`. An event is `{u16 start, u16 end, u8 type, u8 argument count, u8 variant, u8 mode, u8 form,
u8 costume, 2 bytes}` and its arguments, 4 bytes each; an event whose variant is not 0 counts only for that variant of
the motion (byte `+4` of the motion table entry at motion `+0x4C`). Square's window is the earliest `0x37` event; one
that asks for a mode, form or costume is left out (none of Jecht's does). A disc mod that moves the windows shows its
own.

## What the cheat does

A row **Jecht timing** under Battle on the Cheats page, a switch (off, or on with everything below). It only reads the game; it writes
nothing, so it cannot change a battle. It shows while the player's fighter is Jecht and the battle is running; it hides
in menus, pauses and EX Bursts.

**The correct timing is the strong window** (the owner, 27 November). The cheat shows only that window; the early and
late windows are not shown as targets.

**Where.** Lines in the battle's command guide, the top left lines where the game says "EX Core in play" or, for
Lightning, "Press RB while holding LB to Change Paradigms!" (the owner, 27 November; first a panel at a fixed spot
there). The port draws them over the game in the guide's style: the game's text face with a dark edge, the times in
yellow, the Bravery button in a box as the game draws its buttons, a pink rule under each line. They go under the
guide's own lines and follow them as the game's ease up and down, or take its first row when it shows none.

The guide (V, and its lines traced in a battle as Lightning): the HUD (FIELD `+0x7A4`) keeps it at `+0xA8C`, the
player's half at `+0x124 + 0x1C` (the split screen's notes, [local-versus.md](local-versus.md)), its lines in a list
from `+0x810`; a line's sprite is at `+0x10`, and the sprite's place at `+0x10` (x) and `+0x14` (y), in PSP pixels,
y being the line's rule. The newest line comes in at the top, y 39, and pushes the others down by 25 with an ease;
when one goes, the rest move up. A line's text sits from x 12, its middle 8.5 above the rule. Positions are on the
game's 480 x 272 picture (`portablekit::ui::game_picture()`), so they hold at every resolution and aspect ratio.

**When.** While Jecht's motion clock moves and there is something to show: a hit with a strong window or an HP link
window, or a press's verdict (for 1.5 s). The game's pause menu still reads the pad, so the lines hide when the clock
has not moved for 150 ms: paused, loading, or a freeze such as a Bravery Break's; they come back when the fight moves.

**The lines.** One line, and a second for a press's verdict:

- During a hit that can be followed: `Press [B] at 333-433 ms    287 ms`, the aim in green and the live counter
  after it (below). After a missed punch, outside EX Mode, from the window on: `Missed: no follow-up` ("Missed" in
  red).
- During a finisher after two strong hits, Square's time (29 November, [Square after two strong
  hits](#square-after-two-strong-hits-the-hp-link)): `Press [X] at 700-833 ms    634 ms`, the counter yellow, green
  and red as Circle's. It stops at the first Square press, as that press decides (an early one spends the link). A
  finisher has no Circle window, so this is its only line. Other hits have no Square line. (The rules would also turn
  a hit's line from Circle's to Square's once Circle's window has gone by, for a motion with both; Jecht has none.)
- After a Square press in a finisher, the same verdict line with Square's button first: `[X] 767 ms: on time` or
  `[X] 567 ms: 133 ms early`. A Square press during another hit gets no verdict.
- During a wind-up, nothing new: only the combo timing is needed (the owner, 28 November; a first version showed
  the hold marks, `Hold [B] 267 / 533 ms for a stronger punch`). The window line comes with the punch, on release.
- After each press, for 1.5 s, a line under it: `367 ms: on time` in green, `233 ms: 100 ms early` in yellow or
  `500 ms: 67 ms late` in red. The press is the Bravery button (Circle) as the game read it, judged at the frame the
  game's update then reaches (the clock's last step, 2 at full speed).
- The colours are the owner's (28 November): green on time, yellow early, red late.
- The button is named as the game's prompts are drawn (Controls > Button prompts, `d012::current_button_prompts()`):
  the face button that sends Circle (B on an Xbox pad, A on a Nintendo pad), the first key bound to Circle on the
  keyboard, and a circle drawn in the box in the PlayStation and PSP styles. Square likewise: X on an Xbox pad, Y on
  a Nintendo pad, the first key bound to Square, a pink square in the PlayStation and PSP styles.

**The live counter** after the aim (the owner's idea, 28 November; first the second level, "Times and cue"):
`Press [B] at 333-433 ms    287 ms`. The counter counts up through the hit, yellow before the strong window, green
in it, red after; when the player presses, it stops at the press's time in its colour until the next hit starts,
which after an on-time press is two or three updates later. No hold meter (the owner, 28 November).

The counter shows the time a press made now would count as, not the hit's clock: the game sees a press at its next
read and checks it one step after, so between the read at frame F and the next one a press counts as F + 2 steps
(stairs, one step a read). The counter runs through the middle of each stair, F + 1.5 steps plus the part of the
next read's interval gone (host time since the read over the smoothed time between reads), so it counts smoothly at
every display rate and is never more than half a step (17 ms) from the stair. Its colour is the verdict a press at
that value would get, so the number, the colour and the verdict line agree (`rules::live_frame`, tested). It follows
the game's clock: it slows in the game's slow-motion moments (entering EX Mode, the final blow) and holds when the
clock stops; the milliseconds are game time at full speed. A landed punch did not pause Jecht's clock in the trials.

The strong window is 100 ms, three updates; seeing a colour and reacting takes about 200 ms, so pressing when the
counter turns green is usually late. The counter is for watching the numbers climb to the aim and pressing just
before; the colour confirms it. A bar or a ring that closes on the moment was discussed as a later addition.

## How it is built

Following the 10 Skills and AP rows: a `BuiltinCheat` with no codes, and the port's own code.

| Part | Where |
| --- | --- |
| The row, `jecht_timing` (a switch; `jecht_timing=1` in settings.ini's `cheats.builtin`), and `d012::jecht_timing_on()` | `port/host/d012_cheats.cpp/.hpp` |
| Rules: the windows that follow an attack, which one a frame is in, a press's result; Square's HP link window from a motion's ranged events, and when the line turns to it. No game memory, so tested alone | `port/host/d012_jecht_timing_rules.hpp` |
| Each battle update, on the game thread: the player's fighter (`*0x089D6A10 + 0x38`), its character (`**(char+0x5A4)` = 20), the current attack (`*(char+0x101C)`), the motion (`char+0x540`) and its frame (`char+0x1A8`), the charge state (`char+0xD40`), the hit (`char+0x380 & 0x1000`), EX Mode (`char+0x5B2 & 4`), the Bravery button (Circle, `0x2000`) and the HP button (Square, `0x8000`) as the game read them; at each new motion, its event track (motion `+0x94`) and variant. Copied under a lock for the drawing | `port/host/d012_jecht_timing.cpp`, wrapping the game's pad read (`sceCtrlReadBufferPositive`, once per update), as the camera and the Discord status do; the trace already reads this way |
| The guide lines and the bar | the same file, `portablekit::ui::add_game_overlay`, as the Skill page hint; the guide's line places read each update |
| Tests: the rules against Jecht's table from the disc | `d012_tests` |
| The section and the switches | `docs/port/cheats.md`, README rows |

**The windows come from the game's memory, not from a table in the port.** The fighter's object data is at
`char+0x390`, with the attack records at `+0x88` and the `comb` table at `+0x8C` (as the hitbox code,
`d012_shape_ids.cpp`, reads them). The rules take the follow-ups of the current attack from the `comb` stages, order
them as the attack records are, and give each frame the first one whose window holds it; the strong window is where
that is a follow-up of the highest tier among them (LOW, MIDDLE, HIGH by the record's name at `+0x64`): after a LOW
hit the MIDDLE one, after a MIDDLE hit the HIGH one. The entries are the ones the game has marked as on for Jecht
during the battle (the selector's combo state, `*0x08AB8388`: `+0x00` the table, `+0x24` the mask; it marks the ground
entries, or the ground and air ones, as the situation asks), all of them until it has marked any. A disc mod or a fan move set that changes Jecht's timing
then shows its own.

**Online.** Like every cheat, off while the game plays ad hoc (`portablekit::cheats::paused_online()`). It would not
part the two games, as it writes nothing, but it would help one player against another.

## Steps

1. ~~**Check the mechanics in the game.**~~ Done 27 November ([Checked in the game](#checked-in-the-game)).
2. ~~**The `comb` in memory.**~~ `char+0x390`, then `+0x8C`.
3. ~~**Rules and tests.**~~ `d012_jecht_timing_rules.hpp`, `test_jecht_timing` in `d012_tests`.
4. ~~**The per-update read and Times.**~~
5. ~~**The cue.**~~ The live counter, 28 November.
6. **In the game:** ground and air, every window hit on purpose, EX Mode, a keyboard and a pad, the
   prompts for Xbox, PlayStation and Nintendo pads, 30 and 144 fps; then the Steam Deck when the owner asks.

Left: step 6.

## Checked in the game

> 27 November 2026. Windows, clang build `tools/local/port/build-d012-jecht`, USA disc, test data
> `build/port/data-jecht` (a copy of `data-apmodes-after-q4`), unthrottled. Runs and logs in `build/port/jecht/`; the
> trial script is `build/port/jecht/jtest.py`.

`D012_TRACE_JECHT=1` logs, on each of the game's pad reads while the player's fighter is Jecht, his attack, motion,
frame, follow-up flag, EX Mode, buttons, charge state, the distance to the opponent and the hit flag; and every call
of `0x08AB81E0` with the attack asked for, the frame and the answer. It writes nothing.

| Setup | What it showed |
| --- | --- |
| Quick Battle, Jecht Lv100 against a Minimal CPU Lightning | the Bravery button is Circle (`0x2000`); one pad read per update, 2 frames each; the punch starts on release; presses after a missed punch never checked, a landed punch's checked (`char+0x380` `0x02001948` against `0x02000048`); the CPU's attacks spoil many trials |
| Player vs Player, Jecht against an idle player 2 (a virtual second pad with no input), EX Mode (`D012_TEST_EX_FULL=1`, R + Square) | every window in the table, press by press, ground and air, second and third hits, weak and strong paths |
| The same, not in EX Mode | the hold: held 1 to 7 updates, first variant (motion 10001); 8 to 15, second (10002); 16 to 40, third (10003) |

The panel (Times), Quick Battle against a Minimal CPU, the row on in the test data's settings (`cheats.enabled=1`, `cheats.builtin=jecht_timing=1`,
`build/port/data-jecht-cheat-pristine`), window captures in `build/port/jecht/x1` and `x2`:

| Moment | The panel |
| --- | --- |
| Standing | nothing |
| Bravery held 6 updates, then 10 | `Hold 267 / 533 ms`, `Held 167 ms  (strength 1)`, then `Held 300 ms  (strength 2)` as the wind-up flashed |
| The punch, frame 12 | `Press 333-433 ms`, `Now 200 ms` |
| A press checked at frame 22 (the punch had missed) | `Missed: no follow-up`, `367 ms: on time`; the log said `press at frame 22.00: on time` |
| A press checked at frame 14 | `233 ms: 100 ms early` |
| START during a punch | the pause menu, no panel |

The same moments as guide lines (captures `build/port/jecht/y3`, `y4`, against a capture of the game's own guide in a
battle as Lightning, `g2`): `Hold [B] 267 / 533 ms for a stronger punch` with 267 in yellow after 300 ms held,
`Press [B] at 333-433 ms`, then `Missed: no follow-up` over `367 ms: on time`; in the guide's first row and its rule,
the same size as the game's lines. In a Bravery Break's white flash, none; back at the next punch. The game posted no
lines of its own in those Jecht battles.

Without the hold line (28 November; Player vs Player against an idle player 2, captures `build/port/jecht/z2`): during
three wind-ups held 12 updates, no line of ours; then `Press [B] at 333-433 ms`, `Missed: no follow-up` and
`367 ms: on time`. Here the game had its own lines up ("A [X] attack can win it!", "accessory created!"), and ours sat
under them and moved down when a new one came in at the top: after an on-time press that landed, `Press [B] at
633-733 ms` for `LAND_MIDDLE_2` and `367 ms: on time` under the game's two lines.

The live counter (28 November; then the "Times and cue" level, Player vs Player in EX Mode against an idle player 2,
captures `build/port/jecht/c1`): on the ground punch `135 ms` yellow, `330 ms` yellow, `363 ms` green, `463 ms` red; a press
checked at frame 20 (`press at frame 20.00: on time`), then the follow-up `LAND_MIDDLE_2` two updates later with
`Press [B] at 633-733 ms    64 ms` (yellow) over `333 ms: on time` (green), and `367 ms` yellow later in that hit; an
early press (frame 14) started the next punch's wind-up, so only `233 ms: 100 ms early` (yellow) showed.

As a switch (`jecht_timing=1`, captures `build/port/jecht/c2`): the same counter, `130 ms` yellow, `363 ms` green,
`463 ms` red, then `Press [B] at 633-733 ms    63 ms` over `333 ms: on time`. A settings.ini still holding
`jecht_timing=2` from the two-level test builds reads as off (PortableKit drops a choice past the row's last): turn
the row on again.

`d012_tests` all passed, with the rules on Jecht's table: the strong windows above, the winner at each frame the trials
saw, disabled entries left out, the verdicts, and the live counter between reads and its colour.

Square's line (29 November evening; branch `claude/jecht-square-hp` on main `bac35120`, build
`tools/local/port/build-d012-jechtsq`, PortableKit `af75e93`; captures and contact sheets in `build/port/jecht/fin1` and
`fin2`, by `sqshots.py`). The trace read `LAND_HIGH`'s track (motion 10006, 25 ranged events) as Square 42-50.

| Moment | The lines |
| --- | --- |
| `LAND_HIGH` after two on-time Circle presses | `Press [X] at 700-833 ms`, the counter yellow: 433, 467, 634 ms; above it `667 ms: on time` from the second Circle |
| A Square press checked at 46 | Triumphant Grasp at once; `[X] 767 ms: on time` in green |
| A Square press checked at 34, another at 44 | `[X] 567 ms: 133 ms early` in yellow; the counter stopped at 567 ms; no HP attack, Jecht finished the hit |

The first Square line (earlier on 29 November: `Press [X] from 1267 ms` after a weak hit, and `[X] No HP cancel after a
strong hit`) showed the weak hits' late cancel; the owner corrected it, and this replaced it.

Test notes: in this build (main `bac35120`, PortableKit `af75e93`), player 2's Lightning in Player vs Player acted
on her own with an idle scripted second pad: before any input, the distance between the fighters went from 8.1 to
1.4 (the older build kept 12.0), she hit Jecht and her Bravery rose, and the log had no `[versus] the opponent is
player 2's`. ("COM" on her side of the HUD is her Commando paradigm, not a CPU mark.) The
override of battle `0x08B2F2E4` (set AI mode, `d012_versus.cpp`) was not reached (`D012_TRACE_PARTY=1` logged no `set
AI mode` line), while the older build `build-d012-jecht` (PortableKit `e36009b` and earlier port code, same corpus,
save and route) still gave player 2 the opponent. So the trials ran on the older build and the captures on this one,
retried until the CPU stayed off. That is a separate problem, not the cheat's. The live run (`build/port/jecht/live.py`)
sends steps by hand into `D012_INPUT_LIVE` while the script drives the menus; its lines must end in LF only (a CR stays
in the last button's name: "unknown button x"). The opponent's HP was kept up by a cheat file in the test data
(`data-jecht-sq-pristine`, `data-jecht-hp-pristine`).

Not checked: the lines at 144 fps and on other resolutions (it scales with the game's picture), a Bravery Break's
freeze in the middle of a punch, `LAND_MIDDLE_UP_` and its window, a landed strong hit outside EX Mode (the windows
are frames, the same either way), the European disc. Square's line: `AIR_HIGH`, `LAND_HIGH_UP` and `AIR_HIGH_DOWN` on
screen (the rules and their tests have them; `LAND_HIGH_UP`'s window was tried in the game), a late press on screen, a
keyboard and the PlayStation, PSP and Nintendo styles of its button, the Steam Deck.

## Later

- **Player 2 in a local versus**, when they play Jecht (the owner, 27 November: later). The first version follows the
  player's fighter only (`+0x38`).

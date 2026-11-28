# Jecht timing

> 27 and 28 November 2026. Built: one switch, the times and a live counter in the battle's top-left lines, tried by
> the owner on the Steam Deck. USA disc,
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

**The up and down versions are the game's choice (I).** `LAND_MIDDLE_UP_`, `LAND_HIGH_UP` and `AIR_HIGH_DOWN` need a
selector bit (`plya` flags `0x200000`, `0x400000` against selector `+0x78`), and they share their plain version's
window. With the stick left alone, a strong finisher came out as `LAND_HIGH_UP` once, against a Lightning that was
probably in the air, and as `LAND_HIGH` against one standing. The cheat names the window, not the version.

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

**When.** While Jecht's motion clock moves and there is something to show: a hit with a strong window, or a press's
verdict (for 1.5 s). The game's pause menu still reads the pad, so the lines hide when the clock has not
moved for 150 ms: paused, loading, or a freeze such as a Bravery Break's; they come back when the fight moves.

**The lines.** One line, and a second for a press's verdict:

- During a hit that can be followed: `Press [B] at 333-433 ms    287 ms`, the aim in green and the live counter
  after it (below). After a missed punch, outside EX Mode, from the window on: `Missed: no follow-up` ("Missed" in
  red).
- During a wind-up, nothing new: only the combo timing is needed (the owner, 28 November; a first version showed
  the hold marks, `Hold [B] 267 / 533 ms for a stronger punch`). The window line comes with the punch, on release.
- After each press, for 1.5 s, a line under it: `367 ms: on time` in green, `233 ms: 100 ms early` in yellow or
  `500 ms: 67 ms late` in red. The press is the Bravery button (Circle) as the game read it, judged at the frame the
  game's update then reaches (the clock's last step, 2 at full speed).
- The colours are the owner's (28 November): green on time, yellow early, red late.
- The button is named as the game's prompts are drawn (Controls > Button prompts, `d012::current_button_prompts()`):
  the face button that sends Circle (B on an Xbox pad, A on a Nintendo pad), the first key bound to Circle on the
  keyboard, and a circle drawn in the box in the PlayStation and PSP styles.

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
| Rules: the windows that follow an attack, which one a frame is in, a press's result. No game memory, so tested alone | `port/host/d012_jecht_timing_rules.hpp` |
| Each battle update, on the game thread: the player's fighter (`*0x089D6A10 + 0x38`), its character (`**(char+0x5A4)` = 20), the current attack (`*(char+0x101C)`), the motion (`char+0x540`) and its frame (`char+0x1A8`), the charge state (`char+0xD40`), the hit (`char+0x380 & 0x1000`), EX Mode (`char+0x5B2 & 4`), the Bravery button (Circle, `0x2000`) as the game read it. Copied under a lock for the drawing | `port/host/d012_jecht_timing.cpp`, wrapping the game's pad read (`sceCtrlReadBufferPositive`, once per update), as the camera and the Discord status do; the trace already reads this way |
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

Not checked: the lines at 144 fps and on other resolutions (it scales with the game's picture), a Bravery Break's
freeze in the middle of a punch, `LAND_MIDDLE_UP_` and its window, what sets the up and down versions, a landed strong hit outside EX
Mode (the windows are frames, the same either way), the European disc.

## Later

- **Player 2 in a local versus**, when they play Jecht (the owner, 27 November: later). The first version follows the
  player's fighter only (`+0x38`).

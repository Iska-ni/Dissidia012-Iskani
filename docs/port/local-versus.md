# Local split-screen versus: scope

> Written 25 October 2026, after a Reddit reader asked for local split-screen 1v1, as a scope; sections 0 to 6 are
> that scope, kept as written apart from 0.1's later decisions, and section 7 is the log of what was built and
> checked. Section 0.2 is the scope of the party mode, Player vs Player (Party), agreed 10 November 2026, and 7.18
> its build log. V = seen in the disassembly, the Ghidra pseudocode or PortableKit's source; I = inferred.
> All addresses are main unless marked `battle:` or `menu:`.
>
> **Route chosen by the owner (25 October 2026): one copy of the game, drawn twice (section 1 onward).** Two copies
> linked by the game's own ad hoc versus is kept for later online play (section 8).
>
> **Status, 27 October 2026:** the first release (0.1) is built and was played by the owner on two controllers; ready
> to merge (7.13). Untested and unsupported: the Steam Deck. `game.local_versus=0` in `settings.ini` turns it off.
>
> **Status, 11 November 2026:** Player vs Player (Party) (0.2) is built on branch `claude/pvp-party-scope-a3bae5` and
> checked in scripted runs (7.18); not yet played by the owner, uncommitted. Left out of it: player 2's Customize on
> their party pick, and "GUEST" on the party setup's right plate (7.18).

The request: a **Quick Battle (Player vs Player)** entry under Battle Mode on the main menu. It works like 1-on-1,
except that a second controller picks the opponent in place of the CPU. In battle the screen is split vertically,
and player 2 has their own character, camera and controls on their own controller.

## 0. Summary

The work splits into two halves of very different size.

- **Player 2's controls: small.** The game already gives the opponent its own pad (logical pad 1), its own camera
  with manual input on, and an AI object that a single call switches to human. The menus all read pad 0, so the
  port can hand controller 2 to the game while the opponent is picked.
- **The second view: large.** The battle frame separates update tasks from draw tasks by priority, so the port can
  run the draw tasks a second time with player 2's camera into a second render target. The cost is in the state that
  drawing reads or changes once per frame for one camera: lights, the effect camera, fades, screen captures, HUD
  markers and a model countdown. All of it has to be saved, rebuilt for view 2 and restored.

With split screen, Dissidia's camera-relative movement is right for both players, since each steers by the camera
they see.

Rough size, in working sessions like the camera or BGM work: phase 1 (controls) 1 to 2, phase 2 (second view) 5 to
7, phase 3 (smooth 60 fps on both halves) 1 to 2, phase 4 (menu row and polish) 3. See section 6.

### 0.1 The first release (decided with the owner, 25 October 2026)

In:

- **Battle type:** Quick Battle 1-on-1 only, assists as normal.
- **Entry:** a new Battle Mode row, "Quick Battle (Player vs Player)". It appears only when everything below works.
  Renamed "Player vs Player (1-on-1)" on 10 November 2026, beside "Player vs Player (Party)" (0.2).
- **Characters:** player 2 picks from player 1's save on their own controller. Level, equipment, abilities,
  accessories, look and set are player 1's saved build for that character (changed 27 October 2026, section 7.12;
  first planned as Quick Battle's opponent settings, which the setup screen no longer shows). Since 10 November 2026
  player 2 can open Customization for it on their pick or the setup screen (7.16).
- **Menus:** player 1 runs every menu but player 2's pick: the settings page (CPU strength and behaviour rows
  hidden), the Opponent Info and BGM screen, and the post-battle menu.
- **Pause:** either player can pause; the pause menu answers to whoever paused.
- **Results:** the screen says which player won, in new text. Then Quick Battle's own retry, change characters and
  quit, driven by player 1. Change characters goes through both picks again.
- **HUD:** drawn once across the whole window, laid out as in the stock game (player 1's gauges left, player 2's
  right), with 1P / 2P labels. (The "COM" under Lightning's portrait is her Commando paradigm, not "computer";
  the labels sit over the portraits instead. 7.6.)
- **World-pinned HUD pieces** (lock-on cursor, damage and Brave numbers): per view, each worked out from that half's
  camera.
- **Views:** each half shows the middle of a full 16:9 render, at full height. A thin dark line between them.
- **Cutscenes:** while a scripted or event camera is in charge (intro, EX Burst, finishing blow, victory), one full
  16:9 view fills the window; the split returns with control. Changed by the owner on 26 October (7.11): only an EX
  Burst and the ending (the victory on) go full screen; chases, the finishing blow and Bravery breaks stay split.
- **Frame rate:** both halves at 60 fps.
- **Controllers:** player 1 keeps the keyboard and the first gamepad; the second gamepad is player 2. With no
  second gamepad, the row says "Connect a second controller" and goes nowhere. Since 10 November the Controls page's
  Player 1 and Player 2 choose them, the keyboard for either ([controller-picker.md](controller-picker.md)).
- **Disconnects:** a controller lost mid-battle pauses the battle until a gamepad reconnects.
- **Options and sound:** player 2 shares player 1's game options and controller settings. The sound listener stays
  on player 1's camera.

Out:

- Party Battle and every other mode. (Party since scoped: 0.2.)
- Online or ad hoc play (section 8, later).
- A separate player 2 save, or player 2's own control options.
- Rewards: a versus battle writes nothing to the save (no experience, KP, PP, items or records).
- Replays: not offered after a versus battle.
- A wider view per half. Cropping keeps the height and halves the width, so in lock-on the opponent can be out of
  frame.
- The Steam Deck: not blocked, but untested and unsupported.

How the work lands: on the long-lived branch `local-versus` (this repository) and a branch of the same name in the
PortableKit clone, cut from `dissidia`, merged when the first release is done. The patches in
`port/portablekit-patches/` are regenerated at the merge. First step: the second-view spike (section 6).

### 0.2 Player vs Player (Party) (decided with the owner, 10 November 2026)

A tester (TEEMAD) asked for party battles in local versus. The owner wants them. The scope below is as agreed; it
was built on 10 and 11 November 2026, with what was found and what was left out in 7.18.

**What the game's Quick Battle (Party) does** (V from the captures of 5 November 2026 in `build/port/gfx-triage/party/`,
and from Group Battle's runs in [Communication Mode](communication-mode.md) 18.4):

- **The room.** Player 1 fills 1st to 5th from their save ("Player Select", with Set, Look and Customization, then
  OK), then the CPU's party ("CPU Select: Create a party to fight"). The two parties need not be the same size (1
  against 2 in the captures).
- **The setup screen.** Party A against CPU, a format bar ("Tournament"), and one row per fight (1st to 5th), each
  with its own dialog: Stage, Strength (CPU), Level (CPU), Type (CPU) and Rules. R opens Job Settings, and a job
  shows by player 1's member ("Freelancer"). Then Enter Battle.
- **Between fights.** A score screen ("Tournament", "Party A 0 - 0 Enemy Party", both line-ups with levels), each
  fight's Opponent Info and BGM screen, and "Proceed to next battle" after a fight.
- **The order** is the slots, set when each party is picked. In Tournament the winner stays on and the loser's side
  sends its next member (online run `gp1`: copy 2 beat copy 1's fighter, then copy 3's). Group Battle also has
  Round-Robin, 3 or 5 rounds, slot against slot (`gr4`). No pick of the next fighter between fights was seen.
- **Battle Mode** has three rows of its own (Quick Battle (1-on-1), Quick Battle (Party), Arcade Mode) or four
  (Labyrinth unlocked). Their frame (part 0x16) has five row slots, 4 to 0 (7.6). Rows 0 to 3 leave for destinations
  2 to 5 (section 4), so Quick Battle (Party) is destination 3 (I).

In:

- **Base:** the game's Quick Battle (Party), one copy of the game, with player 2 in the CPU party's place, as 1-on-1
  is the game's Quick Battle with player 2 in the CPU's place. The formats are the ones Quick Battle (Party) offers.
- **Rows:** the 1-on-1 row is renamed **"Player vs Player (1-on-1)"** (its help unchanged), and a new row **"Player
  vs Player (Party)"**, help "Party battles against a friend on a second controller, on a split screen." Both go
  after the game's last row, 1-on-1 first: slots 1 and 0 with three game rows. With four, the 1-on-1 row takes slot
  0 and the Party row is drawn one row below it, by moving its parts. If the hand pointer cannot follow it there,
  the fallback is one "Player vs Player" row that opens a choice of 1-on-1 or Party. With no second gamepad either
  row says "Connect a second controller" and goes nowhere. One switch for both: `game.local_versus=0` turns both off.
- **Player 2's party:** picked on controller 2 in the room's CPU Select step, from player 1's save, 1 to 5 members,
  each on player 1's saved build for that character (7.12). The parties may differ in size, as the game allows.
- **Order:** each player's slots, as the game has it. Between fights the game's next member comes on. No new screen.
- **Setup screen:** player 1's, as in 1-on-1. Player 1 sets the format and each fight's stage and rules; Strength,
  Level and Type (CPU) are hidden, and player 2's side has the GUEST plate, not CPU. **Job Settings** stays as the
  game has it: player 1's, for what the game lets it set, and player 2's party gets what the game gives the CPU's.
- **Each fight:** a 1-on-1 versus fight. Split from the intro on; EX Bursts and each fight's ending full screen;
  1P / 2P tags; player 2's lock-on cursor, prompts, guide and chase lines in their half; the split-screen field of
  view setting. Player 1 on the left and player 2 on the right, whichever members are fighting.
- **Results:** each fight's ending gets 1-on-1's banner ("Player 1 wins", "Player 2 wins", "Draw"). The score
  screen between fights reads **"Player 1"** and **"Player 2"** in place of "Party A" and "Enemy Party". After the
  last fight, the banner names the party battle's winner, over the game's own result.
- **Menus between and after fights:** player 1's, as in 1-on-1 (Proceed to next battle, the Opponent Info and BGM
  screen, the menu after the last fight). Changing characters after the battle goes through both party picks again.
- **Rewards and records:** none, for the whole party battle. The save's section 1 is kept from before the first
  fight until the party battle is over (7.13 keeps it once a battle).
- **Pause and disconnects:** as in 1-on-1 within a fight. A controller lost between fights shows the notice, and the
  next fight's first frame pauses until it is back.
- **Player 2's Customize:** wherever the game offers it in Party: player 2's △ on their party pick, for the character
  under the cursor, and on the party setup screen if the game has Customize there. It edits player 1's saved build,
  as in 1-on-1. Built on 1-on-1's player 2 Customize (7.16, another branch) once it lands.

Out:

- A pick of the next fighter between fights.
- Player 2's own Job Settings (later).
- A party HUD showing the members still to come.
- More than two players (party members on a third or fourth controller).
- Formats Quick Battle (Party) does not have, such as Round-Robin if it offers only Tournament.
- The Steam Deck: not blocked, but untested and unsupported, as 1-on-1.
- Online party versus: Group Battle covers it.
- A player 2 save, and rewards and records (as 0.1).

Found while building (7.18), in place of the questions this list had:

- Player 2's pick is the room's states 18 to 22 (21 the update), and its "CPU Select" header is the party grid's own
  (kind 3), covered by the "Player 2 Select" plate as in 1-on-1.
- Quick Battle (Party)'s fights are FIELD mode 4, as Quick Battle's, so 1-on-1's player 2 (the AI mode, the build
  from player 1's save, the split view, no rewards, the save guard) works in every fight as it is. The battle
  overlay stays loaded from the first fight to the last.
- The formats are Tournament and Round-Robin (the setup's "Swap format"). Jobs are a per-member choice on player 1's
  pick ("Freelancer: no bonus effects" and others); the CPU's members show Freelancer. The party setup offers no
  Customize.
- "Enemy Party" is a message of a table that stays loaded; "Party A" is player 1's party's name, in the battle request
  and a copy of it. Both are reworded (7.18).
- The hand pointer follows the Party row below slot 0. The row-restore fix (7.17) covers both rows.
- Not built: player 2's Customize on their party pick (the party grid's character cursor was not found), and
  "GUEST" on the setup's right plate (its "CPU" is a picture, not a message).

## 1. Player 2's controls

### 1.1 Making the opponent human

| Fact | Where | |
| --- | --- | --- |
| The field set-up builds player 1 on logical pad 0 and the opponent on **logical pad 1**: `battle:0x08B39E5C(fighter, logical(i), data, slot, 0)` | `0x0888BA0C` | V |
| The fighter constructor gives **every** fighter an AI object (`fighter+0x5C4`, constructor `battle:0x08A637B8`) and sets it to mode 1 | `battle:0x08B39E5C` → `battle:0x08A64078(ai, 1)` | V |
| AI modes: **1 = human**, 0 = CPU, 2 = the CPU plays for you (strength forced to 15). In mode 1 the AI update only does bookkeeping | `battle:0x08A64400`; wrappers `battle:0x08B2F2E4` (set), `0x08B2F36C` (is 1) | V code, I names |
| After both fighters exist, the set-up switches slot 1 to CPU when its block says so: `0x09AFB8A0 + slot*0x1060`, field `+0xF34` (1 = CPU with behaviour `+0xF36` and strength `+0xF38`; 2 = CPU from saved AI data) | `0x0888BA0C`, calls at `0x0888BE5C` / `0x0888BE90` | V |
| Movement reads the fighter's own pad and its own camera only in mode 1; otherwise the AI's move vector | `battle:0x08B36D2C` → `battle:0x08B38A0C(out, fighter, pad, camera)` | V |
| About 50 command checks OR the AI's virtual buttons with the fighter's own pad | `battle:0x08B309C8`..`0x08B3315C` | V |
| In ad hoc versus (FIELD mode 5) the remote fighter is human because `+0xF34` is 0 and the AI stays in mode 1 | `0x0888BA0C` | I |

**The change:** after `0x0888BA0C`, call `battle:0x08A64078(*(fighter1 + 0x5C4), 1)`, with fighter 1 at
`*(*(0x089D6A10) + 0x3C)`. Setting `+0xF34` to 0 instead is not enough: a second loop then switches the slot to
mode 2 when option bit 0x40 is clear. The battle intro and outro (`battle:0x08B0DF38` / `0x08B0E04C`) already hand
any mode-1 fighter to the CPU and back, for either slot.

### 1.2 Feeding controller 2

- In battle, write controller 2 into `raw[1].inject` and set `raw[1].mode = 1` every frame (`0x08C15BF0 + 0x40` and
  `+0x50`), as the ad hoc code does. `RawPad_poll` reads the injected stick bytes, so player 2 keeps full analog.
  Not through `0x088720B4`: it switches `raw[0]` to injection too.
- PortableKit opens only the first gamepad and ignores a second (`open_gamepad`, `host/gpu/vulkan_renderer.cpp`).
  It needs a second pad slot, a setting for which controller is player 2, and the right stick and R3 for each.
- The keyboard stays player 1's.

### 1.3 Picking the opponent

- **All 587 menu-overlay sites that fetch a logical pad pass index 0** (V). So the port routes controller 2 into the
  game's pad read (`raw[0]`) while the opponent is being picked, and controller 1 the rest of the time.
- The character room (CROOM) object is `*(u32*)menu:0x08AA3F44`, its update `menu:0x08A97DA8`, its work area
  `w = *(obj+0x154)`, its state `*(w+0x910)` (table `menu:0x08AA3F48`, 53 states). V:
  - states 4 to 7: player 1's character (`menu:0x08AA0D48(obj, 0)`, result at `w+0x804C`);
  - **states 8 to 11: the opponent** (`menu:0x08AA0D48(obj, 1)`, result at `w+0x8050`);
  - states 12 to 15: the battle settings page (stage, CPU strength, rules). I.
- The CPU strength and behaviour rows mean nothing in versus and are hidden (0.1).

### 1.4 Player 2's camera

- Battle start (`battle:0x08B0E200`) turns manual input on for **both** fighters' cameras, and each camera reads its
  own fighter's pad (V). Player 2's D-pad camera already works.
- The port's right-stick hook only acts on the camera listening to logical pad 0 ([right-stick-camera.md](
  right-stick-camera.md) section 2). It needs a second gate for logical pad 1 with controller 2's right stick, and R3
  as SELECT on raw[1].
- Each fighter's camera already updates every frame; only the on-screen choice is single (`cam+0x125`).

### 1.5 Left on player 1, and pause

The results screen, rewards and the post-battle menus read pad 0 or slot 0 (`battle:0x08B07500`, `0x08B09468`,
`0x08B0AA58`, `0x08B0C5F4`; rewards to `FIELD+0x54` at `battle:0x08B0B71C`). V. They stay player 1's; rewards are
skipped in versus (0.1). The L+R+START+SELECT abort only acts with a network object, so it does nothing locally (V).
Slot 1's control options (camera inversion and the like) are copied from player 1's (`0x088FAEF8`, V), as decided.

Pause is not located yet; probably a pad 0 reader (I). Either player pauses (0.1): the port watches START on
controller 2 as well, and while paused hands the pausing controller to `raw[0]`, as for the opponent pick. The same
pause carries the "controller disconnected" message.

## 2. The second view

### 2.1 How a battle frame is drawn

V, from the task registrations (factory `0x088823C4`, sorted insert `0x08882790`, dispatcher
`0x0888245C(owner, mask, value)` runs a task when `(task+0x28 & mask) == value`). The system list each frame:

| Priority | Task |
| --- | --- |
| 5000 | `GRAPHICS::DlSendTask`: sends the list built last frame (double-buffered) |
| 6000 | `DlStartTask` (`0x0886598C`): starts the list (0x58400 bytes), sets the draw buffer (`0x08866AE0`), view and projection (`0x08866BA8`), lights from the camera at `gfx+0x720` |
| 15000 | `PAD_MANAGER::ReadTask` |
| 35002 | `MENU_MANAGER::ExecuteUpdate` |
| **70000** | **the FIELD game mode** (its own task list, below) |
| 70035 / 70041 | `MENU_MANAGER::Draw` / `DrawAfter`: **the HUD, drawn once after all battle drawing** |
| 90000 | `DlFinishTask` |
| 110000 | `VSYNC` (`0x08883F9C`): sync, vblank wait, swap |

The FIELD list: update tasks (filters 1, 3, 9, 0x27, 0x2F; priorities 100 to about 57500; camera update at 32000)
then **draw tasks (filter 0xFFFFFFFF, priorities 58000 to 100200)**: OBJ `AddDrawTask` 58000,
`OBJ_CAMERA_MANAGER::DrawTask` 59000, effect `DrawFirst` 59400, `MAP::CullingTask` 59500, `MAP::DrawTask` 60000,
shadows 69000, effect `CaptureBefore` 69600, OBJ `DrawTask` 70000, and on to `SCREEN_FADE::DrawBeforeMenu` 100200.
A few 0xFFFFFFFF tasks are logic and sit below 58000 (`ExecPadInitByChange` 100, `SetFlagToPlayer` 29998, and
others); a priority floor of 58000 leaves them out. V.

The camera: the update `battle:0x08B3CA24` (32000) steps all 8 cameras, picks the on-screen one (`+0x125`, or the
scripted or event camera), applies screen shake and builds the view into the camera manager (`mgr+0x00..`,
projection `mgr+0xC0`). The draw task `battle:0x08B3C0D8` copies that into `gfx+0x720..0x7F0` and loads it. V.

### 2.2 The plan

A port-side hook after the FIELD game mode's dispatch, in the recompiled code:

1. Save the state view 1 left behind: `gfx+0x720..0x8B0` (view, projection, view×projection), the effect
   manager's camera copy, and `mgr+0x00..0xD0`.
2. Build view 2 from player 2's camera: the select-and-build tail of `battle:0x08B3CA24`, re-implemented with its
   own cut history, without stepping the cameras again. While a scripted or event camera is in charge (intros, EX
   Bursts), there is no view 2: the window shows view 1 full screen (0.1).
3. Point the screen target (`0x08866AE0`, which hard-codes 480x272 at framebuffer offset 0 / 0x44000) at a second
   target, and redo the lights.
4. Dispatch the FIELD list again with mask/value `(0x10, 0x10)`, which only the 0xFFFFFFFF tasks match (I: no
   update filter uses bit 0x10), from priority 58000.
5. Restore everything from step 1, so the next frame's update and lights see view 1's state.

The host then shows the second target as the right half.

**Considered and rejected: redrawing on the host.** PortableKit's frame interpolation already records every draw of
a frame and draws it again with changed matrices, so the host could draw the frame a second time with player 2's
view matrix. But `MAP::CullingTask` culls the stage to player 1's view, and player 2's camera mostly looks the other
way. The effects use their own camera copy, and screen-facing sprites are turned to player 1's camera on the CPU. The
second view has to come from the game's own draw code.

### 2.3 What has to be per view

| State | Why | |
| --- | --- | --- |
| Model draw countdown `model+0x128` | `0x0886ACCC` counts it down on every draw and frees resources at zero; two draws a frame halve its time. Draw 2 must skip the count | V |
| OBJ draw list | `DrawTask` (`0x08841144`) clears it; re-running `AddDrawTask` (58000) rebuilds it | V |
| Effect manager's camera copy | Set once in the camera update (`0x088A5F1C`); every effect draw loads it (`0x088A60B8` and siblings) | V |
| Near-camera fade of fighters | `char+0x380` bit 0x200000, `char+0x490`, set by `battle:0x08B3C1E0` for the on-screen camera; read by `DrawAlphaScreenTask` `0x088419EC` | V |
| Lights | Set at frame start from the previous frame's camera. Now set again from view 2's camera (7.3) | V |
| libGu render state | The list start task sets the frame's state (scissor test, stencil, fog, lighting, blend, culling and more); view 1's last passes change it. Now replayed before view 2 (7.3) | V |
| Sound listener | `0x088A08CC`; stays player 1's | V |
| Shadows | Drawn to the scratch target `0xCC000`, composited back by `0x088763B8` with fixed screen strips | V |
| Blur and glow chain, 64-wide pass, render-to-texture with its own view | `0x08861208`, `0x0885E150`, `0x08870DBC` | V |
| EX Burst background | Copies the shown framebuffer once to RAM `0x095CD140` and redraws it for 56 frames; view 2 needs its own copy | V (census) |
| Glass crack | `battle:0x08ACD138` reads the shown framebuffer with sceDisplayGetFrameBuf and copies 480x272 | V |
| EX Revenge greyscale, Kuja's trance layer | Read the whole framebuffer through `0x040CC000` | V (census) |
| World-to-screen markers | `0x08866E04` reads `gfx+0x830` with 480x272 hard-coded; one position per marker | V |
| GE list size | 0x58400 bytes for one view; two views may not fit, so view 2 may need a list of its own | I |

Not yet determined: where bone poses are evaluated (if in a draw task, they would run twice), what the map call
every third frame does (`0x0889ACA8` / `0x0889B37C`, from the eye position), and whether any draw task fires sounds.

### 2.4 The HUD

The HUD is menu-manager layouts drawn once, after the battle, into view 1's frame (V). Its sides follow the local
slot `FIELD+0x54`, not the camera, so the stock HUD already shows player 1 left and player 2 right (V:
`0x0888D210..D2AC`).

Decided (0.1): **the HUD is drawn once across the whole window**, laid out as the stock game lays it out, so player
1's gauges sit at the bottom left and player 2's at the bottom right.

- Built in the spike (7.1): after the second pass, before `MENU_MANAGER::Draw` (system list, 70035), a port marker
  has the renderer put the middle half of each view side by side back into the frame buffer. The game then draws
  its stock HUD over both at full width, with its own blending, and the frame is shown as any other. No separate
  HUD layer is needed.
- **1P / 2P labels** over the portraits (built, 7.6). "COM" under Lightning's portrait is her paradigm.
- **World-pinned pieces** (lock-on cursor, damage and Brave numbers, `0x08866E04` → `0x088D9C60`) are placed from one
  view over a full 480x272 frame, so on the full-width layer they would land in the wrong place. Per view: player
  1's set is moved into the left half's crop, and a second set placed from view 2's matrix goes in the right half.
  Where these sprites are placed (update or draw) is not traced; the second set may mean running their placement
  again with view 2's `gfx+0x830`. L.

### 2.5 The screen

- Each view is a full 480x272 target, since every pass assumes one view at the origin (V).
- Decided (0.1): **each half shows the middle of its view** (guest x 120 to 360 of 480, full height), the same
  picture a tall 8:9 camera with today's vertical field of view would give, with no projection change. On a
  1920x1080 window at 4x that is 960x1088 per half. A thin dark line marks the split, over one guest pixel of each
  view's inner edge (7.9).
- Guest time per frame in 3D scenes is 6.5 to 7.3 ms ([performance.md](performance.md)); the draw half of it runs
  twice. Fine on the PC within the 33 ms of a 30 Hz frame; the Steam Deck is not measured.

## 3. PortableKit

- **Composition.** The renderer shows the framebuffer the game displays. It needs to show the middles of two guest
  targets side by side (view 1 left, view 2 right), the divider, and the HUD layer over both; and one full view while
  a scripted camera is in charge.
- **Frame interpolation.** It blends only perspective draws into the displayed framebuffer
  (`interpolation::mark_eligible`), so view 2 would stay at 30 fps. Matching already keys draws by target
  (`DrawSummary::target`); it needs two eligible targets with a camera estimate each. **Built differently: both
  views draw into one target, and each draw carries its view (7.9).**
- **Two gamepads**, as in 1.2.
- **Render-target snapshots** for interpolated frames and the one-shot screen captures have to handle a second shown
  target.

## 4. The menu entry

- The main menu's Battle Mode handler is `menu:0x089E4A60` (submenu `state+0xA88` = 1, cursor `+0xA5C`). It writes a
  destination to `0x09B6D838`, and `menu:0x089E0CEC` launches it. Rows 0..3 go to destinations 2..5. Row 0 is Quick
  Battle 1-on-1; destination 2 opens the character room. V.
- The rows are at `menu:0x089E6EA4` (4 rows of 8 bytes and a 0xFFFF terminator, pointed to from `menu:0x089E7544`);
  each row's last u16 indexes the row-type table `menu:0x089E7488`, whose first u16 is "enabled". V.
- A fifth row needs the array moved, a cursor-4 case in `menu:0x089E4A60` and a destination case in
  `menu:0x089E0CEC`. Its text and layout ids are not mapped yet. I. **Built differently; see 7.6.**
- When the room exits, `menu:0x08A9D72C` sets FIELD mode 4 (Quick Battle) from the table at `menu:0x08AA3F30`. V.
  Versus stays mode 4, plus a port-side flag.

## 5. Battle rules in versus

- **Replays: not offered** (0.1). A replay stores the battle set-up, including slot 1's CPU block, so played back
  slot 1 would be CPU-driven and fight differently (V, 27 November: `replay-input-track.md` step 6). The save-replay
  choice is hidden after a versus battle, with the Options row Save Battle Replays On too (below).
- **Rewards: none** (0.1). A Quick Battle gives player 1's save experience, KP, PP and items (V: rewards go to the
  local slot, `battle:0x08B0B71C`). Versus skips all of it, and the battle records.
- **Results: versus wording** (0.1). The stock results screen is worded from player 1's side; versus shows which
  player won. Text and layout ids not mapped yet. **Built as a banner over the game's own ending (7.8).**
- **EX Burst.** A human fighter gets the button sequence, through the bursting fighter's own pad as far as can be
  seen (I). Untested for slot 1. The EX Burst itself is a scripted camera, so it plays full screen.
- **Disconnects.** A controller lost mid-battle pauses the battle with a message until a gamepad reconnects (0.1).

## 6. Phases

Work on the branches `local-versus`. Versus is reached from the Battle Mode row; `D012_LOCAL_VERSUS=1` still makes
every Quick Battle a versus one, for the scripted tests (7.6).

0. **Second-view spike (first).** View 2 drawn from the opponent's camera into a second target and shown beside
   view 1, nothing else fixed; the opponent stays CPU. Shows how much breaks. 1 session. **Done (7.1).**
1. **Controls.** Controller 2 picks the opponent; slot 1 is set human; controller 2 feeds `raw[1]`; the right-stick
   hook covers player 2's camera; either player pauses; disconnects pause. Needs PortableKit's second gamepad. 1 to 2
   sessions. **Done (7.2, 7.7).**
2. **The second view.** The per-view state of 2.3, the cropped halves and divider, the full-width HUD layer, full
   screen during scripted cameras, world-pinned pieces per view, then the screen-capture effects one by one (glass
   crack, EX Revenge). 5 to 7 sessions. **Done (7.5, EX Revenge in 7.8).**
3. **60 fps on both halves.** Frame interpolation on two targets. 1 to 2 sessions. **Done (7.9); not tried on the
   Steam Deck.**
4. **The menu row and polish.** Quick Battle (Player vs Player) under Battle Mode, "Connect a second controller",
   CPU rows hidden, no replays or rewards, versus results wording, 1P / 2P labels. 3 sessions. **Done (7.6, 7.8):
   the results wording is a winner banner over the game's own ending.**

## 7. Decisions

All open questions were settled with the owner on 25 October 2026; section 0.1 lists them.

## 7.1 The second-view spike (25 October 2026)

**The second view works.** The battle drawn a second time from the opponent's camera, beside player 1's view, from
the first battle frame on, with no crash and no interpreter fallback.

How it is built (branches `local-versus` here and in the PortableKit worktree `tools/local/port/PortableKit-versus`):

- **Game side**, `port/host/d012_split_view.cpp`, on only with `D012_LOCAL_VERSUS=1`:
  - An override of the camera manager's draw-task thunk (`battle:0x08B3C43C`) runs the original and, once per
    battle, adds one task to the battle's own task list: filter 0xFFFFFFFF, priority 100300, after every draw task.
    The running task (`0x089D69B0`) names the list's owner. The task's function is a native override at
    `0x08800200`, below the EBOOT, where no code is ever loaded.
  - The task writes a port marker into the display list, saves the camera manager's view (`mgr+0x00..0x110`) and the
    graphics manager's camera (`gfx+0x720..0x8B0`), and rebuilds the view from the opponent's blended camera slot
    (`mgr + slot*0xB0 + 0x110..0x140`) with the game's own view and projection builders. It hands the effect manager
    that camera, resets the screen target and clears the screen (`sceGuClear(0x17)`). Then it calls every
    0xFFFFFFFF task of priority 58000 to 100200 as the dispatcher does, puts everything back, and writes a second
    marker. No view 2 while a scripted or event camera is in charge.
- **PortableKit side**, game-agnostic:
  - `GeState` passes a NOP whose data has the top byte 0xA5 to a marker sink.
  - The renderer's `kMarkerSplitLeft` copies the target drawn so far (view 1) aside. `kMarkerSplitCompose` puts the
    middle half of view 1 and of the target as drawn now (view 2) side by side back into the target, with a dark
    line between them. The HUD, drawn next by the game, lies over both.
- **Spike limits:** 30 fps with `D012_NO_PRESENT_THREAD=1`. Interpolated presents redraw the frame's recorded
  draws, which don't include the two copies, so they don't show the split yet (now they do, 7.9). Nothing in 2.3
  is handled.

Runs: recompiled build `tools/local/port/build-d012-versus`, data `build/port/data-versus-test` (a copy of
`build/port/data-camera-test`), the right-stick camera's Quick Battle route (Lightning against Lightning), window
captures in `build/port/versus/spike1/` (HUD over view 2 only) and `spike2/` (HUD over both), local only.

What the captures show:

| | |
| --- | --- |
| Works | The stage, both fighters, shadows, particles, hit sparks, the HP damage number and impact shards, all in player 2's half, from player 2's camera; lock-on and free mode on player 1's side unchanged |
| Works (second run, `build/port/versus/spike2/`) | The stock HUD over both cameras, as in the owner's mock-up: player 1's portrait, Brave and HP over the left view, player 2's over the right, the tutorial banner across the top |
| Expected, not yet built | World-pinned pieces are placed from view 1 over the full width, so they land in the wrong place: the lock-on cursor sits on the split line when the opponent is in the middle of player 1's view (2.4, per view) |
| New finding | The opponent's camera goes into walls (the CPU's camera at `s8700`). Player 1's camera fades the stage pieces close to it, but nothing does that for the second camera. I: the eye-position map call every third frame in the camera update (`0x0889ACA8` / `0x0889B37C`) is that fade, run for the on-screen camera only. It goes on the per-view list (2.3) |
| New finding | Player 1's half is sometimes darker than player 2's (`s9200`). I: the lights, set at frame start from the previous frame's camera, or a darkening pass that only one view gets. Not traced |
| Not seen | Models vanishing early (the per-draw countdown, 2.3), doubled glass-crack captures. About 40 seconds of battle; not ruled out |

Cost, the same route with `D012_PERF=log`, battle seconds only, on (1) and off (0):

| | Off | On |
| --- | --- | --- |
| Draws a frame | about 2,350 | about 4,400 |
| Guest CPU a frame | 7.2 to 9.4 ms | 8.3 to 11.7 ms |
| Render (CPU) a frame | 1.8 to 2.2 ms | 3.0 to 3.8 ms |
| GPU a frame | 0.9 to 1.1 ms | 2.0 to 2.3 ms |

The second pass costs about 1.5 ms of guest time and 1.2 ms of GPU time a frame on this PC, well inside 33 ms.

Reproduce:

```powershell
.\tools\port\pk_cmake.cmd --build tools/local/port/build-d012-versus -j4
$route = "460:pad a;1080:pad a;1500:pad a;1650:pad a;1900:pad dpdown;2000:pad a;2400:pad a;3200:pad a;3700:pad a;" +
         "4400:pad a;4900:pad a;5600:pad dpdown;5750:pad dpright;5800:pad dpdown;5850:pad dpleft;5900:pad dpleft;" +
         "5950:pad dpleft;6000:pad dpleft;6050:pad dpup;6100:pad dpup;6200:pad a;7250:pad a;8150:pad a;" +
         "8160:speed normal;8500:shot s8500;8520:axis leftx 1;8640:axis leftx 0;8700:shot s8700;8830:pad leftshoulder;" +
         "9000:pad a;9200:shot s9200;9300:quit"
.\.venv\Scripts\python.exe tools/port/run_d012.py --seconds 90 --build-dir tools/local/port/build-d012-versus `
    --data-dir build/port/data-versus-test --log build/port/versus/logs/spike1.log --env PSPRECOMP_NO_INTERPRETER=1 `
    --env D012_UNTHROTTLED=1 --env D012_LOCAL_VERSUS=1 --env D012_NO_PRESENT_THREAD=1 `
    --env D012_SCREENSHOT_DIR=build/port/versus/spike1 --env "D012_INPUT_SCRIPT=$route"
# data-versus-test's settings.ini: video.frame_rate=30, video.present_mode=immediate, video.performance=off
```

Next, in phase 2 order: the per-view state of 2.3, starting with the camera's wall fade and the lights, then the
world-pinned HUD pieces per view.

## 7.2 Player 2's controls (25 October 2026)

Phase 1, on the same branches and switch (`D012_LOCAL_VERSUS=1`). V unless marked.

**PortableKit** (game-agnostic):

- **A second player's gamepad.** `VulkanRenderer::set_second_pad_wanted(true)` opens a gamepad other than player 1's
  as player 2's, read with the same bindings and tuning into `second_pad()`, never into the game's own pad. Off by
  default, so without a port asking a second pad stays a spare for player 1 as before.
- **Extension interface 6:** `hle_extension::want_second_pad(bool)` and `second_pad()` (buttons, extra buttons, both
  sticks, connected).
- **Input script:** `pad2`, `axis2`, `detach2` and `attach2` steps drive a second virtual gamepad.
  - It is named `PortableKit input script 2` and has its own vendor and product ids, because with the first pad's
    ids SDL gave it the first pad's mapping and gamepad name.
  - The renderer now tells script pads apart by their joystick names.

**Game side**, `port/host/d012_versus.cpp`:

- **The opponent's pad.** At every pad read, player 2's pad goes into raw pad 1's embedded SceCtrlData and its mode
  is set to 1, as the ad hoc code does. Logical pad 1, the opponent's fighter's and camera's, reads it.
- **The opponent is player 2's.** An override of `battle:0x08B2F2E4` turns the field set-up's "slot 1 to the CPU"
  call into "slot 1 to the player" in a Quick Battle (`FIELD+0x4C == 4`, caller inside main `0x0888BA0C`, fighter
  `FIELD+0x3C`). The battle intro hands both fighters to the CPU and back, as it does player 1's: the trace shows AI
  mode 0 through the intro, then 1.
- **Picking the opponent.** While the character room is in states 8 to 11, the game's pad read gets player 2's pad.
  - The room object is `*(menu 0x08AA3F44)`, its state `*(*(obj+0x154)+0x910)`.
  - Its state table at `menu:0x08AA3F48` has 8-byte entries; the first three functions tell the menu overlay from
    the battle overlay.
- **Player 2's camera.** The right-stick hook (`d012_camera.cpp`) also acts on the camera listening to logical pad 1,
  with player 2's right stick and slot 1's direction options. R3 on player 2's pad presses SELECT on raw pad 1 while
  that camera takes input.
- **Pause.** Nothing was needed. The battle checks START on each fighter's own pad (`battle:0x08B20458`, through
  `FIELD + slot*4 + 0x38`, then `+0x5A0`), and the pause menu answers only the pad that opened it.
- **A disconnect.** When player 2's pad goes away while the battle overlay is loaded, START is pressed on raw pad 1
  for one read. The game's pause opens as player 2's and waits for that pad.
- **`D012_TRACE_VERSUS=1`** logs both fighters' positions, the opponent's AI mode and what raw pad 1 was given,
  every 15 pad reads.

Runs (recompiled, `build/port/data-versus-test`, two virtual pads, every menu press sent on both so the route works
whichever pad the game listens to; logs in `build/port/versus/logs/`):

| Run | What it showed |
| --- | --- |
| `controls2` | Player 2's pad opened as player 2's. "player 2 picks the opponent" logged while the room was in its opponent states, then "player 1's pad again". The opponent was made player 2's |
| `controls3` (trace) | No input: both fighters stand still. Player 2's left stick alone moves player 2's fighter: x −10.0 to −3.2, z 0 to −19.0, and off a ledge, y 23 to 6. Player 1's stick alone moves player 1. Player 2's circle makes their fighter lunge (a Brave attack); cross makes them jump (y 6.0 to 8.9 and back) |
| `controls2` | Player 2's right stick, the only stick input at that moment, turned the lock-on camera: player 2's half changed view |
| `pause2` | Player 2's START paused; player 1's confirm left the menu up; player 2's confirm closed it, and player 2 moved again. The other way round, player 1's pause took only player 1's confirm. The pause menu draws over the split screen |
| `disconnect1` | `detach2` in battle paused the game. Player 1's confirm left the menu up. `attach2`, then player 2's confirm, closed it, and player 2 moved again |
| `off1` | `D012_LOCAL_VERSUS` unset: no second pad opened, no versus lines, and player 1's right stick still turned the camera |

Not done or not verified:

- **No on-screen message** when a pad goes away; only the pause. PortableKit has no notice facility yet.
- **Player 1's gamepad lost** is not handled. Player 1 still has the keyboard.
- **Real controllers** were not used: only SDL virtual gamepads. Two real pads, or a real pad and the keyboard,
  need the owner.
- **Scope of the switch:** while it is on, every Quick Battle is versus, and any character-room opponent pick
  listens to player 2. The menu row (phase 4) scopes it.
- **Untested:** EX Burst button sequences for player 2, assists called by player 2, and the results screen after a
  versus battle.

## 7.3 Order's Sanctuary blown out on player 2's half (fixed 25 October 2026)

The owner, playing with a real controller, saw Order's Sanctuary very bright on player 2's half. V:

- **Reproduced** with the graphics tour's Quick Battle route to stage 11. Player 2's water was solid white: mean
  brightness of the middle band 251 against player 1's 187 (`halves.py`, captures `build/port/versus/order_v1b/`).
- **Bisected** with `D012_SPLIT_ONLY=lo:hi` and `D012_SPLIT_SKIP=p,...` (new test switches; the first frame also
  logs every task the second pass runs).
  - Only the scene's tasks (58000 to 61000): still white.
  - Without `MAP::DrawTask` (60000): black.
  - So the map draw itself drew the water white.
- **The display list of one battle frame** (`D012_TRACE_GE_LIST=8440:1:600000`, split at the two markers), compared
  pass by pass with `ge_list_summary.py`:
  - In pass 1, the half-size frame copies the water samples (into `0x04168000` and `0x04178000`, and a 120×68 pass
    into `0x000CC000`) are drawn with their own scissor, 256×128 and 120×68.
  - In pass 2 the same draws had the full-screen scissor: the draw buffer was set (`D2`, `9D`, `9C`), but no scissor
    or region (`D4`, `D5`, `15`, `16`) was sent.
- **Cause.** libGu's scissor (main `0x089A204C`) records the rectangle in its context but sends it only while the
  context's scissor-test flag (`ctx+0xA8`) is on. The list start task turns it on at each frame's start, and view 1's
  last passes turn it off. Pass 2 started from what pass 1 left, not from the frame's starting state.
- **Fix** (`d012_split_view.cpp`, `frame_start_state`). Before view 2, replay the list start task's state block
  (main `0x088659F0..0x08865E24`) call for call, with the same arguments:
  - screen target, scissor test on, stencil function and op, the clears, the camera;
  - fog from `gfx+0x8B0`, lighting, the two lights that follow the camera (from view 2's camera);
  - depth test, blend, culling and the rest of the enables.
  - After view 2, the lights are set again from player 1's camera.
- **Checked.**
  - Order's Sanctuary: player 2's half 164 to 179 against player 1's 177 to 183 over five captures, the water
    drawn on both (`build/port/versus/order_fix/`).
  - Old Chaos Shrine and Lunar Subterrane: both halves alike (`stage1`, `stage4`).
  - Orphan's Cradle: not checked, the run ended on its Opponent Info screen.
  - Setting only the camera lights for view 2, tried first, changed nothing on its own.

Also found on the way: with a real gamepad connected, the scripted runs gave the real pad player 2's place. When the
port asked for a second pad, PortableKit's scan stopped at the first spare pad. The scan now offers every pad while
a second player is wanted, so the input script's second pad takes player 2's place from a real one, as its first
pad does player 1's.

## 7.4 The lock-on cursor and the damage numbers per view (25 October 2026)

V unless marked. Found with `D012_TRACE_MARKERS=1`, which logs the projections and the HUD's sprite placements.

- **The world-to-screen function** (main `0x08866E04`, `(out, in)`) is the HUD's only use of the graphics manager's
  view×projection (`gfx+0x830`). Now an exact native copy (an override), for the trace and for the popups below.
  In a fight it is called only at hits.
- **The lock-on cursor** is the camera manager's part at `mgr+0x878` (`battle:0x08B41BDC`). The camera update runs
  it for the on-screen camera's fighter: it projects the lock target through the manager's own view and
  projection, and places one HUD sprite (`*(mgr+0x880)`) through main `0x088D9C60` from `battle:0x08B418C8`.
- **Damage and Brave numbers** come from main `0x08858CB8` on `*0x089D4DC8 + 0x190`.
  - At a hit it projects a point once and keeps the screen position in a ring of 10 (start `+0x330`, count
    `+0x334`, 0x50 bytes each, position `+0x20`), with offsets `+0x33C/+0x340` and a jitter of up to 15 px on one
    path.
  - The popups animate in screen space and are drawn by battle draw task 83000 (main `0x0888819C`), so in both
    passes.
- **The HUD** is drawn in 2D only (through mode) by the menu manager (`*0x089D7830`, draw main `0x088CED50`):
  - a list of layouts at `+0x24`, linked through `+0x24`;
  - a layout draws while flag byte `+0x14` has bit 1 and not `0x0C` or `0x20`;
  - its sprites are linked through `+0x3C`, and one draws while `u16 +0x20` has `0x8000`.

What the port does (`d012_split_view.cpp`):

| Piece | How |
| --- | --- |
| Player 1's cursor | Its placement (main `0x088D9C60`, now an override, called from `battle:0x08B418C8`) is moved into the left half: x − 120, or off screen outside player 1's crop (guest x 120 to 360) |
| Player 2's cursor | A cursor part of its own, 0x40 bytes below the EBOOT (`0x08800400`), set up as the camera manager sets up its own: `battle:0x08B41A54`, then a sprite of the cursor's layout (`battle:0x08B41638` with `*0x08B422A8`, layout 0x222), and the manager's part's two flags. Each split frame, the split task runs the game's cursor update (`battle:0x08B41BDC`) for player 2's fighter while the camera manager holds view 2, so player 2's cursor has its own target, bone, scale, animation, visibility and lock-on sounds. That update shows the cursor only for the local player (vtable `+0x144`, `battle:0x08B2EF74`: fighter `+0x5B0` bit 4, set by `battle:0x08B2EF44` on player 1's), so player 2's fighter has that bit for the call only. Its placement goes into the right half. Overrides of `battle:0x08B41B40` (cursor shown or hidden: intros, EX Bursts) and `battle:0x08B41B24` (released at the camera manager's teardown) do the same to player 2's part. Hidden on full-screen frames. Both sprites are in the same layout, so the HUD's own draw draws both |
| Damage numbers | When the spawner projects, the projection records the world point for the ring slot the spawner fills next, which is exactly the slot it then fills. Before the second pass, each live popup moves to its place in view 2, keeping its own jitter and rise; afterwards it goes back. The records are cleared when the ring is empty. Player 1's half needs nothing: its popups are drawn into player 1's frame and cropped with it |
| Lens flare | Nothing needed: `battle:0x08B53C20` draws the sun's flare itself from the graphics manager's camera during the battle's draw tasks, so the second pass draws it from player 2's |

Checked (`build/port/versus/cursor2/`, `popups1/`, local):

- **Order's Sanctuary**, both fighters in view: player 1's cursor rings player 2's fighter in the left half, and
  player 2's rings player 1's in the right half.
- **A fight with hits:** the Brave numbers float over the fighter that was hit, in each half where that fighter is
  in view.

Also checked (`build/port/versus/cursor3/`, `sweep1/`, `popups2/`):

- **Player 2's own cursor** rings player 1 at the game's own aim point.
- **Independent cursors:** player 1 switched to the free camera and their cursor went away, while player 2's stayed
  on player 1.
- **The marker sweep:** a fight with the free camera, assist calls by both players, attacks and EX Mode
  (`D012_TEST_EX_FULL`). It found no world-pinned HUD piece other than the cursors, the popups and the lens flare.
  The only other placements came from the loading screen's pages.

Not done:

- **Not swept:** EX Bursts, summons, Kuja's or other fighters' special HUD pieces, other stages.
- **The lock-on sound** now plays for player 2's lock-on events too, through the game's own cursor update. Not
  listened to.

## 7.5 Phase 2: walls, fades, the draw count and full-screen events (25 October 2026)

V unless marked. Local runs on the walls route (each player backs into a wall on Old Chaos Shrine), the EX Burst,
Kuja and EX Revenge routes of `gfx_tour.py` played in versus, and a sweep of the 14 stages.

**View 2's eye is pulled back as the game pulls back the on-screen camera's.** After blending the slot cameras, the
camera update (`battle:0x08B3CA24`) moves the eye back along the view by the on-screen slot camera's `+0xD4` (one
unit here), in every camera mode but 2 and 3, before the screen shake. View 2 was built from the blended slot alone,
so with player 2 backed against a wall its eye sat inside player 2's fighter: the near plane and back-face culling
removed the whole fighter, faded or not. The split task now does the same pull-back, from player 2's slot camera,
into a vec4 below the EBOOT (`0x08800600`). With `D012_SPLIT_SAME_VIEW=1` both halves now match to within 0.6 of 255
in mean brightness (`build/port/versus/pull_same/`), which also settles the "player 1's half darker" finding of 7.1:
neither pass darkens its half, the two views simply differed.

**Fighters near the camera fade per view.** The game's step (`battle:0x08B3C1E0`) reads each fighter's bounding
sphere, which holds only during the update: run from the split task it never saw a fighter close, and player 2's
values stayed at 1. Player 2's values are now stepped right after the camera manager's update, through an override
of its task thunk (`battle:0x08B3C41C`), from player 2's slot camera with the game's own mode check; the split task
only applies them to the fighters (`+0x380` bit `0x200000`, alpha `+0x490`) for the second pass and puts player 1's
back after. DrawAlphaScreenTask (main `0x088419EC`) then draws the faded fighter into the alpha screen
(`0x040CC000`) from view 2's camera (main `0x0886AED0`) and composites it. Checked: each player backed into a wall
sees their own fighter faded in their own half (`pull_p2/`).

**The stages' near-camera fade per view** (the MAP slot table, 7.1's finding) is built: player 2 keeps a table of
its own, aged and filled by the game's two eye queries on the update's three-frame phase, and swapped in for the
second pass with the parts switched. Old Chaos Shrine has no object that fades; see the sweep below.

**A model's buffer count.** A model that lets go of its buffer (main `0x0886CA58`) keeps it for two draws, counted
at `model+0x128` in the model draw (main `0x0886ACCC`), and frees it at zero (main `0x0886CAA0`), so the list still
being drawn can read it. The model draw is now a native copy (an override) that leaves the count alone in the second
pass: two draws a frame no longer free a buffer a frame early. Calls from main `0x0886AED0`, in the same 16 KiB unit
(a `goto`, not dispatch), still count; that is the alpha-screen draw of a faded fighter. The log line "a model's
buffer count ... left alone in the second pass" shows it working.

**EX Bursts and other battle events are full screen.** An EX Burst does not change the camera mode or the manager's
scripted-camera flags; it sets bit `0x80` of `+0x5B1` on both fighters at its start (`battle:0x08A3EE44`, and
`0x08A3EB70` just before it, I: the glass crack) and clears it at its end (`0x08A3F448`). `battle:0x08AB6348` sets it too, for
another event between the two fighters (I: a grab). The split task now keeps the frame one full view while either
fighter has the bit, as it does for scripted cameras. Checked: Lightning's and Kuja's EX Bursts, glass crack to the
last hit, full screen, and the split back afterwards (`exburst6/`, `kuja/`).

**Screen-capture effects:** with the EX Burst full screen, its background copy (`0x095CD140`) and the glass crack
are drawn once, from player 1's frame, as in the stock game. Kuja's EX Mode trance draws in both halves.
EX Revenge's greyscale was not reached: the route needs player 1 hit at the moment of R+□, and no scripted timeline
gave that. Untested.

**The GE list.** The display list (libGu's context `*0x09AF6830`: 4, the list's start, the write cursor, its size
0x58400; two lists in turn) has to hold both views. Largest use with both, in the sweep's fights: Old Chaos Shrine
0x1CF14 (33%), Pandaemonium 59%, Interdimensional Rift 61%, Ultimecia's Castle 65%, Crystal World 61%, **Planet's
Core 86%**. To keep a heavier frame from running past the end, the split task leaves a frame one full view when the
first view alone has used more than half the list (less 8 KiB); the log says so, five times at most. It never did in
the sweep. A list of its own for view 2, or a larger one, would remove the limit (not done).

**The stage sweep** (`build/port/versus/sweep2/`, the marker sweep's fight on each of the 14 stages, both players
moving and attacking): every stage draws both halves with nothing missing or misplaced that the captures show. The
per-view stage fade shows its own changes in view 2 on Pandaemonium, Ultimecia's Castle, Crystal World, Dream's End
and Orphan's Cradle (`D012_TRACE_MAP_FADE`); not looked at in captures. Five stages first stalled on the
opponent-info screen in the unthrottled route (the NEXT press came before the loading ended); they passed with
later presses.

Test switches added: `D012_TRACE_VIEWS=1` (both views' eye and look-at, the fighters' positions and camera modes,
and the list in use, every 15 frames). `D012_TEST_EX_FULL=2` keeps player 2's EX gauge full as well.

## 7.6 The Battle Mode row (phase 4, 25 October 2026)

**The switch.** `D012_LOCAL_VERSUS` now means: `0`, the game as it was (no row, no overrides); unset or anything
else, the mode built in, reached from the row; `1`, as before, every Quick Battle (1-on-1) a versus one without the
row (the scripted tests). Everything versus does (player 2's pad into raw pad 1, the opponent's pick, the opponent
made human, the second view, player 2's camera, the disconnect pause) acts only while versus is active: chosen from
the row until the start menu comes back, or forced. Player 2's gamepad is looked for on the start menu and while
versus is active; at other times a second gamepad stays a spare for player 1, as before.

**How the start menu builds Battle Mode** (V, static; menu overlay):

- The submenu table at `0x089E7518` has 0x18 bytes a main-menu row; Battle Mode's (row 1) is at `0x089E7530`:
  `+0x0C` its parts table, `+0x10` its texts table, `+0x14` its rows table.
- Every part of the start menu is an instance of the menu's layout 9 (`main:0x088DAA68`, from the list at
  `0x089E6606`: 70 parts). A part's look is an animation of that layout. Battle Mode's parts table (`0x089E682A`
  for three rows, `0x089E6862` for four, chosen by the save's flag `0x400000` in `menu:0x089E3DB8`) gives each
  row's two parts (looks 0x12 and 0x11), their parent (part 0x16, the submenu's frame) and the parent's slot (4, 3,
  2, 1 from the top). The Communication submenu's five rows use slots 4 to 0 of their frame.
- The texts table (`0x089E6CCE`) puts text objects (`state+0x8B8`, made from messages by `main:0x088D3F7C`; 77 of
  them, up to 0x4C) on the parts: the row's label on the first part, two copies of it on the second.
- A row is `{part, part, the hand pointer's slot, row type}`. The row type indexes `0x089E7488`: enabled, and the
  help text's index when enabled and when not. Battle Mode's handler (`0x089E4A60`) plays sound 4 and does nothing
  more for a row whose type is not enabled; otherwise sound 1 and the destination by row index.
- When Battle Mode opens (`0x089E45E8`, case 1), its cursor gets its last row (2, or 3 with four rows) from
  `main:0x088D46E4`; then `0x089E23C8` shows the parts and texts of the tables and lights the current row. Moving
  the cursor (`0x089E56F8`) lights and puts out rows and swaps the help line (`0x089E2A24`: show the new row's help,
  hide the old row's, `main:0x0887B924` / `0x0887B944`, bit `0x400` of the text's `+0x10`).

- The menu's texts array (`state+0x8B8`) has 0x59 entries. 0x4D to 0x4F are made apart from the table (the
  player's name, the play time); entries from 0x52 up are made and replaced as the menu goes. 0x50 is the menu's
  notice ("Received mail from moogles!", `0x089E6248`): released and made again when one arrives, so it is not free
  (see "The rows' labels moved out of the menu's array" below). 0x51 stayed free in every run.
- Two ends: leaving for a destination (mode 4, then 5: `0x089E133C` releases the layouts, `main:0x088D3A04`, which
  takes their parts, then every text) and `0x089E17F8` (parts by table, `main:0x088D3C24`, then layouts, then
  texts). Mode 6 (`0x089E1428`) then waits until the font has no text objects left (`main:0x0887E718`): a text the
  menu does not release keeps the game on a white screen for ever.

**What the port does** (`port/host/d012_versus_menu.cpp`): the row is one more row of the same kind. Its two parts
(ids 71 and 72) are made from layout 9 with looks 0x12 and 0x11 and attached to the frame at the fourth row's slot
(three rows) or slot 0 (four rows). Its label ("Quick Battle (Player vs Player)") and the label's copy on the bar
are text objects made from UTF-16 strings (`main:0x0887D868`, as the menu makes the player's name), menu texts 0x50
and 0x51, so the menu shows, hides and releases them with the others. Its help ("Fight a friend on a second
controller, on a split screen.") is kept apart (`0x08800A80`), put on the help line's part through that word, and
released by the port after the layouts. Battle Mode's three tables are copied below the EBOOT (`0x08800800`) with
the row added, and the submenu is pointed at them when it opens. The row's type is 19, which reads as "not
enabled, help text 0": the handler leaves the row to the port, and text 0 ("Story Mode") is no Battle Mode row's
help, so the help line's swap of text 0 becomes the row's help and its highlight. Chosen with player 2's gamepad
connected, the row leaves for Quick Battle (1-on-1) (destination 2) with versus on; without one, it plays the "not
allowed" sound and shows "Connect a second controller" for three seconds. Versus goes off when the start menu comes
back. The hooks are main functions the menu calls, told apart by their callers (the module comment lists them);
nothing in the menu overlay can be overridden.

**The labels.** "1P" and "2P" tags over the portraits, drawn by the port over the game's picture (as the BGM
playlist draws its box), while player 1's fighter is played in a versus battle. The stock HUD has no player label to
change: the "COM" under Lightning's portrait is her Commando paradigm (`docs/decomp/runtime-comparison-milestone.md`).

Checked (`build/port/versus/menu8/` to `menu_final/`, `menu_nopad/`, `plain/`, local, test save with three Battle
Mode rows):

- The row under Arcade Mode in the game's style; the cursor reaches it, it lights, and the help line reads its help.
  Moving off it puts it out and brings back the other rows' help; "Story Mode" stays.
- Chosen: Quick Battle (1-on-1)'s room, player 2's pick, the versus screen and a split battle, with the 1P / 2P tags.
- Chosen with player 2's gamepad unplugged: the "not allowed" sound and the notice; the menu stays.
- Quick Battle (1-on-1) chosen as usual with the mode built in: a stock battle against the CPU, full screen, no tags.

Left open at the time, all done since (7.8):

- **Four Battle Mode rows** (the save's flag `0x400000`, the "CROOM_T" room unlocked): the row goes to slot 0 of the
  frame, as the Communication submenu's fifth row does; not seen then.
- **The row's lit label** was drawn dark on the bar: the game's rows put a second copy on the bar at locator 1, and
  the row had one copy at locator 0.
- **Results wording, no rewards, no replays, CPU rows hidden:** a versus battle ended as a Quick Battle does, with
  rewards, and the fallen fighter's HP was not found yet.
- **The loser's outro was split:** player 1's fighter stays played after a loss, and no battle-event bit is set, so
  the frame stayed split with player 2's half on an empty floor.
- `D012_TEST_LOW_HP=1` sets player 1's maximum HP to 50 once a battle, for reaching endings fast.

## 7.7 Phase 1's leftovers (25 October 2026)

- **The notice.** A box in the middle of the game's picture, over the pause the loss opened: "Controller 2
  disconnected / Connect it again to go on", "Controller 1 disconnected / Connect it again, or play on the keyboard",
  or both; gone as each comes back. Drawn by the port (`portablekit::ui::add_game_overlay`, no new PortableKit
  interface needed). Checked (`disconnect2/`): unplugged, the battle pauses with the notice; plugged in, the notice
  goes and the pause stays until that player presses Start.
- **Player 1's gamepad lost.** PortableKit's extension interface 7 adds `first_pad_connected()` (player 1 has a
  gamepad, not only the keyboard). Losing it in a versus battle presses Start on the game's own pad for one read, as
  player 2's loss does on raw pad 1. Neither presses Start when the other's loss has paused the battle already
  (Start would resume). The input script gained `detach` / `attach` for its first virtual pad. Player 2's gamepad
  never takes player 1's place: the scan keeps it as player 2's. (Since 10 November that holds in versus; on the
  start menu it moves to player 1, [controller-picker.md](controller-picker.md).)
- **Player 1 on the keyboard** (10 November 2026). Player 1's notice ends "or play on the keyboard", but it went only
  when a gamepad came back, so a player who went on on the keyboard kept it over the battle. Setting Controls >
  Player 1 to Keyboard in a battle showed it the same way, since that leaves player 1 no gamepad. Now any press or
  stick on player 1's keyboard takes it away (the log says "player 1 goes on on the keyboard"); the pause stays until
  Start, as when a gamepad comes back. Not while the keyboard is player 2's.
- **Player 2's EX Burst** (`p2burst/`, `D012_TEST_EX_FULL=2` keeps both gauges full): EX Mode, the burst landing on
  player 1, its stages full screen (7.5), player 1's defence prompt, and the damage.
- **A battle player 2 wins** (`p2results4/`): the finishing blow full screen, then the game's own ending for player 1
  losing. See 7.6 for what is still missing there.

## 7.8 Endings, rewards, the setup screen and EX Revenge (phase 4, 25 October 2026)

V unless marked. Runs local, in `build/port/versus/`.

**A fighter's HP.** The status block (`fighter+0x52C`) holds the maximum HP at `+0x0C` and the damage taken at `+0x08`;
the HP is the difference, as battle `0x089E0110` and main `0x08847964` read it. A fighter has fallen when it is 0 or
less (with a maximum that is not 0).

**The ending.**

- Once a fighter has fallen, the split task keeps the frame one full view, as for an EX Burst, so the finishing blow
  and the loser's outro are the game's own, full screen. 7.6's empty right half is gone.
- The port draws a banner over the game's ending: "Player 1 wins", "Player 2 wins" or "Draw". The 1P / 2P tags go
  at that point. The game's own ending follows as before, worded from player 1's side (the results screen, or
  "Return to Battle Setup / Rematch"). The banner is the versus wording.
- Checked: player 1 winning (`p1end3/`) and player 2 winning (`p2results5/`), both with
  `D012_TEST_LOW_HP=1` or `=2` (now: `=2` lowers the opponent's maximum HP instead of player 1's).

**No rewards.** The ending (`battle:0x08B07324`) gives each fighter's side its rewards (`0x08B0AD88`, once per
fighter: experience, AP, gil, PP, items) and then lists the local player's (`0x08B0B71C`). In versus the first is
skipped. The second still starts and shows its list, empty, as it would (list `*0x08B1D820`, `0x08B1CF0C`,
`0x08B1D314`, then `0x08B1D544`), because the ending waits for it. Skipping that as well stalled the ending. The log
says "[versus] no rewards for a versus battle". Checked: a versus win lists nothing, and a stock Quick Battle still
gives its rewards (`stockend/`). **Replays:** neither Quick Battle ending offers to save one, so there was nothing to
hide. That held only with the Options row Save Battle Replays Off, the default: with it On the ending offered Save
Replay after versus too, and the replay played player 2 as the CPU (seen 27 November, `replay-input-track.md` step
6). **Fixed** (`d012_replay.cpp`, `run_set_item_state`): the ending sets up its "Save Replay" item, with the row
On, by setting the item's state (battle `0x08B05040` on the item `*0x08B05258`: 0 offered, 1 shown unavailable); in
versus that one call is skipped, so the ending is as it is with the row Off. The log says "[replay] no replay to save
after a versus battle". Checked, with the row On: a versus ending shows no item and square saves nothing; a Quick
Battle ending still offers Save Replay, with its rewards. Online battles are left out the same way
(`replay-input-track.md` step 6).
**Not checked:** whether the battle records (win counts) still change after a versus battle.

**`decomp::call_original`** (harness). An override that only sometimes replaces a function now runs the
recompiled original otherwise. It is the function as registered before the override, taken at `register_set` with
PortableKit's new `Runtime::registered_function` and run through `run_nested`. The two reward overrides and the
setup hooks below use it.

**The setup screen without the CPU rows.** Quick Battle's setup (the character room's setup object; start
`menu:0x08AA6F0C`, redraw `0x08AA637C`) picks its tables by mode (`state+0x58C`):

| | Quick Battle (mode 0) | Mode 2 |
| --- | --- | --- |
| Row layout | `0x08AA83E0`: Stage, Strength, Level, Type (CPU), Rules | `0x08AA8588`: Stage, Rules, Judgment, its own header with "L View Ruleset", a ruleset icon (part 6) |
| Texts on the parts | `0x08AA7EF8` | `0x08AA8048` |
| Display row to setting | `0x08AA8790`: 0, 3, 1, 2, 5 (count 6 with Enter Battle) | `0x08AA87A8`: 0, 5, 4 (count 4) |
| Name plates | `0x08AA86F0`: part `0x3D` look 2, a red "CPU" | `0x08AA8710`: part `0x3D` look 1, a "GUEST" badge |

A layout entry is four u16: part, look, parent part, parent locator. The rows table at `state+0x71C` is indexed by
cursor − 1, and its count is the byte at `+0x720`. The settings are the same in both modes: Rules is setting 5,
Judgment setting 4.

What the port does (`d012_versus_menu.cpp`): the main functions the tables are handed to (`0x088D3CF0` attach,
`0x088D3F00` attach again, `0x088D44EC` place texts) are overridden. In versus they run the original with these
tables in place of Quick Battle's, all built below the EBOOT:

- A row layout: Quick Battle's header and its first six entries, with mode 2's three rows on Quick Battle's first
  three row places (locators 5, 4, 3), then mode 2's entries for the rows' own pieces (`0x08800C00`).
- A texts table: Quick Battle's first entry (player 1's plate), then mode 2's rows (`0x08800B00`).
- The name plates with the "GUEST" badge (`0x08800D00`).

After the start's plate attachment, the rows table becomes mode 2's with count 4. The screen then reads Enter
Battle, Stage, Rules, Judgment, with Quick Battle's header and plates, and "GUEST" over player 2's plate
(`setup3/`). The battle is still a Quick Battle: the cursor, the settings, Enter Battle and the split battle after it
work as before. **Not checked:** setting Judgment to anything but None, and what it does in a Quick Battle.

**The row's lit label** (7.6's "drawn dark"): the label's two copies were then menu texts 0x50 (on the label part)
and 0x51 (on the bar at locator 1, as the game's rows have it); they have since moved (see "The rows' labels moved
out of the menu's array" below). The help, which needs no slot of its own on a part, moved to the private text at
`0x08800A80` (`kPrivateHelp`). Texts on a row's parts were then drawn only from the menu's own array, so the private
one could not carry the label; placing them through `main:0x088D4584` (the Party row's labels) later made that work.
Checked lit and unlit (`rows_lit2/`).

**Four Battle Mode rows** (`D012_TEST_FOUR_ROWS=1` sets the save's flag `0x400000`): the fourth row is "Labyrinth".
The versus row goes to slot 0, under it, and lights, chooses and helps as with three rows (`rows_four/`).

**EX Revenge** (`D012_TEST_REVENGE=1`: R + □ on player 1's pad the moment their Brave, the u16 at status `+0x14`,
drops, which is when EX Mode becomes EX Revenge): the greyscale and slow motion show in both halves, each from its own
camera (`revenge4/`). The 2.3 row is settled.

## 7.9 60 fps on both halves (phase 3, 25 October 2026)

PortableKit's frame interpolation draws the older of two recorded frames again with its transforms blended towards
the newer one's. Before this, a split frame broke it in three ways:

- the replay had no copies at the two markers, so it drew view 2 over view 1;
- the draws of both views paired by mesh in drawing order across the views;
- one camera motion, the median over all the frame's draws, was taken for both views.

What changed (PortableKit, game-agnostic):

- **Each draw knows its view** (`DrawSummary::split_view`, `ReplayGroup::split_view`): 0 before the left marker, 1
  between the markers, 2 after the compose (the HUD). `take_split_left()` and `compose_split()` move the recording
  frame's view on, and a frame whose compose happened is marked `split`.
- **The matcher pairs draws within a view** (the view is part of a draw's key) and finds **a camera motion per view**
  (`Matching::views`). The own-motion guard and the blend of each draw use its view's camera. The cut limits apply to
  every view, each continuing its own previous motion. The top-level camera fields are the largest turn and move
  over the views; with one view they are as before.
- **The composite is a move, not a scale.** Each half is its view's middle moved a quarter of the width (left view
  left, right view right). The dark line now covers one guest pixel of each view's inner edge instead of squeezing
  the halves by one pixel.
- **The replay draws each view into its half.** View 1's draws go with their viewport moved left a quarter of the
  width, and view 2's moved right. Their scissors are cut at their half's edge. The dark line is cleared before the
  first draw that lies over both. No copies are needed: the in-between frame comes out as the compose would make it.
- **A frame that starts or ends the split** against its neighbour is a cut ("split changed"), shown as is.

Checked (local, `build/port/data-versus-60`, a copy of `data-versus-test` with `video.frame_rate=60`):

- **The replay check** (`D012_CHECK_REPLAY=1`): a split frame drawn again from its recording with nothing blended
  against the frame itself. 424 and 555 of 2,088,960 pixels differ, none by more than 8 of 255 (`sixty1/`). The
  halfway frames in a fight sit between the two frames in both halves.
- **Rate** (`sixty2/`, about 25 seconds of battle with both players moving and turning their cameras): 60 of 60 fps
  throughout, 99 to 100% of about 5,000 draws a frame matched, 0.35 to 0.5 ms a blended present. Two cuts, at quick
  camera turns. Captures show both halves and the HUD whole.
- **A stock Quick Battle** at 60 (`stock60/`): every replay check 0 pixels different, 60 of 60 fps, so one view
  interpolates as before. The framework's tests pass, with a new one for two views (`split_views`).

Not checked:

- **The Steam Deck.** A split frame has about twice the draws to record and replay.
- **The governor under load.** With the replay check on (a GPU wait every 150 frames), the governor stepped down to
  45 and then 30 for the rest of that run. That is the check's cost, not the game's, but the split frame's extra
  work leaves less room on a slower machine.
- **The intro's white flash** blends one frame towards the white frame without a cut (`sixty1/replay_8250_*`). It
  is not specific to the split.

## 7.10 Before the merge (26 October 2026)

- **Rebased** onto `main` (`305467f`, v0.1.2) and PortableKit's `dissidia` (`4799bb3`, patch 0054). The framework
  commits are patches 0055 to 0061 in `port/portablekit-patches/` (table in `port/README.md`).
- **The 1P / 2P tags** showed on the VS screen before the battle too: the fighters are already played there. They
  now show only while the frames are drawn split (the split task reports each frame, `versus::note_split_frame`).
  Checked: none on the VS screen, both in the fight (`shots1/`).
- **The graphics tour on stock play** (`gfx_tour.py`, all 12 routes, the rebased versus build, versus built in but
  not chosen; `build/port/gfx-tour-versus/`): 174 captures, none with problems. Menus, Story Mode and the water
  route match the baseline. 68 battle captures differ from the baseline of 20 October: each a different moment of
  a CPU fight, rendered whole and full screen. The replay checks match in colour on every route. Not done: the same
  tour on a build of `main` without this branch, which would separate the CPU's variation from any change.
- **README screenshots** (`docs/images/versus-*.png`): the Battle Mode row, the setup screen with GUEST and no CPU
  rows, and a split battle (Tifa against Cloud, Order's Sanctuary). The route is a scratch script:
  player 1's and player 2's own grid moves, stage 11, captures every 20 frames of the fight.

## 7.11 The owner's first sessions: a crash, chases, the stutters (26 October 2026)

The owner played versus with two controllers and their own data (`build/port/data`, `video.present_mode=vsync`,
their `my-music` mods). Logs from `D012_PERF=log`, `D012_PERF_CSV`, `D012_TRACE_VERSUS`, `D012_TRACE_VIEWS` in
`build/port/versus/logs/play1.*` to `play3.*`.

**The crash** (twice when both fighters fell off the stage, once at an assist on Planet's Core). V:

- `D012Native error: Guest memory access outside PSP RAM/EDRAM at 0x3D000048`, in the music's refill (main
  `0x088A0264`, the battle track streamed from the disc through sceAtrac's stream info). The disc read it starts
  (main `0x08862F2C`) calls through the vtable pointer of the file manager's reader, `*(*(0x089D5EA0) + 4)`, at
  `+0x154`, which held `0x3D000000`.
- `D012_TRACE_WATCH=1` (new) checks that word through the split task. It changed between split tasks, not inside
  the second pass, to `0x000A0039`, then `0x3A000000` and `0xFF000000`: GE commands (0x3D, 0x3A are matrix data).
- The game's two display lists are back to back (`0x09844B80` and `0x0989D000`, 0x58400 bytes each), and the
  reader starts 16 bytes after the second one ends (`0x098F5410`). With both views the list ran past its end. On
  Planet's Core with assists each view takes about 161 KiB of the 353 KiB, so two views and the HUD do not fit. The
  half-list guard of 7.5 let a 161 KiB first view through, with no room left for the HUD after the second.
- Reproduced with a scripted fight (Planet's Core, both players attacking and calling assists): the same crash.

**The fix: view 2 in a display list of its own.** After the left marker the frame's list jumps (the GE's signal
jump, SIGNAL 0x10 and END, an absolute address that leaves BASE alone) to a list of 512 KiB at `0x08300000`, in the
kernel partition. A PSP game cannot touch it, and PortableKit uses only what is below 0x08200000 and from
0x08400000. libGu's context is pointed at that list for the second pass and back afterwards, and the second list
jumps back to where the frame's list goes on. The frame's list then holds what a stock frame holds. In battle the
user partition has only about 500 KiB free (largest block 310 KiB), too little to allocate from. No draw task of the
second pass starts within 64 KiB of the list's end (none did). `D012_SPLIT_SHARED_LIST=1` draws view 2 into the
frame's list as before. Checked: the same scripted fight ran to its end with the reader untouched, view 2's list up
to 161 KiB, both halves drawn (`list3/`).

**Chases stay split** (the owner: only EX Bursts should go to one view). An EX Burst now goes to one full view from
its start, an override of battle `0x08A3EB70` (on the EX Burst object `*0x08A405E0`, called from the fighter's EX
code at `0x08ACB208`), until the battle-event bit (`+0x5B1` bit 0x80) it brings has come and gone. The battle-event
bit alone, the scripted (`+0x804`) and event (`+0x9E0`) cameras no longer leave one view.
`D012_SPLIT_FULL_SCREEN_EVENTS=1` brings back the old rule. The ending (a fighter fallen) is still one view. Every
change of what holds is logged: `[versus] split N view state: ...`. Checked: Lightning's EX Burst one view from
"Enter the commands shown" to the last hit, split straight after (`exburst8/`). **Not checked:** a chase (none in
the scripted fights).

**The stutters.** In `play1` (vsync, their data), three battle frames of 42 to 67 ms in 30 seconds, all guest
time, no pipelines; the owner found them gone in the next session, after the disc read-through
([performance.md](performance.md), section 10).

**The owner's second round** (`play3`: no crash, chases split). V unless marked:

- **A Bravery break went to one view.** The camera manager's state (`+0x8BC`) is 0 for a moment at a break (a
  battle event at battle `0x08ADF...` that flashes the screen); the split task required 1. It now splits in state
  0 during the fight (phases 0 to 2), with the state set to 1 while it builds view 2's graphics camera (battle
  `0x08B3C0D8` copies the manager's view only in state 1). Not seen in a scripted run: no break was reached.
- **The battle's phases** (`*(battle 0x08B0CF20) + 8`, logged as they change): 0 to 2 the fight, 1 to 3 the final
  blow and its replay ("THE FINAL BLOW!"), 8 the white flash, 9 "VICTORY!" (the victory pose), 10 the pose with the
  winner's words and the rewards, 12 to 14 the results. Seen in `phases1/`.
- **The winner banner** came up as soon as a fighter's HP reached 0, which does not end the fight (the owner's
  EX Burst on a fighter at 0 HP). It now shows from phase 9, naming the flow's winner (`+0x20`, set at the final
  blow by battle `0x08B09D88`). The frame is one view from phase 8; the final blow stays split.
- **Player 2's victory.** At the final blow the battle's update (main `0x0888C048`) asks main `0x08886A38`
  whether the local slot won (the battle state `*0x089D69F8`, its winner at `+0xB4`), and the answer picks the
  victory pose or the player's defeat ("DEFEATED..."). An override answers yes in versus when the winner is player
  2's fighter, and battle `0x08B09D88` is overridden to make player 2's fighter the local one (fighter `+0x5B0`
  bit 4) for the rest of the battle. Checked (`p2win5/`): player 2's fighter's "VICTORY!" pose and "Player 2 wins".
  The menu after it is "Return to Battle Setup / Rematch", as after player 1's defeat.
- **Player 2's EX Burst prompts were faded.** An EX Burst fades the prompts of the side that is not the player's,
  by setting each sprite's colour again with alpha 0x50 (main `0x088D9AF4`): the attacker's commands when the
  attacker is not local (battle `0x08A3DDF4`, the moves' own, such as `0x08A33298`), the defender's gauge when it is
  (`0x08A3DFD0`). Both test the attacker, so no choice of local fighter shows both at full strength (tried: player 1's
  gauge faded instead). In versus such a fade from battle `0x08A2F000..0x08A46000` is left out. Checked
  (`p2prompt8/`): the fade from `0x08A334D8` (player 2's commands) left out, player 1's defence gauge solid.
- **"CPU Select" over player 2's pick.** The room builds the opponent's grid (menu `0x08AA0D48`, at state 8) with a
  header animation by mode from `0x08AA3C98` (6, "CPU Select", in modes 0 to 2; 4 in modes 3 and 4; the player's
  table `0x08AA3C84` has 2, "Player Select"). In versus the port writes 4 there while the menu overlay is loaded,
  and 6 back otherwise. Checked: "Player Select" with the look and set rows over player 2's pick; a stock Quick
  Battle's still says "CPU Select". **Not checked:** whether the look and set can be changed by player 2.
- **The 1P / 2P tags** and the ending: as before, the tags go once the banner shows.
- **The command guide for player 2** (the owner: the × chase prompt showed for player 1 only). Reproduced with
  Bartz's aerial down Brave attack (the homing orbs) after two dashes (`versus_shots.py --chase`, `--p2chase`).
  The guide at the top left ("× : Chase", "○ or □ : Attack", "When attacked, dodge with ×!") is the HUD's guide
  (`FIELD +0x7A4`, `+0xA8C`). Found with three new traces: `D012_TRACE_HUD_LAYOUTS` (layouts and sprites shown or
  hidden), `D012_TRACE_TEXTS` (texts shown, hidden, their strings, texts made from messages, with their callers)
  and `D012_TRACE_GUIDE` (the guide's requests, its halves and lines). V:
  - Its lines come from five functions (battle `0x08B15AE8`, `0x08B15F80`, `0x08B15D70`, `0x08B164D8`,
    `0x08B168E4`) that its driver (battle `0x08B158C8`) runs once a frame for the player. Each looks at the player's
    fighter (main `0x08889E44`) and posts lines (main `0x0888ACE4`) for the player's slot (`FIELD +0x54`): message 8
    "Chase", 9 the attack, 10 and 7 the defender's, 14 one always there.
  - The guide keeps a half per slot (`+0x124 + 0x1C + slot*0x84C`), lays a slot whose fighter is not the HUD's
    player out on the right, right-aligned (battle `0x089E968C`, `0x089EA450`), and drops lines while a half is kept
    quiet (`+0x82C` reasons, `0x089EA91C`).
  - Its update keeps the right half quiet in the guide's mode 0 (battle `0x089EAE18` with the mode from
    `0x089E8EF0`: 0 the player's half only, 1 both, 2 none).
  - The port: after the game's driver runs (an override), the five run again with player 2's fighter the local one
    and slot 1 the player's, both put back after; and the mode is answered 1 for a 0 when that update step asks, so
    player 2's half stays on. Every other reader of the mode gets the setting. `D012_NO_GUIDE_PLAYER2=1` leaves
    player 2 without one.
  - Checked (`guide9/`, `guide10/`): with player 1 chasing, player 1's half "× : Chase" and "○ or □ : Attack",
    player 2's half the defender's lines; with player 2 chasing, the same the other way round, player 2's at the top
    right of their half. Lines both share ("EX Core in play") show in both.

## 7.12 Player 2's header, the tags after a battle (27 October 2026)

- **"Player 2 Select".** The owner asked for player 2's pick to say it is player 2's. The game has no such header:
  probing the opponent table's values (`header_probe.png`) gave 0 "Customization" (green), 1 to 5 and 7 "Player
  Select" (blue), 6 and 8 "CPU Select" (pink). The table stays at 4, and while player 2 picks a red plate in the shape
  of the game's own, "Player 2 Select", is drawn over it (`pick_header_draw` in `d012_versus.cpp`), faded in as the
  game's slides in. Checked (`p2header/`).
- **Tags on the loading screen.** After a battle the white fade to the loading screen is still the battle overlay,
  drawn split, so the 1P / 2P tags showed on it. The tags now stay off from the finishing blow (phase 1; phase 0 is
  the intro and the whole fight) until a new fight's intro hands player 1's fighter to the CPU (phase 0, the fighter
  not played; a rematch keeps the overlay) or the overlay goes. From the finishing blow the HUD shows the fighters as
  its replay has them (the striker's portrait on the left), so a tag there could name the wrong player (seen while
  making the showcase video, fixed the same day). Checked (`finish4/`, `tagcheck/`, `rematch1/`).
- **Cecil's pick (the "back from setup" report).** On the owner's save, Cecil's pick kept the last character's name
  and drew no portrait, on player 2's pick and on player 1's alike; the owner first saw it going back from the setup
  screen. Not the way back: Cecil's character record had a look (`+0x774`) of -1, where every other record has 1
  ("Normal"); a test copy from 26 October (`data-versus-test`) has the same on Lightning, the fighter both players
  took in those runs. What wrote it was not found: player 2's pick, Look and Set on it (both headers), mirror picks
  and whole battles with their autosave leave the look alone in this build (`D012_TRACE_RECORDS=1` logs every
  record's look, set and byte `+2` as they change; byte `+2` counts up once a battle). The port now sets any record's
  look of -1 back to 1 while the character room is up (`repair_looks` in `d012_versus.cpp`), and the game saves it
  with its next autosave. Checked on a copy of the owner's save (`data-versus-user`, `fix_cecil/`). Player 2's pick
  can change the set (SELECT) of player 1's record for that character, as player 1's pick can; Look does nothing
  where a character has one look.
- **Player 2's level on the setup screen.** The right name plate showed the CPU level setting's level (Lv1). The
  setup's start (`menu:0x08AA6F0C`) works it out with `menu:0x08AB13A0` into state `+0x1E4C` and draws it with
  `menu:0x08AA6148` (digits by `menu:0x08AB0A08` on the state's parts, the digit count's animation on part `+0xD8`;
  `menu:0x08AA7C3C`, which would draw it too, returns at once in this build). At the start's cursor call (main
  `0x088D46E4`, already the port's, cursor state `+0x1DF0`) the versus setup takes player 1's record level for player
  2's character (main `0x088CB164`, `0x088CBAD0`) and draws the digits again. Checked (`fix_level3/`, `fix_level4/`):
  "Lightning Lv5" on the plate, the VS screen and the Opponent Info, with player 1's Broadsword, Buckler and Bronze
  Helm.
- **Player 2's build from player 1's save.** The owner found player 2 always on the CPU's default build (the opponent
  settings rows are hidden). Battle request sides are built by main `0x0891CFC4` by source type
  ([roster-and-save.md](../research/roster-and-save.md) 1.7): type 0, the player's own save record (main
  `0x088F9BB0`: the record with level, five sets, equipment, accessories, abilities, current set and costume, the
  set's assist and summon), type 5 Quick Battle's CPU (main `0x088FA2AC`). An override of `0x088FA2AC`
  (`run_build_cpu_side`) lets the CPU build run for side 1, keeps its controller fields (setup `+0xF34`: type 1, so
  the field setup still asks for the AI mode that becomes player 2's, and the strength fields), builds the side again
  with `0x088F9BB0` (not the play-style AI, the set's assist) and puts them back. The caller then applies the CPU
  entry's costume (`+0x79`) and opponent-settings equipment (`+0x88`, `+0x8A`, `+0x8C`, `+0x7F`): the entry gets the
  record's costume and -1s first. Checked (`savebuild2/`, `savebuild3/`): player 2's Cloud has player 1's
  unequipped level 1 stats (BRV 95, ATK 11, no Katana or Bronze Helm), player 2's Tifa player 1's six Power Rings;
  the battle runs as before. The log line `player 2's N from player 1's save` gives the level, set and costume.
  Player 2 cannot change the look or set on their pick (player 1 can, for the same records). Player 2's Customize
  can (7.16).

## 7.13 No records from a versus battle; before the merge (27 October 2026)

- **What a versus battle still wrote.** Rewards were left out (7.8), but a whole battle on a copy save
  (`data-versus-save`, `D012_TRACE_RECORDS=1`) showed the ending changing 49 bytes of the save image's section 1 before
  its autosave: byte `+2` of the record of the character used (image `+0xB392`), the play-style AI's learning level
  (0 to 150 in an 11-step table at `0x089CBCC8`, read by `0x088CBB60`; the play-style AI, controller type 2, takes
  its strength from it), and the per-character and total battle statistics (image `+0x11280` to `+0x11F30`: the
  35 x 200-byte records and the total). That broke 0.1's "no records".
- **Fix** (`guard_save` and the `sceUtilitySavedataInitStart` wrapper in `d012_versus.cpp`). Section 1 (image `+0x50`,
  `0x1CEAC` bytes: characters, inventory, statistics, play styles) is kept as the battle starts (phase 0) and put back in the
  buffer the savedata utility gets for a save while the battle is on (only a buffer with the image's header), and in
  the image itself when the battle overlay goes. The rest of the image is left alone: a counter at `+0x1CFD4` (play
  time or the like) moves after the battle and keeps counting. Checked (`saveguard2.log`): "49 bytes of the save put
  back ... (the battle's save)" just before the AUTOSAVE, and Tifa's learning byte back from 14 to 13 after it. A
  stock Quick Battle is not guarded.
- **Bravery break** split (7.11): confirmed by the owner in play.
- **The Steam Deck** stays untested and unsupported (0.1).
- **Turning it off:** `game.local_versus=0` in `settings.ini` leaves the game as it was: no row, no overrides, no
  second pad opened, no split view (`versus::enabled`). The key is the game's own: PortableKit's settings rewrite only
  their keys and keep the rest, and the port writes `game.local_versus=1` when the file lacks it, so a player finds it.
  `D012_LOCAL_VERSUS` still decides when set (0 off, 1 every Quick Battle versus). No in-game option. Checked: the key
  missing (written as 1, versus on), 0 (off, Battle Mode with its three stock rows, `key_off_menu/`), 0 with
  `D012_LOCAL_VERSUS=1` (on), 1 (on).

## 7.14 The halves' framing and field of view (28 October 2026)

The owner and players found the split halves cut off the fighters too easily, their own one included.

- **The cause.** Each half shows columns 120 to 360 of its view (2.5), but the lock-on camera (mode 1, update
  `battle:0x08B40CDC`) turns and pulls back to keep the fighters inside frustums of the whole 480x272 screen: three
  calls of `main:0x08882958(frustum, view, f12 field of view in degrees, f13 aspect, f14 near, f15 far)` (returning
  to `0x08B40EC8`, `0x08B40F10`, `0x08B40F4C`), with the aspect 480/272 (`0x3FE1E1E2`) written into the code and the
  angle the camera's `+0xD0` times rows `0x4C`, `0x44`, `0x48` of its table. Its tests (`main:0x08882D78`, outcode
  bits 1 and 2 left and right) then see a fighter as in frame when the half crops it away. V. Two other frustums
  with that aspect are left alone: the lock-on cursor's (`battle:0x08B41BDC`, from the camera update for the
  on-screen camera) and one at `battle:0x08B0FE78` (in `0x08B0FD08`, not traced).
- **The field of view.** `main:0x08873500` builds the projection with sceGumPerspective from its words: the angle
  in degrees (`+0`, set by `main:0x0887358C`), the aspect, near and far. The camera update sets the angle at
  `battle:0x08B3D25C` from the blended camera's `+0x140` (the split task does the same for view 2). V.
- **Built** (`d012_split_view.cpp`). The camera update (`run_camera_update_thunk`) marks a frame that will be split
  (the last one was, with no EX Burst or ending since). Within it, an override of `0x08882958` gives the three
  framing frustums the half's aspect, 240/272, and an override of `0x0887358C` scales the angle of the call from
  `0x08B3D25C`. The split task scales view 2's angle, and the framing frustums' angle is scaled too, so the camera
  frames for the view it draws. Everything that places from the view's matrices (the lock-on cursors, the damage
  numbers, effects, interpolation) follows it. `D012_SPLIT_FRAMING=0` leaves the game's aspect.
- **The setting.** **Split-screen field of view**, 80% to 150% in steps of 5, at the end of the menu's Video page
  (PortableKit patch 0062, `ui::add_menu_rows`, a port's own rows on that page), kept as `game.versus_fov` in
  `settings.ini` (100 when it is not there) and taking effect at once. `D012_VERSUS_FOV` overrides it for a run.
  The owner's call: it stays at 100% by default.
- **Checked.** The same scripted fight on Old Chaos Shrine (`versus_shots.py 1 --roam`: both players strafe, jump,
  dash and attack around each other for 3600 frames, unthrottled), with `D012_TRACE_FRAMING=1` counting the split
  frames where a fighter's position (fighter `+0x30`, through the view's view x projection) lies outside its half:

  | 4500 split frames | own fighter, view 1 | other, view 1 | own fighter, view 2 | other, view 2 |
  | --- | --- | --- | --- | --- |
  | Framing as before (`D012_SPLIT_FRAMING=0`) | 1499 | 1045 | 1321 | 638 |
  | Framing for the half | 313 | 181 | 61 | 126 |
  | Framing for the half, field of view 120% | 311 | 239 | 42 | 107 |
  | Framing for the half, field of view 150% | 130 | 162 | 53 | 124 |

  Camera-relative movement makes the three runs part ways, so the numbers are for the same inputs, not the same
  frames. The captures (`build/port/versus/framing/`) show the camera further back with the fix, and at 120% and
  150% more of the stage with nothing missing or misplaced that they show. The menu row was checked in a run: it
  shows, moves in steps, and writes the key. Not checked: other stages, whether the stage's culling ever drops scenery at
  the top and bottom edges of a wider view, and the frames still outside (mostly player 1's, which jumps and dashes
  more in the route; the chase and special camera, mode 2, has no framing test).

## 7.15 Player 2's chase prompt (29 October 2026)

A player on Reddit: "the Chase 'X' prompt only appears for 1P". Not the command guide's "× : Chase" line (7.11, which
player 2 has had since then) but the big × in the middle of the screen when a chase can be started. Reproduced
(`build/port/versus/bugs/`, the `--chase` route with the cross presses left out so the prompt stays): with player 1
chasing, the × showed on the line between the halves; with player 2 chasing, none. V:

- **What shows it.** The battle's chase manager (`*0x08AB6738`, battle `0x08AB58A4`, run once a frame through
  `0x08AB5534`) makes the × (a sprite of layout 7 or 6 from the list at `*0x08ACBBC8`, main `0x088DAA40`, kept at
  `+0x10`) while one of two checks holds for the player, and lets it go (main `0x088DA060`) when neither does:
  battle `0x08AB5264` (a chase that can be started) and `0x08AB5330` (the player in the chase's first motion, 800).
  It plays a sound and an effect (6, `+0x0C`) with it.
- **Why only player 1.** Both checks take the player from main `0x08842164`: the first fighter whose local flag
  (`+0x5B0` bit 4) is set, always player 1's in versus. Found by making each way of asking for the local player
  answer player 2 in turn: main `0x08889E44` answering player 2, no ×; `0x08842164`, the × for player 2's chase.
  Ruled out on the way: the HUD's action icons (battle `0x089E09C4`, `0x089E0904`, which never ran), the hint picker
  (`0x08ADC770`), the damage numbers' colour (main `0x08858CB8`), the fighter's local-only updates (battle
  `0x08B2D3BC`), and the HUD layouts' parts (only the guide's lines came and went).
- **The port** (`run_chase_local`): an override of main `0x08842164`. When it is asked from either check in versus,
  the check is run again for player 1 and for player 2 (the override answering each in turn; both checks only read),
  and when it holds for player 2 and not player 1, player 2 is the answer, so the prompt is player 2's. Only one
  fighter can be chasing at a time, so the one prompt is enough. Every other caller gets the game's answer.
- **Its place.** The sprite is laid out at the screen's middle, which in versus is the line between the halves. Its
  offset (`+0x10`, 0 as made) is set to −120 or +120 every frame it exists, the middle of the chasing player's half.
- **The chase lines** (reported by the owner after the fix above: the streaks around the × "aren't there for player 2
  and are instead showing on player 1's screen"). They are effect 6 of the system bank (main `0x088A9DE8`), which the
  chase manager plays with the sprite and keeps at `+0x0C`. The effect manager's update places it about 1.3 units in
  front of the on-screen camera, player 1's, every frame: the instance's world matrix (`+0x70`) and two copies of it
  in its particle system (the instance's list at `+0xCC`, the system at the list's `+0x10`, type byte `0x65`,
  matrices at `+0x50` and `+0x110`), which the effect library draws from. So in either player's chase they were in
  player 1's view, and only there. Moving the instance's matrix alone during the second pass changed nothing: the
  library draws from the system's copies. The port (`chase_lines_view1`, `chase_lines_view2`, `chase_lines_back`):
  - the view that is not the chaser's draws without them: the system's bit 0 of `+0x0A`, the bit the game's own
    culling sets through main `0x088A47E4` (main `0x0894D964`), set for that view's draw. Player 1's view is handled
    from the camera's draw task (priority 59000, before the effect draws from 59400), and only when the last frame was
    split;
  - in player 2's chase, view 2 gets all three matrices moved in front of player 2's camera, as far off and turned as
    they were from player 1's (both cameras' axes from their eye, look-at and up);
  - all of it is put back after each view, so the game's update sees only what it wrote.
- `D012_NO_CHASE_PLAYER2=1` leaves player 2 without the prompt (and the × where the game puts it) and the chase lines
  untouched. Without the prompt fix the game never plays the lines for player 2's chase at all, so the lines in
  player 1's view came with the prompt fix.
- **Checked** (MSVC build, `final_*` in `build/port/versus/bugs/`): with player 2 chasing (Bartz's aerial down Brave
  attack, no cross pressed), the × in the middle of player 2's half in both chases of the run; with player 1
  chasing, in the middle of player 1's half; with `D012_NO_CHASE_PLAYER2=1`, none for player 2; the `--chase` route
  with the cross presses (player 2) plays through as before. The chase lines (`lines2_*`, `chase_lines_fix.png`): with
  player 2 chasing, in player 2's half framing the × and none in player 1's; with player 1 chasing, in player 1's
  half and none in player 2's; with `D012_NO_CHASE_PLAYER2=1`, no lines in player 2's chase; the `--chase` route with
  the cross presses plays through. The clang build (llvm-mingw, as the setup builds; `clang_lines_*`) the same: the ×
  and the lines in player 2's half in player 2's chase, in player 1's half in player 1's, and the `--chase` route
  plays through. **Not checked:** a chase started from a wall rush or other launchers, both players able to chase at
  once.

## 7.16 Player 2's Customize (10 November 2026)

A tester, over Parsec on v0.7.0: player 2 cannot customise their character, and the customise button freezes the
game. V unless marked.

**The freeze.**

- Player 2's pick is a "Player Select" grid (header 4, 7.11). Its △ (logical 0x1000) gives the grid's result 5,
  Customize, with no check of the cell. Player 1's grid checks the cell first (menu `0x08A8255C`): no Customize
  on Chaos (0x17), Feral Chaos (cell 0x20), a locked cell (-2) or the random cell (-3), with the "not allowed"
  sound.
- The room's opponent pick update (state 9, menu `0x08A984BC`) takes the grid's results 2 (picked) and 4 (back)
  only, and turns the grid's input off for any result (menu `0x08A80F14(grid, 0)`). After a 5 the room stays in
  state 9 with a deaf grid for ever. The update even has the way on to Customize after a fade (state 10 with
  state 50 next), but nothing starts it.
- Player 2's pick shows no button prompts: the same update hides the room's prompt bar every frame. Player 1's shows
  Set, Look and Customization.
- Reproduced with the fix off (`D012_NO_PLAYER2_CUSTOMIZE=1`, `freeze2/`): △ on player 2's pad, then right, cross and
  circle on player 2's and circle on player 1's. The cursor goes and nothing changes for 2,400 frames.

**How the room goes to Customize.**

- States 50 and 51 take the room down; 52 starts the game's Customize (menu `0x08AF3130`) for the character at
  `+0x8048` and pauses the room's task (main `0x08865184`). Customize's close (menu `0x08A9A52C`) puts the room in
  state 0, which goes straight to the state at `+0x918`. Customize reads logical pad 0, as every menu does.
- Player 1's pick (state 5, menu `0x08A9E0E8`), result 5: the character into `+0x804C` and `+0x8048`, Customize's
  settings made (main `0x0892A13C` on `+0x8060`), flags `+0x91C |= 8`, `+0x918 = 4`, and a white fade (main
  `0x08873D34`, its end menu `0x08A9CEC4` setting flag 4; colour main `0x08873DB0`).
- The setup screen's △: the setup (its state 2, menu `0x08AA58D4`; I, from the frame below) records result 3 at
  `+0x558` of its state and hands it to the room a frame later (its closing state, menu `0x08AA4158`); in a run the
  room's Customize flag came one pad read after the press's. The room (state 13, menu `0x08A9E5E0`) then
  puts player 1's character (`+0x804C`) in `+0x8048`, `+0x918 = 12`, and fades.

**What the port does** (`d012_versus.cpp`; the rules in `d012_versus_rules.cpp`, checked by `d012_tests`):

- **The harness takes overrides in the menu overlay** (`Module::MenuOverlay`, registered each time the menu overlay is
  installed, as the battle overlay's are). The room calls its states through its table (`jalr`), so an override of a
  state takes every frame of it. The earlier menu hooks (7.6) are main functions and stay so.
- **Player 2's pick** (`run_player2_pick`, over menu `0x08A984BC`): before the game's update, △ on a cell player 1's
  pick would refuse is taken off this frame's presses (logical pad 0, pressed at `0x08C15C58`) with the "not
  allowed" sound. After it, a result 5 starts what player 1's pick does, for the cell's character (into `+0x8050` as
  well), with the room coming back to player 2's pick (`+0x918 = 8`). The prompt bar shows the setup screen's set 4,
  "Customization" alone, while the cursor is on a character Customize takes (the room's record of the set shown,
  `+0x81C4`, is -1 to the game's update, so that it leaves the bar alone).
- **The setup screen** (in the pad read): player 2's △, pressed while player 1 is not pressing it, goes into the game's
  pad for that read. If the setup chose Customize from it, the room's Customize gets player 2's character (`+0x8050`
  into `+0x8048`) when the room takes it, before Customize opens. Player 2's △ with a character Customize does not
  take (Chaos, Feral Chaos) plays the "not allowed" sound instead.
- **Whose pad** (`rules::room_pad`): player 2's from their △ on either screen, through Customize and back to where it
  came from; player 1's again on the setup screen. Player 1's own Customize, from either screen, stays player 1's.
- **"Player 2"** in a red plate beside Customize's title while player 2's Customize is up, as on their pick.
- `D012_NO_PLAYER2_CUSTOMIZE=1` leaves all of this out.

**Where the changes go.** Player 2 fights with player 1's saved build for that character (7.12), so player 2's
Customize edits that build in player 1's save, and the game saves it as it saves player 1's own Customize. Both
players on the same character share one build. A save of player 2's own stays out of scope (0.1).

**Checked** (recompiled clang build, local, `build/port/p2cust/`, data `build/port/data-p2cust`, a copy of
`data-versus-test`; each route presses player 1's buttons on pad 1 only and player 2's on pad 2 only;
`D012_TRACE_RECORDS=1` logs the records' sets). The final build ran both routes again from a fresh copy of the save
(`final_pick2`, `final_setup`), with the same results:

| Run | What it showed |
| --- | --- |
| `pickfull2` | Player 1 Vaan, player 2 Lightning. △ on player 2's pick: Customize for Lightning, with "Player 2" (`pickfull3`). Player 1's SELECT there did nothing; player 2's opened the set list, and Set B was chosen (Lightning's record: set 1). Circle: back on player 2's pick, "SET: Set B", the "Customization" prompt. The battle: "player 2's 31 from player 1's save: level 1, set 1" |
| `setupfull2` | On the setup screen player 2's △: Customize for Lightning, not player 1's Vaan. Player 1's SELECT did nothing, player 2's changed the set; back on the setup screen. Then player 1's △: Customize for Vaan, where player 2's SELECT did nothing; back. The battle with player 2's new set |
| `refuse1` | Player 1's own Customize from their pick: player 2's SELECT ignored, back to player 1's pick. Player 2's cursor on the random cell: no prompt; △ refused with the sound, and the pick goes on; player 2 picks Laguna |
| `stock1` | A stock Quick Battle (versus not chosen): "CPU Select" with no prompts, △ there and player 2's △ on the setup screen do nothing, player 1's Customize as before |
| `freeze2` | The freeze, with `D012_NO_PLAYER2_CUSTOMIZE=1` |

Not checked:

- Real controllers (only SDL virtual pads), the Steam Deck, the Linux build.
- Customize's other pages (equipment, abilities and the rest) on player 2's pad: only the set list was used, and the
  Abilities page opened.
- Player 2's pad lost in Customize: as on player 2's pick, the game waits for it, and player 1's pad does nothing
  there.
- Whether the button symbol on player 2's prompt follows player 2's controller type (button prompts) or player
  1's.
- The differential test (`D012_DECOMP_VERIFY=1`) on a build with the Battle Mode row: in one run the start menu
  stopped on a white screen before Quick Battle, with the row made twice (its hooks also ran in the test's copy of
  the game). Not this change's; not looked into further.

## 7.17 The row after a Battle Mode destination (10 November 2026)

A tester: the versus row "sometimes disappears" after Quick Battle (1-on-1) against the CPU or Quick Battle (Party).
It went every time the menu came back from a Battle Mode destination, and came back when Battle Mode was left and
opened again.

- **The cause** (V). As the start menu begins (`menu:0x089E4328`), after the row is made (the text attach calls at
  `0x089E44D0` to `0x089E4524`), its only call to `0x089E5A04` (at `0x089E4550`) brings back the submenu the menu was
  left from (`state+0xA2C`: 1 Battle Mode, last row 2 or 3 by `state+4 & 0x10`; 2 Communications, last row 4; 4,
  last row 1 or 0 by `& 0x80`). It sets that submenu's cursor through `main:0x088D46E4` on the row saved at
  `0x09B6D834`, which Battle Mode's handler stores for every row chosen, the versus row too. Then `0x089E23C8` shows
  the submenu, `0x089E2A24` swaps the help and `0x089E2AEC` puts the hand on the row. The port's cursor hook acted
  only on the main row's call (`0x089E45E8`), so the menu came back in Battle Mode on the game's own tables.
- **After a versus battle** it was worse: the saved row is the versus row's index, 3, and the game's rows table has
  Labyrinth there (the fourth row, hidden with three rows). The hand pointed at an empty slot under Arcade Mode, with
  Labyrinth's help and name showing. Choosing it was not tried.
- **The fix** (`run_cursor`): the hook also acts on the call from `0x089E5A04` to `0x089E5C18` when `state+0xA2C` is
  Battle Mode: one more row, and the row's tables, before `0x089E23C8` shows the submenu. Both calls take the same
  branch, so a second versus row changes them in one place.
- **Checked** (clang build, data copy `build/port/data-versus-rowrestore` of `data-versus-rows`, three rows unless
  said; captures, logs and routes in `build/port/versus/rowrestore/`):
  - Before the fix (`stock_qb2`, `party_old`, `vs_old`): back from a finished Quick Battle (1-on-1) against the CPU
    and from a finished Quick Battle (Party), Battle Mode had the game's three rows; back from a versus battle, the
    empty slot with Labyrinth's help. Backing out of Quick Battle's Player Select did the same (`explore1`).
  - With it (`qb_fix`, `party_fix`, `vs_fix`, `fix_back`): the row is there in each case, the cursor on the row the
    menu was left from. After a versus battle it is on the versus row, lit, with its help; up and down move the light
    and the help, and the cursor wraps.
  - Four rows (`D012_TEST_FOUR_ROWS=1`; `back4_fix`, `vs4_fix`): five rows after a back-out; after a versus battle the
    cursor on the versus row in slot 0, lit, with its help, and up to Labyrinth with Labyrinth's help.
  - Unchanged: the stock Quick Battle (1-on-1) and Quick Battle (Party), against the CPU with rewards and no split
    view or "versus chosen" in the log; opening Battle Mode from its main row. From a Battle Mode brought back this
    way the versus row turns versus on, backing out of its room turns it off, and Quick Battle (1-on-1) opens the
    stock room (`fix_choose`).
  - Battles were ended with `D012_TEST_LOW_HP` (1 in the stock battles, 2 in versus).

## 7.18 Player vs Player (Party) (10 and 11 November 2026)

The scope of 0.2, built on branch `claude/pvp-party-scope-a3bae5` (off main `a6454fe`, with 7.16 and 7.17). V unless
marked. Runs local, recompiled clang build `tools/local/port/build-d012-party`, data `build/port/data-versus-party`
(a copy of `data-versus-rowrestore`, its save restored before each run), captures and logs in
`build/port/versus/party/`.

**How the game's Quick Battle (Party) goes** (`D012_TRACE_PARTY=1`, new: the character room's states, the start
menu's destination, the battle's FIELD mode and phases, the side set-ups and the battle request, each as it changes):

- Battle Mode's Quick Battle (Party) is destination 3. The character room runs player 1's party in states 16 and 17
  (17 the update, menu `0x08A9ECB8`: the five saved parties, Party A to E; their members, 1st to 5th; then each
  member's job, "Freelancer: no bonus effects" and others), the CPU's party in 18 to 22 (21 the update, menu
  `0x08A98A08`), and the battle setup in 28 and 29 (29 the update, menu `0x08A9F190`). State 19 waits for a fade
  and goes to the state at `+0x914`.
- The setup's "Swap format" is Tournament or Round-Robin. Each fight's row opens a dialog of the game's battle setup
  family (menu `0x08AA9634`).
- The fights are FIELD mode 4, Quick Battle's. The battle request (`*0x089D8508`) has five entries a side: player 1's
  type 0 (their save), the CPU's type 5, built with main `0x088FA2AC` for side 1. The battle overlay stays loaded
  from the first fight to the last. So 1-on-1's player 2 works in every fight unchanged: the AI mode made player
  2's, the build from player 1's save (7.12), the split view, player 2's cursor, prompts, guide and chase, no
  rewards, and the save guard (kept at the first fight's phase 0, put back at each save and when the overlay goes).
- After each fight: phase 14, the menu after player 1's defeat ("Proceed to next battle", "Return to Battle Setup"),
  or 16, after player 1's win or after the last fight, which goes on by itself (17, then the next fight's 0). After
  the last fight the battle overlay goes and the final results are the menu overlay's ("Tournament, Party A 0 - 2
  Enemy Party, DEFEATED..."); then the setup again. "Return to Battle Setup" (from a 14) takes the overlay away too,
  without results. The VS screen before each fight ("Round 2", the two fighters, their jobs) is the battle overlay's.

**What the port does:**

- **The rows** (`d012_versus_menu.cpp`). "Player vs Player (1-on-1)" (the old row, renamed) and "Player vs Player
  (Party)", parts 71/72 and 73/74, after the game's rows. Both are row type 19 (type 4, tried first, is a main-menu
  row the game enables from the save), so the help line's swap of text 0 is told apart by the cursor's row: a show
  lights the row the cursor is on; a hide puts out every versus row but the one the same swap has just lit (the
  cursor still names the old row when Battle Mode is left). The menu's texts array has no free id for the Party
  row's two labels, so they are texts of the port's own, shown and hidden with the 1-on-1 row's labels and placed
  on their parts whenever the menu places the rows' texts (a text takes its part's place once, main `0x088D4584`).
  With four game rows the Party row and, on it, the hand pointer (the hand is attached again every frame from menu
  `0x089E1E5C`) are put one row below slot 0, carried on from slots 1 and 0. Chosen, the Party row leaves for
  destination 3 with versus on; `versus::party()` is versus with that destination.
- **Player 2's party.** The game's pad read gets player 2's pad in states 18 to 22 (19 only on the way in), as in 8
  to 11 for 1-on-1 (`d012_versus_rules`, tested in `d012_tests`). The "Player 2 Select" plate covers the party grid's
  "CPU Select". The pick's "Create a party to fight. *Set CPU strength and levels on the next screen." is reworded as
  the player's own "Please choose a member. A party can consist of one or more members." (below).
  - Tried and dropped: making player 2's grid a player's (kind 1, menu `0x08B2B824`). It brought "Player Select",
    the player's wording, Customization and the job step, but it is player 1's saved parties' grid: player 2's
    members went into player 1's Party A.
- **A fight's settings.** The dialog's offline layout (`0x08AB02B0`) has Stage, Strength (CPU), Level (CPU), Type
  (CPU), Rules and a hidden Judgment. Each frame as it attaches its parts again (main `0x088D3F00` from menu
  `0x08AA9898`), the three CPU rows' parts are hidden and its cursor (`+0x5CC` of its work area) is given rows 1 to
  3 to pass over (the game's cursor skips the rows listed at its `+0x28`, count `+0x1C`, main `0x088D3558`). Stage
  and Rules stay, with a gap between them. The online layout (Stage, Rules, Judgment) is chosen by an online flag that
  some 30 places read, so it is not used. (Layout `0x08B2F564`, which looked like the dialog in a first trace, is the
  party picks' list of slots, 1st to 5th.)
- **Player 1 and Player 2.** "Enemy Party" is a message in a table that stays loaded (`0x098F9B70` here); while a
  party versus lasts it reads "Player 2" (the message's own bytes, its byte count kept, put back afterwards if they
  still read as written). Player 1's side is their party's name: in the battle request (each side's `+0x4C`, 14 UTF-16
  units; the CPU's empty) and a copy the room makes in the block after the side set-ups (`0x09AFDFB4` here), which
  the first fight's VS screen reads. Once the room has made the request, the request's two names are written as
  "Player 1" and "Player 2" and the copy as "Player 1" (put back when versus is over). So every fight's VS screen and
  the final results say Player 1 and Player 2. The messages are found by their English words; in another language
  they stay (three searches, then no more).
- **The banners.** Each fight's "Player 1 wins" / "Player 2 wins" / "Draw" as in 1-on-1, until the battle goes on
  (phase 17), so not on the next VS screen. The 1P / 2P tags only while a fight is played. A tally counts each
  fight's winner; when the battle overlay goes after a phase 16, the party battle is over, and its winner is shown
  under the final results' score: the other side if one side lost every member's fight (Tournament), otherwise the
  side with more wins, or "Draw" (Round-Robin).
- **A controller lost between fights.** The notice shows on the menu, the VS screen and the Opponent Info; when the
  next fight starts (player 1's fighter played) with it still gone, START is pressed for the lost player 45 reads
  later, once the fight takes it, so the fight opens paused as a loss in a fight does.
- `D012_TEST_LOW_HP=3` (new) lowers both fighters' maximum HP, so either side's HP attack ends a fight.

**Checked** (live runs driven through `D012_INPUT_LIVE` with scratch scripts `drive.py` / `live.py`; parties of two:
player 1 Lightning and Vaan from Party A, player 2 Lightning and Laguna):

| Run | What it showed |
| --- | --- |
| `menu3`, `fin_four` | Three game rows: both rows, each lit with its own help; the wrap; the Party row opens Quick Battle (Party). Four rows: the Party row and the hand below the 1-on-1 row |
| `party2b`, `live2` | Player 2's pick on controller 2 only, two members; player 1's saved Party A unchanged; the setup with both parties |
| `live6`, `live8`, `live9` | Tournament: fight 1 player 2, fight 2 player 1 (the battle goes on by itself), fight 3 player 2; every VS screen "Player 1" / "Player 2"; the final results "Player 1 1 - 2 Player 2", DEFEATED and "Player 2 wins"; then the setup again |
| `live8` | Controller 2 pulled at the menu after fight 1: the notice there and on the Opponent Info, fight 2 opened paused with the notice, and resumed with player 2's START once it was back |
| `live10` | Round-Robin, 1 - 1: the game's DRAW and the banner's "Draw" |
| `dlg1`, `live9` | The fight dialog with Stage and Rules only; down and up go between them; Rules still changes (Official brings the setup's "View Ruleset") |
| `vs1check` | The first fight's VS screen: "Player 1" against "Player 2" |
| `fin_vs1`, `fin_stock` | Unchanged: 1-on-1 versus (player 1 wins; leaving Battle Mode from the versus row leaves the main menu's own help, and coming back lights only the cursor's row); the stock Quick Battle (Party) against the CPU, "Party A" and "Enemy Party", the red CPU plate |

**Not built, from 0.2:**

- **Player 2's Customize on their party pick.** The pick's update takes a Customize (its result 3) as player 1's
  does, but the CPU's party grid (kind 3) never gives one, and its character cursor is not the room's character grid
  (`+0x92C` is empty here) nor anything found in the party grid object or the room's work area. Without the
  character under the cursor the port cannot start it. Player 2 can still customise a character from the 1-on-1
  picks; the build is player 1's for both modes.
- **"GUEST" on the setup's right plate.** Its red "CPU" is not a message (every "CPU" among them is part of a longer
  one), so it is a picture of the setup's layout, not found.

**Not checked:** a party of three to five; parties of different sizes; Round-Robin with a winner; "Return to Battle
Setup" between fights and a rematch after one; player 1's controller lost between fights; the game in another
language (the messages stay worded for the CPU); the Steam Deck. The setup's banner still shows player 2's members as
"Lv???" (the CPU's level, Auto): their level is player 1's record's, as the VS screen and the Opponent Info show.

## 7.19 Player 2's freerun markers (11 November 2026)

The owner, testing the party build: "Wall running does not seem to work on Player 2". V unless marked.

- **The wall run works for player 2.** Freerunning (triangle by a wall, a rail or a ledge) takes the map action
  that the fighter update (battle `0x08B37604`) finds for **every** fighter each frame: battle `0x08ACC874` keeps it
  at fighter `+0x6E0` (-1 none, 0 a wall, 1 and 2 rails and ledges, 3 a held one), and triangle starts it (battle
  `0x08ACBD58` from the input step `0x08B3526C`; a wall is state 0x0C, a rail 0x0D). Traced on Old Chaos Shrine
  (`D012_TRACE_VERSUS` now prints both fighters' map action, state and local flag): player 2 by the hall's wall,
  action 0, triangle, state 0x0C, from height 0 to 23, as player 1's run up the same kind of wall.
- **What player 2 lacked: the markers.** The fighter's local-only update (battle `0x08B2D3BC`, vtable `+0x34`, run
  for both fighters) runs two helpers only for the local fighter (vtable `+0x144`, fighter `+0x5B0` bit 4): battle
  `0x08ACBF20`, the yellow arrows at the map action that show where triangle freeruns (an effect kept at `+0x738`,
  with option 6 on), and battle `0x08ACF6B4`, the blue pointer toward the opponent at the fighter's shoulder (an
  effect at `+0x760`, option 8). Player 2 had neither, and player 1's showed in player 2's half too.
- **The port** (`d012_split_view.cpp`, `run_local_update`, `markers_view1`, `markers_view2`):
  - an override of `0x08B2D3BC` makes player 2's fighter local for that update only, so the game makes and moves
    player 2's arrows and pointer as it does player 1's;
  - each player's two effects are left out of the other player's half: the hide bit (bit 0 of `+0x0A`) on every node
    under the effect's library object (effect `+0xCC`, its `+0x10`; main `0x0894D964` walks them the same way), set
    before the view and put back after it;
  - player 2's are shown in player 2's half: the effect update culls every effect against the on-screen camera,
    player 1's (main `0x088A6DA0`, the same bit), so player 2's markers were hidden there (the trace showed their
    nodes' flags 0001).
  - `D012_NO_MARKERS_PLAYER2=1` leaves them as they were; `D012_TRACE_MARKERS_FREERUN=1` traces both fighters'
    actions, effects and hide bits every 60 frames.
- **Checked** (party fights, `build/port/versus/party/wall*`): player 2's pointer at their shoulder in their half
  and their yellow arrows beside them (`wall10/m2`); neither in player 1's half, and player 1's not in player 2's
  (`wall8`, `wall10`); player 1's own unchanged. A 1-on-1 versus fight to "Player 1 wins" and a rematch (`reg_vs2`)
  and the stock Quick Battle (Party) against the CPU (`reg_stock2`, player 1's arrows and pointer, no versus lines)
  as before. **Not checked:** `D012_NO_MARKERS_PLAYER2=1`; real controllers; a marker over a wall in player 2's
  half (the arrows seen were a rail's).
- **Later (7.21, issue 25):** player 2's arrows are left out again (two fighters' arrows handed one effect back and
  forth); player 2 keeps the pointer. Player 1's markers are no longer hidden in player 2's half: hiding them for
  the second pass filled the effect library's heap until hits drew nothing.

## 7.20 The owner's party session: the final blow, the menu after each fight (11 November 2026)

The owner, playing the party build: player 2's side of the HUD went during the slow-motion final blow when player 2
won; a faded overlay at the final blow played across the middle instead of in each half (in 1-on-1 too); and player
2's forfeit went straight to the next fight while player 1's brought the menu. The owner chose the menu after every
fight. V unless marked.

- **Player 2's HUD.** From the final blow the HUD lays out the local fighter (`+0x5B0` bit 4) on the left and the
  other one on the right, without its portrait and gauges when that is player 1's. Player 2's fighter was made local
  at the final blow for the rest of the battle (7.11), so player 2's plate moved left and the right showed only player
  1's Brave and 0 HP. Battle `0x08B09D88` keeps its victory-or-defeat choice in the flow (`+0x0C`, with the voice and
  the phase), so player 2 is now local for that call only, player 1 again until the white flash (phase 8, the HUD
  gone), and player 2 from then on for the victory pose and the results (`ending_local`). Checked: player 2's final
  blow and replay with player 1's plate red at 0 HP on the left and player 2's whole plate on the right, the mirror of
  player 1's (`build/port/versus/party/fb3`); player 2's VICTORY, "Player 2 wins" and the menu; the same in 1-on-1
  (`v1`).
- **The winner forgotten between fights.** `player2_won` was cleared only when a battle overlay first got its split
  task, so after a win of player 2's the next fight (a party battle's, or a 1-on-1 rematch) kept it: no command guide
  for player 2 (`guide_for_player2` is skipped once it is set) and no hand-over at player 2's next win. It is now
  cleared when the phase goes back to 0. Checked: player 2's guide line in the rematch after player 2's win (`v1`).
- **The menu after every fight.** The battle update (main `0x0888C048`) passes the menu flag to `0x08B09D88` (a3, kept
  at flow `+0x10`; 0 goes on by itself, phase 16, else the menu, phase 14). In a party battle (the request
  `*0x089D8508` with first byte 1; FIELD `+0x740` is 0 here) it is set only when player 1 lost and main
  `0x0891BDFC(request, side)` says the battle goes on (the other side has a member left; in a Round-Robin, no
  majority yet). Player 1's wins never had the menu. After the call, when the flow's winner (`+0x20`, a forfeit's
  too: the battle state holds none then) is player 1's, the port asks the same for player 1's side and sets the flag.
  Checked (`mn4`): player 2's forfeit in fight 1, "Player 1 wins" with the menu; "Proceed to next battle", player 1's
  Lightning against player 2's second, Laguna; player 1's win of that last fight, no menu, the final results 2 - 0.
- **The faded overlay** (not fixed). It is the final blow's zoom blur: each pass draws the frame into a 256x128 copy
  (`0x417C000`, and `0x418C000` back to back) and draws that copy back over the screen as a fan of 30 vertices. In
  the second pass the haze covers view 2 only up to x 256 (screen x 480 to 752; with player 1's from x 224 it looks
  like one square across the middle). Leaving task 85000 (main `0x0888B9EC`, the screen filter manager
  `*0x08B54330`, whose active filter's draw is empty; it disables every GE state but depth test, blending and
  texturing) out of the second pass removes the band, and so does `D012_NO_TARGET_DRAWN_AREA=1` (each half then has
  its own haze). So the renderer's choice of target for that copy in the second pass (PortableKit
  `find_framebuffer_texture()`, the drawn-area rule of patch 0044, graphics-triage.md) is where it goes wrong. That
  switch is not a fix: the water sphere needs the rule. Ruled out on the way: the banner element, every HUD layout,
  the screen tints (`0x08AEEE0C`, tasks 69650 and 100100), the alpha screen (86000), effects following a fighter or
  the camera, frame-buffer snapshots. `D012_SPLIT_ONLY`/`D012_SPLIT_SKIP` bisected it to 85000.

## 7.21 Issue 25: player 2's winning words, the vanishing effects (15 November 2026)

Issue 25 (v0.7.1, split screen): when player 2 won, player 1's win quote played (Garland with Lightning's voice);
and Garland's hit effects, and their sounds, stopped after a while. Both came from v0.7.1. Two sessions worked on it
the same day (the effect-heap traces below come from the second). V unless marked.

- **The winning words.** Reproduced with Lightning (player 1) against Vaan (player 2), player 2 winning: v0.7.0
  played Vaan's `va_battle_110` ("Huh? That's all?"), v0.7.1 Lightning's `li_battle_109` and `li_battle_110` under
  Vaan's victory pose, the line number right for the winner but the speaker player 1's. Clips named by Japanese voices
  with `D012_TRACE_VOICES=1` (the hash of the name the game asks for, against the package's name list) and by
  transcribing both characters' battle clips.
- **Where the words come from.** The winner decision (battle `0x08B09D88`) asks for the ending's sound (battle
  `0x08B097D0` on flow `+0xA4`: the jingle, won or lost). A step of that request (battle `0x08B0998C`, from its state
  table) starts the jingle, then loads the words (battle `0x08B09B04`): the player's fighter (main `0x08889E44`),
  its victory or defeat line against the other side's character (battle `0x08B009D4` / `0x08B00A04`), opened as
  `voice/<language>/battle/<name>.at3` (format at `0x08B0CDD8`) and said in the final blow (phase 2, battle
  `0x08B06370` on the fighter knocked out). That runs a few frames after the decision. Since 7.20 player 1's fighter
  is local again by then, so the words were player 1's.
- **The fix** (`d012_split_view.cpp`, `run_player_fighter`): main `0x08889E44` answers player 2's fighter to that one
  call (the one that returns to `0x08B09B20`) when player 2 won. The HUD of 7.20 is untouched. Ruled out on the
  way: player 2 local for the voice call in phase 2 (still player 1's clip), and an override of the step
  `0x08B0998C` (its own unit reaches it too, so the override missed the call that loaded the words).
- **Checked:** player 2's win, Japanese voices: `va_battle_111` read, "Just as expected!" under Vaan's pose, player
  1's plate on the left and player 2's whole plate on the right through the final blow and replay
  (`build/port/versus/issue25/fixjp`; the runs below are beside it). Player
  1's win: Lightning's `li_battle_109`, as before (`p1jp`).
- **The arrows.** 7.19 lent player 2's fighter the local flag for the local-only update, so the game's freerun arrows
  (battle `0x08ACBF20`) ran for both fighters. Each time a fighter's arrows move on (another wall or rail, or a step
  of 1 along it) the helper lets its effect go (main `0x088A6CB8`, mode 8: an 8-frame fade) and makes another (main
  `0x088A9DE8`). In v0.7.1 the two fighters' arrows came to hold the same effect: in a 12-minute fight 26 times, even
  16 units apart; with `D012_TRACE_EFFECT_POOL=1` (new), a 5-minute fight had 60 effects made while a marker still
  held them (the trace stops naming them at 60), 57 of them arrows and 3 other effects (battle `0x08AC0750`). The
  holder then moved and let go an effect that was no longer its own. Player 2's arrows were left out at first
  (edffd27e); they are back (below).
- **Why the arrows shared an effect** (16 November): only with the effect heap full (below). An effect made while
  the library has no room gets no instance (main `0x088A68FC`, state 2), ends at its first update (main `0x088A754C`
  sets bit 2 of `+0xDC`) and is freed by the group update (main `0x088A9C18`, then `0x088A68B8` and `0x088A7E48`, the
  handles' stack), while the helper still holds it. The stack hands the last handle back first, so the other
  fighter's next arrows got it. The game alone can do the same (once in five minutes in one leaking run, to another
  effect). In the same fight with player 2's arrows on and nothing hidden by the bit: none shared in 150 s
  (`b_unguard`); with the v0.7.1 hide forced on (`D012_TEST_MARKERS_BIT=1`), 47 (`c_bit_unguard`).
- **The fix** (`run_freerun_arrows`, `drop_stale_arrows`): before each fighter's arrows helper, and before player 1's
  view, an effect at `+0x738` that is no longer that fighter's (back on the handles' stack, ended, made again for
  another effect, or made again more recently for the other fighter's arrows) is let go of, with `+0x740` at -1 so
  the helper makes a new one, as it does after letting one go. In versus only. With the v0.7.1 hide forced on, none
  shared and 60 let go, every one back on the stack (`c_bit_guard`; with the heap full, the helper then tries again
  each frame, so the library refuses more); in the fights without it, none let go. Player 2's triangle never needed
  the arrows (7.19); player 2 has them again. `D012_TEST_ARROWS_UNGUARDED=1` leaves them as the game has them.
- **The vanishing effects** (the owner's video: Onion Knight's Thunder hits land, the orbs never show). The effect
  library keeps its own heap (256 KiB, 4,096 handles, at `0x09BD6AF0`; main `0x08971134` asks, `0x08971010` gives
  back). Once full, the library makes no new effect systems (main `0x08941914` below 0): effects still run, with
  their hits, and draw nothing. The handle and instance pools (64 each, main `0x088A7DBC`, `0x088A4F48`) never ran
  out. What filled the heap were blocks from main `0x0894CF98` (400 bytes) and `0x08945BEC`, never given back.
- **The cause: player 1's markers hidden in player 2's view.** 7.19 leaves each player's markers out of the other's
  half by setting the hide bit on their nodes before that half and putting it back after (`markers_view1`,
  `markers_view2`, `markers_back`). Player 1's pointer and arrows are drawn in the first pass and hidden for the
  second; with that, the library kept a block of its heap each frame. Player 2's markers hidden for the first pass
  and shown for the second do not do it. Fading them out instead (main `0x088A4760`, colour 0) does not take
  effect within the frame: the library uses the colour it had.
- **Measured** (Onion Knight against Kain, the bot, `D012_TRACE_EFFECT_POOL=1`, which now also follows the pools,
  the heap, its refusals and the blocks in use by who asked; every run the same fight, the fighters' places matching
  frame for frame): as released 94 KiB at 40 s, full at about 70 s, 50 refusals by 80 s and 365 by 100 s
  (`heap_split`); without player 1's markers hidden in view 2, 24 KiB at 40 s and 19 KiB at 150 s, none refused
  (`heap_final`); with no markers for player 2 at all (`D012_NO_MARKERS_PLAYER2=1`) 22 KiB (`heap_nolend`). Still
  leaking: player 2's pointer woken after the cull against player 1's camera, player 2's markers shown in view 1
  too, player 2's markers not shown in view 2, the pointer's calls (place, colour) left out, the pointer at player
  1's shoulder, no pointer effect for player 2, the pointer let go and made again, the flag lent for the pointer
  alone. A first reading blamed player 2's pointer: the runs without it had been fought on another stage (the
  route's stage pick had missed), so they were not the same fight. The library's heap is rebuilt when a battle
  starts (battle `0x08B34DA8`, main `0x088A5D78`), so each fight began clean (not traced).
- **The first fix** (`markers_view2`, 48853a31, the default until 16 November, now `D012_MARKERS_OWN_VIEW=0`): player
  1's markers no longer hidden in player 2's view, as before 7.19. Player 2's are left out of player 1's view and shown
  in player 2's. Checked: the fight above, hit sparks, criticals and Bravery Breaks drawn to its end (`heap_final`).
- **Each player's markers in their own view, without the leak** (`markers_park`; opt-in at first as
  `D012_MARKERS_OWN_VIEW=1`, the default since 16 November). The effect update's cull (main `0x088A6DA0`) takes an
  effect out of view with three calls on its instance (effect `+0xCC`): main `0x088A47E4` with 0 (the nodes' hide bit,
  through `0x0894D964`, whose flag 1 clears it), `0x088A483C` with 1 and `0x088A4894` with 0; back in view with 1, 0, 1.
  Player 1's markers in view get the out-of-view calls before player 2's view and the in-view ones after it. The bit
  alone was what leaked; the other two calls go with it in the game's own culling. Checked, the same fight frame for
  frame (`c_default`, `c_ownview`, `c_bit`): 24 KiB at 40 s by default and with this, 94 KiB with the bit
  (`D012_TEST_MARKERS_BIT=1`, the v0.7.1 hide, kept to test). Standing on Old Chaos Shrine, player 1's arrows show in
  player 1's half and not in player 2's (`vown`; by default they show in both, `vdef`). A 150 s fight with it: 19 KiB,
  none refused (`own_long`). Player 2's markers the same way: below.
- **Player 2's markers the same way** (16 November). Player 2's markers were left out of player 1's view by the bit and
  shown in player 2's by clearing it. With player 2's pointer alone that did not leak: the cull against player 1's
  camera mostly had it out of view already. With player 2's arrows on again it did: 164 KiB at 150 s and climbing
  (`a_guard`). Now player 2's markers in view get the out-of-view calls before player 1's view (`markers_view1`,
  `markers_park`), and those out of view (the cull is against player 1's camera) the in-view calls before player 2's
  view (`markers_view2`, `markers_unpark`), each put back after. The cull makes its calls every frame and keeps nothing
  of its own, so the root node's hide bit tells where an effect stands. Checked, the same fight frame for frame as
  `own_long`: with player 1's markers in both halves and left out of player 2's, 19 KiB at 150 s, none refused, the same
  curve as with player 2's arrows left out (`b_default2`, `b_own`). Standing on Old Chaos Shrine, each player's arrows
  show in their own half; player 1's also show, far off, in player 2's unless they are left out of it (`vdef2`, `vown2`;
  `evidence/arrows-default-vs-ownview.png`). Not checked: the pointer seen in a half (it shows only with the opponent
  far or out of sight), real controllers.
- **Each player's markers in their own half by default** (16 November, the owner's choice once both players'
  arrows worked): player 1's markers are left out of player 2's half as player 2's are out of player 1's.
  `D012_MARKERS_OWN_VIEW=0` shows player 1's in both halves, as 48853a31 did. Checked, standing on Old Chaos Shrine:
  with no switch each player's arrows show in their own half only; with `D012_MARKERS_OWN_VIEW=0` player 1's also
  show in player 2's (`vnew`, `vold`). Its fights are `own_long` and `b_own` above.
- **Earlier misreadings:** the "wake" first tried for player 2's pointer (0, 1, 0 after the cull) is the
  out-of-view state; it parked the pointer. It changed nothing. Player 1's arrows once seemed to have no node tree at
  `+0xCC`; that was in leaking runs, where arrows made with the heap full have no instance, and they are left out of
  player 2's half (`vown`, `vown2`).
- **Open:** every effect is still culled against player 1's camera only, so player 2's half can be missing an effect
  player 1's camera cannot see.
- **Test tools** (in `build/port/versus/issue25/evidence`, not tracked): a live-input bot that steers both players
  at each other from the `D012_TRACE_VERSUS` positions (the lock-on camera looks at the opponent, so "forward" is eye
  to opponent) with Bravery attacks in range, jumps for a step and an unstick; `D012_TEST_UNLOCK_FIGHTERS=1` for
  Garland. Live-input lines must end in LF alone: CRLF made every button "unknown". `bisect.sh` (55 s) and
  `bisect150.sh` (150 s) fight Onion Knight against Kain and print the heap's use; Old Chaos Shrine starts player 1 at
  (-7, 0, 9.5), and the route's stage pick lands elsewhere about half the time, so they try again.

## 8. For later: two copies over the game's ad hoc versus

The owner wants this route for online play and matchmaking, much later. What was found:

- Dissidia 012 has human against human battles over ad hoc (Communication Mode, FIELD mode 5, `menu:0x08AB753C`).
  Each PSP draws its own player's camera and HUD. The game sends 16 bits of pad a frame per player and waits until
  every player's word for the frame has arrived, then injects them into `raw[i]` (`0x0890D664` sender,
  `0x0890CE58` / `0x0890D090` pack and unpack, `0x0890C640` inject mode on). V.
- Two copies of the same build compute identical floats, so they should not desync. Against a real PSP the VFPU and
  PRNG differences in the [gap analysis](portablekit-gap-analysis.md) (section 3) matter.
- PortableKit has PDP, PTP, adhocctl, discovery and a built-in server (`host/adhoc/`), and expects several copies on
  one machine. Missing: the 10 `sceNetAdhocMatching` functions. Its server listens on every interface, which pops the
  Windows Firewall prompt.
- The 16-bit packet carries the left stick as 8 directions only, so online play would be digital unless both ends
  change the packet ([pad-module.md](../research/pad-module.md) section 6).

**The rows' labels moved out of the menu's array** (2026-11-15). Menu text 0x50 is the start menu's notice: when
mail arrives, `0x089E6248` releases the text in that slot (the 1-on-1 row's label) and makes "Received mail from
moogles!" there, which then showed on the 1-on-1 row, and the menu's end released it a second time. The 1-on-1
row's two label texts are now kept apart as the Party row's are (`0x08800A80`, words 4 and 5 after the help and
the Party row's three): attached to their parts when the rows are made, placed with the rows' texts table
(`main:0x088D44EC`, `place_row_labels`), shown and hidden with the first text of Battle Mode's own table
(`row_labels_follow`), and released by the port after the layouts. The rows' texts table is now Battle Mode's own,
copied.

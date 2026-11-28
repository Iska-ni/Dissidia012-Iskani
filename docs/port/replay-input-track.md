# Replays that play back the port's own input (plan)

> 26 November 2026. A plan, nothing built. Option B of `analog-movement.md` section 8.7: a battle that the game's
> own replay file cannot reproduce is saved together with what the port fed it, so that it replays as it happened.
> "V:" is seen in a run or read in the code, "I:" is inferred.
>
> Decided by the owner, 26 November: option B. Such a replay is saved as a file only the port reads,
> `PCREPLAY.BIN`, in place of the game's `REPLAY.BIN`, so a copy that cannot play it as it happened does not load it
> at all. Every other replay stays a `REPLAY.BIN` that loads everywhere, and replays from a PSP, PPSSPP or an older
> port always load and play (3.2, 3.6). This replaces an earlier plan of the same day (a side file `PCINPUT.BIN`
> beside `REPLAY.BIN`, with a marker in the native data); 3.2 says why.
>
> The replay map of 27 November (`docs/research/replay-module.md` and `include/main/replay_types.h` on branch
> `claude/game-decompile-speedup-bbc65d`) is folded in: the file's layout, its key, the clocks and the order in a
> frame (sections 2, 3.1 to 3.3). Step 1 is done. Section 4 is the implementation plan (27 November): no more
> mapping or decompiling is needed to start.

## 1. Why the port's data carries more than the left stick

A saved replay keeps 15 bits a frame for each fighter: D-pad, the four stick directions past 100 of 127.5 on an
axis, the face buttons, L, R and SELECT (`docs/research/pad-module.md` section 6). The port feeds a battle three
things those bits do not hold:

| What the port feeds | Recorded natively | Plays back |
| --- | --- | --- |
| The analog walk (`D012_SMOOTH_STICK_BATTLE=1`): the stick's angle, and a walk from 0.23 of the stick | Only the eight-way bits | A different fight (V: `analog-movement.md` 8.2, apart at moving frame 31) |
| The camera follow's dead zone (section 7 there), on for a fighter the stick steers | Nothing | A different camera, and the walk is relative to it (I) |
| The right-stick and mouse camera, **on by default** | Nothing | A different fight (V, below) |

**The right-stick camera breaks replays today** (V). An eight-way battle (the default build, analog off), walking
straight forward while the right stick turned the camera, saved and played: the replay matched the battle for 50
moving frames and parted at 51, as the camera turned. The input was "straight up" in both; the direction in the world
was not (`build/port/analog-battle/logs/eightway_rightstick.log`). So any replay of a battle in which the player turned
the camera with the right stick or the mouse already plays a different fight.

So what such a replay must carry is **the port's input track**: everything the port feeds the battle beyond the
native bits. It fixes replays with the right-stick camera whether or not the analog walk is ever on in battle.

## 2. The native replay

All V unless marked.

- **The offer.** Every battle's ending (battle `0x08B07324`) offers "Save Replay" on the PSP's square when the
  Options row Save Battle Replays (option 0x12, default Off) is On; not while watching one (mode 9), not in mode 12
  under a condition (I), and not as such when the replay filled up (`analog-movement.md` 8.2).
- **The recorder and player.** The task "FIELD::ReplayRecordAndPlayTask" (main `0x0888948C`) calls the recorder
  (main `0x088CA680`) or, in mode 9, the player (`0x088CA9A8`) once a frame, on the replay object at battle object
  `+0x7C8` (one static object, at `0x08B99030`). State at replay `+0xBDB8`; the recorder's counts at `+0xA178` (one
  a fighter), its last mask and run at `+0xBDBC`, `+0xBDC4`, and its clock at `+0xBDAC` (every recorded frame). The
  player sets the pad manager's flag bit 0 as it starts; per fighter it keeps the mask being played (`+0xBDCC`), the
  frames left in its run (`+0xBDD4`) and the next record (`+0xBDDC`), and its clock is `+0xBDE4` (every played
  frame; a rewind zeroes it). During playback each fighter's raw pad gets its frame through `RawPad_inject` (main
  `0x08872304`): the buttons, each stick rebuilt as 0, 127 or 254 a side, then a poll, which calls the dead-zone
  routine (main `0x08872138`) with those bytes.
- **The order in a frame.** The pad poll (priority 15000) runs first, then `ExecPadInitByChangeTask` (100), then the
  replay task (300), then the fighters. So the recorder reads this frame's poll, and the player's injection replaces
  it before anything uses it.
- **When it fills.** A fighter's 5,401st record, or a 201st camera event, sets flags bit 0; the ending then does not
  offer the save.
- **The save.** Main `0x0888AD50` copies the replay object into a 60,000-byte save object (battle `+0x7CC`), whose
  `+0x2BA8` is the buffer `sceUtilitySavedata` writes: file `REPLAY.BIN`, 0xBEA0 bytes, save name `Replay` (main
  `0x088B0AF8`), folder `ULUS10566ReplayNN`. On disk it is encrypted as a PSP save is (48,816 bytes: 16 more) and
  listed with its hash in `PARAM.SFO`'s `SAVEDATA_FILE_LIST`. The key is the replay's own, `80176be7…` (main
  `0x089CB708`), not the game data's; the game passes it with every replay request.
- **The load.** A LISTLOAD of `REPLAY.BIN` into a 0xBEA0-byte buffer. The game then checks only the file's first two
  words (1 and 0xBEA0) and copies the data from file offset 0xE8 into the replay object. It reads no more than 0xBEA0
  bytes, and there is no checksum and no version check.
- **The file's plaintext**, from that copy:

| Offset | Size | From the replay object | What |
| ---: | ---: | --- | --- |
| 0x0000 | 8 | | the save code's words 1 and 0xBEA0, checked by the load |
| 0x0008 | 0xE0 | | zeros |
| 0x00E8 | 4 | `+0x0000` | the format word 0x20081106 |
| 0x00EC | 0x22E4 | `+0x0004` | the battle's set-up: the two fighters' 0x1060-byte set-ups, the rest, and the music |
| 0x23D0 | 0x3F48 | `+0x22E8` | fighter 0's records: 5,400 slots of 3 bytes (15 bits + a flag, and a run of up to 255 frames) |
| 0x6318 | 0x3F48 | `+0x6230` | fighter 1's records |
| 0xA260 | 8 | `+0xA178` | the two record counts |
| 0xA268 | 0x1C20 | `+0xA180` | 200 entries of 0x24 bytes (I: the Camera Edit data: two vectors, a float, two halves, four bytes) |
| 0xBE88 | 0x0C | `+0xBDA0` | the camera table's counts: camera data (Camera Edit), recorded camera events, spans |
| 0xBE94 | 4 | `+0xBDAC` | frames recorded (the recorder's clock) |
| 0xBE98 | 4 | `+0xBDB0` | a flag byte, padding |
| 0xBE9C | 4 | `+0xBDB4` | the player's side |

- **Editing.** The replay's pause menu (START while one plays) has Continue, Play to next camera data, Camera Edit
  mode, Play from beginning, Save data, Return to Creation (seen). Only camera data is edited; the inputs never are.
  Save data writes the replay again. V (run): a re-save with no edit writes the same plaintext byte for byte; a
  Camera Edit changes only the camera table and its count.
- **PortableKit's saves** (`host/save_data/savedata_store.cpp`, `save_transfer.cpp`, `host/hle/hle_savedata.cpp`):
  - A save writes the game's file, the icons and `PARAM.SFO` into the folder. It keeps what `PARAM.SFO` already
    lists for other files, and leaves other files in place.
  - A load reads the file the game names. It copies as much of it as the game's buffer holds (`do_load`), so a
    longer file gives the game its first bytes and logs the rest.
  - The hash in the file list is checked only for a file that is listed.
  - Delete removes the whole folder (`remove_all`).
  - Backups, exports, imports and the Android import copy every file of a save folder.

## 3. Design

### 3.1 What is recorded

For each fighter the recorder records (a player's pad, not the CPU's), each frame:

- **the left stick's two bytes** that frame's poll used (the dead-zone override already sees them as its input).

For each fighter's camera, each camera update:

- **the camera input `camera_stick` produced** (`d012_camera.cpp`): the turn and the closer push, and the mouse's
  direct yaw and closer degrees, four floats after the player's camera settings (sensitivity, inversions, dead
  zone). Recording what was applied, not the stick, keeps a replay right when the player changes those settings later.
  In an online battle these are already the same on both copies (they come from the injected pads).

And once, a header:

- format version; the **rules the battle ran with**: analog walk in battle on or off, its dead zone, the follow
  zone's degrees, the right-stick and mouse camera on or off, and a version of the walk and camera maths;
- the key (3.3); each stream's frame count;
- the must-match identity of anything else that changes a battle (a disc mod, Bartz's original moves). Proposed:
  such a battle's replay is a `PCREPLAY.BIN`, and a copy where that identity differs refuses it (3.6).

Each stream is run-length coded (a value and its run), little-endian, the track ended by a CRC-32. Size: a
three-minute battle with both sticks always moving would be about 200 KB; a usual one, tens of KB.

**The clock is the game's.** A frame's index is the recorder's clock (`+0xBDAC`) while recording, and the player's
(`+0xBDE4`) while playing. In the four test files the runs add up to the recorder's clock exactly. A host counter
would drift: restarts, Play from beginning, Play to next camera data and rollback re-runs all move the game's clock,
and a track keyed to it follows them by construction (a rewind zeroes `+0xBDE4`).

**Where the bytes come from.** The recorder reads the pad bits from this frame's poll, which runs before the replay
task. The track's stick bytes are the same poll's (the dead-zone routine's input of that frame), so a frame's bytes
and its bits always belong together.

**Where it stops.** The track stops where the recorder's clock stops. It also stops when flags bit 0 is set (the
replay is full), since the ending then does not offer the save.

### 3.2 Where it is saved

| | **`PCREPLAY.BIN` in place of `REPLAY.BIN`** (chosen) | `REPLAY.BIN` and a side file `PCINPUT.BIN` (the earlier plan) | A longer `REPLAY.BIN` | A file in the port's folder, `ms0/PSP/MODS/replays/…` |
| --- | --- | --- | --- | --- |
| An older port | Does not load it: back at the Creation menu (V, 3.6) | Plays a different fight | Loads the first 48,800 bytes: a different fight (I, from `do_load`) | Plays a different fight |
| A PSP or PPSSPP | Does not load it (V for PPSSPP, I for a PSP; 3.6) | Plays a different fight | Refuses it (I: PPSSPP refused a save only 15 bytes too long, `setup.md`) | Plays a different fight |
| This port, with the port's data lost | Cannot happen: one file | Must find out by a marker in the native data, and refuse | Cannot happen | Must find out, and refuse |
| How the track stays with its battle | One file, encrypted and hashed in `PARAM.SFO` | A key, a marker in unused record slots, the bits check | One file | A key |
| Goes with backups, exports, imports, a copied folder | Yes | Only if the folder is copied whole | Yes | No |
| Goes when the replay is deleted | Yes | Yes | Yes | No: left behind |
| Writes | One, through a PortableKit hook (3.5) | The game's, then the port's | One, through the same hook | The game's, then the port's |

**The file.** `PCREPLAY.BIN` in the replay's own folder, `ULUS10566ReplayNN`:

- **Name.** A PSP name, eight and three upper-case letters. Its 12 characters fit the file list's 13-byte names.
- **How it is stored.** Written by the same save as the game's, encrypted with the replay key as `REPLAY.BIN` is
  (`80176be7…`, which the game passes with the request), and listed with its hash in `PARAM.SFO`'s file list.
  PortableKit's load checks it as it checks the game's file.
- **Plaintext.** First the game's 48,800 bytes, exactly what `REPLAY.BIN` would hold. Then the track of 3.1. The
  game reads only the first 0xBEA0 bytes and checks only the two header words, so it never sees the track (V).
- **When.** Only for a replay that needs the track (3.4). Every other battle's replay is a `REPLAY.BIN`, byte for
  byte as today.

**Why not the side file.** Every copy that ignored the side file (a PSP, PPSSPP, an older port) played the wrong
fight. The port also needed a marker hidden in unused record slots to know a track was missing. With one file, a
copy that cannot play the replay as it happened does not load it at all. The port never meets native data without
its track, and the marker goes.

The cost: PSP and PPSSPP players cannot watch these replays at all, where before they saw a different fight.
Even a `REPLAY.BIN` shows a different fight on the other side after its first seconds, both ways (V, step 7).

### 3.3 How the track stays with its native data

1. **One file.** The native part and the track are encrypted and hashed together. A file that is changed or cut
   short is broken data to PortableKit's load, as any save is.
2. **The key.** A 64-bit hash of the native part's input:
   - In it: the format word and the set-up (0xE8 to 0x23D0), both record arrays up to their counts, the counts,
     the frames recorded (`+0xBDAC`) and the player's side (`+0xBDB4`).
   - Left out: the header (0x00 to 0xE8); the camera table, which a camera edit changes (the 200 entries and their
     three counts, `+0xBDA0` to `+0xBDA8`); the flag byte; and the arrays' unused slots.
   - V (run): a re-save, with or without a camera edit, leaves everything in the key unchanged, so the key survives
     Edit and Save data.
   - Its use: a re-save (Edit, then Save data) hands the port only the game's buffer. The track held from the load
     goes into the new file only if the buffer's key is the track's.
   - At load it is checked against the file's own native part.
3. **Every frame's bits.** The native records keep each fighter's four stick-direction bits for every frame. Those
   bits are a function of that frame's stick bytes (more than 100 of 127.5 from the centre on an axis, by the rules
   in the header). At load, every frame of the track is run through that rule and must give the native bits exactly,
   and the frame totals must agree. One file cannot hold another battle's track, so this is a self-check against a
   fault in the port's own recording or playback.

The camera stream has no native counterpart to check; the file's hash, the key and the CRC cover it.

### 3.4 When a replay is a `PCREPLAY.BIN`

When anything of 3.1 made a difference in the battle:

- a fighter was walked by the port's stick where the bits would not have walked it so;
- the follow zone fed a camera something other than the game would have;
- a fighter's camera took the right stick or the mouse;
- if the proposal of 3.1 is taken, a mod or cheat that changes battles was on.

Otherwise the native bits replay the battle exactly (the D-pad or keys only, no camera turns, analog off). That
replay is a `REPLAY.BIN` that every copy plays.

This is decided from what the port recorded, when the replay is saved. Nothing is written into the game's replay
object or its file.

With the right-stick camera on by default, most battles played with a controller will give a `PCREPLAY.BIN` (I: one
turn of the camera by the stick is enough). A player who wants a replay for a PSP plays with the D-pad and the
camera left alone.

### 3.5 The replay's life

| Event | What the port does |
| --- | --- |
| A battle starts (the recorder's state 0) | The track is cleared and the rules noted |
| Each frame | At each dead-zone call before the game's recorder runs: the call's stick bytes for its fighter, at the recorder's clock. Each camera update: its input, at the same clock (4.1) |
| Rollback (online, or the versus self-test) | Nothing in save states: a restore puts the game's clock back, and the frames run again write their slots again (4.1) |
| Save Replay, or saving over a slot | PortableKit's save asks the port first (the hook below). A replay that needs the track (3.4) is written as `PCREPLAY.BIN`: the game's 48,800 bytes, then the track. Any `REPLAY.BIN` in the folder is removed, with its file-list entry. Any other replay is written as `REPLAY.BIN` as today, and any `PCREPLAY.BIN` is removed, with its entry |
| Edit, then Save data | The buffer's key is the held track's: `PCREPLAY.BIN` written again with the new camera data and the same track (into the new folder, if saved to another slot) |
| Play/Edit Replay Data or Convert to AVI (the load) | A folder with `REPLAY.BIN` only loads as it always has. A folder with `PCREPLAY.BIN`: PortableKit reads it and gives the game its first 48,800 bytes, as it does today for a longer file. The port gets the whole plaintext; the track is checked (3.3) and held for the playback, or the load is refused (3.6) |
| The playback starts (the player's state 0) | The held track attached; its rules apply for this playback, whatever the current settings |
| Each frame of playback | The dead-zone routine, called by the replay's injection with the rebuilt bytes, gets the track's bytes for that fighter and frame instead (and checks the bits again). The fighters' cameras take their input from the track |
| Convert to AVI | The same playback |
| Delete Replay Data | The folder goes, with either file. A replay this build refuses is listed and deleted like any other |
| Backups, exports, imports, Android import | The folder's files go together |
| A PSP, PPSSPP or an older port | A `REPLAY.BIN` plays as today. A `PCREPLAY.BIN` is listed and not loaded (3.6; PPSSPP says "Unable to load data.", V, step 7) |

**Both files in one folder.** The port writes in this order:

1. the new file;
2. `PARAM.SFO`, listing the new file and no longer the other;
3. removing the other file.

So a folder can hold both only after a save cut short, or after a PSP saved over a `PCREPLAY.BIN` folder and left
that file there. PPSSPP does that (V, step 7): its save writes `REPLAY.BIN` and a new `PARAM.SFO` whose file list
names both files, and leaves `PCREPLAY.BIN`. In that case:

- The port reads the file that `PARAM.SFO` lists with a matching hash. In an encrypted save, a file that is not
  listed is not read; PortableKit's load does not check this itself.
- If both are listed and pass, it reads `REPLAY.BIN`, since that is what a PSP writes and the port never leaves both
  on purpose. V with the PPSSPP folder above: the port read its `REPLAY.BIN` (48,800 bytes) and played that battle.

Each case gives a replay that plays as recorded. The worst outcome is the slot's older replay, never a track joined
to another battle.

**The hooks**, none needing the recompiled code regenerated (V):

- **A PortableKit hook on saved files** (new: a PortableKit patch). It is a `GameProfile` field, so nothing about
  Dissidia goes into `host/`, by PortableKit's `AGENTS.md`. It leaves every other game and every other save as it
  is. It has three points:
  - Before `do_save` writes, the profile may give the file another name, add to its data, and name a file it
    replaces. That file is removed, with its file-list entry, after `PARAM.SFO` is written.
  - Before `do_load` reads, the profile may name the file to read in the chosen folder.
  - After a load, the profile is handed the whole plaintext, and may refuse it as broken data.
- **Not chosen, kept as a fallback:** no PortableKit change.
  - On a save, the port's `sceUtility` wrapper points the request at a larger buffer of its own and at
    `PCREPLAY.BIN` for the write.
  - On a load, after a "no data" result, it reads `PCREPLAY.BIN` itself with PortableKit's save code.
  - This means more code in the port, a guest buffer of up to about 250 KB to find, and a copy of how PortableKit
    picks keys.
- `sceUtility` InitStart, Update and GetStatus, wrapped as `d012_mod_abilities.cpp` and `d012_versus.cpp` already
  wrap them, for the refusal's message (3.6). The three wrappers chain; the order is to be fixed and documented.
  **Fixed (step 5):** `d012_hle.cpp` installs the replay's InitStart and GetStatus wrappers after `dialogs::install`
  and before `mod_abilities::install_saves`, so the abilities' wrapper calls the replay's, which calls the earlier
  ones. The replay's only changes a status of 3 to 2 while its message is open, which the abilities' wrapper takes
  for "not done yet" and waits; it never touches a save's data. Update is not wrapped.
- No override of the recorder (`0x088CA680`) or the player (`0x088CA9A8`). The port reads the replay object's state
  and clocks from its dead-zone override and its camera hooks (4.1).
  - Kept as a fallback, if 4.2 shows a need: overrides of both, from the matched C on the decomp branch.
  - Both are called from another generated unit (unit 33 into unit 49, seen in the corpus as
    `invoke_chained_direct`). A registered override turns direct chaining into its unit off, so the calls reach it,
    at a cost to measure.
- The dead-zone override and `camera_stick`, already the port's own. `local_camera` answers for the fighters'
  cameras during a replay that has a track.

### 3.6 What each copy does with each replay

**Decided by the owner (26 November).** No copy plays a replay as a fight other than the one recorded, as far as it
can tell. Replays from a PSP, PPSSPP or an older port keep loading.

| The replay | This port | An older port | A PSP or PPSSPP |
| --- | --- | --- | --- |
| `REPLAY.BIN`: from a PSP, PPSSPP, an older port, or a port battle the native bits replay exactly | Plays as the game does, eight-way, whatever the player's settings; one made on PPSSPP parts from its battle within seconds (V, step 7) | Plays as today | Plays; one made on the port parts from the port's fight (V for PPSSPP, step 7) |
| `PCREPLAY.BIN` | Plays with the track | Listed; choosing it goes back to the Creation menu (V, below) | Listed; "Unable to load data.", back to the list (V for PPSSPP, below) |
| `PCREPLAY.BIN`, damaged | Back at the Creation menu, as for any damaged save (V for `REPLAY.BIN`, below) | As above | Not loaded |
| `PCREPLAY.BIN` of a newer version (3.7), or one whose track fails 3.3 | Refused with a message | As above | Not loaded |

An older port's replay in which the right-stick camera was used plays wrong, and nothing in it can tell; it plays
as it does today.

**What keeps a PSP or PPSSPP replay loading:**

- The hook acts only in a folder that holds a `PCREPLAY.BIN`. A `REPLAY.BIN` on its own takes PortableKit's path
  unchanged, and nothing in this plan refuses it.
- Its playback keeps the port's own input out, so it runs by the PSP's rules:
  - the analog walk is refused while a replay plays (V, `analog-movement.md` 8.6);
  - the right-stick and mouse camera are off during a replay (V: their gate reads the replay flag,
    `right-stick-camera.md`);
  - the follow zone acts only for analog walkers.
- The port reads saves made by PPSSPP and a PSP (`setup.md`: game data saves, since v0.1.1). A replay goes the same
  way with the game's replay key (V for PPSSPP: it loads and plays to its end, step 7).
- Not covered by this plan:
  - that the port's maths plays a PSP-made replay to the same end. It does not, for PPSSPP (V, step 7): the fight
    parts within seconds, likely from the VFPU's maths (I);
  - a battle cheat or mod that is on while such a replay plays (3.1 proposal, section 5).

**An older port (V).** Tested with a copy of the test save in which one replay folder's `REPLAY.BIN` was taken away,
on the build of 26 November (main `7362fa5a`):

- The folder is still listed in Play/Edit Replay Data, because its `PARAM.SFO` is there.
- Choosing it, the load returns no data (`0x80110307`). The game goes back to the Creation menu with the cursor on
  that entry, and shows no message.
- Delete Replay Data removes the folder.
- Evidence: `build/port/analog-battle/logs/no_replay_bin_load.log`, shot `no_replay_bin_back_at_creation.png`.

A `PCREPLAY.BIN` folder looks the same to it, since it reads only the file the game names (I).

**PPSSPP (V, step 7).** It lists the folder by its `PARAM.SFO`, with its title, date, stage and time. Choosing it,
the system's load says "Unable to load data."; Back returns to the list, and nothing else changes. Delete Replay Data
removes the folder. **A PSP (I):** the same system load, so most likely the same.

**How the refusal works.** The hook's after-load point refuses with the broken-data result `0x80110306`. V, with a
damaged replay in a copy of the test save (`build/port/analog-battle/logs/refuse_broken_load.log`, shots
`refuse_*.png`):

- On that result the game goes back to the Creation menu with the cursor on the entry chosen.
- It shows no message, and nothing else changes.
- Play/Edit Replay Data and Convert to AVI behave alike.

So the refusal needs no change to the game's flow:

- The port's `sceUtility` wrapper holds the status at "visible" while its message shows over the list. The message
  is a `d012_dialogs` box, as the Japanese voices' disc picker opens one.
- After the message, the wrapper lets the status finish.
- With no window (scripted runs), the refusal and its reason are logged.

The messages, short and plain (`releasing.md`'s rule for player-facing text):

- A newer version: "This replay was made by a newer version. Update to play it."
- A track that fails 3.3: "This replay can't be played. Its file is damaged."

A damaged file (a hash that does not match) is treated as the game treats any damaged save.

**The other way round.** A `PCREPLAY.BIN` replay never plays on a PSP or PPSSPP: the player sees it listed, and it
does not load.

- Not decided, and recommended: a line in the save's detail text when the file is a `PCREPLAY.BIN`: "Made on the PC
  version; plays only there." The detail text is `SAVEDATA_DETAIL`, shown in the PSP's lists and the port's Load list.
- Not offered: a PSP copy of such a replay, which would play a different fight.

### 3.7 Rules this sets for later work

- Changing the analog walk, the camera follow or the right-stick camera's maths changes how old tracks play, so each
  such change bumps the rules' version. A build keeps playing every older version's tracks the old way. A version it
  does not have (a newer build's) is refused (3.6).
- Nothing may change how a `REPLAY.BIN` loads. The port never writes a `REPLAY.BIN` of a battle the native bits do
  not replay.
- Anything new the port feeds a battle (the half-push bits of 8.7 (b), tilt, touch) goes into a recorded stream or
  the rules.
- Online, both copies record the same track (the injected bytes and the camera inputs agree on both), so either
  player's saved replay plays.

## 4. Implementation

No more mapping or decompiling is needed to start. The map gives every address and field the work uses. Three
things are left to see, and the first traces of steps 2 to 4 show them (4.2).

### 4.1 Where the code goes

With the map, the port can do without the two overrides 3.5 first planned, of the recorder and the player. It reads
the replay object's state and clocks, and works from the dead-zone override and the camera hooks it already has. That
also leaves the direct calls into unit 49 as they are, so there is no slower call to measure.

| Piece | Where | What it does |
| --- | --- | --- |
| The replay object | `port/decomp/replay_types.h`: the fields the port reads, from the decomp branch's `include/main/replay_types.h` | The replay at `0x08B99030`: state `+0xBDB8`, clocks `+0xBDAC` and `+0xBDE4`, the record counts and arrays, flags `+0xBDE8`. FIELD `*(0x089D6A10)`: mode `+0x4C`, fighters `+0x38` |
| The track's format | new `port/host/d012_replay_track.cpp`, `.hpp` | The header, the streams, the CRC, the key, the bits check and the test of 3.4: plain functions on bytes, with no guest access |
| Recording and playback | new `port/host/d012_replay.cpp`, `.hpp` | The track being recorded, the track held from a load, and the hook's Dissidia side (3.5) |
| The left stick | `d012_decomp_pad.cpp`: `run_dead_zone_smooth` and `walk_stick` | Hands each dead-zone call to `d012_replay`, which records its bytes, or swaps in the track's during a playback |
| The camera | `d012_camera.cpp`: `local_camera` and `camera_stick` | Hands each result to `d012_replay`, or takes the track's during a playback |
| The files | PortableKit: `profile.hpp`, `hle_savedata.cpp` (`do_save`, `do_load`), `savedata_store` | The three hook points of 3.5, removing a file with its list entry, and the list's names. A new patch in the series |
| The refusal's message | the port's `sceUtility` savedata wrappers, `d012_dialogs` | 3.6 |
| Tests | `port/tests/d012_tests.cpp`; PortableKit's `savedata_tests` | Each step's, in 4.4 |

A switch, `D012_REPLAY_TRACK`, turned the track on until step 8. Since step 8 it is on by default, and
`D012_REPLAY_TRACK=0` turns it off: then the port does as before the track.

**Recording.** The pad poll runs before the replay task (section 2), so at each dead-zone call the recorder's clock
is the frame the recorder is about to record.

- A call is for fighter i when its output is that fighter's raw pad's stick: FIELD `+0x38[i]`, its pad at `+0x5A0`,
  that pad's source, `+PAD_STICK`. `walk_stick` finds the stick the same way now.
- It is recorded only while the recorder runs: FIELD mode not 9, the replay's state 0 or 1, and flags bit 0 clear.
  While the state is 0 the track is cleared first, so it starts with the battle.
- The call's two input bytes go into fighter i's slot at the clock, marked present. A second call in the same frame
  writes the same slot. After the recorder runs the clock has moved on, and the next frame's poll writes the next
  slot.
- Each `camera_stick` result for a fighter's camera goes into that fighter's camera slot at the clock: the turn, the
  closer push and the mouse's two degrees. The fighter is the camera's owner (`CAM_OWNER`), matched against FIELD's
  two fighters.
- The rules (3.1's header) are noted when the battle's first frame is recorded.

**Rollback needs nothing in save states.** A restore puts the game's clock back, and the frames run again write their
slots again. At the save the track is cut at `+0xBDAC`, and the test of 3.4 runs on that final track, so a frame run
on a guessed input leaves nothing behind.

**The save** (the hook's before-save point, for a request whose file is `REPLAY.BIN`):

- The recording track belongs to the buffer when its frame count is the buffer's `+0xBDAC` and its bits check
  against the buffer's records passes. Its key is then taken from the buffer.
- Otherwise the held track belongs to it when the buffer's key is the held track's (Edit, then Save data).
- A track that belongs and is needed (3.4): the file is named `PCREPLAY.BIN`, the track goes after the 48,800 bytes,
  and `REPLAY.BIN` is named as the file it replaces.
- Otherwise the file stays `REPLAY.BIN`, and a `PCREPLAY.BIN` in the folder is named as the file it replaces.

**The load:**

- The before-load point picks the file by `PARAM.SFO`'s list: `REPLAY.BIN` if it is listed, else `PCREPLAY.BIN` if
  it is listed, else the game's own name (3.5, both files in one folder). A file that is not listed is never read.
- After the load, a `PCREPLAY.BIN` is checked: the version, the CRC, the key against its own native part, and the
  bits check. If it passes, the track is held. If not, the load is refused (3.6).
- Any other load drops the held track.
- PortableKit's length repair in `do_load` (for the padded files of earlier builds) never runs on a file the hook
  named.

**Playback:**

- The held track is attached when a playback starts: at the first dead-zone call with FIELD mode 9, the replay's
  state 2 and `+0xBDE4` at 0, and only if the replay object's key is the held track's. A rewind (Play from
  beginning) zeroes `+0xBDE4`, and the track is attached again.
- The player's injection polls each fighter's pad with the rebuilt bytes while `+0xBDE4` is this frame; it adds 1
  after both fighters. For a fighter present in that slot, the override writes the track's bytes into the call's
  input before the routine runs. The game then sees what it saw when the battle was recorded.
- The same call checks the bits: the rebuilt bytes' against the track's (3.3). On a difference it logs, and the
  track is dropped for the rest of the playback; the game's own replay goes on, eight-way.
- `walk_stick` refuses a replay ("replay") only when no track is attached.
- While a track is attached, `camera_stick` gives a fighter's camera that fighter's recorded slot, not the pad's
  (`camera_from_track`, before `local_camera`, which still answers no during a replay).
- The rules are the track's, whatever the current settings: the dead zone, the follow zone, and the versions of 3.7.

### 4.2 Three things to see first

These are runtime traces at the start of the steps, not mapping:

1. **Step 2.** In a recorded battle, per frame: the dead-zone calls for each fighter's pad and the clock each sees.
   One slot a frame, none missing between the first recorded frame and the stop, as many as `+0xBDAC`. Then the bits
   check against the walk traces of `analog-movement.md` 8.2 (the part of step 1 left over).
   **Seen (V, 27 November):** in three battles (4,028, 3,251 and 2,840 frames) every frame's stick slot was written,
   each once but slot 0, which the polls before the first recorded frame write again (as meant). The bits check passed
   on every frame of the analog battles: the four-bit rule holds. The CPU's pad gets 127.5 and is not present.
2. **Step 3.** In a playback: one injection call per fighter a frame, at `+0xBDE4` for that frame, and the real poll
   that also runs does not undo the swap. After Play from beginning the track attaches again (the map left this
   restart path open, its section 6 step 4).
   **Seen (V, 27 November):** in a playback of 2,877 frames, frames 0 to 2,876 each had exactly one dead-zone call
   per fighter, and all 2,877 of fighter 0's slots were swapped in; the positions matched the live battle's, so
   nothing undid the swap. Play from beginning attached the track again at frame 0 (its key matched), and played the
   same.
3. **Step 4.** A fighter's camera update runs once a frame in battle, both recording and playing, and sees the clock
   at the same point of the frame both times. The fighters' cameras run their free and lock-on hooks during a
   playback, whichever camera the replay shows.
   **Seen so far (V, recording only):** the player's camera wrote one slot a frame from about frame 400 on, never
   twice; the first 400 or so frames were not the port's to drive (`local_camera`). 30 frames of the right stick
   were kept. The playback half is step 4's.
   **Seen (V, step 4):** in playback the player's camera was updated once a frame on every frame its battle recorded
   (2,959 against 2,958 recorded: one frame more at the start, where the battle had not yet let the port drive it,
   which gets no input either way), and the CPU's camera ran too, with no input. The clocks agree: every recorded
   turn came back at its own update (below).

If one of these fails, the fallback of 3.5 still stands: overrides of the recorder and the player.

### 4.3 The track's bytes

Little-endian, after the 48,800 bytes of the native part:

| Field | Size | What |
| --- | ---: | --- |
| magic | 4 | `PCRT` |
| format version | 2 | this layout |
| rules version | 2 | the walk and camera maths (3.7) |
| rules | 4 × 4 | switches (analog walk, right-stick camera, mouse camera), the radial dead zone, the follow zone's degrees, the game's own dead zone (the pad manager's `+0x258`, 100), which the bits check uses |
| key | 8 | 3.3 |
| frames | 4 | the recorder's clock at the save (`+0xBDAC`) |
| identity | 2 + n | what else must match (3.1's proposal); empty for now |
| four streams | | the two fighters' sticks, then their cameras; each a length, then its runs |
| CRC-32 | 4 | of everything from the magic on |

A stick run is a present byte, the two stick bytes and a 16-bit length. A camera run is a present byte, the four
floats and a 16-bit length. A stream's runs must add up to the frames, or the track is broken.

### 4.4 Steps

Each is tested before the next. The test data is a copy of `build/port/data-analog-replay`, never the owner's saves.

1. **Read only. Done 27 November** (`docs/research/replay-module.md` on the decomp branch):
   - The layout, the key, the counts, the runs and the clocks are read from the code and from the four test files,
     decrypted offline. There is no checksum (section 2).
   - A re-save and a Camera Edit change nothing in the key (3.3).
   - No code sends a replay anywhere (I, static): Communications Mode records and saves it locally, as any battle.
   - The recorder, the player, the task and the save code are matched C there, with `replay_types.h` for the
     object. `RawPad_inject` is a near miss.
   - The four-bit rule was checked in step 2 (4.2).
2. **Record and save, no playback. Done 27 November** (build `tools/local/port/build-d012-replay`, PortableKit
   patch 0129, branch `replay-track`):
   - PortableKit: the three hook points, removing a file with its list entry, and the list's names. In
     `savedata_tests`: a renamed file with data added; the replaced file and its entry gone once `PARAM.SFO` is
     written; the load of a named file; a file not listed is not read; a refusal gives `0x80110306`; and with no
     hook, every save byte for byte as today.
   - `d012_replay_track`, with `d012_tests`: a round trip; a broken CRC; a track cut short; a newer version; another
     battle's key; bits that differ in one frame; runs that do not add up; a track of no frames.
   - The recording and the before-save point of 4.1.
   - Done when a scripted analog battle (8.2's walks) saves a `PCREPLAY.BIN` whose track decodes and passes the bits
     check on every frame, and whose native part is byte for byte the `REPLAY.BIN` the same battle saves with the
     switch off. A battle walked with the D-pad still saves a `REPLAY.BIN`.
   - **Seen (V).** Data `build/port/data-replay-track`, Quick Battle Lightning against Lightning, Crystal World,
     `D012_REPLAY_TRACK=1`, `D012_SMOOTH_STICK_BATTLE=1`; scripts and logs in `build/port/replay-track`:
     - The analog battle (30 and 60 degrees, a 0.45 push at 20, -160, 30 frames of the right stick) saved
       `ULUS10566Replay04/PCREPLAY.BIN`, 49,194 bytes, a 378-byte track, listed alone in `PARAM.SFO` with its hash
       (`portablekit_savedata_tests --check`). Decrypted, `d012_tests --replay-track` found the game's part a
       replay of 4,028 frames with the CRC-32 the save logged for the buffer the game gave (`146AA7C6`), the track's
       key matching it, the bits check passing on every frame and the 30 frames of camera input.
     - The game's part was checked against the buffer the game handed to the save, not against a second run with the
       switch off: two runs of a battle are not the same battle.
     - A rematch with no stick saved over that slot: `REPLAY.BIN`, 48,816 bytes, its plaintext's CRC-32 the logged
       buffer's (`AA9A89FC`); `PCREPLAY.BIN` and its entry gone. ("The game's own bits replay it": a battle with the
       stick left alone stands for the D-pad one.)
     - A third, analog again, saved over the `REPLAY.BIN`: `PCREPLAY.BIN` back, `REPLAY.BIN` and its entry gone.
     - The save list showed the `PCREPLAY.BIN` slot like any other (date, fighters, stage, length).
     - `portablekit_savedata_tests` (14 new checks) and `d012_tests` (the track's) pass. Not built:
       `portablekit_host_check`, which stops on MSVC in `host/overlays.cpp` (Windows' `min`/`max`), a file this
       does not touch.
3. **Load and play the left stick. Done 27 November:**
   - The before-load and after-load points, the attach, the swap, and `walk_stick`.
   - Done when 8.2's runs, replayed, walk as recorded frame for frame (`D012_TRACE_WALK`'s positions the same) and
     end the same. A `REPLAY.BIN` plays exactly as on `7362fa5a` (the same trace).
   - **What was added** (`d012_replay.cpp`): `file_to_load` reads `REPLAY.BIN` when the save holds one, else
     `PCREPLAY.BIN`; `after_load` checks a `PCREPLAY.BIN` (the game's part, the version, the CRC, the key against its
     own game part, the bits on every frame) and holds its track, or refuses the load with its reason (no message
     yet: step 5); a `REPLAY.BIN` drops any held track. At each playback's frame 0 (the start, or a rewind) the held
     track is attached when the replay object's key, hashed from the object as the file lays it out, is the track's.
     Then each injection call gets the track's two bytes for its fighter and frame, after checking they give the bits
     the game rebuilt; on a difference the track is dropped for the rest and the game's own replay goes on, logged.
     `playback_rules` gives the track's rules while it plays: `walk_stick` lets the battle's fighters walk by the
     stick when the track's analog walk was on (and refuses "replay" only without a track), the dead-zone override
     uses the track's dead zone, and the camera's follow uses the track's zone. The save point also takes the held
     track when the recording is not the buffer's, so Save data of a loaded `PCREPLAY.BIN` writes it again.
   - **Seen (V).** Data `build/port/data-replay-step3` (a copy of `data-replay-track`), Quick Battle Lightning
     against Lightning, Order's Sanctuary; scripts and logs in `build/port/replay-step3` (`step3_run1.log`,
     `step3b.log`, `compare.py`, `oldmatch.py`, `play_slot.py`):
     - The battle, with 8.2's walks (30 and 60 degrees full, a half push, a 0.45 push at -160, 20 degrees, a jump
       drifting at 30, a dodge on a half push), ended by the CPU, saved `Replay05/PCREPLAY.BIN`: 2,877 frames, a
       299-byte track. Loaded: "the port reads PCREPLAY.BIN in place of REPLAY.BIN", the track held, the game given
       its 48,800 bytes. Played: all 338 moving frames of fighter 0 at the live battle's positions and walk
       directions, the last at (27.996, 0.157, 13.239) in both, and the battle ended with its final blow at the last
       frame. Play from beginning, at full speed: the same 338 of 338.
     - Save data from that playback to a new slot wrote `Replay06/PCREPLAY.BIN` with the same 299-byte track; it plays
       the same 338 of 338.
     - With `D012_SMOOTH_STICK_BATTLE` off and `D012_STICK_DEAD_ZONE=0.3`, `Replay05` still played the same 338 of
       338: the track's rules, not the settings.
     - Two `REPLAY.BIN` replays made on the build of 26 November (main `7362fa5a` with the analog fixes) played as
       they did then, with no track ("a replay plays without a track") and the walk refused as "replay":
       `Replay01`, the eight-way control of 8.2, all 162 moving frames at `eightway_control.log`'s positions;
       `Replay02`, the analog battle saved then, all 182 at `analog_clean.log`'s playback (still a different fight
       from its battle, as before: it has no track).
     - Not run: a refused load (step 5 makes the damaged and newer files), a battle walked by both fighters' sticks
       (local versus), the camera stream (step 4).
4. **The camera stream. Done 27 November.** Done when the right-stick test and a mouse test replay
   with the camera's yaw and distance the same each frame (`D012_TRACE_STICK_CAMERA`), and the same walk.
   - **What was added.** A camera's input is kept by the fighter that owns it (`CAM_OWNER` against FIELD's two
     fighters), as 4.3 has it; step 2 kept it by the logical pad, the same for the player in a Quick Battle.
     `camera_stick` asks `camera_from_track` first: while a replay plays with its track, a camera's input is the one
     its battle recorded for that fighter at the player's clock (none where none was recorded), whatever the
     viewer's stick, mouse and camera settings are. The values kept are the camera's own (after the dead zone, the
     sensitivity, the inversions and the mouse's carry), so they are applied as they are. The free and lock-on
     updates are hooked whenever the track is on, so a replay's turns play even with the right-stick camera off;
     with it off, nothing live reaches them.
   - **Seen (V).** Data `build/port/data-replay-step3`, Quick Battle Lightning against Lightning, scripts and logs in
     `build/port/replay-step4` (`step4_run1.log`, `step4_run2.log`):
     - Analog walk on, the lock-on camera: walking while the right stick turned it both ways and moved it closer
       and further, then the mouse (which pushes the stick in lock-on) and a half push with a slow turn. Saved
       `Replay08/PCREPLAY.BIN` (3,465 frames, an 867-byte track). Played: all 199 camera updates with input the same
       as the battle's (mode, turn, closer, the yaw change and the distance), the 199 recorded inputs applied, and
       all 281 moving frames at the battle's positions.
     - Analog walk off, the free camera (L): an eight-way walk while the right stick turned it, moved it in and out,
       the mouse turned it directly, and R3 recentred it (SELECT, which the game's own record keeps). The battle saved
       `Replay09/PCREPLAY.BIN` because of the camera alone ("camera 0 turned by the stick or mouse from frame 473").
       Played: all 203 camera lines the same (199 stick, 4 mouse), all 221 moving frames at the battle's positions.
       Before this step such a battle replayed as a different fight (section 1).
     - Played again from the beginning with the viewer holding the right stick and moving the mouse throughout: the
       same 221 of 221; the viewer's input reached nothing.
     - `d012_tests` pass.
     - Not run: a replay played with Camera Edit's camera data (flag bit 1), local versus (both fighters' cameras),
       online.
5. **The two files.**
   - The `sceUtility` wrappers and the refusal's two messages (3.6).
   - Played: the three `REPLAY.BIN` test replays made before, and a `PCREPLAY.BIN` replay.
   - Refused, each with its message and back at the Creation menu: a newer version, and a track that fails 3.3
     (both made by hand).
   - Damaged: back at the Creation menu.
   - On the build of `7362fa5a`: a real `PCREPLAY.BIN` folder is listed, goes back to the Creation menu, and can be
     deleted.
   - Then the life of 3.5 in turn: Edit and Save data; saving over a slot each way (the other file and its list
     entry gone); both files in one folder; Delete; Convert to AVI; backup, export and import.
   - **Done 27 November** (uncommitted). What was added (`d012_replay.cpp`): after_load notes the message of each
     refusal; `install` wraps the save utility's InitStart and GetStatus, and once the load is done (status 3) with
     a refusal pending, opens the message (PortableKit's game-styled message dialog) and reports "visible" (2) until
     it is closed; with no window it only logs. `D012_TEST_REPLAY_DAMAGE=newer|crc|bits[,...]` saves `PCREPLAY.BIN`
     files damaged on purpose, one per save in turn.
   - **Seen (V).** Data `build/port/data-replay-step5` (a copy of `data-replay-step3`), logs and shots in
     `build/port/replay-step5` (`step5_run1.log`, `avi_off.err`, `oldport.err`, `step5b.err`):
     - Refused, each with its message, OK, then back at the Creation menu: a newer version's file ("This replay was
       made by a newer version. Update to play it.", format 2), a broken track CRC, and a track whose stick bytes
       give other bits on frame 0 ("This replay can't be played. Its file is damaged." for both). Each was a Save data
       copy of a good replay made with the switch.
     - Damaged on disk (one byte of the encrypted `PCREPLAY.BIN` changed): PortableKit's hash check refuses it as
       any damaged save is, and the game goes back to the Creation menu with no message (the port's check never
       runs).
     - Camera Edit, then Save data over a slot holding a `REPLAY.BIN`: `PCREPLAY.BIN` written with the same
       867-byte track, `REPLAY.BIN` and its list entry gone, the folder passing `portablekit_savedata_tests --check`;
       decrypted, the camera data count is 1 and the track still matches its key and bits. Played: all 281 moving
       frames at the live battle's positions (step 4's), with its edited camera.
     - Save data of an eight-way replay over a `PCREPLAY.BIN` slot: `REPLAY.BIN`, `PCREPLAY.BIN` and its entry gone,
       the folder passing the check.
     - Both files in one folder (a `REPLAY.BIN` copied beside a `PCREPLAY.BIN`, not in `PARAM.SFO`): the port reads
       the listed `PCREPLAY.BIN` and holds its track; the unlisted file is never read.
     - Delete Replay Data removed a refused `PCREPLAY.BIN` folder whole.
     - On the build of 26 November (main `7362fa5a` with the analog fixes, no hooks): the `PCREPLAY.BIN` folders are
       listed like any other; loading one gives "no save data" (`0x80110307`) and the game goes back to the Creation
       menu with no message; Delete Replay Data removes it.
     - **Convert to AVI hangs in the port, before and without this work**: choosing a quality and NEXT starts the
       recording, then the game draws no frame again (the stall watchdog: the audio mixer thread waits on a
       semaphore) and no file appears under `ms0/VIDEO`. The same with `D012_REPLAY_TRACK=0`, the analog walk off and
       a plain `REPLAY.BIN` made on 26 November (`avi_off.err`). A `PCREPLAY.BIN` loads for it with its track attached
       first, as for Play/Edit. Not part of this plan; a separate fix.
     - Backup, export and import: PortableKit's cover only the profile's save folders (`GameData00`, `GameData01`),
       never a replay folder, for `REPLAY.BIN` and `PCREPLAY.BIN` alike (`save_transfer.cpp`, by reading). Nothing
       to do here.
     - `d012_tests` pass.
6. **Rollback and online.** The versus self-test, with a replay saved after it; an online battle saved on each copy
   (with the owner there, for the firewall). Both copies' tracks decode the same.
   - **Offline half, 27 November** (uncommitted). Two additions for it, both for tests only: the walk trace's lines
     carry the replay's clocks (`clock=RECORDER/PLAYER`), so a battle's frame and its replay's are matched by clock,
     rollback's second runs included; and `D012_ROLLBACK_TEST=K,EVERY,any` runs the self-test in every battle (it
     ran in versus battles only). Data `build/port/data-replay-step6`, scripts and logs in `build/port/replay-step6`
     (`step6_live.log`, `step6play.log`, `qbroll_live.log`, `qbplay.log`, `clockmatch.py`). V:
     - **Local versus with mispredictions** (`D012_ROLLBACK_TEST=8,9,wrong`: a save every 9 reads, 8 back, player 2's
       stick mirrored on each first run): both players walked by the stick and turned their cameras with the right
       stick, player 1 attacked to the end. Saved `PCREPLAY.BIN`, 4,431 frames, 3,935 of each fighter's slots
       written more than once; the bits check passed on every frame for both fighters, so no mispredicted run was
       left in the track. Decrypted: both sticks present on every frame, both cameras with input (15 and 12 frames).
       A restore back into the battle's start cleared the track again (logged twice), before its first frame, as
       meant.
     - **Its playback cannot be compared**: the game replays a local versus battle's player 2 as the CPU (the
       set-up keeps slot 1's CPU block, `local-versus.md` 5), so it is another fight from the first frames, with or
       without a track: player 2 never walked, and player 1 was knocked elsewhere before moving. The versus doc has
       replays not offered after versus; that held only with Save Battle Replays Off, and with it On (this test
       save) the ending offered Save Replay. **The owner chose to hide it** (27 November): done in `d012_replay.cpp`
       (`local-versus.md`, "No rewards"), so a versus battle saves no replay, with or without a track.
     - **Quick Battle under rollback** (`D012_ROLLBACK_TEST=8,9,any`, 721 restores): player 1 walked at 30, 60, a half
       push and a light push, turned the camera with the right stick and the mouse; the CPU fought to the end. Saved
       `PCREPLAY.BIN`, 3,666 frames, 3,253 slots written more than once, the bits check passing. Played without the
       test: every one of the 109 moving frames the battle and the replay both traced at the same position by clock
       (92 of them run twice in the battle); all 3,666 stick slots swapped in and the 16 camera inputs applied. Two
       frames only the battle traced are still frames the trace logs once after a walk ends (its flag is not in save
       states), at their neighbours' positions.
     - Found: a replay saved while the self-test still saves and restores on the battle's ending gets no title or
       detail in its `PARAM.SFO` (the save request ran twice; Quick Battle and versus alike). Saves without the test
       keep them. A test artifact here; whether online rollback reaches the ending is for the online half.
     - **Online: not offered for now** (the owner, 27 November: "keep it disabled for online as well for now. We
       can enable it in a future update"). The same skip leaves Save Replay out of a Communication Mode battle's ending
       (FIELD mode 5), whether the battle runs on the port's link or the game's own exchange; the log says "[replay]
       no replay to save after an online battle". It is installed whatever `D012_REPLAY_TRACK` and the local versus
       setting say. Seen in step 8's online test (two copies on this PC): both logged it, and no replay was saved.
       The online half of this step waits for the update that offers online replays again.
     - **Online replays, a later update**: drop the online skip, then the online half (both copies' tracks
       decode the same; whether online rollback reaches the ending, which loses a save's title under the
       self-test).
7. **PPSSPP and the PSP.** On the owner's PPSSPP and on their word, with replays made for the test (not the owner's
   own saves), and a real PSP's replay if the owner has one:
   - A replay made on PPSSPP loads in the port and plays the same fight.
   - A port `REPLAY.BIN` loads and plays there.
   - A `PCREPLAY.BIN` folder there: whether it is listed, what the load shows, that nothing crashes, and that it can
     be deleted.
   - **Seen (V), 27 November**, on the owner's word ("You may proceed with step 7"). PPSSPP 1.20.4, the firewalled
     test session `retail/mod-camera-v1` with its mod plugin off. Its own saves and settings were set aside first and
     put back after, with matching hashes. Inside it, only the test save and replays made for the tests. No PSP
     replay was tried. Scripts, logs and shots in `build/port/replay-step7`:
     - `pp.py` drives PPSSPP through its debugger. Its log breakpoint at `wm_walk_input` prints the walker's and the
       other fighter's positions with both replay clocks.
     - `ppcompare.py` matches those to the port's walk trace frame by frame. The trace now prints the other
       fighter's position too (`foe=`).
   - **A `PCREPLAY.BIN` folder** (Replay08): listed like any replay. Choosing it shows "Unable to load data.", and
     Back returns to the list; nothing crashes. Delete Replay Data removed another (Replay09): "Delete completed".
   - **Saving over it.** PPSSPP saved a new battle's replay into Replay08:
     - It wrote `REPLAY.BIN` and a new `PARAM.SFO` whose file list names both files, and left `PCREPLAY.BIN` there.
     - The port listed that folder, read its `REPLAY.BIN` (48,800 bytes, "a replay plays without a track") and
       played that battle to its end menu.
   - **A port `REPLAY.BIN` in PPSSPP** (Replay01, eight-way, made on the port 26 November):
     - It loads and plays to its end menu.
     - For 360 frames it is the port's fight: both fighters' positions agree to 3 decimals at every frame.
     - At frame 361 the CPU takes one more step in PPSSPP and stops in the port. From there the lock-on camera
       differs, and so does the player's walk, which is relative to it: 0.26 apart by frame 396.
     - The port played it the same with the right-stick camera, the mouse, the track and the analog walk off (162 of
       162 moving frames). So none of the port's features is the cause.
   - **A PPSSPP replay in the port.** A Quick Battle fought on PPSSPP, saved, then played on both:
     - The battle: Lightning against a minimal-strength Lv4 CPU, Ultimecia's Castle, 3,133 frames, walking with
       turns and attacking.
     - PPSSPP's own playback matches the battle at all 3,003 logged frames, both fighters.
     - The port loads it and plays it to its end menu, but the fight is already different at frame 206: a jump goes
       higher in the port, while the CPU still matches there. 28 of the 711 frames compared agree.
   - **Each copy is exact on its own.** PPSSPP played Replay01 the same twice (3,005 of 3,005 frames) and its own
     battle exactly; the port does the same for its battles (steps 3 to 6).
   - **Why (I).** A replay keeps the players' pads only. The CPU and every move are run again through the game's
     float maths.
     - PortableKit works out the VFPU's `vrcp`, `vrsq`, `vsqrt`, `vsin`, `vcos`, `vasin`, `vexp2` and `vlog2` with
       the PC's own maths (`1.0f / x`, `std::sqrt`, … in `vfpu_unary_value`, `src/interpreter.cpp`; the
       generated code's path was not read).
     - The PSP's VFPU rounds some of these differently, and PPSSPP copies the PSP.
     - The battle normalises vectors with `vsqrt.s` and `vrcp.s` in 148 places (`binary-survey.md`). A last-bit
       difference shows nothing until a comparison tips, as the CPU's step at frame 361 did.
     - The VFPU's random generator, which differs too, is not it: the three functions that use it ran no times in
       Replay01's first 426 frames (log breakpoints).
   - **So:** a replay made on a PSP or PPSSPP shows a different fight in the port after its first seconds, and a port
     replay shows a different fight there.
     - Inferred: this holds for every port version, since it happens with all of the port's features off.
     - Online play is not affected: both copies run the port's maths (and the Windows, Linux and Android builds
       already battle each other in step).
     - Matching would need PortableKit's VFPU maths to give the PSP's results bit for bit, written from the
       documented behaviour (PPSSPP's code is GPL and cannot be copied into PortableKit). That is a task of its own,
       not part of this plan.
   - Not done: a real PSP.
8. **Then** the analog walk in battle by default (the half push as it is: the owner's choice in 8.7), and the track on
   by default. The Linux and Android builds take the PortableKit patch like the others, and `d012_tests` run on the
   Linux build too.
   - **The owner's choices (27 November).** A Controls row to turn the analog walk off, effective from the next
     battle; online, each player's own choice moves their own fighter; the track with no row, always on. Built as
     `analog-movement.md` 8.10 says (PortableKit patch 0130 adds the Controls page's hook).
   - **Seen (V), 27 November.** Windows, clang, data `build/port/data-replay-step8` (a copy of the step 7 data),
     neither `D012_SMOOTH_STICK_BATTLE` nor `D012_REPLAY_TRACK` set; scripts and logs in `build/port/replay-step8`:
     - Controls shows Battle > Analog movement in battle, On, with its description.
     - A Quick Battle (Lightning against a minimal Lv4 CPU, Sky Fortress Bahamut) started with "this battle:
       analog movement on" and the recording's switches 7; a stick at 26.7 degrees walked at 26.7 (`input=port`).
     - Turned Off from the pause menu mid-fight: settings.ini got `game.analog_battle=0`, and the fight went on
       walking by the stick (54 frames at 26.7 after the change).
     - Its replay saved as `PCREPLAY.BIN` (7,565 frames, "fighter 0 walked by the stick from frame 272").
     - The rematch started with "analog movement off" and switches 6; a stick at 26.6 degrees walked at 0
       (`input=game`), and a 0.6 push did not walk. Its replay saved as `REPLAY.BIN`.
     - The first battle's replay, played with the setting still Off, used its track and matched the battle on all
       1,720 moving frames (`clockmatch.py`).
     - `d012_tests` pass.
   - **Online, seen (V), 27 November**, on the owner's word ("let's test online battle"). Two copies of the same
     build on this PC through `dissidia012-server --loopback`, each on its own copy of the test save
     (`build/port/data-online-c1`, `-c2`): copy 1 with Analog movement in battle On, copy 2 Off. Scripts and logs
     in `build/port/replay-step8/online` (`start2.ps1`, `both.py`, `chase2.py`):
     - Midgar lobby, Battle Request [1-on-1] at Lv 20 from copy 1, accepted by copy 2, Lightning against
       Lightning on Order's Sanctuary. The battle linked direct with 2 frames of input delay: no refusal, though
       the two settings differ.
     - Each copy logged its own choice ("this battle: analog movement on" on copy 1, "off" on copy 2).
     - Both sticks pushed at 26.6 degrees: player 0's fighter walked at 26.6 (`input=port`) and player 1's at 0
       (`input=game`), the same on both copies.
     - The battle went to a KO at about frame 25,000. The game's check values agreed every 640 frames
       throughout, and all 1,944 logged walk calls had the same positions for both fighters on both copies.
     - At its ending both copies logged "[replay] no replay to save after an online battle", and no replay folder
       was added on either copy (the game's own autosave of the save file ran, as after any battle).
     - It ran slowly at times (about 3 to 8 frames a second): the stall reports showed the game waiting, and a
       search another program was running read the G: drive flat out. With that gone, and at full speed, it ran
       normally.
   - **Not run:** Linux and Android builds; the Steam Deck; two machines.

## 5. Open questions

- What mode 12 is (set by menu `0x08A505C0`; it withholds the offer under one condition), and what the ending shows
  for a replay that filled up (I: the item shown unavailable).
- What a PSP shows for a folder whose `PARAM.SFO` lists `PCREPLAY.BIN` and no `REPLAY.BIN`. PPSSPP: "Unable to load
  data." (step 7).
- Whether a PSP saving over such a folder keeps `PCREPLAY.BIN` and its list entry. PPSSPP keeps both (step 7).
- Whether a PSP-made replay plays to the same end in the port. A PPSSPP-made one does not (step 7); a PSP's most
  likely does not either. Which VFPU results differ, and whether the PSP's could be matched in PortableKit.
- Which cheats and mods change a battle, for the proposal of 3.1 (online already pauses cheats, `cheats.md`).
- Not decided: the detail-text line of 3.6 for PSP and PPSSPP players.

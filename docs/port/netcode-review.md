# Netcode: what would make online battles better (27 November 2026)

A player suggested doing what co-op mods such as Elden Ring's Seamless Co-op do: hook the game's own
`sceNetAdhoc` calls and send the packets over a modern library, such as Valve's GameNetworkingSockets, ENet or Steam
networking with App ID 480. The owner asked whether that would help, and worried that co-op netcode lets the two games
drift apart by a few frames, which a fighting game cannot allow. This is a read-only study on main de6359ca (v0.8.2
and later). The study itself built nothing; 4.0 to 4.3 were built afterwards. V = seen in code, logs or docs at
the place given; I = inferred.

Background: [Communication Mode](communication-mode.md) (the game's own battle exchange, 4.2; replacing it, 11),
[online, what comes next](online-next.md) (rollback, 5), [online matchmaking](online-matchmaking.md) (the server and
direct battles, 13; the frames' balance with rollback, 18).

## 0. The short answer

- **The owner is right about the sync model, but the suggestion is about something else.** Netcode has two layers:
  the *path* (how packets get from one game to the other) and the *sync model* (what is sent, and how the two games
  agree). The libraries named are path only. None of them makes the games drift apart; that comes from the sync
  model a game chooses. Changing the path would not loosen the battle's sync, and would not make it feel better.
- **The port already does the hook.** Since 31 October PortableKit has provided the game's ad hoc calls over the
  internet (lobby and setup through the server). The game's own battle sync was tried over that path first and then
  replaced on 1 November, because the PSP's version was built for two consoles in one room (section 2).
- **The battle already uses fighting-game netcode.** It is rollback, the GGPO model: each game simulates both
  fighters from both players' inputs, guesses the other's input when it is late, and rewinds when the guess was
  wrong. Every 10 frames both games compare a check value; any difference ends the battle ("Network sync failed").
  The two games are never allowed to differ.
- **What the logs show:** on a 40 ms connection (V, a Steam Deck log, section 3) the battle ran at full speed with
  no waits and few rewinds. The cost that stands out is the rollback *saves*: 7 to 10 ms of the Deck's 33 ms frame,
  on every frame, although almost none were used.
- **A test on 27 November found the worst case (section 3):** when one copy runs slow, the other runs ahead of it,
  rewinds up to 8 frames over and over and stops at the window's edge, even on a 4 ms home network. The fix slows
  the faster copy smoothly to the slower one's pace (4.0): with two copies of the game on one PC, one held 13% slow,
  the faster copy's waits went from about 600 every 30 s to none, and its rewinds from 174 to 19. On the Steam Deck
  against a PC copy held 13% slow (28 November) the Deck's rewinds went from 41-67 every 30 s to 2-6, with no waits
  after the first 10 s; with neither slow the battle ran at full speed. A slowed battle's sound still breaks up: a
  separate fix in PortableKit's sound output (4.0, "Sound below full speed").
- **Saves (4.2, built 28 November):** a frame whose input from the other copy has already come is no longer saved,
  since it never runs on a guess. At 40 ms 88-96% of saves went (a save is about 4.9 ms on this PC, 7-10 ms on the Deck);
  at 120-200 ms almost every frame runs on a guess and is still saved. On the Steam Deck over the home network it
  saved nothing at all once the battle was steady, and about 7% of frames in a second battle whose round trip had
  peaks near 170 ms (29 November). The same work found rewinds made for nothing
  after a stale guess, and fixed them (at 200 ms about one rewind in six).
- **Logs and resting sticks (4.1 and 4.3, built and committed 29 November):** the link's reports now say how many
  guesses were wrong and in what, how long redoing frames took, and how many frames came late. A stick nudged within
  its dead zone (which moves nothing in the battle) now goes out exactly at rest: at 120 ms in a scripted fight its
  wrong guesses went from about 250 a copy to none, and rewinds fell by two-thirds. On the Steam Deck over the home
  network the battle stayed in step and the new lines read the same on Linux; at 4 ms there was almost nothing to
  guess once the battle was under way.
- **Copy only what changed (4.4, built and committed 29 November):** a save keeps RAM in pieces shared with the
  last save and copies only the pieces the system says were written (Windows write watch, Linux page scan; a full
  copy anywhere else); the music's stored bytes and finished display lists no longer grow with every save. On the
  Steam Deck a save went from 5.9 to about 1.5 ms and a restore from 5.1 to 1.7 ms; the battle's one whole copy is
  made on its first frame, in the opening. Redoing a frame still costs about 12 ms there (the game's own frame).
- **Input delay by device (4.5, built 29 November, committed 30 November):** each copy says how long it takes to run
  a frame again (learned from its battles), and on a long connection the battle takes a frame more of input delay
  rather than let a guess cover more frames than the slower device can redo in about 25 ms. On the Steam Deck at a
  200 ms round trip that was 2 frames of delay instead of 1: a frame shown late after a wrong guess was about 12 ms
  less late, and the worst gap went from 123 ms to 74. The Network page has a Rollback row.
- **Recommended, cheapest first (section 4):** log more (which inputs cause wrong guesses, and what a rewind costs;
  built, 4.1), save only the frames that run on a guess (built, 4.2), stop small stick movements from counting as
  wrong guesses (built, 4.3), then copy only the memory that changed (built, 4.4), and choose input delay against rollback by distance and by
  device (built, 4.5). After that, add IPv6 and relays nearer the players. Swapping to Valve's library is not recommended (section 5).

## 1. Co-op netcode and fighting-game netcode

| | Co-op mods (Souls-style, general description, I) | The PSP's exchange, and the port's lockstep | The port's rollback (Play online) |
| --- | --- | --- | --- |
| What is sent | Each player's position, animation and actions | Each frame's pad input | Each frame's pad input |
| Who decides | Each game decides for its own player; the other player is shown a little in the past | Both games simulate both players from the same inputs | The same, guessing late inputs and redoing frames |
| May the games differ? | Yes, a little; small disagreements are smoothed over | No | No; a check every 10 frames ends the battle on any difference |
| Lag feels like | The other player slides or warps; a hit lands on one screen and misses on the other | The whole game waits, or input feels late by the delay | The other player's moves can jump a frame or a few when corrected |

Co-op games can tolerate a few frames of drift because nothing depends on frame-exact timing. A fighting game
cannot. That is why the port sends inputs, not positions. Any of the libraries named could carry either kind of data.

## 2. The suggestion against what exists

**Hooking `sceNetAdhoc` and sending its packets over modern sockets: done** (V, [Communication Mode](communication-mode.md)
10). PortableKit implements adhocctl, PDP, PTP and `sceNetAdhocMatching`. The lobby, challenges, fighter select,
Group Battle rooms and Communications are the game's own code, over the official server or a hosting player's copy.

**The game's own battle sync over that path: tried, then replaced.** On 31 October two copies fought on the game's
own per-frame exchange through PortableKit's relay. It worked, but the exchange (main `0x0890D664`, Communication Mode
4.2, V) sends a 16-bit word per frame: 12 buttons and the left stick as four direction bits, so 8-way movement and no
right-stick camera. Its input delay is 0 to 2 frames and only ever grows. Above about 100 ms round trip it stalls on
every frame, and there is no setting for it. On 1 November the port replaced only that one function with its own link
(full analog, both cameras, input delay set from the round trip, later rollback). Everything around the battle stays
the game's.

**What each library would add:**

| | What it gives | What the port already has | Worth it? |
| --- | --- | --- | --- |
| ENet | Reliable and unreliable UDP channels | Its own UDP input protocol: every packet repeats all inputs the other has not confirmed (up to 64 frames), so a lost packet costs only the wait for the next one (`d012_net.cpp:44-46`, V) | No. ENet has no NAT traversal, and a reliable channel for inputs would only add head-of-line waits |
| GameNetworkingSockets (open source) | UDP messages, encryption, P2P through ICE (WebRTC's or its own) with a signalling service the game supplies | Its own hole punching: the server introduces the two copies, they send to each other's addresses, and fall back to the server's relay (`d012_net.cpp:48-57`, V) | Not now. ICE would add IPv6 and handle more router types, but you still host the signalling and any relay yourself, and it is a large dependency for Windows, Linux and Android |
| Steam Datagram Relay (Valve's relay network) | Relays all over the world | One relay, the official server in Mexico City | Not available: only Steam games get it ([GNS readme](https://github.com/ValveSoftware/GameNetworkingSockets)) |
| Steam App ID 480 | Valve's SDK sample app (Spacewar), meant for testing | - | No. Every player would need Steam running and signed in, 480 is not meant for released software, and it ties a fan port of a Square Enix game to Steam |

Seamless Co-op can use Steam's networking because Elden Ring is a Steam game. Dissidia 012 is not.

## 3. What the logs say

**A direct battle on a short connection** (V; the owner's Steam Deck against another player in Australia, 26
November, v0.8.2, rollback 7, input delay 1; three battles, each line below a 900-frame report):

| Battle | Round trip (avg, range) | Waits | 900 frames took | Rewinds by then (frames redone, most at once) | A save | A restore |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 39-45 ms, 32-219 | 0 | 30.0-30.4 s | 65 by frame 3,600 (85, 6) | 7.1-7.7 ms | 6.0-6.3 ms |
| 2 | 39-40 ms, 34-165 | 0 | 30.0-30.2 s | 22 by frame 3,600 (25, 3) | 8.0-8.5 ms | 6.7 ms |
| 3 | 39-47 ms, 33-219 | 0 | 30.0-30.6 s | 53 by frame 2,700 (73, 6) | 9.4-9.8 ms | 7.3-7.5 ms |

- Full speed and no waits. About one rewind every 50 to 160 frames, mostly 1 frame; the 6-frame ones came with the
  round-trip spikes of 165-219 ms (Wi-Fi, I).
- The Deck saved its state on **every** frame: 3,600 saves at about 7.5 ms is about 27 s of work in a 2-minute
  battle, against about 0.4 s for the 65 restores. A save copies 41 MiB of RAM and 2 MiB of VRAM
  ([original moves](original-moves.md), the rollback section, V). The cost grew through the session (7.1 to 9.8 ms; I: heat or memory).
- Each copy's slack was mostly 8-18 ms ("slack 11 ms here, 13 there"; once -104 ms): the other's input usually came before its frame
  ran (I: so most frames needed no guess, and their saves were never used).

**Longer connections** (V, [online matchmaking](online-matchmaking.md) 18, simulated on one PC): at 120 ms round trip
each copy went back about 70 times a minute, 1.2-1.5 frames each; at 200 ms about 80 times, 2.3-3.0 frames each.
Through the server at 579 ms, about 35 times per 30 s, 6 frames each, with waits. Each frame redone costs a whole
frame of game work (6.5-7.3 ms on this PC, drawing excluded, [performance](performance.md) 1; not measured on the Deck).

**Paths** (V, the server's log checks on 20 and 26 November): 39 of 40 battles, and 27 of 29, stayed direct for the
whole fight. The few that fell back to the relay were the bad ones: one relayed battle between two US players ran
at about 70% speed. The link is IPv4 only (`AF_INET` throughout `d012_net.cpp` and `d012_battle_relay.cpp`, V).

**When one copy is slow** (V; the owner's Steam Deck against a test copy on this PC, same home network, 27
November, rollback 7 on both, input delay 1, battle 341774, both copies' logs). The owner felt bad stutters.

| Copy | 900 frames took | Waited | Held back | Slack here / there | Went back by frame 6,300 (frames redone, most at once) | Game code a frame |
| --- | --- | --- | --- | --- | --- | --- |
| Deck (player 0) | 33.1-35.7 s | 2-133 times, up to 2.2 s, longest 273 ms | 532-754 ms | -139 to 77 / 17 to 246 ms | 364 (1,376, 8) | 19 ms, about 11 ms spare |
| PC (player 1) | 32.9-35.6 s | never | 1-143 ms | 2 to 228 / -170 to 45 ms | 30 (34, 3) | 34 ms, over the 33 ms a frame has |

- The round trip was 4 ms, yet the battle ran at about 88% speed on both copies. The PC copy's game code took
  about 34 ms a frame, against about 19 ms on the Deck with all its rewinds and saves. It was a scripted test copy,
  played by a script while the owner played on the Deck. Why it was that slow is not settled (I: Windows giving an
  unfocused window the CPU's efficiency cores, other work on the PC, or its debug switches). Players' copies can be slow too: a weak laptop or a phone.
- So the Deck kept running ahead of the PC, every PC input came too late for it, and it went back up to 8 frames
  and waited whenever it reached the 7-frame window. The PC, behind, hardly ever went back.
- The frames' balance could not fix it: the copy ahead held a frame back at most 1 ms (`FrameBalance::kMostHold`
  then; 4.0 changes it), which makes up a speed difference of about 3%. The Deck held back on most frames (754 ms in 900 frames) and stayed
  ahead. The PC was short by about 5.6 ms a frame.

**Not in any log:** how many frames ran on a guess (logged since 4.2), which part of the input made a guess wrong, how
long a rewind's redone frames took, and anything about direct battles on the server (it sees only relayed ones).

## 4. What to do, cheapest first

### 4.0 Follow a slower copy smoothly (built 27-28 November, tested on one PC and on the Steam Deck; on main since 28 November)

When one copy cannot keep 30 frames a second, the battle has to run at its speed either way. Before this change the
faster copy got there in jerks: it ran ahead, redid up to the whole window on every input, and stopped dead at the
window's edge (section 3, "When one copy is slow"). Now it slows smoothly to the slower copy's pace, and the slower
copy's inputs come in time again. This also covers players on weaker machines. The sound of a slowed battle still
breaks up, as it did before this change: see "Sound below full speed" below.

**The change** (`port/host/d012_frame_balance.hpp`). A frame's hold has two parts:

- **The share**, as before: a thirty-second of how far ahead this copy is, but no longer capped at 1 ms.
- **The follow**, new: each frame it grows by 1/4096 of how far ahead this copy is and forgets 1/2048 of itself,
  or 1/128 while the two copies are within 5 ms of each other. So it grows while this copy stays ahead, shrinks
  while it is behind, and settles on what the slower copy lacks a frame.

A frame is held back at most 25 ms (3/4 of a frame); a copy slower than that still meets the window's edge. Without
the forgetting, both copies could end up holding each other back after one recovered: the model below found both
copies holding 2 ms a frame, at 94% speed, with neither slow. With the slow forgetting alone, a hitch on each copy as
a battle started left both holding back a little: the first real battle with neither copy slow ran its first 900
frames in 31.5 s (about 95% speed) and took a minute and a half to be back to full speed. Hence the faster forgetting
while level. The link's 900-frame report adds "following the other copy's pace by N ms a frame" when there is any. Small corrections are as before (`hold()` for a gap of 4 ms is
still 62 µs). Switches: `D012_NET_NO_FOLLOW=1` turns the follow off (the hold as before, at most 1 ms), and the test
switch `D012_NET_SLOW=MS` makes each battle frame of a copy come MS later, as on a slower machine (5 is about 13%
slow), so that following can be tried with two copies on one PC.

**Tuned on a model first** (a Python copy of `play_balance` with the rollback window, then the same cases in
`port/tests/d012_tests.cpp`). One copy 15% slow, window 7, delay 1:

| Rule | 4 ms round trip: waits, guessed frames of 6,000 | 300 ms: waits | One-off 130 ms stall: most hold |
| --- | --- | --- | --- |
| Before (1 ms cap) | 5,939, 5,992 | 5,967 | 1 ms |
| After | 0, 203 (while it learns, about 10 s), then copies about 10 ms apart | 10 | 4.2 ms |

Options that held the share at 1 ms and let only the follow grow swung back and forth, and a faster follow was
jumpier under jitter. With the chosen rule, 20 ms of jitter at a 120 ms round trip kept the copies within 4 ms of
each other (3 ms with the old rule).

**Tests** (`test_frame_balance`, all of `d012_tests` pass): the share and the follow on their own (it grows to the
most while far ahead and goes back to 0 behind); without the follow, the hold is as before (at most 1 ms); a one-off
stall holds no frame more than 6 ms; a copy 15% slow is followed within 20 s with no waits and fewer than 400
guessed frames, at about the 5 ms it lacks a frame, and without the follow the same run waits over 3,000 times;
followed at a 300 ms round trip too; a hitch on each copy at the start, and full speed again within 30 s (this
one fails without the faster forgetting while level); slow for 10 s then full speed, the follow is unlearned.

**In the game (V, 28 November).** Two copies of the full game on this PC (build `tools/local/port/build-d012-netcode`,
this worktree on PortableKit e36009b), through `dissidia012-server --loopback`, rollback 7, input delay 1 (auto),
the Online Lobby route and a scripted fight from both players (about 3,850 to 4,490 frames). Copy 1 leads (player
0); copy 2 joins and, where marked, runs with `D012_NET_SLOW=5` (about 13% slow). Per 900 frames (30.03 s at full
speed), the worst window after the first unless said:

| Run | Copy 2 | Follow | 900 frames took | Copy 1 waited | Copy 1 went back by frame 3,600 (frames redone, most at once) | Slack, copy 1 / copy 2 | Follows by |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `off1` | slow | off | 34.5-36.0 s | 509-742 times a window, 12.2-17.5 s | 174 (1,293, 8) | -286 to -262 / 333 to 365 ms | - |
| `on1` | slow | on (slow forgetting only) | 34.5-34.8 s | never | 18, all in the first 30 s (29, 4) | 24-28 / 47-51 ms | 4.8 ms |
| `on2` | at full speed | on (slow forgetting only) | 31.5 s, then 30.5, 30.3, 30.2, 30.3 | never | 6 (6, 1); copy 2: 50 (63, 5) | 32-34 / 32-34 ms | 0.7, then 0.4, 0.2 ms |
| `on3` | at full speed | on (final) | 30.8 s, then 30.2, 30.04, 30.04, 30.05 | never | 2 (3, 2); copy 2: 0 | 36 / 29-30 ms | none |
| `on4` | slow | on (final) | 34.5-34.7 s | never | 19 (33, 4); copy 2: 2 | 28-30 / 46-48 ms | 4.7 ms |

- `off1` is the Steam Deck test again: the fast copy ran about 300 ms ahead, waited at the window's edge on most
  frames and went back up to 8 frames over and over, while the slow copy never waited.
- With the follow, the fast copy held each frame back the 4.7 to 4.8 ms the slow one lacked, never waited, and went
  back a few frames only while it learned. A slow copy still makes the battle slow (34.5 s for 900 frames); now it is
  steady.
- `on2` found the start-of-battle hitch above; `on3` is the same battle with the faster forgetting.
- Every run stayed in step to its end (the check values agreed). Sound was off in all of them.

**On the Steam Deck (V, 28 November).** The owner played Jecht on the Deck's test install against one PC copy
playing Lightning by script, over the home network (4 ms round trip, direct, rollback 7, input delay 1), the Deck
hosting. Both sides built from this change: the Deck's Linux build (WSL, same port tree and game code, online hash
`c63d83f5…`; its PortableKit also had the menu fix 4f5dc41) and the PC build above. Round 1 held the PC copy 5 ms
a frame slow (`D012_NET_SLOW=5`), the case of 27 November; round 2 had neither slow. The Deck's side, per 900 frames:

| Battle | 900 frames took | Deck waited | Deck went back (frames redone) | Deck held back |
| --- | --- | --- | --- | --- |
| 27 Nov, before this change, PC copy slow by accident | 33.1-35.7 s | 2-133 times a window, up to 2.2 s | 41-67 times a window (160-268), up to 8 at once | 0.5-0.8 s a window (the 1 ms cap) |
| Round 1, PC copy 5 ms slow | 35.1 s, then 34.5 s | 8 times (339 ms, the longest 245 ms) while it learned, then never | 11 (24) in the first window, up to 8 at once; then 2-6 (2-7) a window | 4.7-4.8 ms a frame |
| Round 2, neither slow | 30.02-30.04 s | never | 1-6 a window, one frame each | 4-24 ms a window |

- Round 1 ran at 86-88% speed every second of the battle, with no slow seconds beyond that. The owner: "steady slow
  motion, not jumps", but "all audio stutters with the slow down, very disorientating" (next paragraph).
- Round 2 ran at 100% every second but the battle's opening one. The owner: "feels okay, sound is fine, felt some
  minor hiccups". One-frame rewinds and a round trip that rose to 178 ms once (Wi-Fi) are the likely hiccups (I).
- Both battles stayed in step to their end. The PC copy ran from C: at high priority, sound off.

**Sound below full speed (found 28 November, not part of this change).** The game makes sound only as fast as it
runs, and PortableKit's sound output (`host/audio/audio_sink.cpp`) hands the device 44,100 frames a second
whatever the game's speed. At 87% the game is about 5,700 frames short each second, so the ring runs dry about three
times a second; each time a producer restarts 2,048 frames (46 ms) ahead, with a short fade at each end (I, from the
code and the owner's report; not traced). Any battle below full speed sounds like this, with or without the follow:
on 27 November the Deck's battle ran at about 88% too. Two ways to fix it, both in PortableKit: play the sound at
the game's pace (SDL3's `SDL_SetAudioStreamFrequencyRatio`, steered by how full the ring is), which keeps it
continuous but lowers its pitch with the speed (about two semitones at 87%); or stretch it to length keeping its
pitch, as PCSX2 and Dolphin do, which sounds better but is more work (no library the port ships does it).

**Not verified.** Lockstep battles (hosted or joined sessions use the same hold); a watched battle (watchers keep
their own 1 ms hold, so a battle slowed this way may still make its watchers wait); the Deck as the slower copy;
two machines over the internet.

### 4.1 Log what is missing (built 29 November, tested on one PC and on the Steam Deck, committed; the server line built 30 November)

The plan: add to the link's reports the frames that ran on a guess, wrong guesses split by what differed, time spent
redoing frames, and frames that came late. Optionally, one line of numbers at the end of each battle sent to the
server (round trip, rewinds, waits, platform; no addresses), so direct battles show up in its log too. That part
needs a server deploy and a release, and is not built. Every step below can then be checked against real players'
numbers rather than guesses.

**The owner's condition for the server line (29 November):** it is sent only if the player turns it on: an opt-in
option worded "Send diagnostic network battle logs to the server", off by default, so each player decides
whether that information goes out.

**The server line, built (30 November, on the owner's "do the opt-in server line (4.1) now"; committed on "Commit only"; the server not deployed).**
- **The switch:** Network page, Online battles, last row: "Send diagnostic network battle logs to the server", off by
  default (`online.battle_reports`; `D012_NET_BATTLE_REPORTS` for tests). Its help says what goes and what does not.
- **What goes** (`net::battle::report`, called as a battle ends, before its link closes): one line of `key=value`
  numbers, only for a Play online battle (never a hosted or joined session, so nothing goes to another player). The
  battle's tag, side, path, platform (with the Steam Deck told apart by Steam's `SteamDeck`), release and build, the
  delay, rollback window, stick directions and this device's redo time; the link's totals for the whole battle
  (round trip, waits, guesses and wrong guesses by part; the 30-second figures now also add up into `Link::totals`);
  and the battle code's (go backs, frames run again, late frames, the longest gap, save and restore times). No address,
  nickname or input. Said twice, from the battle's own socket to the server's battle relay port.
- **The packet** (`port/host/d012_battle_report.hpp`): "D0NR", format 1, then the line, ASCII letters, digits and
  ` =./_-,:` only, at most 600 bytes. Its own four letters: a server from before drops it at its first check, where a
  "D0NL" packet of an unknown kind would be passed on to other copies as a battle's.
- **The server** (`port/server/d012_server.cpp`, `Options::report` in the relay): only from an address the relay
  admits (a player logged in), the line checked again and logged as `[report] …` without the address, at most six a
  minute from one address and 600 in all, and a line the same address sent in the last minute not again. The fields
  are listed in [Running a server](run-a-server.md); [Play online](play-online.md) tells players.
- `test_battle_report`: a report reads back; other characters become `_` as it is written; the battle link's
  packets, another format, an empty line, a longer one and a line with a character outside (a zero byte included:
  red-checked, as `strchr` finds the string's end) are refused; the server's limits.
- Needs the server deployed and a release; until then players' copies send to a server that drops the reports.
- **On the Steam Deck (V, 30 November, round 11):** the Deck's test install (Linux 32081eef) against this PC's copy
  (17d7b75b) through this PC's server built from this tree, one battle (10653209) played to its end on the home
  network. The owner turned the switch on in the Deck's menu (`online.battle_reports=1` in its settings). The server
  logged one `[report]` line for the Deck (both copies of the datagram came; one was taken), without an address:
  `side=join path=direct os=steamdeck ver=0.9.0 build=8fd3410b delay=1 window=7 stick=64 redo_each=11.3 rt=6/2/180
  ... guessed=137 wrong=27 wrong_parts=20,11,0,0 end=they_left frames=3604 back=13 rerun=30 most_at_once=6 ...
  late=19 longest_gap_ms=100.5 save_ms=1.3 restore_ms=1.9`. The PC's copy sent none, as designed: the test copy
  reaches the server by a test switch (`D012_ADHOC_SERVER`), which is a joined session, not Play online.
- Two first challenges in rounds 10 and 11 were "canceled" on the PC's screen ("connection timed out" on the Deck's);
  each second one went through. Not looked into; not new to these builds as far as is known.

**Built.**
- The link's 900-frame report (`[battle-net] frames N-M`) ends, with rollback, with "guessed N frames, M wrong
  (buttons a, left stick b, right stick c, mouse d)": the live frames of those 900 that ran on a guess, and the
  guesses the other's real input showed wrong, by what differed (`wrong_parts`, `d012_net.hpp`). One guess can be
  wrong in more than one part. Buttons include L2/R2/L3/R3, the dialogs' answers and the pad's connection.
- The rollback report (`[comm-battle] rollback to frame N`, since the battle began) adds "redoing frames took X ms in
  all, the longest Y ms" (from each restore until the game is back at the frame it had reached) and "N frames began
  over 40 ms after the one before, the longest gap Z ms". A battle frame is 33 ms; a frame shown one screen refresh
  late begins about 44 ms (90 Hz, the Steam Deck OLED) or 50 ms (60 Hz) after the one before, whether from a redo, a
  wait or the machine. It stands in for "frames whose work went over 33 ms", which the port cannot time apart from
  the game's own wait for the display. (Until the Deck round of 4.3 the line was over 50 ms; the figures before it
  are at 50.)
- Each go back and each late frame also gets a line of its own, at most 20 a 900-frame stretch (the report counts
  the rest), with the seconds since the battle's first frame, so it can be set against the once-a-second `[perf]`
  lines around it: "went back from frame F to frame T (N frames run again; the other's left stick guessed wrong):
  restoring R ms, redoing X ms", and "frame F began G ms after the one before: going back and redoing X ms, saving Y
  ms, the link Z ms (the rest: the game, drawing and the screen's pace)". Both copies number frames alike, so a late
  frame on one can be found beside a go back on the other. Added after the owner felt hitches in the Deck round
  (4.3).
- What it showed is in 4.3's tests: at 120 ms about 98% of live frames run on a guess and 3-9% of guesses are wrong;
  a rewind of 2-3 frames takes 7-8 ms to redo on this PC, the longest 11-36 ms. On the Steam Deck (4.3, below) the
  frames that began late told the two machines apart: the Deck none after the battle's start, this PC about one in 50.

### 4.2 Save only the frames that run on a guess (built 28 November, committed 29 November on its branch; tested on one PC and on the Steam Deck)

Before this change `comm_battle::before_dispatch` saved the whole state before every battle frame. A rewind only
ever goes back to a frame whose guess was wrong (`take_wrong_guess`), and a frame runs on a guess only if the other's
input for it has not come when it runs. So a frame whose input is already in when it starts is never rewound to, and
its save is never used.

**The change.**
- `before_dispatch` first takes in what has come (`net::battle::input_in`) and skips the save of a frame whose input
  from the other copy is in, or that is below the input delay. Frames redone after a rewind follow the same rule. A
  skipped frame's slot in the ring is marked as holding nothing (`port/host/d012_rollback_ring.hpp`), so an older
  frame's state there is never taken for it.
- A safety net: if the game is ever sent back to a frame with no save, it goes back to the latest earlier frame that
  has one and runs on from there, which reaches the same place. The log then says "frame N was not saved; going back
  to frame M instead". After the next fix it should not happen.
- **A stale wrong guess, found by the first test.** While frames were being redone after a rewind, the other's real
  input could come for a frame further on, and it was compared with that frame's guess from the run being redone. If
  they differed the game went back once more, for nothing: the redo was about to run that frame on the real input
  anyway. Before this change that redid a few frames needlessly. With it, the frame had no save, so the safety net
  caught it: at 200 ms, 31 and 42 times in the two copies, about one rewind in six. `trade_ahead` now drops a wrong
  guess noted for the frame being redone or a later one.
- The rollback report (`[comm-battle] rollback to frame N`) adds the frames that ran on a guess (part of 4.1), the
  frames saved and skipped, and the save time per save and per frame. `D012_NET_SAVE_ALL=1` saves every frame, as
  before (a test switch; the two copies need not match).

**Tests** (`test_rollback_ring`, all of `d012_tests` pass): the ring on its own (a skipped frame finds the save before
it; a skip empties its slot, so the older frame there is never taken); and a model of the battle loop (the other's
inputs 2 frames early to 5 late, guesses, rewinds, redone frames taking time, the battle a hash of every input).
Saving only the frames begun without the other's input, every rewind finds its own frame's save and every certain
frame's state matches a run on the real inputs. With the stale wrong guesses kept, as before, 24 of 512 rewinds find
no save of their own, as in the game. With every 50th save also skipped by mistake, the safety net keeps the battle
right. A ring that ignores its "nothing saved" mark fails five of the checks. The model is a copy of the loop, not
the loop itself. The `D012_ROLLBACK_TEST` soak was not run: it saves and restores the whole game, which this change
does not touch.

**In the game (V, 28 November).** Two copies of the full game on this PC (build `tools/local/port/build-d012-netcode`,
main dda648b1 and this change, PortableKit e36009b), through `dissidia012-server --loopback`, rollback 7, input delay 1
(auto), the Online Lobby route and a scripted fight from both players, each copy holding its packets
(`D012_NET_SIM`) for the round trip given. By frame 4,500, copy 1 / copy 2:

| Round trip | Frames that ran on a guess | Frames saved (of all begun, redone ones included) | Save time a frame (a save) | Rewinds (frames redone) | In step |
| --- | --- | --- | --- | --- | --- |
| 40 ms | 110 / 137 of 4,500 | 162 / 160 of about 4,510 (3.6%) | 0.18 / 0.17 ms (4.9 ms) | 7 / 7 (7 / 7, one frame each) | yes, to its end |
| 40 ms, again, with the stale-guess fix | 422 / 446 | 541 / 568 of about 4,540 (12%) | 0.6 / 0.7 ms (5.1 / 5.7 ms) | 14 / 15 (20 / 34) | yes, to its end |
| 120 ms | 4,375 / 4,268 | 4,548 / 4,486 of about 4,860 (92-94%) | 4.4 / 4.3 ms (4.4 / 4.3 ms) | 160 / 168 (188 / 202) | yes, to its end |
| 200 ms | 4,492 / 4,461 | 4,887 / 4,836 of about 5,120 (95%) | 4.4 / 4.9 ms (4.1 / 4.5 ms) | 174 / 174 (452 / 442) | yes, to its end |

- On a short connection almost every save goes: 96% in the steady 40 ms run, where each copy's slack was 11-14 ms. On this PC a save
  takes about 4.9 ms, so a frame's saving went from about 4.9 ms to 0.2 ms. The Deck's battles against Australia
  (section 3) had a slack of 8-18 ms too, so their 7-10 ms a frame should fall to about 0.3 ms (I; on the home network
  the Deck saved nothing at all once the battle was steady: below).
- On long connections almost every live frame runs on a guess, so nearly every frame is still saved: about 4.4 ms a
  frame here. Only the redone frames, whose input has come by then, skip. That cost is 4.4's to cut (copy only what
  changed) and 4.5's (more delay, fewer guesses).
- The stale-guess fix: at 200 ms the run before it went back 211 / 229 times and redid 607 / 654 frames; with it,
  174 / 174 times and 452 / 442 frames. At 120 ms, 182 / 174 (236 / 194) before and 160 / 168 (188 / 202) after, about the same.
- The second 40 ms run had two stalls on this PC (two 900-frame stretches took 31.2-31.8 s, with waits, and the
  slack swung to 63 / -36 ms). Most of its guessed frames came in those two stretches (224 / 151 and 78 / 132 of
  them); in its steady stretches 15-55 frames a stretch ran on a guess, as in the first run.
- No run printed "not saved" after the fix. One 900-frame stretch in each 120 ms run, and the first in the
  200 ms run after the fix, took 31.4-31.9 s with a few waits on one copy; the build before the fix did it too (I:
  this PC; not looked into).
- Not tried: Android, lockstep (no saves there), watchers (no saves there either), and a long connection with the
  Deck.

**On the Steam Deck (V, 28 November).** The owner played Jecht on the Deck's test install against the PC copy
playing Lightning by script, over the home network (4 ms round trip, direct, rollback 7, input delay 1), the Deck
hosting; battle 799237, 3,459 frames, in step to its end. Both sides built from this change: the Deck's Linux build
(WSL, main dda648b1 and this change, online hash `a18f6ebb…`, D012Native `6af87ca1`; its PortableKit also had the
menu fix 4f5dc41) and the PC build above. Per 900 frames:

| Copy | Frames 0-899 | Frames 900-1799 and 1800-2699 | Frames saved by frame 2,700 (a save) | Went back (frames redone) |
| --- | --- | --- | --- | --- |
| Deck (player 0) | 33.6 s; waited 33 times, 958 ms in all; 174 on a guess | 30.08 s, 30.03 s; no waits, no guesses | 206 of 2,735 begun, none after frame 900 (5.5 ms) | 5 (30, up to 8), all before frame 900 |
| PC (player 1) | 33.7 s; 275 on a guess | 30.08 s, 30.03 s; no waits, no guesses | 514 of 3,058, none after frame 900 (3.3 ms) | 125 (233, up to 3), all before frame 900 |

- Once the battle was steady, every frame on both copies began with the other's input in, so neither saved anything:
  on the Deck that is the 5.5 ms a save costs, on every frame, given back.
- The first 900 frames were slow because of the PC copy, not the link. In its first 20 seconds it stopped five times
  for 474-499 ms, each time waiting on its drawing thread, and the Deck waited for it. The Deck followed and caught
  up, and from frame 900 both ran at full speed.
- Those five stops were the test's own: each came with a screenshot (`w41` to `w45`) that the script watching for the
  Deck's challenge was still taking as the battle began (V, the PC log). A screenshot of the 1920x1088 window holds
  the game for about half a second. The watcher now stops once the battle links.
- The owner: "It felt a bit stuttery but ultimately, felt like a good recovery. It was the best out of a bad
  situation", and the first 30 seconds were "a great unintended test".

**On the Steam Deck again (V, 29 November)**, after this change was moved onto main 791f524d (the white-screen fix,
analog movement in battle): the Deck's Linux build D012Native `495ec950`, online hash `4e124c1a…`, the PC copy
`b2193620`, the same online hash. The owner played Jecht, the PC Lightning by script, the Deck hosting, over the
home network (direct, rollback 7, input delay 1, analog movement on for both); battle 16005127, 3,787 frames, in step
to its end (no difference reported, last check at frame 3,210). This time the round trip averaged 7-13 ms, with
peaks of 169-181 ms in every 30 s.

| Copy | Frames 0-899 | Frames 900-3599 (three stretches) | Frames saved by frame 3,600 (a save) | Went back (frames redone) |
| --- | --- | --- | --- | --- |
| Deck (player 0) | 31.6 s; waited 14 times, 387 ms in all, the longest 183 ms; 129 on a guess | 30.04 s each; no waits; 163 on a guess | 318 of 3,637 begun, 183 after frame 900 (5.6 ms) | 11 (26, up to 4) |
| PC (player 1) | 31.6 s; no waits; 169 on a guess | 30.04 s each; no waits; 172 on a guess | 504 of 3,973, 185 after frame 900 (3.5 ms) | 122 (251, up to 5) |

- From frame 900 about 7% of frames ran on a guess on each copy (the round trip's peaks), and only those were saved:
  on the Deck about 0.4 ms of saving a frame instead of 5.6 ms. In the battle of 28 November the round trip was a
  steady 4 ms and nothing was saved after frame 900.
- The PC went back far more often than the Deck: it guesses the owner's input, which changes often, while the Deck
  guesses the script's, which holds each move for about a second.
- The Deck's waits in the first 900 frames came from the PC again: two of the watcher's screenshots landed in the
  battle's first seconds before it was stopped (each held the PC 464-488 ms; V, the PC log). Rollback covered the
  first 233 ms of each (7 frames), and the Deck waited for the rest.
- The white screen for good after a lost link (PortableKit patch 0131, from the analog merge; tested on Windows only
  before): after the battle the owner had the PC's server closed on purpose. The Deck lost the server, left the
  battle's group, failed to rejoin the lobby, showed the game's own "An error has occurred. (0x80410B0E)" and left
  ad hoc play (V, the Deck's log), with no white screen. The owner: "no white screen. the fixes all work".

### 4.3 Fewer wrong guesses (built 29-30 November, tested on one PC and on the Steam Deck, committed)

The guess is "the same input as last frame", and inputs are compared byte for byte, including both sticks at full
resolution and the mouse (`same_input`, `d012_net.cpp`, V). [Online, what comes next](online-next.md) 5.5 and
5.8 already found that a moving stick is a wrong guess nearly every frame it moves. Plan piece 7 (stick quantising)
was never built. Two options:

- Send a stick inside its dead zone as exactly centre, on both copies. The battle cannot tell the difference, so it
  costs nothing in feel. The port's analog walking and camera dead zones decide where "inside" is. **Built.**
- Round the sticks to fewer steps, if 4.1 shows moving sticks are most of the wrong guesses. This changes feel
  slightly, so try it carefully. **Built** (below): the left stick's direction, which changes nothing the battle
  reads but the walk's angle, by at most 2.8 degrees.

**What was found first.** A stick left alone was never a wrong guess: PortableKit already sends a stick inside its
own dead zone (the menu's Dead zone, `input.dead_zone`, 0.15 by default) as exactly 0x80 (V, `host/input/stick.cpp`,
`gpu/vulkan_renderer.cpp`). The study's "a resting stick that jitters by one step counts too" was wrong for that
case. What remains is a stick nudged a little past PortableKit's dead zone, by a thumb resting on it or a worn stick:
it moves nothing in the battle, yet its bytes change from frame to frame.

**The change.** `sample_mine` (`d012_comm_battle.cpp`) sends such a stick as exactly 0x80
(`port/host/d012_stick_rest.hpp`). Each test is the one the battle's own readers make:
- the left stick rests only when the game's dead-zone routine (main 0x08872138: each axis less 127.5, nothing within
  100, so no direction and a zero vector; the dead zone read from the game) and the port's analog walk (the longer
  axis's push, nothing up to `D012_STICK_DEAD_ZONE`, 0.1, which both copies must share) both read no push;
- the right stick rests axis by axis within the player's camera dead zone (0.18 by default; the other copy uses the
  same value for this player's camera), or always without the right-stick camera. The camera's own reading
  (`stick_axis`, `d012_camera.cpp`) now comes from the same header, so the two cannot differ.

Each copy runs on the bytes sent, whatever they are, so this cannot part the battles; it only changes which bytes
go. `D012_NET_NO_REST=1` sends the sticks as they are (a test switch; the two copies need not match).

**Tests** (`test_stick_rest`, `test_wrong_parts`; all of `d012_tests` pass). The game's test, checked against the
replay track's copy of it (which matches the game's recorded replays) for every pair of bytes; the walk's and the
camera's edges; and, for every pair of bytes and four walk and three camera dead zones, that the battle reads the
rested stick exactly as it read the stick before. Red-checked: a rest that ignores the game's eight directions, or a
camera rest 0.05 too wide, fails them.

**In the game (V, 29 November).** Two copies on this PC (build `tools/local/port/build-d012-netcode42`, main dc73431b
and this change, D012Native `d35bada5`), through `dissidia012-server --loopback`, 120 ms (`D012_NET_SIM=60` on each),
rollback 7, input delay 1, the Online Lobby route and a scripted fight from both players with buttons and sticks,
4,500 frames. Each fight ran with the change and without (`D012_NET_NO_REST=1`). Copy 1 / copy 2:

| Fight | Rest | Guesses wrong (buttons, left stick, right stick) | Rewinds (frames redone) | Redoing took |
| --- | --- | --- | --- | --- |
| Left stick nudged on one axis (0.16-0.2), buttons | on | 125 / 132 (125 / 132, 0 / 0, 0 / 0) | 115 / 114 (128 / 134) | 0.90 / 1.06 s |
| the same | off | 384 / 367 (127 / 119, 257 / 248, 0 / 0) | 334 / 339 (384 / 367) | 2.67 / 2.54 s |
| Both sticks nudged (0.2-0.26), a walk, buttons | on | 295 / 226 (169 / 117, 126 / 109, 0 / 0) | 215 / 212 (296 / 226) | 1.63 / 1.42 s |
| the same | off | 321 / 365 (124 / 150, 121 / 138, 78 / 78) | 277 / 261 (321 / 365) | 2.02 / 2.12 s |

- Every fight stayed in step to its end. Each 900-frame stretch took 30.0-30.1 s, except the first and last of the
  first fight with the change, 30.2-30.3 s on both copies, with one 205 ms gap (I: this PC; the rest of that fight
  ran at full speed).
- The nudges that rest went from about 250 wrong guesses a copy to none (left stick) and from 78 to none (right
  stick), and the rewinds fell by two-thirds in the first fight and a fifth in the second.
- In the second fight the left-stick nudges pushed both axes at once. PortableKit's stick turns the circle into the
  nub's square, so those were pushes of about 0.165, past the walk's 0.1: the fighter really walked, and they went
  as they were, as they should.
- Wrong button guesses differ between the two runs of a fight by the script's timing (its steps fall on different
  frames).
- At 120 ms about 98% of live frames ran on a guess (4.1): the change cuts rewinds, not saves.
- Moving sticks remain a wrong guess nearly every frame they move; rounding them is the second option above.

**On the Steam Deck (V, 29 November).** The owner played Jecht on the Deck's test install against the PC copy
playing Lightning by script, the Deck hosting, over the home network (direct, 4 ms round trip, rollback 7, input
delay 1); battle 10633216, 3,732 frames, in step to its end. Both sides built from 4.1 and 4.3: the Deck's Linux
build D012Native `37b09481` (the 4.2 WSL folder built again), the PC copy `d35bada5`, online hash `a98337f2…` on
both. Between moves the PC's script rested a thumb on both sticks, one axis at a time (0.17-0.2 on the left,
0.23-0.25 on the right). Each copy's log:

| Copy | First 900 frames | Each 900 after | Guessed (wrong: buttons, left stick, right stick) | Rewinds (frames redone), redoing took | Frames begun over 50 ms after the one before |
| --- | --- | --- | --- | --- | --- |
| Deck (player 0) | 30.8 s; waited 16 times, 224 ms in all, the longest 169 ms | 30.04-30.05 s; no waits | 139 (0, 7, 0), then 4, 5, 3 (left stick 2, 2, 1) | 8 (12), 122 ms | 3, all before frame 900, the longest 195 ms |
| PC (player 1) | 30.4 s; no waits | 29.99-30.09 s; no waits | 134 (20, 92, 0), none after frame 900 | 79 (109), 520 ms, all before frame 900 | 12, then 18, 17, 12 a stretch; the longest 92 ms |

- At 4 ms with one frame of delay the other's input is nearly always in before it is needed: after the first 900
  frames the Deck guessed 3-5 frames a stretch and the PC none. At this distance the rest has almost nothing to do;
  it matters on longer connections (the 120 ms table above).
- No guess on either side was wrong on the right stick, with the PC's script resting on it every few seconds (I:
  thin, as the Deck guessed only about 150 of the PC's frames). The Deck's few wrong guesses were the PC's left
  stick, which the script also walks with.
- The PC's wrong guesses all came in the first 900 frames, while the round trip peaked at 171 ms as the battle began:
  the owner's left stick and buttons. The log cannot say whether those were moves or a resting thumb.
- The Deck began only 3 frames late, all as the battle began. That start was the test again, as in rounds 3 and 4
  of 4.2: the screen watcher's last screenshot of the PC (asked for at frame 5,890, the line before the link) was
  taken as the battle linked, and the PC's drawing thread spent 469 ms of that second on it and showed 27 frames
  instead of 60 (V, the PC log). The Deck waited for it 16 times (224 ms in all, the longest 169 ms) and showed 48-57
  frames a second for its first five seconds. The watcher checks for the link before each screenshot, and the battle
  linked while this one was being taken: next time it stops before the last Next.
- The owner felt "a bit of slow down or stutters during the battle". Besides the start, the Deck's once-a-second
  lines show four single-frame hitches and four spikes on its graphics chip (V): a frame of 35 ms on screen instead of
  17 at about 16, 17 and 75 seconds in, and the graphics chip taking 16-25 ms for a frame at about 10-11 (frames
  shown up to 14 ms late), 28 and 110 seconds. The Deck went back 8 times in the battle (5 after frame 900), each
  redo 10-12 ms, the longest 32 ms. Whether a hitch was a redo or the graphics chip, the log cannot say: rewinds
  carry no time.
- The PC began about one frame in 50 late, up to 92 ms, with no waits and nothing redone after frame 900, so those
  are this PC's own (I); the two-copy runs above showed the same, 82-100 a battle. They did not reach the Deck (no
  waits there). Not looked into.
- The new lines read the same on Linux as on Windows; no errors on either side.
- Not tried: a long connection over the internet, where most frames run on a guess and a resting thumb would
  matter.

**On the Steam Deck again, with a line for each hitch (V, 29 November).** To find the hitches the owner felt, each
go back and each late frame got a line of its own (4.1); the Deck's Linux build D012Native `4469bff8`, the PC copy
`de280036`, online hash `645aa7e5…`. The screen watcher was stopped before the battle began. Battle 10712496, Jecht
(the Deck, hosting) against Lightning (the PC's script), Lv 50, 4,418 frames, in step to its end, the same home
network. The owner: stutters "mostly at the start with a few sprinkled throughout" in the round before; this time the
start was clean (both copies 30.1 s for the first 900 frames, no waits). What the Deck's lines show, by size:

| When (seconds in) | Deck frame began late by | Cause in the lines |
| --- | --- | --- |
| 27.4, 30.9, 32.2, 32.8, 33.1, 35.0 | 22-74 ms (frames of 55-107 ms) | going back 2-5 frames: redoing 26-73 ms |
| 114.8, 115.7 | 84 ms, 25 ms | going back 5 and 1 frames: redoing 80 and 22 ms |
| 44-48 (from the `[perf]` lines; the late-frame lines of that stretch went past the 20-line limit) | frames shown up to 78 ms apart | the Deck's graphics chip, up to 39 ms a frame; no going back |
| 7-26, scattered | 7-17 ms (frames of 40-51 ms) | nothing from the link: the game and drawing (the chip took 15-29 ms on its slowest frame in 19 of the first 30 seconds) |

- **Going back costs the Deck about 13-16 ms a frame redone**: the game's frame without drawing, about 9 ms, plus
  saving it again when the other's input for it is still missing (about 6 ms), after a restore of 4-6 ms. A 5-frame
  go back is 70-80 ms, two to five frames of picture lost. On this PC the same is 3-4 ms a frame.
- **Why it went back.** From 27 to 35 seconds both copies guessed and went back at once (the Deck 7 times and the PC
  11 in the lines shown), and the round trip, 4 ms on average elsewhere, reached 175 ms: the delay was on the path between the two
  machines (I). The Deck's wifi had power saving off and a signal of -57 dBm (V). At 114-116 seconds the round trip
  stayed under 20 ms, so the PC copy itself fell behind (I: its slowest frame gap in that stretch was 232 ms; the
  lines that would show it went past the limit).
- **The graphics chip.** With the same drawing as the round before (about 3,600-3,900 draws a second), the Deck's
  chip took 6.9 ms a frame on average in the first 30 seconds against 3.9 in the round before, with spikes to 39 ms;
  the Deck ran on its battery (34% after the battle). Not the netcode; why the chip was slower is not known.
- **What would help.** Saving and restoring less (4.4, copying only the memory that changed) cuts the part of each
  redo that is saving and restoring, about half of a 5-frame go back on the Deck. A second frame of input delay
  on wifi (4.5) would have absorbed most of the 27-35 second spike without going back, at 33 ms more delay to
  every press.
- The 20-line limit filled with ordinary 40-45 ms frames (on the PC, its own pace) and hid the moments that
  mattered most; a larger limit, or lines only for frames that lost a refresh to the link, would keep them.

**Round the sticks: the second half (built 30 November, on the owner's "Round the sticks (4.3)"; committed on "Commit as it is").**
Round 9 settled the "if": with the owner's thumb on the Deck's left stick (Analog movement in battle on), the PC's
guesses of the Deck's input were wrong 185-441 times every 900 frames, 80% of them the left stick (154-416) and the
rest buttons (38-88). A thumb moves the stick's bytes nearly every frame, even when the fighter's walk does not
change.

What the battle takes from the left stick (V, [analog movement](analog-movement.md) 1 and 3): the game's eight
direction bits (each axis past 100 of 127.5; the game's float vector exists but no battle code reads it); with the
player's analog walk, whether the stick is past the walk's dead zone, and its direction. The walk has one speed: how
far the stick is pushed past the dead zone changes nothing. So nothing the battle reads needs the stick's exact bytes.

**The change** (`port/host/d012_stick_round.hpp`, after `stick_rest` in `sample_mine`): a moving left stick goes out
as a fixed point for what the battle reads from it. For a player with analog walk, its direction rounded to one of 64
(within 2.8 degrees), at the furthest push on that direction the battle reads as the same bits and a walk. Just off a
diagonal, a stick can have one axis's bit and not the other's, which the diagonal itself cannot carry; there the next
nearest direction (0.2% of walking stick positions, at most 5.2 degrees off). For a player who walks in eight directions, one of
nine points, by the bits alone. Each copy runs the bytes sent, so this cannot part two battles; it only changes which
bytes go. The leading copy's choice counts for both (ABOUT's last byte; link version 11): 64 by default, or
`D012_NET_STICK_STEPS` (0 sends the stick as it is). Both copies log it as the battle links.

- `test_stick_round`: all 65,536 stick positions at 32, 64 and 128 directions keep the game's bits and walking or
  not; every walking one has a fixed point; the walk's direction is within a step (at 64, 99.8% within half a step, the worst 5.2 degrees);
  a rounded stick sent again is unchanged; an eight-way walker sends nine points.
- A model of a thumb holding a direction (V, a program on the header; each axis wobbling a byte or two a frame,
  the push drifting): the sent bytes changed on 86-98% of frames as they were, 10-21% rounded to 64 directions;
  a stick turning a full circle in 3 seconds, 100% and 76%.

**Two copies on this PC (V, 30 November).** A 200 ms round trip (`D012_NET_SIM=100` on each), 4,500 frames of the
scripted fight with held left-stick directions wobbling about a byte every 6 frames, and a quarter turn; both in step
to the end. p47a as built (64 directions), p47b with `D012_NET_STICK_STEPS=0` on the leading copy. Copy 1 / copy 2:

| | p47b: sent as it is | p47a: 64 directions |
| --- | --- | --- |
| Left-stick wrong guesses, each 900 frames | 69-105 | 26-40 |
| Button wrong guesses, each 900 frames | 23-34 | 17-29 |
| Went back | 327 / 324 times | 202 / 199 times |
| Frames run again | 901 / 892 | 553 / 505 |

- The stick's wrong guesses fell by about 60%, the go backs and frames run again by about 40%. What remains of the
  stick is the script's real moves: starting, stopping and turning.
- Windows D012Native 28e8a8f2 and Linux 1b84e492 share online hash 8ff5e8fc; the port's tests pass on both (WSL).

**On the Steam Deck (V, 30 November, round 10, on the owner's "Deck round first").** The Deck's test install
(1b84e492; 4.5's 6627beee in `Dissidia012-testinstall-before-p47`) against this PC's copy (28e8a8f2) at a 200 ms
round trip (`D012_NET_SIM=196`), the PC's copy leading, as in round 9: 2 frames of delay both times. The owner as
Jecht with analog movement on; both battles in step to the end. Battle A (10436442): 64 directions, which the Deck
logged. Battle B (6666183): `D012_NET_STICK_STEPS=0` on the PC's copy, so the Deck sent its stick as it was. What
matters here is the PC's guesses of the owner's input, over the first 4,500 frames:

| | Battle B: as it is | Battle A: 64 directions |
| --- | --- | --- |
| Left-stick wrong guesses, each 900 frames | 477, 363, 149, 350, 170 (1,509 in all) | 496, 206, 236, 184, 128 (1,250) |
| Button wrong guesses, in all | 302 | 319 |
| The PC went back | 1,204 times, 1,979 frames run again | 926 times, 1,650 frames |

- With a real thumb the stick's wrong guesses fell by about a sixth and the go backs by about a quarter, against
  60% and 40% for the script's held directions. Between one 900-frame stretch and the next they varied by three times
  (149 to 477 in battle B alone), so the gain is within how differently the two battles were played.
- So most of a real thumb's changes are real changes of direction or of walking, not wobble: a player in battle keeps
  turning. Rounding to fewer directions (32) would cut a little more, at up to 5.6 degrees off; how much would need
  the raw stream of a real battle, which no log keeps yet.
- The Deck's own time to run a frame again: 11.1 and 11.5 ms; now 11.3 ms from 650 frames.

### 4.4 Copy only the memory that changed (built 29 November, tested on one PC and on the Steam Deck, committed; PortableKit patches 0135-0137)

In a recorded battle a frame changes a median of 29 of 512 pages of 64 KiB (V, [online, what comes next](online-next.md) 5.3),
so about 2 MiB, against 43 MiB copied today. Restores shrink in the same way. This was plan piece 8 and was never
built. Windows has write watches (`VirtualAlloc` with `MEM_WRITE_WATCH`, then `GetWriteWatch`), which means
allocating guest RAM that way. Linux has soft-dirty page bits. Android kernels may lack them; there, keep full copies
or protect pages and catch the first write. This is the fix for long connections and slower devices.

**Measured first (V, 29 November, started on the owner's "Commit and merge. Then start 4.4").** PortableKit's
`snapshot` now times each part of a save and a restore, and with `D012_SNAPSHOT_PROFILE=1` compares each save's RAM
with the save before it, block by block (PortableKit branch `snapshot-dirty`, then not committed; the battle's 900-frame
report prints it). Two copies on this PC at 120 ms (nearly every frame saved), 4,500 frames, in step:

| Part | A save | A restore |
| --- | --- | --- |
| Guest RAM kept (658 blocks of 64 KiB, 41 MiB) | 3.4-3.5 ms | 2.7-3.2 ms |
| VRAM (2 MiB) | 0.2 ms | 0.1-0.2 ms |
| The kernel's objects | under 0.05 ms | under 0.05 ms |
| The modules' own state | 0.4 ms, growing to 1.7 ms by frame 4,500 | 0.1, growing to 0.4 ms |

- Between one save and the next, 30-35 of the 658 blocks changed (5%), never more than 42: copying only those would
  take the RAM part from about 3.4 ms to about 0.2 ms here, and a restore needs only the blocks changed since the
  frame it goes back to.
- The modules' part grows because of the ATRAC decoder (`hle_atrac.cpp`): for streamed music that loops it keeps
  every byte the game has given it from the loop's start (`trim_stored`), so the bytes a save copies grow as the
  track plays, to several MiB. Keeping those bytes in shared pieces that a save points to instead of copying would
  stop the growth on every device, without anything platform-specific.

**The plan.**
1. The ATRAC bytes in shared, unchanging pieces (PortableKit, all devices).
2. RAM kept as 658 shared blocks: a save points to the blocks of the save before for every block not written since,
   and copies only the written ones; a restore copies back only the blocks written since the last save and those
   that differ between that save and the one restored. States stay independent, so the rest of the port is unchanged.
3. Which blocks were written comes from the system: on Windows a write watch on guest RAM (`MEM_WRITE_WATCH`, so
   guest RAM is allocated with `VirtualAlloc`); on Linux the page scan of newer kernels (`PAGEMAP_SCAN` with a
   userfaultfd write watch, kernel 6.7 on) or soft-dirty bits, whichever the Deck's kernel has; anywhere else, or when
   neither works, every block counts as written (today's full copy). Writes the system sees include the kernel's own
   (file reads into guest memory), so no write can be missed.

**Built (29 November, on the owner's "Yes, in that order"; PortableKit patches 0135 ATRAC, 0136 display lists, 0137
snapshots, committed on the owner's "Yes, commit 4.4 now").**
- **ATRAC** (`host/audio/stored_bytes.hpp`, `hle_atrac.cpp`): the streamed bytes are kept in pieces, one per time the
  game adds data, never changed once added; a save state shares them. What the decoder can read is exactly what one
  contiguous buffer gave before (`test_stored_bytes`: 20,000 random adds, drops, clears and reads against the old
  buffer, and earlier copies keeping their bytes; red-checked with a broken drop).
- **Display lists** (`hle_media.cpp`): measuring found a second growth. Finished display lists were dropped only by
  `sceGeDrawSync`, which Dissidia does not call in battle, so one or two a frame piled up and every save copied them
  all. Only the newest 64 finished ones are kept now (the PSP has 64 lists and gives a finished one's id out again);
  a dropped one still reads as finished.
- **RAM in shared pieces** (`host/snapshot.cpp`): kept RAM is cut into pieces of up to 64 KiB where the system's
  blocks begin. A save copies only the pieces written since the last save or restore (the base) and shares the rest
  with the base; a restore copies back only the written pieces and those that differ between the base and the state
  restored. A piece no state holds any more is used again. States stay independent.
- **Which RAM was written** (`psprecomp::GuestMemory::take_written_blocks`): guest RAM and VRAM are whole pages of
  their own. Windows: `VirtualAlloc` with `MEM_WRITE_WATCH`, read and reset by `GetWriteWatch`. Linux (not Android):
  userfaultfd's asynchronous write protection on guest RAM (`UFFD_FEATURE_WP_ASYNC`, user-mode-only so it needs no
  privilege), read and protected again by `PAGEMAP_SCAN` (kernel 6.7 on; the Deck runs 7.2.7 on SteamOS 3.9.5, V).
  Anywhere else, or if a step fails, every block counts as written: today's full copy, with old pieces used again.
  `PSPRECOMP_NO_WRITE_TRACKING=1` turns it off.
- **A check on every save**: each save compares four of the pieces it shares with RAM, in turn (about 0.02 ms). A
  mismatch would be a write the system did not report, which could part two copies of a battle: it is logged and the
  rest of the run copies all of RAM. `D012_SNAPSHOT_VERIFY=1` compares every shared piece (for testing).
- The battle's 900-frame report adds a line: each part's time, the pieces copied, how writes are known, and the
  pieces checked.

**In the game, this PC (V, 29 November).** Two copies at 120 ms (`D012_NET_SIM=60` on each), 4,500 frames, the same
scripted fight; all in step to the end. Copy 1 / copy 2:

| | Before 4.4 (p44b, ATRAC already fixed) | With 4.4 (p44d) |
| --- | --- | --- |
| A save | 4.41 / 4.40 ms | 0.75 / 0.72 ms |
| A restore | 3.59 / 3.49 ms | 1.34 / 1.27 ms |
| Redoing frames, in all / the longest | 836 / 947 ms; 61 / 48 ms | 478 / 447 ms; 9.8 / 9.3 ms |
| Frames begun over 40 ms late; the longest gap | 188 / 171; 212 / 284 ms | 106 / 114; 86 / 86 ms |
| Each 900 frames took | 30.0-30.5 s | 30.0-30.05 s |

- With every shared piece checked (`D012_SNAPSHOT_VERIFY=1`, p44c), about 546,000 a copy each 900 frames: none had
  changed unreported. A save copied 53-57 of the 658 pieces on average (Windows reports a page written even when the
  value written was the same), at most 64 after the first.
- The modules' part of a save went from 0.4-1.7 ms (growing) to about 0.01 ms (flat): ATRAC 742 ms each 900 frames to
  5, media 455 to 11.
- Before the ATRAC fix (p44a), a save was 4.0-5.8 ms and growing.
- With the spot checks as players will run them (p44e): about 3,600 shared pieces checked a copy each 900 frames,
  none wrong; a save 0.70 / 0.71 ms, a restore 1.23 / 1.22 ms; in step.
- `test_written_blocks` (the port's tests now link PortableKit's runtime): a 32 MiB guest, writes through the HLE's
  paths, a raw pointer and a pipe read by the system straight into guest RAM must name exactly those blocks. Windows
  (write watch): passes. WSL's Linux 5.15 has no asynchronous write protection, so there it takes the full copy, as
  designed, and passes that way. On the Deck (Linux 7.2.7, run from `/tmp`), the page scan names exactly those
  blocks; the four tests that read the repository's own files fail there, as the repository is not on the Deck.
- Not tried: Android (full copy expected), a battle against an older build (the online hash differs, so they would
  not be matched).

**On the Steam Deck (V, 29 November, round 7, on the owner's "The deck is online, you can send 4.4 to the
testinstall folder").** The Deck's test install (Linux build aa6d4e16, the old program files in
`Dissidia012-testinstall-before-p44`) against this PC's copy (74fcde7f) through the server on this PC, as in rounds
5 and 6: the owner as Jecht on the Deck, the PC's scripted Lightning, Orphan's Cradle, 4,418 frames, in step to the
end. The Deck's figures:

| | Round 6 (before 4.4) | Round 7 (with 4.4) |
| --- | --- | --- |
| Round trip | spikes to 175 ms | 4 ms on average, at most 20 |
| Went back; frames run again | 16 times; 39 | 2 times; 5 |
| A save | 5.9 ms | 2.1 ms on average; 1.4 ms after the first, which took 27.3 ms |
| A restore | 5.1 ms | 1.8 ms |
| Redoing frames: each frame; the longest | 12.0 ms; 74.8 ms | 12.4 ms; 49.4 ms (4 frames) |
| Frames begun over 40 ms late; the longest gap | 55; 117 ms | 6; 87 ms |

- Writes were known by the Linux page scan; the spot checks compared 212 shared pieces, none changed unreported.
- The wifi was calm this time, so the go-backs were few; the fewer late frames are mostly that, not 4.4.
- What 4.4 changed shows in a save and a restore. Redoing a frame still costs about 12 ms on the Deck: the game's own
  frame, which 4.4 does not touch. A redo of 4 frames is still about 50 ms.
- The Deck's longest frames came at 39 s: the PC's copy paused 197 ms (its own game, drawing or screen;
  no save or go-back on the PC, and a frame's hold for the balance is at most 3/4 of a frame), so the Deck ran frames
  on a guess. Its first save of the battle copied all 658 pieces (27.3 ms, a 60 ms frame), and then 2 guesses were
  wrong: a 4-frame redo, an 87 ms frame.
- **The first save copies everything.** With 4.2, a battle with good inputs saves nothing until a frame first runs
  on a guess, here 39 s in; that save has no base and copies all of RAM (27 ms on the Deck, 14 ms on this PC). The
  saves after it copied 64-81 pieces, even after 50 s or more without a save, so one full save as the battle links
  (during its opening, where a hitch is not felt) would make that first save small too. Built next.

**The first save (built 29 November, on the owner's "Yes, build the first-save fix"; tested on one PC and on the Steam
Deck).** The battle's
first frame is always saved, even with the other's input in (`RollbackRing::any_saved`, `before_dispatch`). A ring
slot keeps its state after a skip, so from then on every save has one to share memory with. That save's copy gets a
line of its own (`frame N saved first, X of 658 RAM pieces copied (Y ms)`) and is kept out of the 900-frame figures, so
their "the most" shows the largest ordinary save. `test_rollback_ring` checks that a new or resized ring asks for a
save and that skips never ask again (red-checked). Two copies on this PC with 20 ms between them (p45a,
`D012_NET_SIM=10` each), 4,500 frames, in step:
- The first frame the rollback code sees, frame 1, was saved first: all 658 pieces, 18.6 / 19.5 ms, in the battle's
  opening.
- No later save copied more than 58 pieces, the first on a guess included (frames ran on a guess 15-17 times each
  900 frames): 0.4-1.1 ms of RAM a save.
- The spot checks found nothing changed unreported.
- Windows D012Native e75af342 and Linux a2028fdb share online hash c01bdb7e.

**On the Steam Deck (V, 29 November, round 8, on the owner's "Yes, install on the deck's test install").** The Deck's
test install (a2028fdb; the Jecht Square build it replaced is in `Dissidia012-testinstall-before-p45`) against this
PC's copy (e75af342), set up as in round 7: the owner as Jecht, the PC's scripted Lightning, Orphan's Cradle, battle
1018542, 5,319 frames, in step to the end. The Deck's figures:

| | Round 7 (4.4) | Round 8 (4.4 + the first save) |
| --- | --- | --- |
| The whole copy | at 39 s, on the first guess: 27.3 ms, a 60 ms frame | at frame 1 (0.07 s in): 35.9 ms, a 68 ms frame in the opening |
| The first save on a guess | that whole copy | 29.69 s in: 3.4 ms |
| A save after the whole copy | 1.4 ms | 1.5 ms (82 saves; RAM 0.7-2.3 ms, the most 78 pieces) |
| A restore | 1.8 ms | 1.7 ms |
| Went back; frames run again | 2 times; 5 | 11 times; 24 |
| Redoing frames: each frame; the longest | 12.4 ms; 49.4 ms (4 frames) | 11.3 ms; 97.4 ms (8 frames) |
| Frames begun over 40 ms late; the longest gap | 6; 87 ms | 20; 130 ms |

- What the fix is for worked: the battle's one whole copy came in its opening, and the first save on a guess, half a
  minute in, copied 3.4 ms' worth, not all of RAM.
- The page scan knew the writes; the spot checks compared 328 shared pieces, none changed unreported.
- More went back this time because more guesses were wrong (11 of 65 frames on a guess, mostly buttons), not
  because of the fix. The round trip was 4 ms on average, at most 38.
- The longest frame (130 ms at 102.4 s) had the same cause as round 7's: the PC's copy paused 313 ms (its own
  frame; that second it ran at 72% speed with drawing at 18.8 ms a frame against 6.5 the second before, nothing
  from the link, a save or a go-back), so the Deck ran 8 frames on a guess and redid them. The PC copy runs in a
  background window; its own pauses (60-313 ms, at least 12 in the battle) are not explained yet.
- The rollback report's "a save" counted the first save in its average (1.89 ms with it, 1.48 without). Since this
  round it reads "a save after the first" and leaves it out, as the 900-frame lines do (`Rollback::whole`); the
  build that ran round 8 still has the old line.

### 4.5 Input delay against rollback, by distance and device (built 29 November, tested on one PC and on the Steam Deck, committed 30 November)

With rollback on, the automatic delay is 1 frame for any round trip under about 440 ms (`delay_for` less the window,
`d012_net.cpp:1171-1174` and `:1278-1279`, V). At 200 ms that means redoing 2-3 frames about 80 times a minute
(section 3). A Deck or phone may not have time for that within 33 ms (I). Each copy could measure its own save and frame
cost, send it in HELLO, and the leading copy could keep the window to what the slower device can redo, putting the
rest into delay. For example, 2 frames of delay at 200 ms would roughly halve the frames redone (I).

Also: the Network page had no rollback row; it was a settings.ini key only (planned in [online, what comes next](online-next.md)
5.8). A row (Rollback: On / Off) would let players who prefer the lockstep's feel choose it. Built below.

**What rounds 7 and 8 added.** Running a frame again costs the Deck 11.3-12.4 ms and this PC about 4.2 ms (the game's
own frame; 4.4 made the save and restore around it small). With 1 frame of delay, a guess covers the input's trip
less a frame: at 200 ms, 2-3 frames, so each wrong guess makes a Deck frame 25-36 ms late. On the home network a guess
covers nothing and the delay is already 1, so this is only for longer connections.

**Built (29 November, on the owner's "Let's do 4.5 next"; committed 30 November on "Yes, commit now").**
- **The rule** (`port/host/d012_rollback_delay.hpp`): a guess may cover no more frames than the slower copy can run
  again in 25 ms (`kRedoBudgetMs`, about 3/4 of a frame), at least 1 and no more than either copy's window; the delay
  is what the connection needs (`delay_for`, as without rollback) less those frames, at least 1. If either copy has
  rollback off, the delay covers the whole trip. With the measured times, a PC may cover 5 frames and the Deck 2: two
  PCs keep 1 frame of delay up to about a 370 ms round trip (before, about 440); against a Deck it is 1 frame up to
  about 170 ms, 2 at 200 ms and 3 at 300 ms.
- **Each copy's time** is learned from its own battles: at the end of a battle that ran at least 5 frames again,
  their time joins `rollback-redo.txt` in the data folder (weighted by frames, older battles counting for at most 300).
  Until then a platform's guess: 5 ms on Windows and macOS, 12 ms elsewhere. `D012_NET_REDO_MS` sets it for a test,
  `D012_NET_REDO_BUDGET` the 25 ms.
- **The link**: ABOUT (sent with HELLO and WELCOME) now ends with the copy's rollback window, its time in tenths of a
  ms and the frames it was learned from; the link's version is 10. The leading copy's delay line says what rollback
  covers and both times. Before, the leading copy took its own window off the delay without knowing whether the other
  copy had rollback on.
- **The Rollback row** (Network page, Online battles, below Always through the server): On (the setting's `auto`,
  the default: on through Play online) or Off (`off`). The window is now read as each battle opens, so a change counts
  from the next battle. The Input delay row's help text and [Play online](play-online.md) say how Auto now works.
- `test_rollback_delay`: the rule with the measured times, windows and rollback off, learning, and the file
  (red-checked: ignoring the other copy's time fails the PC-against-Deck case).

**Two copies on this PC (V, 29 November).** A 200 ms round trip (`D012_NET_SIM=100` on each), 4,500 frames of the
scripted fight, both in step to the end. In p46a copy 2 counted a frame run again as the Deck's 11.3 ms
(`D012_NET_REDO_MS`); in p46b neither did. Copy 1 / copy 2:

| | p46b: both PCs, delay 1 (as before) | p46a: one "Deck", delay 2 |
| --- | --- | --- |
| The leading copy's line | rollback covers 3 of 4 frames | rollback covers 2 of 4 frames |
| Went back | 116 / 114 times | 116 / 114 times |
| Frames run again | 301 / 288 (about 2.5 a go back, at most 4) | 184 / 167 (about 1.5, at most 3) |
| Redoing frames, in all | 957 / 909 ms | 524 / 492 ms |
| Frames begun over 40 ms late | 208 / 187 | 140 / 125 |

- As many wrong guesses either way (buttons, 32-40 each 900 frames at the end); each one now redoes a frame less.
  At the Deck's 11.3 ms a frame that is a go back of about 17 ms instead of 29.
- Learning the time at a battle's end was not reached here: the scripted test closes the copies inside the battle.
- Windows D012Native 62be1f09 and Linux 6627beee share online hash 579c7ada; the port's tests pass on both (WSL).

**On the Steam Deck (V, 30 November, round 9, on the owner's "Deck round first").** The Deck's test install (6627beee;
4.4's a2028fdb in `Dissidia012-testinstall-before-p46`) against this PC's copy (62be1f09) holding its packets 196 ms
(`D012_NET_SIM=196`): a 200 ms round trip. The PC's copy challenged, so it led and chose the delay. The owner as Jecht,
the PC's scripted Lightning, Orphan's Cradle, both battles in step to the end, no waits. Battle A (7574384) as built:
"rollback covers 2 of 4 frames", 2 frames of delay. Battle B (444629) with `D012_NET_REDO_BUDGET=1000` on the PC's
copy: 1 frame, as before 4.5. The Deck's figures over the first 4,500 frames of each:

| | Battle B: delay 1 (as before) | Battle A: delay 2 (4.5) |
| --- | --- | --- |
| Went back; wrong guesses | 186 times; 526 frames run again | 185 times; 344 frames run again |
| Frames a go back ran again | most often 3, at most 7 | most often 2, at most 4 |
| Redoing, in all; a go back (median of the lines shown) | 6.0 s; 33.5 ms | 3.8 s; 21.9 ms |
| The longest redo; the longest gap between frames | 87.1 ms; 122.7 ms | 39.3 ms; 74.0 ms |
| Frames begun over 40 ms late | 193 | 192 |
| The late frames' gap (median of the lines shown); over 60 ms | 68.7 ms; 54 of 69 | 56.9 ms; 6 of 54 |

- As many go backs and late frames either way: on the Deck every go back makes a frame late, as running even one frame
  again takes 11 ms. What 4.5 changed is how late: about 12 ms less a time, and the worst cut from 123 ms to 74.
- Both copies learned their time at the battle's end: the Deck 11.0 ms a frame (348 frames), then 11.2 (962); this
  PC 3.9 ms (1,792 frames). Battle B's line showed both learned times.
- The PC's copy had none of round 8's long pauses this time.
- The cost is a frame more of delay for both players at this distance (33 ms between a button and the fighter).

### 4.6 The path (medium)

- **IPv6.** Players behind a provider's shared address (carrier-grade NAT, common on mobile) often have IPv6, which
  needs no hole punching. Add IPv6 addresses to ASK and INTRO, and try them along with the IPv4 ones.
- **Relays nearer the players.** The relay only forwards datagrams, so it could run on small machines in a few
  regions (for example US East, Europe, Oceania; about US$5-6 a month each), with the server picking the one nearest
  both fighters. Only a few percent of battles use the relay, but they are the worst ones.
- Only if 4.1 shows many failed direct paths: GameNetworkingSockets' ICE, with the official server as its signalling
  service, in place of the port's hole punching. IPv6 in the port's own code is smaller and should come first.

### 4.7 Smaller

- Send each INPUT twice a few ms apart, so a single lost packet costs nothing. Worth it only if 4.1 shows loss, not
  delay, behind the rewinds. The cost is about 30 more small packets a second.

## 5. What not to do

- **Go back to the game's own battle exchange.** It is the literal version of the suggestion, and it brings back the
  8-way stick, no camera stick, and stalls above about 100 ms (section 2).
- **Swap the battle link to ENet or GameNetworkingSockets for speed.** The battle's packets would take the same path
  at the same speed. The time goes into the sync model's work (saves, redone frames) and into the distance, not into
  the socket code.
- **Steam networking or App ID 480** (section 2).

## 6. Radmin

Players say Radmin VPN games feel better. Two things differ, and the logs can tell which matters:

1. **The sync model.** A Radmin game is a hosted or joined session, and those run the lockstep by default (rollback
   is on only through Play online; `rollback_for`, `d012_net.cpp:1722`, V). Nothing on screen is ever corrected; the
   cost is a frame or two more input delay (at least 2 frames). Some players prefer that.
2. **The path.** Radmin uses its own network between the two PCs. Play online's lobby and any relayed battle go
   through Mexico City, and the hole punching fails for some routers.

The frames' balance fault that made Play online worse as a battle went on was fixed in v0.8.0 (V, `45fa93fb` is in
the v0.8.0 tag). To settle the rest, ask a Radmin player for two `data/logs/D012Native.log` files against the same
opponent, one battle over Radmin and one through Play online. The `[battle-net]` and `[comm-battle]` lines give the
round trip, waits, rewinds and save cost of each.

## 7. Sources

- GameNetworkingSockets: [the project](https://github.com/ValveSoftware/GameNetworkingSockets) (P2P through ICE with a
  signalling service you supply; Steam's authentication, signalling and SDR relay are Steam only), and
  [a write-up of the P2P release](https://www.gamingonlinux.com/2020/09/valve-update-open-source-gamenetworkingsockets-with-p2p-connections/page=1/).
- Steam App ID 480: [Steamworks, the SpaceWar example application](https://partner.steamgames.com/doc/sdk/api/example).
- Rollback saving only some frames, as another library offers: [Fortress Rollback (a GGRS fork) migration notes](https://wallstop.github.io/fortress-rollback/migration/)
  (`SaveMode::Sparse`).
- The port: `port/host/d012_net.cpp`, `d012_comm_battle.cpp`, PortableKit `host/snapshot.cpp`; the Deck log from
  26 November (owner's battles, read over ssh at the time).

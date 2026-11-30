# Native PC port: research

Direction set by the project owner on 18 October 2026: research turning Dissidia 012 (USA ULUS10566) into a native
PC port for Windows and Linux/Steam Deck. An earlier PPSSPP-plugin mod is shelved and kept out of the public
repository. The byte-identical builds stay as the reference for what the original code does.

- [Binary survey](binary-survey.md): what the game's code needs from a port, measured from the four ELFs and the
  disc. Scripts in `tools/port/` regenerate every number into `build/scratch/port/`.
- [Approaches](approaches.md): prior art, the options compared, and a phased plan. Web research, linked throughout.

## Summary (18 October 2026)

**The route.** Static recompilation of the whole game to C++, running on a native PSP runtime, with decompiled C
swapped in function by function where enhancements need it. At 0.44% matching C (278 of about 21,000 functions),
waiting for a decompilation is not an option; the N64 and Xbox 360 recompiled ports also started from machine code.

**PSP recompilation exists now.** It appeared between July and October 2026:
- [PortableKit](https://github.com/TeamGDB/PortableKit) (MIT) is a recompiler, an interpreter fallback, a
  re-implemented PSP kernel and system modules, a Vulkan renderer of GE command lists, and ATRAC3 and movie audio.
  Its Monster Hunter Portable 3rd port, [Yakumo](https://github.com/TeamGDB/Yakumo), is playable on Windows, Linux,
  Steam Deck and macOS, with 355 overlays, adjustable resolution, a right-stick camera and display interpolation over
  30 fps logic.
- Another, independent Dissidia 012 port effort (EU ULES01505) exists on a different framework, PSPRecomp; see
  [approaches](approaches.md).

**What the survey says about difficulty.**
- The OS surface is small and well known: 297 imported functions, all but the disc PRX's 8 named in PPSSPP's tables.
  Overlays import nothing. The 48 network functions are only needed for ad hoc play.
- The code is regular for a recompiler: one SNC switch-table idiom (207 tables), 90% of indirect calls are C++
  virtual calls, no self-modifying code.
- The hard parts, in order:
  1. Graphics. libGu is statically linked, and the game renders to off-screen targets, copies the screen with block
     transfers, and runs display lists stored in model data. Translating it needs a PPSSPP-grade GE renderer.
  2. Finding all the code. About 1,229 functions are missing from the inventory. Main also calls into the overlay
     window 852 times, so recompiled main must know which overlay is loaded.
  3. Kernel semantics: callbacks, semaphores, interrupt-disable locks, VFPU state per thread.
  4. Codecs: ATRAC3, ATRAC3plus, H.264 movies through low-level sceMpeg, sceSas ADPCM.
  5. VFPU precision: 113 distinct VFPU opcodes; gameplay square roots and reciprocals run on it.
- Battles keep 30 Hz logic paced by a vblank counter (`main:0x08883F9C`); high frame rate means display
  interpolation, as Yakumo does, not faster logic.

**REA does not help.** 6.5.0 and 6.6.0 still accept PSP files only on Linux, only `ET_EXEC` with a GNU
`.MIPS.abiflags` record (these SNC-built ELFs have none), and not overlays. The project's Ghidra scripts,
disassembler and the new `tools/port/` scripts cover the analysis.

## Studies (18 October 2026)

- [PortableKit gap analysis](portablekit-gap-analysis.md) (`tools/port/portablekit_coverage.py`):
  - **System functions:** of the game's 297, PortableKit implements 226, returns a fixed value for 30, marks 8 as
    unverified and lacks 33. Of the 33, 8 are the disc PRX (`LIBSUPPREACC.PRX`, never loaded) and 12 are ad hoc
    networking.
  - **CPU:** all 113 VFPU opcodes run in both the recompiler and the interpreter.
  - **Function discovery:** not a blocker. Its `--auto` mode treats every executable word as a possible entry.
  - **Boot:** first blocker is `EBOOT.ELF`'s `e_entry` of 0; the real entry is `module_start` `0x08804040`.
  - **Overlays:** need a small tool of our own to describe each overlay.
  - **Graphics gaps for battles:** depth sharing an address with a colour buffer, morph weights, mipmaps, and the
    screen copy read back from the GPU.
  - **Missing on this PC:** SDL3, the Vulkan SDK and ccache.
- **EU and USA code are identical.** The EU image's decrypted `EBOOT.OLD` and its overlays match the USA ones byte
  for byte, so EU and USA addresses are the same. Confirmed on a clean EU dump on 3 November 2026, with Japan
  compared too, and the EU disc supported the same day: [other releases](regions.md).
- **Japanese voices** come from the player's own Japanese disc, set in the game's Options (issue 8, 4 November
  2026): [japanese-voices.md](japanese-voices.md).
- **The menu overlay's runtime object** at `0x09AE7070` is built by `menu:0x089DD4D0`. That constructor is matched C
  here (`src/menu/runtime_lifecycle.c`). It runs from main's menu start-up callback `0x0887801C` after the game's own
  overlay loader loads `ovl_menu_app.elf`. Main also has a 47-entry static-initialiser table at `0x089C60B0`.

## Phase 1 bring-up (18 October 2026)

- [Bring-up log](bring-up-log.md): the port's own tree is `port/` (profile, build file, [README](../../port/README.md)).
  Under PortableKit's interpreter, with no recompiled code, the game reaches the **title screen** at 30 fps:
  Square Enix logo, credits, logo animation, then NEW GAME / LOAD GAME / EXTRAS. It took three framework fixes on
  the clone's local `dissidia` branch (`module_start` entry when `e_entry` is 0, a Windows quoting bug in the NID
  build step, GE colour doubling), `LIBSUPPREACC.PRX` loaded for real by the profile, and four small HLE answers.
  No stubbed call blocked it. Next: the corpus, drawn message dialogs before any save work, stencil.
- [Step 2](bring-up-log.md#phase-1-step-2-past-the-title-screen), still interpreted: **New Game to the tutorial
  battle.** The message and save-data dialogs are now drawn by the port and wait for the player. The game created
  its own save in the port's fresh `build/port/data/ms0`, played its opening movie, loaded the save, ran the
  Moogle tutorial and its first battle at full speed. Eight more framework commits (dialogs, glyph buffers,
  callbacks in the vblank wait, `sceKernelCancelSema`, the GE pixel mask). Next: stencil (battle shadows and
  blur), then the hub and Quick Battle.

## Phase 2 recompiled build (18 October 2026)

- [Recompiled build](recompiled-build.md): main, the three overlays and `LIBSUPPREACC.PRX` recompiled with
  `psp_recomp` and compiled in minutes, not hours. The game reaches the title screen with
  `PSPRECOMP_NO_INTERPRETER=1` and zero interpreter fallbacks; guest time per frame on the title screen goes from
  2.5 ms to 0.9 ms. Two more framework commits, since merged onto `dissidia`. Menus and battle are not run yet.

## Mods (19 October 2026)

- [Bartz's original moves](original-moves.md): eight abilities of the first Dissidia's Bartz, built from the player's
  own 012 disc by a recipe in the port; what is built, when it is left out, how it is checked for online play.
- [Manikin look](manikin-look.md): each character's manikin (costume 0, already in the game's data) as a look the
  menus offer, named Manikin; the looks mask, the next-look step, the label tables, the battle portrait.
- [Mod folder](mod-folder.md): mods in `<data dir>/mods/<mod>/mod.json`: music they add, and package files the game
  reads in place of its own (section 9).
- [Move Studio](move-studio.md): the scope for making dissidia-fan's Move Studio and `charmod.py` work with the
  port, and the check of their tools against the USA disc.
  The first kind is battle music: series and tracks in MP3, Ogg Vorbis, Opus, FLAC or WAV, with loop points,
  played through a stand-in ATRAC3plus file that PortableKit's sceAtrac fills from the host file (three framework
  commits). A test switch played a generated mod track in place of a Quick Battle's music, looping where its
  manifest says, in the recompiled build with no interpreter. The game-side 2D selector is separate work.
- [DLC packs](dlc-packs.md): fan-made costumes and music in `<data dir>/dlc/<pack>/`, a folder each, given free slots
  when two packs were built for the same ones.

## Local versus (25 October 2026)

- [Local split-screen versus](local-versus.md): Player vs Player (1-on-1) and (Party); first a scope for a Quick Battle (Player vs Player) entry with a second
  controller and a split screen. Route chosen: one copy of the game, with player 2 on the opponent's pad and the
  battle's draw tasks run a second time from player 2's camera. Two copies over ad hoc are kept for later online
  play. Built and released in v0.2.0; player 2's Customize on 10 November 2026 (section 7.16).

## Online play (30 October 2026)

- [Online play](online-play.md): a first investigation. PortableKit's ad hoc server and relay exist but lack
  `sceNetAdhocMatching`, which Dissidia's Communication Mode needs. Recommended route: two copies of the port
  exchanging inputs each frame (delay-based lockstep) through the local versus input path, after proving the two
  copies stay identical. Rollback kept as a later option; an audit of what it needs is in section 9.
- Phase 0 (section 10): with the busy clock off and the PSP clock pinned, two runs of the same build, data and
  inputs keep all 32 MiB of guest RAM bit-identical for a whole session; the split-screen field of view changes the
  simulation, so both copies must share view settings. Tools: `D012_SYNC_TRACE`, `D012_SYNC_EPOCH`,
  `tools/port/sync_compare.py`.
- The per-frame input record (section 11, `D012_INPUT_RECORD`, `D012_INPUT_REPLAY`): both pads, the extra buttons
  and the system dialogs' answers, one record a frame. A replay reproduces a recorded run byte for byte, at 30 or
  60 fps alike.
- Lockstep (section 12, `D012_NET`): two copies on one PC, linked over loopback UDP, swap each frame's input with
  3 frames of delay. From boot to a versus battle with player 2 on the second copy, 10,799 reads with all of guest
  RAM the same in both.
- [Online play, what comes next](online-next.md) (7 November 2026): what Group Battle, Communications and rollback
  need. Communications and the frames' balance are done (Communication Mode, section 17), Group Battle with its
  watchers on the port's netcode (sections 18 and 19), and rollback, off by default (section 5.8), with the Steam
  Deck's headroom the open question.
- [Communication Mode](communication-mode.md) (31 October 2026): a map of the game's five Communication Mode rows and
  what each asks of the network. The battle is already an input lockstep in which both machines simulate both
  fighters and cameras, so one function (`0x0890D664`) can be swapped for the port's lockstep with full analog. The
  lobby and setup need the PSP's ad hoc functions provided over a modern connection. Two copies on one PC now go
  from the Online Lobby into a battle (section 10), and the battle runs on the port's lockstep with full analog and
  each player's right-stick camera, in step for a whole fight (section 11). It survives forfeits, rematches, a
  vanished copy and simulated lag (section 12), and this PC against the Steam Deck played a whole battle over the
  internet once the port carried its own `sinf`/`cosf`/`asinf`, since Wine's differ from Microsoft's (section 13).
  With nothing set up, the hosting copy opens its router's ports (NAT-PMP or UPnP), the battle finds its address from the session and the input delay sets itself: the Deck on mobile data
  joined the address the PC showed and played a whole battle (section 14). For players (section 15): both copies
  must run the same program and rules or the battle says what differs, each player keeps their camera settings, a
  wait shows a band the player can leave, and the Network page has the input delay.
- [Playing online](play-online.md): the players' guide: the in-game choice of Play Online, Host a Session or Join a
  Session, the battle's path, rollback and Always through the server, what the server sees, and what to do when the
  router, a shared provider address or a firewall stops it, including Tailscale and ZeroTier.
- [Online matchmaking](online-matchmaking.md) (10 to 16 November 2026): the public server, from research to running.
  The lobby, its relay and the battle relay move from a hosting player's copy to an always-on server
  (`dissidia012-server`); copies of one release meet there through Play Online, chosen in a game-styled screen as the
  game goes online. Battles go straight between the fighters after the server introduces them, through its relay
  otherwise, with rollback by default. Tested between Windows, a Steam Deck and a phone; the official server runs in
  Mexico City.
- [Running a server](run-a-server.md): building `dissidia012-server`, installing it as a service, its options, the
  ban list and the log, and pointing players at it.
- [Netcode review](netcode-review.md) (27 November 2026): whether co-op style netcode (Valve's GameNetworkingSockets,
  ENet, Steam) would help, and what would. The port already carries the game's ad hoc calls over the internet, and
  battles use rollback with checks every 10 frames, so a new library would change only the path. A Steam Deck test
  showed a slow copy makes the other stutter; the faster copy now follows its pace smoothly (4.0, tested with two
  copies of the game on one PC, not yet on two machines). Next steps: log the causes of wrong guesses, save only frames that run on a guess, snap resting
  sticks to centre, copy only the memory that changed, balance delay against rollback by distance and device, IPv6,
  nearer relays.

## Texture packs (1 November 2026)

- [Texture packs](texture-packs.md): the guide to using PPSSPP-format HD texture packs in the port and making them
  with the menu's **Dump textures** (PortableKit patch 0067).
- [Texture loading](texture-loading.md): where the game's textures come from (package GIMs used in place, an image
  library for GIM/TIM2/BMP, model textures copied into VRAM, text drawn at run time), traced with write watches, for
  decoding texture pack images before a texture's first draw. The pop-in measured: one game frame for most images,
  two or three for 2048x2048 ones. Hooks proposed; the prefetch is parked, nothing built.

## Native dialogs (6 November 2026)

- [Native dialogs](native-dialogs.md): the game's message, save-data and keyboard dialogs drawn in its own menu look
  from the game's menu pictures on the player's disc, through PortableKit's dialog skin (patch 0083).

## Cheats (6 November 2026)

- [Cheats](cheats.md): the menu's Cheats page, the port's own money, item and battle cheats, PPSSPP cheat files run
  as PPSSPP runs them (patch 0085), and how the port's memory compares with PPSSPP's.

## Pixel art drawn sharp (6 November 2026)

- The chocobo on the white loading screen between battles and menus (with its note, carrot, chest and Zzz bubbles)
  is a 64x128 pixel-art texture, key `0000000042af9f8c2c87379b` as Dump textures names it. With Texture filter on
  Smooth it blurred at 4x; the port lists it in `GameProfile::sharp_textures` (`port/host/d012_profile.cpp`, patch
  0086), so it is drawn sharp whatever the setting. `D012_NO_SHARP_PIXEL_ART=1` draws it smooth again. Found with
  `D012_TEXTURE_DUMP` after a Quick Battle; the play plan panel in Customization uses another, 128x128 sheet that
  also holds smooth shapes, and is left to the setting. Verified on Windows after Return to Battle Setup; the EXP
  multiplier and Chocobo Down scenes, Linux and the Deck were not seen.

## Closing the game from the title screen (6 November 2026)

- [Title quit](title-quit.md): circle on the title screen's menu asks "Close the game?"; how the port tells the title
  screen apart (its handler's pad call, `menu:0x089DF330`), and PortableKit's `ui::request_quit()` (patch 0087).

## Discord status (9 November 2026)

- [Discord status](discord-status.md): the player's Discord profile shows the menus, a Quick Battle, an online
  battle or a replay, and who fights whom, over Discord's local connection (a named pipe or socket, no SDK). The
  FIELD object's mode `+0x4C` (0 to 14) and each side's character ID at battle setup `+0x1058`.

## Button prompts (10 November 2026)

- [Button prompts](button-prompts.md): the game's PSP button symbols drawn as Xbox, PlayStation or Nintendo
  buttons, following the gamepad in use and the Confirm button. The nine textures that hold them, drawn again at
  four times their size as they load (PortableKit's `GameProfile::edited_textures`, patch 0100). Swap shoulders
  and triggers puts the PSP's L and R on the triggers, and the prompts show them there (patch 0102).
- [Choosing each player's controller](controller-picker.md): the Controls page's Player 1 and Player 2, each
  Automatic, the keyboard and mouse, or a controller by name; a controller held for player 2 moves up when player 1's
  goes, outside a versus battle (patch 0101).
- [Keyboard and mouse](keyboard-controls.md) (13 November): one key each for the battle moves made from two
  buttons (dodge, dash, EX Mode, summon, both assists), the mouse wheel as D-pad presses in the game's lists, and
  prompts that show the bound keys; why clicking the game's menu items was not built (patch 0103). 18 November: the
  keypad's keys with Num Lock off bind apart from the numbers, so 8 4 5 6 can move with Num Lock on and turn the
  camera with it off (patch 0112).

## Sharp text (22 November 2026)

- [Sharp text](sharp-text.md): the game's sentence text, which the port draws letter by letter into small buffers
  the game then enlarges, drawn again at the internal resolution (patch 0120; Video, Text, Sharp text;
  `D012_NO_SHARP_TEXT=1`). Titles and names in the game's serif style are pictures and stay as they were.
- 26 November 2026: the text is drawn glyph by glyph from a glyph atlas in place of the game's text quads (native
  text, patch 0123; `D012_NO_NATIVE_TEXT=1`), so holding a direction in the shop or accessory list no longer
  stutters ([sharp-text.md](sharp-text.md#native-text-patch-0123)).

## The menu, redesigned (26 November 2026)

- [The menu](menu.md): Esc or L3+R3 opens a pause screen (Resume, Settings, Controls, Cheats, Resolution and Frame
  rate, Quit game); the settings are a full-screen page with the focused setting's preview beside the rows, drawn
  from the player's pad, mouse and paused game. Text about 21 px on a 1080-line screen or a Steam Deck, in Cinzel and
  Barlow, night blue and silver (patch 0124; `D012_CLASSIC_MENU=1`). Patch 0125: previews for Resolution, Sharp text
  and Bloom, the previews follow the controller in your hands, and the pause screen credits the recompilation and
  Square Enix.

## Data Install, off (27 November 2026)

- [Data Install](data-install.md): choosing it says it is not needed and stays on Extras (main `0x08933DB0` gets
  the install screens' own way back, mode 4), and an install already on the memory stick is not used. With one in
  place, New Game's opening movie ended on a white screen (`D012_DATA_INSTALL=1` for the game's own).

## Menu themes (30 November 2026)

- [The menu's look](menu.md#the-look): System > Menu theme chooses the colours of every screen of the port's own,
  and a change shows at once (patch 0139). Dissidia 012 from its logo is the default (pewter on sepia ink, Chaos's
  slate); there are also Dissidia 012 (white), Chaos, Cosmos, Cosmos (white) and one from each of the Final Fantasy
  I to XIII logos. The night blue of before is gone: another recompilation's menu looks much the same.
- [Disc mods](disc-mods.md#for-the-player) have a settings tab of their own, between Cheats and System.

## Next steps

1. ~~Read PortableKit's sources.~~ Done; see above.
2. ~~Install the missing build dependencies, write a constants-only PortableKit profile for ULUS10566 and bring
   the game up under its interpreter to the title screen.~~ Done; see the [bring-up log](bring-up-log.md). Menus
   and a battle under the interpreter remain.
3. Recompile the EBOOT and three overlays; complete function discovery first.
4. Native overrides for the camera and the extra buttons; then interpolation and wide screens.

## Decisions

- **Licence: MIT** (owner, 18 October 2026), matching PortableKit. No PPSSPP source may be copied into the port;
  PPSSPP stays a behaviour reference only, as the survey already uses it.
- PortableKit (`33800c4`, 7 October 2026) is cloned into ignored `tools/local/port/`, with this port's framework
  changes on a local branch `dissidia` (kept as patches in [`port/portablekit-patches/`](../../port/portablekit-patches/)).

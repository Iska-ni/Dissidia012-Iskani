# Dissidia 012 Duodecim Final Fantasy: native PC port and decompilation

A native PC port of *Dissidia 012 Duodecim Final Fantasy* (PSP, USA release ULUS10566 or European release ULES01505,
v1.00), built by static recompilation on [PortableKit](https://github.com/TeamGDB/PortableKit), together with a
matching decompilation of the game's executable and overlays.

<a href="https://recomplauncher.com/game/dissidia012-pc"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

- **The port** (`port/`) recompiles the game's MIPS code to C++ and runs it on PortableKit's re-implemented PSP
  kernel, system modules and Vulkan renderer. Decompiled C replaces recompiled functions where an enhancement needs
  it.
- **The matching decompilation** (`src/`, `include/`, `config/`, `tools/`) rebuilds the decrypted executable and all
  three overlays byte for byte with the original compilers, and is the reference for what the original code does.

**You need your own legally obtained copy of the game (USA ULUS10566 or Europe ULES01505); no game data is included or
distributed.**

**Community:** the [Discord server](https://discord.gg/9GrbdQwPbS) is for setup help, finding someone to play
online and test sessions. Bugs and crashes go in [GitHub issues](https://github.com/VCKing101/Dissidia012-pc/issues).

## Download

Get **one file** from the [latest release](https://github.com/VCKing101/Dissidia012-pc/releases/latest), under
**Assets**, and have your own `.iso` of the game ready. Step-by-step instructions: [Installing](#installing).

| On | Download | Then follow |
| --- | --- | --- |
| Windows, installed | `Dissidia012-PC-<version>-Windows-x64-Setup.exe` | [Quick start (Windows)](#quick-start-windows) |
| Windows, portable (after 0.8.2) | `Dissidia012-PC-<version>-Windows-x64-Portable.zip` | [Portable version (Windows)](#portable-version-windows) |
| Linux and Steam Deck | `Dissidia012-Setup-<version>-x86_64.AppImage` | [Quick start (Linux and Steam Deck)](#quick-start-linux-and-steam-deck) |
| Android | `Dissidia012-<version>-Android-arm64.apk` | [Quick start (Android)](#quick-start-android) |

## Features

### Graphics

- **60 fps** display by frame interpolation over the game's 30 Hz logic.
- **Higher internal resolution.**
- **Sharp text**: descriptions, dialogs and menu rows drawn again at the internal resolution, so they stay sharp at
  higher resolutions (menu's Video page, **Sharp text**; [notes](docs/port/sharp-text.md)).
- **A Bloom switch** on the menu's Video page: the game's soft glow over battles and the world map, on or off.
- **HD texture packs** in PPSSPP's format, and a menu option that dumps the game's textures to start one
  ([below](#hd-texture-packs)).

### Multiplayer

- **Online play (experimental)**: 1-on-1 battles, Group Battle's party battles with watching, and Friend Card trading
  over the internet through the game's own Communication Mode: through the game's server with one choice, or in a
  session a friend hosts, with rollback, full analog and each player's right-stick camera
  ([guide](docs/port/play-online.md)).
- **Local split-screen versus**: two players on one PC, each with their own controller and camera
  ([notes](docs/port/local-versus.md)).

### Controls

- **A right-stick camera** in battle and on the world map; R3 recentres. The mouse turns it too:
  directly in the free camera and on the world map, sideways turns and forward and back move the camera further and
  closer ([notes](docs/port/right-stick-camera.md)).
- **True analog movement** on the world map and in battle instead of the original's 8 directions, and full
  diagonals from a modern stick. In battle it can be turned off on the menu's Controls page, **Analog movement in
  battle** ([notes](docs/port/analog-movement.md)).
- **Button prompts for your controller**: the game's PSP buttons shown as Xbox, PlayStation or Nintendo buttons,
  following the controller in use (menu's Controls page, **Button prompts**).
- **L and R on the triggers**: the PSP's L and R on LT/RT (L2/R2) instead of LB/RB (L1/R1), and the prompts to
  match (menu's Controls page, **Swap shoulders and triggers**).
- **Choose each player's controller**: player 1 and player 2 each on a controller of your choice or on the keyboard
  and mouse (menu's Controls page, **Player 1** and **Player 2**).
- **More for keyboard players**: one key each for dodge, dash, EX Mode, summon and both assists; the mouse wheel moves
  through menus and tilts the battle camera; the game's prompts show your keys; a keypad key can do one thing with
  Num Lock on and another with it off (menu's Controls page).

### Characters and gameplay

- **Bartz's moves from the first Dissidia**: eight of his original attacks as abilities of their own, marked (OG),
  beside his 012 ones in Customize. They are made from your 012 disc; the first game's disc is not needed
  ([notes](docs/port/original-moves.md)).
- **Manikin look**: every character the game has a manikin of (all but Chaos and Feral Chaos) has one more look,
  Manikin, after its others: Square on Player Select, Triangle in Customization
  ([notes](docs/port/manikin-look.md)).
- **Cheats** on the menu's Cheats page: gil, KP, PP, AP, items, 10 Skills, battle cheats, Jecht timing, and PPSSPP cheat files
  ([below](#cheats)).

### Music and mods

- **A BGM playlist selector** on the loading screen: choose music by series and track, mod tracks included
  ([design](docs/port/bgm-playlist-design.md)).
- **A Battle BGM Maker**: a program for making music mods, with a loop editor, loop suggestions and a button to try
  a track in the game; optionally it also makes a copy of your ISO with the mods' tracks added, for PPSSPP or a PSP
  ([guide](docs/port/mod-folder.md#8-making-a-mod-with-the-battle-bgm-maker)).
- **A mod folder** for content that adds to the game and never replaces it; the first kind is battle music in MP3,
  Ogg Vorbis, Opus, FLAC, WAV, or BRSTM/BCSTM/BFSTM with their own loops ([format](docs/port/mod-folder.md)).
- **Disc mods (very early access)**: play a mod made for the PSP disc, such as Emendatus, from its `.xdelta` patch
  (the menu's **Disc mods** page). Added because players asked for Emendatus. Expect bugs; see
  [the guide](docs/port/disc-mods.md#for-the-player). For full Emendatus support, use
  [LiinkPK's Dissidia 012 recomp](https://github.com/LiinkPK/Dissidia012-PC), the project Emendatus officially
  supports.

### Interface and extras

- **Save, load and keyboard screens in the game's own style**: the PSP drew these itself; here they are drawn with
  the game's own menu pieces, read from your disc, like its Data Config page, with its menu sounds.
- **Japanese voices** from your own Japanese disc image, with English text: choose the disc in the game's Options,
  under Voice ([below](#japanese-voices)).
- **Update check**: when a new version is out, the title screen says so, and **Check for updates** on the menu's
  System page opens its download page ([below](#updates)).
- **Discord status**: while Discord is open, your profile shows what you are playing, such as "Quick Battle,
  Cloud vs Sephiroth" ([below](#discord-status)).
- **Close the game from the title screen**: press circle there, then choose Yes.

## Current state

- **Windows:** plays from New Game through the menus and battles in the recompiled build, with no interpreter
  fallbacks. Message, save-data and keyboard dialogs are drawn by the port. Expect rough edges; see the
  [bring-up log](docs/port/bring-up-log.md).
- **Linux (native) and Steam Deck:** plays natively with the Linux setup, an AppImage that sets the game up from
  your ISO on the machine itself ([quick start](#quick-start-linux-and-steam-deck)). Tested on the Steam Deck
  (SteamOS), with mods, DLC and the Japanese voices. Other x86-64 Linux systems with Vulkan should work but are
  untested. The Windows build through Proton also still works on the Deck
  ([docs/port/steam-deck.md](docs/port/steam-deck.md)).
- **Android (new, experimental):** an app for 64-bit Android 10 and later. It sets the game up from your ISO on the
  phone itself ([quick start](#quick-start-android)), with touch controls or a controller. Tested on one phone, a
  Galaxy S25 Ultra.
- **Matching decompilation:** a few hundred functions are matching C; most of the game is still machine code. See the
  [decompilation notes](docs/decomp/README.md) and the [progress report](docs/decomp/progress.md).

## BGM playlist selector

The loading screen before a battle chooses its music by series and track. L2 or R2 (1 and 3 on the keyboard) moves
the D-pad from the screen's menu to the music: left and right change the series, up and down roll the track wheel,
and L2 or R2 again hands the D-pad back. Mods add series of their own after the game's
([design](docs/port/bgm-playlist-design.md), [mod format](docs/port/mod-folder.md)).

<p>
  <img src="docs/images/bgm-playlist-game-series.png" width="49%" alt="BATTLE BGM box showing FINAL FANTASY VII 3/5, with a five-row track wheel below it and One-Winged Angel highlighted">
  <img src="docs/images/bgm-playlist-mod-series.png" width="49%" alt="BATTLE BGM box showing a mod's series FINAL FANTASY XV 3/5, with its tracks on the wheel">
</p>

*Rolling through a series' tracks (up/down):*

![The track wheel rolling down through FINAL FANTASY VII's five tracks, wrapping from the last to the first, then back up](docs/images/bgm-playlist-wheel-scroll.gif)

*Switching series (left/right):*

![The track wheel rolling through FINAL FANTASY XIII, then left and right switching to DISSIDIA, a mod's FINAL FANTASY XV and CRISIS CORE, and back](docs/images/bgm-playlist-wheel.gif)

The FINAL FANTASY XV and CRISIS CORE series in these captures come from a test mod with track titles only; it plays
generated tones.

## Local split-screen versus

Battle Mode has two new rows for two players on one PC, the second on a second controller:

- **Player vs Player (1-on-1)**: player 2 picks the opponent with their own controller, from player 1's roster, and
  fights with player 1's saved build for that character (level, equipment, abilities, look and set); the battle setup
  drops the CPU's rows. Player 2 can change that build in Customization with △ on their own controller, on their pick
  or on the battle setup screen.
- **Player vs Player (Party)**: the game's Quick Battle (Party), with player 2 in the CPU party's place. Player 1 picks
  a party as usual; player 2 then picks theirs, one to five, on their own controller, each with player 1's saved
  build. Player 1 sets the format (Tournament or Round-Robin) and each fight's stage and rules; the CPU's settings
  are not shown. Each fight is a split-screen versus fight, the VS screens and the results say Player 1 and Player 2,
  and after the last fight the winner of the party battle is shown.

In battle the screen is split down the middle, each half from its player's own camera and at 60 fps, with the
game's HUD across both and each player's own command prompts. Chases stay split; EX Bursts and the victory play full
screen. A versus battle gives no rewards and leaves no records in the save. Either player can pause, and a
controller that goes away pauses the battle until it comes back, also between the fights of a party battle
([notes](docs/port/local-versus.md)).

<p>
  <img src="docs/images/versus-menu-row.png" width="49%" alt="Battle Mode's rows with Player vs Player (1-on-1) and Player vs Player (Party) under Arcade Mode, the Party row highlighted, and its help line: Party battles against a friend on a second controller, on a split screen">
  <img src="docs/images/versus-battle-setup.png" width="49%" alt="The battle setup with Enter Battle, Stage, Rules and Judgment only, and a GUEST badge on player 2's name plate instead of CPU">
</p>

<p>
  <img src="docs/images/versus-party-round.png" width="49%" alt="A party battle's Round 3 VS screen: Player 1's Vaan against Player 2's Laguna">
  <img src="docs/images/versus-party-results.png" width="49%" alt="A party battle's final results: Tournament, Player 1 1 - 2 Player 2, and a Player 2 wins banner">
</p>

![A split-screen battle: player 1's view on the left, player 2's on the right, each with its own lock-on cursor, and the HUD across both](docs/images/versus-split-battle.png)

Each player's camera keeps both fighters inside their own half of the screen. To see more around them, raise
**Split-screen field of view** at the end of the menu's Video page (100% is the game's own view, up to 150%); it
is kept as `game.versus_fov` in `settings.ini`.

`game.local_versus=0` in `settings.ini` (in the data folder, next to your saves' `ms0`) leaves the game as it was,
without the rows; set it back to `1` to bring them back. `D012_LOCAL_VERSUS=0` does the same for one run.

## Online play (experimental)

Players fight over the internet in the game's own **Communications Mode**, each on their own PC, Steam Deck or
phone. Windows, Linux and Android copies play each other. **New to it?** Follow
[Your first online battle](docs/port/play-online.md#your-first-online-battle): five steps, nothing to set up. Both
players need the same release.

The battle runs on the port's own netcode: rollback, full analog, each player's right-stick camera and an input
delay set from the connection.

1. Go to **Communications Mode**, then **Online Lobby**. The first time, the game asks how you want to play:
   - **Play Online**: through the game's server. Nothing to set up; everyone on your release is in the game's lobbies.
   - **Host a Session**: a private session. The game shows your internet address, copied for you to send.
   - **Join a Session**: a friend's session, on your network or by the address they sent.
2. Pick the same lobby as the other player, and one challenges the other. The list of lobbies shows how many players
   are in each, and how many are online, in battles and in Group Battle.

![The game's Online screen: How do you want to play? with Play Online, Host a Session, Join a Session and Back](docs/images/online-chooser.png)

Step by step, with pictures of each screen: the [players' guide](docs/port/play-online.md). The same choices are on
the menu's **Network** page (Esc, or L3 + R3). To find someone to play, ask on the
[Discord server](https://discord.gg/9GrbdQwPbS).

Both players need the same release and the same mods that change the game; the game checks and says what differs.
A battle goes straight between the two games when it can, and through the server when it cannot; **Always through
the server** on the Network page keeps your address from the other player. What the server sees, and how to run one:
the [players' guide](docs/port/play-online.md#what-the-server-sees) and [running a server](docs/port/run-a-server.md).

**Group Battle** works online too: one player creates a room, the others enter it, and players who are not fighting
watch each fight. So does trading Friend Cards in **Communications**. More than one player watching at once and two
Windows PCs on separate machines are untested.

## Japanese voices

The North American and European discs have English voices only. With your own copy of the Japanese disc
(NPJH-50377) as an ISO, the characters speak Japanese while the text stays English.

1. In the game's **Options**, select **Japanese Voice Disc** (under Voice) and choose the Japanese ISO.
2. **Voice Language** appears under it: set it to **Japanese**. It takes effect when you leave Options.

Story scenes then play as the Japanese release has them, so each line has time for its Japanese voice, and the
story movies keep their English picture.

Both settings are kept in `settings.ini`, not in the game's save ([notes](docs/port/japanese-voices.md)).

<p>
  <img src="docs/images/japanese-voices-english.png" width="49%" alt="Options with Voice, Japanese Voice Disc showing the disc's name, and Voice Language highlighted and set to English">
  <img src="docs/images/japanese-voices-japanese.png" width="49%" alt="The same Options screen with Voice Language set to Japanese">
</p>

## Installing

Pick your system's file from the [Download](#download) table, then follow its steps below. Every way needs your own
copy of the game as an `.iso` file: the USA release (**ULUS10566**) or the European release (**ULES01505**). The game
is made from it on your own machine, which takes a few minutes, once.

On Windows there are two choices. The setup installs the game with Start menu shortcuts, an uninstaller and updates
from the game's menu. The portable version is a folder you unzip anywhere, such as a USB drive, and nothing is
installed. Both play the same. The portable version comes with the release after 0.8.2; until then, use the setup.

The other files on the release page are not needed to play:

- `Dissidia012-PC-<version>-Windows-x64.zip` (0.8.2 and earlier): for [RecompLauncher](https://recomplauncher.com/game/dissidia012-pc)
  only. Started by itself, it says "The game's code is not compiled yet": use the Setup.exe.
- `Dissidia012-BgmMaker-<version>-x86_64.AppImage`: the Battle BGM Maker for Linux, for making music mods.
- `SHA256SUMS` and `SHA256SUMS.sig`: to check the downloads.
- "Source code (zip)" and "Source code (tar.gz)": this repository's code, for developers. It is not the game.

Once it is installed, [Online play](#online-play-experimental) has how to play others. Help with setting up is on
the [Discord server](https://discord.gg/9GrbdQwPbS).

## Quick start (Windows)

Rather not install anything? Use the [portable version](#portable-version-windows) instead.

**1. Download** `Dissidia012-PC-<version>-Windows-x64-Setup.exe` from the
[latest release](https://github.com/VCKing101/Dissidia012-pc/releases). Nothing else needs to be installed first.

**2. Have your game ready:** your own USA disc image (**ULUS10566**) or European disc image (**ULES01505**), as an
`.iso` file. The Japanese and Asian releases do not work.

**3. Run the setup.** It is not code-signed, so Windows may say "Windows protected your PC": choose **More info**,
then **Run anyway**. The wizard asks where to install (no administrator rights needed) and for your ISO, then sets the
game up from it: it decrypts the game's program and compiles the game's code for your PC with the compiler that comes
with it. That takes a few minutes (about 4 on a recent 8-core PC). Nothing is downloaded, and nothing made from your
disc leaves your PC. Tick **Battle BGM Maker** if you want to make your own music mods.

**4. Play** with the "Dissidia 012 (PC port)" shortcut in the Start menu (and on the desktop, if you chose it). Esc,
or L3 + R3 on a controller, opens the port's menu. Your saves are in `data\ms0` in the install folder, and mods go in
`data\mods` (the Start menu has a shortcut to it).

**To update:** choose **Download and install** on the System page of the port's menu ([Updates](#updates)), or run the
new release's setup and install into the same folder. Your saves, settings and mods stay, and the game's code is
compiled again only when the new version needs it.

**If it crashes or freezes,** please [open an issue](https://github.com/VCKing101/Dissidia012-pc/issues/new/choose)
and attach the log, `data\logs\D012Native.log` in the install folder. Starting the game again renames it to
`D012Native-previous.log`, so attach that one if you have. A crash writes where it happened at the end of the log.

**If the game says it can't start its graphics,** Windows found no working Vulkan driver. Install the current driver
for your graphics card from AMD, NVIDIA or Intel, even if you have it already. If that doesn't help, open an issue
with the log: it lists what Windows has for Vulkan.

You need Windows 10 or 11 (64-bit), a graphics driver with Vulkan (any GPU from about 2016 on) and about 2.5 GB of
free disk space.

## Portable version (Windows)

**From the release after 0.8.2.** Releases up to 0.8.2 have `Dissidia012-PC-<version>-Windows-x64.zip` instead,
which works only through RecompLauncher: unzipped and started by itself, it says "The game's code is not compiled
yet". With those, use the setup.

**1. Download** `Dissidia012-PC-<version>-Windows-x64-Portable.zip` from the
[latest release](https://github.com/VCKing101/Dissidia012-pc/releases).

**2. Unzip it** into a folder of its own, anywhere you can write to: your Documents, another drive, a USB drive. Not
inside Program Files.

**3. Start `D012Native.exe`** in that folder. Windows may say "Windows protected your PC": choose **More info**, then
**Run anyway**. The first start asks for your ISO (drop it on the window or choose it), then makes the game's code
for your PC, which takes a few minutes. Then **Play**. Later starts go straight to the game.

Your saves, settings and mods are in the folder's `data` folder, so they move with the folder. To remove the game,
delete the folder. The Battle BGM Maker is `BgmMaker.exe` in the same folder.

**To update:** unzip the new version over your folder, replacing the files, and start `D012Native.exe`. When the new
version needs new game code, it makes it first (a few minutes). The zip has no `data` folder, so your saves,
settings and mods stay. The menu's **Download and install** is for copies the setup installed.

**[RecompLauncher](https://recomplauncher.com/game/dissidia012-pc)** installs and updates this same zip for you: install
the port there and pick your ISO.

To build the port yourself instead, see [Building from source](#building-from-source).

## Quick start (Linux and Steam Deck)

**1. Download** `Dissidia012-Setup-<version>-x86_64.AppImage` from the
[latest release](https://github.com/VCKing101/Dissidia012-pc/releases). On a Steam Deck, switch to Desktop Mode
first (hold the power button, **Switch to Desktop**).

**2. Have your game ready:** your own USA (**ULUS10566**) or European (**ULES01505**) disc image as an `.iso` file,
anywhere on the machine or its SD card. The Japanese and Asian releases do not work.

**3. Run the setup.** Double-click it in the file manager (Dolphin on the Deck) and choose **Execute** if asked. If
nothing happens, right-click it, **Properties**, **Permissions**, tick **Is executable**, and try again. It asks
where to install (`~/Games/Dissidia012` unless you choose another folder, or `~/Games/Dissidia012-linux` when that
folder already holds the Windows version), copies the game's program there and starts it. The game then asks for your ISO and whether to copy it into its folder, and sets itself up from it: it decrypts
the game's program and compiles the game's code with the compiler that comes with it. That takes a few minutes
(about 8 on a Steam Deck), and then the game starts. Nothing is downloaded, and nothing made from your disc leaves
your machine.

**4. Add it to Steam.** The game is now in the application menu under **Games**. Right-click
**Dissidia 012 (PC port)** and choose **Add to Steam**. It runs natively: leave the game's **Compatibility** setting
in Steam on **Default**, not a Proton version. On the Deck, go back to Gaming Mode and play it from your library.
Esc, or L3 + R3 on a controller, opens the port's menu. Your saves are in `data/ms0` in the install folder, and mods
go in `data/mods`.

**To update:** choose **Download and install** on the System page of the port's menu ([Updates](#updates)), or run
the new release's setup and choose the same folder. Your saves, settings and mods stay, and the game's code is
compiled again only when the new version needs it.

**[RecompLauncher](https://recomplauncher.com/game/dissidia012-pc)** installs and updates this same AppImage for you
on Linux and the Steam Deck: install the port there and pick your ISO. Its first start copies in the saves, settings
and mods of a copy this setup installed in `~/Games/Dissidia012`, and leaves that copy as it is.

**If it crashes or freezes,** please [open an issue](https://github.com/VCKing101/Dissidia012-pc/issues/new/choose)
and attach `data/logs/D012Native.log` from the install folder (and `D012Native-previous.log`, the run before it). A
crash writes where it happened at the end of the log.

You need 64-bit x86 Linux from about 2021 on (glibc 2.34 or newer) with a Vulkan graphics driver, about 1.5 GB of
free space while it sets up (3.2 GB if the ISO is copied in; the installed game then takes about 600 MB), and FUSE to
start the AppImage, which most systems have. The setup asks its questions in the game's own window; where that
cannot open, it asks them in a terminal window. SteamOS has all of these.

- **The Battle BGM Maker** (for making music mods) is a download of its own,
  `Dissidia012-BgmMaker-<version>-x86_64.AppImage`. Make it executable as in step 3 and open it; nothing is
  installed. It finds the game by itself, and if you have more than one copy, it asks which one and remembers.
  Kept in the game's folder, it always works on that copy.
- The setup never installs over the Windows version's folder (a Proton install). When `~/Games/Dissidia012` holds
  it, the setup suggests `~/Games/Dissidia012-linux` instead.
- The Linux build and setup are made on a Windows PC with WSL; see [docs/port/platforms.md](docs/port/platforms.md).

## Quick start (Android)

**1. Download** `Dissidia012-<version>-Android-arm64.apk` from the
[latest release](https://github.com/VCKing101/Dissidia012-pc/releases), on the phone or on a PC.

**2. Copy your game to the phone:** your own USA (**ULUS10566**) or European (**ULES01505**) disc image as an `.iso`
file, for example into **Download**. The Japanese and Asian releases do not work.

**3. Install the app.** Open the APK in the phone's file manager. Android asks once to allow installs from that app;
allow it, then **Install**.

**4. Choose your ISO.** Open **Dissidia 012** and choose the ISO when it asks. The app copies it in, then makes the
game's code from it on the phone. That takes a few minutes the first time (about 7 on a Galaxy S25 Ultra): keep the
app open and the phone charging. Nothing is downloaded, and nothing made from your disc leaves the phone. Later starts
go straight to the game. The ISO in Download can be deleted afterwards.

**5. Play** with the touch controls or a controller. The menu button at the top of the touch controls, Back, or
L3 + R3 on a controller opens the port's menu. **System, Add content** there imports mods and DLC.

**To update:** choose **Download and install** on the System page of the port's menu ([Updates](#updates)), or
download the new release's APK and install it over the app. Your saves, settings and mods stay, and the game's code is
made again only for the parts the new version changes.

You need a 64-bit phone or tablet with Android 10 or later and about 2 GB of free space for the app, the copy of
your ISO and the game's code, plus room for the ISO itself while it is copied in.

- The Battle BGM Maker is not in the app. Split-screen versus is untested on Android.
- If it crashes, please [open an issue](https://github.com/VCKing101/Dissidia012-pc/issues/new/choose) with the
  phone's model and what you were doing.

## Updates

When the game starts, it asks GitHub whether a newer version is out. If one is, a notice on the title screen says so
until you press a button.

- **Check for updates** on the System page of the port's menu (Esc, or L3 + R3; on Android the menu button or Back)
  asks again. When a newer version is
  out, **Open the download page** opens its release in your browser. Install it as above, into the same folder.
- **Download and install**, on the same page, updates a copy installed with the Windows or Linux setup, and the Android
  app. The game downloads the new version and checks that it is the project's signed release. Progress since your last
  save is lost when it installs, so save first.
  - Windows: **Close the game and install** closes the game, installs the update and starts the game again.
  - Linux and the Steam Deck: **Install and restart** installs the update, closes the game and starts it again. In
    Steam (Gaming Mode too), Steam starts it again, and its own screen shows for a moment in between. When the new
    version's game code differs, the game makes it first, which takes a few minutes (about 8 on a Steam Deck).
  - Android: **Install the update** asks Android to install it. Android asks you to confirm, and the first time to
    allow the app to install apps. It then closes the game and installs the update: open the game again afterwards.
- **Check when the game starts**, on the same page, turns the check at start off. The button still works.
- The check sends GitHub only its request, which names the port's version. Nothing is downloaded or installed unless you
  choose to.
- A copy built from source (`setup.ps1`) does not check by itself: update it with `git pull` and `setup.ps1`.
- RecompLauncher updates the copies it installs.

## Discord status

While the Discord app is open on the same PC, your Discord profile shows what you are doing in the game: in the
menus, Story Mode, a Quick Battle, an online battle, or a replay, with who is fighting whom and how long you have
played.

- **Show on Discord**, on the System page of the port's menu, turns it off.
- It goes through the Discord app on your PC; the game itself sends nothing over the internet for it.
- Developer notes: [docs/port/discord-status.md](docs/port/discord-status.md).

## Downloadable content (DLC)

The game's own DLC, its music packs and costumes, works in the port once you add it yourself. This project does not
include or link to any. Put the DLC's files in a folder named after your disc in your memory stick folder:
**`ULUS10566`** for the USA disc, **`ULES01505`** for the European disc.

| Installed with | Put the files in |
| --- | --- |
| The Windows setup | `data\ms0\PSP\GAME\ULUS10566\` in the install folder |
| The Linux setup (Steam Deck included) | `data/ms0/PSP/GAME/ULUS10566/` in the install folder |
| `setup.ps1` (from source) | `build\port\data\ms0\PSP\GAME\ULUS10566\` |
| The Steam Deck package (Proton) | `data/ms0/PSP/GAME/ULUS10566/` in its folder |

With the European disc, the last folder is `ULES01505` instead. Make the `GAME` folder and that one if they are not
there. The files go straight in it (`.edat` files with names like `8c0b30f1.edat`, and a `PARAM.PBP`), not in another
folder inside it.

- **The folder's name matters.** The game reads DLC only from the folder named after your disc. A copy with the other
  release's name has to be renamed, or the game never sees it.
- **Music** joins the battle music list under its own game, after that game's tracks from the disc. A DLC track with
  the same title as one on the disc shows "(DLC)" after it.
- **Costumes:** at character select, press Square (Look) to step through a character's costumes. The DLC ones are
  "DLC 1", "DLC 2" and so on.
- **To check it:** the port's log (`data/logs/D012Native.log` in the install folder) says at the start
  `[dlc] 222 files in ...` when the game will find them, or `[dlc] none in ...`, and warns about DLC files in a folder
  with another name.
- **Tested** with a decrypted copy of the USA DLC (13 music packs, 43 costumes). DLC still encrypted the way a PSP
  stores it may not load; the log says how many files are.
- DLC music takes room in the game's list of 256 tracks, so with all 43 of those tracks, mods can add 82 tracks
  rather than 125.

### Fan-made DLC packs

Costumes and music made with [DissDlcToolkit](https://github.com/adriangl/DissDlcToolkit) go in a folder of their own
in the `dlc` folder: `data\dlc\<any name>\` in the install folder (`build\port\data\dlc\<any name>\` from source).
Packs built for the same slots work side by side: a pack that wants a slot already in use is given a free one. See
[DLC packs](docs/port/dlc-packs.md).

## HD texture packs

The port draws texture packs made for PPSSPP: a folder with a `textures.ini` and the images it names. Put the pack's
files in a folder named **`ULUS10566`** in the data folder's `textures` folder, so that `textures.ini` is directly
inside it:

| Installed with | Put the pack in |
| --- | --- |
| The Windows setup | `data\textures\ULUS10566\` in the install folder |
| The Linux setup (Steam Deck included) | `data/textures/ULUS10566/` in the install folder |
| `setup.ps1` (from source) | `build\port\data\textures\ULUS10566\` |
| The Steam Deck package (Proton) | `data/textures/ULUS10566/` in its folder |

A pack copied where PPSSPP keeps packs works too: `data/ms0/PSP/TEXTURES/ULUS10566/` in the install folder. So does
a pack one folder too deep, as a downloaded zip unpacks (`data/textures/ULUS10566/<pack name>/textures.ini`).

Or open the menu (Esc, or L3 + R3 on a controller), go to **Video**, and choose **Import texture pack…**: it finds the
pack in a folder you pick, including PPSSPP's `PSP/TEXTURES/...` layout, checks it, and copies it in or uses it where
it is. The **Texture pack** row turns packs on and off and says how many textures loaded.

- **Images must be PNG.** Packs that ship `.dds`, `.ktx2` or `.zim` images are not read yet. A zipped pack
  (`textures.zip`) has to be unpacked first.
- **Packs made with PPSSPP's older `hash = quick`** work as they do in PPSSPP.
- **Use `ULUS10566` with the European disc too.** Its textures are the same as the USA disc's.
- **Packs for another release** of the game load only if their `[games]` section lists `ULUS10566`, and images of
  text made for that release may not match. A pack made for the European release has the same images, but its
  `[games]` section must still list `ULUS10566`.
- **A replaced texture appears a frame late** the first time it is drawn (two or three frames for 2048x2048
  images), while its image is decoded; after that it is replaced at once.
- **To check a pack:** start the game with `D012_TRACE_TEXTURE_PACK=1` set; the log lists each texture the game
  draws, with its key and whether the pack has an image for it.

To **make a pack**, turn on **Dump textures** on the same page and play the scenes you want to change. Each texture
the game loads is written once, as a PNG named by its key, into `textures\dump\ULUS10566\` in the data folder, and
that folder is a pack as it is: edit or upscale the images, keeping their names, and put them in a pack folder. The
option is off again each time the game starts. A 512-pixel-tall texture can get a second key once the game draws
further down it, and a pack needs an image for each key.

The [texture pack guide](docs/port/texture-packs.md) has the details: what `textures.ini` may contain, how keys work,
an example pack, how to set the trace variable, memory use, and what was tested.

## Cheats

Open the menu (Esc, or L3 + R3 on a controller) and go to **Cheats**:

- **Money and points:** Gil, KP and PP, each at an amount you choose, and the AP each battle gives (100 or 999).
- **Items:** 99 of every piece of equipment and every accessory, 99 of each Mala Bestia accessory, every
  summonstone with 10 uses, and 10 Skills in Story Mode instead of 5.
- **Battle:** Infinite HP, Max HP 999,999, Bravery 9,999, Infinite EX, Infinite Assist and Level 100 for you;
  Bravery 0, Max HP 100, No EX and No Assist for the opponent, and Defeat with Select. **Jecht timing** shows when
  to press for Jecht Rush's strong hits, and for an HP attack after two of them.
- **Use cheats** at the top turns them all off at once.
- **Online, cheats pause:** in Communication Mode none run. The ones you had on come back on when you leave.

PP shows its new amount the next time you open the PP Catalog. **Level 100** really levels up the character you
fight with: it stays at level 100 after you turn the cheat off.

**10 Skills** puts your Skills on two pages of five. L2 or R2 turns the page, on the world map, in gateways and in
the Moogle shop. A hint by the Skills shows the buttons and the page. A new Skill goes on the other page when the
one on screen is full. If you turn the cheat off, you keep the page on
screen. The other page comes back when you turn the cheat on again.

**Jecht timing** helps with Jecht Rush. During each punch, a line at the top left, with the battle's other tips
such as "EX Core in play", says when to press Bravery for the strong next hit, in milliseconds from the start of the
punch. After you press, a second line says how early or late you were. A punch has to land for the next hit to come
out, except in EX Mode, and the line says when one missed. A timer after the time to aim for counts up through
each punch: yellow while a press would be too early, green when it would be on time, red when it would be too late.
When you press, it stops at your press.

After two strong hits, the last hit can go straight into an HP attack. During that hit, the line says when to press
HP: 700-833 ms into the plain finisher, 933-1100 ms into the one with the stick up, and 567-733 ms into the
downward one in the air. Its timer works like the Bravery one. Only your first HP press counts, so pressing too
early loses the HP attack.

**PPSSPP cheat files** work too. Put the file in a `Cheats` folder in your memory stick folder's `PSP` folder,
named after your disc: `data\ms0\PSP\Cheats\ULUS10566.ini` in the install folder (`data/ms0/PSP/Cheats/` on Linux;
`ULES01505.ini` with the European disc), then choose **PPSSPP cheat file** on the same page to turn its cheats on and off. A cheat that changes the
game's code is marked **Changes code**: that part of it does not work yet. The rest of it does.

The usual PP cheat in PPSSPP cheat files (`0x20EB2DC0`) can make a battle close. Use the PP row on the Cheats page
instead.

The [cheats page](docs/port/cheats.md) has the details: the codes, what was tested, and how the port compares with
PPSSPP.

## Building from source

To build the port yourself, or to follow the latest changes, `setup.ps1` builds it from this repository and your ISO.

**1. Install these** (free; the defaults are fine unless noted):

- [Visual Studio 2022 Community](https://visualstudio.microsoft.com/downloads/) with the workload
  **Desktop development with C++** (or Build Tools 2022 with the same workload), for its CMake and Ninja. The port
  itself is compiled with clang, which setup downloads ([why clang](docs/port/setup.md#why-clang)).
- [Python](https://www.python.org/downloads/windows/) 3.10 or newer. Tick "Add python.exe to PATH".
- [Git for Windows](https://git-scm.com/download/win).
- About 6 GB of free disk space.

**2. Run the setup** in PowerShell:

```powershell
git clone https://github.com/VCKing101/Dissidia012-pc.git
cd Dissidia012-pc
powershell -ExecutionPolicy Bypass -File .\setup.ps1
```

(Or double-click `setup.cmd`.) It checks what is installed, downloads and verifies the dependencies, asks for your
ISO, checks it, and builds the port. The first time takes about 10 to 30 minutes, most of it compiling. It makes the
same "Dissidia 012 (PC port)" shortcut; saves are in `build/port/data/ms0` and mods in `build/port/data/mods`.

**To update:** `git pull`, then run `setup.ps1` again. It rebuilds only what changed. The first update from a setup
made before 0.5.0 compiles the whole port once with clang ([setup.md](docs/port/setup.md#updating)).

The source build's options, what each step does, and troubleshooting: [docs/port/setup.md](docs/port/setup.md). The manual build steps
for developers are in [`port/README.md`](port/README.md). On a Steam Deck, use the
[Linux setup](#quick-start-linux-and-steam-deck); [docs/port/steam-deck.md](docs/port/steam-deck.md) covers the
Windows build through Proton instead (`setup.ps1 -Deck` builds its package).

The matching decompilation has its own toolchain (the historical PSP SNC compiler, a WSL build environment, splat,
spimdisasm and Ghidra with the Allegrex extension); see [getting started](docs/decomp/getting-started.md).

## Repository layout

| Path | What it is |
| --- | --- |
| `port/` | The port: PortableKit profile and host code, decompiled C used as native overrides, PortableKit patches, example mod, the Battle BGM Maker (`bgm_maker/`, and the earlier Python tool in `tools/bgm_maker/`) |
| `docs/port/` | Port research, bring-up log, recompiled build, mod folder and BGM playlist design |
| `tools/port/` | Port scripts: build wrapper, game-directory preparation, bounded runs, overlay metadata, surveys |
| `src/`, `include/` | Matching decompiled C/C++ for main and the menu, battle and extra overlays |
| `config/` | Build, linker, inventory and audit configuration for the matching builds |
| `tools/` | Build, verify, inventory, audit and analysis tools for the matching decompilation, and their tests |
| `docs/decomp/` | Matching-decompilation notes, milestones, audits and runtime validation |
| `docs/research/` | General research on the game's formats and systems (battle camera, movesets, pad module, roster and save) |

Ignored and never committed: the game image, everything extracted or built from it (`build/`, `orig/`, `asm/`,
`analysis/`, `assets/`), local toolchains and clones (`tools/local/`, `tools/compilers/`), and mods with music.

## Tests

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s tools -p "test_*.py"
python -m unittest discover -s port/tools/bgm_maker/tests
tools\port\pk_ctest.cmd tools\local\port\build-d012-clang      # the port's own C++ tests (no game needed)
```

Many tool tests need the locally extracted game files and skip or fail without them.

## Contributing

Bug reports, fixes, features, tools and mods are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md) for how to propose a
change and send a pull request, and for the one hard rule: no game data, from this or any other game, goes in the
repository. Questions and ideas are welcome on the [Discord server](https://discord.gg/9GrbdQwPbS) too.

## Credits

- [PortableKit](https://github.com/TeamGDB/PortableKit) by TeamGDB (MIT): the recompiler, runtime, HLE and renderer
  the port is built on, with its bundled libraries (Dear ImGui, stb, xxHash, tiny-AES).
- [FFmpeg](https://ffmpeg.org/) (LGPL), as built by PortableKit, for movie and host audio decoding.
- [SDL3](https://libsdl.org/) (zlib licence), [glslang](https://github.com/KhronosGroup/glslang) (BSD-style) and
  the [Vulkan headers](https://github.com/KhronosGroup/Vulkan-Headers) (Apache 2.0 or MIT).
- PPSSPP was used as a behaviour reference only; none of its code is in this repository.

## Licence and disclaimer

Original code and documentation are under the [MIT licence](LICENSE). See [NOTICE.md](NOTICE.md) for what it does and
does not cover.

This project is not affiliated with or endorsed by Square Enix or Sony. *Dissidia*, *Final Fantasy*, PlayStation
Portable and all related names are trademarks of their respective owners.

# Data Install, off

> 27 November 2026. `port/host/d012_data_install.cpp`, `d012_data_install_rules.cpp`. Windows, clang build, USA
> disc.

On a PSP, **Extras > Data Install** copies part of PACKAGE.BIN to the Memory Stick so that loads come from the
stick (494, 576 or 816 MB, "40-100 minutes"). The port reads the whole disc image into memory at start, so the
install gains nothing. It also broke the game: with an install on the memory stick, New Game's opening movie was
followed by a white screen that never cleared, where the Moogle's tutorial should start. A player reported it on
Discord on 27 November 2026 (v0.8.2; their other PC, where the game worked, had no install). DrBacon's "white
before the Moogle tutorial" of 11 November is most likely the same.

So the port turns Data Install off:

- **Choosing it says it is not needed and stays on Extras.** The install screens are the extra overlay
  (`OVL_EXTRA_APP.ELF`, 23 KiB, used for nothing else). The title's exit (`menu:0x08ABBE74`) starts it through
  main `0x08933DB0`, the overlay-mode task, with mode 0 (Data Install) or 1 (a row the US disc hides, below). When
  the install screens end, they call the same function with mode 4, which brings the title back on Extras
  (`menu:0x08ABC158`). The port overrides `0x08933DB0` and passes mode 4 in place of 0 and 1, so the game takes
  its own way back at once and the extra overlay is never loaded. A notice over the game says:

  ```text
  Data Install is not needed:
  the game reads the whole disc into memory.
  ```

  Other modes (the Prologus transfer, the install screens' own exit) are passed on unchanged.
- **An install already on the memory stick is not used.** `sceIoGetstat`, `sceIoOpen`, `sceIoOpenAsync` and
  `sceIoDopen` answer "not found" (`0x80010002`) for `ms0:/PSP/SAVEDATA/<disc id>Data` and anything in it. On a
  memory stick without an install, the game's whole start is one getstat of that folder, answered "not found", so
  this is the path every other player's game takes. The files stay on the disk; the log says once that they are
  there and unused:

  ```text
  [install] Data Install is off: the game does not see ULUS10566Data (an install made before is there, unused); D012_DATA_INSTALL=1 for the game's own
  ```

The saves (`<disc id>GameData00`...) are other folders and are not touched. A player who wants the disk space back
can delete the `ULUS10566Data` folder (`ULES01505Data` on the European disc) in `data\ms0\PSP\SAVEDATA`.

| Variable | Effect |
| --- | --- |
| `D012_DATA_INSTALL=1` | The game's own Data Install, as on a PSP, and an install on the memory stick is used |

## The row stays

The row could not simply be taken out. The game has a shorter Extras list: its set-up (`menu:0x08ABD698`), input
(`menu:0x08AC1200`) and text set-up (`menu:0x08AC06F0`) ask main `0x08867E68`, which returns whether a halfword of
`language.bin` (loaded at `0x09B26AB8`, the flag at `0x09B26AC8`) is non-zero, and with 0 hide one row and count
the rows from the next. But on the US disc that halfword is already 0 (`language.bin`: 6, 1, "us", `0x3D`, 0,
"ULUS10566", "NPUH10110", "ULUS10437"): the flag hides a third row that this release never shows (mode 1), not
Data Install. Overriding `0x08867E68` to return 0 was tried and changed nothing on screen. Taking the Data Install
row out as well would mean overriding those menu-overlay functions; the notice does the job without that.

## How the install works (for the record)

The install writes `PARAM.SFO` and `DISSINST.DAT` through `LIBSUPPREACC.PRX` (`docs/decomp/data-install-format.md`):
a 113,528-byte table (header, then 28-byte records that are scrambled on disk) and the payloads at 8 KiB
boundaries. At start the game reads the folder's `PARAM.SFO` and the table into `0x08B63800`, and from then on
reads installed entries from `DISSINST.DAT` instead of PACKAGE.BIN. The 494 MB choice writes 1,547 records
(category 1) and a 516 MB file, in about 10 minutes at the port's unlimited speed.

Why the installed data leaves the screen white is not known: the reads succeed (three reads, 391,608 bytes in all,
at the end of the movie, where a game without the install reads the same entry from PACKAGE.BIN), and the game's
thread goes on running. Since the install has no use in the port, this was not followed further.

## Verified (27 November 2026, Windows, clang build, USA disc, AMD RX 9070 XT)

Before the change (main `de6359ca`, data folder `build/port/data-install-test`):

- Extras > Data Install > 494 MB > Yes: "Installation complete!"; `ULUS10566Data` holds `DISSINST.DAT`
  (516,448,128 bytes) and `PARAM.SFO`.
- A new start: the title draws. New Game (Casual, Mon, Action-style, Standard, English, no Prologus transfer, the
  save backed out of and aborted, as in the player's log), the opening movie `LOP.PMF`, then a white screen: every
  pixel 255, still so 30 s later and after a press of cross.
- The same with `ULUS10566Data` moved out of the memory stick: the Moogle, "Welcome to the world of DISSIDIA 012
  FINAL FANTASY, kupo!".

With the change (build `tools/local/port/build-d012-datainstall`, the same data folder, the install still in it):

- Start: the log line above; no read of the folder after its one getstat.
- Extras > Data Install: the notice over Extras, at once; no extra overlay loaded. OK, then "Prologus" Data
  Transfer: its screen ("Prologus Reward Transfer"), back to Extras, back to the title.
- The New Game route above: after the movie, the Moogle's tutorial; `DISSINST.DAT` never opened.
- `D012_DATA_INSTALL=1`: the game opens and reads `PARAM.SFO` and `DISSINST.DAT` at start, as before.
- `d012_tests` passes (`test_data_install_rules`).

Not verified: the European disc, Linux, Android and the Steam Deck; a player's own install made with an older
version (the same files, so the same path).

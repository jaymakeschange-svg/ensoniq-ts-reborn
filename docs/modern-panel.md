# TS Reborn Modern

TS Reborn Modern is TS Reborn with a second, modern panel: the same emulation, the same ROMs and the same sound, with
an interface laid out as The Usual Suspects' emulations are, and a patch manager in place of menu diving. It is a
plugin of its own ("TS Reborn Modern", VST3 and standalone), installed next to TS Reborn; TS Reborn itself is unchanged.

## Install (Windows)

1. Copy `TS Reborn Modern.vst3` to `C:\Program Files\Common Files\VST3`, next to `TS Reborn.vst3`.
2. Rescan plugins in the DAW and load **TS Reborn Modern** as an instrument.
3. The ROMs: the panel uses the ROM folder TS Reborn uses. If TS Reborn runs on the ROMs inside its own VST3 package,
   the modern panel finds them there by itself on its first start. Otherwise click the gear and choose the ROM folder.

`TS Reborn Modern.exe` is the standalone. No ROM is included in this build.

## The panel

- **Header:** the TS's display, with its six soft buttons above and below it (a click on a third of the display presses
  that soft button too), the sound's name with its arrows, star and Save (the TS's Write), Data Entry and Volume as
  knobs, and the page buttons.
- **Play:** Sounds, Presets, Seqs/Songs, BankSet, Compare, Select Voice; one-click BankSet buttons (U0, U1, R2, R3, R4,
  S8: the TS's direct dial, BankSet held while a Bank button is pressed); Bank 0-9 with their LEDs; the six sounds of the
  bank on the display as large buttons; the sound now playing; the recently used ones.
- **Program, Track, Songs, System:** every page button of the TS, one click each.
- **Patches:** the patch manager. Data sources (all, recently used, each BankSet's sounds and presets), categories and
  tags with their counts, and the patches as a list with an info panel or as a grid of six a row (one bank page a row).
  A click loads at once; a double click or Enter loads and goes back; the arrow keys step and load. Imported program
  and preset files are auditioned through the TS's own SysEx receiver: the panel recognises SYS-EX / MIDI:SYSEX
  labels, enables the receiver when needed (including when Data Entry is at minimum), sends one patch to the matching
  edit buffer, and returns to a playable page. The selected file patch stays highlighted instead
  of snapping back to a numbered ROM/RAM entry. Right-click a patch to set its category or tags. The star is Favourites.
- **Original panel:** the TS Reborn panel, one click away; its settings window and disk drive menu are used as they are.
- **Keys:** Ctrl+P (or Ctrl+L) opens the patch manager; the left and right arrows step through the sounds.

## How it works

- **Loading:** patches in the TS's own memory are selected through MIDI in with the bytes the TS itself sends for a
  panel pick: bank select LSB = the BankSet (U0 0, U1 1, R2 2, R3 3, R4 4), then program change 6 x bank + slot for a
  sound and 60 + 6 x bank + slot for a preset. Imported programs and presets are sent as single SysEx dumps to the
  TS's edit buffers (program type 03, preset type 05); the panel handles SYS-EX=ON and the return to play automatically.
  The external file remains highlighted because it is not one of the TS's 600 numbered RAM/ROM locations. Project state
  and ordinary internal program selection remain as TS Reborn does (A105).
- **Names:** read from the TS's own display. Once the TS has started, a second machine that nobody hears boots from the
  same ROMs and a copy of the running memory, dials each BankSet and steps through its ten bank pages, reading six
  names a page: 600 names in a few seconds. The ROM names are kept; the User RAM names are read again once per session
  and whenever a bank page is shown on the display. **Rescan names** in the patch manager reads them all again.
- **Categories:** guessed from the names (and from the other names of the same bank page, as the factory banks group
  one family a bank); a category chosen by hand replaces the guess.
- **Stored:** favourites, tags, categories chosen by hand, the names and the recently used list, in
  `%APPDATA%\TS Reborn\modern-library-ts10.json` (`-ts12.json` for the TS-12), beside TS Reborn's settings.

## Building

As TS Reborn (docs/building.md), with the targets `TSRebornModern_VST3` and `TSRebornModern_Standalone`.
`.github/workflows/modern-windows.yml` builds both on GitHub's Windows runners. With `-DTSR_MODERN_PREVIEW=ON`:

- `TSRebornModern_Preview <folder>` paints the panel to PNG files with sample data and no ROMs.
- `TSRebornModern_Check <ROM folder> [folder]` checks it against the real firmware: the name reader reads all 100 bank
  pages, library selections land on the sound asked for with its name underlined on the display, the BankSet buttons
  dial each BankSet, a bank tile selects its sound, and the editor itself, live, reads the names, loads, steps and dials.

## Changes to TS Reborn's own code

New files only (`app/source/modern`, `app/tools/modern_*.cpp`, `app/resources/modern`), plus two hooks in
`app/source/Processor.*`: `createEditor` makes the modern editor when built with `TSR_MODERN`, and `copyRam()` gives the
name reader a copy of the running memory.

## Licences

TS Reborn: AGPL-3.0 (LICENSE). The modern panel's labels use Roboto (SIL OFL 1.1, `app/resources/modern/OFL-Roboto.txt`),
the display Ensoniq VFD as TS Reborn does. Ensoniq, TS-10, TS-12 and the ROMs belong to their owners; no ROM is in this
repository or in a build.

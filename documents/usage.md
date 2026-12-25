# Using it

It is an Amstrad CPC 6128, 664 or 464, a 6128 Plus or 464 Plus, or a GX4000. It needs ROMs : see `roms.md`.

## On a PC

```
make -C source/cpc emulator
build/cpc -load game.dsk
build/cpc -load game.cpr
```

It needs a C compiler, CMake and SDL3. `build/cpc --help` lists the options.

| | |
| --- | --- |
| `-model <name>` | `6128` (as it is without this), `664`, `464`, `6128+`, `464+`, `gx4000` |
| `-load <file>` | A disk or cartridge from the PC, and start it. A cartridge is started on a 6128 Plus, unless `-model` comes first |
| `-a` `-b` `<path>` | A disk on the storage, in drive A or B |
| `-cart <path>` | A cartridge on the storage |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is RETURN |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory, or the sound |
| `-storage <dir>` `-headless` `-control [port]` | Where the "SD card" is, no window, and `control.py` |

## Keys

Letters, digits and most signs are as they are on the PC's keys. The others :

| | |
| --- | --- |
| F1 to F9, F10 | f1 to f9, f0. So is the number pad |
| Number pad's Enter | The small ENTER |
| End | COPY |
| Home | CLR |
| Backspace, Delete | DEL |
| Print Screen | The menu |
| Ctrl-Escape | Restart, as if it was turned off and on |

Gamepads are the joysticks. A and X are the fire button that most games use. B and Y are the other.

## Starting a disk

"Restart, and start drive A" looks at what is on the disk, and types what seems most likely to start it : a `RUN` of one of its files, or `|CPM`. It is a guess. If it is wrong, type `CAT` to see what is there, then `RUN"name`.

The 6128 Plus starts with a menu. f1 is BASIC, and f2 a game. The usual cartridge's BASIC can use disks too.

What is written to a disk is saved a second after the drive stops.

## The menu

It chooses the model, the disks, the cartridge, the speed and the volume. The model changes at the next restart. What you choose is kept in `cpc.cfg`, which on the board is in `/cpc` on the SD card.

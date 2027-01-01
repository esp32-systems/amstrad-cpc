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
| `<file>` | Start this file, from anywhere on the PC. It can be before or after the options |
| `-start <file>` | Start one that is on the storage |
| `-model <name>` | `6128` (as it is without this), `664`, `464`, `6128+`, `464+`, `gx4000` |
| `-load <file>` | A disk, tape or cartridge from the PC, and start it. A cartridge is started on a 6128 Plus, unless `-model` comes first |
| `-a` `-b` `<path>` | A disk on the storage, in drive A or B |
| `-tape <path>` | A tape on the storage |
| `-cart <path>` | A cartridge on the storage |
| `-speed <n>` | Times real speed, 1 to 16. 0 is flat out |
| `-type <text>` | Type it when it has started. `\n` is RETURN |
| `-frames <n>` `-screenshot <file>` `-dump <file>` `-samples <file>` | Run for so long, then save the picture, the memory, or the sound |
| `-debug` | Start in the debugger |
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
| Ctrl-F11 | The menu |
| Scroll Lock | The debugger |
| Ctrl-F12 | Turbo : as fast as it will go, and back to normal |
| Ctrl-Escape | Restart, as if it was turned off and on |

Gamepads are the joysticks. A and X are the fire button that most games use. B and Y are the other.

## Starting a disk

"Restart, and start drive A" looks at what is on the disk, and types what seems most likely to start it : a `RUN` of one of its files, or `|CPM`. It is a guess. If it is wrong, type `CAT` to see what is there, then `RUN"name`.

The 6128 Plus starts with a menu. f1 is BASIC, and f2 a game. The usual cartridge's BASIC can use disks too.

What is written to a disk is saved a second after the drive stops.

"(make an empty one here)", in the list of disks, makes `new.dsk` in that directory and puts it in the drive. It is formatted, with 178K free.

## Tapes

Choose a `.cdt` or `.tzx` file for "Tape", then "Restart, and start the tape". It types `|TAPE` if there is a disk drive, then `RUN"`. The CPC starts and stops the tape itself. While it turns, everything runs as fast as it can, unless "Tapes load" is "Normal".

To save, type `|TAPE` and then `SAVE"name`. It goes at the end of the tape, and the file is saved a second later. "Rewind the tape" goes back to the start of it, to load what was saved. The list has "(make an empty one here)" too.

## The debugger

Scroll Lock stops the machine and shows the registers and memory. F7 is a step, F8 a step over a call, F9 a breakpoint at the top line, F2 goes back to where it is, and F5 runs. Digits and A to F type an address, with Shift for the memory's. F3 shows the RAM in pages of 16K, and F4 and F6 change the page. Tab shows the screen while it is held. Up and Down move the memory, a screenful at a time. Escape runs too, F1 restarts.

## The menu

It chooses the model, the disks, the tape, the cartridge, the speed and the volume. The model changes at the next restart. What you choose is kept in `cpc.cfg`, which on the board is in `/software/amstrad-cpc` on the SD card.

## Controlling it from the PC

`source/scripts/control.py` controls the emulator from a PC while it runs : the board, over its USB-C cable, or with `-r` the PC version, if that was started with `-control`. In the Windows and Linux downloads it is beside the emulator, as `control.py`, and needs Python 3. It copies files, starts programs, presses keys, takes pictures, reads and changes memory, and measures the speed. [control.md](control.md) has all its commands, as `-h` does.

```
control.py shot   save the display, as shot.png
```

## The launcher

On a board with the launcher, which keeps several systems in its flash, **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift. The machine is stopped at once, as when the board is reset. Without the launcher it does nothing.

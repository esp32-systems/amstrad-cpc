# Changes, newest first

## 1st January 2027 : version 1.8

- **Ctrl-F11 opens the menu**, and closes it. It was Print Screen, which Windows and Linux use for a picture of the screen. Print Screen is now an ordinary key.
- **The Windows and Linux downloads have `control.py`**, which works the emulator from a script or the command line. It needs Python 3. `control.md` has its commands.
- `install.md` explains the launcher, which keeps several emulators on the board.

## 1st January 2027 : version 1.7

- **On the SD card, everything but the ROMs is in `/software/amstrad-cpc`**, which was `/amstrad-cpc`. Move yours, or it won't find them. That is the games, the disks, and the settings. The ROMs stay in `/systems/roms/amstrad-cpc`.
- **The function keys are the computer's own again** : of those that controlled the emulator only Ctrl-F12 (turbo) is left, and the rest is in the menu (Print Screen).
- **On the PC, a file is started by its name by itself**, as the last thing on the line. `-start` is for one on the storage. `usage.md` has them.
- The parts that the emulators have in common are in one place, https://github.com/esp32-systems/components, as `source/shared`. Nothing is different to use. A `git clone` needs `--recurse-submodules`, or the first `make` fetches it.

## 29th December 2026 : version 1.6

- **On the SD card, the ROMs go in `/systems/roms/amstrad-cpc`**, which were in `/amstrad-cpc/system`. Move yours, or it won't find them.
- **A quick tap of Scroll Lock always stops it for the debugger**, and quick taps of the debugger's own keys work too. One that was let go before the debugger looked was missed.
- **The menu's lists start in `/amstrad-cpc`**, if it is there and nothing has been chosen yet, and not at the top of the card.
- **The lists of files show everything.** What can't be used here is grey, after the rest.

## 28th December 2026 : version 1.5

- **On the SD card, everything is in `/amstrad-cpc`** : the ROMs in `/amstrad-cpc/system`, which were in `/roms`. It was `/cpc` for the rest. Move yours, or it won't find them.

## 28th December 2026 : version 1.4

- **Shift-Pause goes to the launcher's menu**, and so does Ctrl-Alt-AltGr with Shift, on a board that has the launcher.
- **`control.py` is the same in every one of these emulators.** What is only for this one is in `machine.py`, beside it. All the commands are in `documents/control.md`. Some have changed : `run` takes its frames in decimal. It can `try` a file from the PC, and `shot` takes PNG or PPM.
- **The debugger's keys are the same in every one of these emulators.** Up and Down move its memory, and Escape runs it. They are all in `documents/usage.md`.
- **The debugger's cycles are those since the frame began**, in decimal.
- **The debugger's names are green and its values cyan**, in columns.

## 26th December 2026 : version 1.3

- **Capitals are typed as capitals.** Gremlin's tapes need `RUN"` to be, as they read it from the screen : Skate Crazy, Footballer of the Year 2, Gauntlet II and Basil the Great Mouse Detective load now.
- **More tapes load.** The recorder's motor doesn't notice being turned off for a few microseconds, which the CPC does 50 times a second, and a tape has 3 seconds of nothing at its start. ATV Simulator, Mundial de Futbol, Angel Nieto and Bubble Bobble needed one of those.
- **The board's green LED flashes while something loads.**
- **In a list of files, a letter goes to the first name that starts with it**, and again to the next.

## 26th December 2026

- **Version 1.2.** Version 1.1 could leave a line of the picture as it was, when two of its pixels changed in certain ways. What it compares lines by is better now.
- **Version 1.1.**
- Tapes : `.cdt` and `.tzx`, loading and saving.
- Empty disks and tapes can be made from the menu.
- The debugger, on Scroll Lock.
- **Every frame is drawn on the board.** It was 45 of 50 : BASIC's flashing colours had all the lines drawn again, though none of them used those. Core 1's drawing takes 14% of it at BASIC's prompt, not 48%, and the machine 44% of core 0, not 53%.

## 25th December 2026

- **Version 1.0.**
- **The monitor is always 60Hz.** "Display" isn't in the menu any more (the owner). The machine itself is still 50Hz.
- A ROM that is copied to the card later is found when its model is chosen, without restarting the board.
- The documents, and tests for the Z80's times and the disk controller.
- The first version : six models, with disks and cartridges.

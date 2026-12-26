# Where it has got to

**Version 1.3 is released**, and its own files were tried on Linux, Windows (Wine) and the board, where it keeps to full speed (26th December 2026).

For whoever picks this up. Read it first, then `plans.md`.

**On the PC, a 6128, 664, 464, 6128 Plus, 464 Plus and GX4000 all start, and most games run.** It runs on the board too, at full speed, with more than half of core 0 to spare. **Version 1.0 is released**, and 1.1 has tapes and the debugger. `../todo.md` has what is left.

- `../validation.md` has what was tried. Most games were only started, and nobody has listened to the sound.
- The Z80 only just fits in the board's internal RAM : `../components/z80.md`.
- `-load` types what `DSKCommand()` thinks will start the disk, after 120 frames. If a disk doesn't start, look at its catalogue before looking for a fault.
- The ROMs are in `build/roms/cpc` : `../roms.md`. The programs are in the owner's `~/Downloads/Amstrad_CPC_TOSEC_2012_04_23.zip`.

## The rules

- `/aux/systems/common/reference.md` is how everything is done here.
- **The board isn't yours.** The owner has to say, each time, and `/aux/systems/board.md` says who has it.
- **Never commit ROMs or games.** They go in `build/` and `disks/`, which git ignores.

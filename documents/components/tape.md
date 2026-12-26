# Tapes : `cpc_tape.c`

A `.cdt` file is the same as the Spectrum's `.tzx` : blocks, which say how long each half of each wave lasts, in cycles of 3.5MHz. It is kept whole in memory. Time in this file is in halves of those cycles, as there are 7 in a microsecond.

- **The tape moves when the motor is on**, which is bit 4 of the 8255's port C. PLAY is always pressed.
- **Reading** is bit 7 of port B. `TAPRead()` moves the tape to the time that it is asked for.
- **Recording** starts when bit 5 of port C changes with the motor on. It goes at the end of the tape. When the motor stops, or there is a gap, it is made into a block of data (`11`) if it is what the firmware writes. If it isn't, it is blocks of lengths (`13`).
- **The kinds of block** : `10` to `15`, `18`, `19`, silence, loops, and those with only text. Jumps, calls, choices, and compressed `18` blocks aren't followed.
- **Tapes load fast** : while the motor is on and there is some tape left, the machine runs flat out. It is a setting.

`source/tests/cpc/tapes.py` records a program, changes the tape to each kind of block, and loads them all.

# The tests

All run on the PC. None needs the board, and only the tapes need ROMs. GitHub runs the first, third and fourth, each time.

| | Against | How long | |
| --- | --- | --- | --- |
| `make -C source/components/z80/test test` | Tables, worked out from the Z80's cycles | Seconds | How long each instruction takes, and when it uses a port |
| `make -C source/components/z80/test zex ZEX=<file>` | A real Z80's results | 15 seconds | ZEXDOC, its 67 tests side by side. It needs `zexdoc.com`, which isn't in the repository |
| `make -C source/shared/parts/upd765/test test` | Worked out | Seconds | The disk controller : seeking, reading, writing, formatting, and what goes wrong |
| `make -C source/shared/parts/ay-3-8912/test test` | Worked out | Seconds | The sound chip |
| `python3 source/tests/cpc/tapes.py` | The firmware | Seconds | Tapes : a program is saved, the tape is changed to each kind of block, and all are loaded. It needs the ROMs |

Not scripts, but done by hand : starting many programs and looking at the pictures (`../validation.md`).

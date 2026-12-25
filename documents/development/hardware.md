# The real machine

This is from general knowledge. The firmware of each model, and the programs in `../validation.md`, all work with it as it is here.

| | 464 | 664 | 6128 | 464 Plus | 6128 Plus | GX4000 |
| --- | --- | --- | --- | --- | --- | --- |
| RAM | 64K | 64K | 128K | 64K | 128K | 64K |
| Programs from | Tape | Disk | Disk | Cartridge, tape | Cartridge, disk | Cartridge |

All have a Z80 at 4MHz that can only use memory once in a microsecond, a 6845, a gate array, an 8255, and an AY-3-8912 at 1MHz. The picture is 312 lines of 64us.

## Ports

| | |
| --- | --- |
| `7Fxx` | The gate array : 0 choose a pen, 1 its colour, 2 the mode and ROMs, 3 the RAM (top two bits) |
| `BCxx` `BDxx` `BFxx` | 6845 : select, write, read |
| `DFxx` | Which upper ROM. 7 is AMSDOS |
| `F4xx` to `F7xx` | 8255 : the sound chip's data, vertical sync and what model it is, the keyboard's row and the sound chip's control, its own control |
| `FA7E` | The drives' motor |
| `FB7E` `FB7F` | The disk controller : status, data |

The keyboard is on the sound chip's port. Joysticks are two of its rows.

## The 6128's memory

| | 0 | 1 | 2 | 3 | 4 to 7 |
| --- | --- | --- | --- | --- | --- |
| `0000` | 0 | 0 | 4 | 0 | 0 |
| `4000` | 1 | 1 | 5 | 3 | 4 to 7 |
| `8000` | 2 | 2 | 6 | 2 | 2 |
| `C000` | 3 | 7 | 7 | 7 | 3 |

The picture always comes from banks 0 to 3.

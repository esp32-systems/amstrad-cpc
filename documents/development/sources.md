# Sources

**No code was copied from any source in the first table** : they were read for facts, or run to compare with.

| Source | What was taken from it |
| --- | --- |
| MAME 0.289 | Run, to see that the ROMs are whole, and what two programs that don't work here do there |
| ZEXDOC, by Frank Cringle | Testing the Z80 |

The rest of `hardware.md` is generally known, and was borne out by programs working.

What the ROMs are is in `../roms.md`. They are not free to publish, and aren't in the repository. Nor are the programs that it was tried with.

## Code from the owner's other projects

| | From | |
| --- | --- | --- |
| `environment`, `runtime`, `scripts`, `control`, `roms`, `display`, `usb`, `hid`, `keyboard`, `sound`, `storage`, `network`, `common`, the menu and settings | `bbc-master`, `45f80a2`, with its settings and blank screen put right as in `279ecef`. It had most of it from `atari-8-bit` | Names changed, and the commands and menu are the Amstrad's |
| `z80`, `z80gen.py` | `spectrum-next`, `eda2652` | Without the Z80N's instructions, and with an Amstrad's times |
| `ay8912`, `cpc_sound.c` | `oric`, v1.0 | |

`upd765` and the rest of `cpc` are new.

## Code by others

| | |
| --- | --- |
| `display/src/lt8912b.c`, `esp_lcd_lt8912b.h` | Espressif's HDMI bridge driver, Apache 2.0 |
| `common/src/font.c` | The font, from the Neo6502 firmware, MIT |
| `storage/src/usbkey.c` | By Veselin Sladkov and the owner. It has no licence notice |
| TinyUSB, ESP-IDF, esp_codec_dev | Downloaded when building |

**The licence is GPL version 3** (`LICENSE`), as the others' is, with the parts by others in `NOTICE`.

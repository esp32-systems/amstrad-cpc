# The machine : `components/cpc`

| | |
| --- | --- |
| `cpc_memory.c` | RAM, ROMs and which is where. The Z80 is built into it |
| `cpc_machine.c` | The ports, the 8255, the models, and running a frame |
| `cpc_picture.c` | `picture.md` |
| `cpc_asic.c` | `asic.md` |
| `cpc_cartridge.c` | The Plus's cartridges |
| `cpc_run.c` | Frames at the right speed, and pausing |
| `cpc_video.c` | Putting the lines on the display. On the board this is on core 1. A line is only drawn if its pixels, or a colour that they use, have changed |
| `cpc_sound.c` | The sound chip's writes, kept with their times and played on core 1 |
| `cpc_keyboard.c` | Keys, joysticks, and typing by itself |
| `cpc_disk.c` | The files that are disks, making an empty one, and what to type to start one |
| `cpc_tape.c` | `tape.md` |

**Time is in microseconds.** Every instruction is a whole number of them. The CPU runs to the end of each horizontal sync, as an interrupt can only start then.

**Memory** is a pointer for each 8K, to read and to write. NULL to write is the ASIC's registers. Writing always goes to RAM, whatever ROM is there.

**Ports** are chosen by a bit of the high byte being 0, so one instruction can use more than one. `CPCOut()` looks at each in turn.

**A frame** is from one vertical sync to the next.

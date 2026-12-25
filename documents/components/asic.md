# The Plus : `cpc_asic.c`

Its registers are hidden until a sequence of 17 bytes is written to the 6845's select port. Then the gate array's port can put them at `4000` to `7FFF`, or choose which part of the cartridge is the lower ROM.

| | |
| --- | --- |
| Sprites | 16, drawn over a line when it has finished, but not over the border |
| Colours | 4096. The gate array's own colours are put in there too |
| Interrupt | At a line that is chosen, in place of every 52 |
| Split | The picture goes on from another address after a line |
| Scrolling | By pixels across, and lines down |
| Sound by DMA | Three lists of instructions in memory, one done in each line |
| Vector | For IM 2, saying which it was. A plain Amstrad gives `FF` |

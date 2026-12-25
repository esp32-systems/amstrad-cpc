# The picture : `cpc_picture.c`

The 6845 and the gate array are together, as each character of one is a microsecond, and two bytes, of the other.

`PICRunTo()` draws as far as a time. It is called before anything it uses is changed, and at the end of each run of the CPU. It does as many characters as are the same in one go : picture, border, or sync.

**A line** (`CPCLINE`) has a number for each pixel of mode 2, and the colour of each number. 0 to 15 are the pens, 16 the border, and 17 to 31 the Plus's sprites. If a pen's colour is changed once some of the line is drawn, it gets a new number. So nothing that is drawn has to be drawn again, and the Plus's 4096 colours fit in a byte.

**Interrupts** : the gate array counts horizontal syncs, and interrupts at 52. Two after vertical sync starts, the count goes back to 0. It interrupts then only if it had reached 32.

768 pixels are shown, and 288 lines from the 24th after vertical sync. That has most of what a monitor shows.

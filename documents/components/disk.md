# Disks

**`upd765`** is the controller, with the `.dsk` files in its drives. It uses a file's image where it is in memory. Each track's sectors are put round it as they would be on a real disk, so each comes past at its time. A byte that the CPU doesn't take in time ends the command, which some protection uses.

- An Amstrad never tells it to stop, so every read ends with "end of cylinder". That is right.
- A sector can have been stored several times, for those that are different each time they are read. Each is given in turn.
- What was wrong with a sector (a bad CRC, or deleted) is kept in the file, and is given again.

**`cpc_disk.c`** reads and saves the files. `DSKCommand()` chooses what starts a disk, by the names in its catalogue : `DISC`, `DISK` and the like are best, then BASIC, then programs with somewhere to start.

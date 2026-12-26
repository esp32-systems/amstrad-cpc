# The plan

An Amstrad CPC 6128, 664, 464, 6128 Plus, 464 Plus and GX4000, for the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`.

## Decided

- It is public on GitHub, at `esp32-systems/amstrad-cpc` (the owner, 25th December 2026).
- **Only the ROMs of the model that is chosen have to be there** (the owner, 25th December 2026). The others can be missing. Choosing a model without its ROMs says which files it needs, and stays as it was.
- Where each part came from is in `sources.md`.

## The phases

- [x] 1. The framework, from `bbc-master`
- [x] 2. The Z80, with an Amstrad's times
- [x] 3. Memory, ports, keyboard and picture : BASIC runs
- [x] 4. Sound
- [x] 5. Disks
- [x] 6. The Plus, and cartridges
- [x] 7. The menu, settings and `control.py`
- [x] 8. Many programs tried, and what that found put right
- [x] 9. Documents and tests
- [x] 10. On the board : it works, at full speed
- [x] 11. Version 1.0. Its own files were tried on Linux, Windows (Wine) and the board
- [x] 12. Tapes, the debugger, and empty disks and tapes from the menu
- [x] 13. Version 1.1
- [ ] 14. Version 1.2, which puts right a fault in 1.1's drawing

## Put off till later

| Question | What was done meanwhile |
| --- | --- |
| Tapes and the debugger | They weren't in version 1.0. Version 1.1 has them. |

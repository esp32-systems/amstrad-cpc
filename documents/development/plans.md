# The plan

An Amstrad CPC 6128, for the Olimex ESP32-P4-PC, Linux and Windows, by `/aux/systems/common/reference.md`. **Then its variants : the 664 and 464, then the 6128 Plus, 464 Plus and GX4000.**

Not started. It comes after `bbc-master`.

- **Only the ROMs of the model that is chosen have to be there** (the owner, 25th December 2026). The others can be missing. Choosing a model without its ROMs says which files it needs, and stays as it was.

| Part | From |
| --- | --- |
| The framework | `atari-8-bit`, v1.0, as `bbc-master` has it |
| `z80` | To be compared : `msx-turbor`, `elan-enterprise`, `spectrum-next`, `commodore-128` and others have one |
| AY-3-8912 | `oric` |
| 6845 | `bbc-master`, when it is written |
| Gate array, 8255, uPD765 disk controller, the Plus's ASIC | New |

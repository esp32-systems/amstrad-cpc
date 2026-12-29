# The ROMs

They aren't included, as they are copyright and aren't free to publish.

**Put them in `/systems/roms/amstrad-cpc` on the SD card.** On a PC that is `roms/amstrad-cpc`, in the directory that the program is in, or `build/roms/amstrad-cpc` if you built it yourself.

Only those of the model that you choose have to be there. If a model's ROMs are missing, the menu passes over it and says which file it needs.

| File | Model | Size | |
| --- | --- | --- | --- |
| `cpc6128.rom` | 6128 | 32K | The firmware, and BASIC 1.1 |
| `cpc664.rom` | 664 | 32K | The same for it |
| `cpc464.rom` | 464 | 32K | The same, with BASIC 1.0 |
| `cpcados.rom` | 6128, 664, and a 464 with a disk | 16K | AMSDOS, for disks. A 464 starts without it |
| `plus-system.cpr` | 6128 Plus, 464 Plus, GX4000 | 128K | The cartridge that came with a Plus : the firmware, BASIC, AMSDOS and Burnin' Rubber. It isn't needed if you have another cartridge |

## Where to get them

There is no official place to download them. They can be read from the chips, or the cartridge, of a machine that you own. The names of the first four are those that MAME uses.

`source/scripts/getroms.py` finds them in a zip file or a directory, whatever they are called :

```
python3 source/scripts/getroms.py <zip file or directory>
```

## Their SHA-256s

These are of the files that it was tested with. They weren't compared with any from an official source, as there is none.

| | |
| --- | --- |
| `cpc6128.rom` | `31c3668c67bea027dab698ece233c9434d9324f9ba7dac84db58f400b6689562` |
| `cpc664.rom` | `1fcb20cf169f170774bf94954db9372c95edd038a5cb8e5199774552b93f8747` |
| `cpc464.rom` | `00960d9bf75b2b90856c970f1aa078e1e2aa028b2c104f1dded0262f5d37b15e` |
| `cpcados.rom` | `ea65e0fb44ee93ede4b6c507509b7e5ddf497fb7155023bea91ef229469fa04d` |
| `plus-system.cpr` | `8aa7ca13d31f38105291185ac412dc995424bf3143d4bbc2bc0bae8380c25820` |

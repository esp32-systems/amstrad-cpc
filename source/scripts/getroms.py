#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      getroms.py
#       Purpose :   Finds the Amstrad's ROMs in a zip file or a directory, whatever they are called.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 getroms.py <zip file or directory> [directory]
#
#       The second is build/roms/amstrad-cpc if not given, where the PC's emulator looks as well as in
#       /systems/roms/amstrad-cpc on its storage. "control.py roms" sends them from there to the SD card. They are
#       known by their SHA-256. Any that aren't there are listed. See documents/roms.md.
#
import hashlib,os,sys,zipfile

TARGET = os.path.join(os.path.dirname(os.path.abspath(__file__)),"../../build/roms/amstrad-cpc")
MOST = 262144                                                                   # Bigger files aren't looked at
ROMS = {                                                                        # Their SHA-256s
    "31c3668c67bea027dab698ece233c9434d9324f9ba7dac84db58f400b6689562":"cpc6128.rom",
    "1fcb20cf169f170774bf94954db9372c95edd038a5cb8e5199774552b93f8747":"cpc664.rom",
    "00960d9bf75b2b90856c970f1aa078e1e2aa028b2c104f1dded0262f5d37b15e":"cpc464.rom",
    "ea65e0fb44ee93ede4b6c507509b7e5ddf497fb7155023bea91ef229469fa04d":"cpcados.rom",
    "8aa7ca13d31f38105291185ac412dc995424bf3143d4bbc2bc0bae8380c25820":"plus-system.cpr",
}
NEEDED = "cpc6128.rom"                                                         # The others are for some models only

def Files(source):
    if os.path.isdir(source):
        for directory,_,names in os.walk(source):
            for name in names:
                path = os.path.join(directory,name)
                if os.path.isfile(path) and os.path.getsize(path) <= MOST: yield open(path,"rb").read()
    else:
        with zipfile.ZipFile(source) as z:
            for i in z.infolist():
                if i.file_size <= MOST: yield z.read(i)

if len(sys.argv) < 2: sys.exit("getroms.py <zip file or directory> [directory]")
target = sys.argv[2] if len(sys.argv) > 2 else TARGET
os.makedirs(target,exist_ok = True)
found = set()
for data in Files(sys.argv[1]):
    name = ROMS.get(hashlib.sha256(data).hexdigest())
    if name is None: continue
    with open(os.path.join(target,name),"wb") as f: f.write(data)
    found.add(name)
for name in sorted(set(ROMS.values()) - found): print(name,"isn't there")
print("{0} of {1} ROMs, in {2}".format(len(found),len(ROMS),target))
sys.exit(NEEDED not in found)

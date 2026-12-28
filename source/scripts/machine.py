#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   What belongs to the Amstrad in control.py.
#       Date :      27th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       control.py is the same in every emulator. The settings, and what they do, are at its start.
#
# *******************************************************************************************
# *******************************************************************************************

from control import *

NAME = "the Amstrad"
GREETING = "CPCCONTROL"
ROMS = "amstrad-cpc"
HAS = "sound network profile regs load type joy"
FRAME_RATE = 2000000 / (312 * 128)   # 50.08 frames a second
REGISTERS = [ "AF","BC","DE","HL","IX","IY","SP","PC","AF'","BC'","DE'","HL'","I","R","IM" ]
FLAGS = ("AF","SZ5H3PNC")
JOYSTICK = { "up":1,"down":2,"left":4,"right":8,"fire":0x10,"other":0x20 }
PLAYERS = { "1":"1","2":"2" }
DRIVES = { "a":"0","b":"1","cart":"2","tape":"3" }

MODELS = [ "6128","664","464","6128+","464+","gx4000" ]                                                  # cpc_machine.h's order

@Command("reset [model] [disk]","turn it off and on, perhaps as another (6128 664 464 6128+ 464+ gx4000), perhaps starting the disk in drive A",words = (0,2))
def ResetCommand(link,storage,words,args):
    model = [ MODELS.index(w.lower()) for w in words if w.lower() in MODELS ]
    if any(w.lower() not in MODELS + [ "disk" ] for w in words): raise ControlError("usage : reset [model] [disk]")
    link.Command("RESET","1" if "disk" in words else "0",*[ str(m) for m in model ])

@Command("chips","the 6845's, gate array's and sound chip's registers","memory")
def ChipsCommand(link,storage,words,args):
    d = bytes.fromhex(link.Command("CHIPS"))
    print("6845  ",d[:18].hex(" ").upper())
    print("Mode {0}, ROMs {1:02X}, banks {2}, upper ROM {3}".format(*d[18:22]))
    print("Pens, and border  "," ".join("{0:X}{1:02X}".format(d[i],d[i + 1]) for i in range(22,56,2)))
    print("AY    ",d[56:72].hex(" ").upper())

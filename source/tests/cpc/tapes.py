# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      tapes.py
#       Purpose :   Check tapes : what BASIC saves is loaded again, from every kind of block.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 tapes.py    It needs build/roms/amstrad-cpc. The tape that is recorded is changed to the other kinds of
#                           block here, by this file's own code, and each is loaded.
#
# *******************************************************************************************
# *******************************************************************************************

import os,shutil,struct,subprocess,sys,tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE,"../../..")
PROGRAM = os.path.join(ROOT,"build/cpc")
ROMS = os.path.join(ROOT,"build/roms")
EMPTY = b"ZXTape!\x1A\x01\x14"
WHERE = 0x9000                                                                  # What the program writes, if it was loaded
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<44} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else why))

def Run(storage,frames,*options):
    dump = os.path.join(storage,"dump")
    subprocess.run([PROGRAM,"-storage",storage,"-headless","-speed","0","-frames",str(frames),"-dump",dump,*options],check = True,
                   stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = dict(os.environ,SDL_AUDIODRIVER = "dummy"))
    return open(dump,"rb").read()

def Storage(tape):
    storage = tempfile.mkdtemp()
    shutil.copytree(ROMS,storage,dirs_exist_ok = True)
    if tape is not None: open(os.path.join(storage,"t.cdt"),"wb").write(tape)
    return storage

def Blocks(tape):
    """The blocks of data in a tape : their numbers, and the data."""
    p = len(EMPTY)
    while p < len(tape):
        assert tape[p] == 0x11,"There is a block of kind {0:02X}".format(tape[p])
        h = struct.unpack("<6HBHHB",tape[p + 1:p + 19])
        count = h[8] | (h[9] << 16)
        yield h[:8],tape[p + 19:p + 19 + count]
        p += 19 + count

def Lengths(h,data):
    bits = len(data) * 8 - (8 - h[6])
    out = [ h[0] ] * h[5] + [ h[1],h[2] ]
    for i in range(bits): out += [ h[4] if data[i >> 3] & (0x80 >> (i & 7)) else h[3] ] * 2
    return out

def Three(n): return struct.pack("<I",n)[:3]

def AsLengths(h,data):
    l,out = Lengths(h,data),b""
    for i in range(0,len(l),255): out += bytes([ 0x13,len(l[i:i + 255]) ]) + struct.pack("<{0}H".format(len(l[i:i + 255])),*l[i:i + 255])
    return out + b"\x20" + struct.pack("<H",h[7])

def AsParts(h,data):                                                            # A leader, lengths, and data, with a text and a group
    return b"\x30\x02Hi\x21\x01A\x12" + struct.pack("<HH",h[0],h[5]) + b"\x13\x02" + struct.pack("<HH",h[1],h[2]) + \
           b"\x14" + struct.pack("<HHBH",h[3],h[4],h[6],h[7]) + Three(len(data)) + data + b"\x22"

def Samples(h,data,each):                                                       # How many samples each lasts
    at,last,out = 0,0,[]
    for n in Lengths(h,data):
        at += n
        out.append(round(at / each) - last)
        last = round(at / each)
    return out

def AsSamples(h,data):
    bits,level = "",0
    for n in Samples(h,data,79): level ^= 1;bits += str(level) * n
    used = len(bits) % 8 or 8
    bits += "0" * (-len(bits) % 8)
    raw = int(bits,2).to_bytes(len(bits) // 8,"big")
    return b"\x15" + struct.pack("<HHB",79,h[7],used) + Three(len(raw)) + raw

def AsRuns(h,data):
    raw = b"".join(bytes([ n ]) if n < 256 else b"\0" + struct.pack("<I",n) for n in Samples(h,data,3500000 / 44100))
    return b"\x18" + struct.pack("<IH",len(raw) + 10,h[7]) + Three(44100) + b"\x01" + struct.pack("<I",len(raw)) + raw

def AsSymbols(h,data):
    bits = len(data) * 8 - (8 - h[6])
    body = struct.pack("<HIBBIBB",h[7],2,2,2,bits,2,2)
    body += struct.pack("<BHH",0,h[0],0) + struct.pack("<BHH",0,h[1],h[2]) + struct.pack("<BHBH",0,h[5],1,1)
    body += struct.pack("<BHH",0,h[3],h[3]) + struct.pack("<BHH",0,h[4],h[4]) + data
    return b"\x19" + struct.pack("<I",len(body)) + body

def AsLoop(h,data):                                                             # The leader is a loop, of two at a time
    return b"\x24" + struct.pack("<H",h[5] // 2) + b"\x13\x02" + struct.pack("<HH",h[0],h[0]) + b"\x25" + \
           b"\x11" + struct.pack("<6HBH",h[0],h[1],h[2],h[3],h[4],h[5] & 1,h[6],h[7]) + Three(len(data)) + data

def Loads(name,tape,*options):
    storage = Storage(None)
    file = os.path.join(storage,"x.cdt")
    open(file,"wb").write(tape)
    return name,Run(storage,2000,"-load",file,*options)[WHERE:WHERE + 4] == b"\x7B\x2D\x7B\x2D"

if not os.path.exists(os.path.join(ROMS,"amstrad-cpc/cpc464.rom")): print("There are no ROMs, so nothing was checked");sys.exit(0)

program = "10 REM {0}\\n20 POKE &9000,123:POKE &9001,45:POKE &9002,123:POKE &9003,45\\n".format("".join(chr(65 + i % 26) for i in range(200)))
storage = Storage(EMPTY)
Run(storage,4000,"-model","464","-tape","/t.cdt","-type","|TAPE\\n" + program + "SAVE\\\"TEST\\n ".replace("\\\"","\""))
tape = open(os.path.join(storage,"t.cdt"),"rb").read()
blocks = list(Blocks(tape))
Check("What is saved is a header and data",len(blocks) == 2 and blocks[0][1][0] == 0x2C and blocks[1][1][0] == 0x16,str([ (b[0],len(b[1])) for b in blocks ]))
Check("The header has its name",blocks[0][1][1:5] == b"TEST")
kinds = [ ("Loaded from what was recorded",tape) ]
for name,change in (("lengths",AsLengths),("a leader, and data",AsParts),("samples",AsSamples),("runs",AsRuns),("symbols",AsSymbols),("a loop",AsLoop)):
    kinds.append(("Loaded from " + name,EMPTY + b"".join(change(*b) for b in blocks)))
with ThreadPoolExecutor(4) as pool:
    jobs = [ pool.submit(Loads,n,t,"-model","464") for n,t in kinds ] + [ pool.submit(Loads,"Loaded by a 6128",tape,"-model","6128") ]
    for j in jobs: Check(*j.result())
print("{0} wrong".format(wrong))
sys.exit(1 if wrong else 0)

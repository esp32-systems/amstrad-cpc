# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      z80gen.py
#       Purpose :   Generate the Z80's instruction decoders (the cases of its switches)
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 z80gen.py <directory>
#
#       Writes these files of switch cases, which z80_execute.h includes inside its switches :
#
#           z80_main.h      unprefixed instructions
#           z80_labels.h    a table of where each of those is
#           z80_index.h     DD and FD prefixed (IX or IY, as XY) : those that don't use HL,
#                           H, L or (HL) are not there, and run as unprefixed (default)
#           z80_cb.h        CB prefixed (and DD CB / FD CB, with the address worked out)
#           z80_ed.h        ED prefixed
#
#       The opcodes are decoded by their fields, x (bits 7-6), y (5-3), z (2-0), p (y >> 1)
#       and q (y & 1), as in "Decoding Z80 Opcodes" (Cristian Dinu, z80.info). Each case
#       adds its time to `cycles`, in microseconds : see microseconds().
#

import sys,os

CC = [ "!(F & FZ)","(F & FZ)","!(F & FC)","(F & FC)","!(F & FP)","(F & FP)","!(F & FS)","(F & FS)" ]
ALU = [ "ADD8","ADC8","SUB8","SBC8","AND8","XOR8","OR8","CP8" ]
ROT = [ "RLC8","RRC8","RL8","RR8","SLA8","SRA8","SLL8","SRL8" ]

#
#       An Amstrad's Z80 can only use memory once in each microsecond, and waits for its turn. So every instruction is a whole
#       number of them. This is T-states / 4, rounded up, but for those that have to wait more than once.
#
def microseconds(code,t,prefix):
    time = (t + 3) // 4
    if "--B != 0" in code or "PUSH(" in code and "if (" not in code and "IMM16" not in code: time += 1
    if ("WRITE16(ea," in code or "= READ16(ea)" in code): time += 1
    if "READ16(SP)" in code or "OUTPORT(BC" in code or "INPORT(BC" in code: time += 1
    if "XY.w + " in code and "WRITE(ea,IMM())" in code: time += 1                  # LD (IX+d),n
    if "= LDI" in code or "= LDD" in code or any(n in code for n in ("INI(","IND(","INIR(","INDR(","OUTI(","OUTD(","OTIR(","OTDR(")): time += 1
    if prefix == 4: time += 1
    return time

class Generator(object):
    def __init__(self,indexed):
        self.indexed = indexed                                                      # DD/FD : HL is XY

    def hl(self):
        return "XY.w" if self.indexed else "HL"

    def reg(self,r,plain = False):
        """An 8 bit register : plain means H and L, even when indexed."""
        names = [ "B","C","D","E","H","L",None,"A" ]
        if r == 4 and self.indexed and not plain: return "XY.b.h"
        if r == 5 and self.indexed and not plain: return "XY.b.l"
        return names[r]

    def rp(self,p):
        return [ "BC","DE",self.hl(),"SP" ][p]

    def rp2(self,p):
        return [ "BC","DE",self.hl(),"AF" ][p]

    def address(self):
        """Code that sets ea to the (HL) or (XY+d) address."""
        if self.indexed:
            return "ea = (uint16_t)(XY.w + (int8_t)IMM());WZ = ea;"
        return "ea = HL;"

    def main(self,op):
        """The code and T-states of an unprefixed (or DD/FD) instruction, or None."""
        x,y,z = op >> 6,(op >> 3) & 7,op & 7
        p,q = y >> 1,y & 1
        ix = self.indexed
        uses = False                                                                # Uses HL, H, L or (HL)
        if x == 0:
            if z == 0:
                if ix: return None
                return [ ("",4),("EXAFAF();",4),
                         ("{ int8_t d = (int8_t)IMM();if (--B != 0) { JUMPBY(d);WZ = PC;cycles += 1; } }",8),
                         ("{ int8_t d = (int8_t)IMM();JUMPBY(d);WZ = PC; }",12),
                         None,None,None,None ][y] or \
                       ("{ int8_t d = (int8_t)IMM();if (%s) { JUMPBY(d);WZ = PC;cycles += 1; } }" % CC[y-4],7)
            if z == 1:
                if q == 0:
                    if ix and p != 2: return None
                    return ("%s = IMM16();" % self.rp(p),10)
                return ("%s = ADD16(%s,%s);" % (self.hl(),self.hl(),self.rp(p)),11)
            if z == 2:
                code = [ [ ("WRITE(BC,A);WZ = ((BC + 1) & 0xFF) | (A << 8);",7),
                           ("WRITE(DE,A);WZ = ((DE + 1) & 0xFF) | (A << 8);",7),
                           ("ea = IMM16();WRITE16(ea,%s);WZ = ea + 1;" % self.hl(),16),
                           ("ea = IMM16();WRITE(ea,A);WZ = ((ea + 1) & 0xFF) | (A << 8);",13) ],
                         [ ("A = READ(BC);WZ = BC + 1;",7),
                           ("A = READ(DE);WZ = DE + 1;",7),
                           ("ea = IMM16();%s = READ16(ea);WZ = ea + 1;" % self.hl(),16),
                           ("ea = IMM16();A = READ(ea);WZ = ea + 1;",13) ] ][q][p]
                if ix and p != 2: return None
                return code
            if z == 3:
                if ix and p != 2: return None
                return ("%s%s;" % (self.rp(p),"++" if q == 0 else "--"),6)
            if z == 4 or z == 5:
                fn = "INC8" if z == 4 else "DEC8"
                if y == 6:
                    return ("%s{ uint8_t v = %s(READ(ea));WRITE(ea,v); }" % (self.address(),fn),11 + (8 if ix else 0))
                if ix and y not in [4,5]: return None
                return ("%s = %s(%s);" % (self.reg(y),fn,self.reg(y)),4)
            if z == 6:
                if y == 6:
                    return ("%sWRITE(ea,IMM());" % self.address(),10 + (5 if ix else 0))
                if ix and y not in [4,5]: return None
                return ("%s = IMM();" % self.reg(y),7)
            if z == 7:
                if ix: return None
                return ([ "RLCA();","RRCA();","RLA();","RRA();","DAA();","CPL();","SCF();","CCF();" ][y],4)
        if x == 1:
            if y == 6 and z == 6:
                return None if ix else ("HALT();",4)
            if y == 6:
                return ("%sWRITE(ea,%s);" % (self.address(),self.reg(z,True)),7 + (8 if ix else 0))
            if z == 6:
                return ("%s%s = READ(ea);" % (self.address(),self.reg(y,True)),7 + (8 if ix else 0))
            if ix and y not in [4,5] and z not in [4,5]: return None
            return ("%s = %s;" % (self.reg(y),self.reg(z)),4)
        if x == 2:
            if z == 6:
                return ("%s%s(READ(ea));" % (self.address(),ALU[y]),7 + (8 if ix else 0))
            if ix and z not in [4,5]: return None
            return ("%s(%s);" % (ALU[y],self.reg(z)),4)
        # x == 3
        if z == 0:
            return None if ix else ("if (%s) { ea = POP();JUMP(ea);WZ = ea;cycles += 2; }" % CC[y],5)
        if z == 1:
            if q == 0:
                if ix and p != 2: return None
                if p == 3: return None if ix else ("POPAF();",10)
                return ("%s = POP();" % self.rp2(p),10)
            if p == 0: return None if ix else ("ea = POP();JUMP(ea);WZ = ea;",10)
            if p == 1: return None if ix else ("EXX();",4)
            if p == 2: return ("JUMP(%s);" % self.hl(),4)
            return ("SP = %s;" % self.hl(),6)
        if z == 2:
            return None if ix else ("ea = IMM16();WZ = ea;if (%s) JUMP(ea);" % CC[y],10)
        if z == 3:
            if y == 4:
                return ("{ uint16_t v = READ16(SP);WRITE16(SP,%s);%s = v;WZ = v; }" % (self.hl(),self.hl()),19)
            if ix: return None
            return [ ("ea = IMM16();JUMP(ea);WZ = ea;",10),
                     None,
                     ("{ uint8_t n = IMM();AT(2);OUTPORT((A << 8) | n,A);WZ = ((n + 1) & 0xFF) | (A << 8); }",11),
                     ("{ uint8_t n = IMM();WZ = ((A << 8) | n) + 1;AT(2);A = INPORT((A << 8) | n); }",11),
                     None,
                     ("{ uint16_t t = DE;DE = HL;HL = t; }",4),
                     ("z80.iff1 = z80.iff2 = false;",4),
                     ("EI();",4) ][y]
        if z == 4:
            return None if ix else ("ea = IMM16();WZ = ea;if (%s) { PUSH(PC);JUMP(ea);cycles += 2; }" % CC[y],10)
        if z == 5:
            if q == 0:
                if ix and p != 2: return None
                return ("PUSH(%s);" % self.rp2(p),11)
            if p == 0: return None if ix else ("ea = IMM16();PUSH(PC);JUMP(ea);WZ = ea;",17)
            return None                                                             # Prefixes, done elsewhere
        if z == 6:
            return None if ix else ("%s(IMM());" % ALU[y],7)
        return None if ix else ("PUSH(PC);JUMP(0x%02X);WZ = 0x%02X;" % (y * 8,y * 8),11)

    def cb(self,op):
        """CB prefixed (on r, or (HL)), the address in ea for (HL)."""
        x,y,z = op >> 6,(op >> 3) & 7,op & 7
        if z == 6:
            if x == 0: return ("WRITE(ea,%s(READ(ea)));" % ROT[y],15)
            if x == 1: return ("BITMEM(%d,READ(ea));" % y,12)
            if x == 2: return ("WRITE(ea,READ(ea) & 0x%02X);" % (0xFF ^ (1 << y)),15)
            return ("WRITE(ea,READ(ea) | 0x%02X);" % (1 << y),15)
        r = self.reg(z,True)
        if x == 0: return ("%s = %s(%s);" % (r,ROT[y],r),8)
        if x == 1: return ("BIT(%d,%s);" % (y,r),8)
        if x == 2: return ("%s &= 0x%02X;" % (r,0xFF ^ (1 << y)),8)
        return ("%s |= 0x%02X;" % (r,1 << y),8)

    def indexcb(self,op):
        """DD CB d op / FD CB d op : on (XY+d) in ea, copied to r too (unless it is (HL))."""
        x,y,z = op >> 6,(op >> 3) & 7,op & 7
        if x == 1: return ("BITMEM(%d,READ(ea));" % y,20)
        if x == 0: v = "%s(READ(ea))" % ROT[y]
        if x == 2: v = "READ(ea) & 0x%02X" % (0xFF ^ (1 << y))
        if x == 3: v = "READ(ea) | 0x%02X" % (1 << y)
        if z == 6: return ("WRITE(ea,%s);" % v,23)
        r = self.reg(z,True)
        return ("%s = %s;WRITE(ea,%s);" % (r,v,r),23)

    def ed(self,op):
        x,y,z = op >> 6,(op >> 3) & 7,op & 7
        p,q = y >> 1,y & 1
        if x == 1:
            if z == 0:
                if y == 6: return ("AT(3);INC_FLAGS(INPORT(BC));WZ = BC + 1;",12)
                return ("AT(3);%s = INC_FLAGS(INPORT(BC));WZ = BC + 1;" % self.reg(y),12)
            if z == 1:
                if y == 6: return ("AT(3);OUTPORT(BC,0);WZ = BC + 1;",12)
                return ("AT(3);OUTPORT(BC,%s);WZ = BC + 1;" % self.reg(y),12)
            if z == 2:
                return ("HL = %s(HL,%s);" % ("SBC16" if q == 0 else "ADC16",self.rp(p)),15)
            if z == 3:
                if q == 0: return ("ea = IMM16();WRITE16(ea,%s);WZ = ea + 1;" % self.rp(p),20)
                return ("ea = IMM16();%s = READ16(ea);WZ = ea + 1;" % self.rp(p),20)
            if z == 4: return ("NEG();",8)
            if z == 5: return ("RETI();" if y == 1 else "RETN(%s);" % ("true" if y == 0 else "false"),14)
            if z == 6: return ("IM(%d);" % [0,0,1,2,0,0,1,2][y],8)
            return [ ("z80.i = A;",9),("s->r = A;z80.r7 = A & 0x80;",9),
                     ("A = z80.i;LDAIR();",9),("A = (s->r & 0x7F) | z80.r7;LDAIR();",9),
                     ("RRD();",18),("RLD();",18),("",8),("",8) ][y]
        if x == 2 and z <= 3 and y >= 4:
            name = [ [ "LDI","CPI","INI","OUTI" ],[ "LDD","CPD","IND","OUTD" ],
                     [ "LDIR","CPIR","INIR","OTIR" ],[ "LDDR","CPDR","INDR","OTDR" ] ][y-4][z]
            return ("cycles += %s();" % name,16)
        return None

def write(fileName,title,cases,opcodes,form = "case 0x%02X: %s cycles += %d;break;\n"):
    """Write a file of cases, whose opcodes take a number of bytes."""
    with open(fileName,"w") as h:
        h.write("//\n//      %s : made by scripts/z80gen.py, do not edit.\n//\n" % title)
        for op,code in cases:
            if code is not None:
                h.write(form % (op,code[0],microseconds(code[0],code[1],opcodes)))

out = sys.argv[1] if len(sys.argv) > 1 else "."
plain,index = Generator(False),Generator(True)
write(os.path.join(out,"z80_main.h"),"Unprefixed instructions",[ (op,plain.main(op)) for op in range(256) ],1,
      "OP(0x%02X) %s cycles += %d;NEXT;\n")
with open(os.path.join(out,"z80_labels.h"),"w") as h:
    h.write("//\n//      Where each unprefixed instruction is : made by scripts/z80gen.py, do not edit.\n//\n")
    for op in range(0,256,8):
        h.write(",".join("&&op_0x%02X" % n for n in range(op,op + 8)) + ("," if op < 248 else "") + "\n")
write(os.path.join(out,"z80_index.h"),"DD/FD prefixed instructions (the prefix included)",
      [ (op,(lambda c: None if c is None else (c[0],c[1] + 4))(index.main(op))) for op in range(256) ],2)
write(os.path.join(out,"z80_cb.h"),"CB prefixed instructions",[ (op,plain.cb(op)) for op in range(256) ],2)
write(os.path.join(out,"z80_indexcb.h"),"DD CB / FD CB prefixed instructions",[ (op,plain.indexcb(op)) for op in range(256) ],4)
write(os.path.join(out,"z80_ed.h"),"ED prefixed instructions",[ (op,plain.ed(op)) for op in range(256) ],2)

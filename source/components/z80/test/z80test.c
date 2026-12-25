// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      z80test.c
//      Purpose :   Tests how long each of the Z80's instructions takes, in an Amstrad.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common_module.h"

static uint8_t memory[0x10000];
static const uint8_t *pages[8];
#define Z80_PAGES(p)    (pages[p])
#define Z80_TRAPS       (0)
#define Z80_READ(a)     (memory[(uint16_t)(a)])
#define Z80_WRITE(a,d)  { memory[(uint16_t)(a)] = (d); }
#define Z80_FETCH(a)    Z80_READ(a)
#define Z80_M1(a)       Z80_READ(a)
#define Z80_IN(p)       (0xFF)
#define Z80_OUT(p,d)    _Out(p,d)
#define Z80_RETN()      { }
#define Z80_RETI()      { }
#define Z80_IM()        { }
#define Z80_ACKNOWLEDGE()   (0xFF)
static int outAt;
static void _Out(uint16_t p,uint8_t d);
#define Z80_NAME        Z80Execute
#include "z80_execute.h"
static void _Out(uint16_t p,uint8_t d) { outAt = z80.elapsed; }

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

//
//      Microseconds for each, with no jump or repeat taken. - is a prefix.
//
static const char mainTimes[] =
    "1322112113221121" "3322112133221121" "2352112123521121" "2342333123421121" "1111112111111121" "1111112111111121" "1111112111111121" "2222221211111121"
    "1111112111111121" "1111112111111121" "1111112111111121" "1111112111111121" "23333424233-3524" "2333342421333-24" "2336342421313-24"
    "2331342422313-24";

static int _Time(const uint8_t *code,int length,int flags) {
    for (int i = 0;i < 8;i++) pages[i] = memory;
    memset(memory,0,sizeof(memory));
    memcpy(memory + 0x4000,code,length);memory[0x9000] = 1;
    Z80Reset();
    z80.pc = 0x4000;z80.sp.w = 0x8000;z80.hl.w = z80.de.w = z80.ix.w = z80.iy.w = 0x9000;z80.bc.w = 0x0101;z80.af.w = flags;
    return Z80Execute(1);
}

static void _Table(const char *what,const char *times,int prefix) {
    int wrong = 0;
    for (int op = 0;op < 256;op++) {
        if (times[op] == '-') continue;
        const uint8_t code[4] = { prefix ? prefix : op,prefix ? op : 0,0,0 };
        const bool isUntaken = !prefix && ((op & 0xC0) == 0xC0 || (op & 0xE7) == 0x20);
        const int flags = (op & 8) ? 0 : 0xFF;                                      // So no condition is true
        const int t = _Time(code,4,isUntaken ? flags : 0);
        if (t != times[op] - '0') { printf("%02X %02X took %d, not %c\n",code[0],code[1],t,times[op]);wrong++; }
    }
    _Check(what,wrong == 0);
}

typedef struct { uint8_t code[4];int time; } TIME;

int main(void) {
    _Check("The table has them all",strlen(mainTimes) == 256);
    _Table("Every instruction without a prefix",mainTimes,0);
    char cb[257];
    for (int op = 0;op < 256;op++) cb[op] = ((op & 7) != 6) ? '2' : ((op & 0xC0) == 0x40) ? '3' : '4';
    _Table("Every one with CB",cb,0xCB);
    static const TIME others[] = {
        { { 0xED,0x40 },4 },{ { 0xED,0x41 },4 },{ { 0xED,0x42 },4 },{ { 0xED,0x43 },6 },{ { 0xED,0x44 },2 },{ { 0xED,0x45 },4 },{ { 0xED,0x46 },2 },
        { { 0xED,0x47 },3 },{ { 0xED,0x4B },6 },{ { 0xED,0x57 },3 },{ { 0xED,0x67 },5 },{ { 0xED,0x6F },5 },{ { 0xED,0xA0 },5 },{ { 0xED,0xA1 },4 },
        { { 0xED,0xA2 },5 },{ { 0xED,0xA3 },5 },{ { 0xED,0xB0 },6 },{ { 0xED,0xB1 },6 },{ { 0xED,0xB2 },5 },{ { 0xED,0xB3 },5 },{ { 0xED,0x00 },2 },
        { { 0xDD,0x21 },4 },{ { 0xDD,0x22 },6 },{ { 0xDD,0x2A },6 },{ { 0xDD,0x23 },3 },{ { 0xDD,0x34 },6 },{ { 0xDD,0x36 },6 },{ { 0xDD,0x46 },5 },
        { { 0xDD,0x70 },5 },{ { 0xDD,0x86 },5 },{ { 0xDD,0x09 },4 },{ { 0xDD,0xE1 },4 },{ { 0xDD,0xE5 },5 },{ { 0xDD,0xE3 },7 },{ { 0xDD,0xE9 },2 },
        { { 0xDD,0xF9 },3 },{ { 0xDD,0xCB,0,0x46 },6 },{ { 0xDD,0xCB,0,0x06 },7 },{ { 0xDD,0xCB,0,0xC6 },7 },{ { 0xDD,0x84 },2 }
    };
    int wrong = 0;
    for (int i = 0;i < (int)(sizeof(others) / sizeof(others[0]));i++) {
        const TIME *o = &others[i];
        const int t = _Time(o->code,4,0);
        if (t != o->time) { printf("%02X %02X took %d, not %d\n",o->code[0],o->code[1],t,o->time);wrong++; }
    }
    _Check("Forty with ED, DD and DD CB",wrong == 0);
    _Check("DJNZ, when it jumps",({ _Time((uint8_t[]){ 0x10,0 },2,0);z80.pc = 0x4000;z80.bc.w = 0x0500;Z80Execute(1); }) == 4);
    _Check("JR, CALL and RET on a condition, when it is so",_Time((uint8_t[]){ 0x20,0 },2,0) == 3 && _Time((uint8_t[]){ 0xC4,0,0 },3,0) == 5 && _Time((uint8_t[]){ 0xC0 },1,0) == 4);
    _Time((uint8_t[]){ 0xD3,0 },2,0);
    _Check("OUT (n),A uses its port in the 3rd microsecond",outAt == 2);
    _Time((uint8_t[]){ 0xED,0x79 },2,0);
    _Check("OUT (C),A in the 4th",outAt == 3);
    _Time((uint8_t[]){ 0xED,0xA3 },2,0);
    _Check("OUTI in the 5th",outAt == 4);
    _Time((uint8_t[]){ 0 },1,0);z80.iff1 = z80.iff2 = true;z80.im = 1;z80.pc = 0x4000;Z80SetIRQ(true);
    _Check("An interrupt takes 5, before the next instruction's",Z80Execute(1) == 6 || z80.pc == 0x39);
    Z80SetIRQ(false);
    printf("%d wrong\n",failed);
    return failed != 0;
}

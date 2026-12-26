// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_memory.c
//      Purpose :   Memory : RAM, ROMs, and which is where ; and the Z80 that uses it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      What is written always goes to RAM, whatever ROM is read there. On a Plus the ROMs are parts of a cartridge.
//
#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "cpc_machine.h"
#include "cpc_asic.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define HALF            (0x2000)
#define BANK            (0x4000)
#define NO_LOWER        (0x04)
#define NO_UPPER        (0x08)

CPCMEMORY cpcMemory;
const uint8_t *cpcRead[8];
uint8_t *cpcWrite[8];

bool MEMInitialise(void) {
    #ifdef RUNTIME
    cpcMemory.ram = calloc(1,CPC_RAM);
    #else
    cpcMemory.ram = heap_caps_calloc(1,CPC_RAM,MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
    if (cpcMemory.ram == NULL) cpcMemory.ram = heap_caps_calloc(1,CPC_RAM,MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    #endif
    return cpcMemory.ram != NULL;
}

static void _Read(int bank,const uint8_t *from) {
    for (int half = bank * 2;half < bank * 2 + 2;half++) cpcRead[half] = (const uint8_t *)((uintptr_t)from - bank * BANK);
}

void KEEPINRAM(MEMMap)(void) {
    static const uint8_t banks[8][4] = { { 0,1,2,3 },{ 0,1,2,7 },{ 4,5,6,7 },{ 0,3,2,7 },{ 0,4,2,3 },{ 0,5,2,3 },{ 0,6,2,3 },{ 0,7,2,3 } };
    for (int i = 0;i < 4;i++) {
        uint8_t *ram = cpcMemory.ram + banks[cpcMemory.banks][i] * BANK;
        _Read(i,ram);
        for (int half = i * 2;half < i * 2 + 2;half++) cpcWrite[half] = (uint8_t *)((uintptr_t)ram - i * BANK);
    }
    const int where = CPCIsPlus() ? (asic.rmr2 >> 3) & 3 : 0;                       // A Plus's lower ROM can be elsewhere.
    if (!(cpcMemory.roms & NO_LOWER)) _Read((where == 3) ? 0 : where,CPCLowerROM());
    if (!(cpcMemory.roms & NO_UPPER)) _Read(3,CPCUpperROM(cpcMemory.upper));
    if (CPCIsPlus() && asic.isPaged) { _Read(1,asic.page);cpcWrite[2] = cpcWrite[3] = NULL; }
}

void MEMReset(void) {
    memset(cpcMemory.ram,0,CPC_RAM);
    cpcMemory.roms = cpcMemory.banks = cpcMemory.upper = 0;
    MEMMap();
}

uint8_t MEMPeek(uint16_t a) { return cpcRead[a >> 13][a]; }
void MEMPoke(uint16_t a,uint8_t d) { if (cpcWrite[a >> 13] != NULL) cpcWrite[a >> 13][a] = d; else ASICWrite(a,d); }

// *******************************************************************************************
//
//                                          The Z80
//
// *******************************************************************************************

#define WRITE_AT        (2)                                                         // Microseconds into an instruction, about, that it writes

static __attribute__((noinline)) void KEEPINRAM(_WriteASIC)(uint16_t a,uint8_t d,int at) { z80.elapsed = at + WRITE_AT;ASICWrite(a,d); }

#define Z80_PAGES(p)    (cpcRead[p])
#define Z80_TRAPS       (0)
#define Z80_READ(a)     ({ const uint16_t _a = (a);cpcRead[_a >> 13][_a]; })
#define Z80_WRITE(a,d)  ({ const uint16_t _a = (a);const uint8_t _d = (d);uint8_t *_p = cpcWrite[_a >> 13]; \
                           if (__builtin_expect(_p == NULL,0)) _WriteASIC(_a,_d,NOW); else _p[_a] = _d; })
#define Z80_FETCH(a)    Z80_READ(a)
#define Z80_M1(a)       Z80_READ(a)
#define Z80_IN(p)       CPCIn(p)
#define Z80_OUT(p,d)    CPCOut(p,d)
#define Z80_RETN()      { }
#define Z80_RETI()      { }
#define Z80_IM()        { }
#define Z80_ACKNOWLEDGE()   CPCAcknowledge()
#ifdef CPU_DEBUGGER
#define Z80_NAME        KEEPINRAM(Z80ExecuteInstructions)
#else
#define Z80_NAME        KEEPINRAM(Z80Execute)
#endif
#include "z80_execute.h"

#ifdef CPU_DEBUGGER
int KEEPINRAM(Z80Execute)(int cycles) { return DBGExecute(cycles); }
#endif

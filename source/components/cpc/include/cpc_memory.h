// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_memory.h
//      Purpose :   Memory : RAM, ROMs, and which is where.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "z80_module.h"

#define CPC_RAM         (0x20000)                                                   // 128K. Some models only have the first half

typedef struct {
    uint8_t *ram;
    uint8_t roms;                                                                   // The gate array's : bit 2 no lower ROM, bit 3 no upper
    uint8_t banks;                                                                  // Which RAM, 0 to 7
    uint8_t upper;                                                                  // Which upper ROM
} CPCMEMORY;
extern CPCMEMORY cpcMemory;

extern const uint8_t *cpcRead[8];                                                   // Each 8K, less its address
extern uint8_t *cpcWrite[8];                                                        // NULL : the ASIC's registers

bool MEMInitialise(void);
void MEMReset(void);
void MEMMap(void);                                                                  // Something above has changed, or the ASIC's paging
uint8_t MEMPeek(uint16_t a);                                                        // As the CPU sees it
void MEMPoke(uint16_t a,uint8_t d);

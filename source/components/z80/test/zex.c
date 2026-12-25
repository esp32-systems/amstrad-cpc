// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      zex.c
//      Purpose :   Runs one of ZEXDOC's tests of the Z80.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_module.h"

#define TABLE           (0x13A)                                                     // Where the list of tests is
#define START           (0x100)

static uint8_t memory[0x10000];
static const uint8_t *pages[8];
#define Z80_PAGES(p)    (pages[p])
#define Z80_TRAPS       (0)
#define Z80_READ(a)     (memory[(uint16_t)(a)])
#define Z80_WRITE(a,d)  { memory[(uint16_t)(a)] = (d); }
#define Z80_FETCH(a)    Z80_READ(a)
#define Z80_M1(a)       Z80_READ(a)
#define Z80_IN(p)       (0xFF)
#define Z80_OUT(p,d)    _BDOS()
#define Z80_RETN()      { }
#define Z80_RETI()      { }
#define Z80_IM()        { }
#define Z80_ACKNOWLEDGE()   (0xFF)
static char text[1024];
static int length = 0;
#include "z80_module.h"
static void _Add(char c) { if (length < (int)sizeof(text) - 1 && c >= ' ') text[length++] = c; }
static void _BDOS(void) {
    if (z80.bc.b.l == 2) _Add(z80.de.b.l);
    if (z80.bc.b.l == 9) for (uint16_t a = z80.de.w;memory[a] != '$';a++) _Add(memory[a]);
}
#define Z80_NAME        Z80Execute
#include "z80_execute.h"

int main(int argc,char *argv[]) {
    FILE *f = (argc < 3) ? NULL : fopen(argv[1],"rb");
    if (f == NULL) { printf("zex <file> <test>\n");return 1; }
    const int size = fread(memory + START,1,0xE000,f),n = atoi(argv[2]);
    fclose(f);
    if (size < 256) return 1;
    memmove(memory + TABLE,memory + TABLE + n * 2,2);                               // Only this one
    memory[TABLE + 2] = memory[TABLE + 3] = 0;
    static const uint8_t bdos[] = { 0xD3,0x00,0xC9 };                               // OUT (0),A : RET
    memcpy(memory + 5,bdos,sizeof(bdos));memory[0] = 0x76;
    for (int i = 0;i < 8;i++) pages[i] = memory;
    Z80Reset();
    z80.pc = START;z80.sp.w = 0xF000;
    while (!z80.halted) Z80Execute(100000000);
    text[length] = '\0';
    printf("%d %s\n",n,text);
    return 0;
}

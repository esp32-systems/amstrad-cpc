// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_machine.c
//      Purpose :   The Amstrad : its ports, the models, reset, and a frame.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      Time is in microseconds, as every instruction is a whole number of them. The CPU is run to the end of each horizontal sync, as
//      only then can there be an interrupt, or when a port is used that needs the picture to be drawn as far as that.
//
//      A port is chosen by a bit of the address's high byte being 0, so more than one can be used at once.
//
#include <string.h>
#include <stdio.h>
#include "common_module.h"
#include "cpc_machine.h"
#include "cpc_asic.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define BANK            (0x4000)
#define PORT_B          (0x1E | 0x40)                                               // An Amstrad, at 50Hz. No printer is ready
#define KEYS_REGISTER   (14)                                                        // Of the sound chip, whose port is the keyboard
#define AMSDOS          (7)

CPC cpc;
static ROMFILE roms[CPC_ROMS];
static int64_t now = 0;
static int nextModel = MODEL_6128;

typedef struct { const char *name;int8_t rom,other;bool hasDisk,is128K,isPlus; } MODEL;
static const MODEL models[MODELS] = {
    { "CPC 6128",ROM_6128,ROM_AMSDOS,true,true,false },{ "CPC 664",ROM_664,ROM_AMSDOS,true,false,false },{ "CPC 464",ROM_464,-1,true,false,false },
    { "6128 Plus",ROM_PLUS,-1,true,true,true },{ "464 Plus",ROM_PLUS,-1,false,false,true },{ "GX4000",ROM_PLUS,-1,false,false,true }
};
#define MODEL_NOW       (models[cpc.model])

int64_t CPCClock(void) { return now; }
bool KEEPINRAM(CPCIsPlus)(void) { return MODEL_NOW.isPlus; }
void KEEPINRAM(CPCCatchUp)(void) { PICRunTo(now + z80.elapsed); }

// *******************************************************************************************
//
//                                  Sound, and the keyboard
//
// *******************************************************************************************

void KEEPINRAM(CPCWriteSound)(int reg,uint8_t d) {
    if (reg > 13) { cpc.ay.reg[reg] = d;return; }
    AYWrite(&cpc.ay,reg,d);
    AUDWrite(reg,d,now + z80.elapsed);
}

//
//      The top two bits of the 8255's port C say what the sound chip is to do with its port A.
//
static void KEEPINRAM(_SoundChip)(void) {
    switch (cpc.portC >> 6) {
        case 2:     if (cpc.ayRegister < 16) CPCWriteSound(cpc.ayRegister,cpc.portA);break;
        case 3:     cpc.ayRegister = cpc.portA;break;
    }
}

static uint8_t _ReadSoundChip(void) {
    if ((cpc.portC >> 6) != 1 || cpc.ayRegister > 15) return 0xFF;
    if (cpc.ayRegister == KEYS_REGISTER && !(cpc.ay.reg[7] & 0x40)) return KEYRow(cpc.portC & 15);
    return cpc.ay.reg[cpc.ayRegister];
}

static uint8_t _ReadPIO(int reg) {
    switch (reg) {
        case 0:     return (cpc.ports & 0x10) ? _ReadSoundChip() : cpc.portA;
        case 1:     CPCCatchUp();return PORT_B | (TAPRead(now + z80.elapsed) ? 0x80 : 0) | (pic.vsync > 0 ? 1 : 0);
        case 2:     return cpc.portC;
        default:    return 0xFF;
    }
}

static void _WritePIO(int reg,uint8_t d) {
    switch (reg) {
        case 0:     cpc.portA = d;break;
        case 1:     return;
        case 2:     cpc.portC = d;break;
        case 3:
            if (d & 0x80) { cpc.ports = d;cpc.portA = cpc.portC = 0; }
            else if (d & 1) cpc.portC |= 1 << ((d >> 1) & 7);
            else cpc.portC &= ~(1 << ((d >> 1) & 7));
            break;
    }
    _SoundChip();
    TAPWrite((cpc.portC & 0x10) != 0,(cpc.portC & 0x20) != 0,now + z80.elapsed);
}

// *******************************************************************************************
//
//                                      The gate array
//
// *******************************************************************************************

//
//      Its 32 colours, some of them the same : red, green and blue, each off, half (6) or on (15).
//
static const uint16_t palette[32] = {
    0x666,0x666,0x0F6,0xFF6,0x006,0xF06,0x066,0xF66,0xF06,0xFF6,0xFF0,0xFFF,0xF00,0xF0F,0xF60,0xF6F,
    0x006,0x0F6,0x0F0,0x0FF,0x000,0x00F,0x060,0x06F,0x606,0x6F6,0x6F0,0x6FF,0x600,0x60F,0x660,0x66F
};
static int pen = 0;

static void KEEPINRAM(_SetColour)(uint8_t d) {
    const uint16_t c = palette[d & 31];
    CPCCatchUp();
    PICSetColour(pen,c);
    if (CPCIsPlus()) {                                                              // It can be read from the ASIC's too.
        asic.page[0x2400 + pen * 2] = ((c >> 4) & 0xF0) | (c & 15);
        asic.page[0x2401 + pen * 2] = (c >> 4) & 15;
    }
}

static void KEEPINRAM(_GateArray)(uint8_t d) {
    switch (d >> 6) {
        case 0:     pen = (d & 16) ? PIC_BORDER : d & 15;break;
        case 1:     _SetColour(d);break;
        case 2:
            if (CPCIsPlus() && asic.isUnlocked && (d & 0x20)) {
                asic.rmr2 = d & 31;asic.isPaged = ((d >> 3) & 3) == 3;
            } else {
                CPCCatchUp();
                PICSetMode(d & 3);
                if (d & 16) PICClearInterrupt(false);
                if (((d ^ cpcMemory.roms) & 12) == 0) { cpcMemory.roms = d;return; }
                cpcMemory.roms = d;
            }
            MEMMap();
            break;
        case 3:     if (MODEL_NOW.is128K) { cpcMemory.banks = d & 7;MEMMap(); }break;
    }
}

// *******************************************************************************************
//
//                                          Ports
//
// *******************************************************************************************

#define IS_DISK(p)      (((p) & 0x0480) == 0 && MODEL_NOW.hasDisk)

uint8_t KEEPINRAM(CPCIn)(uint16_t p) {
    uint8_t d = 0xFF;
    if (!(p & 0x4000) && (p & 0x0300) == 0x0300) d &= PICRead();
    if (!(p & 0x0800)) d &= _ReadPIO((p >> 8) & 3);
    if (IS_DISK(p) && (p & 0x0100)) d &= FDCRead(&cpc.fdc,p & 1,now + z80.elapsed);
    return d;
}

void KEEPINRAM(CPCOut)(uint16_t p,uint8_t d) {
    if ((p & 0xC000) == 0x4000) _GateArray(d);
    if (!(p & 0x4000) && !(p & 0x0200)) {
        CPCCatchUp();
        PICWrite((p >> 8) & 1,d);
        if (CPCIsPlus() && !(p & 0x0100)) ASICUnlock(d);
        z80.stop = true;                                                            // The next horizontal sync may have moved.
    }
    if (!(p & 0x2000) && d != cpcMemory.upper) { cpcMemory.upper = d;MEMMap(); }
    if (!(p & 0x0800)) _WritePIO((p >> 8) & 3,d);
    if (IS_DISK(p)) {
        if (!(p & 0x0100)) FDCSetMotor(&cpc.fdc,d & 1,now + z80.elapsed);
        else if (p & 1) FDCWrite(&cpc.fdc,d,now + z80.elapsed);
    }
}

/**
 * @brief      The CPU is taking an interrupt.
 *
 * @return     The vector. Only a Plus has one.
 */
uint8_t KEEPINRAM(CPCAcknowledge)(void) {
    const bool isRaster = pic.irq;
    const uint8_t vector = CPCIsPlus() ? ASICAcknowledge(isRaster) : 0xFF;
    if (isRaster) PICClearInterrupt(true); else Z80SetIRQ(CPCIsPlus() && ASICIsInterrupting());
    return vector;
}

// *******************************************************************************************
//
//                                          Running
//
// *******************************************************************************************

/**
 * @brief      Run a frame, which is from one vertical sync to the next.
 *
 * @param[in]  draw  Show it
 */
void KEEPINRAM(CPCRunFrame)(bool draw) {
    #ifdef CPU_DEBUGGER
    DBGNewFrame();
    #endif
    KEYUpdate();DSKUpdate();TAPUpdate();
    PICStartFrame(draw);
    while (!PICIsFrameDone()) {
        z80.elapsed = 0;
        const int done = Z80Execute(PICNext());
        now += done;z80.elapsed = 0;
        PICRunTo(now);
        CPCGetStatistics()->cycles += done;
    }
    AUDAdvance(now);VIDFrame();
}

// *******************************************************************************************
//
//                                         The models
//
// *******************************************************************************************

void CPCSetModel(int model) { nextModel = model; }
int CPCGetModel(void) { return nextModel; }
const char *CPCModelName(int model) { return models[model].name; }

const char *CPCMissingROMs(int model) {
    static char names[64];
    const int needs[2] = { models[model].rom,models[model].other };
    names[0] = '\0';
    if (models[model].isPlus && CRTBank(0) != NULL) return names;                    // Any cartridge will do.
    for (int i = 0;i < 2;i++) {
        if (needs[i] < 0) continue;
        const bool wasMissing = roms[needs[i]].data == NULL;
        if (ROMTryAgain("amstrad-cpc",&roms[needs[i]])) {
            if (wasMissing && needs[i] == ROM_PLUS) CRTSetUsual(roms[ROM_PLUS].data,roms[ROM_PLUS].size);
            continue;
        }
        const int n = strlen(names);
        snprintf(names + n,sizeof(names) - n,"%s%s",n ? ", " : "",roms[needs[i]].name);
    }
    return names;
}

const uint8_t *KEEPINRAM(CPCLowerROM)(void) {
    return MODEL_NOW.isPlus ? CRTBank(asic.rmr2 & 7) : roms[MODEL_NOW.rom].data;
}

/**
 * @brief      The upper ROM of a number : BASIC, unless there is one there. A Plus's can be any part of its cartridge.
 */
const uint8_t *KEEPINRAM(CPCUpperROM)(int n) {
    if (MODEL_NOW.isPlus) return CRTBank((n & 128) ? n & 31 : (n == AMSDOS) ? 3 : 1);
    if (n == AMSDOS && MODEL_NOW.hasDisk && roms[ROM_AMSDOS].data != NULL) return roms[ROM_AMSDOS].data;
    return roms[MODEL_NOW.rom].data + BANK;
}

void CPCReset(void) {
    cpc.model = nextModel;
    ASICReset();
    MEMReset();
    PICReset(now,MODEL_NOW.isPlus);
    pen = 0;
    cpc.portA = cpc.portC = 0;cpc.ports = 0x9B;cpc.ayRegister = 0;
    AYReset(&cpc.ay);AUDReset(now);
    DSKReset();TAPReset();
    Z80Reset();
    VIDRedraw();
}

void CPCSetROMs(const ROMFILE *files) {
    memcpy(roms,files,sizeof(roms));
    if (roms[ROM_PLUS].data != NULL) CRTSetUsual(roms[ROM_PLUS].data,roms[ROM_PLUS].size);
}

#ifdef CPU_DEBUGGER
static void _DebugInfo(int line,char *buffer) {
    if (line == 0) sprintf(buffer,"ROM\t%02X\tBK\t%d",cpcMemory.roms & 0x1F,cpcMemory.banks);
    if (line == 1) sprintf(buffer,"UP\t%02X",cpcMemory.upper);
}
static uint8_t _DebugPage(int page,uint16_t offset) { return cpcMemory.ram[(page * BANK + offset) & (CPC_RAM - 1)]; }
#endif

bool CPCHasTape(void) { return cpc.model != MODEL_GX4000; }
bool CPCHasDisk(void) { return MODEL_NOW.hasDisk && (MODEL_NOW.isPlus || roms[ROM_AMSDOS].data != NULL); }

bool CPCInitialise(void) {
    #ifdef CPU_DEBUGGER
    DBGSetMachine(MEMPeek,_DebugInfo,CPCReset);
    DBGSetPages(_DebugPage,CPC_RAM / BANK,0);
    #endif
    return MEMInitialise() && PICInitialise() && ASICInitialise() && VIDInitialise();
}

// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_machine.h
//      Purpose :   The Amstrad : its chips, clock, and running it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "cpc_memory.h"
#include "cpc_picture.h"
#include "ay8912_module.h"
#include "upd765_module.h"
#include "roms_module.h"

#define CPC_CLOCK       (1000000)                                                   // Everything is in microseconds.
#define CPC_FRAME       (312 * 64)                                                  // Usually
#define CPC_MAX_SPEED   (16)
#define CPC_DRIVES      (2)

typedef enum { MODEL_6128,MODEL_664,MODEL_464,MODEL_6128PLUS,MODEL_464PLUS,MODEL_GX4000,MODELS } CPCMODEL;
typedef enum { ROM_6128,ROM_664,ROM_464,ROM_AMSDOS,ROM_PLUS,CPC_ROMS } CPCROM;      // In the order that CPCSetROMs() has them

typedef struct {
    int model;                                                                      // What it is now. CPCGetModel() is what it will be
    AY8912 ay;                                                                      // Its registers. The sound is made elsewhere
    int ayRegister;
    uint8_t portA,portC,ports;                                                      // The 8255 : what was written, and which way each goes
    UPD765 fdc;
} CPC;
extern CPC cpc;

typedef struct { uint64_t cycles,busy;uint32_t frames,drawn; } CPCSTATISTICS;

bool CPCInitialise(void);
void CPCSetROMs(const ROMFILE *roms);
void CPCSetModel(int model);                                                        // From the next reset
int CPCGetModel(void);
const char *CPCModelName(int model);
const char *CPCMissingROMs(int model);                                              // The files that it can't start without, or ""
bool CPCIsPlus(void);
bool CPCHasTape(void);
bool CPCHasDisk(void);
void CPCReset(void);                                                                // Turn it off, and on
void CPCRunFrame(bool draw);
int64_t CPCClock(void);
void CPCCatchUp(void);                                                              // Draw as far as the CPU has got
void CPCWriteSound(int reg,uint8_t d);
//      For cpc_memory.c
uint8_t CPCIn(uint16_t port);
void CPCOut(uint16_t port,uint8_t d);
uint8_t CPCAcknowledge(void);
const uint8_t *CPCLowerROM(void);
const uint8_t *CPCUpperROM(int n);
//      cpc_cartridge.c
bool CRTInsert(const char *name);                                                   // .cpr on the storage, or "" for none. From the next reset
bool CRTInsertData(const char *name,const uint8_t *data,int size);                  // Or one that has been read
const char *CRTWhere(void);
void CRTSetUsual(const uint8_t *data,int size);                                     // The one with the firmware, which is used without another
const uint8_t *CRTBank(int n);                                                      // 16K
//      cpc_run.c
bool CPCUpdate(void);                                                               // Run a frame, if it is time for one
void CPCSetSpeed(int times);                                                        // 0 is flat out
int CPCGetSpeed(void);
void CPCPause(bool on);
bool CPCIsPaused(void);
void CPCRunFrames(uint32_t frames);                                                 // then pause
uint32_t CPCFramesLeft(void);
void CPCDrawNextFrame(void);                                                        // All of it, whatever else is going on
CPCSTATISTICS *CPCGetStatistics(void);
//      cpc_video.c
bool VIDInitialise(void);
bool VIDReady(void);
void VIDFlush(void);
void VIDFrame(void);                                                                // One has ended
void VIDRedraw(void);
void VIDLine(const CPCLINE *l);
//      cpc_sound.c
bool AUDInitialise(int sampleRate);
void AUDWrite(int reg,uint8_t d,int64_t now);
void AUDReset(int64_t now);
void AUDAdvance(int64_t now);
void AUDFill(int16_t *stereo,int frames);
void AUDSetTap(void (*tap)(int16_t sample));
//      cpc_keyboard.c
void KEYUpdate(void);                                                               // Once a frame
void KEYType(const char *text);
bool KEYIsTyping(void);
uint8_t KEYRow(int row);                                                            // A bit is 0 for each key that is down
void KEYSetStick(int n,int bits);                                                   // 1 up, 2 down, 4 left, 8 right, 16 fire, 32 the other
void KEYHoldStick(int n,int bits);                                                  // as well as the real one
//      cpc_disk.c
bool DSKInsert(int drive,const char *name);                                         // .dsk on the storage, or "" for none
bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size);        // Or one that has been read. It is saved there, if it is written to
bool DSKCreate(const char *name);                                                   // Make an empty one's file
const char *DSKWhere(int drive);
void DSKReset(void);
void DSKUpdate(void);                                                               // Save what was written, when it is quiet. Call it each frame
const char *DSKCommand(void);                                                       // What to type to start what is in drive A
//      cpc_tape.c
bool TAPInsert(const char *name);                                                   // .cdt or .tzx on the storage, or "" for none
bool TAPInsertData(const char *name,const uint8_t *data,int size);                  // Or one that has been read
bool TAPCreate(const char *name);                                                   // Make an empty one's file
const char *TAPWhere(void);
int TAPPercent(void);                                                               // How far through it is
void TAPRewind(void);
bool TAPIsTurning(void);                                                            // The motor is on, and it is not at its end
bool TAPIsFast(void);                                                               // The CPC is run flat out while it turns
void TAPSetFast(bool on);
bool TAPRead(int64_t now);                                                          // What the CPC hears
void TAPWrite(bool motor,bool sent,int64_t now);
void TAPReset(void);
void TAPUpdate(void);                                                               // Save what was recorded. Call it each frame

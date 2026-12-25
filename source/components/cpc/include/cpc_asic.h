// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_asic.h
//      Purpose :   The Plus's ASIC : sprites, 4096 colours, scrolling, a split screen, and sound by DMA.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define ASIC_SPRITES    (16)
#define ASIC_CHANNELS   (3)

typedef struct {
    uint8_t *page;                                                                  // What is read at $4000 to $7FFF : 16K
    bool isUnlocked,isPaged;                                                        // Its registers can be put in memory, and are
    int unlockAt;
    uint8_t rmr2;
    uint8_t rasterLine,splitLine;                                                   // 0 for neither
    uint16_t splitStart;
    int scrollX,scrollY;
    bool isLeftHidden;                                                              // The first character is border
    int pictureX;                                                                   // Where the picture starts, in this line
    uint8_t vector,status;                                                          // Of interrupts
    struct { uint16_t address,loop;uint8_t prescale;int repeat,pause,prescaleLeft; } dma[ASIC_CHANNELS];
} ASIC;
extern ASIC asic;

bool ASICInitialise(void);
void ASICReset(void);
void ASICWrite(uint16_t a,uint8_t d);                                               // Its registers, at $4000 to $7FFF
void ASICUnlock(uint8_t d);                                                         // Everything that is written to the 6845's select port
uint8_t ASICLine(void);                                                             // Of the picture, as the interrupt and split count them
void ASICSprites(uint8_t *pixels,int from,int to);                                  // Draw them in this line, between these pixels
void ASICRunSound(void);                                                            // Once a line
bool ASICIsInterrupting(void);
uint8_t ASICAcknowledge(bool isRaster);                                             // The vector

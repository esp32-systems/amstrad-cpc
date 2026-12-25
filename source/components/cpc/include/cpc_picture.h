// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_picture.h
//      Purpose :   The picture : the 6845, and the gate array that draws with it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define PIC_PIXELS      (768)                                                       // Of mode 2, across what is shown
#define PIC_LINES       (288)
#define PIC_COLOURS     (128)                                                       // In a line : the pens, border and sprites, then a new one for each change
#define PIC_BORDER      (16)                                                        // The pen that is the border

typedef struct {
    uint16_t line,count;                                                            // count : colours used
    uint16_t colours[PIC_COLOURS];                                                  // 12 bits : red, green, blue
    uint8_t pixels[PIC_PIXELS];
} CPCLINE;

typedef struct {
    uint8_t r[18],selected;                                                         // The 6845
    int hcc,vcc,vlc,adjust;                                                         // Where it is : character, row, line of the row, and how many extra lines
    int hsync,vsync;                                                                // How much is left, 0 for none
    bool isAdjusting,isAcross,isDown,isSynced;                                      // In the extra lines ; in the picture, each way ; this row's vertical sync has been
    uint16_t ma,nextMA;                                                             // This row's first character, and the next's
    uint8_t mode,nextMode;                                                          // The gate array. It changes at the next horizontal sync
    int count,delay;                                                                // Lines since the last interrupt, and until vertical sync matters to it
    bool irq;
} PICTURE;
extern PICTURE pic;

bool PICInitialise(void);
void PICReset(int64_t now,bool isPlus);
void PICRunTo(int64_t t);                                                           // Draw as far as this time
int PICNext(void);                                                                  // Microseconds to the end of the next horizontal sync, when it may interrupt
void PICWrite(int reg,uint8_t d);                                                   // The 6845 : 0 selects, 1 is the data. PICRunTo() first, for all of these
uint8_t PICRead(void);
void PICSetColour(int pen,uint16_t colour);
uint16_t PICGetColour(int pen);
void PICSetMode(int mode);                                                          // From the next line
void PICClearInterrupt(bool isTaken);                                               // Taken by the CPU, or else cleared
void PICStartFrame(bool draw);
bool PICIsFrameDone(void);

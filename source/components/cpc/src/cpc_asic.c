// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_asic.c
//      Purpose :   The Plus's ASIC : sprites, 4096 colours, scrolling, a split screen, and sound by DMA.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      Its registers can be put in memory at $4000, after a sequence of 17 bytes is written to the 6845 :
//
//          4000    16 sprites of 16 x 16, a byte for each pixel
//          6000    8 bytes for each sprite : X, Y, and how big (0 is off)
//          6400    32 colours : the pens, border, and 15 for the sprites
//          6800    Line to interrupt at, line to split at, the split's address, scrolling, the interrupts' vector
//          6C00    Three lists of sound instructions, and which are going
//
#include <string.h>
#include <stdlib.h>
#include "common_module.h"
#include "cpc_machine.h"
#include "cpc_asic.h"

#define PAGE            (0x4000)
#define SPRITES         (0x0000)                                                    // In the page
#define ATTRIBUTES      (0x2000)
#define PALETTE         (0x2400)
#define REGISTERS       (0x2800)
#define DMA             (0x2C00)
#define STATUS          (0x2C0F)
#define STATUS_RASTER   (0x80)
#define STATUS_DMA      (0x40)                                                      // Channel 0's interrupt. 1's is half that

ASIC asic;

bool ASICInitialise(void) { asic.page = calloc(1,PAGE);return asic.page != NULL; }

void ASICReset(void) {
    uint8_t *page = asic.page;
    memset(page,0,PAGE);
    memset(&asic,0,sizeof(asic));
    asic.page = page;asic.vector = 1;
}

void ASICUnlock(uint8_t d) {
    static const uint8_t key[17] = { 0x00,0x00,0xFF,0x77,0xB3,0x51,0xA8,0xD4,0x62,0x39,0x9C,0x46,0x2B,0x15,0x8A,0xCD,0xEE };
    if (asic.unlockAt == 0) { if (d != 0) asic.unlockAt = 1;return; }
    if (asic.unlockAt == 1) { if (d == 0) asic.unlockAt = 2;return; }
    if (asic.unlockAt == 15) { asic.isUnlocked = d == key[15];asic.unlockAt = asic.isUnlocked ? 16 : 0;return; }
    if (d == key[asic.unlockAt]) { if (++asic.unlockAt > 16) asic.unlockAt = 0; }
    else asic.unlockAt = (d == 0) ? 2 : 1;
}

uint8_t KEEPINRAM(ASICLine)(void) { return (pic.vcc << 3) | (pic.vlc & 7); }

// *******************************************************************************************
//
//                                         Registers
//
// *******************************************************************************************

static void _Colour(int n) {
    const uint8_t *p = asic.page + PALETTE + n * 2;
    PICSetColour(n,((p[0] & 0xF0) << 4) | ((p[1] & 15) << 4) | (p[0] & 15));
}

static void _Register(int reg,uint8_t d) {
    switch (reg) {
        case 0:     asic.rasterLine = d;break;
        case 1:     asic.splitLine = d;break;
        case 2:     asic.splitStart = (asic.splitStart & 0xFF) | ((d & 0x3F) << 8);break;
        case 3:     asic.splitStart = (asic.splitStart & 0xFF00) | d;break;
        case 4:     asic.scrollX = d & 15;asic.scrollY = (d >> 4) & 7;asic.isLeftHidden = d & 0x80;break;
        case 5:     asic.vector = d;break;
    }
}

static void _Status(uint8_t d) {
    asic.status = (asic.status & ~(d & 0x70) & 0xF0) | (d & 7);
    asic.page[STATUS] = asic.status;
    Z80SetIRQ(pic.irq || ASICIsInterrupting());
}

void KEEPINRAM(ASICWrite)(uint16_t address,uint8_t d) {
    const int a = address & (PAGE - 1);
    if (a < 0x1000) { asic.page[a] = d & 15;return; }
    CPCCatchUp();
    if (a >= ATTRIBUTES && a < ATTRIBUTES + ASIC_SPRITES * 8) {
        const int reg = a & 7;
        if (reg & 4) { asic.page[a | 7] = d;return; }                               // How big can only be written.
        asic.page[a] = (reg == 1) ? ((d & 3) == 3 ? 0xFF : d & 3) : (reg == 3) ? ((d & 1) ? 0xFF : 0) : d;
        asic.page[a | 4] = asic.page[a];
        if ((a & 7) == 3) return;
    } else if (a >= PALETTE && a < PALETTE + 64) {
        asic.page[a] = (a & 1) ? d & 15 : d;
        _Colour((a - PALETTE) >> 1);
    } else if (a >= REGISTERS && a < REGISTERS + 8) _Register(a & 7,d);
    else if (a >= DMA && a < DMA + 12) {
        const int channel = (a >> 2) & 3;
        switch (a & 3) {
            case 0:     asic.dma[channel].address = (asic.dma[channel].address & 0xFF00) | (d & 0xFE);break;
            case 1:     asic.dma[channel].address = (asic.dma[channel].address & 0xFF) | (d << 8);break;
            case 2:     asic.dma[channel].prescale = d;break;
        }
    } else if (a == STATUS) _Status(d);
}

// *******************************************************************************************
//
//                                         Interrupts
//
// *******************************************************************************************

bool KEEPINRAM(ASICIsInterrupting)(void) { return (asic.status & 0x70) != 0; }

/**
 * @brief      The CPU is taking one : the line's first, then channel 0's, 1's and 2's sound.
 */
uint8_t ASICAcknowledge(bool isRaster) {
    if (isRaster) { asic.status |= STATUS_RASTER;asic.page[STATUS] = asic.status;return (asic.vector & 0xF8) | 6; }
    asic.status &= ~STATUS_RASTER;
    for (int i = 0;i < ASIC_CHANNELS;i++) {
        if (!(asic.status & (STATUS_DMA >> i))) continue;
        if (asic.vector & 1) asic.status &= ~(STATUS_DMA >> i);
        asic.page[STATUS] = asic.status;
        return (asic.vector & 0xF8) | (4 - i * 2);
    }
    return (asic.vector & 0xF8) | 6;
}

// *******************************************************************************************
//
//                                          Sprites
//
// *******************************************************************************************

void KEEPINRAM(ASICSprites)(uint8_t *pixels,int from,int to) {
    const int line = ASICLine();
    for (int n = ASIC_SPRITES - 1;n >= 0;n--) {                                     // The first is in front.
        const uint8_t *a = asic.page + ATTRIBUTES + n * 8;
        const int size = a[7],across = (size >> 2) & 3,down = size & 3;
        if (across == 0 || down == 0) continue;
        const int top = (int16_t)(a[2] | (a[3] << 8)),row = (line - top) >> (down - 1);
        if (line < top || row > 15) continue;
        const uint8_t *data = asic.page + SPRITES + n * 256 + row * 16;
        int x = asic.pictureX + (int16_t)(a[0] | (a[1] << 8));
        for (int i = 0;i < 16;i++) {
            const uint8_t c = data[i];
            for (int j = 0;j < 1 << (across - 1);j++,x++) if (c != 0 && x >= from && x < to) pixels[x] = PIC_BORDER + c;
        }
    }
}

// *******************************************************************************************
//
//                                       Sound by DMA
//
// *******************************************************************************************

/**
 * @brief      Each channel that is on does an instruction in each line, unless it is waiting.
 */
void KEEPINRAM(ASICRunSound)(void) {
    for (int i = 0;i < ASIC_CHANNELS;i++) {
        if (!(asic.status & (1 << i))) continue;
        if (asic.dma[i].pause > 0) {
            if (--asic.dma[i].prescaleLeft < 0) { asic.dma[i].prescaleLeft = asic.dma[i].prescale;asic.dma[i].pause--; }
            if (asic.dma[i].pause > 0) continue;
        }
        const uint8_t *p = cpcMemory.ram + (asic.dma[i].address & 0xFFFE);
        const int d = p[0] | (p[1] << 8);
        asic.dma[i].address += 2;
        if ((d >> 12) == 0) { CPCWriteSound((d >> 8) & 15,d & 255);continue; }
        if (d & 0x1000) { asic.dma[i].pause = d & 0xFFF;asic.dma[i].prescaleLeft = asic.dma[i].prescale; }
        if (d & 0x2000) { asic.dma[i].repeat = d & 0xFFF;asic.dma[i].loop = asic.dma[i].address; }
        if (d & 0x4000) {
            if ((d & 1) && asic.dma[i].repeat > 0) { asic.dma[i].repeat--;asic.dma[i].address = asic.dma[i].loop; }
            if (d & 0x10) { asic.status |= STATUS_DMA >> i;Z80SetIRQ(true); }
            if (d & 0x20) asic.status &= ~(1 << i);
            asic.page[STATUS] = asic.status;
        }
    }
}

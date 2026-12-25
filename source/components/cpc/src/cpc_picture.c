// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_picture.c
//      Purpose :   The picture : the 6845, and the gate array that draws with it.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      Each character of the 6845 is a microsecond, and two bytes. PICRunTo() draws as far as a time. It is called before anything
//      that it uses is changed, so changes in the middle of a line are in the right place.
//
//      A line of the display starts 14 characters after horizontal sync does, as a monitor's does. In the firmware's screen that
//      has 4 of border on each side of the picture. Pixels are numbers of colours. When a pen's colour changes in a line,
//      it gets a new number, so what is there already isn't changed.
//
#include <string.h>
#include "common_module.h"
#include "cpc_machine.h"
#include "cpc_asic.h"

#define FIRST_LINE      (24)                                                        // Shown, after vertical sync
#define SYNC_CHARS      (14)                                                        // From horizontal sync to what is shown
#define SHOWN_CHARS     (PIC_PIXELS / 16)
#define MOST_CHARS      (SHOWN_CHARS + 24)                                          // With no horizontal sync, the line ends anyway,
#define MOST_LINES      (400)                                                       // and with no vertical sync the frame does.
#define INTERRUPT_LINES (52)
#define FIRST_CHANGE    (32)                                                        // Of the colours in a line

enum { TOTAL,ACROSS,SYNC_AT,SYNC_WIDTH,ROWS,ADJUST,DOWN,VSYNC_AT,INTERLACE,LINES,CURSOR_START,CURSOR_END,START_HIGH,START_LOW };

static const uint8_t masks[18] = { 255,255,255,255,127,31,127,127,255,31,127,31,63,255,63,255,63,255 };

PICTURE pic;
static CPCLINE line;
static uint64_t pens[4][256];                                                       // The pens of a byte's 8 pixels, in each mode
static uint16_t colours[FIRST_CHANGE];                                              // Now
static uint8_t numbers[PIC_BORDER + 1];                                             // What each pen is in this line
static bool isChanged;                                                              // They aren't just 0 to 16
static int64_t now;
static int beam,y;                                                                  // Characters across, from what is shown, and lines down
static bool drawing,isDone,isPlus,isLineDrawn;
static int pictureFrom,pictureTo;                                                   // Pixels of this line that aren't border, for the sprites

// *******************************************************************************************
//
//                                          Pixels
//
// *******************************************************************************************

static int _Pen(int mode,int byte,int x) {                                          // x is of mode 2's pixels
    #define BIT(n)  ((byte >> (n)) & 1)
    switch (mode) {
        case 0:     { const int p = 1 - (x >> 2);return BIT(6 + p) | (BIT(2 + p) << 1) | (BIT(4 + p) << 2) | (BIT(p) << 3); }
        case 1:     { const int p = 3 - (x >> 1);return BIT(4 + p) | (BIT(p) << 1); }
        case 2:     return BIT(7 - x);
        default:    { const int p = 1 - (x >> 2);return BIT(6 + p) | (BIT(2 + p) << 1); }
    }
}

bool PICInitialise(void) {
    for (int mode = 0;mode < 4;mode++)
        for (int byte = 0;byte < 256;byte++) {
            uint8_t p[8];
            for (int x = 0;x < 8;x++) p[x] = _Pen(mode,byte,x);
            memcpy(&pens[mode][byte],p,8);
        }
    return true;
}

static void KEEPINRAM(_Fill)(int from,int count,uint8_t number) {                   // In characters
    if (from < 0) { count += from;from = 0; }
    if (from + count > SHOWN_CHARS) count = SHOWN_CHARS - from;
    if (count > 0) memset(line.pixels + from * 16,number,count * 16);
}

/**
 * @brief      Draw some characters of the picture, from memory.
 */
static void KEEPINRAM(_Characters)(int from,int count) {
    int ma = pic.ma + pic.hcc,vlc = pic.vlc,shift = 0;
    if (isPlus) {
        vlc += asic.scrollY;shift = asic.scrollX;
        if (vlc > pic.r[LINES]) { vlc = (vlc - pic.r[LINES] - 1) & 7;ma += pic.r[ACROSS]; }
    }
    if (from < 0) { count += from;ma -= from;from = 0; }
    if (from + count > SHOWN_CHARS) count = SHOWN_CHARS - from;
    if (count <= 0) return;
    const uint8_t *ram = cpcMemory.ram + ((vlc & 7) << 11);
    const uint64_t *map = pens[pic.mode];
    uint8_t *to = line.pixels + from * 16 + shift;
    if (shift != 0 && from + count == SHOWN_CHARS) count--;                         // (The last would go over the end.)
    for (;count > 0;count--,ma++) {
        const uint8_t *p = ram + (((ma & 0x3000) << 2) | ((ma & 0x3FF) << 1));
        const uint64_t both[2] = { map[p[0]],map[p[1]] };
        memcpy(to,both,16);
        if (__builtin_expect(isChanged,0)) for (int i = 0;i < 16;i++) to[i] = numbers[to[i]];
        to += 16;
    }
}

// *******************************************************************************************
//
//                                          Colours
//
// *******************************************************************************************

static void KEEPINRAM(_StartLine)(void) {
    memcpy(line.colours,colours,sizeof(colours));
    line.count = FIRST_CHANGE;
    if (isChanged) for (int i = 0;i <= PIC_BORDER;i++) numbers[i] = i;
    isChanged = isLineDrawn = false;
    pictureFrom = pictureTo = 0;
}

uint16_t PICGetColour(int pen) { return colours[pen]; }

void KEEPINRAM(PICSetColour)(int pen,uint16_t colour) {
    if (colours[pen] == colour) return;
    colours[pen] = colour;
    if (!isLineDrawn || pen > PIC_BORDER) { line.colours[pen] = colour;return; }
    if (line.count >= PIC_COLOURS) return;
    numbers[pen] = line.count;isChanged = true;
    line.colours[line.count++] = colour;
}

// *******************************************************************************************
//
//                              The gate array, at each horizontal sync
//
// *******************************************************************************************

static void KEEPINRAM(_Interrupt)(void) { pic.irq = true;Z80SetIRQ(true); }

void KEEPINRAM(PICClearInterrupt)(bool isTaken) {
    pic.irq = false;
    if (isTaken) pic.count &= 31; else pic.count = 0;
    Z80SetIRQ(isPlus && ASICIsInterrupting());
}

void PICSetMode(int mode) { pic.nextMode = mode; }

static void KEEPINRAM(_EndSync)(void) {
    pic.mode = pic.nextMode;
    const bool isRaster = !isPlus || asic.rasterLine == 0;                          // A Plus can choose the line instead.
    if (++pic.count >= INTERRUPT_LINES) { pic.count = 0;if (isRaster) _Interrupt(); }
    if (pic.delay > 0 && --pic.delay == 0) {
        if ((pic.count & 32) && isRaster) _Interrupt();
        pic.count = 0;
    }
    if (isPlus) {
        if (!isRaster && ASICLine() == asic.rasterLine && !pic.isAdjusting) _Interrupt();
        ASICRunSound();
    }
}

/**
 * @brief      Horizontal sync : the line is finished, and the next starts.
 */
static void KEEPINRAM(_Flyback)(void) {
    if (drawing && y >= 0 && y < PIC_LINES) {
        if (isPlus && pictureTo > pictureFrom) ASICSprites(line.pixels,pictureFrom,pictureTo);
        line.line = y;
        VIDLine(&line);
    }
    y++;beam = -SYNC_CHARS;
    if (y >= MOST_LINES - FIRST_LINE) { isDone = true;y = -FIRST_LINE; }
    _StartLine();
}

// *******************************************************************************************
//
//                                          The 6845
//
// *******************************************************************************************

static void KEEPINRAM(_CheckVSync)(void) {
    if (pic.vcc != pic.r[VSYNC_AT] || pic.isSynced || pic.vsync > 0) return;
    pic.isSynced = true;
    pic.vsync = (pic.r[SYNC_WIDTH] >> 4) ? pic.r[SYNC_WIDTH] >> 4 : 16;
    pic.delay = 2;
    y = -FIRST_LINE;isDone = true;
}

static void KEEPINRAM(_NewFrame)(void) {
    pic.vcc = pic.vlc = 0;pic.isAdjusting = pic.isSynced = false;pic.isDown = true;
    pic.ma = pic.nextMA = (pic.r[START_HIGH] << 8) | pic.r[START_LOW];
}

static void KEEPINRAM(_NewLine)(void) {
    pic.hcc = 0;pic.isAcross = true;
    if (pic.vsync > 0) pic.vsync--;
    if (pic.isAdjusting) {
        if (++pic.adjust >= pic.r[ADJUST]) _NewFrame(); else pic.vlc = (pic.vlc + 1) & 31;
    } else if (pic.vlc == pic.r[LINES]) {
        pic.vlc = 0;pic.ma = pic.nextMA;
        if (pic.vcc == pic.r[ROWS] && pic.r[ADJUST] == 0) _NewFrame();
        else {
            if (pic.vcc == pic.r[ROWS]) { pic.isAdjusting = true;pic.adjust = 0; }
            pic.vcc = (pic.vcc + 1) & 127;pic.isSynced = false;
        }
    } else pic.vlc = (pic.vlc + 1) & 31;
    if (isPlus && asic.splitLine != 0 && ASICLine() == ((asic.splitLine + 1) & 255)) pic.ma = pic.nextMA = asic.splitStart;
    if (pic.vcc == pic.r[DOWN]) pic.isDown = false;
    if (pic.vlc == 0) _CheckVSync();
}

/**
 * @brief      Draw as far as a time : as many characters as are the same, then whatever happens at the next.
 */
void KEEPINRAM(PICRunTo)(int64_t t) {
    while (now < t) {
        const int hcc = pic.hcc;
        if (hcc == pic.r[ACROSS]) {
            pic.isAcross = false;
            if (pic.vlc == pic.r[LINES]) pic.nextMA = (pic.ma + pic.r[ACROSS]) & 0x3FFF;
        }
        if ((hcc == pic.r[SYNC_AT] && pic.hsync == 0 && (pic.r[SYNC_WIDTH] & 15) != 0) || beam >= MOST_CHARS) {
            if (hcc == pic.r[SYNC_AT]) pic.hsync = pic.r[SYNC_WIDTH] & 15;
            _Flyback();
        }
        int n = pic.r[TOTAL] + 1 - hcc;
        if (n < 1) n = 1;
        if (pic.r[ACROSS] > hcc && pic.r[ACROSS] - hcc < n) n = pic.r[ACROSS] - hcc;
        if (pic.r[SYNC_AT] > hcc && pic.r[SYNC_AT] - hcc < n) n = pic.r[SYNC_AT] - hcc;
        if (pic.hsync > 0 && pic.hsync < n) n = pic.hsync;
        if (n > t - now) n = (int)(t - now);
        if (beam + n > 0 && beam < SHOWN_CHARS && drawing) {
            isLineDrawn = true;
            if (pic.isAcross && pic.isDown && pic.hsync == 0) {
                if (hcc == 0) {
                    pictureFrom = (beam < 0) ? 0 : beam * 16;asic.pictureX = beam * 16;
                    if (isPlus && asic.scrollX != 0) _Fill(beam,1,numbers[PIC_BORDER]);
                }
                _Characters(beam,n);
                pictureTo = (beam + n > SHOWN_CHARS) ? PIC_PIXELS : (beam + n) * 16;
                if (isPlus && asic.isLeftHidden && hcc == 0) pictureFrom += 16;
                if (isPlus && asic.isLeftHidden && hcc == 0) _Fill(beam,1,numbers[PIC_BORDER]);
            } else _Fill(beam,n,numbers[PIC_BORDER]);
        }
        now += n;beam += n;pic.hcc += n;
        if (pic.hsync > 0) { pic.hsync -= n;if (pic.hsync == 0) _EndSync(); }
        if (pic.hcc > pic.r[TOTAL]) _NewLine();
    }
}

int KEEPINRAM(PICNext)(void) {
    if (pic.hsync > 0) return pic.hsync;
    int n = pic.r[SYNC_AT] - pic.hcc;
    if (n < 0) n += pic.r[TOTAL] + 1;
    n += pic.r[SYNC_WIDTH] & 15;
    return (n < 1 || n > 64) ? 64 : n;
}

void KEEPINRAM(PICWrite)(int reg,uint8_t d) {
    if (reg == 0) { pic.selected = d & 31;return; }
    if (pic.selected >= 16) return;
    pic.r[pic.selected] = d & masks[pic.selected];
    if (pic.selected == VSYNC_AT) _CheckVSync();
}

uint8_t PICRead(void) { return (pic.selected >= 12 && pic.selected < 18) ? pic.r[pic.selected] : 0; }

// *******************************************************************************************
//
//                                          Frames
//
// *******************************************************************************************

void PICStartFrame(bool draw) { drawing = draw;isDone = false; }
bool KEEPINRAM(PICIsFrameDone)(void) { return isDone; }

void PICReset(int64_t t,bool plus) {
    static const uint8_t usual[16] = { 63,40,46,0x8E,38,0,25,30,0,7,0,0,0x30,0,0,0 }; // As the firmware has them, so there is a picture at once
    memset(&pic,0,sizeof(pic));
    memcpy(pic.r,usual,sizeof(usual));
    isPlus = plus;now = t;beam = 0;y = 0;
    memset(colours,0,sizeof(colours));
    for (int i = 0;i <= PIC_BORDER;i++) numbers[i] = i;
    isChanged = false;
    _NewFrame();_StartLine();
}

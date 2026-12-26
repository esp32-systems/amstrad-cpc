// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_keyboard.c
//      Purpose :   The Amstrad's keyboard and joysticks, from USB ones, and typing by itself.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      Letters, digits, RETURN and the cursor keys are where they are on a PC. Others give what is on the PC's key. And :
//
//          F1 to F9, F10 (f0), and the number pad          End  COPY       Home  CLR       Backspace  DEL
//
#include <string.h>
#include "common_module.h"
#include "cpc_machine.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define ROWS            (10)
#define SHIFT_KEY       (0x25)                                                      // A key is its row, and its bit
#define CONTROL_KEY     (0x27)
#define STICK_ROW_0     (9)
#define STICK_ROW_1     (6)
#define SHIFT           (0x100)                                                     // Of a code : with SHIFT
#define NONE            (0xFFFF)

static const struct { uint8_t key;uint16_t code,shifted; } keyMap[] = {                      // shifted NONE : the same key, with SHIFT
    { KEY_UP,0x00,NONE },{ KEY_RIGHT,0x01,NONE },{ KEY_DOWN,0x02,NONE },{ KEY_F9,0x03,NONE },{ KEY_F6,0x04,NONE },{ KEY_F3,0x05,NONE },
    { KEY_KP9,0x03,NONE },{ KEY_KP6,0x04,NONE },{ KEY_KP3,0x05,NONE },{ KEY_KPENTER,0x06,NONE },{ KEY_KPDOT,0x07,NONE },
    { KEY_LEFT,0x10,NONE },{ KEY_END,0x11,NONE },{ KEY_F7,0x12,NONE },{ KEY_F8,0x13,NONE },{ KEY_F5,0x14,NONE },{ KEY_F1,0x15,NONE },
    { KEY_F2,0x16,NONE },{ KEY_F10,0x17,NONE },{ KEY_KP7,0x12,NONE },{ KEY_KP8,0x13,NONE },{ KEY_KP5,0x14,NONE },{ KEY_KP1,0x15,NONE },
    { KEY_KP2,0x16,NONE },{ KEY_KP0,0x17,NONE },{ KEY_HOME,0x20,NONE },{ KEY_LEFTBRACE,0x21,NONE },{ KEY_ENTER,0x22,NONE },
    { KEY_RIGHTBRACE,0x23,NONE },{ KEY_F4,0x24,NONE },{ KEY_KP4,0x24,NONE },{ KEY_BACKSLASH,0x26,NONE },{ KEY_P,0x33,NONE },
    { KEY_SLASH,0x36,NONE },{ KEY_DOT,0x37,NONE },{ KEY_0,0x40,NONE },{ KEY_9,0x41,NONE },{ KEY_O,0x42,NONE },{ KEY_I,0x43,NONE },
    { KEY_L,0x44,NONE },{ KEY_K,0x45,NONE },{ KEY_M,0x46,NONE },{ KEY_COMMA,0x47,NONE },{ KEY_8,0x50,NONE },{ KEY_7,0x51,NONE },
    { KEY_U,0x52,NONE },{ KEY_Y,0x53,NONE },{ KEY_H,0x54,NONE },{ KEY_J,0x55,NONE },{ KEY_N,0x56,NONE },{ KEY_SPACE,0x57,NONE },
    { KEY_6,0x60,NONE },{ KEY_5,0x61,NONE },{ KEY_R,0x62,NONE },{ KEY_T,0x63,NONE },{ KEY_G,0x64,NONE },{ KEY_F,0x65,NONE },
    { KEY_B,0x66,NONE },{ KEY_V,0x67,NONE },{ KEY_4,0x70,NONE },{ KEY_3,0x71,NONE },{ KEY_E,0x72,NONE },{ KEY_W,0x73,NONE },
    { KEY_S,0x74,NONE },{ KEY_D,0x75,NONE },{ KEY_C,0x76,NONE },{ KEY_X,0x77,NONE },{ KEY_1,0x80,NONE },{ KEY_2,0x81,NONE },
    { KEY_ESC,0x82,NONE },{ KEY_Q,0x83,NONE },{ KEY_TAB,0x84,NONE },{ KEY_A,0x85,NONE },{ KEY_CAPSLOCK,0x86,NONE },{ KEY_Z,0x87,NONE },
    { KEY_BACKSPACE,0x97,NONE },{ KEY_DELETE,0x97,NONE },
    { KEY_MINUS,0x31,0x40|SHIFT },{ KEY_EQUAL,0x31|SHIFT,0x34|SHIFT },{ KEY_SEMICOLON,0x34,0x35 },{ KEY_APOSTROPHE,0x51|SHIFT,0x32 },
    { KEY_HASHTILDE,0x71|SHIFT,0x30 },{ KEY_GRAVE,0x26|SHIFT,NONE }
};
#define KEYS            ((int)(sizeof(keyMap) / sizeof(keyMap[0])))

static uint8_t rows[ROWS];                                                          // A bit is 1 for each key that is down
static int sticks[2],held[2];

void KEYSetStick(int n,int bits) { sticks[n] = bits; }
void KEYHoldStick(int n,int bits) { held[n] = bits; }

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

static const char typeChars[] = "[\n]\\^-@p;:/.09oilkm,87uyhjn 65rtgfbv43ewsdcx12\x1B" "q\taz" "!\"#$%&'()_=|{}+*<>?`";
static const uint16_t typeCodes[] = {
    0x21,0x22,0x23,0x26,0x30,0x31,0x32,0x33,0x34,0x35,0x36,0x37,0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x50,0x51,0x52,0x53,0x54,0x55,0x56,0x57,
    0x60,0x61,0x62,0x63,0x64,0x65,0x66,0x67,0x70,0x71,0x72,0x73,0x74,0x75,0x76,0x77,0x80,0x81,0x82,0x83,0x84,0x85,0x87,
    0x80|SHIFT,0x81|SHIFT,0x71|SHIFT,0x70|SHIFT,0x61|SHIFT,0x60|SHIFT,0x51|SHIFT,0x50|SHIFT,0x41|SHIFT,0x40|SHIFT,0x31|SHIFT,0x32|SHIFT,
    0x21|SHIFT,0x23|SHIFT,0x34|SHIFT,0x35|SHIFT,0x47|SHIFT,0x37|SHIFT,0x36|SHIFT,0x26|SHIFT
};
_Static_assert(sizeof(typeChars) == sizeof(typeCodes) / 2 + 1,"Each character has a key");

#define DOWN_FRAMES     (3)
#define KEY_FRAMES      (6)
#define LINE_FRAMES     (15)

static char typing[512];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) { strncpy(typing,text,sizeof(typing) - 1);typeAt = typeFrame = 0; }
bool KEYIsTyping(void) { return typeAt >= 0; }

static int _Typed(void) {
    if (typeAt < 0) return -1;
    const uint8_t c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return -1; }
    int code = -1;
    if (typeFrame < DOWN_FRAMES) {
        const bool isCapital = c >= 'A' && c <= 'Z';
        const char *p = strchr(typeChars,isCapital ? c + 32 : c);
        if (p != NULL) code = typeCodes[p - typeChars] | (isCapital ? SHIFT : 0);
    }
    if (++typeFrame >= ((c == '\n') ? LINE_FRAMES : KEY_FRAMES)) { typeFrame = 0;typeAt++; }
    return code;
}

// *******************************************************************************************
//
//                                      What is down
//
// *******************************************************************************************

uint8_t KEEPINRAM(KEYRow)(int row) { return (row < ROWS) ? ~rows[row] : 0xFF; }

static void _Press(int code) { rows[(code >> 4) & 15] |= 1 << (code & 7); }

void KEYUpdate(void) {
    bool isShift = KBDIsUSBKeyDown(KEY_LEFTSHIFT) || KBDIsUSBKeyDown(KEY_RIGHTSHIFT);
    const bool shift = isShift;
    memset(rows,0,sizeof(rows));
    for (int i = 0;i < KEYS;i++) {
        if (!KBDIsUSBKeyDown(keyMap[i].key)) continue;
        const bool other = shift && keyMap[i].shifted != NONE;
        const uint16_t code = other ? keyMap[i].shifted : keyMap[i].code;
        if (other || (code & SHIFT)) isShift = (code & SHIFT) != 0;
        _Press(code & 0xFF);
    }
    if (KBDIsUSBKeyDown(KEY_LEFTCTRL) || KBDIsUSBKeyDown(KEY_RIGHTCTRL)) _Press(CONTROL_KEY);
    const int typed = _Typed();
    if (typed >= 0) { _Press(typed & 0xFF);isShift = (typed & SHIFT) != 0; }
    if (isShift) _Press(SHIFT_KEY);
    rows[STICK_ROW_0] |= (sticks[0] | held[0]) & 0x3F;
    rows[STICK_ROW_1] |= (sticks[1] | held[1]) & 0x3F;
}

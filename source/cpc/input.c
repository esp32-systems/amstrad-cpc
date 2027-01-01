// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   The keys that are the emulator's, and typing.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-F11        The menu
//      Ctrl-Escape     Restart
//      Ctrl-F12        Turbo, on or off
//

#include <stdlib.h>
#include <string.h>
#include "cpc.h"
#include "cpc_machine.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "z80_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define READY_FRAMES    (120)                                                       // It is at the prompt by now.

static volatile bool turboWanted = false,resetWanted = false;
static char *toType = NULL;
static int waitFrames = 0;

/**
 * @brief      A key has gone down or up. (This is in the keyboard's task.)
 */
static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    #endif
    if (code == KEY_ESC && (modifiers & CTRL)) resetWanted = true;
    if (code == KEY_F12 && (modifiers & CTRL)) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPTypeWhenReady(const char *text) {
    free(toType);
    toType = strdup(text);
    waitFrames = 0;
    char *to = toType;
    for (const char *p = text;*p != '\0' && toType != NULL;p++) if (p[0] == '\\' && p[1] == 'n') { *to++ = '\n';p++; } else *to++ = *p;
    if (toType != NULL) *to = '\0';
}

void INPRestart(void) { free(toType);toType = NULL;CPCReset(); }
void INPStartDisk(void) { INPRestart();INPTypeWhenReady(DSKCommand()); }


//
//      The disk's ROM, if there is one, has to be told to use the tape. The space is for "Press PLAY then any key".
//      RUN" is in capitals, as CTRL and the small ENTER type it : Gremlin's loader reads its letters from the screen, for
//      the key to the rest of itself.
//
void INPStartTape(void) {
    INPRestart();TAPRewind();
    INPTypeWhenReady(CPCHasDisk() ? "|tape\nRUN\"\n " : "RUN\"\n ");
}

void INPFrame(void) {
    if (toType == NULL || ++waitFrames < READY_FRAMES) return;
    KEYType(toType);
    free(toType);toType = NULL;
}

void INPUpdate(void) {
    for (int i = 0;i < 2;i++) {
        const HIDGAMEPAD *p = HIDReadGamepad(i);
        int bits = 0;
        if (p != NULL && p->connected)
            bits = (p->dy < 0 ? 1 : 0) | (p->dy > 0 ? 2 : 0) | (p->dx < 0 ? 4 : 0) | (p->dx > 0 ? 8 : 0) | (p->a || p->x ? 16 : 0) | (p->b || p->y ? 32 : 0);
        KEYSetStick(i,bits);
    }
    if (turboWanted) { turboWanted = false;CPCSetSpeed(CPCGetSpeed() == 0 ? 1 : 0); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
}

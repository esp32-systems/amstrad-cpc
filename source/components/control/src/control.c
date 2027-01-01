// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      control.c
//      Purpose :   Control of the Amstrad from the PC, over the serial link.
//      Date :      24th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A program on the PC (source/scripts/control.py) sends commands over the serial
//      link : on the board the USB-C port the log uses, in the runtime a TCP port (-control).
//      They are done by CTLUpdate(), between the Amstrad's frames.
//
//      A command is a line of text : a word, then its arguments, separated by spaces. Every
//      number, and every name or data, is in hex (names and data as two digits a byte), so
//      nothing needs quoting. The reply is a line : "OK", perhaps followed by a space and
//      the answer, or "ERR" and a message.
//
//      HELLO                       Start : the log is turned off. OK CPCCONTROL <version>
//      BYE                         End : the log is turned on again (also after 10s silence).
//      STATUS                      OK <paused> <frames left to run> <frame count>
//      DIR <dir>                   OK <entries> : each <D or F>:<size>:<name>, comma separated
//      READ <file> <offset> <n>    OK <data> : up to n bytes (n up to 4096) from offset
//      WRITE <file> <offset> <data>   Write into an existing file (extending it at its end)
//      ZERO <file> <offset> <n>    Write zeros, as WRITE
//      CREATE <file>               A new empty file (replacing any)
//      DELETE <file>               Delete a file, or an empty directory
//      RENAME <old> <new>
//      MKDIR <dir>
//      REGS                        OK then the Z80's AF BC DE HL IX IY SP PC AF' BC' DE' HL', I, R and the interrupt mode
//      SETREG <reg> <value>        One of them
//      PEEK <address> <n>          OK <data> : up to 4096 bytes, as the Z80 sees them now
//      POKE <address> <data>
//      CHIPS                       OK <data> : the 6845's 18 registers, the gate array's mode, ROMs, banks, upper ROM and 17 colours (two
//                                  bytes each), then the sound chip's 16
//      RESET [<n> [<model>]]       OK <model> : turn it off and on. n is 1 to start the disk in drive A. The model is as in cpc_machine.h
//      TYPE <text>                 Type it
//      DISK <drive> [<name>]       OK <name> : what is in a drive (0 or 1), or put one in, or - for none. 2 is the cartridge, 3 the tape
//      PAUSE, RESUME               Stop and start the Amstrad
//      RUN <frames>                Run that many frames, then pause
//      SPEED [n]                   OK <n> : times real speed, 0 flat out
//      KEYS <modifiers> [codes]    Hold these USB keys (hex pairs, 6 at most), until the next KEYS
//      NETWORK [<in>]              OK <state> <address> : 0 off, 1 broken, 2 no cable, 3 no address,
//                                  4 ready. <in> 0 pretends that the cable is out, 1 in
//      REPORT <type> <id> <data>   Pretend that a USB device sent this : D (its descriptor), G
//                                  (a pad), U (unplugged) or M (mouse). id is its VID and PID
//      STATS                       OK <us> <cycles> <us busy> <frames> <drawn> <free memory>
//      SOUND                       OK <data> : the last 10ms played, 16 bit samples, left, right
//      TASKS                       OK <name>:<core>:<us>, ... since the last TASKS (the board)
//      LINE <y>                    OK <count><colour>... : a line of the display (720), count 3
//                                  digits, colour 6 (red, green, blue) ; or = as the one above
//

#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "control_module.h"
#include "hid_module.h"
#include "hid_module_local.h"
#include "cpc_machine.h"
#include "network_module.h"
#include "keyboard_module.h"
#include "sound_module.h"
#include "storage_module.h"
#include "display_module.h"

#define VERSION         (1)
#define MAX_REPORT      (512)                                                       // and a USB report
#define MAX_DATA        (4096)                                                      // Bytes a command or reply carries
#define LINE_SIZE       (DSP_WIDTH * 9 + 64)                                        // (A LINE, with every pixel different)
#define TIMEOUT_MS      (10000)                                                     // Silence : the log comes back.
#define READY_FRAMES    (120)                                                       // It is at the prompt by now.
#define TIME_SLICE_MS   (20)                                                        // Longest CTLUpdate() runs for

static bool startsDisk = false;                                                      // Type what starts it,
static uint32_t startAt;                                                            // at this frame
static char *command = NULL;                                                        // The line coming in
static int commandLength = 0;
static char *reply;                                                                 // The line going out
static uint8_t *data;                                                               // (These are malloced : in PSRAM on the board.)
static bool connected = false;
static uint32_t lastCommand;

// *******************************************************************************************
//
//                                      Arguments
//
// *******************************************************************************************

static char *arguments[4];
static int argumentCount;

static bool waiting = false;                                                        // For the ROMs : there is no machine
static Z80PAIR *const pairs[] = { &z80.af,&z80.bc,&z80.de,&z80.hl,&z80.ix,&z80.iy,&z80.sp,NULL,&z80.af_,&z80.bc_,&z80.de_,&z80.hl_ };
#include "control_shared.h"

// *******************************************************************************************
//
//                                      Amstrad commands
//
// *******************************************************************************************

#define PAIRS   ((int)(sizeof(pairs) / sizeof(pairs[0])))

static void _Registers(void) {
    _Reply("OK");
    for (int i = 0;i < PAIRS;i++) _AddText(" %04X",(pairs[i] == NULL) ? z80.pc : pairs[i]->w);
    _AddText(" %02X",z80.i);_AddText(" %02X",(z80.r & 0x7F) | z80.r7);_AddText(" %X",z80.im);
}

static void _SetRegister(void) {
    static const char *names[] = { "AF","BC","DE","HL","IX","IY","SP","PC" };
    uint32_t value;
    if (argumentCount < 3 || !_Number(2,&value)) { _Error("arguments",0);return; }
    for (char *p = arguments[1];*p != '\0';p++) *p = toupper(*p);
    for (int i = 0;i < (int)(sizeof(names) / sizeof(names[0]));i++) {
        if (strcmp(arguments[1],names[i]) != 0) continue;
        if (pairs[i] == NULL) z80.pc = value; else pairs[i]->w = value;
        _Reply("OK");
        return;
    }
    _Error("register",0);
}

static void _Peek(void) {
    uint32_t address,count;
    if (!_Number(1,&address) || !_Number(2,&count) || count > MAX_DATA) { _Error("arguments",0);return; }
    for (uint32_t i = 0;i < count;i++) data[i] = MEMPeek(address + i);
    _Reply("OK ");
    _AddHex(data,count);
}

static void _Poke(void) {
    uint32_t address;
    int count = _Bytes(2,data,MAX_DATA);
    if (!_Number(1,&address) || count < 0) { _Error("arguments",0);return; }
    for (int i = 0;i < count;i++) MEMPoke(address + i,data[i]);
    _Reply("OK");
}

static void _Type(void) {
    int count = _Bytes(1,data,MAX_DATA - 1);
    if (count < 0) { _Error("arguments",0);return; }
    data[count] = '\0';
    KEYType((char *)data);
    _Reply("OK");
}

static void _Speed(void) {
    uint32_t n;
    if (argumentCount > 1) {
        if (!_Number(1,&n) || n > CPC_MAX_SPEED) { _Error("arguments",0);return; }
        CPCSetSpeed(n);
    }
    _Reply("OK");_AddText(" %X",CPCGetSpeed());
}

static void _Run(void) {
    uint32_t frames;
    if (!_Number(1,&frames)) { _Error("arguments",0);return; }
    CPCRunFrames(frames);
    CPCDrawNextFrame();                                                            // (So a picture is of now.)
    _Reply("OK");
}

static void _Reset(void) {
    uint32_t start,model;
    if (_Number(2,&model)) {
        if (model >= MODELS || CPCMissingROMs(model)[0] != '\0') { _Error("it has no ROMs",0);return; }
        CPCSetModel(model);
    }
    startsDisk = _Number(1,&start) && start != 0;
    CPCReset();
    if (startsDisk) startAt = CPCGetStatistics()->frames + READY_FRAMES;
    _Reply("OK");_AddText(" %X",CPCGetModel());
}

static void _Joystick(void) {
    uint32_t n,bits;
    if (!_Number(1,&n) || !_Number(2,&bits) || n < 1 || n > 2 || bits > 0x3F) { _Error("arguments",0);return; }
    KEYHoldStick(n - 1,bits);
    _Reply("OK");
}

static void _Disk(void) {
    char name[FS_MAXFILENAMESIZE+1];
    uint32_t drive;
    if (!_Number(1,&drive) || drive > CPC_DRIVES + 1) { _Error("drive",0);return; }
    if (argumentCount > 2) {
        if (!_Name(2,name)) { _Error("name",0);return; }
        if (strcmp(name,"-") == 0) name[0] = '\0';
        if (!((drive == CPC_DRIVES) ? CRTInsert(name) : (drive > CPC_DRIVES) ? TAPInsert(name) : DSKInsert(drive,name))) { _Error("open",0);return; }
    }
    const char *is = (drive == CPC_DRIVES) ? CRTWhere() : (drive > CPC_DRIVES) ? TAPWhere() : DSKWhere(drive);
    _Reply("OK ");
    _AddHex((const uint8_t *)is,strlen(is));
}

static void _Chips(void) {
    uint8_t d[4 + 17 * 2] = { pic.mode,cpcMemory.roms,cpcMemory.banks,cpcMemory.upper };
    for (int i = 0;i < 17;i++) { d[4 + i * 2] = PICGetColour(i) >> 8;d[5 + i * 2] = PICGetColour(i); }
    _Reply("OK ");
    _AddHex(pic.r,18);_AddHex(d,sizeof(d));_AddHex(cpc.ay.reg,16);
}

static void _Statistics(void) {
    const CPCSTATISTICS *s = CPCGetStatistics();
    snprintf(reply,LINE_SIZE,"OK %llX %llX %llX %X %X %X",(unsigned long long)COMClockMicroseconds(),
             (unsigned long long)s->cycles,(unsigned long long)s->busy,(unsigned)s->frames,(unsigned)s->drawn,
             (unsigned)COMGetFreeSystemMemory());
}

// *******************************************************************************************
//
//                                      Commands
//
// *******************************************************************************************

static void _Execute(void) {
    argumentCount = 0;                                                              // Split into words.
    char *p = command;
    while (*p != '\0' && argumentCount < 4) {
        while (*p == ' ') p++;
        if (*p == '\0') break;
        arguments[argumentCount++] = p;
        while (*p != ' ' && *p != '\0') p++;
        if (*p == ' ') *p++ = '\0';
    }
    if (argumentCount == 0) return;                                                 // (Blank : no reply.)
    char *word = arguments[0];
    for (char *q = word;*q != '\0';q++) *q = toupper(*q);
    if (strcmp(word,"HELLO") == 0) {
        connected = true;COMSetLogging(false);
        snprintf(reply,LINE_SIZE,"OK CPCCONTROL %d",VERSION);
    } else if (!connected) {                                                        // Anything else first : ignored.
        return;
    } else if (waiting && strcmp(word,"STATUS") == 0) { _Reply("OK 1 0 0");         // Paused
    } else if (waiting && !_IsForFiles(word)) { _Error("it is waiting for its ROMs",0);
    } else if (strcmp(word,"BYE") == 0) { _Reply("OK"); }
    else if (strcmp(word,"STATUS") == 0) { _Reply("OK");_AddText(" %d",CPCIsPaused());_AddText(" %X",CPCFramesLeft());_AddText(" %X",CPCGetStatistics()->frames); }
    else if (strcmp(word,"REGS") == 0) _Registers();
    else if (strcmp(word,"SETREG") == 0) _SetRegister();
    else if (strcmp(word,"PEEK") == 0) _Peek();
    else if (strcmp(word,"POKE") == 0) _Poke();
    else if (strcmp(word,"TYPE") == 0) _Type();
    else if (strcmp(word,"RESET") == 0) _Reset();
    else if (strcmp(word,"JOYSTICK") == 0) _Joystick();
    else if (strcmp(word,"DISK") == 0) _Disk();
    else if (strcmp(word,"CHIPS") == 0) _Chips();
    else if (strcmp(word,"PAUSE") == 0) { CPCPause(true);CPCDrawNextFrame();_Reply("OK"); }
    else if (strcmp(word,"RESUME") == 0) { CPCPause(false);_Reply("OK"); }
    else if (strcmp(word,"RUN") == 0) _Run();
    else if (strcmp(word,"SPEED") == 0) _Speed();
    else if (strcmp(word,"STATS") == 0) _Statistics();
    else if (_SharedCommand(word)) { }
    else _Error("unknown command",0);
    strcat(reply,"\n");
    COMSerialWriteBlock((const uint8_t *)reply,strlen(reply));
    if (strcmp(word,"BYE") == 0) { connected = false;COMSetLogging(true); }
}

/**
 * @brief      Do any commands that have come in, for up to 20ms.
 */
void CTLUpdate(void) {
    uint32_t start = COMClock();
    int c;
    if (startsDisk && (int32_t)(CPCGetStatistics()->frames - startAt) >= 0) { startsDisk = false;KEYType(DSKCommand()); }
    if (command == NULL) {
        char *lines = malloc(LINE_SIZE * 2 + MAX_DATA);
        if (lines == NULL) return;
        command = lines;reply = lines + LINE_SIZE;data = (uint8_t *)(lines + LINE_SIZE * 2);
    }
    while (COMClock() - start < TIME_SLICE_MS && (c = COMSerialRead()) >= 0) {
        if (c == '\n' || c == '\r') {
            command[commandLength] = '\0';
            if (commandLength > 0) {
                _Execute();
                lastCommand = COMClock();                                           // (Afterwards, as some take a while.)
            }
            commandLength = 0;
        } else if (commandLength < LINE_SIZE - 1) {
            command[commandLength++] = c;
        }
    }
    if (connected && COMClock() - lastCommand > TIMEOUT_MS) {                       // Gone quiet : the log back.
        connected = false;COMSetLogging(true);
    }
}

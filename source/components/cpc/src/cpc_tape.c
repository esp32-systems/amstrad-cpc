// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_tape.c
//      Purpose :   Tapes : .cdt, which is the same as .tzx
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      A file is blocks, which say how long each half of each wave is, in cycles of 3.5MHz. The tape only moves when the CPC has
//      its motor on. PLAY is always pressed. RECORD is too, when the CPC sends something : it goes at the end of the tape.
//
//      What is recorded is kept as the lengths, until the motor stops. Then it is made into a block of data if it is what the
//      firmware writes : a long run of 1s, a 0, and bytes. If it isn't, it is a block of lengths.
//
//      Time here is in halves of those cycles, as there are 7 in a microsecond.
//
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "cpc_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define MOST_TAPE       (4 * 1024 * 1024)
#define MOST_LENGTHS    (1024 * 1024)                                               // More than 64K written at the usual speed
#define SPARE           (256 * 1024)                                                // Room to record in
#define UNITS           (7)                                                         // In a microsecond
#define MILLISECOND     (UNITS * 1000)
#define HEADER          (10)
#define LEAST_LEADER    (256)                                                       // Half waves
#define LONGEST         (65535)                                                     // Half of a wave, in cycles
#define GAP_MS          (2000)                                                      // After what is recorded
#define BLANK           (3 * 1000 * MILLISECOND)                                  // At the start. The firmware listens 2 seconds after it starts the motor
#define RELAY           (CPC_CLOCK / 100)                                           // The motor doesn't notice being off for less
#define SAVE_AFTER      (CPC_CLOCK)

typedef enum { AT_BLOCK,AT_LEADER,AT_LENGTHS,AT_DATA,AT_SAMPLES,AT_RUNS,AT_SYMBOLS,AT_PAUSE } STAGE;

static uint8_t *tape = NULL;                                                        // The whole file
static int size = 0,space = 0;
static char where[FS_MAXFILENAMESIZE+1] = "";
static bool isChanged = false,isProtected = false,isFast = true;
static int64_t changedAt = 0;

static bool isMotorOn = false,level = false;
static int64_t startedAt = 0,stoppedAt = 0;                                         // The CPC's clock when the motor started, and stopped
static int64_t moved = 0,edge = 0;                                                  // Where the tape is, and when the level next changes

static struct {
    STAGE stage;
    int block,next;                                                                 // Where they are in the file
    int leader,leaderLength,sync[2],syncs;                                          // Pulses still to go
    int zero,one,bits,bitsLeft,at,half;                                             // The data : at is a byte
    int pause;                                                                      // Milliseconds after it
    int sampleLength;
    int loopTo,loops,returnTo,call;
    int tables,symbolsLeft,repeat,symbol,part;                                      // A generalized block
} t;

static uint16_t *lengths = NULL;                                                    // What is being recorded
static int recorded = 0;
static bool isRecording = false;
static int64_t lastSent = 0;

static void *_Allocate(int bytes) {
    #ifdef RUNTIME
    return malloc(bytes);
    #else
    return heap_caps_malloc(bytes,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static inline int _Word(int p) { return (p + 2 <= size) ? tape[p] | (tape[p + 1] << 8) : 0; }
static inline int _Three(int p) { return (p + 3 <= size) ? tape[p] | (tape[p + 1] << 8) | (tape[p + 2] << 16) : 0; }
static inline int _Long(int p) { return (p + 4 <= size) ? (_Three(p) | (tape[p + 3] << 24)) & 0x7FFFFFFF : 0; }

static void _Rewind(void) { memset(&t,0,sizeof(t));t.block = t.next = HEADER;moved = 0;edge = BLANK;level = false;startedAt = stoppedAt = CPCClock(); }

// *******************************************************************************************
//
//                                          Blocks
//
// *******************************************************************************************

static void _SetData(int at,int bytes,int usedOfLast,int zero,int one) {
    t.at = at;t.half = 0;t.zero = zero;t.one = one;
    if (at + bytes > size) bytes = size - at;
    t.bitsLeft = (bytes <= 0) ? 0 : bytes * 8 - ((usedOfLast >= 1 && usedOfLast <= 8) ? 8 - usedOfLast : 0);
    t.bits = 0;
}

static void _SetLeader(int count,int length,int sync1,int sync2) {
    t.leader = count;t.leaderLength = length;t.sync[0] = sync1;t.sync[1] = sync2;t.syncs = 0;t.stage = AT_LEADER;
}

/**
 * @brief      A generalized block has a table of symbols, each being a few lengths, for its leader, and one for its data.
 */
static bool _Generalized(int p) {
    const int leaders = _Long(p + 6),most = (p + 18 <= size) ? tape[p + 10] : 0,kinds = (p + 18 <= size) ? (tape[p + 11] ? tape[p + 11] : 256) : 0;
    t.pause = _Word(p + 4);
    t.tables = p + 18;t.part = 0;t.symbol = -1;t.repeat = 0;
    t.symbolsLeft = leaders;
    t.at = t.tables + ((leaders > 0) ? kinds * (most * 2 + 1) : 0);
    t.stage = AT_SYMBOLS;t.half = 0;
    return true;
}

/**
 * @brief      Start the next block that makes a sound.
 *
 * @return     false if there isn't one : it is the end.
 */
static bool _StartBlock(void) {
    for (int tries = 0;tries < 4096;tries++) {
        const int p = t.block = t.next;
        if (p >= size) return false;
        const int d = p + 1;
        int n;
        switch (tape[p]) {
            case 0x10:                                                              // The Spectrum's own
                n = _Word(d + 2);t.pause = _Word(d);t.next = d + 4 + n;
                _SetLeader((d + 4 < size && tape[d + 4] < 128) ? 8063 : 3223,2168,667,735);_SetData(d + 4,n,8,855,1710);
                return true;
            case 0x11:                                                              // Data, at any speed
                n = _Three(d + 15);t.pause = _Word(d + 13);t.next = d + 18 + n;
                _SetLeader(_Word(d + 10),_Word(d),_Word(d + 2),_Word(d + 4));
                _SetData(d + 18,n,(d + 12 < size) ? tape[d + 12] : 8,_Word(d + 6),_Word(d + 8));
                return true;
            case 0x12:                                                              // A leader
                t.next = d + 4;t.pause = 0;_SetLeader(_Word(d + 2),_Word(d),0,0);_SetData(d,0,8,0,0);
                return true;
            case 0x13:                                                              // Lengths
                if (d >= size) return false;
                t.symbolsLeft = tape[d];t.at = d + 1;t.next = d + 1 + t.symbolsLeft * 2;t.pause = 0;t.stage = AT_LENGTHS;
                return true;
            case 0x14:                                                              // Data without a leader
                n = _Three(d + 7);t.pause = _Word(d + 5);t.next = d + 10 + n;
                _SetLeader(0,0,0,0);_SetData(d + 10,n,(d + 4 < size) ? tape[d + 4] : 8,_Word(d),_Word(d + 2));
                return true;
            case 0x15:                                                              // Samples
                n = _Three(d + 5);t.pause = _Word(d + 2);t.next = d + 8 + n;t.sampleLength = _Word(d);
                _SetData(d + 8,n,(d + 4 < size) ? tape[d + 4] : 8,0,0);t.stage = AT_SAMPLES;
                return true;
            case 0x18:                                                              // How long each part is, in samples
                n = _Long(d);t.next = d + 4 + n;t.pause = _Word(d + 4);
                if (d + 14 > size || tape[d + 9] != 1 || _Three(d + 6) == 0) { LOG("A part of the tape is of a kind that can't be read");break; }
                t.sampleLength = 7000000 / _Three(d + 6);t.at = d + 14;t.stage = AT_RUNS;
                return true;
            case 0x19:
                t.next = d + 4 + _Long(d);
                if (_Generalized(d)) return true;
                break;
            case 0x20:                                                              // Silence. 0 is to stop the tape, but the CPC does that.
                t.next = d + 2;t.pause = _Word(d);
                if (t.pause == 0) break;
                t.stage = AT_PAUSE;t.half = 0;
                return true;
            case 0x16: case 0x17:   t.next = d + _Long(d);break;
            case 0x21: case 0x30:   t.next = d + 1 + ((d < size) ? tape[d] : 0);break;
            case 0x22: case 0x27:   t.next = d;if (tape[p] == 0x27 && t.call > 0) t.next = t.returnTo;break;
            case 0x23:   case 0x26:   case 0x28:   case 0x32:                       // (A jump, calls and choices aren't followed.)
                t.next = d + ((tape[p] == 0x26) ? 2 + _Word(d) * 2 : 2 + ((tape[p] == 0x23) ? 0 : _Word(d)));break;
            case 0x24:   t.next = d + 2;t.loops = _Word(d);t.loopTo = t.next;break;
            case 0x25:   t.next = (--t.loops > 0) ? t.loopTo : d;break;
            case 0x2A:   t.next = d + 4;break;
            case 0x2B:   t.next = d + 5;if (d + 4 < size) level = !(tape[d + 4] & 1);break;     // (It changes as the next one starts.)
            case 0x31:   t.next = d + 2 + ((d + 1 < size) ? tape[d + 1] : 0);break;
            case 0x33:   t.next = d + 1 + ((d < size) ? tape[d] * 3 : 0);break;
            case 0x34:   t.next = d + 8;break;
            case 0x35:   t.next = d + 20 + _Long(d + 16);break;
            case 0x5A:   t.next = d + 9;break;                                      // Two files that were joined
            default:     t.next = d + 4 + _Long(d);break;
        }
        if (t.next <= p && tape[p] != 0x25) return false;
    }
    return false;
}

static inline int _Bit(void) {                                                      // The next, without taking it
    return (tape[t.at] >> (7 - t.bits)) & 1;
}
static inline void _TakeBit(void) { t.bitsLeft--;if (++t.bits == 8) { t.bits = 0;t.at++; } }

/**
 * @brief      The next length of a generalized block, or 0 when there are no more.
 */
static int _Symbols(bool *changes) {
    const int p = t.block + 1,mostLeader = tape[p + 10],most = tape[p + 16],kinds = tape[p + 17] ? tape[p + 17] : 256;
    while (true) {
        const int width = (t.part == 0) ? mostLeader : most;
        if (t.symbol >= 0) {
            const int table = t.tables + t.symbol * (width * 2 + 1);
            const int length = (t.half < width) ? _Word(table + 1 + t.half * 2) : 0;
            if (length > 0) {
                *changes = true;
                if (t.half == 0 && table < size) {                                  // Which way the first one goes
                    const int way = tape[table] & 3;
                    if (way == 1) *changes = false; else if (way == 2) level = true; else if (way == 3) level = false;
                }
                t.half++;
                return length;
            }
            t.symbol = -1;t.half = 0;
        }
        if (t.part == 0) {
            if (t.repeat > 0) { t.repeat--;t.symbol = t.zero;continue; }
            if (t.symbolsLeft > 0) {
                if (t.at + 3 > size) return 0;
                t.symbolsLeft--;t.zero = tape[t.at];t.repeat = _Word(t.at + 1);t.at += 3;
                continue;
            }
            t.part = 1;t.tables = t.at;t.at = t.tables + ((_Long(p + 12) > 0) ? kinds * (most * 2 + 1) : 0);t.bits = 0;t.symbolsLeft = _Long(p + 12);
            continue;
        }
        if (t.symbolsLeft == 0) return 0;
        t.symbolsLeft--;
        int wide = 0;
        while ((1 << wide) < kinds) wide++;
        t.symbol = 0;
        for (int i = 0;i < wide;i++) {
            if (t.at >= size) return 0;
            t.symbol = (t.symbol << 1) | _Bit();
            if (++t.bits == 8) { t.bits = 0;t.at++; }
        }
    }
}

/**
 * @brief      What comes next on the tape. The level is changed.
 *
 * @return     How long it lasts, in halves of a cycle. 0 at the end.
 */
static int _Next(void) {
    while (true) {
        int length = 0;
        bool changes = true;
        switch (t.stage) {
            case AT_BLOCK:
                if (!_StartBlock()) return 0;
                continue;
            case AT_LEADER:
                if (t.leader > 0) { t.leader--;length = t.leaderLength;break; }
                if (t.syncs < 2) { length = t.sync[t.syncs++];if (length == 0) continue;break; }
                t.stage = AT_DATA;
                continue;
            case AT_DATA:
                if (t.bitsLeft <= 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                length = _Bit() ? t.one : t.zero;
                if (t.half ^= 1) break;
                _TakeBit();
                break;
            case AT_LENGTHS:
                if (t.symbolsLeft == 0 || t.at + 2 > size) { t.stage = AT_BLOCK;continue; }
                t.symbolsLeft--;length = _Word(t.at);t.at += 2;
                break;
            case AT_SAMPLES: {
                if (t.bitsLeft <= 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                const int is = _Bit();
                while (t.bitsLeft > 0 && _Bit() == is && length < 0x100000) { length += t.sampleLength;_TakeBit(); }
                level = !is;
                break;
            }
            case AT_RUNS: {
                if (t.at >= t.next || t.at >= size) { t.stage = AT_PAUSE;t.half = 0;continue; }
                int n = tape[t.at++];
                if (n == 0) { n = _Long(t.at);t.at += 4; }
                level = !level;
                return (n > 0x1000000 / t.sampleLength) ? 0x1000000 : n * t.sampleLength;
            }
            case AT_SYMBOLS:
                length = _Symbols(&changes);
                if (length == 0) { t.stage = AT_PAUSE;t.half = 0;continue; }
                break;
            case AT_PAUSE:                                                          // The last half wave has to end, and then it is low.
                if (t.pause == 0) { t.stage = AT_BLOCK;continue; }
                if (t.half == 0) { t.half = 1;level = !level;return MILLISECOND; }
                t.stage = AT_BLOCK;level = false;
                return t.pause * MILLISECOND;
        }
        if (length == 0) continue;
        if (changes) level = !level;
        return length * 2;
    }
}

// *******************************************************************************************
//
//                                         Recording
//
// *******************************************************************************************

static bool _Room(int bytes) {
    if (size + bytes <= space) return true;
    if (size + bytes + SPARE > MOST_TAPE) return false;
    uint8_t *bigger = _Allocate(size + bytes + SPARE);
    if (bigger == NULL) return false;
    memcpy(bigger,tape,size);
    free(tape);
    tape = bigger;space = size + bytes + SPARE;
    return true;
}

static void _Put(int value,int bytes) { for (;bytes > 0;bytes--,value >>= 8) tape[size++] = value; }

/**
 * @brief      Add what was recorded as a block of data, if it is as the firmware writes it.
 */
static bool _AddData(void) {
    int leader = 0;
    int64_t sum = 0;
    while (leader < recorded && leader < 0xFFFF && (leader < 16 || lengths[leader] * leader * 4 > sum * 3)) sum += lengths[leader++];   // Until one is shorter
    if (leader < LEAST_LEADER) return false;
    const int one = (int)(sum / leader),middle = one * 3 / 4;
    int64_t sums[2] = { 0,0 };
    int counts[2] = { 0,0 };
    const int bits = (recorded - leader - 2) / 2;
    if (bits < 8) return false;
    for (int i = 0;i < bits;i++) {
        const int both = lengths[leader + 2 + i * 2] + lengths[leader + 3 + i * 2],is = both > middle * 2;
        if (both < one / 2 || both > one * 3) return false;
        sums[is] += both;counts[is] += 2;
    }
    if (counts[0] == 0 || counts[1] == 0 || !_Room(19 + bits / 8 + 1)) return false;
    _Put(0x11,1);_Put(one,2);_Put(lengths[leader],2);_Put(lengths[leader + 1],2);
    _Put((int)(sums[0] / counts[0]),2);_Put((int)(sums[1] / counts[1]),2);_Put(leader,2);
    _Put((bits & 7) ? bits & 7 : 8,1);_Put(GAP_MS,2);_Put((bits + 7) / 8,3);
    for (int i = 0;i < bits;i += 8) {
        int d = 0;
        for (int j = 0;j < 8 && i + j < bits;j++) if (lengths[leader + 2 + (i + j) * 2] + lengths[leader + 3 + (i + j) * 2] > middle * 2) d |= 0x80 >> j;
        _Put(d,1);
    }
    return true;
}

static void _EndRecording(void) {
    if (!isRecording) return;
    isRecording = false;
    if (recorded < 16) return;
    const int before = size;
    if (!_AddData()) {
        for (int i = 0;i < recorded;i += 255) {
            const int n = (recorded - i > 255) ? 255 : recorded - i;
            if (!_Room(2 + n * 2 + 3)) break;
            _Put(0x13,1);_Put(n,1);
            for (int j = 0;j < n;j++) _Put(lengths[i + j],2);
        }
        if (_Room(3)) { _Put(0x20,1);_Put(GAP_MS,2); }
    }
    if (size != before) { isChanged = true;changedAt = CPCClock(); }
    t.stage = AT_BLOCK;t.next = size;edge = moved;                                  // The tape is after it.
}

static void _Sent(int64_t now) {
    if (tape == NULL || isProtected) return;
    const int64_t length = (now - lastSent) * UNITS / 2;
    lastSent = now;
    if (!isRecording) {
        if (lengths == NULL) lengths = _Allocate(MOST_LENGTHS * sizeof(uint16_t));
        if (lengths == NULL) return;
        isRecording = true;recorded = 0;
        return;
    }
    if (length > LONGEST) { _EndRecording();isRecording = true;recorded = 0;return; }       // A gap : it is another block
    if (recorded < MOST_LENGTHS) lengths[recorded++] = (uint16_t)length;
}

// *******************************************************************************************
//
//                                 What the CPC's 8255 does
//
// *******************************************************************************************

static void KEEPINRAM(_Run)(int64_t now) {
    if (!isMotorOn || tape == NULL || isRecording) return;
    const int64_t at = moved + (now - startedAt) * UNITS;
    while (edge <= at) {
        const int length = _Next();
        if (length == 0) { edge = at + MILLISECOND;return; }                        // The end
        edge += length;
    }
}

/**
 * @brief      The port has the motor and what is recorded in it.
 */
void KEEPINRAM(TAPWrite)(bool motor,bool sent,int64_t now) {
    static bool last = false;
    if (motor != isMotorOn) {
        _Run(now);
        //
        //      The firmware turns it off for some microseconds, 50 times a second, as it reads the keyboard.
        //
        if (isMotorOn) { _EndRecording();stoppedAt = now; }
        else if (now - stoppedAt >= RELAY || startedAt == 0) {
            moved += (stoppedAt - startedAt) * UNITS;startedAt = now;
            if (edge < moved) edge = moved;
        }
        isMotorOn = motor;
    }
    if (sent != last) { last = sent;if (isMotorOn) _Sent(now); }
}

bool KEEPINRAM(TAPRead)(int64_t now) { _Run(now);return level && tape != NULL; }
bool TAPIsTurning(void) { return isMotorOn && tape != NULL && !(t.stage == AT_BLOCK && t.next >= size && !isRecording); }
bool TAPIsFast(void) { return isFast; }
void TAPSetFast(bool on) { isFast = on; }

// *******************************************************************************************
//
//                                         The files
//
// *******************************************************************************************

const char *TAPWhere(void) { return where; }
int TAPPercent(void) { return (tape == NULL || size <= HEADER) ? 0 : (int)((int64_t)((t.stage == AT_BLOCK) ? t.next : t.block) * 100 / size); }

static void _Save(void) {
    if (!isChanged) return;
    isChanged = false;
    int32_t h = STGIsAvailable() ? FSOpenMode(where,FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0 && FSWrite(h,tape,size) == size;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    if (!ok) { LOG("Can't write to %s",where);isProtected = true; }
}

void TAPReset(void) { _EndRecording();_Save();isMotorOn = false; }
void TAPUpdate(void) { if (isChanged && !isRecording && CPCClock() - changedAt > SAVE_AFTER) _Save(); }

void TAPRewind(void) {
    _EndRecording();
    _Rewind();
}

bool TAPInsertData(const char *name,const uint8_t *data,int bytes) {
    if (name[0] != '\0' && (bytes < HEADER || bytes > MOST_TAPE || memcmp(data,"ZXTape!\x1A",8) != 0)) return false;
    uint8_t *new = (name[0] == '\0') ? NULL : _Allocate(bytes);
    if (name[0] != '\0' && new == NULL) return false;
    if (new != NULL) memcpy(new,data,bytes);
    _EndRecording();_Save();
    free(tape);
    tape = new;size = space = (new == NULL) ? 0 : bytes;isProtected = false;
    snprintf(where,sizeof(where),"%s",name);
    TAPRewind();
    return true;
}

bool TAPInsert(const char *name) {
    if (name[0] == '\0') return TAPInsertData("",NULL,0);
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t bytes = FSSize(h);
    uint8_t *data = (bytes > 0 && bytes <= MOST_TAPE) ? _Allocate(bytes) : NULL;
    const bool ok = data != NULL && FSRead(h,data,bytes) == bytes;
    FSClose(h);
    const bool isIn = ok && TAPInsertData(name,data,bytes);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) isProtected = true;
    return isIn;
}

/**
 * @brief      Make an empty tape's file.
 */
bool TAPCreate(const char *name) {
    static const uint8_t start[HEADER] = { 'Z','X','T','a','p','e','!',0x1A,1,20 };
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    if (h < 0) return false;
    const bool ok = FSWrite(h,(uint8_t *)start,HEADER) == HEADER;
    return FSClose(h) >= 0 && ok;
}

// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      upd765.c
//      Purpose :   uPD765 : the disk controller, and the disks (.dsk) in its drives.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      Disks turn at their real speed, and each byte comes at its own time. If the CPU isn't ready for one, the command ends, as it
//      does in the real one. An Amstrad never tells it to stop, so every read or write ends with "end of cylinder", which its
//      programs expect.
//
//      A .dsk file has each track's sectors with their marks, and what was wrong with them, which is how disks were protected.
//
#include <string.h>
#include "common_module.h"
#include "upd765_module.h"

#define BYTE_US         (32)
#define TRACK_BYTES     (6250)
#define TURN_US         (TRACK_BYTES * BYTE_US)
#define LATE_US         (BYTE_US + 16)                                              // The CPU has this long to use a byte.
#define HEADER          (256)                                                       // Of the file, and of each track
#define FIRST_SECTOR    (146)                                                       // Bytes from the start of the track to the first mark
#define MARK_TO_DATA    (44)                                                        // Bytes from its mark's start to its data
#define AROUND_SECTOR   (62)                                                        // All that isn't data or the gap after it
#define DEFAULT_STEP_US (12000)

#define ABNORMAL        (0x40)                                                      // Status 0
#define SEEK_ENDED      (0x20)
#define NOT_READY       (0x08)
#define END_OF_CYLINDER (0x80)                                                      // Status 1
#define DATA_ERROR      (0x20)
#define OVERRUN         (0x10)
#define NO_DATA         (0x04)
#define NOT_WRITABLE    (0x02)
#define NO_MARK         (0x01)
#define IS_DELETED      (0x40)                                                      // Status 2
#define WRONG_CYLINDER  (0x10)

enum { READ_TRACK = 2,SPECIFY,SENSE_DRIVE,WRITE_DATA,READ_DATA,RECALIBRATE,SENSE_INTERRUPT,WRITE_DELETED,READ_ID,READ_DELETED = 12,FORMAT,SEEK = 15,SCAN_EQUAL = 17,SCAN_LOW = 25,SCAN_HIGH = 29 };
static const uint8_t lengths[32] = { 1,1,9,3,2,9,9,2,1,9,2,1,9,6,1,3,1,9,1,1,1,1,1,1,1,9,1,1,1,9,1,1 };

// *******************************************************************************************
//
//                                          Disks
//
// *******************************************************************************************

/**
 * @return     Where a track is in the file, NULL if it isn't there. size is all of it.
 */
static uint8_t *_Track(const FDCDISK *d,int track,int side,int *size) {
    if (d->image == NULL || track >= d->tracks || side >= d->sides) return NULL;
    const int wanted = track * d->sides + side,each = d->image[0x32] | (d->image[0x33] << 8);
    int at = HEADER;
    if (d->isExtended) for (int i = 0;i < wanted;i++) at += d->image[0x34 + i] * 256; else at += wanted * each;
    *size = d->isExtended ? d->image[0x34 + wanted] * 256 : each;
    if (at + *size > d->size) *size = d->size - at;
    return (*size < HEADER || memcmp(d->image + at,"Track-Info",10) != 0) ? NULL : d->image + at;
}

int FDCReadTrack(const FDCDISK *d,int track,int side,FDCSECTOR *sectors) {
    int size;
    uint8_t *t = _Track(d,track,side,&size);
    if (t == NULL) return 0;
    const int count = (t[0x15] > FDC_MOST_SECTORS) ? FDC_MOST_SECTORS : t[0x15],gap = t[0x16];
    int at = HEADER,turn = FIRST_SECTOR,n = 0;
    for (;n < count;n++) {
        const uint8_t *p = t + 0x18 + n * 8;
        FDCSECTOR *s = &sectors[n];
        memcpy(s->id,p,4);
        s->status1 = p[4];s->status2 = p[5];
        s->size = 128 << ((p[3] > 8) ? 8 : p[3]);
        s->stored = d->isExtended ? p[6] | (p[7] << 8) : 128 << (t[0x14] & 7);
        if (at + s->stored > size) s->stored = (size > at) ? size - at : 0;
        s->data = t + at;s->at = turn;
        at += s->stored;
        turn += AROUND_SECTOR + ((s->stored < s->size) ? s->stored : s->size) + gap;
    }
    if (turn > TRACK_BYTES) for (int i = 0;i < n;i++) sectors[i].at = sectors[i].at * TRACK_BYTES / turn; // (Too much for a real one)
    return n;
}

bool FDCSetDisk(UPD765 *f,int drive,uint8_t *image,int size) {
    FDCDISK d = { .image = image,.size = size };
    if (image != NULL) {
        if (size < HEADER * 2) return false;
        d.isExtended = memcmp(image,"EXTENDED",8) == 0;
        if (!d.isExtended && memcmp(image,"MV - CPC",8) != 0) return false;
        d.tracks = image[0x30];d.sides = image[0x31];
        if (d.tracks == 0 || d.tracks > 102 || d.sides < 1 || d.sides > 2 || d.tracks * d.sides > HEADER - 0x34) return false;
    }
    if (f->drive == drive && f->stage != FDC_COMMAND) { f->stage = FDC_COMMAND;f->count = 0; }
    f->disk[drive] = d;
    return true;
}

// *******************************************************************************************
//
//                                    The ends of commands
//
// *******************************************************************************************

static void _Result(UPD765 *f,int count) { f->stage = FDC_RESULT;f->wanted = count;f->given = 0; }

/**
 * @brief      A command that uses the disk has ended.
 */
static void _End(UPD765 *f,uint8_t status0,uint8_t status1,uint8_t status2) {
    const uint8_t r[7] = { status0 | (f->side << 2) | (f->command[1] & 3),status1,status2,f->command[2],f->command[3],f->command[4],f->command[5] };
    memcpy(f->result,r,7);
    _Result(f,7);
}

static bool _IsReady(const UPD765 *f) { return f->isMotorOn && f->drive < FDC_DRIVES && f->disk[f->drive].image != NULL; }

// *******************************************************************************************
//
//                                      Finding sectors
//
// *******************************************************************************************

/**
 * @return     When this byte of the track is next under the head.
 */
static int64_t _When(int at,int64_t now) {
    const int64_t turn = now - now % TURN_US + (int64_t)at * BYTE_US;
    return (turn < now) ? turn + TURN_US : turn;
}

static void _LoadTrack(UPD765 *f) {
    const FDCDISK *d = &f->disk[f->drive];
    f->sectorCount = FDCReadTrack(d,f->head[f->drive],(d->sides > 1) ? f->side : 0,f->sectors);
}

/**
 * @brief      Look for the sector that the command wants. f->next is when its data starts, or when it gives up.
 */
static void _Find(UPD765 *f,int64_t now) {
    const int code = f->command[0] & 31;
    f->stage = FDC_FINDING;f->sector = -1;f->next = INT64_MAX;
    if (code == READ_TRACK) {
        if (f->order < f->sectorCount) { f->sector = f->order;f->next = _When(f->sectors[f->order].at,now) + MARK_TO_DATA * BYTE_US;return; }
    } else for (int i = 0;i < f->sectorCount;i++) {
        const FDCSECTOR *s = &f->sectors[i];
        const int64_t when = _When(s->at,now);
        if (code != READ_ID && memcmp(s->id,f->command + 2,4) != 0) continue;
        if (when < f->next) { f->next = when;f->sector = i; }
    }
    if (f->sector >= 0) f->next += MARK_TO_DATA * BYTE_US; else f->next = _When(0,now) + TURN_US;
}

/**
 * @brief      The sector isn't there. Say why.
 */
static void _NotFound(UPD765 *f) {
    uint8_t status2 = 0;
    for (int i = 0;i < f->sectorCount;i++) if (f->sectors[i].id[0] != f->command[2]) status2 = WRONG_CYLINDER;
    _End(f,ABNORMAL,(f->sectorCount == 0) ? NO_MARK : NO_DATA,(f->sectorCount == 0) ? 0 : status2);
}

// *******************************************************************************************
//
//                                    Reading and writing
//
// *******************************************************************************************

static bool _IsWrite(int code) { return code == WRITE_DATA || code == WRITE_DELETED || code == FORMAT; }

/**
 * @brief      This sector is finished. Go on to the next, unless it was the last or something was wrong.
 */
static void _SectorDone(UPD765 *f) {
    const int code = f->command[0] & 31;
    const FDCSECTOR *s = &f->sectors[f->sector];
    if (!_IsWrite(code) && code != READ_TRACK) {
        if ((s->status1 | s->status2) & DATA_ERROR) { _End(f,ABNORMAL,s->status1 & ~END_OF_CYLINDER,s->status2 & ~IS_DELETED);return; }
        const bool isOther = ((s->status2 & IS_DELETED) != 0) != (code == READ_DELETED);
        if (isOther) { _End(f,ABNORMAL,END_OF_CYLINDER,IS_DELETED);return; }        // (Not skipped, so it is the last.)
    }
    f->order++;
    if ((code == READ_TRACK) ? f->order >= f->command[6] : f->command[4] == f->command[6]) { _End(f,ABNORMAL,END_OF_CYLINDER,0);return; }
    f->command[4]++;
    _Find(f,f->next);
}

/**
 * @brief      The sector's data is under the head.
 */
static void _StartSector(UPD765 *f) {
    const int code = f->command[0] & 31;
    FDCSECTOR *s = &f->sectors[f->sector];
    if (code == READ_ID) { memcpy(f->command + 2,s->id,4);_End(f,0,0,0);return; }
    const bool isOther = ((s->status2 & IS_DELETED) != 0) != (code == READ_DELETED);
    if (isOther && (f->command[0] & 0x20) && (code == READ_DATA || code == READ_DELETED)) { // Skip it.
        if (f->command[4] == f->command[6]) { _End(f,ABNORMAL,END_OF_CYLINDER | NO_DATA,0);return; }
        f->command[4]++;_Find(f,f->next);return;
    }
    f->left = f->command[5] ? 128 << ((f->command[5] > 8) ? 8 : f->command[5]) : (f->command[8] > 128) ? 128 : f->command[8];
    f->done = 0;f->from = s->data;
    const int copies = (s->size > 0) ? s->stored / s->size : 1;
    if (copies > 1) f->from += (f->copy++ % copies) * s->size;
    f->stage = _IsWrite(code) ? FDC_WRITING : FDC_READING;
}

/**
 * @brief      Format a track, if there is room for it where it is in the file.
 */
static bool _Format(UPD765 *f) {
    FDCDISK *d = &f->disk[f->drive];
    const int count = f->command[3],each = 128 << (f->command[2] & 7);
    int size;
    uint8_t *t = _Track(d,f->head[f->drive],(d->sides > 1) ? f->side : 0,&size);
    if (t == NULL || HEADER + count * each > size) return false;
    t[0x14] = f->command[2];t[0x15] = count;t[0x16] = f->command[4];t[0x17] = f->command[5];
    memset(t + 0x18,0,HEADER - 0x18);
    for (int i = 0;i < count;i++) { memcpy(t + 0x18 + i * 8,f->format + i * 4,4);t[0x1E + i * 8] = each;t[0x1F + i * 8] = each >> 8; }
    memset(t + HEADER,f->command[5],count * each);
    d->isChanged = true;
    return true;
}

/**
 * @brief      Bring it up to date.
 */
static void _Run(UPD765 *f,int64_t now) {
    for (int i = 0;i < 4;i++) if (f->arrives[i] != 0 && now >= f->arrives[i]) { f->arrives[i] = 0;f->head[i] = f->target[i];f->isDone[i] = true; }
    while (f->stage == FDC_FINDING && now >= f->next) if (f->sector < 0) _NotFound(f); else _StartSector(f);
    if ((f->stage == FDC_READING || f->stage == FDC_WRITING) && now >= f->next + LATE_US) _End(f,ABNORMAL,OVERRUN,0);
}

// *******************************************************************************************
//
//                                         Commands
//
// *******************************************************************************************

static void _Seek(UPD765 *f,int track,int64_t now) {
    const int drive = f->command[1] & 3,steps = (track > f->head[drive]) ? track - f->head[drive] : f->head[drive] - track;
    f->target[drive] = track;f->arrives[drive] = now + 1 + (int64_t)steps * f->stepTime;
    f->isDone[drive] = false;
}

static void _SenseInterrupt(UPD765 *f) {
    for (int i = 0;i < 4;i++) {
        if (!f->isDone[i]) continue;
        f->isDone[i] = false;
        const bool isThere = i < FDC_DRIVES && f->isMotorOn && f->disk[i].image != NULL;
        f->result[0] = SEEK_ENDED | i | (isThere ? 0 : ABNORMAL | NOT_READY);f->result[1] = f->head[i];
        _Result(f,2);
        return;
    }
    f->result[0] = 0x80;
    _Result(f,1);
}

static void _SenseDrive(UPD765 *f) {
    const FDCDISK *d = (f->drive < FDC_DRIVES) ? &f->disk[f->drive] : NULL;
    const bool isReady = _IsReady(f);
    f->result[0] = (f->command[1] & 7) | (isReady ? 0x20 : 0) | (f->head[f->drive] == 0 ? 0x10 : 0) | (isReady && d->sides > 1 ? 0x08 : 0) |
                   (!isReady || d->isProtected ? 0x40 : 0);
    _Result(f,1);
}

static void _Execute(UPD765 *f,int64_t now) {
    const int code = f->command[0] & 31;
    f->count = 0;f->stage = FDC_COMMAND;
    f->drive = f->command[1] & 3;f->side = (f->command[1] >> 2) & 1;
    switch (code) {
        case SPECIFY:           f->stepTime = (16 - (f->command[1] >> 4)) * 2000;return;
        case SENSE_DRIVE:       _SenseDrive(f);return;
        case SENSE_INTERRUPT:   _SenseInterrupt(f);return;
        case RECALIBRATE:       _Seek(f,0,now);return;
        case SEEK:              _Seek(f,f->command[2],now);return;
        case READ_TRACK: case READ_DATA: case READ_DELETED: case READ_ID: case WRITE_DATA: case WRITE_DELETED: case FORMAT:
            if (!_IsReady(f)) { _End(f,ABNORMAL | NOT_READY,0,0);return; }
            if (_IsWrite(code) && f->disk[f->drive].isProtected) { _End(f,ABNORMAL,NOT_WRITABLE,0);return; }
            f->order = 0;
            _LoadTrack(f);
            if (code == FORMAT) {                                                   // Four bytes for each sector, from the CPU
                f->stage = FDC_WRITING;f->from = f->format;f->done = 0;f->left = f->command[3] * 4;f->next = _When(0,now) + FIRST_SECTOR * BYTE_US;
                if (f->command[3] == 0 || f->command[3] > FDC_MOST_SECTORS) _End(f,ABNORMAL,NO_MARK,0);
                return;
            }
            _Find(f,now);
            return;
        default:                f->result[0] = 0x80;_Result(f,1);return;            // There is no such command, or it is a scan.
    }
}

// *******************************************************************************************
//
//                                         Registers
//
// *******************************************************************************************

void FDCReset(UPD765 *f) {
    FDCDISK disks[FDC_DRIVES];
    memcpy(disks,f->disk,sizeof(disks));
    memset(f,0,sizeof(*f));
    memcpy(f->disk,disks,sizeof(disks));
    f->stepTime = DEFAULT_STEP_US;
}

void FDCSetMotor(UPD765 *f,bool on,int64_t now) { _Run(f,now);f->isMotorOn = on; }
bool FDCIsBusy(const UPD765 *f) { return f->stage != FDC_COMMAND || f->isMotorOn; }

static uint8_t _Status(const UPD765 *f,int64_t now) {
    uint8_t s = 0;
    for (int i = 0;i < 4;i++) if (f->arrives[i] != 0) s |= 1 << i;
    switch (f->stage) {
        case FDC_COMMAND:   return s | 0x80 | (f->count > 0 ? 0x10 : 0);
        case FDC_FINDING:   return s | 0x30 | (_IsWrite(f->command[0] & 31) ? 0 : 0x40);
        case FDC_READING:   return s | 0x70 | (now >= f->next ? 0x80 : 0);
        case FDC_WRITING:   return s | 0x30 | (now >= f->next ? 0x80 : 0);
        default:            return s | 0xD0;
    }
}

static uint8_t _ReadData(UPD765 *f,int64_t now) {
    if (f->stage == FDC_RESULT) {
        const uint8_t d = f->result[f->given];
        if (++f->given >= f->wanted) { f->stage = FDC_COMMAND;f->count = 0; }
        return d;
    }
    if (f->stage != FDC_READING || now < f->next) return 0xFF;
    const FDCSECTOR *s = &f->sectors[f->sector];
    const uint8_t d = (f->from + f->done < s->data + s->stored) ? f->from[f->done] : 0x4E; // (More than there is : the gap)
    f->next += BYTE_US;f->done++;
    if (--f->left == 0) _SectorDone(f);
    return d;
}

uint8_t FDCRead(UPD765 *f,int reg,int64_t now) {
    _Run(f,now);
    return (reg == 0) ? _Status(f,now) : _ReadData(f,now);
}

void FDCWrite(UPD765 *f,uint8_t d,int64_t now) {
    _Run(f,now);
    if (f->stage == FDC_COMMAND) {
        f->command[f->count++] = d;
        if (f->count >= lengths[f->command[0] & 31]) _Execute(f,now);
        return;
    }
    if (f->stage != FDC_WRITING || now < f->next) return;
    const bool isFormat = (f->command[0] & 31) == FORMAT;
    FDCSECTOR *s = &f->sectors[f->sector];
    if (isFormat) f->format[f->done] = d;
    else if (f->from + f->done < s->data + s->stored) { f->from[f->done] = d;f->disk[f->drive].isChanged = true; }
    f->next += BYTE_US;f->done++;
    if (--f->left > 0) return;
    if (isFormat) { if (_Format(f)) _End(f,0,0,0); else _End(f,ABNORMAL,NOT_WRITABLE,0); } else _SectorDone(f);
}

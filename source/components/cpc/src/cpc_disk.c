// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_disk.c
//      Purpose :   The files that are disks, and what to type to start one.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      A .dsk file is kept whole in memory, and the controller uses it there. A second after the last of anything that is
//      written, all of it is saved.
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

#define MOST_DATA       (1024 * 1024)
#define SAVE_AFTER      (CPC_CLOCK)
#define ENTRY           (32)                                                        // Of the catalogue
#define NAME            (8)
#define TYPE            (3)

static char where[CPC_DRIVES][FS_MAXFILENAMESIZE+1];
static int64_t lastUsed = 0;

const char *DSKWhere(int drive) { return where[drive]; }

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static void _Save(int drive) {
    FDCDISK *d = &cpc.fdc.disk[drive];
    if (d->image == NULL || !d->isChanged) return;
    d->isChanged = false;
    int32_t h = STGIsAvailable() ? FSOpenMode(where[drive],FSMODE_CREATE | FSMODE_WRITE) : -1;
    bool ok = h >= 0 && FSWrite(h,d->image,d->size) == d->size;
    if (h >= 0) ok = FSClose(h) >= 0 && ok;
    if (!ok) { LOG("Can't write to %s",where[drive]);d->isProtected = true; }
}

bool DSKInsertData(int drive,const char *name,const uint8_t *data,int size) {
    uint8_t *image = NULL;
    _Save(drive);
    uint8_t *old = cpc.fdc.disk[drive].image;
    if (name[0] != '\0') {
        image = (size > 0 && size <= MOST_DATA) ? _Allocate(size) : NULL;
        if (image == NULL) return false;
        memcpy(image,data,size);
    }
    if (!FDCSetDisk(&cpc.fdc,drive,image,image == NULL ? 0 : size)) { free(image);return false; }
    free(old);
    snprintf(where[drive],sizeof(where[drive]),"%s",name);
    return true;
}

bool DSKInsert(int drive,const char *name) {
    if (name[0] == '\0') return DSKInsertData(drive,"",NULL,0);
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_DATA) ? _Allocate(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    const bool isIn = ok && DSKInsertData(drive,name,data,size);
    free(data);
    FSOBJECTINFO info;
    if (isIn && FSStatus((char *)name,&info) == 0 && info.isProtected) cpc.fdc.disk[drive].isProtected = true;
    return isIn;
}

#define NEW_TRACKS      (40)
#define NEW_SECTORS     (9)
#define SECTOR          (512)
#define PART            (256)                                                       // The file's header, and each track's
#define NEW_TRACK       (PART + NEW_SECTORS * SECTOR)

/**
 * @brief      Make an empty disk's file, formatted for data as AMSDOS's own is : 178K.
 */
bool DSKCreate(const char *name) {
    static const uint8_t order[NEW_SECTORS] = { 1,6,2,7,3,8,4,9,5 };
    uint8_t *track = malloc(NEW_TRACK);
    int32_t h = (STGIsAvailable() && track != NULL) ? FSOpenMode((char *)name,FSMODE_CREATE | FSMODE_WRITE) : -1;
    if (h < 0) { free(track);return false; }
    memset(track,0,PART);
    strcpy((char *)track,"MV - CPCEMU Disk-File\r\nDisk-Info\r\n");
    track[0x30] = NEW_TRACKS;track[0x31] = 1;track[0x32] = NEW_TRACK & 0xFF;track[0x33] = NEW_TRACK >> 8;
    bool ok = FSWrite(h,track,PART) == PART;
    for (int t = 0;t < NEW_TRACKS && ok;t++) {
        memset(track,0,PART);
        memset(track + PART,0xE5,NEW_SECTORS * SECTOR);
        strcpy((char *)track,"Track-Info\r\n");
        track[0x10] = t;track[0x14] = 2;track[0x15] = NEW_SECTORS;track[0x16] = 0x4E;track[0x17] = 0xE5;
        for (int i = 0;i < NEW_SECTORS;i++) {
            uint8_t *s = track + 0x18 + i * 8;
            s[0] = t;s[2] = 0xC0 + order[i];s[3] = 2;
        }
        ok = FSWrite(h,track,NEW_TRACK) == NEW_TRACK;
    }
    free(track);
    return FSClose(h) >= 0 && ok;
}

void DSKReset(void) {
    for (int i = 0;i < CPC_DRIVES;i++) _Save(i);
    FDCReset(&cpc.fdc);
}

void DSKUpdate(void) {
    if (FDCIsBusy(&cpc.fdc)) { lastUsed = CPCClock();return; }
    if (lastUsed == 0 || CPCClock() - lastUsed < SAVE_AFTER) return;
    lastUsed = 0;
    for (int i = 0;i < CPC_DRIVES;i++) _Save(i);
}

// *******************************************************************************************
//
//                                    What to type to start it
//
// *******************************************************************************************

/**
 * @return     How likely this file is to be what starts the disk. 0 is not at all.
 */
static int _Score(const char *name,const char *type,bool isHidden,int parts) {
    static const char *names[] = { "DISC","DISK","-","MENU","START","LOADER","LOAD","GAME" };
    int score = (strcmp(type,"BAS") == 0) ? 40 : (type[0] == '\0') ? 30 : (strcmp(type,"BIN") == 0) ? 20 : 0;
    if (score == 0) return 0;
    for (int i = 0;i < (int)(sizeof(names) / sizeof(names[0]));i++) if (strcmp(name,names[i]) == 0) score += 60 - i * 4;
    if (parts < 32) score += 12;                                                    // The small ones load the others.
    return isHidden ? score / 2 : score;
}

/**
 * @brief      Is this a machine code file with nowhere to start ? Its header says, in the first sector of its first block of 1K.
 */
static bool _IsData(const FDCDISK *d,int track,int first,int block) {
    static FDCSECTOR sectors[FDC_MOST_SECTORS];
    const int n = block * 2,count = FDCReadTrack(d,track + n / 9,0,sectors);
    for (int i = 0;i < count;i++) {
        const uint8_t *h = sectors[i].data;
        if (sectors[i].id[2] != first + n % 9 || sectors[i].stored < 128) continue;
        return (h[18] & 0x0E) == 2 && h[26] == 0 && h[27] == 0;
    }
    return false;
}

static void _Trim(char *to,const uint8_t *from,int count) {
    for (int i = 0;i < count;i++) to[i] = from[i] & 0x7F;
    to[count] = '\0';
    for (int i = count - 1;i >= 0 && to[i] == ' ';i--) to[i] = '\0';
}

const char *DSKCommand(void) {
    static char command[32];
    static FDCSECTOR sectors[FDC_MOST_SECTORS];
    const FDCDISK *d = &cpc.fdc.disk[0];
    int first = 0xFF,best = 0;
    int count = FDCReadTrack(d,0,0,sectors);
    for (int i = 0;i < count;i++) if (sectors[i].id[2] < first) first = sectors[i].id[2];
    const int track = ((first & 0xC0) == 0x40) ? 2 : (first < 0x40) ? 1 : 0;        // A system disk's catalogue is after CP/M, and an IBM's after a track
    if (track != 0) count = FDCReadTrack(d,track,0,sectors);
    strcpy(command,"|CPM\n");
    for (int i = 0;i < count;i++) {
        const int n = sectors[i].id[2] - first;
        if (n < 0 || n > 3) continue;
        for (int at = 0;at + ENTRY <= sectors[i].stored;at += ENTRY) {
            const uint8_t *e = sectors[i].data + at;
            char name[NAME + 1],type[TYPE + 1];
            if (e[0] != 0 || e[12] != 0 || (e[1] & 0x7F) <= ' ') continue;          // Not a file of user 0's, or not the first part of one
            _Trim(name,e + 1,NAME);_Trim(type,e + 1 + NAME,TYPE);
            int score = _Score(name,type,(e[NAME + 2] & 0x80) != 0,e[15]);
            if (score > 0 && strcmp(type,"BAS") != 0 && _IsData(d,track,first,e[16])) score = 1;
            if (score <= best) continue;
            best = score;
            snprintf(command,sizeof(command),"RUN\"%s%s%s\n",name,type[0] ? "." : "",type);
        }
    }
    return command;
}

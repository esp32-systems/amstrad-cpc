// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      upd765_module.h
//      Purpose :   uPD765 : the disk controller, and the disks (.dsk) in its drives.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once
#include <stdint.h>
#include <stdbool.h>

#define FDC_DRIVES      (2)
#define FDC_MOST_SECTORS (29)                                                       // In a track : all that a .dsk can say

typedef struct {                                                                    // A disk : NULL image for none
    uint8_t *image;                                                                 // The whole .dsk file
    int size,tracks,sides;
    bool isExtended,isProtected,isChanged;
} FDCDISK;

typedef struct {
    uint8_t id[4];                                                                  // Track, side, number and size, as its mark says
    uint8_t status1,status2;                                                        // What was wrong with it
    uint8_t *data;
    int size,stored;                                                                // stored can be several copies, for a sector that is never the same twice
    int at;                                                                         // Bytes from the start of the track to its mark
} FDCSECTOR;

typedef enum { FDC_COMMAND,FDC_FINDING,FDC_READING,FDC_WRITING,FDC_RESULT } FDCSTAGE;

typedef struct {
    FDCDISK disk[FDC_DRIVES];
    int head[4];                                                                    // The track each is at
    int target[4];
    int64_t arrives[4];                                                             // When a seek ends, 0 for none
    bool isDone[4];                                                                 // A seek has, and hasn't been asked about
    bool isMotorOn;
    FDCSTAGE stage;
    uint8_t command[9],result[7];
    int count,wanted,given;                                                         // Bytes of the command, or of the result
    int drive,side;
    uint8_t status0,status1,status2;
    int stepTime;                                                                   // Microseconds
    FDCSECTOR sectors[FDC_MOST_SECTORS];                                            // Of the track that the command is on
    int sectorCount,sector;                                                         // -1 : it wasn't found
    int order;                                                                      // Of the next one, when reading a whole track
    int64_t next;                                                                   // When something next happens
    uint8_t *from;
    int left,done;                                                                  // Bytes of this sector
    int copy;                                                                       // Which of several is next
    uint8_t format[FDC_MOST_SECTORS * 4];
} UPD765;

bool FDCSetDisk(UPD765 *f,int drive,uint8_t *image,int size);                       // false if it isn't a .dsk. NULL takes it out. It uses the image where it is
void FDCReset(UPD765 *f);                                                           // The disks stay
void FDCSetMotor(UPD765 *f,bool on,int64_t now);                                    // All of them. now is in microseconds
uint8_t FDCRead(UPD765 *f,int reg,int64_t now);                                     // 0 status, 1 data
void FDCWrite(UPD765 *f,uint8_t d,int64_t now);
bool FDCIsBusy(const UPD765 *f);
int FDCReadTrack(const FDCDISK *d,int track,int side,FDCSECTOR *sectors);           // How many there are

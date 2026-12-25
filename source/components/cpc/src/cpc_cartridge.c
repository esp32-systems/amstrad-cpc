// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_cartridge.c
//      Purpose :   The Plus's cartridges (.cpr).
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

//      The file is a RIFF one. Each part of it called "cb00" to "cb31" is a bank of 16K, or less.
//
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include "common_module.h"
#include "storage_module.h"
#include "cpc_machine.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define BANK            (0x4000)
#define BANKS           (32)
#define MOST_SIZE       (BANKS * (BANK + 8) + 64)

typedef struct { uint8_t *data;int banks; } CARTRIDGE;                              // banks is a power of 2
static CARTRIDGE usual,own;
static char where[FS_MAXFILENAMESIZE+1];

const char *CRTWhere(void) { return where; }

static void *_Allocate(int size) {
    #ifdef RUNTIME
    return malloc(size);
    #else
    return heap_caps_malloc(size,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #endif
}

static uint32_t _Long(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

static bool _Read(CARTRIDGE *c,const uint8_t *data,int size) {
    if (size < 20 || memcmp(data,"RIFF",4) != 0 || strncasecmp((const char *)data + 8,"AMS!",4) != 0) return false;
    int most = -1;
    CARTRIDGE new = { _Allocate(BANKS * BANK),1 };
    if (new.data == NULL) return false;
    memset(new.data,0xFF,BANKS * BANK);
    for (int at = 12;at + 8 <= size;) {
        const uint32_t length = _Long(data + at + 4);
        if (length > (uint32_t)(size - at - 8)) break;
        const int n = (data[at + 2] - '0') * 10 + data[at + 3] - '0';
        if (data[at] == 'c' && data[at + 1] == 'b' && n >= 0 && n < BANKS) {
            memcpy(new.data + n * BANK,data + at + 8,(length > BANK) ? BANK : length);
            if (n > most) most = n;
        }
        at += 8 + length + (length & 1);
    }
    if (most < 0) { free(new.data);return false; }
    while (new.banks <= most) new.banks *= 2;
    free(c->data);
    *c = new;
    return true;
}

void CRTSetUsual(const uint8_t *data,int size) { if (!_Read(&usual,data,size)) LOG("That isn't a cartridge"); }

bool CRTInsertData(const char *name,const uint8_t *data,int size) {
    if (name[0] == '\0') { free(own.data);own.data = NULL; }
    else if (!_Read(&own,data,size)) return false;
    snprintf(where,sizeof(where),"%s",name);
    if (CPCGetModel() == cpc.model && CPCIsPlus() && CRTBank(0) != NULL) CPCReset(); // (The old one's memory has gone.)
    return true;
}

bool CRTInsert(const char *name) {
    if (name[0] == '\0') return CRTInsertData("",NULL,0);
    int32_t h = STGIsAvailable() ? FSOpenMode((char *)name,FSMODE_READ) : -1;
    if (h < 0) return false;
    const int32_t size = FSSize(h);
    uint8_t *data = (size > 0 && size <= MOST_SIZE) ? _Allocate(size) : NULL;
    const bool ok = data != NULL && FSRead(h,data,size) == size;
    FSClose(h);
    const bool isIn = ok && CRTInsertData(name,data,size);
    free(data);
    return isIn;
}

const uint8_t *KEEPINRAM(CRTBank)(int n) {
    const CARTRIDGE *c = (own.data != NULL) ? &own : &usual;
    return (c->data == NULL) ? NULL : c->data + (n & (c->banks - 1)) * BANK;
}

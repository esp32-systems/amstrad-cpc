// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      fdctest.c
//      Purpose :   Tests the disk controller : finding, reading, writing, and disks that are odd.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "upd765_module.h"

static int failed = 0;
static void _Check(const char *what,bool ok) { printf("%-72s %s\n",what,ok ? "ok" : "WRONG");if (!ok) failed++; }

static uint8_t image[256 + 3 * 0x1500];
static UPD765 f;
static int64_t now = 0;
static uint8_t r[7];

static void _Make(void) {                                                           // Three tracks of nine sectors, as an Amstrad formats them
    memset(image,0,sizeof(image));
    memcpy(image,"EXTENDED CPC DSK File",21);
    image[0x30] = 3;image[0x31] = 1;
    for (int t = 0;t < 3;t++) {
        uint8_t *p = image + 256 + t * 0x1300;
        image[0x34 + t] = 0x13;
        memcpy(p,"Track-Info\r\n",12);
        p[0x10] = t;p[0x14] = 2;p[0x15] = 9;p[0x16] = 0x4E;p[0x17] = 0xE5;
        for (int s = 0;s < 9;s++) {
            uint8_t *i = p + 0x18 + s * 8;
            i[0] = t;i[2] = 0xC1 + s;i[3] = 2;i[7] = 2;
            for (int b = 0;b < 512;b++) p[256 + s * 512 + b] = b + s * 7 + t;
        }
    }
    FDCReset(&f);
    FDCSetDisk(&f,0,image,sizeof(image));FDCSetMotor(&f,true,now);
}

static uint8_t _Status(void) { now += 4;return FDCRead(&f,0,now); }

static void _Command(const uint8_t *c,int count) {
    for (int i = 0;i < count;i++) { while ((_Status() & 0xC0) != 0x80 && now < INT64_MAX / 2) { }now += 4;FDCWrite(&f,c[i],now); }
}

/**
 * @brief      The rest of a command : its bytes, then its result.
 *
 * @param[in]  most  Stop using the bytes after so many
 *
 * @return     How many there were.
 */
static int _Finish(uint8_t *bytes,bool isWrite,int most) {
    int n = 0,given = 0;
    const int64_t from = now;
    while (now - from < 3000000) {
        const uint8_t s = _Status();
        if (!(s & 0x80)) continue;
        if (!(s & 0x20)) { if (!(s & 0x40)) break;now += 4;const uint8_t d = FDCRead(&f,1,now);if (given < 7) r[given++] = d;continue; }
        if (n >= most) continue;
        now += 4;
        if (isWrite) FDCWrite(&f,bytes[n++],now); else bytes[n++] = FDCRead(&f,1,now);
    }
    return n;
}

static int _Sectors(int code,int track,int from,int to,uint8_t *bytes,int most) {
    const uint8_t c[9] = { code,0,track,0,from,2,to,0x2A,0xFF };
    _Command(c,9);
    return _Finish(bytes,(code & 31) == 5,most);
}

static void _Seek(int track) {
    const uint8_t c[3] = { 0x0F,0,track },sense = 8;
    _Command(c,3);
    do { now += 1000;_Command(&sense,1);_Finish(NULL,false,0); } while (!(r[0] & 0x20));
}

static bool _IsRight(const uint8_t *b,int track,int sector) {
    for (int i = 0;i < 512;i++) if (b[i] != (uint8_t)(i + sector * 7 + track)) return false;
    return true;
}

int main(void) {
    static uint8_t b[20000];
    _Make();
    _Check("It is ready for a command",(_Status() & 0xF0) == 0x80);
    const int64_t before = now;
    _Seek(2);
    _Check("A seek ends, and says which track",r[1] == 2 && f.head[0] == 2);
    _Check("It takes 12ms for each track",now - before >= 24000 && now - before < 30000);
    int n = _Sectors(0x46,2,0xC3,0xC3,b,20000);
    _Check("A sector is read",n == 512 && _IsRight(b,2,2));
    _Check("It ends with end of cylinder",r[0] == 0x40 && r[1] == 0x80 && r[2] == 0 && r[5] == 0xC3);
    n = _Sectors(0x46,2,0xC1,0xC9,b,20000);
    _Check("Nine are read by one command",n == 9 * 512 && _IsRight(b,2,0) && _IsRight(b + 8 * 512,2,8));
    n = _Sectors(0x46,2,0xD1,0xD1,b,20000);
    _Check("One that isn't there is no data",n == 0 && r[0] == 0x40 && r[1] == 0x04);
    n = _Sectors(0x46,1,0xC1,0xC1,b,20000);
    _Check("One of another track is the wrong cylinder",n == 0 && r[1] == 0x04 && r[2] == 0x10);
    n = _Sectors(0x46,2,0xC1,0xC1,b,100);
    _Check("If the CPU stops reading, it is an overrun",n == 100 && r[1] == 0x10);
    for (int i = 0;i < 512;i++) b[i] = 255 - i;
    n = _Sectors(0x45,2,0xC5,0xC5,b,20000);
    _Check("A sector is written",n == 512 && f.disk[0].isChanged && image[256 + 2 * 0x1300 + 256 + 4 * 512 + 1] == 254);
    memset(b,0,512);_Sectors(0x46,2,0xC5,0xC5,b,20000);
    _Check("and read back",b[0] == 255 && b[511] == 0);
    f.disk[0].isProtected = true;
    n = _Sectors(0x45,2,0xC5,0xC5,b,20000);
    _Check("A protected disk isn't written to",n == 0 && r[1] == 0x02);
    f.disk[0].isProtected = false;
    image[256 + 2 * 0x1300 + 0x18 + 5] = 0x40;
    n = _Sectors(0x46,2,0xC1,0xC9,b,20000);
    _Check("A deleted sector is read, but is the last",n == 512 && r[2] == 0x40);
    n = _Sectors(0x66,2,0xC1,0xC9,b,20000);
    _Check("or is skipped, if it is asked to",n == 8 * 512 && _IsRight(b,2,1));
    image[256 + 2 * 0x1300 + 0x18 + 8 + 4] = 0x20;image[256 + 2 * 0x1300 + 0x18 + 8 + 5] = 0x20;
    n = _Sectors(0x46,2,0xC2,0xC2,b,20000);
    _Check("One with a data error says so, after its data",n == 512 && r[1] == 0x20 && r[2] == 0x20);
    const uint8_t id[2] = { 0x4A,0 };
    bool ok = true;
    uint8_t last = 0;
    for (int i = 0;i < 5;i++) { _Command(id,2);_Finish(NULL,false,0);if (i > 0) ok = ok && (r[5] == last + 1 || (last == 0xC9 && r[5] == 0xC1));last = r[5]; }
    _Check("Reading marks gives each as it passes",ok && r[3] == 2);
    const uint8_t format[6] = { 0x4D,0,2,9,0x4E,0x11 };
    for (int i = 0;i < 9;i++) { b[i * 4] = 2;b[i * 4 + 1] = 0;b[i * 4 + 2] = 0x41 + i;b[i * 4 + 3] = 2; }
    _Command(format,6);n = _Finish(b,true,20000);
    _Check("A track is formatted",n == 36 && r[0] == 0);
    n = _Sectors(0x46,2,0x44,0x44,b,20000);
    _Check("with new numbers, and filled",n == 512 && b[0] == 0x11 && b[511] == 0x11);
    FDCSetMotor(&f,false,now);
    n = _Sectors(0x46,2,0x44,0x44,b,20000);
    _Check("With the motor off it isn't ready",n == 0 && (r[0] & 0x48) == 0x48);
    printf("%d wrong\n",failed);
    return failed != 0;
}

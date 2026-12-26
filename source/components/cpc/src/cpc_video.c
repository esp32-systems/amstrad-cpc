// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cpc_video.c
//      Purpose :   The CPC's picture, on the display.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Core 0 queues each line that the gate array has drawn, as a colour's number for each pixel of mode 2. Core 1 makes them the
//      display's. The PC does it at once. A line the same as it was in the last frame isn't drawn.
//
//      Two of mode 2's pixels are three of the display's, and two lines are five. So the firmware's 640 x 200 is 960 x 500, and
//      there are 96 of border each side, and 110 above and below.
//

#include <string.h>
#include <stddef.h>
#include <stdlib.h>
#include "common_module.h"
#include "display_module.h"
#include "cpc_machine.h"
#ifndef RUNTIME
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#endif

#define WIDTH           (PIC_PIXELS * 3 / 2)
#define LEFT            ((DSP_WIDTH - WIDTH) / 2 * DSP_BYTES_PER_PIXEL)

static volatile bool redraw = true;                                                 // The next frame, all of it
static struct {                                                                     // Each line that is there :
    uint32_t a,b;                                                                   // a checksum of its pixels,
    uint32_t used[PIC_COLOURS / 32];                                                // which colours they use,
    uint32_t colours;                                                               // and a checksum of those
} seen[PIC_LINES];

static void *_Allocate(int size,bool internal) {
    #ifdef RUNTIME
    return calloc(1,size);
    #else
    return heap_caps_calloc(1,size,MALLOC_CAP_8BIT | (internal ? MALLOC_CAP_INTERNAL : MALLOC_CAP_SPIRAM));
    #endif
}

#define TURN(x,n)       (((x) << (n)) | ((x) >> (32 - (n))))                        // A multiply only changes the bits above it

/**
 * @brief      Is it not what is there already ? Comparing it with a copy would take twice as long, as they are both off the chip.
 *             A change of a colour that it doesn't use is nothing : BASIC has two that always flash.
 */
static bool KEEPINRAM(_IsNew)(const CPCLINE *l) {
    typeof(seen[0]) *was = &seen[l->line];
    uint32_t a = 0,b = 1;
    const uint32_t *p = (const uint32_t *)l->pixels;
    _Static_assert(offsetof(CPCLINE,pixels) % 4 == 0 && PIC_PIXELS % 4 == 0,"They are words");
    for (int i = 0;i < PIC_PIXELS / 4;i++) { a = TURN(a ^ p[i],13) * 0x9E3779B1u;b = TURN(b ^ p[i],17) * 0x85EBCA6Bu; }
    const bool isMoved = was->a != a || was->b != b;
    if (isMoved) {
        was->a = a;was->b = b;
        memset(was->used,0,sizeof(was->used));
        for (int i = 0;i < PIC_PIXELS;i++) was->used[l->pixels[i] >> 5] |= 1u << (l->pixels[i] & 31);
    }
    uint32_t c = 0;
    for (int i = 0;i < PIC_COLOURS / 32;i++)
        for (uint32_t u = was->used[i];u != 0;u &= u - 1) c = TURN(c ^ l->colours[i * 32 + __builtin_ctz(u)],13) * 0x9E3779B1u;
    const bool isNew = isMoved || was->colours != c;
    was->colours = c;
    return isNew;
}

/**
 * @brief      Draw a line, if it isn't what is there already. Four pixels of the display are three words.
 */
static void KEEPINRAM(_Do)(const CPCLINE *l) {
    static bool all = false;
    if (l->line == 0) { all = redraw;redraw = false; }
    const bool isNew = _IsNew(l);
    if (!all && !isNew) return;
    uint8_t *buffer = DSPRowBuffer();
    uint32_t *to = (uint32_t *)(buffer + LEFT);
    const uint8_t *p = l->pixels;
    static uint32_t colours[PIC_COLOURS];
    for (int i = 0;i < l->count;i++) { const uint32_t c = l->colours[i];colours[i] = (((c & 0xF00) << 8) | ((c & 0xF0) << 4) | (c & 15)) * 17; }
    for (int x = 0;x < WIDTH;x += 12,to += 9) {
        uint32_t o[12];
        for (int i = 0;i < 12;i += 3,p += 2) {
            const uint32_t a = colours[p[0]],b = colours[p[1]];
            o[i] = a;o[i + 2] = b;o[i + 1] = (a == b) ? a : ((a >> 1) & 0x7F7F7F) + ((b >> 1) & 0x7F7F7F);
        }
        for (int i = 0;i < 3;i++) {
            const uint32_t a = o[i*4],b = o[i*4+1],c = o[i*4+2],d = o[i*4+3];
            to[i*3] = a | (b << 24);to[i*3+1] = (b >> 8) | (c << 16);to[i*3+2] = (c >> 16) | (d << 8);
        }
    }
    const int top = l->line * 5 / 2;
    DSPRowOutput(buffer,LEFT,WIDTH * DSP_BYTES_PER_PIXEL,top,(l->line + 1) * 5 / 2 - top);
}

// *******************************************************************************************
//
//                                          The queue
//
// *******************************************************************************************

#ifdef RUNTIME

static bool _QueueInitialise(void) { return true; }
void VIDLine(const CPCLINE *l) { _Do(l); }
bool VIDReady(void) { return true; }
void VIDFlush(void) { }
void VIDFrame(void) { }

#else

#define JOBS            (256)                                                       // More than a frame, and a power of 2
#define MOST_LEFT       (64)                                                        // Of the last frame, for another to be drawn
#define WAKE_AT         (8)                                                         // Waking the task costs more than queueing.
#define VIDEO_CORE      (1)
#define VIDEO_PRIORITY  (3)                                                         // Below the sound's and USB's

static CPCLINE *jobs;
static uint32_t added = 0,taken = 0;                                                // Ever
static bool sleeping = false;
static TaskHandle_t task = NULL;

#define GET(v)      __atomic_load_n(&(v),__ATOMIC_SEQ_CST)
#define SET(v,n)    __atomic_store_n(&(v),n,__ATOMIC_SEQ_CST)

static void KEEPINRAM(_Task)(void *arg) {
    while (true) {
        while (taken != GET(added)) { _Do(&jobs[taken % JOBS]);SET(taken,taken + 1); }
        SET(sleeping,true);                                                         // None : sleep, unless one came just now
        if (taken == GET(added)) ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        SET(sleeping,false);
    }
}

static void KEEPINRAM(_Wake)(void) { if (GET(sleeping)) xTaskNotifyGive(task); }

void KEEPINRAM(VIDLine)(const CPCLINE *l) {
    if (added - GET(taken) >= JOBS) { _Wake();while (added - GET(taken) >= JOBS) { } }
    jobs[added % JOBS] = *l;
    SET(added,added + 1);
    if (l->line == PIC_LINES - 1 || added - GET(taken) >= WAKE_AT) _Wake();
}

/**
 * @brief      The end of a frame : draw what is left. A short one has no last line to wake the task.
 */
void KEEPINRAM(VIDFrame)(void) { if (GET(taken) != added) _Wake(); }

/**
 * @return     true if another frame can be drawn, as nearly all of the last one is.
 */
bool KEEPINRAM(VIDReady)(void) { return added - GET(taken) < MOST_LEFT; }

/**
 * @brief      Wait until everything queued is drawn, as the frame buffer is wanted.
 */
void VIDFlush(void) {
    if (xTaskGetCurrentTaskHandle() == task) return;                                // (It is the drawing that wants it.)
    _Wake();
    while (GET(taken) != added) vTaskDelay(1);
}

static bool _QueueInitialise(void) {
    jobs = _Allocate(JOBS * sizeof(CPCLINE),false);
    if (jobs == NULL) return false;
    xTaskCreatePinnedToCore(_Task,"video",4096,NULL,VIDEO_PRIORITY,&task,VIDEO_CORE);
    DSPSetWait(VIDFlush);
    return true;
}

#endif

bool VIDInitialise(void) { return _QueueInitialise(); }

void VIDRedraw(void) { redraw = true; }

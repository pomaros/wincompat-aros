/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * /dev/aros-display: Wine's AROS user driver (in win32u) shows its windows
 * as borderless Intuition windows on the Workbench screen. Each open is one
 * guest process. The driver writes fixed 32-byte commands (FLUSH is followed
 * by the dirty pixels, BGRA rows); it reads 24-byte input events and the
 * wineserver polls the descriptor to wake the message queue. */
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/cybergraphics.h>
#include <intuition/intuition.h>
#include <cybergraphx/cybergraphics.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Library *CyberGfxBase;
int display_trace = 1;

enum { DCMD_POS = 2, DCMD_SHOW = 3, DCMD_DESTROY = 4, DCMD_FLUSH = 5, DCMD_SCREEN = 7 };
enum { DEV_KEY = 1, DEV_MOVE = 2, DEV_BUTTON = 3, DEV_ACTIVE = 4, DEV_CLOSE = 5 };

struct cmd { uint32_t op, hwnd; int32_t x, y, w, h; uint32_t stride, flags; };
struct ev { uint32_t type, hwnd; int32_t x, y; uint32_t code, flags; };

struct dwin {
    struct dwin *next;
    uint32_t hwnd;
    int32_t x, y, w, h;
    int visible;
    struct Window *win;
};
struct display {
    struct display *next;
    struct dwin *wins;
    struct ev *q;
    size_t qhead, qcount, qcap;
    int pid;
};
static struct display *displays;
static int display_ready = -1;

static int display_open_libs(void)
{
    if (display_ready >= 0) return display_ready;
    IntuitionBase = (struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library", 39);
    GfxBase = (struct GfxBase *)OpenLibrary((CONST_STRPTR)"graphics.library", 39);
    CyberGfxBase = OpenLibrary((CONST_STRPTR)"cybergraphics.library", 0);
    display_ready = IntuitionBase && GfxBase && CyberGfxBase;
    if (!display_ready) LOG("[LX] display libraries unavailable\n");
    return display_ready;
}

void *display_new(int pid)
{
    if (!display_open_libs()) return NULL;
    struct display *d = calloc(1, sizeof(*d));
    if (!d) return NULL;
    d->pid = pid;
    d->next = displays;
    displays = d;
    return d;
}

static void push(struct display *d, const struct ev *e)
{
    if (d->qcount == d->qcap) {
        size_t cap = d->qcap ? d->qcap * 2 : 64;
        struct ev *n = malloc(cap * sizeof(*n));
        if (!n) return;
        for (size_t i = 0; i < d->qcount; ++i) n[i] = d->q[(d->qhead + i) % d->qcap];
        free(d->q);
        d->q = n; d->qcap = cap; d->qhead = 0;
    }
    d->q[(d->qhead + d->qcount++) % d->qcap] = *e;
    changed();
}

static void close_native(struct dwin *w)
{
    if (!w->win) return;
    struct IntuiMessage *m;
    while ((m = (struct IntuiMessage *)GetMsg(w->win->UserPort))) ReplyMsg(&m->ExecMessage);
    CloseWindow(w->win);
    w->win = NULL;
}

void display_release(void *opaque)
{
    struct display *d = opaque;
    if (!d) return;
    while (d->wins) { struct dwin *w = d->wins; d->wins = w->next; close_native(w); free(w); }
    for (struct display **l = &displays; *l; l = &(*l)->next) if (*l == d) { *l = d->next; break; }
    free(d->q);
    free(d);
}

static struct dwin *find_win(struct display *d, uint32_t hwnd, int create)
{
    for (struct dwin *w = d->wins; w; w = w->next) if (w->hwnd == hwnd) return w;
    if (!create) return NULL;
    struct dwin *w = calloc(1, sizeof(*w));
    if (!w) return NULL;
    w->hwnd = hwnd;
    w->next = d->wins;
    d->wins = w;
    return w;
}

static void sync_native(struct dwin *w)
{
    if (!w->visible || w->w <= 0 || w->h <= 0) { close_native(w); return; }
    if (!w->win) {
        w->win = OpenWindowTags(NULL,
            WA_Left, w->x, WA_Top, w->y, WA_Width, w->w, WA_Height, w->h,
            WA_Borderless, TRUE, WA_RMBTrap, TRUE, WA_ReportMouse, TRUE, WA_Activate, TRUE,
            WA_IDCMP, IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_ACTIVEWINDOW,
            TAG_DONE);
        if (!w->win) LOG("[LX] display: window %x %dx%d at %d,%d failed\n", w->hwnd, w->w, w->h, w->x, w->y);
        return;
    }
    if (w->win->LeftEdge != w->x || w->win->TopEdge != w->y || w->win->Width != w->w || w->win->Height != w->h)
        ChangeWindowBox(w->win, w->x, w->y, w->w, w->h);
}

/* Commands from the driver. Returns bytes consumed, or -EINVAL. */
long display_write(void *opaque, const unsigned char *buf, size_t n)
{
    struct display *d = opaque;
    size_t used = 0;
    while (n - used >= sizeof(struct cmd)) {
        struct cmd c;
        memcpy(&c, buf + used, sizeof(c));
        used += sizeof(c);
        struct dwin *w = find_win(d, c.hwnd, c.op == DCMD_POS || c.op == DCMD_SHOW);
        switch (c.op) {
        case DCMD_POS:
            if (w) { w->x = c.x; w->y = c.y; w->w = c.w; w->h = c.h; sync_native(w); }
            break;
        case DCMD_SHOW:
            if (w) { w->visible = c.flags; sync_native(w); }
            break;
        case DCMD_DESTROY:
            if (w) {
                close_native(w);
                for (struct dwin **l = &d->wins; *l; l = &(*l)->next) if (*l == w) { *l = w->next; break; }
                free(w);
            }
            break;
        case DCMD_FLUSH: {
            size_t bytes = (size_t)c.stride * (size_t)(c.h > 0 ? c.h : 0);
            if (n - used < bytes) return -22;
            if (w && w->win && c.w > 0 && c.h > 0)
                WritePixelArray((APTR)(buf + used), 0, 0, c.stride, w->win->RPort, c.x, c.y, c.w, c.h, RECTFMT_BGRA32);
            used += bytes;
            break;
        }
        default:
            break;
        }
    }
    return (long)used;
}

long display_read(void *opaque, unsigned char *buf, size_t n)
{
    struct display *d = opaque;
    size_t got = 0;
    while (d->qcount && n - got >= sizeof(struct ev)) {
        memcpy(buf + got, &d->q[d->qhead], sizeof(struct ev));
        if (display_trace && d->q[d->qhead].type == DEV_BUTTON)
            logf_("[LX] display read button %u flags %u\n", d->q[d->qhead].code, d->q[d->qhead].flags);
        d->qhead = (d->qhead + 1) % d->qcap;
        --d->qcount;
        got += sizeof(struct ev);
    }
    return got ? (long)got : -11; /* EAGAIN */
}

unsigned display_poll(void *opaque)
{
    struct display *d = opaque;
    return (d && d->qcount ? 1 : 0) | 4; /* POLLIN, POLLOUT */
}

/* AROS raw key -> Windows (virtual key, scan code) */
static const uint16_t rawkey_map[128][2] = {
    [0x00] = {0xC0, 0x29}, [0x01] = {'1', 0x02}, [0x02] = {'2', 0x03}, [0x03] = {'3', 0x04}, [0x04] = {'4', 0x05},
    [0x05] = {'5', 0x06}, [0x06] = {'6', 0x07}, [0x07] = {'7', 0x08}, [0x08] = {'8', 0x09}, [0x09] = {'9', 0x0A},
    [0x0A] = {'0', 0x0B}, [0x0B] = {0xBD, 0x0C}, [0x0C] = {0xBB, 0x0D}, [0x0D] = {0xDC, 0x2B}, [0x0F] = {0x60, 0x52},
    [0x10] = {'Q', 0x10}, [0x11] = {'W', 0x11}, [0x12] = {'E', 0x12}, [0x13] = {'R', 0x13}, [0x14] = {'T', 0x14},
    [0x15] = {'Y', 0x15}, [0x16] = {'U', 0x16}, [0x17] = {'I', 0x17}, [0x18] = {'O', 0x18}, [0x19] = {'P', 0x19},
    [0x1A] = {0xDB, 0x1A}, [0x1B] = {0xDD, 0x1B}, [0x1D] = {0x61, 0x4F}, [0x1E] = {0x62, 0x50}, [0x1F] = {0x63, 0x51},
    [0x20] = {'A', 0x1E}, [0x21] = {'S', 0x1F}, [0x22] = {'D', 0x20}, [0x23] = {'F', 0x21}, [0x24] = {'G', 0x22},
    [0x25] = {'H', 0x23}, [0x26] = {'J', 0x24}, [0x27] = {'K', 0x25}, [0x28] = {'L', 0x26}, [0x29] = {0xBA, 0x27},
    [0x2A] = {0xDE, 0x28}, [0x2B] = {0xDC, 0x2B}, [0x2D] = {0x64, 0x4B}, [0x2E] = {0x65, 0x4C}, [0x2F] = {0x66, 0x4D},
    [0x30] = {0xE2, 0x56}, [0x31] = {'Z', 0x2C}, [0x32] = {'X', 0x2D}, [0x33] = {'C', 0x2E}, [0x34] = {'V', 0x2F}, [0x35] = {'B', 0x30},
    [0x36] = {'N', 0x31}, [0x37] = {'M', 0x32}, [0x38] = {0xBC, 0x33}, [0x39] = {0xBE, 0x34}, [0x3A] = {0xBF, 0x35},
    [0x3C] = {0x6E, 0x53}, [0x3D] = {0x67, 0x47}, [0x3E] = {0x68, 0x48}, [0x3F] = {0x69, 0x49},
    [0x40] = {0x20, 0x39}, [0x41] = {0x08, 0x0E}, [0x42] = {0x09, 0x0F}, [0x43] = {0x0D, 0x11C}, [0x44] = {0x0D, 0x1C},
    [0x45] = {0x1B, 0x01}, [0x46] = {0x2E, 0x153}, [0x47] = {0x2D, 0x152}, [0x48] = {0x21, 0x149}, [0x49] = {0x22, 0x151},
    [0x4A] = {0x6D, 0x4A}, [0x4B] = {0x7A, 0x57}, [0x4C] = {0x26, 0x148}, [0x4D] = {0x28, 0x150}, [0x4E] = {0x27, 0x14D},
    [0x4F] = {0x25, 0x14B}, [0x50] = {0x70, 0x3B}, [0x51] = {0x71, 0x3C}, [0x52] = {0x72, 0x3D}, [0x53] = {0x73, 0x3E},
    [0x54] = {0x74, 0x3F}, [0x55] = {0x75, 0x40}, [0x56] = {0x76, 0x41}, [0x57] = {0x77, 0x42}, [0x58] = {0x78, 0x43},
    [0x59] = {0x79, 0x44}, [0x5C] = {0x6F, 0x135}, [0x5D] = {0x6A, 0x37}, [0x5E] = {0x6B, 0x4E},
    [0x60] = {0xA0, 0x2A}, [0x61] = {0xA1, 0x36}, [0x62] = {0x14, 0x3A}, [0x63] = {0xA2, 0x1D}, [0x64] = {0xA4, 0x38},
    [0x65] = {0xA5, 0x138}, [0x66] = {0x5B, 0x15B}, [0x67] = {0x5C, 0x15C}, [0x6F] = {0x7B, 0x58},
    [0x70] = {0x24, 0x147}, [0x71] = {0x23, 0x14F},
};

/* Called from the service loop: move Intuition input into display queues. */
int display_pump(void)
{
    int any = 0;
    for (struct display *d = displays; d; d = d->next)
        for (struct dwin *w = d->wins; w; w = w->next) {
            if (!w->win) continue;
            struct IntuiMessage *m;
            while ((m = (struct IntuiMessage *)GetMsg(w->win->UserPort))) {
                struct ev e = {.hwnd = w->hwnd, .x = w->win->LeftEdge + m->MouseX, .y = w->win->TopEdge + m->MouseY};
                int send = 1;
                switch (m->Class) {
                case IDCMP_RAWKEY: {
                    unsigned code = m->Code & 0x7f;
                    if (code >= 128 || !rawkey_map[code][0]) { send = 0; break; }
                    e.type = DEV_KEY;
                    e.code = rawkey_map[code][0] | ((uint32_t)rawkey_map[code][1] << 16);
                    e.flags = (m->Code & 0x80) ? 0 : 1;
                    break;
                }
                case IDCMP_MOUSEMOVE: e.type = DEV_MOVE; break;
                case IDCMP_MOUSEBUTTONS:
                    e.type = DEV_BUTTON;
                    switch (m->Code) {
                    case SELECTDOWN: e.code = 1; e.flags = 1; break;
                    case SELECTUP: e.code = 1; e.flags = 0; break;
                    case MENUDOWN: e.code = 2; e.flags = 1; break;
                    case MENUUP: e.code = 2; e.flags = 0; break;
                    case MIDDLEDOWN: e.code = 3; e.flags = 1; break;
                    case MIDDLEUP: e.code = 3; e.flags = 0; break;
                    default: send = 0;
                    }
                    break;
                case IDCMP_ACTIVEWINDOW: e.type = DEV_ACTIVE; break;
                default: send = 0;
                }
                ReplyMsg(&m->ExecMessage);
                if (send && (e.type == DEV_BUTTON || e.type == DEV_ACTIVE) && display_trace)
                    logf_("[LX] display hwnd %x event %u code %u flags %u at %d,%d\n", e.hwnd, e.type, e.code, e.flags, e.x, e.y);
                if (send) { push(d, &e); any = 1; }
            }
        }
    return any;
}

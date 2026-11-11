/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Diagnostic: drive Intuition's presentation pass without application input. */
#include <proto/exec.h>
#include <proto/dos.h>
#include <devices/input.h>
#include <devices/inputevent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static uint64_t now_us(void)
{
    uint64_t ticks, frequency;
    __asm__ volatile("mrs %0,cntfrq_el0" : "=r"(frequency));
    __asm__ volatile("isb; mrs %0,cntvct_el0" : "=r"(ticks) :: "memory");
    return ticks / frequency * 1000000 + ticks % frequency * 1000000 / frequency;
}
int main(int argc, char **argv)
{
    if (argc != 2) return 20;
    char *tail;
    long seconds = strtol(argv[1], &tail, 10);
    if (*tail || seconds < 2 || seconds > 30) return 20;
    struct MsgPort *port = CreateMsgPort();
    if (!port) return 21;
    struct IOStdReq *request = (void *)CreateIORequest(port, sizeof(*request));
    if (!request) { DeleteMsgPort(port); return 21; }
    int result = 22;
    if (!OpenDevice((CONST_STRPTR)"input.device", 0, (struct IORequest *)request, 0)) {
        struct InputEvent event = {0};
        event.ie_Class = IECLASS_NULL;
        request->io_Command = IND_WRITEEVENT;
        request->io_Length = sizeof(event);
        request->io_Data = &event;
        uint64_t start = now_us(), end = start + (uint64_t)seconds * 1000000;
        unsigned count = 0;
        result = 0;
        while (now_us() < end) {
            if (DoIO((struct IORequest *)request)) { result = 23; break; }
            ++count;
            Delay(1);
        }
        CloseDevice((struct IORequest *)request);
        printf("COMPOSE_WAKE result=%d null_events=%u elapsed_us=%llu\n",
               result, count, (unsigned long long)(now_us() - start));
    }
    DeleteIORequest((struct IORequest *)request);
    DeleteMsgPort(port);
    return result;
}

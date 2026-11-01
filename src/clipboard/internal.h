/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_CLIPBOARD_INTERNAL_H
#define POM_CLIPBOARD_INTERNAL_H
#include <exec/libraries.h>
#include <exec/semaphores.h>
#include "service.h"
#include "../user/queue-activity.h"
struct PCClient { struct PCClient *next; UQUAD id; ULONG pid; };
struct PCFormat { struct PCFormat *next; ULONG format, length; UQUAD sequence; UBYTE bytes[]; };
struct PomClipboardBase {
    struct Library library;
    struct SignalSemaphore lock;
    struct PCClient *clients;
    struct PCFormat *formats;
    struct PURegistry users;
    struct PUMBroker messages;
    struct PUQueueActivities activities;
    UQUAD next_client, sequence, open_client, open_window, open_thread, owner_client, owner_window;
    ULONG client_count, byte_count, source;
};
#endif

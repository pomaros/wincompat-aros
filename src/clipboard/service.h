/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_CLIPBOARD_SERVICE_H
#define POM_CLIPBOARD_SERVICE_H
#include <exec/types.h>
/* Native copied-byte contract, independent of Wine wire layouts. */
enum PomClipOp { PC_ATTACH=1, PC_DETACH, PC_OPEN, PC_CLOSE, PC_EMPTY,
                 PC_PUT, PC_GET, PC_QUERY };
enum PomClipStatus { PC_OK=0, PC_INVALID, PC_BUSY, PC_NOT_OPEN,
                     PC_NO_MEMORY, PC_NOT_FOUND, PC_BUFFER_SMALL, PC_LIMIT };
struct PomClipRequest {
    ULONG size, operation;
    UQUAD client, window, sequence;
    ULONG format, length, capacity, client_count;
    APTR bytes;
    UQUAD owner_client, owner_window;
};
#endif

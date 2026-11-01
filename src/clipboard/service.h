/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_CLIPBOARD_SERVICE_H
#define POM_CLIPBOARD_SERVICE_H
#include <stdint.h>
/* Native copied-byte contract, independent of Wine wire layouts. */
enum PomClipOp { PC_ATTACH=1, PC_DETACH, PC_OPEN, PC_CLOSE, PC_EMPTY,
                 PC_PUT, PC_GET, PC_QUERY, PC_FORMATS, PC_ENUM };
enum PomClipStatus { PC_OK=0, PC_INVALID, PC_BUSY, PC_NOT_OPEN,
                     PC_NO_MEMORY, PC_NOT_FOUND, PC_BUFFER_SMALL, PC_LIMIT };
struct PomClipRequest {
    uint32_t size, operation;
    uint64_t client, window, sequence;
    uint32_t format, length, capacity, client_count;
    void *bytes;
    uint64_t owner_client, owner_window;
    uint64_t thread, open_client, open_window, open_thread, format_sequence;
};
#endif

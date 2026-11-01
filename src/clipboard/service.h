/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_CLIPBOARD_SERVICE_H
#define POM_CLIPBOARD_SERVICE_H
#include <stdint.h>
#include "../user/request.h"
#include "../user/message-request.h"
/* Native copied-byte contract, independent of Wine wire layouts. */
enum PomClipOp { PC_ATTACH=1, PC_DETACH, PC_OPEN, PC_CLOSE, PC_EMPTY,
                 PC_PUT, PC_GET, PC_QUERY, PC_FORMATS, PC_ENUM, PC_EXTERNAL };
enum PomClipStatus { PC_OK=0, PC_INVALID, PC_BUSY, PC_NOT_OPEN,
                     PC_NO_MEMORY, PC_NOT_FOUND, PC_BUFFER_SMALL, PC_LIMIT };
enum PomClipSource { PC_SOURCE_LOCAL, PC_SOURCE_EXTERNAL };
/* PC_EXTERNAL replaces the entire clipboard only when closed and sequence
 * equals the caller's pre-read snapshot. BUSY requires a fresh read/snapshot,
 * not blindly retrying with the returned current sequence. Format0 clears. */
struct PomClipRequest {
    uint32_t size, operation;
    uint64_t client, window, sequence;
    uint32_t format, length, capacity, client_count;
    void *bytes;
    uint64_t owner_client, owner_window;
    uint64_t thread, open_client, open_window, open_thread, format_sequence;
    uint32_t source;
};
#endif

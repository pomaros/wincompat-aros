/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_USER_MESSAGE_REQUEST_H
#define POM_USER_MESSAGE_REQUEST_H
#include "messages.h"
enum PUMOperation { PUM_OP_SEND=1, PUM_OP_TAKE, PUM_OP_REPLY, PUM_OP_RESULT,
                    PUM_OP_CANCEL, PUM_OP_TICK, PUM_OP_RETIRE_THREAD, PUM_OP_PEEK,
                    PUM_OP_QUEUE_PUBLISH, PUM_OP_QUEUE_HUNG };
struct PomUserMessageRequest {
    uint32_t size, operation;
    uint64_t client;
    uint32_t tid, argument; /* reply: remove; result: consume */
    uint64_t token, now_us, value;
    struct PUMessage message;
    struct PUMResult result;
    uint32_t live, activity_live;
};
#endif

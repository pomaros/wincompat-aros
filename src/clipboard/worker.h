/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef POM_CLIPBOARD_WORKER_H
#define POM_CLIPBOARD_WORKER_H
#include <stddef.h>
#include <stdint.h>
struct pc_worker;
enum pc_worker_state { PCW_STARTING, PCW_IDLE, PCW_BUSY, PCW_COMPLETE, PCW_STOPPED };
enum pc_worker_operation { PCW_IMPORT=1, PCW_EXPORT };
enum pc_worker_status { PCW_OK, PCW_INVALID, PCW_OCCUPIED, PCW_SMALL, PCW_CANCELLED,
                        PCW_MEMORY, PCW_IO, PCW_TEXT, PCW_LIMIT };
struct pc_worker_result {
    uint64_t job;
    unsigned state, status, committed;
    size_t bytes, substitutions;
    int32_t version;
    unsigned ports, requests, devices;
    /* Trusted Native diagnostics only; never serialize these to a PE client. */
    uintptr_t native_task, native_request, reply_task_address;
    unsigned io_active;
};
/* Requires the qualified cancellable clipboard device. Startup and device I/O
 * run in the worker. One copied job is retained until explicit collection.
 * Poll retries best-effort read cancellation without waiting behind device I/O.
 * An export which commits before cancellation wins reports committed success. */
struct pc_worker *pc_worker_create(const char *, unsigned);
int pc_worker_submit(struct pc_worker *, unsigned, const void *, size_t, uint64_t *);
int pc_worker_poll(struct pc_worker *, struct pc_worker_result *);
int pc_worker_cancel(struct pc_worker *, uint64_t);
int pc_worker_collect(struct pc_worker *, uint64_t, void *, size_t, struct pc_worker_result *);
int pc_worker_stop(struct pc_worker *);
/* Destructive join only after poll reports STOPPED; otherwise returns OCCUPIED. */
int pc_worker_join(struct pc_worker *);
#endif

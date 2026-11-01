/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <exec/memory.h>
#include <aros/libcall.h>
#include <aros/symbolsets.h>
#include "internal.h"

/* Library-owned allocations only: no client CRT heap or stored callbacks. */
static int initialize(struct PomClipboardBase *base)
{
    InitSemaphore(&base->lock);
    base->next_client = 1;
    return TRUE;
}
ADD2INITLIB(initialize, 0);

static void clear_formats(struct PomClipboardBase *base)
{
    struct PCFormat *entry;
    while ((entry = base->formats)) {
        base->formats = entry->next;
        FreeVec(entry);
    }
    base->byte_count = 0;
}

static ULONG dispatch(struct PomClipboardBase *base, struct PomClipRequest *r)
{
    struct PCClient **client = &base->clients;
    struct PCFormat **slot, *entry;
    ULONG i;
    if (r->operation == PC_ATTACH) {
        struct PCClient *added;
        if (!base->next_client || base->client_count == 1024) return PC_LIMIT;
        added = AllocVec(sizeof(*added), MEMF_PUBLIC | MEMF_CLEAR);
        if (!added) return PC_NO_MEMORY;
        added->id = base->next_client++;
        added->next = base->clients;
        base->clients = added;
        base->client_count++;
        r->client = added->id;
        return PC_OK;
    }
    while (*client && (*client)->id != r->client) client = &(*client)->next;
    if (!*client) return PC_INVALID;
    switch (r->operation) {
    case PC_DETACH: {
        struct PCClient *removed = *client;
        *client = removed->next;
        pum_detach(&base->messages, r->client);
        puq_detach(&base->activities, r->client);
        pu_detach(&base->users, r->client);
        FreeVec(removed);
        base->client_count--;
        if (base->open_client == r->client)
            base->open_client = base->open_window = base->open_thread = 0;
        if (base->owner_client == r->client)
            base->owner_client = base->owner_window = 0;
        /* Immediate published bytes survive the originating client. */
        return PC_OK;
    }
    case PC_EXTERNAL:
        /* An asynchronously sampled Native value must never replace a newer
         * local publication, nor change data while a clipboard client is open. */
        if (base->open_client || r->sequence != base->sequence) return PC_BUSY;
        if (!r->format) {
            if (r->length || r->bytes) return PC_INVALID;
            entry = NULL;
        } else {
            if (!r->length || !r->bytes) return PC_INVALID;
            if (r->length > 1024 * 1024) return PC_LIMIT;
            entry = AllocVec(sizeof(*entry) + r->length, MEMF_PUBLIC | MEMF_CLEAR);
            if (!entry) return PC_NO_MEMORY;
            entry->format = r->format;
            entry->length = r->length;
            entry->sequence = base->sequence;
            for (i = 0; i < r->length; i++) entry->bytes[i] = ((const UBYTE *)r->bytes)[i];
        }
        /* Allocation and copy succeed before any authoritative state changes. */
        clear_formats(base);
        base->formats = entry;
        base->byte_count = entry ? entry->length : 0;
        base->owner_client = base->owner_window = 0;
        base->source = PC_SOURCE_EXTERNAL;
        base->sequence++;
        return PC_OK;
    case PC_OPEN:
        if (!r->thread) return PC_INVALID;
        if (base->open_client && (base->open_client != r->client ||
                                  base->open_window != r->window)) return PC_BUSY;
        base->open_client = r->client;
        base->open_window = r->window;
        base->open_thread = r->thread;
        return PC_OK;
    case PC_CLOSE:
        if (base->open_client != r->client || base->open_thread != r->thread) return PC_NOT_OPEN;
        base->open_client = base->open_window = base->open_thread = 0;
        return PC_OK;
    case PC_QUERY:
        return PC_OK;
    case PC_FORMATS: {
        ULONG count = 0;
        for (entry = base->formats; entry; entry = entry->next)
            if (!r->format || r->format == entry->format) count++;
        r->length = count;
        if (r->format) return PC_OK;
        if (r->capacity < count * sizeof(uint32_t)) return PC_BUFFER_SMALL;
        if (count && !r->bytes) return PC_INVALID;
        count = 0;
        for (entry = base->formats; entry; entry = entry->next) {
            ULONG value = entry->format;
            for (i = 0; i < 4; i++) ((UBYTE *)r->bytes)[count * 4 + i] = value >> (8 * i);
            count++;
        }
        return PC_OK;
    }
    case PC_ENUM:
        if (base->open_client != r->client || base->open_thread != r->thread) return PC_NOT_OPEN;
        entry = base->formats;
        if (r->format) {
            while (entry && entry->format != r->format) entry = entry->next;
            if (entry) entry = entry->next;
        }
        r->format = entry ? entry->format : 0;
        return PC_OK;
    case PC_EMPTY:
    case PC_PUT:
    case PC_GET:
        if (base->open_client != r->client || base->open_thread != r->thread) return PC_NOT_OPEN;
        break;
    default:
        return PC_INVALID;
    }
    if (r->operation == PC_EMPTY) {
        clear_formats(base);
        base->source = PC_SOURCE_LOCAL;
        base->owner_client = r->client;
        base->owner_window = base->open_window;
        base->sequence++;
        return PC_OK;
    }
    if (!r->format) return PC_INVALID;
    slot = &base->formats;
    while (*slot && (*slot)->format != r->format) slot = &(*slot)->next;
    if (r->operation == PC_GET) {
        if (!(entry = *slot)) return PC_NOT_FOUND;
        r->length = entry->length;
        r->format_sequence = entry->sequence;
        if (r->capacity < entry->length) return PC_BUFFER_SMALL;
        if (entry->length && !r->bytes) return PC_INVALID;
        for (i = 0; i < entry->length; i++) ((UBYTE *)r->bytes)[i] = entry->bytes[i];
        return PC_OK;
    }
    /* Delayed rendering requires a separate contract; zero length is refused. */
    if (!r->length || !r->bytes) return PC_INVALID;
    if (r->length > 1024 * 1024 ||
        base->byte_count - (*slot ? (*slot)->length : 0) + r->length > 16 * 1024 * 1024)
        return PC_LIMIT;
    entry = AllocVec(sizeof(*entry) + r->length, MEMF_PUBLIC | MEMF_CLEAR);
    if (!entry) return PC_NO_MEMORY;
    entry->format = r->format;
    entry->length = r->length;
    entry->sequence = base->sequence;
    r->format_sequence = entry->sequence;
    for (i = 0; i < r->length; i++) entry->bytes[i] = ((const UBYTE *)r->bytes)[i];
    if (*slot) {
        struct PCFormat *old = *slot;
        entry->next = old->next;
        base->byte_count -= old->length;
        FreeVec(old);
    }
    *slot = entry;
    base->byte_count += entry->length;
    base->source = PC_SOURCE_LOCAL;
    base->sequence++;
    return PC_OK;
}

AROS_LH1(ULONG, PomClipboardRequest,
    AROS_LHA(struct PomClipRequest *, request, A0),
    struct PomClipboardBase *, base, 5, PomClipboard)
{
    AROS_LIBFUNC_INIT
    ULONG status;
    if (!request || request->size != sizeof(*request)) return PC_INVALID;
    ObtainSemaphore(&base->lock);
    status = dispatch(base, request);
    request->sequence = base->sequence;
    request->client_count = base->client_count;
    request->owner_client = base->owner_client;
    request->owner_window = base->owner_window;
    request->open_client = base->open_client;
    request->open_window = base->open_window;
    request->open_thread = base->open_thread;
    request->source = base->source;
    ReleaseSemaphore(&base->lock);
    return status;
    AROS_LIBFUNC_EXIT
}

/* USER and clipboard identities share client admission and the resident lock.
 * The service owns the allocator storage; no client heap survives a call. */
AROS_LH1(ULONG, PomUserRequest,
    AROS_LHA(struct PomUserRequest *, request, A0),
    struct PomClipboardBase *, base, 6, PomClipboard)
{
    AROS_LIBFUNC_INIT
    ULONG status = PU_INVALID;
    struct PCClient *client;
    if (!request || request->size != sizeof(*request) || request->reserved)
        return PU_INVALID;
    ObtainSemaphore(&base->lock);
    for (client = base->clients; client; client = client->next)
        if (client->id == request->client) break;
    if (!client) goto done;
    switch (request->operation) {
    case PU_ALLOCATE:
        if (!request->pid || !request->tid || !request->type) break;
        if (client->pid && client->pid != request->pid) { status = PU_DENIED; break; }
        if (!base->users.entries) {
            struct PUIdentity *entries = AllocVec(PU_MAX * sizeof(*entries), MEMF_PUBLIC | MEMF_CLEAR);
            if (!entries) { status = PU_LIMIT; break; }
            if (!pu_init(&base->users, entries, PU_MAX)) {
                FreeVec(entries); goto done;
            }
        }
        status = pu_allocate(&base->users, client->id, request->pid,
                             request->tid, request->type, &request->handle);
        if (status == PU_OK) client->pid = request->pid;
        break;
    case PU_QUERY:
        status = pu_query(&base->users, request->handle, &request->identity);
        break;
    case PU_RESOLVE:
        status = pu_resolve(&base->users, request->handle, &request->handle, &request->identity);
        break;
    case PU_RELEASE:
        status = pu_release(&base->users, client->id, request->handle);
        if (status == PU_OK) pum_retire_window(&base->messages, request->handle);
        break;
    }
    if (status == PU_OK) request->live = base->users.live;
done:
    ReleaseSemaphore(&base->lock);
    return status;
    AROS_LIBFUNC_EXIT
}

AROS_LH1(ULONG, PomUserMessageRequest,
    AROS_LHA(struct PomUserMessageRequest *, request, A0),
    struct PomClipboardBase *, base, 7, PomClipboard)
{
    AROS_LIBFUNC_INIT
    ULONG status = PUM_INVALID;
    struct PCClient *client;
    if (!request || request->size != sizeof(*request) || !request->tid ||
        request->operation < PUM_OP_SEND || request->operation > PUM_OP_QUEUE_HUNG)
        return PUM_INVALID;
    ObtainSemaphore(&base->lock);
    for (client = base->clients; client; client = client->next)
        if (client->id == request->client) break;
    if (!client) goto done;
    if (!base->messages.records) {
        struct PUMRecord *records = AllocVec(PUM_MAX * sizeof(*records), MEMF_PUBLIC | MEMF_CLEAR);
        if (!records) { status = PUM_LIMIT; goto done; }
        if (!pum_init(&base->messages, records, PUM_MAX)) { FreeVec(records); goto done; }
    }
    switch (request->operation) {
    case PUM_OP_QUEUE_PUBLISH: {
        enum PUStatus result = puq_publish(&base->activities, client->id, request->tid,
                                          request->value, request->argument, request->now_us);
        status = result == PU_OK ? PUM_OK : result == PU_LIMIT ? PUM_LIMIT : PUM_INVALID;
        break;
    }
    case PUM_OP_QUEUE_HUNG: {
        unsigned hung;
        enum PUStatus result = puq_hung(&base->activities, &base->users,
                                       request->message.window, request->now_us, &hung);
        status = result == PU_OK ? PUM_OK : result == PU_NOT_FOUND ? PUM_NOT_FOUND : PUM_INVALID;
        if (status == PUM_OK) request->value = hung;
        break;
    }
    case PUM_OP_SEND: {
        struct PUMessage message = request->message;
        message.source_client = client->id; message.source_tid = request->tid;
        status = pum_submit(&base->messages, &base->users, &message, request->now_us, &request->token);
        break;
    }
    case PUM_OP_PEEK:
        status = pum_peek(&base->messages, &base->users, client->id, request->tid,
                          request->now_us, &request->token, &request->message);
        break;
    case PUM_OP_TAKE:
        status = pum_take(&base->messages, &base->users, client->id, request->tid,
                          request->now_us, &request->token, &request->message);
        break;
    case PUM_OP_REPLY:
        status = pum_reply(&base->messages, &base->users, client->id, request->tid,
                           request->token, request->value, request->argument, request->now_us);
        break;
    case PUM_OP_RESULT:
        status = pum_result(&base->messages, &base->users, client->id, request->tid,
                            request->token, request->argument, request->now_us, &request->result);
        break;
    case PUM_OP_CANCEL:
        pum_tick(&base->messages, &base->users, request->now_us);
        status = pum_cancel(&base->messages, client->id, request->tid, request->token);
        break;
    case PUM_OP_TICK:
        pum_tick(&base->messages, &base->users, request->now_us); status = PUM_OK;
        break;
    case PUM_OP_RETIRE_THREAD:
        pum_retire_thread(&base->messages, client->id, request->tid);
        puq_forget(&base->activities, client->id, request->tid); status = PUM_OK;
        break;
    }
    if (status == PUM_OK) {
        request->live = base->messages.live;
        request->activity_live = base->activities.live;
    }
done:
    ReleaseSemaphore(&base->lock);
    return status;
    AROS_LIBFUNC_EXIT
}

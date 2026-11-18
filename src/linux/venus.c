/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Mesa vtest v3 over the LinuxHost Unix socket namespace. The controller
 * owns restricted-domain imports and the guest sees ordinary Linux fds.
 */
#include "host.h"

#ifdef LINUXHOST_VENUS
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <proto/exec.h>
#define __INLINE_VENUSRENDERER_STACKCALL__
#include <proto/venusrenderer.h>
#include <vtest_protocol.h>
#include <venus_hw.h>

enum {
    VENUS_CAPSET = 4, VTEST_VERSION = 3, SOCK_NONBLOCK = 04000,
    MAX_COMMAND = 16 * 1024 * 1024, MAX_CLIENTS = 32,
};

extern avs_void_function vkGetInstanceProcAddr(void *instance, const char *name);
struct Library *VenusRendererBase;

struct region_handle {
    struct region_handle *next;
    void *base;
    size_t size, extent;
    int id;
    unsigned handles, maps;
};

static struct region_handle *regions;
static pthread_mutex_t memory_lock = PTHREAD_MUTEX_INITIALIZER;
static int next_region;

static struct region_handle **region_link(int id)
{
    struct region_handle **link = &regions;
    while (*link && (*link)->id != id) link = &(*link)->next;
    return link;
}

static void release_region(struct region_handle **link)
{
    struct region_handle *r = *link;
    if (r->handles || r->maps) return;
    *link = r->next;
    api->free_dma(r->base);
    free(r);
}

static void *ring_create(size_t size, size_t alignment, int *id)
{
    if (!size || size > SIZE_MAX - (PAGE - 1)) return NULL;
    size_t extent = (size + PAGE - 1) & ~(PAGE - 1);
    if (alignment < PAGE) alignment = PAGE;
    struct region_handle *r = calloc(1, sizeof(*r));
    if (!r) return NULL;
    r->base = api->alloc_dma(extent, alignment);
    if (!r->base) { free(r); return NULL; }
    r->size = size;
    r->extent = extent;
    r->handles = r->maps = 1;
    pthread_mutex_lock(&memory_lock);
    if (next_region == INT_MAX) {
        pthread_mutex_unlock(&memory_lock);
        api->free_dma(r->base);
        free(r);
        return NULL;
    }
    *id = r->id = ++next_region;
    r->next = regions;
    regions = r;
    pthread_mutex_unlock(&memory_lock);
    return r->base;
}

static void *ring_map(int id, size_t size)
{
    void *base = NULL;
    pthread_mutex_lock(&memory_lock);
    struct region_handle *r = *region_link(id);
    if (r && r->handles && size <= r->size && r->maps != UINT_MAX) {
        ++r->maps;
        base = r->base;
    }
    pthread_mutex_unlock(&memory_lock);
    return base;
}

static int ring_share(int id)
{
    int duplicate = -1;
    pthread_mutex_lock(&memory_lock);
    struct region_handle *r = *region_link(id);
    if (r && r->handles && r->handles != UINT_MAX) {
        ++r->handles;
        duplicate = id;
    }
    pthread_mutex_unlock(&memory_lock);
    return duplicate;
}

static void ring_close(int id)
{
    pthread_mutex_lock(&memory_lock);
    struct region_handle **link = region_link(id);
    if (*link && (*link)->handles) {
        --(*link)->handles;
        release_region(link);
    }
    pthread_mutex_unlock(&memory_lock);
}

static void ring_unmap(void *base, size_t size)
{
    (void)size;
    pthread_mutex_lock(&memory_lock);
    struct region_handle **link = &regions;
    while (*link && (*link)->base != base) link = &(*link)->next;
    if (*link && (*link)->maps) {
        --(*link)->maps;
        release_region(link);
    }
    pthread_mutex_unlock(&memory_lock);
}

static void ring_client_unmap(int id, void *base, size_t size)
{
    (void)id;
    ring_unmap(base, size);
}

static const struct avs_memory_ops ring_ops = {
    ring_create, ring_map, ring_share, ring_close, ring_unmap, ring_map, ring_client_unmap
};

static long ring_import(int id, struct file **out)
{
    /* The exported handle retains this allocation throughout the import. */
    pthread_mutex_lock(&memory_lock);
    struct region_handle *r = *region_link(id);
    pthread_mutex_unlock(&memory_lock);
    return r ? dma_import_memory(r->base, r->extent, 1, out) : -9;
}

struct sync_object {
    struct sync_object *next;
    uint32_t id;
    unsigned waits;
    int discarded;
};

struct sync_wait {
    struct sync_wait *next;
    struct file *event;
    uint64_t deadline;
    uint32_t count;
    int any;
    uint64_t values[];
};

struct venus_client {
    struct venus_client *next;
    struct file *socket;
    struct avs_client *renderer;
    struct sync_object *syncs;
    struct sync_wait *waits;
    int version, initialized;
    uint32_t header[VTEST_HDR_SIZE];
    uint32_t *payload;
    size_t header_read, payload_size, payload_read;
};

static struct file *listener;
static struct venus_client *clients;
static unsigned client_count;

static uint64_t join_words(const uint32_t *words)
{
    return words[0] | (uint64_t)words[1] << 32;
}

static int reply(struct venus_client *c, uint32_t command, const void *data, uint32_t words,
                 struct file *descriptor)
{
    uint32_t header[VTEST_HDR_SIZE] = {words, command};
    size_t bytes = (size_t)words * sizeof(uint32_t);
    if (sock_sendmsg(NULL, c->socket, header, sizeof(header), NULL, 0) != sizeof(header) ||
        (bytes && sock_sendmsg(NULL, c->socket, data, bytes, NULL, 0) != (long)bytes))
        return 0;
    const unsigned char marker = 0;
    return !descriptor || sock_sendmsg(NULL, c->socket, &marker, 1, &descriptor, 1) == 1;
}

static struct sync_object **sync_link(struct venus_client *c, uint32_t id)
{
    struct sync_object **link = &c->syncs;
    while (*link && (*link)->id != id) link = &(*link)->next;
    return link;
}

static void sync_maybe_retire(struct venus_client *c, struct sync_object **link)
{
    struct sync_object *s = *link;
    if (s->discarded && !s->waits) {
        *link = s->next;
        avs_sync_unref(c->renderer, s->id);
        free(s);
    }
}

static void release_wait(struct venus_client *c, struct sync_wait *w)
{
    const uint32_t *ids = (const void *)(w->values + w->count);
    for (uint32_t i = 0; i < w->count; ++i) {
        struct sync_object **link = sync_link(c, ids[i]);
        --(*link)->waits;
        sync_maybe_retire(c, link);
    }
    file_put(w->event);
    free(w);
}

static int advance_waits(struct venus_client *c)
{
    int did = 0;
    struct sync_wait **link = &c->waits;
    while (*link) {
        struct sync_wait *w = *link;
        const uint32_t *ids = (const void *)(w->values + w->count);
        int ready = avs_sync_ready(c->renderer, w->any, ids, w->values, w->count);
        if (!ready && now_us() < w->deadline) {
            link = &w->next;
            continue;
        }
        if (ready) {
            w->event->counter = 1;
            changed();
        }
        *link = w->next;
        release_wait(c, w);
        did = 1;
    }
    return did;
}

static int wait_command(struct venus_client *c, const uint32_t *data, uint32_t len)
{
    if (len < 2 || (len - 2) % 3 || data[0] & ~VCMD_SYNC_WAIT_FLAG_ANY) return 0;
    uint32_t n = (len - 2) / 3;
    struct sync_wait *w = calloc(1, sizeof(*w) + (size_t)n * (sizeof(uint64_t) + sizeof(uint32_t)));
    if (!w) return 0;
    w->count = n;
    w->any = !!(data[0] & VCMD_SYNC_WAIT_FLAG_ANY);
    w->deadline = data[1] == UINT32_MAX ? UINT64_MAX : now_us() + (uint64_t)data[1] * 1000;
    w->event = file_new(F_EVENTFD);
    if (!w->event) { free(w); return 0; }
    w->event->flags = 2;
    uint32_t *ids = (void *)(w->values + n);
    for (uint32_t i = 0; i < n; ++i) {
        struct sync_object *s = *sync_link(c, data[2 + i * 3]);
        if (!s || s->discarded || s->waits == UINT_MAX) {
            /* Retain the original array layout while unwinding its prefix. */
            for (uint32_t j = 0; j < i; ++j) --(*sync_link(c, ids[j]))->waits;
            file_put(w->event);
            free(w);
            return 0;
        }
        ids[i] = s->id;
        w->values[i] = join_words(data + 3 + 3 * i);
        ++s->waits;
    }
    w->next = c->waits;
    c->waits = w;
    return reply(c, VCMD_SYNC_WAIT, NULL, 0, w->event);
}

static int submit_command(struct venus_client *c, const uint32_t *data, uint32_t len)
{
    if (!len || !data[0] || data[0] > (len - 1) / 8) return 0;
    uint32_t count = data[0], start = 1 + 8 * count;
    struct avs_batch *batches = calloc(count, sizeof(*batches));
    if (!batches) return 0;
    int ok = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t *b = data + 1 + i * 8;
        uint32_t cmd = b[1], words = b[2], sync = b[3], n = b[4];
        int timeline = !!(b[0] & VCMD_SUBMIT_CMD2_FLAG_RING_IDX);
        if (b[0] & ~VCMD_SUBMIT_CMD2_FLAG_RING_IDX || b[6] || b[7] ||
            (timeline && b[5] >= avs_max_timelines(c->renderer)) ||
            cmd < start || cmd > len || words > len - cmd ||
            sync < start || sync > len || n > (len - sync) / 3)
            goto done;
        batches[i].cs = data + cmd;
        batches[i].cs_size = (size_t)words * sizeof(uint32_t);
        batches[i].ring_idx = timeline ? b[5] : 0;
        batches[i].timeline = timeline;
        batches[i].sync_count = n;
        if (!n) continue;
        uint64_t *values = malloc((size_t)n * (sizeof(*values) + sizeof(uint32_t)));
        if (!values) goto done;
        uint32_t *ids = (void *)(values + n);
        batches[i].sync_values = values;
        batches[i].sync_ids = ids;
        for (uint32_t j = 0; j < n; ++j) {
            ids[j] = data[sync + 3*j];
            struct sync_object *s = *sync_link(c, ids[j]);
            if (!s || s->discarded) goto done;
            values[j] = join_words(data + sync + 3*j + 1);
        }
    }
    ok = avs_submit(c->renderer, batches, count);
done:
    for (uint32_t i = 0; i < count; ++i) free((void *)batches[i].sync_values);
    free(batches);
    return ok;
}

static int blob_command(struct venus_client *c, const uint32_t *data)
{
    if (data[0] != VCMD_BLOB_TYPE_HOST3D ||
        (data[1] & ~(AVS_BLOB_MAPPABLE | AVS_BLOB_SHAREABLE | AVS_BLOB_CROSS_DEVICE))) return 0;
    struct avs_blob_export exp;
    uint32_t id = avs_blob_create_export(c->renderer, join_words(data + 2),
                                         join_words(data + 4), data[1], &exp);
    if (!id) return 0;
    struct file *file = NULL;
    long rc;
    if (exp.type == AVS_BLOB_EXPORT_SHM) {
        rc = ring_import(exp.handle, &file);
        ring_close(exp.handle);
    } else {
        rc = dma_import_file(exp.handle, &file);
        close(exp.handle);
    }
    if (rc) LOG("[LXVENUS] import for resource %u failed: %ld\n", id, rc);
    int ok = !rc && reply(c, VCMD_RESOURCE_CREATE_BLOB, &id, 1, file);
    file_put(file);
    if (!ok) avs_blob_unref(c->renderer, id);
    return ok;
}

static int command(struct venus_client *c)
{
    uint32_t n = c->header[VTEST_CMD_LEN], cmd = c->header[VTEST_CMD_ID];
    const uint32_t *p = c->payload;
    if (cmd == VCMD_CREATE_RENDERER) {
        if (c->renderer || !n || !memchr(p, 0, n)) return 0;
        c->renderer = avs_connect((const char *)p);
        return c->renderer != NULL;
    }
    if (!c->renderer) return 0;
    uint32_t res[2] = {0, 0};
    switch (cmd) {
    case VCMD_PING_PROTOCOL_VERSION:
        return !n && reply(c, cmd, NULL, 0, NULL);
    case VCMD_RESOURCE_BUSY_WAIT:
        return n == 2 && !p[0] && !p[1] && reply(c, cmd, res, 1, NULL);
    case VCMD_PROTOCOL_VERSION:
        if (n != 1 || p[0] < VTEST_VERSION) return 0;
        res[0] = c->version = VTEST_VERSION;
        return reply(c, cmd, res, 1, NULL);
    case VCMD_GET_PARAM:
        if (n != 1 || !c->version) return 0;
        if (p[0] == VCMD_PARAM_MAX_TIMELINE_COUNT) {
            res[0] = 1;
            res[1] = avs_max_timelines(c->renderer);
        }
        return reply(c, cmd, res, 2, NULL);
    case VCMD_GET_CAPSET: {
        if (n != 2 || !c->version) return 0;
        struct { uint32_t valid; struct virgl_renderer_capset_venus cap; } response = {0};
        if (p[0] == VENUS_CAPSET && !p[1])
            response.valid = avs_get_capset(c->renderer, &response.cap, sizeof(response.cap));
        return reply(c, cmd, &response, response.valid ? sizeof(response)/4 : 1, NULL);
    }
    case VCMD_CONTEXT_INIT:
        if (n != 1 || !c->version || c->initialized || p[0] != VENUS_CAPSET) return 0;
        c->initialized = 1;
        return 1;
    default: break;
    }
    if (!c->initialized) return 0;
    switch (cmd) {
    case VCMD_RESOURCE_CREATE_BLOB: return n == VCMD_RES_CREATE_BLOB_SIZE && blob_command(c, p);
    case VCMD_RESOURCE_UNREF:
        if (n != 1) return 0;
        avs_blob_unref(c->renderer, p[0]);
        return 1;
    case VCMD_SYNC_CREATE: {
        if (n != 2) return 0;
        struct sync_object *s = calloc(1, sizeof(*s));
        if (!s) return 0;
        s->id = avs_sync_create(c->renderer, join_words(p));
        if (!s->id) { free(s); return 0; }
        s->next = c->syncs;
        c->syncs = s;
        return reply(c, cmd, &s->id, 1, NULL);
    }
    case VCMD_SYNC_UNREF: case VCMD_SYNC_READ: case VCMD_SYNC_WRITE: {
        if (n != (cmd == VCMD_SYNC_WRITE ? 3u : 1u)) return 0;
        struct sync_object **link = sync_link(c, p[0]);
        if (!*link || (*link)->discarded) return 0;
        if (cmd == VCMD_SYNC_READ) {
            uint64_t value = avs_sync_read(c->renderer, p[0]);
            res[0] = (uint32_t)value;
            res[1] = value >> 32;
            return reply(c, cmd, res, 2, NULL);
        }
        if (cmd == VCMD_SYNC_WRITE) avs_sync_write(c->renderer, p[0], join_words(p + 1));
        else {
            (*link)->discarded = 1;
            sync_maybe_retire(c, link);
        }
        return 1;
    }
    case VCMD_SYNC_WAIT: return wait_command(c, p, n);
    case VCMD_SUBMIT_CMD2: return submit_command(c, p, n);
    default: return 0;
    }
}

static long receive(struct venus_client *c, void *buf, size_t size)
{
    struct file **fds;
    int n;
    long rc = sock_recvmsg(NULL, c->socket, buf, size, 0, &fds, &n);
    for (int i = 0; i < n; ++i) file_put(fds[i]);
    free(fds);
    return n ? -22 : rc;
}

static int receive_commands(struct venus_client *c, int *did)
{
    /* Bound work per pass so vtest cannot monopolize other guest syscalls. */
    for (unsigned step = 0; step < 32; ++step) {
        if (c->header_read < sizeof(c->header)) {
            long n = receive(c, (char *)c->header + c->header_read, sizeof(c->header) - c->header_read);
            if (n <= 0) return n == -11;
            *did = 1;
            c->header_read += n;
            if (c->header_read < sizeof(c->header)) continue;
            uint32_t count = c->header[VTEST_CMD_LEN];
            unsigned unit = c->header[VTEST_CMD_ID] == VCMD_CREATE_RENDERER ? 1 : 4;
            if (count > MAX_COMMAND / unit) return 0;
            c->payload_size = count * unit;
            if (count && !(c->payload = malloc(c->payload_size))) return 0;
        }
        if (c->payload_read < c->payload_size) {
            long n = receive(c, (char *)c->payload + c->payload_read, c->payload_size - c->payload_read);
            if (n <= 0) return n == -11;
            *did = 1;
            c->payload_read += n;
            if (c->payload_read < c->payload_size) continue;
        }
        if (!command(c)) {
            LOG("[LXVENUS] command %u (%u) failed\n", c->header[VTEST_CMD_ID], c->header[VTEST_CMD_LEN]);
            return 0;
        }
        free(c->payload);
        c->payload = NULL;
        c->header_read = c->payload_size = c->payload_read = 0;
    }
    return 1;
}

static void close_client(struct venus_client *c)
{
    while (c->waits) {
        struct sync_wait *w = c->waits;
        c->waits = w->next;
        release_wait(c, w);
    }
    while (c->syncs) {
        struct sync_object *s = c->syncs;
        c->syncs = s->next;
        free(s);
    }
    if (c->renderer) avs_disconnect(c->renderer);
    file_put(c->socket);
    free(c->payload);
    free(c);
    --client_count;
}

int linux_venus_start(struct proc *session, const char *path)
{
    if (path[0] != '/' || strlen(path) >= 108 || api->version < 41 ||
        api->size < offsetof(struct AROSRestrictedAPI, import_dma) + sizeof(api->import_dma))
        return 0;
    if (sock_socket(1, 1 | SOCK_NONBLOCK, &listener) ||
        sock_bind(session, listener, path) ||
        sock_listen(listener)) goto failed;
    VenusRendererBase = OpenLibrary((CONST_STRPTR)"venusrenderer.library", 1);
    if (!VenusRendererBase ||
        (VenusRendererBase->lib_Version == 1 && VenusRendererBase->lib_Revision < 1) ||
        !avs_server_init(&ring_ops, vkGetInstanceProcAddr)) goto failed;
    LOG("[LXVENUS] vtest v%d listening at %s\n", VTEST_VERSION, path);
    return 1;
failed:
    file_put(listener);
    listener = NULL;
    if (VenusRendererBase) CloseLibrary(VenusRendererBase);
    VenusRendererBase = NULL;
    return 0;
}

int linux_venus_pump(void)
{
    if (!listener) return 0;
    int did = 0;
    struct file *socket;
    while (client_count < MAX_CLIENTS && !sock_accept(listener, &socket)) {
        struct venus_client *c = calloc(1, sizeof(*c));
        if (!c) { file_put(socket); break; }
        socket->flags |= SOCK_NONBLOCK;
        c->socket = socket;
        c->next = clients;
        clients = c;
        ++client_count;
        did = 1;
    }
    struct venus_client **link = &clients;
    while (*link) {
        struct venus_client *c = *link;
        if (receive_commands(c, &did)) {
            did |= advance_waits(c);
            link = &c->next;
            continue;
        }
        *link = c->next;
        close_client(c);
        did = 1;
    }
    return did;
}

void linux_venus_finish(void)
{
    if (!listener) return;
    while (clients) {
        struct venus_client *c = clients;
        clients = c->next;
        close_client(c);
    }
    file_put(listener);
    listener = NULL;
    avs_server_fini();
    CloseLibrary(VenusRendererBase);
    VenusRendererBase = NULL;
}

#else
int linux_venus_start(struct proc *session, const char *path) { (void)session; (void)path; return 0; }
int linux_venus_pump(void) { return 0; }
void linux_venus_finish(void) {}
#endif

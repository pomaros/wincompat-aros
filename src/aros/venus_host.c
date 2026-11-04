/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 John Knipper */

/*
 * The controller's Venus host: serves AVS_SYSCALL (avs_wire.h) for the
 * Windows process from venusrenderer.library, over lavapipe.
 *
 * Included by WineProcess.c with WCON_VENUS: it uses the controller's
 * restricted API, domain, VM ledger and work completion. Every region the
 * renderer and the process share is a restricted shared object, attached
 * read-write in the process and seen natively through the owner's view
 * (API 35). The restricted API serves only the controller task, while vkr
 * allocates memory from its own threads: those calls are carried to the
 * controller loop, which serves them in venus_poll() with the pending waits.
 */

#include <hidd/vulkan_hidd.h>
#include <proto/oop.h>
#include <proto/venusrenderer.h>
#include <venus/avs.h>
#include <exec/execbase.h>
#include <aros/macros.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "../guest/venus/avs_wire.h"

struct Library *VenusRendererBase;

#define VENUS_REGIONS 1024
#define VENUS_CLIENTS 8
#define VENUS_WAITS 64

struct venus_region
{
    uint64_t object, guest, size;
    void *native;
    int handles, maps, used;
};

struct venus_free_range
{
    uint64_t guest, size;
};

struct venus_client
{
    struct avs_client *client;
    int staging;
};

struct venus_wait
{
    struct AROSRestrictedWork work;
    int client, any, used;
    uint32_t count;
    uint32_t ids[64];
    uint64_t values[64];
    uint64_t deadline;
};

/* A memory call carried from another task to the controller loop */
struct venus_call
{
    struct SignalSemaphore lock;
    volatile int pending;
    int op, handle, result_handle;
    size_t size, alignment;
    void *ptr, *result;
    struct Task *waiter;
    BYTE signal;
};

static struct venus_region venus_regions[VENUS_REGIONS];
static struct venus_free_range venus_free[VENUS_REGIONS];
static unsigned venus_free_count;
static struct venus_client venus_clients[VENUS_CLIENTS];
static struct venus_wait venus_waits[VENUS_WAITS];
static uint64_t venus_last_call;
static pthread_t venus_reporter;
static int venus_reporter_stop, venus_reporter_started;

/* SUBMIT streams run on a task of their own, in order, like a virtqueue: a
 * stream may wait for a ring (vkWaitRingSeqnoMESA) whose thread needs the
 * controller for a memory region, so the controller must stay in its loop.
 * The caller's slot stays its own until the reply, so the streams and sync
 * arrays are read in place. */
struct venus_job
{
    struct venus_job *next;
    struct AROSRestrictedWork work;
    int client;
    uint32_t count, status;
    struct avs_batch batches[16];
    uint32_t ids[16][64];
    uint64_t values[16][64];
};
static struct venus_job *venus_jobs_head, **venus_jobs_tail = &venus_jobs_head, *venus_jobs_done;
static pthread_mutex_t venus_jobs_lock;
static pthread_cond_t venus_jobs_cond;
static pthread_t venus_worker;
static int venus_worker_stop, venus_worker_started;
static void *venus_reporter_main(void *unused);
static struct venus_call venus_call;
static struct Task *venus_controller;
static OOP_Object *venus_native;
static OOP_MethodID venus_native_gipa_id;
static avs_void_function venus_native_code;
static struct Library *venus_lavapipe;
static int venus_started;

static uint64_t venus_now(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_REALTIME, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/* Guest addresses: downward from the shared-view top, reused by exact size */
static uint64_t venus_reserve_guest(uint64_t size)
{
    uint64_t total = (size + 65535) & ~UINT64_C(65535), at;
    unsigned i;

    for (i = 0; i < venus_free_count; i++)
        if (venus_free[i].size == total)
        {
            at = venus_free[i].guest;
            venus_free[i] = venus_free[--venus_free_count];
            return at;
        }
    at = (next_shared_top - total) & ~UINT64_C(65535);
    if (at < next_view || at > next_shared_top)
        return 0;
    next_shared_top = at;
    return at;
}

static void venus_release_guest(uint64_t guest, uint64_t size)
{
    if (venus_free_count < VENUS_REGIONS)
        venus_free[venus_free_count++] = (struct venus_free_range){
            guest, (size + 65535) & ~UINT64_C(65535)};
}

/* ---- Region operations, on the controller task ---- */

static void *region_create(size_t size, size_t alignment, int *handle)
{
    uint64_t bytes = (size + 4095) & ~UINT64_C(4095), guest, object, at;
    void *native;
    int i;

    (void)alignment; /* views and reservations are page aligned */
    for (i = 0; i < VENUS_REGIONS && venus_regions[i].used; i++)
        ;
    if (i == VENUS_REGIONS || !bytes || !(guest = venus_reserve_guest(bytes)))
        return NULL;
    if (!(object = api->create_shared(bytes)))
        goto fail_guest;
    if (!api->reserve_memory(domain, guest, bytes))
        goto fail_object;
    if (!api->attach_shared(domain, guest, object))
        goto fail_reservation;
    for (at = 0; at < bytes; at += 4096)
        if (!api->commit_shared(domain, guest + at, 3))
            goto fail_reservation;
    if (!(native = api->map_shared(object)))
        goto fail_reservation;
    if (!wine_aros_vm_register_mapped(&vm, guest, bytes, 4))
        goto fail_view;
    venus_regions[i] = (struct venus_region){ object, guest, bytes, native, 1, 1, 1 };
    *handle = i;
    return native;

fail_view:
    CHECK(api->unmap_shared(object));
fail_reservation:
    CHECK(api->release_memory(domain, guest));
fail_object:
    CHECK(api->close_shared(object));
fail_guest:
    venus_release_guest(guest, bytes);
    return NULL;
}

static void region_maybe_free(int i)
{
    struct venus_region *r = &venus_regions[i];

    if (r->handles || r->maps)
        return;
    CHECK(wine_aros_vm_forget_image(&vm, r->guest));
    CHECK(api->unmap_shared(r->object));
    CHECK(api->release_memory(domain, r->guest));
    CHECK(api->close_shared(r->object));
    venus_release_guest(r->guest, r->size);
    memset(r, 0, sizeof(*r));
}

/* The native alias of a mapped guest range, wholly inside one region */
static const void *venus_guest_range(uint64_t guest, uint64_t bytes)
{
    unsigned i;

    for (i = 0; i < VENUS_REGIONS; i++)
    {
        const struct venus_region *r = &venus_regions[i];

        if (r->used && r->maps && r->native && guest >= r->guest && bytes <= r->size && guest - r->guest <= r->size - bytes)
            return (const char *)r->native + (guest - r->guest);
    }
    return NULL;
}

static struct venus_region *region_of(int handle)
{
    return handle >= 0 && handle < VENUS_REGIONS && venus_regions[handle].used ?
        &venus_regions[handle] : NULL;
}

static int region_by_native(void *ptr)
{
    int i;

    for (i = 0; i < VENUS_REGIONS; i++)
        if (venus_regions[i].used && venus_regions[i].native == ptr)
            return i;
    return -1;
}

enum { CALL_CREATE = 1, CALL_IMPORT, CALL_SHARE, CALL_CLOSE, CALL_UNMAP, CALL_CLIENT_MAP, CALL_CLIENT_UNMAP };

static void venus_serve(struct venus_call *c)
{
    struct venus_region *r;
    int i;

    c->result = NULL;
    c->result_handle = -1;
    switch (c->op)
    {
    case CALL_CREATE:
        c->result = region_create(c->size, c->alignment, &c->result_handle);
        break;
    case CALL_IMPORT:
    case CALL_CLIENT_MAP:
        if ((r = region_of(c->handle)) && c->size <= r->size)
        {
            r->maps++;
            c->result = c->op == CALL_IMPORT ? r->native : (void *)(uintptr_t)r->guest;
        }
        break;
    case CALL_SHARE:
        if ((r = region_of(c->handle)))
        {
            r->handles++;
            c->result_handle = c->handle;
        }
        break;
    case CALL_CLOSE:
        if ((r = region_of(c->handle)) && r->handles)
        {
            r->handles--;
            region_maybe_free(c->handle);
        }
        break;
    case CALL_UNMAP:
        if ((i = region_by_native(c->ptr)) >= 0 && venus_regions[i].maps)
        {
            venus_regions[i].maps--;
            region_maybe_free(i);
        }
        break;
    case CALL_CLIENT_UNMAP:
        if ((r = region_of(c->handle)) && r->maps)
        {
            r->maps--;
            region_maybe_free(c->handle);
        }
        break;
    }
}

/* From any task: direct on the controller, else carried to its loop */
static void venus_carry(struct venus_call *request)
{
    if (FindTask(NULL) == venus_controller)
    {
        venus_serve(request);
        return;
    }
    ObtainSemaphore(&venus_call.lock);
    venus_call.op = request->op;
    venus_call.handle = request->handle;
    venus_call.size = request->size;
    venus_call.alignment = request->alignment;
    venus_call.ptr = request->ptr;
    venus_call.waiter = FindTask(NULL);
    venus_call.signal = AllocSignal(-1);
    CHECK(venus_call.signal >= 0);
    SetSignal(0, 1UL << venus_call.signal);
    __atomic_store_n(&venus_call.pending, 1, __ATOMIC_RELEASE);
    Wait(1UL << venus_call.signal);
    FreeSignal(venus_call.signal);
    request->result = venus_call.result;
    request->result_handle = venus_call.result_handle;
    ReleaseSemaphore(&venus_call.lock);
}

static void *mem_create(size_t size, size_t alignment, int *handle)
{
    struct venus_call c = { .op = CALL_CREATE, .size = size, .alignment = alignment };

    venus_carry(&c);
    *handle = c.result_handle;
    return c.result;
}

static void *mem_import(int handle, size_t size)
{
    struct venus_call c = { .op = CALL_IMPORT, .handle = handle, .size = size };

    venus_carry(&c);
    return c.result;
}

static int mem_share(int handle)
{
    struct venus_call c = { .op = CALL_SHARE, .handle = handle };

    venus_carry(&c);
    return c.result_handle;
}

static void mem_close(int handle)
{
    struct venus_call c = { .op = CALL_CLOSE, .handle = handle };

    venus_carry(&c);
}

static void mem_unmap(void *ptr, size_t size)
{
    struct venus_call c = { .op = CALL_UNMAP, .ptr = ptr, .size = size };

    venus_carry(&c);
}

static void *mem_client_map(int handle, size_t size)
{
    struct venus_call c = { .op = CALL_CLIENT_MAP, .handle = handle, .size = size };

    venus_carry(&c);
    return c.result;
}

static void mem_client_unmap(int handle, void *addr, size_t size)
{
    struct venus_call c = { .op = CALL_CLIENT_UNMAP, .handle = handle, .ptr = addr, .size = size };

    venus_carry(&c);
}

static const struct avs_memory_ops venus_memory =
{
    .create = mem_create,
    .import = mem_import,
    .share = mem_share,
    .close = mem_close,
    .unmap = mem_unmap,
    .client_map = mem_client_map,
    .client_unmap = mem_client_unmap,
};

static avs_void_function venus_native_gipa(void *instance, const char *name)
{
    struct pHidd_Vulkan_GetInstanceProcAddr msg = {
        .mID = venus_native_gipa_id, .instance = instance, .pName = name,
    };

    return (avs_void_function)OOP_DoMethod(venus_native, (OOP_Msg)&msg);
}

static void venus_vkr_line(const char *line, void *data)
{
    (void)data;
    bug("[WGFXVKR] %s\n", line);
}

static int venus_start(void)
{
    struct TagItem tags[] = { { 0, VULKAN_INTERFACE_VERSION }, { TAG_DONE, 0 } };
    OOP_AttrBase attrs;

    if (venus_started)
        return venus_started > 0;
    venus_started = -1;
    venus_controller = FindTask(NULL);
    InitSemaphore(&venus_call.lock);
    /* A headless consumer: no display to ask, the software driver directly.
       Its class comes with lavapipe.hidd, which opens vulkan.hidd. */
    if (!(venus_lavapipe = OpenLibrary((CONST_STRPTR)"lavapipe.hidd", 0)) ||
        !(attrs = OOP_ObtainAttrBase((CONST_STRPTR)IID_Hidd_Vulkan)))
        return 0;
    tags[0].ti_Tag = attrs + aoHidd_Vulkan_InterfaceVersion;
    venus_native = OOP_NewObject(NULL, (CONST_STRPTR)"hidd.vulkan.lavapipe", tags);
    OOP_ReleaseAttrBase((CONST_STRPTR)IID_Hidd_Vulkan);
    if (!venus_native || !(VenusRendererBase = OpenLibrary((CONST_STRPTR)"venusrenderer.library", 0)))
        return 0;
    venus_native_gipa_id = OOP_GetMethodID((CONST_STRPTR)IID_Hidd_Vulkan, moHidd_Vulkan_GetInstanceProcAddr);
    venus_native_code = venus_native_gipa(NULL, "vkGetInstanceProcAddr");
    if (!avs_server_init(&venus_memory, venus_native_gipa))
        return 0;
    venus_started = 1;
    avs_set_logger(venus_vkr_line, NULL);
    bug("[WCONVENUS] renderer over lavapipe\n");
    return 1;
}

static uint8_t *venus_staging(int client, uint64_t slot, uint64_t bytes)
{
    struct venus_region *r = region_of(venus_clients[client].staging);

    if (!r || slot >= AVS_STAGING_SLOTS ||
        bytes > AVS_STAGING_BYTES - slot * AVS_STAGING_SLOT_BYTES)
        return NULL;
    return (uint8_t *)r->native + slot * AVS_STAGING_SLOT_BYTES;
}

static void venus_reply(struct AROSRestrictedWork *work, uint32_t status,
                        uint64_t r1, uint64_t r2, uint64_t r3)
{
    uint64_t reply[32] = { status, r1, r2, r3 };

    memcpy(work->bytes, reply, 256);
    CHECK(complete_work(work));
}

static int venus_client(uint64_t id)
{
    return id >= 1 && id <= VENUS_CLIENTS && venus_clients[id - 1].client ? (int)id - 1 : -1;
}

/* SUBMIT: batch records, streams and sync arrays inside the client's slots */
static uint32_t venus_submit(int client, uint64_t slot, uint64_t count, struct venus_job *job)
{
    uint64_t room = AVS_STAGING_BYTES - (slot < AVS_STAGING_SLOTS ? slot * AVS_STAGING_SLOT_BYTES : AVS_STAGING_BYTES);
    uint8_t *base = venus_staging(client, slot, 0);
    struct avs_wire_batch *wire = (struct avs_wire_batch *)base;
    struct avs_batch *batches = job->batches;
    uint32_t (*ids)[64] = job->ids;
    uint64_t (*values)[64] = job->values;
    uint64_t i;

    if (!base || !count || count > 16 || count * sizeof(*wire) > room)
        return 0xc000000du;
    for (i = 0; i < count; i++)
    {
        struct avs_wire_batch b = wire[i]; /* one copy: the guest may change it */

        if (b.cs_offset > room || b.cs_size > room - b.cs_offset || b.sync_count > 64 ||
            b.ids_offset > room || b.sync_count * sizeof(uint32_t) > room - b.ids_offset ||
            b.values_offset > room || b.sync_count * sizeof(uint64_t) > room - b.values_offset)
            return 0xc000000du;
        memcpy(ids[i], base + b.ids_offset, b.sync_count * sizeof(uint32_t));
        memcpy(values[i], base + b.values_offset, b.sync_count * sizeof(uint64_t));
        batches[i] = (struct avs_batch){
            .cs = base + b.cs_offset, .cs_size = b.cs_size, .ring_idx = b.ring_idx,
            .timeline = b.timeline != 0, .sync_count = b.sync_count,
            .sync_ids = ids[i], .sync_values = values[i],
        };
    }
    job->client = client;
    job->count = (uint32_t)count;
    return 0;
}

static void *venus_worker_main(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&venus_jobs_lock);
    for (;;)
    {
        struct venus_job *job;

        while (!venus_jobs_head && !__atomic_load_n(&venus_worker_stop, __ATOMIC_ACQUIRE))
            pthread_cond_wait(&venus_jobs_cond, &venus_jobs_lock);
        if (!(job = venus_jobs_head))
            break;
        if (!(venus_jobs_head = job->next))
            venus_jobs_tail = &venus_jobs_head;
        pthread_mutex_unlock(&venus_jobs_lock);
        job->status = avs_submit(venus_clients[job->client].client, job->batches, job->count) ? 0 : 0xc0000001u;
        pthread_mutex_lock(&venus_jobs_lock);
        job->next = venus_jobs_done;
        venus_jobs_done = job;
    }
    pthread_mutex_unlock(&venus_jobs_lock);
    return NULL;
}

/* The controller answers finished streams from its loop */
static void venus_jobs_poll(void)
{
    struct venus_job *done, *job;

    if (!__atomic_load_n(&venus_jobs_done, __ATOMIC_ACQUIRE))
        return;
    pthread_mutex_lock(&venus_jobs_lock);
    done = venus_jobs_done;
    venus_jobs_done = NULL;
    pthread_mutex_unlock(&venus_jobs_lock);
    while ((job = done))
    {
        done = job->next;
        venus_reply(&job->work, job->status, 0, 0, 0);
        free(job);
    }
}

static void venus_dispatch(struct AROSRestrictedWork *work, const uint64_t *words)
{
    /* words[4..11] are x0..x7: operation, client, arguments */
    uint64_t op = words[4], id = words[5], a2 = words[6], a3 = words[7], a4 = words[8], a5 = words[9];

    __atomic_store_n(&venus_last_call, venus_now(), __ATOMIC_RELEASE);
    if (!venus_reporter_started && !pthread_create(&venus_reporter, NULL, venus_reporter_main, NULL))
        venus_reporter_started = 1;
    int c = venus_client(id);
    struct avs_client *client = c >= 0 ? venus_clients[c].client : NULL;
    uint8_t *data;
    void *addr = NULL;
    unsigned i;

    if (op == AVS_OP_CONNECT)
    {
        for (i = 0; i < VENUS_CLIENTS && venus_clients[i].client; i++)
            ;
        if (i == VENUS_CLIENTS || !venus_start() ||
            !(venus_clients[i].client = avs_connect("wine")))
        {
            venus_reply(work, 0xc0000001u, 0, 0, 0);
            return;
        }
        if (!region_create(AVS_STAGING_BYTES, 4096, &venus_clients[i].staging))
        {
            avs_disconnect(venus_clients[i].client);
            venus_clients[i].client = NULL;
            venus_reply(work, 0xc0000017u, 0, 0, 0);
            return;
        }
        venus_regions[venus_clients[i].staging].maps++;
        venus_reply(work, 0, i + 1, venus_regions[venus_clients[i].staging].guest, AVS_STAGING_BYTES);
        return;
    }
    if (!client)
    {
        venus_reply(work, 0xc0000008u, 0, 0, 0);
        return;
    }
    switch (op)
    {
    case AVS_OP_DISCONNECT:
        avs_disconnect(client);
        venus_clients[c].client = NULL;
        venus_regions[venus_clients[c].staging].maps--;
        venus_regions[venus_clients[c].staging].handles = 0;
        venus_regions[venus_clients[c].staging].maps = 0;
        region_maybe_free(venus_clients[c].staging);
        venus_reply(work, 0, 0, 0, 0);
        return;
    case AVS_OP_CAPSET:
        data = venus_staging(c, a2, a3);
        venus_reply(work, data && avs_get_capset(client, data, a3) ? 0 : 0xc000000du, 0, 0, 0);
        return;
    case AVS_OP_MAX_TIMELINES:
        venus_reply(work, 0, avs_max_timelines(client), 0, 0);
        return;
    case AVS_OP_BLOB_CREATE:
    {
        uint32_t res = avs_blob_create(client, a2, a3, (uint32_t)a4, &addr);
        venus_reply(work, res ? 0 : 0xc0000017u, res, (uint64_t)(uintptr_t)addr, 0);
        return;
    }
    case AVS_OP_BLOB_UNREF:
        avs_blob_unref(client, (uint32_t)a2);
        venus_reply(work, 0, 0, 0, 0);
        return;
    case AVS_OP_SYNC_CREATE:
    {
        uint32_t sync = avs_sync_create(client, a2);
        venus_reply(work, sync ? 0 : 0xc0000017u, sync, 0, 0);
        return;
    }
    case AVS_OP_SYNC_UNREF:
        avs_sync_unref(client, (uint32_t)a2);
        venus_reply(work, 0, 0, 0, 0);
        return;
    case AVS_OP_SYNC_READ:
        venus_reply(work, 0, avs_sync_read(client, (uint32_t)a2), 0, 0);
        return;
    case AVS_OP_SYNC_WRITE:
        avs_sync_write(client, (uint32_t)a2, a3);
        venus_reply(work, 0, 0, 0, 0);
        return;
    case AVS_OP_SYNC_WAIT:
    {
        size_t values_at = ((size_t)a3 * sizeof(uint32_t) + 7) & ~(size_t)7;
        struct venus_wait *w = NULL;

        data = venus_staging(c, a2, values_at + a3 * sizeof(uint64_t));
        for (i = 0; i < VENUS_WAITS && venus_waits[i].used; i++)
            ;
        if (!data || a3 > 64 || i == VENUS_WAITS)
        {
            venus_reply(work, 0xc000000du, 0, 0, 0);
            return;
        }
        w = &venus_waits[i];
        w->count = (uint32_t)a3;
        memcpy(w->ids, data, a3 * sizeof(uint32_t));
        memcpy(w->values, data + values_at, a3 * sizeof(uint64_t));
        if (avs_sync_ready(client, a4 != 0, w->ids, w->values, w->count))
        {
            venus_reply(work, 0, 0, 0, 0);
            return;
        }
        if (!a5)
        {
            venus_reply(work, 0, 1, 0, 0);
            return;
        }
        w->work = *work;
        w->client = c;
        w->any = a4 != 0;
        w->deadline = a5 > UINT64_MAX - venus_now() ? UINT64_MAX : venus_now() + a5;
        w->used = 1;
        return; /* completed by venus_poll */
    }
    case AVS_OP_SUBMIT:
    {
        struct venus_job *job = malloc(sizeof(*job));
        uint32_t status = job ? venus_submit(c, a2, a3, job) : 0xc0000017u;

        if (!venus_worker_started && !pthread_mutex_init(&venus_jobs_lock, NULL) &&
            !pthread_cond_init(&venus_jobs_cond, NULL) &&
            !pthread_create(&venus_worker, NULL, venus_worker_main, NULL))
            venus_worker_started = 1;
        if (status || !venus_worker_started)
        {
            free(job);
            venus_reply(work, status ? status : 0xc0000001u, 0, 0, 0);
            return;
        }
        job->next = NULL;
        job->work = *work;
        pthread_mutex_lock(&venus_jobs_lock);
        *venus_jobs_tail = job;
        venus_jobs_tail = &job->next;
        pthread_cond_signal(&venus_jobs_cond);
        pthread_mutex_unlock(&venus_jobs_lock);
        return; /* completed by venus_poll */
    }
    }
    venus_reply(work, 0xc0000002u, 0, 0, 0);
}

/* No Venus call for this long: report who waits for what. Software rendering
 * under TCG can be this slow, so this is a diagnostic and never a verdict. */
#define VENUS_STALL_NS (30ULL * 1000000000)

static void venus_dump_line(const char *line, void *data)
{
    (void)data;
    bug("[WGFXRING] %s\n", line);
}

static void venus_stall_report(uint64_t now)
{
    struct { const char *name; ULONG wait, received; UBYTE state; IPTR sp; } tasks[48];
    unsigned count = 0, i;
    struct Task *task;

    Disable();
    ForeachNode(&SysBase->TaskWait, task)
    {
        if (count == sizeof(tasks) / sizeof(*tasks))
            break;
        tasks[count].name = task->tc_Node.ln_Name;
        tasks[count].wait = task->tc_SigWait;
        tasks[count].received = task->tc_SigRecvd;
        tasks[count].state = task->tc_State;
        tasks[count++].sp = (IPTR)task->tc_SPReg;
    }
    ForeachNode(&SysBase->TaskReady, task)
    {
        if (count == sizeof(tasks) / sizeof(*tasks))
            break;
        tasks[count].name = task->tc_Node.ln_Name;
        tasks[count].wait = task->tc_SigWait;
        tasks[count].received = task->tc_SigRecvd;
        tasks[count].state = task->tc_State;
        tasks[count++].sp = (IPTR)task->tc_SPReg;
    }
    Enable();
    bug("[WGFXSTALL] idle_s=%lu carried=%d tasks_waiting=%u\n", (unsigned long)((now - __atomic_load_n(&venus_last_call, __ATOMIC_ACQUIRE)) / 1000000000),
        (int)__atomic_load_n(&venus_call.pending, __ATOMIC_ACQUIRE), count);
    for (i = 0; i < count; i++)
        bug("[WGFXSTALL] task=%s state=%u wait=%08lx received=%08lx sp=%lx\n", tasks[i].name ? tasks[i].name : "?",
            (unsigned)tasks[i].state, (unsigned long)tasks[i].wait, (unsigned long)tasks[i].received, (unsigned long)tasks[i].sp);
    /* Native thread stacks, with one known code address per module to place them */
    bug("[WGFXSTALL] code avs_connect=%lx lavapipe_gipa=%lx\n",
        (unsigned long)__AROS_GETVECADDR(VenusRendererBase, 5),
        (unsigned long)venus_native_code);
    avs_dump_state(venus_dump_line, NULL);
    for (i = 0; i < count; i++)
    {
        const IPTR *sp = (const IPTR *)tasks[i].sp;
        unsigned word;

        if (!tasks[i].name || strncmp(tasks[i].name, "pthread", 7) || tasks[i].sp >= UINT64_C(0x100000000))
            continue;
        bug("[WGFXSTACK] sp=%lx", (unsigned long)tasks[i].sp);
        for (word = 0; word < 400; word++)
            if (sp[word] >= 0x40000000 && sp[word] < 0x80000000 && !(sp[word] & 3))
                bug(" %lx", (unsigned long)sp[word]);
        bug("\n");
    }
    for (i = 0; i < VENUS_WAITS; i++)
        if (venus_waits[i].used)
            bug("[WGFXSTALL] sync_wait slot=%u client=%u count=%u first_id=%u first_value=%lu\n", i,
                (unsigned)venus_waits[i].client, (unsigned)venus_waits[i].count, (unsigned)venus_waits[i].ids[0],
                (unsigned long)venus_waits[i].values[0]);
}

/* Its own thread: the controller itself may be the one that is stuck */
static void *venus_reporter_main(void *unused)
{
    uint64_t reported = 0;

    (void)unused;
    while (!__atomic_load_n(&venus_reporter_stop, __ATOMIC_ACQUIRE))
    {
        uint64_t last, now;

        usleep(1000000);
        last = __atomic_load_n(&venus_last_call, __ATOMIC_ACQUIRE);
        now = venus_now();
        if (now > last && now - last >= VENUS_STALL_NS && now - reported >= VENUS_STALL_NS)
        {
            reported = now;
            venus_stall_report(now);
        }
    }
    return NULL;
}

/* Each controller loop pass: carried memory calls, then the pending waits */
static void venus_poll(void)
{
    uint64_t now = 0;
    unsigned i;

    venus_jobs_poll();

    if (__atomic_load_n(&venus_call.pending, __ATOMIC_ACQUIRE))
    {
        venus_serve(&venus_call);
        __atomic_store_n(&venus_call.pending, 0, __ATOMIC_RELEASE);
        Signal(venus_call.waiter, 1UL << venus_call.signal);
    }
    for (i = 0; i < VENUS_WAITS; i++)
    {
        struct venus_wait *w = &venus_waits[i];

        if (!w->used)
            continue;
        if (avs_sync_ready(venus_clients[w->client].client, w->any, w->ids, w->values, w->count))
        {
            w->used = 0;
            venus_reply(&w->work, 0, 0, 0, 0);
            continue;
        }
        if (!now)
            now = venus_now();
        if (now >= w->deadline)
        {
            w->used = 0;
            venus_reply(&w->work, 0, 1, 0, 0);
        }
    }
}

/* Process teardown: every client, the renderer, then every shared region */
static void venus_shutdown(void)
{
    unsigned i, left = 0;

    if (venus_reporter_started)
    {
        __atomic_store_n(&venus_reporter_stop, 1, __ATOMIC_RELEASE);
        pthread_join(venus_reporter, NULL);
        venus_reporter_started = 0;
    }
    if (venus_worker_started)
    {
        pthread_mutex_lock(&venus_jobs_lock);
        __atomic_store_n(&venus_worker_stop, 1, __ATOMIC_RELEASE);
        pthread_cond_signal(&venus_jobs_cond);
        pthread_mutex_unlock(&venus_jobs_lock);
        pthread_join(venus_worker, NULL);
        venus_worker_started = 0;
        venus_jobs_poll();
    }
    if (venus_started <= 0)
        return;
    for (i = 0; i < VENUS_CLIENTS; i++)
        if (venus_clients[i].client)
        {
            avs_disconnect(venus_clients[i].client);
            venus_clients[i].client = NULL;
            venus_regions[venus_clients[i].staging].handles = 0;
            venus_regions[venus_clients[i].staging].maps = 0;
            region_maybe_free(venus_clients[i].staging);
        }
    avs_server_fini();
    for (i = 0; i < VENUS_REGIONS; i++)
        if (venus_regions[i].used)
        {
            ++left;
            venus_regions[i].handles = venus_regions[i].maps = 0;
            region_maybe_free(i);
        }
    for (i = 0; i < VENUS_WAITS; i++)
        CHECK(!venus_waits[i].used);
    CloseLibrary(VenusRendererBase);
    OOP_DisposeObject(venus_native);
    venus_native = NULL;
    CloseLibrary(venus_lavapipe);
    venus_started = 0;
    bug("[WCONVENUS] closed regions_left=%u PASS\n", left);
}

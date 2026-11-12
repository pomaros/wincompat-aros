/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifdef WCON_PREFIX_PROFILE_FILE
#include WCON_PREFIX_PROFILE_FILE
#endif
#include <proto/kernel.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <proto/exec.h>
#include <exec/memory.h>
#include <proto/task.h>
#include <proto/utility.h>
#include <resources/task.h>
#include <proto/dos.h>
#include <proto/dos64.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <aros/debug.h>
#ifdef WCON_SYSTEM_FONT_FILE
#include WCON_SYSTEM_FONT_FILE
#endif
#ifdef WCON_DOMAIN_HEADER
#include WCON_DOMAIN_HEADER
#ifndef WCON_RESTRICTED_API
#define WCON_RESTRICTED_API 32
#endif
#else
#include <aros/apple/restricted.h>
#ifndef WCON_RESTRICTED_API
#define WCON_RESTRICTED_API 31
#endif
#endif
/* The accepted ARM64 console loads user32 and owns its class caches; the
 * minimal kernel32-only fixtures (exceptions) declare their absence. */
#ifdef WCON_UNIX_HELPERS
#include "unixlib.h"
#include "../certs/store.h"
static struct pom_cert_store public_roots;
static struct wine_aros_unix_state unix_services;
#endif
/* Windows threads the console joins besides its main thread. */
#ifndef WCON_CONSOLE_THREADS
#define WCON_CONSOLE_THREADS 2
#endif
#ifndef WCON_CONSOLE_CLASSES
#define WCON_CONSOLE_CLASSES 1
#endif
#ifndef WCON_CONSOLE_BYTES
#ifdef WCON_ARM64EC
#define WCON_CONSOLE_BYTES 66
#else
#define WCON_CONSOLE_BYTES 68
#endif
#endif
#if WCON_RESTRICTED_API>=33
#include <stdio.h>
#include <aros/apple/startup.h>
#endif
#if WCON_RESTRICTED_API>=34
#include <aros/apple/jit.h>
#endif
#include "../pe/image.h"
#include "session.h"
#ifdef WGUI_LIFECYCLE
#include "../../tests/w-gui/lifecycle-output.h"
#endif
#include "virtual.h"
#include "process.h"
#include "file.h"
#include "registry.h"
#include "system.h"
#include "token.h"
#include "namespace.h"
#include "alert_many.h"
#include "image_info.h"
#include "process_info.h"
#include "section.h"
#include "view.h"
#include "context.h"
#include "event.h"
#include "thread.h"
#ifdef WCON_WOW64
#include "wow64_teb.h"
static uint64_t wow_start32;
#endif
#include "tls.h"
#include "wait.h"
#include "exit.h"
#include "realtime.h"
#include "luid.h"
#include "kuser.h"
#ifdef WCON_SERVER_TRANSPORT
#include "server_channel.h"
static struct wine_aros_server_channels server_channels;
#ifdef WCON_SERVER_ATOMS
#include "server_atoms.h"
#include "atom_query.h"
#include "mutant.h"
#include "semaphore.h"
static struct wine_aros_mutants mutants;
static struct wine_aros_semaphores semaphores;
static struct wine_aros_atom_queries atom_queries;
static struct wine_aros_atoms server_atoms;
#ifdef WCON_SERVER_CLASSES
#include "server_classes.h"
#include "server_winstation.h"
#include "server_desktop.h"
#include "server_queue.h"
static struct wine_aros_queues server_queues;
static struct wine_aros_desktops server_desktops;
static struct wine_aros_users server_users;
static struct wine_aros_winstations server_winstations;
static struct wine_aros_classes server_classes;
static struct wine_aros_shared_objects shared_objects;
#ifdef WCON_CLIPBOARD_LIBRARY
#include <aros/libcall.h>
#include "../clipboard/service.h"
#include "server_clipboard.h"
#include "server_sent.h"
static struct wine_aros_sent server_sent;
static struct Library *clipboard_library;
static struct wine_aros_clipboard server_clipboard;
static unsigned clipboard_attached;
#ifdef WCON_CLIPBOARD_DEVICE
#include "../clipboard/worker.h"
static struct pc_worker *clipboard_worker;
static unsigned char *clipboard_pending;
static size_t clipboard_pending_bytes;
static uint64_t clipboard_job,clipboard_exports,clipboard_imports;
static uint64_t clipboard_pending_sequence,clipboard_active_sequence,clipboard_ack_sequence;
static uint64_t clipboard_sample_sequence;
static unsigned clipboard_operation,clipboard_refresh_wanted,clipboard_refresh_done;
static int32_t clipboard_native_version;
static uint32_t clipboard_request(void *,struct PomClipRequest *);
static uint32_t clipboard_query(struct PomClipRequest *r)
{
    memset(r,0,sizeof(*r));r->size=sizeof(*r);r->client=server_clipboard.client;
    r->operation=PC_QUERY;return clipboard_request(clipboard_library,r);
}
/* A foreign unacknowledged Windows publication must not be overwritten by an
 * older Native sample. Open ownership is enforced by the Wine provider. */
static int clipboard_local_pending(const struct PomClipRequest *r)
{
    return r->open_client || (r->source==PC_SOURCE_LOCAL && r->sequence &&
                             r->sequence!=clipboard_ack_sequence);
}
static uint32_t clipboard_changed(void *opaque,const void *data,size_t bytes,uint64_t sequence)
{
    (void)opaque;
    unsigned char *copy=malloc(bytes);if(!copy)return 0xc0000017u;
    memcpy(copy,data,bytes);free(clipboard_pending);
    clipboard_pending=copy;clipboard_pending_bytes=bytes;clipboard_pending_sequence=sequence;
    if(clipboard_job && clipboard_operation==PCW_IMPORT)
        pc_worker_cancel(clipboard_worker,clipboard_job);
    return 0;
}
static int clipboard_poll(void)
{
    struct pc_worker_result state;
    if(pc_worker_poll(clipboard_worker,&state) || state.state==PCW_STOPPED)return 0;
    if(state.state==PCW_COMPLETE) {
        unsigned char *data=NULL;
        if(!clipboard_job)return 0;
        if(clipboard_operation==PCW_IMPORT && state.bytes) {
            data=malloc(state.bytes);if(!data)return 0;
        }
        if(pc_worker_collect(clipboard_worker,clipboard_job,data,state.bytes,&state)) {
            free(data);return 0;
        }
        clipboard_job=0;
        if(clipboard_operation==PCW_EXPORT) {
            free(data);
            if(state.status!=PCW_OK || !state.committed || state.version<=0)return 0;
            clipboard_native_version=state.version;clipboard_exports++;
            clipboard_ack_sequence=clipboard_active_sequence;
        } else {
            struct PomClipRequest r;
            if(state.status!=PCW_OK && state.status!=PCW_TEXT && state.status!=PCW_CANCELLED) {
                free(data);return 0;
            }
            if(state.status!=PCW_CANCELLED && clipboard_refresh_wanted) {
                if(clipboard_query(&r)!=PC_OK){free(data);return 0;}
                if(clipboard_local_pending(&r))clipboard_refresh_done=1;
                else if(r.sequence==clipboard_sample_sequence) {
                    if(state.version==clipboard_native_version)clipboard_refresh_done=1;
                    else {
                        r.operation=PC_EXTERNAL;r.format=state.status==PCW_OK?13:0;
                        r.bytes=state.status==PCW_OK?data:NULL;
                        r.length=state.status==PCW_OK?(uint32_t)state.bytes:0;
                        uint32_t code=clipboard_request(clipboard_library,&r);
                        if(code==PC_OK) {
                            clipboard_native_version=state.version;
                            clipboard_imports++;clipboard_refresh_done=1;
                        } else if(code!=PC_BUSY){free(data);return 0;}
                    }
                } /* A changed sequence discards this sample; take a fresh one. */
            }
            free(data);
        }
        if(pc_worker_poll(clipboard_worker,&state))return 0;
    }
    if(state.state==PCW_IDLE && clipboard_pending) {
        if(pc_worker_submit(clipboard_worker,PCW_EXPORT,clipboard_pending,clipboard_pending_bytes,&clipboard_job))return 0;
        clipboard_operation=PCW_EXPORT;clipboard_active_sequence=clipboard_pending_sequence;
        free(clipboard_pending);clipboard_pending=NULL;clipboard_pending_bytes=0;
    } else if(state.state==PCW_IDLE && clipboard_refresh_wanted && !clipboard_refresh_done) {
        struct PomClipRequest r;
        if(clipboard_query(&r)!=PC_OK)return 0;
        if(clipboard_local_pending(&r))clipboard_refresh_done=1;
        else {
            clipboard_sample_sequence=r.sequence;
            if(pc_worker_submit(clipboard_worker,PCW_IMPORT,NULL,0,&clipboard_job))return 0;
            clipboard_operation=PCW_IMPORT;
        }
    }
    return 1;
}
#endif

static uint32_t clipboard_request(void *opaque,struct PomClipRequest *request)
{
    ULONG code=AROS_LC1(ULONG,PomClipboardRequest,
        AROS_LCA(struct PomClipRequest *,request,A0),struct Library *,opaque,5,PomClipboard);
    if(code==PC_OK) {
        if(request->operation==PC_ATTACH)clipboard_attached++;
        else if(request->operation==PC_DETACH)clipboard_attached--;
    }
    return code;
}
static uint32_t user_identity_allocate(void *opaque,uint16_t type,uint32_t pid,uint32_t tid,uint32_t *handle)
{
    (void)opaque;
    struct PomUserRequest r={0};r.size=sizeof(r);r.operation=PU_ALLOCATE;
    r.client=server_clipboard.client;r.type=type;r.pid=pid;r.tid=tid;
    ULONG status=AROS_LC1(ULONG,PomUserRequest,
        AROS_LCA(struct PomUserRequest *,&r,A0),struct Library *,clipboard_library,6,PomClipboard);
    if(status!=PU_OK)return status==PU_LIMIT?0xc0000017u:0xc000000du;
    *handle=r.handle;return 0;
}
static uint32_t user_identity_release(void *opaque,uint32_t handle)
{
    (void)opaque;
    struct PomUserRequest r={0};r.size=sizeof(r);r.operation=PU_RELEASE;
    r.client=server_clipboard.client;r.handle=handle;
    ULONG status=AROS_LC1(ULONG,PomUserRequest,
        AROS_LCA(struct PomUserRequest *,&r,A0),struct Library *,clipboard_library,6,PomClipboard);
    return status==PU_OK?0:0xc0000008u;
}
static uint32_t user_identity_query(void *opaque,uint32_t handle,uint16_t type,struct wine_aros_user_identity *identity)
{
    (void)opaque;
    struct PomUserRequest r={0};r.size=sizeof(r);r.operation=PU_RESOLVE;
    r.client=server_clipboard.client;r.handle=handle;
    ULONG status=AROS_LC1(ULONG,PomUserRequest,
        AROS_LCA(struct PomUserRequest *,&r,A0),struct Library *,clipboard_library,6,PomClipboard);
    if(status!=PU_OK || (type && type!=r.identity.type))return 0xc0000008u;
    *identity=(struct wine_aros_user_identity){r.handle,r.identity.pid,r.identity.tid,r.identity.type};
    return 0;
}
static uint32_t sent_request(void *opaque,struct PomUserMessageRequest *request)
{
    (void)opaque;
    return AROS_LC1(ULONG,PomUserMessageRequest,
        AROS_LCA(struct PomUserMessageRequest *,request,A0),struct Library *,clipboard_library,7,PomClipboard);
}
static uint32_t sent_resolve(void *opaque,uint32_t handle,uint32_t *canonical,uint32_t *pid,uint32_t *tid)
{
    struct wine_aros_user_identity identity;
    uint32_t status=user_identity_query(opaque,handle,1,&identity);
    if(status)return status;
    *canonical=identity.handle;*pid=identity.pid;*tid=identity.tid;return 0;
}
static uint32_t sent_publish(void *opaque,uint64_t channel,uint32_t bits)
{
    (void)opaque;
    return wine_aros_queue_bits(&server_queues,channel,bits,WINE_AROS_SENT_READY_BITS&~bits);
}
static uint64_t wait_clock(void *);
static uint32_t queue_activity_publish(void *opaque,uint64_t channel,uint64_t tid,uint64_t access,unsigned signaled)
{
    (void)opaque;
    if(!channel || !tid || tid>UINT32_MAX)return 0xc000000du;
    struct PomUserMessageRequest r={0};r.size=sizeof(r);r.operation=PUM_OP_QUEUE_PUBLISH;
    r.client=server_clipboard.client;r.tid=(uint32_t)tid;r.value=access;r.argument=signaled;
    r.now_us=wait_clock(NULL);
    if(r.now_us==UINT64_MAX)return 0xc00000bbu;
    uint32_t status=sent_request(NULL,&r);
    return status==PUM_OK?0:status==PUM_LIMIT?0xc0000017u:0xc000000du;
}
static uint32_t sent_hung(void *opaque,uint32_t handle,uint32_t tid,uint64_t now,int *hung)
{
    (void)opaque;(void)now;
    struct PomUserMessageRequest r={0};r.size=sizeof(r);r.operation=PUM_OP_QUEUE_HUNG;
    r.client=server_clipboard.client;r.tid=tid;r.message.window=handle;r.now_us=wait_clock(NULL);
    if(r.now_us==UINT64_MAX)return 0xc00000bbu;
    uint32_t status=sent_request(NULL,&r);
    if(status!=PUM_OK)return status==PUM_NOT_FOUND?0xc0000008u:0xc000000du;
    if(r.value>1)return 0xc000000du;
    *hung=(int)r.value;return 0;
}
static uint32_t sent_receive(void *opaque,uint64_t channel,unsigned char *reply,size_t capacity,int *found)
{return wine_aros_sent_receive(opaque,channel,reply,capacity,found);}
static uint32_t clipboard_window(void *opaque,uint64_t owner,uint32_t window,uint32_t *mapped)
{
    struct wine_aros_root_info info;
    (void)opaque;
    struct PomUserRequest r={0};r.size=sizeof(r);r.operation=PU_QUERY;
    r.client=server_clipboard.client;r.handle=window;
    ULONG status=AROS_LC1(ULONG,PomUserRequest,
        AROS_LCA(struct PomUserRequest *,&r,A0),struct Library *,clipboard_library,6,PomClipboard);
    if(status!=PU_OK || r.identity.client!=owner || r.identity.type!=1)return 0xc0000008u;
    if(owner==server_clipboard.client && !wine_aros_desktop_root_info(&server_desktops,window,&info))return 0xc0000008u;
    *mapped=window;return 0;
}
#endif

#endif
#endif
#endif
#include <time.h>
#include <unistd.h>
#include <sys/utsname.h>
/* Fail compilation if the generic restore record drifts from Wine's transport. */
_Static_assert(AROS_RESTRICTED_RESTORE_CONTEXT==0xa550,"restore trap ABI");
_Static_assert(sizeof(struct AROSRestrictedContext)==800,"restore record size");
_Static_assert(offsetof(struct AROSRestrictedContext,x)==0,"restore GP");
_Static_assert(offsetof(struct AROSRestrictedContext,sp)==248,"restore SP");
_Static_assert(offsetof(struct AROSRestrictedContext,pc)==256,"restore PC");
_Static_assert(offsetof(struct AROSRestrictedContext,nzcv)==264,"restore NZCV");
_Static_assert(offsetof(struct AROSRestrictedContext,simd)==272,"restore SIMD");
_Static_assert(offsetof(struct AROSRestrictedContext,fpcr)==784,"restore FPCR");
_Static_assert(offsetof(struct AROSRestrictedContext,fpsr)==792,"restore FPSR");
APTR KernelBase,TaskResBase;
struct UtilityBase *UtilityBase;
static uint64_t main_affinity;
extern const unsigned char WineBootstrap[],WineBootstrapEnd[],RawNtdll[],RawNtdllEnd[];
extern const unsigned char RawConsole[],RawConsoleEnd[],__wine_aros_dispatcher[],__wine_aros_unix_call[];
#ifdef WCON_WOW64
extern const unsigned char RawWowNtdll[],RawWowNtdllEnd[];
#endif
static const struct AROSRestrictedAPI *api;
static uint64_t domain;
static struct AROSRestrictedResult result;
static struct wine_aros_vm vm;
static struct wine_aros_kuser kuser;
static uint64_t kuser_backing;
static struct wine_aros_files files;
static struct wine_aros_events events;
static struct wine_aros_threads threads;
static struct wine_aros_tls tls;
struct deferred_work {struct deferred_work *next;struct AROSRestrictedWork work;};
static struct deferred_work *deferred_head,**deferred_tail=&deferred_head;
static struct wine_aros_waits waits;
static struct wine_aros_exit process_exit;
static unsigned joined_workers;
static uint32_t worker_exits;
static struct wine_aros_thread *main_object;
static struct wine_aros_handles handles;
static struct wine_aros_names names;
static struct wine_aros_registry registry;
static struct wine_aros_system system_info;
static struct wine_aros_token token;
static struct wine_aros_namespace object_namespace;
static struct wine_aros_image_info image_info;
static struct wine_aros_process_info process_info;
static struct wine_aros_sections sections;
static struct wine_aros_views views;
static int finished;
#define CHECK(x) do { if(!(x)) { bug("[WCONPROCESS] FAIL line=%d\n",__LINE__);abort(); } } while(0)
#ifdef WCON_SERVER_ATOMS
static uint32_t acquire_extra_wait(void *unused,uint64_t handle,struct wine_aros_waitable *out)
{
    (void)unused;uint32_t status=wine_aros_mutant_wait(&mutants,handle,out);
    if(status==0xc0000008u)status=wine_aros_semaphore_wait(&semaphores,handle,out);
#ifdef WCON_SERVER_CLASSES
    if(status==0xc0000008u)status=wine_aros_queue_wait(&server_queues,handle,out);
#endif
    return status;
}
#endif
static int complete_work(struct AROSRestrictedWork *work)
{
#ifdef WCON_SERVER_CLASSES
    CHECK(!shared_objects.poisoned && !server_desktops.failed && !server_queues.failed);
#endif
    return api->complete(work);
}
#define NTDLL UINT64_C(0x200000000)
#ifdef WCON_WOW64
#define EXE UINT64_C(0x00400000)
/* Keep the fixed WoW64 structures below QEMU's physical RAM/loader window. */
#define TEB UINT64_C(0x30000000)
#define PEB UINT64_C(0x30100000)
#else
#define EXE UINT64_C(0x204000000)
#define TEB UINT64_C(0x201000000)
#define PEB UINT64_C(0x201010000)
#endif
#define STACK_BYTES (256*1024)
struct region { uint64_t base,size; unsigned char *bytes; };
/* Bootstrap regions: ntdll, the executable, the process parameters and, when
 * system32 holds apisetschema.dll, the apiset map */
static unsigned region_count=3;
static uint32_t le32(const unsigned char *p) { return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static int reserve_vm(void *p,uint64_t a,uint64_t n) { (void)p;return api->reserve_memory(domain,a,n); }
static int commit_vm(void *p,uint64_t a,unsigned n) { (void)p;return api->commit_memory(domain,a,n); }
static int decommit_vm(void *p,uint64_t a) { (void)p;return api->decommit_memory(domain,a); }
static int release_vm(void *p,uint64_t a) { (void)p;return api->release_memory(domain,a); }
static int protect_vm(void *p,uint64_t a,unsigned n) { (void)p;return api->protect_memory(domain,a,n); }
/* C: is the actual isolated run volume. NT names have already been checked
 * and converted by the Wine backend; this provider owns native DOS resources. */
static uint32_t dos_status(LONG error)
{
    switch(error) {
    case ERROR_OBJECT_NOT_FOUND:return 0xc0000034u;
    case ERROR_OBJECT_EXISTS:return 0xc0000035u;
    case ERROR_DIR_NOT_FOUND:return 0xc000003au;
    case ERROR_OBJECT_WRONG_TYPE:return 0xc0000103u;
    case ERROR_OBJECT_IN_USE:return 0xc0000043u;
    case ERROR_ACTION_NOT_KNOWN:case ERROR_NOT_IMPLEMENTED:return 0xc00000bbu;
    case ERROR_NO_FREE_STORE:return 0xc0000017u;
    case ERROR_READ_PROTECTED:case ERROR_WRITE_PROTECTED:case ERROR_DELETE_PROTECTED:return 0xc0000022u;
    default:return 0xc0000001u;
    }
}
struct native_directory { BPTR lock;struct FileInfoBlock *fib;uint64_t block_size; };
static uint32_t open_directory(void *unused,const char *relative,uint64_t *native)
{
    (void)unused;char name[272];
    size_t length=strlen(relative);if(length>256)return 0xc0000033u;
    memcpy(name,"VMWORK0:",8);memcpy(name+8,relative,length+1);
    BPTR lock=Lock((CONST_STRPTR)name,ACCESS_READ);
    if(!lock)return dos_status(IoErr());
    struct native_directory *d=calloc(1,sizeof(*d));
    if(!d){UnLock(lock);return 0xc0000017u;}
    d->lock=lock;d->fib=AllocDosObject(DOS_FIB,NULL);
    if(!d->fib){UnLock(lock);free(d);return 0xc0000017u;}
    uint32_t status=0;
    if(!Examine64(lock,d->fib,NULL))status=dos_status(IoErr());
    else if(d->fib->fib_DirEntryType<=0)status=0xc0000103u;
    if(status){FreeDosObject(DOS_FIB,d->fib);UnLock(lock);free(d);return status;}
    struct InfoData disk;
    if(Info(lock,&disk) && disk.id_BytesPerBlock>0)d->block_size=(uint64_t)disk.id_BytesPerBlock;
    *native=(uint64_t)(uintptr_t)d;
    bug("[WCONPROCESS] real AROS directory opened name=%s\n",name);
    return 0;
}
/* Prepare all controller resources before the mutating filesystem request.
 * CreateDir atomically returns either a new directory lock or a real error. */
static uint32_t create_directory(void *unused,const char *relative,uint64_t *native)
{
    (void)unused;char name[272];size_t length=strlen(relative);
    if(length>256)return 0xc0000033u;
    memcpy(name,"VMWORK0:",8);memcpy(name+8,relative,length+1);
    struct native_directory *d=calloc(1,sizeof(*d));if(!d)return 0xc0000017u;
    d->fib=AllocDosObject(DOS_FIB,NULL);
    if(!d->fib){free(d);return 0xc0000017u;}
    d->lock=CreateDir((CONST_STRPTR)name);
    if(!d->lock) {
        LONG error=IoErr();FreeDosObject(DOS_FIB,d->fib);free(d);
        /* Missing parent components of a create are PATH_NOT_FOUND, not a
         * missing existing leaf; Shell32 uses this to recurse through parents. */
        return error==ERROR_OBJECT_NOT_FOUND || error==ERROR_DIR_NOT_FOUND?0xc000003au:dos_status(error);
    }
    struct InfoData disk;
    if(Info(d->lock,&disk) && disk.id_BytesPerBlock>0)d->block_size=disk.id_BytesPerBlock;
    *native=(uint64_t)(uintptr_t)d;
    bug("[WCONPROCESS] real AROS directory created name=%s\n",name);
    return 0;
}
/* The qualification volume uses UTC DOS DateStamps. Only its available write
 * time is exposed; DOS has no independent creation/access/change timestamps. */
static uint32_t query_attributes(void *unused,const char *relative,struct wine_aros_file_basic *out)
{
    (void)unused;char name[272];struct FileInfoBlock info;
    size_t length=strlen(relative);if(length>256)return 0xc0000033u;
    memcpy(name,"VMWORK0:",8);memcpy(name+8,relative,length+1);
    BPTR lock=Lock((CONST_STRPTR)name,ACCESS_READ);
    if(!lock)return dos_status(IoErr());
    BOOL examined=Examine64(lock,&info,NULL);LONG error=examined?0:IoErr();
    struct InfoData disk;uint64_t block_size=0;
    if(examined && Info(lock,&disk) && disk.id_BytesPerBlock>0)block_size=disk.id_BytesPerBlock;
    UnLock(lock);
    if(!examined)return dos_status(error);
    if(info.fib_Date.ds_Minute<0 || info.fib_Date.ds_Minute>=1440 ||
       info.fib_Date.ds_Tick<0 || info.fib_Date.ds_Tick>=60*TICKS_PER_SECOND)return 0xc000000du;
    int64_t seconds=INT64_C(11896934400)+(int64_t)info.fib_Date.ds_Days*86400+
        (int64_t)info.fib_Date.ds_Minute*60+info.fib_Date.ds_Tick/TICKS_PER_SECOND;
    if(seconds<0 || seconds>INT64_MAX/10000000-1)return 0xc000000du;
    memset(out,0,sizeof(*out));
    out->write=(uint64_t)seconds*10000000+(info.fib_Date.ds_Tick%TICKS_PER_SECOND)*(10000000/TICKS_PER_SECOND);
    out->attributes=info.fib_DirEntryType>0?0x10u:0;
    if(info.fib_Protection&FIBF_WRITE)out->attributes|=1;
    if(!out->attributes)out->attributes=0x80;
    if(info.fib_DirEntryType<0)out->size=info.fib_Size64;
    if(block_size && info.fib_NumBlocks64>UINT64_MAX/block_size)return 0xc0000095u;
    out->allocation=info.fib_NumBlocks64*block_size;
    return 0;
}
static void close_directory(void *unused,uint64_t native)
{
    (void)unused;struct native_directory *d=(void *)(uintptr_t)native;
    FreeDosObject(DOS_FIB,d->fib);UnLock(d->lock);free(d);
}
static uint32_t next_directory(void *unused,uint64_t native,int restart,struct wine_aros_directory_entry *out)
{
    (void)unused;struct native_directory *d=(void *)(uintptr_t)native;
    if(restart && !Examine64(d->lock,d->fib,NULL))return dos_status(IoErr());
    if(!ExNext64(d->lock,d->fib,NULL)) {
        LONG error=IoErr();return error==ERROR_NO_MORE_ENTRIES?0x80000006u:dos_status(error);
    }
    struct FileInfoBlock *f=d->fib;size_t n=0;
    while(n<sizeof(f->fib_FileName) && f->fib_FileName[n])++n;
    if(n==sizeof(f->fib_FileName) || n>=sizeof(out->name))return 0xc0000033u;
    if(f->fib_Date.ds_Minute<0 || f->fib_Date.ds_Minute>=1440 || f->fib_Date.ds_Tick<0 ||
       f->fib_Date.ds_Tick>=60*TICKS_PER_SECOND)return 0xc000000du;
    int64_t seconds=INT64_C(11896934400)+(int64_t)f->fib_Date.ds_Days*86400+
        (int64_t)f->fib_Date.ds_Minute*60+f->fib_Date.ds_Tick/TICKS_PER_SECOND;
    if(seconds<0 || seconds>INT64_MAX/10000000-1)return 0xc000000du;
    memset(out,0,sizeof(*out));memcpy(out->name,f->fib_FileName,n);
    out->basic.write=(uint64_t)seconds*10000000+(f->fib_Date.ds_Tick%TICKS_PER_SECOND)*(10000000/TICKS_PER_SECOND);
    out->basic.attributes=f->fib_DirEntryType>0?0x10u:0;
    if(f->fib_Protection&FIBF_WRITE)out->basic.attributes|=1;
    if(!out->basic.attributes)out->basic.attributes=0x80;
    if(f->fib_DirEntryType<0)out->size=f->fib_Size64;
    if(d->block_size && f->fib_NumBlocks64>UINT64_MAX/d->block_size)return 0xc0000095u;
    out->allocation=f->fib_NumBlocks64*d->block_size;
    return 0;
}
/* PEB.ApiSetMap, as Wine's Unix loader finds it: the .apiset section of
 * system32\\apisetschema.dll. Its entries are offsets from the map, so the
 * section is copied as is. Without the DLL the map stays absent. */
static void load_apiset(struct region *r)
{
    BPTR file=Open((CONST_STRPTR)"VMWORK0:windows/system32/apisetschema.dll",MODE_OLDFILE);
    struct FileInfoBlock info;unsigned char *image;
    if(!file)return;
    CHECK(ExamineFH(file,&info) && info.fib_Size>0x200 && info.fib_Size<=0x1000000);
    image=malloc(info.fib_Size);CHECK(image);
    CHECK(Read(file,image,info.fib_Size)==info.fib_Size);Close(file);
    uint32_t nt=le32(image+0x3c);CHECK(nt+24<(uint32_t)info.fib_Size && le32(image+nt)==0x4550);
    unsigned sections=image[nt+6]|image[nt+7]<<8,optional=image[nt+20]|image[nt+21]<<8;
    const unsigned char *sec=image+nt+24+optional;
    for(unsigned i=0;i<sections;++i,sec+=40) {
        CHECK(sec+40<=image+info.fib_Size);
        if(memcmp(sec,".apiset",8))continue;
        uint32_t bytes=le32(sec+8),raw=le32(sec+20);
        CHECK(raw<(uint32_t)info.fib_Size && bytes<=(uint32_t)info.fib_Size-raw && le32(image+raw)==6 && le32(image+raw+4)<=bytes);
        r->base=0;r->size=bytes;
        unsigned lazy=vm.lazy;vm.lazy=0;
        CHECK(!wine_aros_vm_allocate(&vm,&r->base,&r->size,0x3000,4));
        vm.lazy=lazy;
        r->bytes=calloc(1,r->size);CHECK(r->bytes);memcpy(r->bytes,image+raw,bytes);
        region_count=4;
        bug("[WCONPROCESS] apiset map=%lx bytes=%u\n",(unsigned long)r->base,(unsigned)bytes);
        break;
    }
    CHECK(region_count==4);free(image);
}
static uint32_t open_file(void *unused,const char *relative,uint64_t *native,uint64_t *size)
{
    (void)unused;char name[272];struct FileInfoBlock info;
    size_t length=strlen(relative);if(length>256)return 0xc0000033u;
    memcpy(name,"VMWORK0:",8);memcpy(name+8,relative,length+1);
    BPTR file=Open((CONST_STRPTR)name,MODE_OLDFILE);
    if(!file)return dos_status(IoErr());
    if(!ExamineFH(file,&info)) {uint32_t status=dos_status(IoErr());Close(file);return status;}
    if(info.fib_DirEntryType>=0) {Close(file);return 0xc00000bau;}
    if(info.fib_Size<0 || (uint64_t)info.fib_Size>INT32_MAX) {Close(file);return 0xc00000bbu;}
    *native=(uint64_t)file;*size=(uint64_t)info.fib_Size;
    bug("[WCONPROCESS] real AROS file opened name=%s bytes=%lu\n",name,(unsigned long)*size);
    return 0;
}
/* DOS 50.88 reports this outcome from the same exclusive filesystem open;
 * never infer it from a prior Lock or Examine. */
static uint32_t overwrite_file(void *unused,const char *relative,uint64_t *native,uint64_t *size,uint64_t *information)
{
    (void)unused;char name[272];ULONG outcome=0;
    size_t length=strlen(relative);if(length>256)return 0xc0000033u;
    memcpy(name,"VMWORK0:",8);memcpy(name+8,relative,length+1);
    BPTR file=OpenWithInfo((CONST_STRPTR)name,MODE_NEWFILE,&outcome);
    if(!file)return dos_status(IoErr());
    if(outcome!=OPENINFO_CREATED && outcome!=OPENINFO_TRUNCATED) {Close(file);return 0xc0000001u;}
    *native=(uint64_t)file;*size=0;*information=outcome==OPENINFO_CREATED?2:3;
    bug("[WCONPROCESS] real AROS overwrite name=%s information=%lu\n",name,(unsigned long)*information);
    return 0;
}
static uint32_t read_file(void *unused,uint64_t native,uint64_t offset,void *buffer,size_t length,size_t *read)
{
    (void)unused;
    if(offset>INT32_MAX || length>INT32_MAX || length>(uint64_t)INT32_MAX-offset)return 0xc00000bbu;
    if(!length) {*read=0;return 0;}
    if(Seek((BPTR)native,(LONG)offset,OFFSET_BEGINNING)==-1)return dos_status(IoErr());
    LONG actual=Read((BPTR)native,buffer,(LONG)length);
    if(actual<0)return dos_status(IoErr());
    *read=(size_t)actual;return 0;
}
static uint32_t write_file(void *unused,uint64_t native,uint64_t offset,const void *buffer,size_t length,size_t *written)
{
    (void)unused;
    if(offset>INT32_MAX || length>INT32_MAX || length>(uint64_t)INT32_MAX-offset)return 0xc00000bbu;
    if(!length) {*written=0;return 0;}
    if(Seek((BPTR)native,(LONG)offset,OFFSET_BEGINNING)==-1)return dos_status(IoErr());
    LONG actual=Write((BPTR)native,(APTR)buffer,(LONG)length);
    if(actual<0)return dos_status(IoErr());
    *written=(size_t)actual;return 0;
}
struct native_output {BPTR handle;unsigned leases;uint64_t bytes;};
static struct native_output stdout_binding;
static uint32_t write_output(void *opaque,uint64_t native,const void *buffer,size_t length,size_t *written)
{
    struct native_output *o=opaque;
    if(!o || !o->leases || native!=(uint64_t)o->handle)return 0xc0000008u;
    if(length>INT32_MAX)return 0xc00000bbu;
    LONG actual=length?Write(o->handle,(APTR)buffer,(LONG)length):0;
    if(actual<0)return dos_status(IoErr());
    if((size_t)actual>length)return 0xc0000001u;
    o->bytes+=(uint64_t)actual;*written=(size_t)actual;
#ifdef WCON_VENUS
    /* Graphics programs report their verdict on stdout: echo it */
    for(LONG at=0;at<actual;) {
        char line[129];LONG n=actual-at<128?actual-at:128;
        memcpy(line,(const char *)buffer+at,n);line[n]=0;at+=n;
        bug("[WCONSTDOUT] %s",line);
    }
#endif
    return 0;
}
static void release_output(void *opaque,uint64_t native)
{
    struct native_output *o=opaque;CHECK(o && o->leases==1 && native==(uint64_t)o->handle);
    /* Output() belongs to our native caller; release only the borrowed lease. */
    o->leases=0;
}
#ifdef WCON_VENUS
/* Standard error goes to the debug log: graphics drivers report there */
static unsigned stderr_leases;
static uint32_t write_debug(void *opaque,uint64_t native,const void *buffer,size_t length,size_t *written)
{
    if(opaque!=&stderr_leases || !stderr_leases || native!=(uint64_t)(uintptr_t)&stderr_leases)return 0xc0000008u;
    for(size_t at=0;at<length;) {
        char line[129];size_t n=length-at<128?length-at:128;
        memcpy(line,(const char *)buffer+at,n);line[n]=0;at+=n;
        bug("[WCONSTDERR] %s",line);
    }
    *written=length;return 0;
}
static void release_debug(void *opaque,uint64_t native)
{
    CHECK(opaque==&stderr_leases && stderr_leases==1 && native==(uint64_t)(uintptr_t)&stderr_leases);
    stderr_leases=0;
}
#endif
static void close_file(void *unused,uint64_t native) {(void)unused;CHECK(Close((BPTR)native));}
static uint32_t same_file(void *unused,uint64_t first,uint64_t second)
{
    (void)unused;BPTR a=DupLockFromFH((BPTR)first);if(!a)return dos_status(IoErr());
    BPTR b=DupLockFromFH((BPTR)second);
    if(!b) {uint32_t status=dos_status(IoErr());UnLock(a);return status;}
    LONG same=SameLock(a,b);UnLock(b);UnLock(a);
    if(same==LOCK_SAME)return 0;
    if(same==LOCK_DIFFERENT || same==LOCK_SAME_VOLUME)return 0xc00000d4u;
    return 0xc0000001u;
}
/* Native provider check, separate from Windows execution. The harness supplies
 * a fresh isolated VMWORK0; no validated image or external volume is changed. */
static void check_open_info(const char *session)
{
    char path[96];CHECK(pom_session_file(path,sizeof(path),"VMWORK0:w-con-open-info-probe",session,".tmp"));
    static const char data[]="native open outcome";
    char buffer[sizeof(data)];struct FileInfoBlock stat;ULONG info=99,other=99;
    BPTR file=OpenWithInfo((CONST_STRPTR)path,MODE_NEWFILE,&info);
    CHECK(file && info==OPENINFO_CREATED);
    CHECK(Write(file,(APTR)data,(LONG)sizeof(data))==(LONG)sizeof(data));
    CHECK(!OpenWithInfo((CONST_STRPTR)path,MODE_NEWFILE,&other));
    CHECK(IoErr()==ERROR_OBJECT_IN_USE && !other);
    CHECK(!Open((CONST_STRPTR)path,MODE_OLDFILE) && IoErr()==ERROR_OBJECT_IN_USE);
    CHECK(Seek(file,0,OFFSET_BEGINNING)!=(LONG)-1);
    CHECK(Read(file,buffer,(LONG)sizeof(buffer))==(LONG)sizeof(buffer) && !memcmp(buffer,data,sizeof(data)));
    CHECK(Close(file));
    file=OpenWithInfo((CONST_STRPTR)path,MODE_NEWFILE,&info);
    CHECK(file && info==OPENINFO_TRUNCATED);
    CHECK(ExamineFH(file,&stat) && stat.fib_DirEntryType<0 && stat.fib_Size==0);
    CHECK(Close(file) && DeleteFile((CONST_STRPTR)path));
    bug("[WCONPROCESS] native DOS open-info created=1 truncated=1 exclusive=2 preserved=1 cleanup=1\n");
}
/* This process profile admits no user-APC producers: NtQueueApcThread*,
 * alertable asynchronous I/O and timer callbacks remain unsupported. Check the
 * live native channel explicitly. Adding any producer must replace this empty
 * queue provider with serialized queue inspection and actual APC delivery. */
static uint32_t test_user_apcs(void *unused,uint64_t channel)
{
    (void)unused;
    return (api->thread_state(domain,channel)&AROS_RESTRICTED_THREAD_ACTIVE)?0:0xc000004bu;
}
#ifdef WCON_SHARED_SESSION
#include "server_session.h"
static uint64_t shared_session_backing;
static unsigned shared_session_closed;
static void release_session_backing(void *object)
{
    CHECK(object==&shared_session_backing && shared_session_backing);
    CHECK(api->close_shared(shared_session_backing));
    shared_session_backing=0;++shared_session_closed;
}
#endif

#ifdef WCON_SERVER_CLASSES
static void check_region_algebra(void)
{
    const struct wine_aros_window_rect ar={0,0,100,100},br={25,25,75,75};
    struct wine_aros_region a={0},b={0},r={0};
    CHECK(!wine_aros_region_assign(&a,&ar,1) && !wine_aros_region_assign(&b,&br,1));
    const uint64_t areas[]={10000,2500,7500};const unsigned counts[]={1,1,4};
    for(unsigned op=0;op<3;++op) {
        CHECK(!wine_aros_region_combine(&r,&a,&b,(enum wine_aros_region_op)op));
        uint64_t area=0;for(size_t j=0;j<r.count;++j)area+=(uint64_t)(r.rects[j].right-r.rects[j].left)*(r.rects[j].bottom-r.rects[j].top);
        CHECK(area==areas[op] && r.count==counts[op]);
    }
    struct wine_aros_window_rect first=r.rects[0];
    CHECK(wine_aros_region_offset(&r,INT64_MAX,0)==0xc0000095u && !memcmp(&first,r.rects,sizeof(first)));
    wine_aros_region_destroy(&r);wine_aros_region_destroy(&a);wine_aros_region_destroy(&b);
    CHECK(!r.rects && !r.count && !a.rects && !b.rects);
    bug("[WCONREGION] boolean_ops=3 preserved=1 PASS\n");
}
static int write_session_backing(void *object,uint64_t offset,const void *data,size_t size)
{
    CHECK(object==&shared_session_backing && shared_session_backing);
    return api->write_shared(shared_session_backing,(size_t)offset,data,size);
}
static uint32_t execute_server_impl(void *unused,uint64_t channel,const unsigned char *request,size_t size,
                               unsigned char *reply,size_t capacity,size_t *written)
{
    (void)unused;
    uint32_t op=size>=4?le32(request):UINT32_MAX;
    uint32_t status;
#ifdef WCON_CLIPBOARD_LIBRARY
    struct wine_aros_thread *sender=wine_aros_thread_by_channel(&threads,channel);
    if(!sender)return 0xc000000bu;
    uint64_t sender_tid=wine_aros_thread_id(sender);
    if(!sender_tid || sender_tid>UINT32_MAX)return 0xc000000du;
    status=wine_aros_sent_bind(&server_sent,channel,(uint32_t)sender_tid);
    if(status)return status;
    if(op==123 || op==125 || (op==119 && size>=20 && le32(request+16)!=6))
        return wine_aros_sent_execute(&server_sent,channel,request,size,reply,capacity,written);
#endif
    if(op==277 || op==278 || op==WINE_AROS_USER_QUERY) {
        struct wine_aros_thread *t=wine_aros_thread_by_channel(&threads,channel);
        if(!t)return 0xc000000bu;
        uint64_t tid=wine_aros_thread_id(t);
        if(!tid || tid>UINT32_MAX)return 0xc000000du;
        status=wine_aros_user_client_execute(&server_users,(uint32_t)threads.process_id,(uint32_t)tid,request,size,reply,capacity,written);
    }
    else if(op==113 || op==114 || op==116 || op==117 || op==119 || op==120 || op==121 || op==122 || op==124 || op==126 || op==127 || op==188 || op==190 || op==191 || op==192 || op==193 || op==194 || op==196 || op==197 || op==279)
        status=wine_aros_queues_execute(&server_queues,channel,request,size,reply,capacity,written);
    else if((op>=166 && op<=169) || (op>=142 && op<=144) || (op>=146 && op<=149) || (op>=150 && op<=154) || op==155 || (op>=156 && op<=158) || op==160 || op==161 || op==163 || op==165 || op==275 || op==276 || (op>=177 && op<=183) || (op==184 && size>=16 && wine_aros_handle_get(&handles,le32(request+12),WINE_AROS_DESKTOP)))
        status=wine_aros_desktops_execute(&server_desktops,channel,request,size,reply,capacity,written);
    else if((op>=170 && op<=175) || op==184)
        status=wine_aros_winstations_execute(&server_winstations,channel,request,size,reply,capacity,written);
#ifdef WCON_CLIPBOARD_LIBRARY
    else if(op>=207 && op<=218)
        status=wine_aros_clipboard_execute(&server_clipboard,channel,request,size,reply,capacity,written);
#endif
    else status=(op==203 || op==204)?
        wine_aros_classes_execute(&server_classes,channel,request,size,reply,capacity,written):
        wine_aros_atoms_execute(&server_atoms,channel,request,size,reply,capacity,written);
    CHECK(!shared_objects.poisoned && !server_winstations.failed && !server_desktops.failed); /* fail-stop on any partial publication */
    return status;
}

/* Preserve server semantics; optional bounded observation after independent
 * debugger diagnosis of a client message-pump wait. All bytes are owned by
 * the existing copied transaction; no guest pointer is dereferenced here. */
static uint32_t execute_server(void *unused,uint64_t channel,const unsigned char *request,size_t size,
                               unsigned char *reply,size_t capacity,size_t *written)
{
    uint32_t status=execute_server_impl(unused,channel,request,size,reply,capacity,written);
#ifdef WCON_SERVER_REFUSALS
    struct observed_refusal {uint64_t channel;uint32_t op,status;};
    static struct observed_refusal seen[64];static unsigned count;
    uint32_t failure=status?status:(*written>=4?le32(reply):0);
    if((failure==0xc00000bbu || failure==0xc0000002u || failure==0xc000000du) && size>=64) {
        uint32_t op=le32(request);unsigned i;
        for(i=0;i<count;++i)if(seen[i].channel==channel && seen[i].op==op && seen[i].status==failure)break;
        if(i==count && count<64) {
            seen[count++]=(struct observed_refusal){channel,op,failure};
            bug("[WCONSERVER] refusal op=%lu channel=%llu transport=%lx reply=%lx request64=",
                (unsigned long)op,(unsigned long long)channel,(unsigned long)status,(unsigned long)failure);
            for(i=0;i<64;i+=4)bug("%08lx",(unsigned long)le32(request+i));
            bug("\n");
        }
    }
#endif
    return status;
}

#ifdef WCON_CLIPBOARD_DEVICE
struct clipboard_held_work {
    struct clipboard_held_work *next;
    struct AROSRestrictedWork work;
};
static struct clipboard_held_work *clipboard_held,**clipboard_tail=&clipboard_held;
static unsigned clipboard_held_count;
static int clipboard_hold(const struct AROSRestrictedWork *work)
{
    uint32_t opcode;
    if(!wine_aros_server_inspect(&server_channels,work->channel,work->bytes,&opcode) ||
       !wine_aros_clipboard_refresh_needed(opcode))return 0;
    CHECK(clipboard_held_count<WINE_AROS_SERVER_CHANNELS);
    struct clipboard_held_work *held=malloc(sizeof(*held));CHECK(held);
    held->next=NULL;held->work=*work;*clipboard_tail=held;clipboard_tail=&held->next;
    if(!clipboard_held_count)clipboard_refresh_done=0;
    clipboard_held_count++;clipboard_refresh_wanted=1;return 1;
}
static void clipboard_service_held(void)
{
    struct clipboard_held_work **link=&clipboard_held,*held;
    while((held=*link)) {
        if(api->thread_state(domain,held->work.channel)&AROS_RESTRICTED_THREAD_ACTIVE) {
            link=&held->next;continue;
        }
        if(held==clipboard_held)clipboard_refresh_done=0;
        *link=held->next;free(held);clipboard_held_count--;
    }
    clipboard_tail=link;clipboard_refresh_wanted=clipboard_held!=NULL;
    if(!clipboard_held || !clipboard_refresh_done)return;
    held=clipboard_held;clipboard_held=held->next;clipboard_held_count--;
    if(!clipboard_held)clipboard_tail=&clipboard_held;
    const struct wine_aros_server_ops ops={NULL,execute_server};
    wine_aros_server_dispatch(&server_channels,&ops,held->work.channel,held->work.bytes);
    CHECK(complete_work(&held->work));free(held);
    clipboard_refresh_done=0;clipboard_refresh_wanted=clipboard_held!=NULL;
}
#endif

#endif

#ifdef WCON_SERVER_CLASSES
#include "native-window.h"
#include "native-surface.h"
#include "native-input.h"
#endif

#if defined(WCON_ARM64EC) || defined(WCON_WOW64)
static int open_profile_image(const void *,size_t,struct wcon_pe *);
#endif
static int validate_section(const void *bytes,size_t length,uint64_t *base,uint64_t *size)
{
    struct wcon_pe pe;
#if defined(WCON_ARM64EC) || defined(WCON_WOW64)
    if(!open_profile_image(bytes,length,&pe))return 0;
#else
    if(wcon_pe_open(bytes,length,&pe)!=WCON_PE_OK)return 0;
#endif
    *base=pe.preferred_base;*size=pe.image_size;return 1;
}
static unsigned permissions(const struct wcon_pe *pe,uint32_t page)
{
    if(page<pe->headers_size) return 1;
    for(unsigned i=0;i<pe->sections;++i) {
        const unsigned char *s=pe->file+pe->section_offset+i*40;
        uint32_t va=le32(s+12),n=le32(s+8),raw=le32(s+16),flags=le32(s+36);
        if(raw>n)n=raw;
        if(page>=va && page-va<n) return (flags&0x20000000U)?5:(flags&0x80000000U)?3:1;
    }
    return 0;
}

#ifdef WCON_NET_BSP
#include "native-net.h"
#endif
struct image_view {uint64_t base,size,reservation;unsigned char *bytes,*protection;unsigned registered,data;
#ifdef WCON_UNIX_HELPERS
    struct image_view *unix_next;unsigned unix_helper;uint16_t unix_machine;size_t cert_cursor;
#ifdef WCON_NET_BSP
    unsigned char *net_reply;uint32_t net_length,net_operation;unsigned net_pending;
#endif
#endif
#ifdef WCON_ARM64EC
    struct image_view *ec_next;struct wcon_pe ec_pe;unsigned char *ec_snapshot;
#endif
};
#ifdef WCON_UNIX_HELPERS
#define UNIX_CERT_HANDLE_TAG UINT64_C(0x4352000000000000)
static struct image_view *unix_images;
static uint64_t cert_handle(const struct image_view *v)
{
#ifdef WCON_NET_BSP
    if(v->unix_helper==2)return UINT64_C(0x5753000000000000)|v->base|(v->unix_machine==WCON_PE_I386);
#endif
    return UNIX_CERT_HANDLE_TAG|v->base|(v->unix_machine==WCON_PE_I386);
}
static struct image_view *cert_module(uint64_t handle)
{
    uint64_t tag=handle&UINT64_C(0xffff000000000000);
    if((tag!=UNIX_CERT_HANDLE_TAG
#ifdef WCON_NET_BSP
        && tag!=UINT64_C(0x5753000000000000)
#endif
        ) || (handle&65534))return NULL;
    for(struct image_view *v=unix_images;v;v=v->unix_next)
        if(v->registered && v->unix_helper && cert_handle(v)==handle)return v;
    return NULL;
}
static uint32_t unix_lookup(void *unused,uint64_t module,unsigned wow64,uint64_t *handle)
{
    (void)unused;
    for(struct image_view *v=unix_images;v;v=v->unix_next)
        if(v->base==module && v->registered && ((v->unix_machine==WCON_PE_I386)==!!wow64)) {
            if(v->unix_helper==1 && public_roots.count){*handle=cert_handle(v);return 0;}
#ifdef WCON_NET_BSP
            if(v->unix_helper==2 && SocketBase){*handle=cert_handle(v);return 0;}
#endif
        }
    return 0xc0000135u;
}
static uint32_t root_peek(void *unused,uint64_t handle,const unsigned char **bytes,uint32_t *size)
{
    (void)unused;struct image_view *v=cert_module(handle);
    if(!v)return 0xc0000008u;
#ifdef WCON_NET_BSP
    if(v->unix_helper==2) {
        if(!v->net_reply || !v->net_length)return 0xc00000bbu;
        *bytes=v->net_reply;*size=v->net_length;return 0;
    }
#endif
    if(!public_roots.count)return 0xc0000008u;
    if(v->cert_cursor>=public_roots.count)return 0x8000001au;
    *bytes=public_roots.certs[v->cert_cursor].bytes;
    *size=(uint32_t)public_roots.certs[v->cert_cursor].length;return 0;
}
static void root_advance(void *unused,uint64_t handle)
{
    (void)unused;struct image_view *v=cert_module(handle);
    CHECK(v);
#ifdef WCON_NET_BSP
    if(v->unix_helper==2){free(v->net_reply);v->net_reply=NULL;v->net_length=v->net_pending=0;return;}
#endif
    CHECK(v->cert_cursor<public_roots.count);++v->cert_cursor;
}
static void load_public_roots(void)
{
    unix_services.ops=(struct wine_aros_unix_ops){.lookup=unix_lookup,.root_peek=root_peek,.root_advance=root_advance};
#ifdef WCON_NET_BSP
    CHECK(!native_net_init());
#endif
    uint64_t file,length;uint32_t status=open_file(NULL,"windows/system32/cacert.pem",&file,&length);
    if(status==0xc0000034u)return; /* No provider is admitted without a configured bundle. */
    CHECK(!status && length && length<=POM_CERTS_INPUT_LIMIT);
    unsigned char *bytes=malloc((size_t)length);CHECK(bytes);
    for(size_t at=0;at<length;) {
        size_t actual=0;CHECK(!read_file(NULL,file,at,bytes+at,(size_t)length-at,&actual) && actual);
        at+=actual;
    }
    close_file(NULL,file);CHECK(!pom_certs_load(&public_roots,bytes,(size_t)length));free(bytes);
    bug("[WCONCERT] public_roots=%lu loaded; trust verification remains in Wine\n",(unsigned long)public_roots.count);
}
#ifdef WCON_NET_BSP
static void net_dispatch(uint64_t channel,unsigned char packet[256])
{
    uint64_t h[12];memcpy(h,packet,sizeof(h));
    uint32_t status=10045,code=(uint32_t)h[5];
    struct image_view *v=cert_module(h[4]);
    if(!v || v->unix_helper!=2){status=10022;goto failed;}
    if(code!=0 && code!=2 && code!=3)goto failed;
    if(h[3]) {
        if(!v->net_pending || v->net_operation!=code){status=10022;goto failed;}
    } else {
        if(v->net_pending){status=10036;goto failed;}
        unsigned presence=(unsigned)(h[5]>>32);
        if(presence&~3u || !memchr(packet+96,0,128) || !memchr(packet+224,0,32)){status=10022;goto failed;}
        struct pom_dns_hints hints={(uint32_t)h[10],(uint32_t)(h[10]>>32),(uint32_t)h[11],(uint32_t)(h[11]>>32)};
        free(v->net_reply);v->net_reply=NULL;v->net_length=0;
        status=native_dns_blob(code,v->unix_machine==WCON_PE_I386?32:64,h[6],
            (const char *)packet+96,presence&1,(const char *)packet+224,presence&2,&hints,&v->net_reply,&v->net_length);
        if(status)goto failed;
        v->net_operation=code;
    }
    h[1]=0x1002;h[2]=WINE_AROS_UNIX_PROTOCOL;h[5]=6;
    memcpy(packet,h,sizeof(h));wine_aros_unix_dispatch(&unix_services,channel,packet);
    status=le32(packet);
    if(!h[3]) {
        if(status==0x103)v->net_pending=1;
        else {
            free(v->net_reply);v->net_reply=NULL;v->net_length=0;
            if(!status) {status=code==3?10014:122;memcpy(packet,&status,4);}
        }
    }
    return;
failed:memset(packet,0,256);memcpy(packet,&status,4);
}
#endif
#endif
#ifdef WCON_ARM64EC
#define EC_BITMAP_BASE UINT64_C(0x206000000)
static uint64_t ec_bitmap_backing;
static size_t ec_bitmap_bytes;
static unsigned char *ec_bitmap_data;
static struct wcon_pe_module ec_initial;
static struct image_view *ec_views;
/* Private allocations made with MEM_EXTENDED_PARAMETER_EC_CODE (a JIT
 * translator's code buffer): whole reservations, marked page by page. */
#define EC_PRIVATE_MAX 64
static struct { uint64_t base,size; } ec_private[EC_PRIVATE_MAX];
static unsigned ec_private_count;
static int ec_bitmap_refresh(void)
{
    size_t count=1;for(struct image_view *v=ec_views;v;v=v->ec_next)++count;
    if(count>SIZE_MAX/sizeof(struct wcon_pe_module))return 0;
    struct wcon_pe_module *modules=calloc(count,sizeof(*modules));if(!modules)return 0;
    modules[0]=ec_initial;size_t i=1;
    for(struct image_view *v=ec_views;v;v=v->ec_next)modules[i++]=(struct wcon_pe_module){"mapped-ec.dll",&v->ec_pe,v->ec_snapshot,v->size,v->base};
    size_t needed=0;int status=wcon_pe_arm64ec_bitmap(modules,count,AROS_RESTRICTED_CODE_END,ec_bitmap_data,ec_bitmap_bytes,&needed);free(modules);
    if(status || needed!=ec_bitmap_bytes)return 0;
    for(unsigned i=0;i<ec_private_count;++i)
        for(uint64_t page=ec_private[i].base>>12;page<(ec_private[i].base+ec_private[i].size)>>12;++page) {
            if(page>>3>=ec_bitmap_bytes)return 0;
            ec_bitmap_data[page>>3]|=(unsigned char)(1u<<(page&7));
        }
    for(size_t offset=0;offset<ec_bitmap_bytes;) {
        size_t length=ec_bitmap_bytes-offset;if(length>65536)length=65536;
        if(!api->write_shared(ec_bitmap_backing,offset,ec_bitmap_data+offset,length))return 0;
        offset+=length;
    }
    return 1;
}
static int ec_snapshot(struct image_view *v,const struct wcon_pe *source)
{
    if(source->machine!=WCON_PE_ARM64X && source->machine!=WCON_PE_ARM64EC)return 1;
    v->ec_snapshot=malloc(v->size);if(!v->ec_snapshot)return 0;
    if(source->machine==WCON_PE_ARM64X) {
        size_t needed=0;
        if(wcon_pe_materialize_arm64ec(source,v->ec_snapshot,v->size,v->base,NULL,0,&needed)!=WCON_PE_CAPACITY)return 0;
        void *scratch=malloc(needed);if(!scratch)return 0;
        int status=wcon_pe_materialize_arm64ec(source,v->ec_snapshot,v->size,v->base,scratch,needed,&needed);free(scratch);
        return !status && !wcon_pe_arm64ec_view(source,v->ec_snapshot,v->size,v->base,&v->ec_pe);
    }
    v->ec_pe=*source;return !wcon_pe_materialize(source,v->ec_snapshot,v->size,v->base);
}
static int open_profile_image(const void *bytes,size_t length,struct wcon_pe *pe)
{
    const uint16_t kinds[]={WCON_PE_ARM64X,WCON_PE_ARM64EC,WCON_PE_AMD64,WCON_PE_ARM64};
    for(unsigned i=0;i<sizeof(kinds)/sizeof(*kinds);++i)if(wcon_pe_open_machine(bytes,length,kinds[i],pe)==WCON_PE_OK)return 1;
    return 0;
}
#elif defined(WCON_WOW64)
static int open_profile_image(const void *bytes,size_t length,struct wcon_pe *pe)
{
    return wcon_pe_open_machine(bytes,length,WCON_PE_ARM64,pe)==WCON_PE_OK ||
           wcon_pe_open_machine(bytes,length,WCON_PE_I386,pe)==WCON_PE_OK;
}
#else
#define open_profile_image(bytes,length,pe) (wcon_pe_open(bytes,length,pe)==WCON_PE_OK)
#endif
static uint64_t next_view=UINT64_C(0x240000000),next_shared_top=UINT64_C(0x300000000);
#ifdef WCON_WOW64
/* Prefer the dedicated DLL window. Large applications also use free gaps in
 * the private low allocation window, with the same VM ledger excluding them. */
#define VIEW32_BASE UINT64_C(0x31000000)
#define VIEW32_END UINT64_C(0x38000000)
static uint64_t next_view32=VIEW32_BASE;
/* NLS/raw snapshots are also consumed by the32-bit side of WoW64. Keeping
 * native NLS views low avoids pointer truncation in Wine's WoW64 thunks. */
static uint64_t next_data32=UINT64_C(0x39000000);
#define DATA_VIEW_CURSOR next_data32
#define DATA_VIEW_END UINT64_C(0x40000000)
#else
#define DATA_VIEW_CURSOR next_view
#define DATA_VIEW_END UINT64_C(0x300000000)
#endif
static uint32_t reserve_view(struct image_view *v,uint64_t *base,uint64_t *size,void **object)
{
    if(!api->reserve_memory(domain,v->base,v->size)) {
#ifdef WCON_ARM64EC
        free(v->ec_snapshot);
#endif
        free(v->bytes);free(v->protection);free(v);return 0xc0000018u;}
    for(uint64_t offset=0;offset<v->size;offset+=4096)if(!api->commit_memory(domain,v->base+offset,3)) {
        CHECK(api->release_memory(domain,v->base));
#ifdef WCON_ARM64EC
        free(v->ec_snapshot);
#endif
        free(v->bytes);free(v->protection);free(v);return 0xc0000017u;
    }
#ifdef WCON_WOW64
    if(v->base>=VIEW32_BASE && v->base<VIEW32_END)
        next_view32=(v->base+v->size+65535)&~UINT64_C(65535);
    else if(v->base>=UINT64_C(0x39000000) && v->base<DATA_VIEW_END)
        next_data32=(v->base+v->size+65535)&~UINT64_C(65535);
    else if(v->base>=UINT64_C(0x240000000))
#endif
    next_view=(v->base+v->size+65535)&~UINT64_C(65535);
    *base=v->base;*size=v->size;*object=v;return 0;
}
static uint32_t begin_view(void *unused,const void *bytes,size_t length,uint64_t *base,uint64_t *size,void **object)
{
    (void)unused;struct wcon_pe pe;
    if(!open_profile_image(bytes,length,&pe))return 0xc000007bu;
    uint64_t cursor=next_view,limit=UINT64_C(0x300000000);
#ifdef WCON_WOW64
    if(pe.machine==WCON_PE_I386){
        cursor=next_view32;limit=VIEW32_END;
        if(pe.image_size>limit || cursor>limit-pe.image_size){
            if(!wine_aros_vm_image_address(&vm,pe.image_size,&cursor))return 0xc0000017u;
            limit=vm.end;
        }
    }
#endif
    if(pe.image_size>WINE_AROS_IMAGE_MAX_BYTES || pe.image_size>limit || cursor>limit-pe.image_size)return 0xc0000017u;
    struct image_view *v=calloc(1,sizeof(*v));if(!v)return 0xc0000017u;
    v->size=pe.image_size;v->base=cursor;
    v->bytes=malloc(v->size);v->protection=malloc(v->size/4096);
    if(!v->bytes || !v->protection) {free(v->bytes);free(v->protection);free(v);return 0xc0000017u;}
#ifdef WCON_ARM64EC
    int copied=pe.machine==WCON_PE_ARM64X?wcon_pe_copy_arm64ec_image(&pe,v->bytes,v->size):wcon_pe_copy_image(&pe,v->bytes,v->size);
    if(copied || !ec_snapshot(v,&pe)) {free(v->ec_snapshot);free(v->bytes);free(v->protection);free(v);return 0xc000007bu;}
#else
    CHECK(wcon_pe_copy_image(&pe,v->bytes,v->size)==WCON_PE_OK);
#endif
#ifdef WCON_UNIX_HELPERS
    v->unix_machine=pe.machine;
    uint32_t exp=pe.directories[0][0];
    if((pe.machine==WCON_PE_ARM64 || pe.machine==WCON_PE_I386) && exp && exp<=v->size && v->size-exp>=40) {
        uint32_t name=le32(v->bytes+exp+12);
        if(name<=v->size && v->size-name>=sizeof("crypt32.dll") &&
           !memcmp(v->bytes+name,"crypt32.dll",sizeof("crypt32.dll")))v->unix_helper=1;
#ifdef WCON_NET_BSP
        if(name<=v->size && v->size-name>=sizeof("ws2_32.dll") &&
           !memcmp(v->bytes+name,"ws2_32.dll",sizeof("ws2_32.dll")))v->unix_helper=2;
#endif
    }
#endif
    for(uint64_t offset=0;offset<v->size;offset+=4096)v->protection[offset/4096]=permissions(&pe,(uint32_t)offset);
    return reserve_view(v,base,size,object);
}

static uint32_t begin_raw(void *unused,const void *bytes,size_t length,uint64_t *base,uint64_t *size,void **object)
{
    (void)unused;
    if(!length || length>64*1024*1024)return 0xc0000017u;
    struct image_view *v=calloc(1,sizeof(*v));if(!v)return 0xc0000017u;
    v->data=1;v->size=(length+4095)&~UINT64_C(4095);v->base=DATA_VIEW_CURSOR;
    if(v->size>DATA_VIEW_END || v->base>DATA_VIEW_END-v->size){free(v);return 0xc0000017u;}
    v->bytes=calloc(1,v->size);v->protection=malloc(v->size/4096);
    if(!v->bytes || !v->protection){free(v->bytes);free(v->protection);free(v);return 0xc0000017u;}
    memcpy(v->bytes,bytes,length);memset(v->protection,1,v->size/4096);
    return reserve_view(v,base,size,object);
}
static uint32_t begin_data(void *unused,const char *file,uint64_t *base,uint64_t *size,void **object)
{
    (void)unused;char path[96];size_t n=strlen(file);if(n>64)return 0xc0000033u;
    memcpy(path,"windows/system32/",17);memcpy(path+17,file,n+1);
    uint64_t native,length;uint32_t status=open_file(NULL,path,&native,&length);if(status)return status;
    if(!length || length>64*1024*1024) {close_file(NULL,native);return 0xc000007bu;}
    struct image_view *v=calloc(1,sizeof(*v));if(!v) {close_file(NULL,native);return 0xc0000017u;}
    v->data=1;v->size=(length+4095)&~UINT64_C(4095);v->base=DATA_VIEW_CURSOR;
    v->bytes=calloc(1,v->size);v->protection=malloc(v->size/4096);
    if(!v->bytes || !v->protection || v->size>DATA_VIEW_END || v->base>DATA_VIEW_END-v->size)status=0xc0000017u;
    for(uint64_t at=0;!status && at<length;) {
        size_t actual;status=read_file(NULL,native,at,v->bytes+at,(size_t)(length-at),&actual);
        if(!status && !actual)status=0xc0000011u;
        if(!status)at+=actual;
    }
    close_file(NULL,native);
    if(status) {free(v->bytes);free(v->protection);free(v);return status;}
    memset(v->protection,1,v->size/4096);
    return reserve_view(v,base,size,object);
}
/* Attach the entire backing, commit only the requested range. Hidden prefix
 * and suffix stay inaccessible; release uses the actual reservation base. */
static unsigned anonymous_shared_live;
static void release_anonymous_shared(void *object)
{
    uint64_t *backing=object;CHECK(backing && *backing && anonymous_shared_live);
    CHECK(api->close_shared(*backing));--anonymous_shared_live;free(backing);
}
static struct wine_aros_section *create_anonymous_shared(uint64_t size)
{
    uint64_t *backing=malloc(sizeof(*backing));if(!backing)return NULL;
    *backing=api->create_shared(size);if(!*backing){free(backing);return NULL;}
    ++anonymous_shared_live;
    struct wine_aros_section *section=wine_aros_section_shared(backing,size,4,release_anonymous_shared);
    if(!section)release_anonymous_shared(backing);
    return section;
}
static uint32_t begin_shared_view(void *unused,void *backing,uint64_t total,uint64_t offset,uint64_t length,uint32_t protection,uint32_t flags,uint64_t *base,void **object)
{
    (void)unused;
    if(total>64*1024*1024 || next_view>UINT64_C(0x300000000)-total)return 0xc0000017u;
    struct image_view *v=calloc(1,sizeof(*v));if(!v)return 0xc0000017u;
    v->reservation=flags?(next_shared_top-total)&~UINT64_C(65535):next_view;
    if(v->reservation<next_view){free(v);return 0xc0000017u;}
    v->base=v->reservation+offset;v->size=length;v->data=1;
    if(!api->reserve_memory(domain,v->reservation,total)) {free(v);return 0xc0000018u;}
    if(!api->attach_shared(domain,v->reservation,*(uint64_t *)backing))goto fail;
    for(uint64_t at=0;at<length;at+=4096)
        if(!api->commit_shared(domain,v->base+at,protection==4?3:1))goto fail;
    if(!wine_aros_vm_register_mapped(&vm,v->base,length,protection))goto fail;
    v->registered=1;
    if(flags)next_shared_top=v->reservation;else next_view=(v->reservation+total+65535)&~UINT64_C(65535);
    *base=v->base;*object=v;return 0;
fail:
    CHECK(api->release_memory(domain,v->reservation));free(v);return 0xc0000017u;
}
static int copy_view(void *unused,void *object,uint64_t offset,void *bytes,size_t length)
{
    (void)unused;struct image_view *v=object;
    if(offset>v->size || length>v->size-offset)return 0;
    if(!v->bytes)return 0;
    memcpy(bytes,v->bytes+offset,length);return 1;
}
static uint32_t publish_view(void *unused,void *object)
{
    (void)unused;struct image_view *v=object;
    for(uint64_t offset=0;offset<v->size;offset+=4096)
        if(!api->protect_memory(domain,v->base+offset,v->protection[offset/4096]))return 0xc0000001u;
    for(uint64_t i=0;i<v->size/4096;++i) {
        unsigned access=v->protection[i];v->protection[i]=access==5?0x20:access==3?4:access==1?2:1;
    }
    if(!(v->data?wine_aros_vm_register_readonly(&vm,v->base,v->size):
         (v->base>=vm.begin && v->base<vm.end?
          wine_aros_vm_register_pool_image(&vm,v->base,v->size,v->protection):
          wine_aros_vm_register_image(&vm,v->base,v->size,v->protection))))return 0xc0000001u;
    v->registered=1;
#ifdef WCON_WOW64
    /* Publication has copied every image byte into the domain. Subsequent
     * guest reads use those pages; helper capabilities retain their own
     * classification, so the temporary materialization is no longer needed. */
    if(!v->data){free(v->bytes);v->bytes=NULL;}
#endif
#ifdef WCON_UNIX_HELPERS
    if(!v->data){v->unix_next=unix_images;unix_images=v;}
#endif
#ifdef WCON_ARM64EC
    if(v->ec_snapshot){v->ec_next=ec_views;ec_views=v;CHECK(ec_bitmap_refresh());}
#endif
    bug("[WCONPROCESS] %s view published base=%lx bytes=%lu\n",v->data?"data":"image",(unsigned long)v->base,(unsigned long)v->size);
    return 0;
}
#ifdef WCON_VENUS
#include "venus_host.c"
#endif
static int release_view(void *unused,void *object)
{
    (void)unused;struct image_view *v=object;
    if(!api->release_memory(domain,v->reservation?v->reservation:v->base))return 0;
#ifdef WCON_UNIX_HELPERS
    if(v->registered && !v->data) {
        wine_aros_unix_cancel(&unix_services,cert_handle(v));
        struct image_view **link=&unix_images;while(*link && *link!=v)link=&(*link)->unix_next;
        CHECK(*link==v);*link=v->unix_next;
    }
#endif
    if(v->registered)CHECK(wine_aros_vm_forget_image(&vm,v->base));
#ifdef WCON_ARM64EC
    if(v->ec_snapshot) {
        struct image_view **link=&ec_views;while(*link && *link!=v)link=&(*link)->ec_next;
        if(*link){*link=v->ec_next;CHECK(ec_bitmap_refresh());}
        free(v->ec_snapshot);
    }
#endif
#ifdef WCON_NET_BSP
    free(v->net_reply);
#endif
    free(v->bytes);free(v->protection);free(v);return 1;
}

static void reserve(uint64_t base,uint64_t size)
{
    CHECK(api->reserve_memory(domain,base,size));
    for(uint64_t offset=0;offset<size;offset+=4096) CHECK(api->commit_memory(domain,base+offset,3));
}
static uint64_t symbol(struct wcon_pe *pe,unsigned char *bytes,const char *name,unsigned access)
{
    struct wcon_pe_export entry;
    CHECK(wcon_pe_find_export(pe,bytes,pe->image_size,name,&entry)==WCON_PE_OK);
    CHECK(!entry.forwarder);
#ifdef WCON_ARM64EC
    if(access==5)CHECK(wcon_pe_arm64ec_redirect(pe,bytes,pe->image_size,NTDLL,entry.rva,&entry.rva)==WCON_PE_OK);
#endif
    CHECK(permissions(pe,entry.rva)==access);
    return NTDLL+entry.rva;
}
static void publish(struct wcon_pe *pe,struct region *r)
{
    unsigned char *protection=malloc(r->size/4096);CHECK(protection);
    for(uint32_t page=0;page<r->size;page+=4096) {
        unsigned access=permissions(pe,page);
        CHECK(api->protect_memory(domain,r->base+page,access));
        protection[page/4096]=access==5?0x20:access==3?4:access==1?2:1;
    }
    CHECK(wine_aros_vm_register_image(&vm,r->base,r->size,protection));free(protection);
}
/* This backend exposes normal Windows priority (8), mapped to native priority0,
 * with no dynamic boost or priority/affinity setters. Capture the actual native
 * allowed CPUs before entry and retain that profile after join. */
#ifdef WCON_ARM64EC
static void ec_stack(uint64_t *top,uint64_t *limit)
{
    uint64_t base=0,size=(UINT64_C(1)<<20)+8192;
    CHECK(!wine_aros_vm_allocate(&vm,&base,&size,0x2000,4));
    uint64_t middle=base+4096,length=size-8192;
    CHECK(!wine_aros_vm_allocate(&vm,&middle,&length,0x1000,4));
    *limit=middle;*top=middle+length;
}
static void ec_bitmap_create(void)
{
    size_t needed=0;CHECK(!ec_bitmap_backing);
    CHECK(wcon_pe_arm64ec_bitmap(&ec_initial,1,AROS_RESTRICTED_CODE_END,NULL,0,&needed)==WCON_PE_CAPACITY);
    ec_bitmap_bytes=(needed+4095)&~(size_t)4095;CHECK(ec_bitmap_bytes==needed);
    ec_bitmap_data=malloc(ec_bitmap_bytes);CHECK(ec_bitmap_data);
    ec_bitmap_backing=api->create_shared(ec_bitmap_bytes);CHECK(ec_bitmap_backing);
    CHECK(api->reserve_memory(domain,EC_BITMAP_BASE,ec_bitmap_bytes));
    CHECK(api->attach_shared(domain,EC_BITMAP_BASE,ec_bitmap_backing));
    for(size_t i=0;i<ec_bitmap_bytes;i+=4096)CHECK(api->commit_shared(domain,EC_BITMAP_BASE+i,1));
    CHECK(wine_aros_vm_register_readonly(&vm,EC_BITMAP_BASE,ec_bitmap_bytes));
    CHECK(ec_bitmap_refresh());
}
#endif
static uint64_t native_schedule(void)
{
    struct Task *task=FindTask(NULL);CHECK(task);
    SetTaskPri(task,0);
    unsigned count=KrnGetCPUCount();CHECK(count && count<=64);
    void *mask=KrnAllocCPUMask();CHECK(mask);KrnClearCPUMask(mask);
    struct TagItem tags[]={{TaskTag_CPUAffinity,(IPTR)mask},{TAG_DONE,0}};
    QueryTaskTagList(task,tags);
    uint64_t affinity=0;
    for(unsigned cpu=0;cpu<count;++cpu)if(KrnCPUInMask(cpu,mask))affinity|=UINT64_C(1)<<cpu;
    KrnFreeCPUMask(mask);CHECK(affinity);return affinity;
}
struct native_thread {
    struct native_thread *next;
    struct wine_aros_thread *object;
    pthread_t native;
    struct AROSRestrictedResult result;
    struct AROSRestrictedWork creation;
    uint64_t handle,id,channel,teb,entry,argument,affinity;
    int finished,ran,configured,ready,published;
#ifdef WCON_WOW64
    uint64_t stack32_base,stack32_top,stack32_limit;
    unsigned char *teb_snapshot;size_t teb_uploaded;
#endif
};
static struct native_thread *children;
#if WCON_RESTRICTED_API>=33
/* Per-thread alert objects for NtWaitForAlertByThreadId and
 * NtAlertThreadByThreadId: an auto-reset event per Windows thread, waited on
 * through the ordinary wait coordinator. Its handle is published at
 * TEB+0x4110 and guarded against guest close until process teardown. */
#define ALERT_SLOTS 256
static struct { uint64_t tid,handle; } alerts[ALERT_SLOTS];
static unsigned alert_count,alerts_closing;
static uint32_t alert_guard(void *object) { (void)object;return alerts_closing?0u:0xc0000235u; }
static uint64_t alert_create(uint64_t tid)
{
    uint64_t handle=0;
    CHECK(alert_count<ALERT_SLOTS && tid);
    CHECK(!wine_aros_event_create(&events,0x1f0003u,1,0,&handle) && handle);
    CHECK(wine_aros_handle_guard(&handles,handle,alert_guard));
    alerts[alert_count].tid=tid;alerts[alert_count].handle=handle;++alert_count;
    return handle;
}
static uint64_t alert_handle(uint64_t tid)
{
    for(unsigned i=0;i<alert_count;++i)if(alerts[i].tid==tid)return alerts[i].handle;
    return 0;
}
static uint64_t resolve_alert(void *unused,uint64_t tid)
{(void)unused;return alert_handle(tid);}
static uint32_t signal_alert(void *unused,uint64_t handle)
{(void)unused;return wine_aros_event_set(&events,handle,NULL);}
static void alerts_close(void)
{
    alerts_closing=1;
    for(unsigned i=0;i<alert_count;++i)CHECK(!wine_aros_handle_close(&handles,alerts[i].handle));
    alert_count=0;
}
#endif
/* Utility's serialized boot sequence supplies one ID namespace for Windows
 * processes and threads. Never truncate into a reused32-bit identity. */
static uint32_t allocate_windows_identity(void)
{
    uint64_t value=GetUniqueID64();
    if(value<=UINT32_MAX || value>=UINT64_C(0x1ffffffff))return 0;
    return (uint32_t)(value-UINT64_C(0x100000000))+1;
}
#ifndef WCON_WOW64
static uint64_t next_teb=UINT64_C(0x201020000);
#else
static void retire_thread_memory(struct native_thread *t)
{
    free(t->teb_snapshot);t->teb_snapshot=NULL;
    if(t->stack32_base) {uint64_t size=0;CHECK(!wine_aros_vm_free(&vm,&t->stack32_base,&size,0x8000));t->stack32_base=0;}
    if(t->teb) {uint64_t size=0;CHECK(!wine_aros_vm_free(&vm,&t->teb,&size,0x8000));t->teb=0;}
}
static uint32_t prepare_wow_thread(struct native_thread *t,const struct wine_aros_thread_request *request)
{
    if(!request->zero_bits || request->entry>UINT32_MAX || request->argument>UINT32_MAX)return 0xc00000bbu;
    uint64_t size=WINE_AROS_WOW64_TEB_BYTES;unsigned lazy=vm.lazy;vm.lazy=0;
    uint32_t status=wine_aros_vm_allocate_bounded(&vm,&t->teb,&size,0x3000,4,0x10000,request->zero_bits,65536);
    vm.lazy=lazy;if(status)return status;
    size=(UINT64_C(1)<<20)+8192;
    status=wine_aros_vm_allocate_bounded(&vm,&t->stack32_base,&size,0x2000,4,0x10000,request->zero_bits,65536);
    if(status)return status;
    t->stack32_limit=t->stack32_base+4096;uint64_t length=size-8192;
    uint64_t middle=t->stack32_limit;
    status=wine_aros_vm_allocate(&vm,&middle,&length,0x1000,4);if(status)return status;
    t->stack32_top=middle+length;
    t->teb_snapshot=malloc(WINE_AROS_WOW64_TEB_BYTES);if(!t->teb_snapshot)return 0xc0000017u;
    const struct wine_aros_wow64_start start={t->teb,PEB,t->stack32_top,t->stack32_limit,request->entry,request->argument,wow_start32};
    if(!wine_aros_wow64_teb_build(t->teb_snapshot,WINE_AROS_WOW64_TEB_BYTES,&start))return 0xc000000du;
    return 0;
}
#endif
static void *thread_client(void *opaque)
{
    struct native_thread *t=opaque;
    __atomic_store_n(&t->affinity,native_schedule(),__ATOMIC_RELEASE);
    t->ran=api->run_domain_stacks(domain,t->id|UINT64_C(0x8000000000000000),STACK_BYTES,4096,&t->result);
    __atomic_store_n(&t->finished,1,__ATOMIC_RELEASE);return NULL;
}
static void create_thread(struct AROSRestrictedWork *work)
{
    if(process_exit.started) {
        wine_aros_thread_create_reply(work->bytes,0xc000010au,0,NULL);CHECK(complete_work(work));return;
    }
    struct wine_aros_thread_request request;
    uint32_t status=wine_aros_thread_parse_create(work->bytes,&request);
    struct native_thread *t=NULL;
    if(status)goto refused;
#ifndef WCON_WOW64
    if(request.zero_bits){status=0xc00000bbu;goto refused;}
    if(next_teb>=UINT64_C(0x202000000)) {status=0xc0000017u;goto refused;}
#endif
    t=calloc(1,sizeof(*t));if(!t) {status=0xc0000017u;goto refused;}
    status=wine_aros_thread_prepare(&threads,allocate_windows_identity(),request.access,1,&t->object,&t->handle);
    if(status) {free(t);goto refused;}
    t->id=wine_aros_thread_id(t->object);
#ifdef WCON_WOW64
    status=prepare_wow_thread(t,&request);
    if(status){retire_thread_memory(t);CHECK(wine_aros_thread_abort(&threads,t->object));free(t);goto refused;}
#else
    t->teb=next_teb;next_teb+=0x10000;reserve(t->teb,6*4096);
#endif
    t->entry=request.entry;t->argument=request.argument;t->creation=*work;
    if(pthread_create(&t->native,NULL,thread_client,t)) {
#ifdef WCON_WOW64
        retire_thread_memory(t);
#else
        CHECK(api->release_memory(domain,t->teb));
#endif
        CHECK(wine_aros_thread_abort(&threads,t->object));
        free(t);status=0xc0000017u;goto refused;
    }
    t->next=children;children=t;return;
refused:
    wine_aros_thread_create_reply(work->bytes,status,0,NULL);CHECK(complete_work(work));
}
/* API30 restricted CLOCK measures the architectural virtual counter in us.
 * GetUpTime/CLOCK_MONOTONIC has a different origin, so this AArch64 bridge reads
 * the same counter for service deadlines. No Apple hardware dependency. */
static uint64_t wait_clock(void *unused)
{
    (void)unused;uint64_t frequency,ticks;
    __asm__ volatile("mrs %0,cntfrq_el0; isb; mrs %1,cntvct_el0":"=r"(frequency),"=r"(ticks));
    if(!frequency || frequency>UINT32_MAX)return UINT64_MAX;
    uint64_t whole=ticks/frequency,fraction=ticks%frequency;
    if(whole>UINT64_MAX/UINT64_C(1000000))return UINT64_MAX;
    whole*=UINT64_C(1000000);fraction=fraction*UINT64_C(1000000)/frequency;
    if(UINT64_MAX-whole<=fraction)return UINT64_MAX;
    return whole+fraction;
}
static int realtime_snapshot(void *unused,int64_t *seconds,uint32_t *nanoseconds)
{
    (void)unused;struct timespec ts;
    _Static_assert(sizeof(time_t)<=sizeof(int64_t),"native time_t conversion");
    if(clock_gettime(CLOCK_REALTIME,&ts) || ts.tv_nsec<0 || ts.tv_nsec>=1000000000)return 0;
    *seconds=(int64_t)ts.tv_sec;*nanoseconds=(uint32_t)ts.tv_nsec;return 1;
}
static uint32_t allocate_luid(void *unused,uint64_t *value)
{
    (void)unused;if(!UtilityBase)return 0xc00000bbu;
    *value=GetUniqueID64();return *value?0:0xc0000075u;
}
static int system_entropy(void *unused,void *buffer,size_t length)
{
    (void)unused;return length<=256 && !getentropy(buffer,length);
}
static int registry_timestamp(void *unused,uint64_t *ticks)
{
    (void)unused;const struct wine_aros_realtime_ops ops={NULL,realtime_snapshot};
    return wine_aros_realtime_ticks(&ops,ticks);
}
static int write_kuser(void *object,size_t offset,const void *bytes,size_t length)
{
    return object==&kuser_backing && kuser_backing && api->write_shared(kuser_backing,offset,bytes,length);
}
static int update_kuser(void)
{
    if(!kuser.initialized)return 1;
    uint64_t us=wait_clock(NULL),utc;
    if(kuser.failed || us==UINT64_MAX || us<kuser.last_us)return 0;
    if(us/1000==kuser.last_us/1000)return 1;
    return registry_timestamp(NULL,&utc) && wine_aros_kuser_update(&kuser,us,utc);
}
static void create_kuser(void)
{
    CHECK(!kuser_backing && !kuser.initialized && system_info.basic_valid);
    uint64_t us=wait_clock(NULL),utc;CHECK(us!=UINT64_MAX && registry_timestamp(NULL,&utc));
    kuser_backing=api->create_shared(WINE_AROS_KUSER_SIZE);CHECK(kuser_backing);
    const struct wine_aros_kuser_ops ops={&kuser_backing,write_kuser};
    CHECK(wine_aros_kuser_init(&kuser,&ops,system_info.basic[56],__atomic_load_n(&main_affinity,__ATOMIC_ACQUIRE),le32(system_info.basic+12),us,utc,
        (uint64_t)KrnGetSystemAttr(KATTR_HWCap),(uint64_t)KrnGetSystemAttr(KATTR_HWCap2)));
    CHECK(api->reserve_memory(domain,WINE_AROS_KUSER_BASE,WINE_AROS_KUSER_SIZE));
    CHECK(api->attach_shared(domain,WINE_AROS_KUSER_BASE,kuser_backing));
    CHECK(api->commit_shared(domain,WINE_AROS_KUSER_BASE,1));
    CHECK(wine_aros_vm_register_readonly(&vm,WINE_AROS_KUSER_BASE,WINE_AROS_KUSER_SIZE));
}

static int wake_waiter(void *unused,uint64_t channel)
{(void)unused;return api->wake_thread(domain,channel);}
static int64_t resume_thread(void *unused,uint64_t channel)
{(void)unused;return api->resume_thread(domain,channel);}
static int64_t suspend_thread(void *unused,uint64_t channel)
{(void)unused;return api->suspend_thread(domain,channel);}
static unsigned thread_state(void *unused,uint64_t channel)
{(void)unused;return api->thread_state(domain,channel);}
static void service_children(void)
{
    struct native_thread **link=&children,*t;
    while((t=*link)) {
        if(__atomic_load_n(&t->finished,__ATOMIC_ACQUIRE)) {
            CHECK(!pthread_join(t->native,NULL));
            if(t->channel) {
                wine_aros_waits_cancel(&waits,t->channel);wine_aros_name_cancel(&names,t->channel);
                wine_aros_registry_cancel(&registry,t->channel);
#ifdef WCON_SERVER_ATOMS
                wine_aros_atom_queries_cancel(&atom_queries,t->channel);
                wine_aros_mutants_abandon(&mutants,t->channel);
#endif
#ifdef WCON_SERVER_CLASSES
#ifdef WCON_CLIPBOARD_LIBRARY
                CHECK(wine_aros_sent_forget(&server_sent,t->channel));
#endif
                CHECK(wine_aros_queues_forget(&server_queues,t->channel));
                CHECK(wine_aros_desktops_forget(&server_desktops,t->channel));
#endif
            }
#ifdef WCON_SERVER_TRANSPORT
            if(t->channel)wine_aros_server_cancel(&server_channels,t->channel);
#endif
            if(!t->published) {
                CHECK(wine_aros_thread_abort(&threads,t->object));
                wine_aros_thread_create_reply(t->creation.bytes,0xc0000017u,0,NULL);CHECK(complete_work(&t->creation));
            } else {
                /* EXIT returns x0 in status. value snapshots the shared domain word,
                 * which is not a per-thread exit code. Negative status is a native
                 * fault/cancellation; guest ULONG exits are zero-extended. */
                CHECK(t->ran && t->result.status>=0 && (uint64_t)t->result.status<=UINT32_MAX);
                CHECK(wine_aros_thread_finish(&threads,t->object,(uint32_t)t->result.status));
                ++joined_workers;worker_exits|=(uint32_t)t->result.status;
            }
#ifdef WCON_WOW64
            retire_thread_memory(t);
#else
            CHECK(api->release_memory(domain,t->teb));
#endif
            *link=t->next;free(t);continue;
        }
        if(t->ready && !t->published) {
            unsigned state=api->thread_state(domain,t->channel);
            unsigned required=AROS_RESTRICTED_THREAD_PARKED|AROS_RESTRICTED_THREAD_SUSPENDED;
            if((state&required)==required) {
                CHECK(wine_aros_thread_bind(&threads,t->object,t->channel,t->teb));
                CHECK(wine_aros_thread_set_schedule(&threads,t->object,__atomic_load_n(&t->affinity,__ATOMIC_ACQUIRE),8,8));
                struct wine_aros_thread_info info;CHECK(wine_aros_thread_snapshot(t->object,&info));
                wine_aros_thread_create_reply(t->creation.bytes,0,t->handle,&info);
                CHECK(complete_work(&t->creation));t->published=1;
                bug("[WCONPROCESS] child suspended id=%lu channel=%lx teb=%lx handle=%lx\n",(unsigned long)t->id,(unsigned long)t->channel,(unsigned long)t->teb,(unsigned long)t->handle);
            }
        }
        link=&t->next;
    }
}
static void *client(void *unused)
{
    (void)unused;__atomic_store_n(&main_affinity,native_schedule(),__ATOMIC_RELEASE);
    CHECK(api->run_domain_stacks(domain,region_count,STACK_BYTES,4096,&result));
    __atomic_store_n(&finished,1,__ATOMIC_RELEASE);return NULL;
}
#ifdef WCON_SERVER_CLASSES
static uint64_t luid_native_values[2][4096];
static void *luid_cpu_masks[2];
static unsigned luid_ready,luid_start;
static void *luid_native_worker(void *argument)
{
    unsigned cpu=(unsigned)(uintptr_t)argument;
    CHECK(SetTaskAffinity(NULL,luid_cpu_masks[cpu]));
    while(KrnGetCPUNumber()!=cpu)KrnSwitch();
    struct UtilityBase *UtilityBase=(struct UtilityBase *)OpenLibrary((CONST_STRPTR)"utility.library",51);CHECK(UtilityBase);
    __atomic_fetch_add(&luid_ready,1,__ATOMIC_ACQ_REL);
    while(!__atomic_load_n(&luid_start,__ATOMIC_ACQUIRE))Delay(1);
    for(unsigned i=0;i<4096;++i) {
        uint64_t value=GetUniqueID64();CHECK(value>UINT32_MAX);
        if(i)CHECK(value>luid_native_values[cpu][i-1]);
        luid_native_values[cpu][i]=value;
    }
    CHECK(KrnGetCPUNumber()==cpu);
    CloseLibrary((struct Library *)UtilityBase);return NULL;
}
static void luid_native_proof(void)
{
    CHECK(KrnGetCPUCount()==2);uint64_t before=GetUniqueID64();CHECK(before>UINT32_MAX);
    pthread_t workers[2];
    for(unsigned cpu=0;cpu<2;++cpu) {
        luid_cpu_masks[cpu]=KrnAllocCPUMask();CHECK(luid_cpu_masks[cpu]);KrnGetCPUMask(cpu,luid_cpu_masks[cpu]);
        CHECK(!pthread_create(&workers[cpu],NULL,luid_native_worker,(void *)(uintptr_t)cpu));
    }
    unsigned ticks=0;
    while(__atomic_load_n(&luid_ready,__ATOMIC_ACQUIRE)!=2) {CHECK(++ticks<1000);Delay(1);}
    __atomic_store_n(&luid_start,1,__ATOMIC_RELEASE);
    for(unsigned cpu=0;cpu<2;++cpu) {
        CHECK(!pthread_join(workers[cpu],NULL));CHECK(luid_native_values[cpu][0]>before);
        KrnFreeCPUMask(luid_cpu_masks[cpu]);luid_cpu_masks[cpu]=NULL;
    }
    unsigned a=0,b=0;
    while(a<4096 && b<4096) {
        CHECK(luid_native_values[0][a]!=luid_native_values[1][b]);
        if(luid_native_values[0][a]<luid_native_values[1][b])++a;else ++b;
    }
    uint64_t after=GetUniqueID64();CHECK(after>luid_native_values[0][4095] && after>luid_native_values[1][4095]);
    bug("[WCONLUID] native_cpus=2 native_ids=8192 joins=2 PASS\n");
}
#endif
int main(int argc,char **argv)
{
    const char *session_name=pom_session(argc,argv);if(!session_name)return 20;
    UtilityBase=(struct UtilityBase *)OpenLibrary((CONST_STRPTR)"utility.library",51);CHECK(UtilityBase);
    CHECK(DOSBase->dl_lib.lib_Version>50 ||
          (DOSBase->dl_lib.lib_Version==50 && DOSBase->dl_lib.lib_Revision>=88));
    check_open_info(session_name);
    struct wine_aros_file_basic native_attributes;
    CHECK(!query_attributes(NULL,"",&native_attributes) && (native_attributes.attributes&0x10));
    CHECK(!query_attributes(NULL,"windows/system32/locale.nls",&native_attributes) &&
          !(native_attributes.attributes&0x10) && native_attributes.write &&
          !native_attributes.creation && !native_attributes.access && !native_attributes.change);
    CHECK(query_attributes(NULL,"__wcon_missing_attribute_fixture__",&native_attributes)==0xc0000034u);
    bug("[WCONATTR] native_directory=1 file=1 write_time=1 missing=1 PASS\n");
    TaskResBase=OpenResource((CONST_STRPTR)"task.resource");CHECK(TaskResBase);
    KernelBase=OpenResource((CONST_STRPTR)"kernel.resource");CHECK(KernelBase);
#ifdef WCON_SERVER_CLASSES
    luid_native_proof();
#endif
    intptr_t pointer=KrnGetSystemAttr(AROS_RESTRICTED_KATTR_API);CHECK(pointer && pointer!=-1);
    api=(const void *)pointer;CHECK(api->version==WCON_RESTRICTED_API && api->size==sizeof(*api));
    struct wcon_pe pe[2];
#ifdef WCON_ARM64EC
    CHECK(wcon_pe_open_machine(RawNtdll,RawNtdllEnd-RawNtdll,WCON_PE_ARM64X,&pe[0])==WCON_PE_OK);
    CHECK(wcon_pe_open_machine(RawConsole,RawConsoleEnd-RawConsole,WCON_PE_AMD64,&pe[1])==WCON_PE_OK);
#else
    CHECK(wcon_pe_open(RawNtdll,RawNtdllEnd-RawNtdll,&pe[0])==WCON_PE_OK);
#ifdef WCON_WOW64
    CHECK(wcon_pe_open_machine(RawConsole,RawConsoleEnd-RawConsole,WCON_PE_I386,&pe[1])==WCON_PE_OK);
#else
    CHECK(wcon_pe_open(RawConsole,RawConsoleEnd-RawConsole,&pe[1])==WCON_PE_OK);
#endif
#endif
    struct region regions[8]={{NTDLL,pe[0].image_size,NULL},{EXE,pe[1].image_size,NULL},{0,0,NULL},{0,0,NULL}};
    for(unsigned i=0;i<2;++i) {
        regions[i].bytes=malloc(regions[i].size);CHECK(regions[i].bytes);
        if(i) CHECK(wcon_pe_copy_image(&pe[i],regions[i].bytes,regions[i].size)==WCON_PE_OK);
#ifdef WCON_ARM64EC
        else {
            struct wcon_pe source=pe[i];size_t needed=0;
            CHECK(wcon_pe_materialize_arm64ec(&source,regions[i].bytes,regions[i].size,regions[i].base,NULL,0,&needed)==WCON_PE_CAPACITY);
            void *scratch=malloc(needed);CHECK(scratch);
            CHECK(wcon_pe_materialize_arm64ec(&source,regions[i].bytes,regions[i].size,regions[i].base,scratch,needed,&needed)==WCON_PE_OK);free(scratch);
            CHECK(wcon_pe_arm64ec_view(&source,regions[i].bytes,regions[i].size,regions[i].base,&pe[i])==WCON_PE_OK);
            ec_initial=(struct wcon_pe_module){"ntdll.dll",&pe[i],regions[i].bytes,regions[i].size,regions[i].base};
        }
#else
        else CHECK(wcon_pe_materialize(&pe[i],regions[i].bytes,regions[i].size,regions[i].base)==WCON_PE_OK);
#endif
    }
    CHECK(wine_aros_image_info_init(&image_info,pe[1].file,pe[1].file_size,EXE));
#ifdef WCON_WOW64
    CHECK(wine_aros_image_info_wow64(&image_info,PEB+4096));
#endif
    CHECK(permissions(&pe[1],pe[1].entry)==5);
    uint64_t dispatcher=symbol(&pe[0],regions[0].bytes,"__wine_syscall_dispatcher",3);
    uint64_t dispatcher_va=UINT64_C(0x400000000)+(__wine_aros_dispatcher-WineBootstrap);
    CHECK(dispatcher-NTDLL<=pe[0].image_size-8);
    memcpy(regions[0].bytes+dispatcher-NTDLL,&dispatcher_va,8);
    /* ntdll's unix calls: debug output reaches the controller (call 0x1001) */
    uint64_t unix_dispatcher=symbol(&pe[0],regions[0].bytes,"__wine_unix_call_dispatcher",3);
    uint64_t unix_va=UINT64_C(0x400000000)+(__wine_aros_unix_call-WineBootstrap);
    CHECK(unix_dispatcher-NTDLL<=pe[0].image_size-8);
    memcpy(regions[0].bytes+unix_dispatcher-NTDLL,&unix_va,8);
#ifdef WCON_ARM64EC
    /* ARM64EC code reaches unix calls through its own dispatcher pointer; its
     * default is a stub that loads this pointer and loops. */
    uint64_t unix_dispatcher_ec=symbol(&pe[0],regions[0].bytes,"__wine_unix_call_dispatcher_arm64ec",3);
    CHECK(unix_dispatcher_ec-NTDLL<=pe[0].image_size-8);
    memcpy(regions[0].bytes+unix_dispatcher_ec-NTDLL,&unix_va,8);
#endif
    uint64_t ldr=symbol(&pe[0],regions[0].bytes,"LdrInitializeThunk",5);
#if WCON_RESTRICTED_API>=33
    uint64_t exception_dispatcher=symbol(&pe[0],regions[0].bytes,"KiUserExceptionDispatcher",5);
#ifdef WCON_ARM64EC
    /* NtContinue to x64 code re-enters the emulator through this dispatcher. */
    uint64_t emulation_dispatcher=symbol(&pe[0],regions[0].bytes,"KiUserEmulationDispatcher",5);
#else
    uint64_t emulation_dispatcher=0;
#endif
#endif
    uint64_t start=symbol(&pe[0],regions[0].bytes,"RtlUserThreadStart",5);
    tls.threads=&threads;
    tls.ops=(struct wine_aros_tls_ops){NULL,
        symbol(&pe[0],regions[0].bytes,"RtlEnterCriticalSection",5),
        symbol(&pe[0],regions[0].bytes,"RtlLeaveCriticalSection",5),
        suspend_thread,resume_thread,thread_state,wait_clock};
    domain=api->create_domain(WineBootstrap,WineBootstrapEnd-WineBootstrap,0);CHECK(domain);
    const struct wine_aros_vm_ops ops={NULL,reserve_vm,commit_vm,decommit_vm,release_vm,protect_vm};
#ifdef WCON_ARM64EC
    /* ARM64EC translators reserve large JIT and heap spans (FEX: 512MiB
     * code buffer, top-down). Use the free 4GiB above the shared-object and
     * image-view ranges and below the bootstrap code window. */
    CHECK(wine_aros_vm_init(&vm,&ops,UINT64_C(0x300000000),UINT64_C(0x400000000),WINE_AROS_VM_INTERPRETED_X64));
#else
#ifdef WCON_WOW64
    /* The allocator pool excludes the separately published main image. */
    uint64_t low_pool=(EXE+pe[1].image_size+65535)&~UINT64_C(65535);
    if(low_pool<UINT64_C(0x1000000))low_pool=UINT64_C(0x1000000);
    CHECK(wine_aros_vm_init(&vm,&ops,low_pool,TEB,WINE_AROS_VM_NATIVE_ARM64));
#else
    CHECK(wine_aros_vm_init(&vm,&ops,UINT64_C(0x220000000),UINT64_C(0x230000000),WINE_AROS_VM_NATIVE_ARM64));
#endif
#endif
#if WCON_RESTRICTED_API>=34
    /* PAGE_EXECUTE_READWRITE becomes a native JIT page when the kernel has a
     * JIT mode (RWX on VM guests, SPRR switching on Apple silicon). */
    vm.jit=KrnGetSystemAttr(AROS_APPLE_KATTR_JIT_MODE)!=AROS_APPLE_JIT_NONE;
    /* Every thread registers the bootstrap's fault repair (command 40), so
     * MEM_COMMIT charges pages and the first access backs them. */
    vm.lazy=1;
    /* The kernel's high window (64-128 GiB) takes large reservations such as
     * per-thread translator caches; ARM64EC code stays in the main window,
     * which the EC code bitmap covers. */
    vm.high_begin=UINT64_C(0x1000000000);vm.high_end=UINT64_C(0x2000000000);
    bug("[WCONVM] jit pages=%u lazy commit=%u high=%lx-%lx\n",vm.jit,vm.lazy,
        (unsigned long)vm.high_begin,(unsigned long)vm.high_end);
#endif
    for(unsigned i=0;i<2;++i) reserve(regions[i].base,regions[i].size);
    reserve(TEB,6*4096);reserve(PEB,3*4096);
#ifdef WCON_IMAGE_PATH_UNITS
    static const uint16_t image[]=WCON_IMAGE_PATH_UNITS;
    static const uint16_t directory[]=WCON_CURRENT_DIRECTORY_UNITS;
#else
    static const uint16_t image[]={'C',':','\\','c','o','n','s','o','l','e','.','e','x','e'};
    static const uint16_t directory[]={'C',':','\\'};
#endif
    static const uint16_t dlls[]={'C',':','\\','w','i','n','d','o','w','s','\\','s','y','s','t','e','m','3','2'};
    static const uint16_t env[]={0,0};
    const struct wine_aros_file_ops file_ops={NULL,open_directory,close_directory,open_file,read_file,close_file,same_file,overwrite_file,write_file,query_attributes};
    CHECK(wine_aros_files_init(&files,&file_ops,&handles));
    const struct wine_aros_directory_ops directory_ops={.opaque=NULL,.next=next_directory,.create_directory=create_directory};
    CHECK(DOS64Base && wine_aros_files_bind_directory(&files,&directory_ops));
    stdout_binding.handle=Output();CHECK(stdout_binding.handle);
    const struct wine_aros_output_ops output_ops={&stdout_binding,write_output,release_output};
    uint64_t stdout_handle;
    CHECK(!wine_aros_file_bind_output(&files,&output_ops,(uint64_t)stdout_binding.handle,&stdout_handle));
    stdout_binding.leases=1;
#ifdef WCON_VENUS
    const struct wine_aros_output_ops debug_ops={&stderr_leases,write_debug,release_debug};
    uint64_t stderr_handle;
    CHECK(!wine_aros_file_bind_output(&files,&debug_ops,(uint64_t)(uintptr_t)&stderr_leases,&stderr_handle));
    stderr_leases=1;
#endif
    struct wine_aros_process_params params={0};
#ifdef WCON_UNIX_HELPERS
    load_public_roots();
#endif
    params.stdout_handle=stdout_handle;
#ifdef WCON_VENUS
    params.stderr_handle=stderr_handle;
#endif
    params.environment=env;params.environment_units=2;
#ifdef WCON_ENVIRONMENT
    /* KEY=VALUE pairs separated by '|' (ASCII), for exploration */
    static uint16_t environment[1024];size_t environment_units=0;
    for(const char *p=WCON_ENVIRONMENT;*p;++p) {
        CHECK(environment_units<sizeof(environment)/2-2);
        environment[environment_units++]=*p=='|'?0:(unsigned char)*p;
    }
    environment[environment_units++]=0;environment[environment_units++]=0;
    params.environment=environment;params.environment_units=environment_units;
#endif
    params.strings[WINE_AROS_IMAGE_PATH]=(struct wine_aros_string){image,sizeof(image)/2};
#ifdef WCON_COMMAND_LINE_UNITS
    static const uint16_t initial_command[]=WCON_COMMAND_LINE_UNITS;
#else
    const uint16_t *initial_command=image;
#endif
    uint16_t command_line[512];
#ifdef WCON_COMMAND_LINE_UNITS
    size_t command_units=sizeof(initial_command)/2;
#else
    size_t command_units=sizeof(image)/2;
#endif
    CHECK(command_units+32<sizeof(command_line)/2);
    memcpy(command_line,initial_command,command_units*2);
    if(*session_name) {
        command_line[command_units++]=' ';
        for(const char *p=session_name;*p;++p)command_line[command_units++]=(unsigned char)*p;
    }
    params.strings[WINE_AROS_COMMAND_LINE]=(struct wine_aros_string){command_line,command_units};
    params.strings[WINE_AROS_CURRENT_DIRECTORY]=(struct wine_aros_string){directory,sizeof(directory)/2};
    params.strings[WINE_AROS_DLL_PATH]=(struct wine_aros_string){dlls,sizeof(dlls)/2};
    size_t param_bytes=wine_aros_params_size(&params);CHECK(param_bytes);
    regions[2].size=param_bytes;
    /* The kernel writes the bootstrap copy into these pages as service output,
     * before any fault repair exists: commit them eagerly. */
    unsigned lazy=vm.lazy;vm.lazy=0;
    CHECK(!wine_aros_vm_allocate(&vm,&regions[2].base,&regions[2].size,0x3000,4));
    vm.lazy=lazy;
    regions[2].bytes=calloc(1,regions[2].size);CHECK(regions[2].bytes);
    CHECK(wine_aros_params_build(regions[2].bytes,regions[2].size,regions[2].base,&params)==param_bytes);
    load_apiset(&regions[3]);
#ifdef WCON_WOW64
    uint64_t wow_apiset=region_count==4?regions[3].base:0;CHECK(wow_apiset<=UINT32_MAX);
    struct wcon_pe wow_pe;unsigned wow_index=region_count;
    CHECK(wcon_pe_open_machine(RawWowNtdll,RawWowNtdllEnd-RawWowNtdll,WCON_PE_I386,&wow_pe)==WCON_PE_OK);
    struct region *wow=&regions[region_count++];
    *wow=(struct region){UINT64_C(0x38000000),wow_pe.image_size,NULL};
    wow->bytes=malloc(wow->size);CHECK(wow->bytes);
    CHECK(wcon_pe_materialize(&wow_pe,wow->bytes,wow->size,wow->base)==WCON_PE_OK);
    /* Match Wine's separate native/WoW64 ntdll Unix tables. This reserved
     * backend handle selects the 32-bit argument schema without guessing from
     * pointer values or changing the unmodified translator. */
    struct wcon_pe_export wow_unix_handle;
    CHECK(!wcon_pe_find_export(&wow_pe,wow->bytes,wow->size,"__wine_unixlib_handle",&wow_unix_handle) && !wow_unix_handle.forwarder);
    CHECK(wow_unix_handle.rva<=wow->size-8);
    uint64_t wow_ntdll_unix_handle=1;
    memcpy(wow->bytes+wow_unix_handle.rva,&wow_ntdll_unix_handle,8);
    reserve(wow->base,wow->size);
    struct region *teb_init=&regions[region_count++],*peb_init=&regions[region_count++];
    *teb_init=(struct region){TEB,6*4096,calloc(1,6*4096)};
    *peb_init=(struct region){PEB,3*4096,calloc(1,3*4096)};
#ifdef WCON_WINE_DEBUG_LOADER
    /* Wine's actual shared native/WoW64 debug-options page: sorted channels
     * followed by the default ERR-only record. Diagnostic state only. */
    static const unsigned char loader_debug[48]={
        10,'l','o','a','d','d','l','l',0,0,0,0,0,0,0,0,
        10,'m','o','d','u','l','e',0,0,0,0,0,0,0,0,0,
        2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    CHECK(peb_init->bytes);memcpy(peb_init->bytes+8192,loader_debug,sizeof(loader_debug));
#endif
    CHECK(teb_init->bytes && peb_init->bytes);
    struct region *params32=&regions[region_count++];
    params32->size=wine_aros_params32_size(&params);CHECK(params32->size);
    lazy=vm.lazy;vm.lazy=0;
    CHECK(!wine_aros_vm_allocate(&vm,&params32->base,&params32->size,0x3000,4));vm.lazy=lazy;
    params32->bytes=calloc(1,params32->size);CHECK(params32->bytes);
    CHECK(wine_aros_params32_build(params32->bytes,params32->size,params32->base,&params));
    uint32_t value=(uint32_t)EXE;memcpy(peb_init->bytes+0x1008,&value,4);
    value=(uint32_t)params32->base;memcpy(peb_init->bytes+0x1010,&value,4);
    value=(uint32_t)wow_apiset;memcpy(peb_init->bytes+0x1038,&value,4);
    value=10;memcpy(peb_init->bytes+0x10a4,&value,4);
    value=2;memcpy(peb_init->bytes+0x10b0,&value,4);
    uint64_t stack32=0,stack32_size=(1<<20)+8192;
    CHECK(!wine_aros_vm_allocate(&vm,&stack32,&stack32_size,0x2000,4));
    uint64_t stack32_middle=stack32+4096,stack32_length=stack32_size-8192;
    CHECK(!wine_aros_vm_allocate(&vm,&stack32_middle,&stack32_length,0x1000,4));
    CHECK(stack32_middle+stack32_length<=UINT32_MAX);
    /* Populate native ntdll's documented-in-Wine WoW64 init-block pointers
     * from exports of the actual mapped x86 ntdll. */
    uint64_t block=symbol(&pe[0],regions[0].bytes,"LdrSystemDllInitBlock",3)-NTDLL;
    const char *exports[]={"LdrInitializeThunk","KiUserExceptionDispatcher","KiUserApcDispatcher","KiUserCallbackDispatcher","RtlUserThreadStart",NULL,NULL,"LdrSystemDllInitBlock"};
    for(unsigned i=0;i<8;++i)if(exports[i]) {
        struct wcon_pe_export entry;CHECK(!wcon_pe_find_export(&wow_pe,wow->bytes,wow->size,exports[i],&entry) && !entry.forwarder);
        uint64_t address=wow->base+entry.rva;memcpy(regions[0].bytes+block+24+i*8,&address,8);
    }
    memcpy(regions[0].bytes+block+72,&wow->base,8);
    struct wcon_pe_export start32;CHECK(!wcon_pe_find_export(&wow_pe,wow->bytes,wow->size,"RtlUserThreadStart",&start32) && !start32.forwarder);
    wow_start32=wow->base+start32.rva;
    const struct wine_aros_wow64_start main_wow={TEB,PEB,stack32_middle+stack32_length,stack32_middle,EXE+pe[1].entry,PEB+4096,wow_start32};
    CHECK(wine_aros_wow64_teb_build(teb_init->bytes,teb_init->size,&main_wow));
    bug("[WWOW64] PE32 ntdll=%lx teb32=%lx peb32=%lx params32=%lx prepared\n",(unsigned long)wow->base,(unsigned long)(TEB+0x2000),(unsigned long)(PEB+4096),(unsigned long)params32->base);
#endif
    bug("[WCONPROCESS] prepared ntdll=%lx exe=%lx entry=%lx params=%lx ldr=%lx\n",(unsigned long)NTDLL,(unsigned long)EXE,(unsigned long)(EXE+pe[1].entry),(unsigned long)regions[2].base,(unsigned long)ldr);
    CHECK(wine_aros_events_init(&events,&handles));
    sections.files=&files;sections.validate=validate_section;sections.create_shared=create_anonymous_shared;
    views.sections=&sections;views.ops=(struct wine_aros_view_ops){NULL,begin_view,copy_view,publish_view,release_view,begin_data,begin_shared_view,begin_raw};
    views.lcid=0x0409; /* deterministic initial en-US application profile */
    CHECK(wine_aros_registry_init(&registry,&handles));
    CHECK(wine_aros_registry_clock(&registry,NULL,registry_timestamp));
#ifdef WCON_PREFIX_PROFILE_FILE
    /* This prefix owns these Software metadata keys. Native hardware and
     * unrelated machine branches retain their provisioned rights. Wine writes
     * its actual profile values through normal registry operations. */
    for(unsigned i=0;i<WCON_PREFIX_PROFILE_COUNT;++i) {
        CHECK(wine_aros_registry_key(&registry,wcon_prefix_profile_keys[i]));
        CHECK(wine_aros_registry_key_access(&registry,wcon_prefix_profile_keys[i],0xf003f));
    }
#if WCON_PREFIX_VALUE_COUNT > 0
    for(unsigned i=0;i<WCON_PREFIX_VALUE_COUNT;++i) {
        const struct wcon_prefix_value *value=&wcon_prefix_values[i];
        CHECK(wine_aros_registry_key(&registry,value->key));
        if(value->type==1)CHECK(wine_aros_registry_string(&registry,value->key,value->name,value->text));
        else {CHECK(value->type==4);CHECK(wine_aros_registry_dword(&registry,value->key,value->name,value->number));}
    }
#endif
#endif
    /* Explicit volatile profile configuration, not per-call canned answers. */
    const char *session_key="\\Registry\\Machine\\System\\CurrentControlSet\\Control\\Session Manager";
    CHECK(wine_aros_registry_key(&registry,session_key));
    CHECK(wine_aros_registry_dword(&registry,session_key,"SafeProcessSearchMode",1));
    CHECK(wine_aros_registry_dword(&registry,session_key,"SafeDllSearchMode",1));
#ifdef WCON_SYSTEM_FONT_FILE
    const char *font_key="\\Registry\\Machine\\Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts";
    CHECK(wine_aros_registry_key(&registry,font_key));
    for(unsigned i=0;i<WCON_SYSTEM_FONT_COUNT;++i)
        CHECK(wine_aros_registry_string(&registry,font_key,wcon_system_fonts[i][0],wcon_system_fonts[i][1]));
#endif
#if WCON_RESTRICTED_API>=33
    /* Windows ARM64 describes each processor with its identification registers
     * as "CP xxxx" REG_QWORD values (the system-register encoding). Translators
     * such as FEX read them to choose code paths; publish the kernel's values. */
    {
        intptr_t ids=KrnGetSystemAttr(AROS_APPLE_KATTR_CPU_ID_REGISTERS);
        if(ids!=-1 && ids) {
            const struct AROSAppleCPUIDRegisters *id=(const void *)ids;
            static const char *const names[]={"CP 4000","CP 5801","CP 4020","CP 4021","CP 4024","CP 4030","CP 4031","CP 4032","CP 4038","CP 4039","CP 403A"};
            const uint64_t values[]={id->midr,id->ctr,id->pfr0,id->pfr1,id->zfr0,id->isar0,id->isar1,id->isar2,id->mmfr0,id->mmfr1,id->mmfr2};
            unsigned count=KrnGetCPUCount();CHECK(count && count<=64);
            for(unsigned cpu=0;cpu<count;++cpu) {
                char key[96];snprintf(key,sizeof(key),"\\Registry\\Machine\\Hardware\\Description\\System\\CentralProcessor\\%u",cpu);
                CHECK(wine_aros_registry_key(&registry,key));CHECK(wine_aros_registry_key_access(&registry,key,0x20019));
                for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);++i)CHECK(wine_aros_registry_qword(&registry,key,names[i],values[i]));
            }
            bug("[WCONCPU] processors=%u midr=%lx isar0=%lx pfr0=%lx\n",count,(unsigned long)id->midr,(unsigned long)id->isar0,(unsigned long)id->pfr0);
        }
    }
#endif
#ifdef WCON_ARM64EC
    const char *interpreter_key="\\Registry\\Machine\\Software\\Microsoft\\Wow64\\amd64";
    CHECK(wine_aros_registry_key(&registry,interpreter_key));
#ifndef WCON_X64_TRANSLATOR
#define WCON_X64_TRANSLATOR "box64ec.dll"
#endif
    CHECK(wine_aros_registry_string(&registry,interpreter_key,"",WCON_X64_TRANSLATOR));
#endif
#ifdef WCON_WOW64
    const char *wow_key="\\Registry\\Machine\\Software\\Microsoft\\Wow64\\x86";
    CHECK(wine_aros_registry_key(&registry,wow_key));
    CHECK(wine_aros_registry_string(&registry,wow_key,"","libwow64fex.dll"));
#endif
#ifdef WCON_SERVER_CLASSES
    /* This process owns its private volatile display metadata. Wine populates
     * values itself; grant these parent branches instead of supplying a fake
     * adapter/monitor registry snapshot. Other machine branches remain read-only. */
    const char *display_parents[]={
        "\\Registry\\Machine\\System\\CurrentControlSet",
        "\\Registry\\Machine\\System\\CurrentControlSet\\Control",
        "\\Registry\\Machine\\Hardware\\DeviceMap"};
    for(unsigned i=0;i<3;++i) {
        CHECK(wine_aros_registry_key(&registry,display_parents[i]));
        CHECK(wine_aros_registry_key_access(&registry,display_parents[i],0xf003f));
    }
#endif
    CHECK(wine_aros_namespace_init(&object_namespace,&handles));
    CHECK(wine_aros_namespace_directory(&object_namespace,"\\KnownDlls",0xf000f));
#ifdef WCON_SHARED_SESSION
    CHECK(api->version==WCON_RESTRICTED_API);
    shared_session_backing=api->create_shared(WINE_AROS_SESSION_INITIAL_SIZE);CHECK(shared_session_backing);
    struct wine_aros_section *session=wine_aros_section_shared(&shared_session_backing,
        WINE_AROS_SESSION_INITIAL_SIZE,2,release_session_backing);CHECK(session);
    CHECK(wine_aros_namespace_directory(&object_namespace,"\\KernelObjects",0xf000f));
    CHECK(wine_aros_namespace_section(&object_namespace,"\\KernelObjects\\__wine_session",session,5));
    wine_aros_section_release(session);
#endif
    wine_aros_token_init(&token,(uint32_t)getuid());
    CHECK(wine_aros_token_bind(&token,&handles));
    CHECK(wine_aros_registry_key(&registry,WINE_AROS_USER_KEY));
    CHECK(wine_aros_registry_key_access(&registry,WINE_AROS_USER_KEY,0xf003f));
    bug("[WCONPROCESS] current native uid=%lu Wine user key=%s\n",(unsigned long)token.native_uid,WINE_AROS_USER_KEY);
    struct utsname host;CHECK(!uname(&host));
    CHECK(wine_aros_system_init(&system_info,WCON_WINE_VERSION,WCON_WINE_BUILD,host.sysname,host.release));
#ifdef WCON_WOW64
    CHECK(wine_aros_system_emulation(&system_info,WCON_PE_I386));
    if(image_info.bytes[44]&0x20)system_info.emulated_maximum=UINT64_C(0xfffeffff);
#endif
    CHECK(wine_aros_system_random(&system_info,NULL,system_entropy));
    bug("[WCONPROCESS] metadata wine=%s build=%s host=%s release=%s\n",WCON_WINE_VERSION,WCON_WINE_BUILD,host.sysname,host.release);
    uint32_t windows_pid=allocate_windows_identity();
    CHECK(windows_pid && wine_aros_threads_init(&threads,&handles,windows_pid));
    CHECK(wine_aros_exit_init(&process_exit,&threads));
    uint64_t main_handle;uint32_t main_tid=allocate_windows_identity();
    CHECK(main_tid && !wine_aros_thread_prepare(&threads,main_tid,0x1fffff,0,&main_object,&main_handle) && !main_handle && wine_aros_thread_id(main_object)==main_tid);
    const struct wine_aros_wait_ops wait_ops={NULL,wait_clock,wake_waiter};
    CHECK(wine_aros_waits_init(&waits,&events,&threads,&wait_ops));
#if defined(WCON_SERVER_ATOMS) || defined(WCON_NAMED_EVENTS)
    const char *object_dirs[]={"\\Sessions","\\Sessions\\0","\\Sessions\\0\\BaseNamedObjects"};
    for(unsigned i=0;i<sizeof(object_dirs)/sizeof(object_dirs[0]);++i)
        CHECK(wine_aros_namespace_directory(&object_namespace,object_dirs[i],0xf000f));
#endif
#ifdef WCON_SERVER_ATOMS
    uint64_t nls_file,nls_size;size_t nls_read;
    CHECK(!open_file(NULL,"windows/system32/l_intl.nls",&nls_file,&nls_size) && nls_size<=1024*1024);
    unsigned char *nls_bytes=malloc((size_t)nls_size);CHECK(nls_bytes);
    CHECK(!read_file(NULL,nls_file,0,nls_bytes,(size_t)nls_size,&nls_read) && nls_read==nls_size);
    close_file(NULL,nls_file);CHECK(wine_aros_atoms_init(&server_atoms,nls_bytes,(size_t)nls_size));free(nls_bytes);
    CHECK(wine_aros_atom_queries_init(&atom_queries,&server_atoms));
    CHECK(wine_aros_mutants_init(&mutants,&threads,&object_namespace,&server_atoms));
    CHECK(wine_aros_semaphores_init(&semaphores,&handles));
    waits.extra_opaque=NULL;waits.extra_acquire=acquire_extra_wait;
#ifdef WCON_SERVER_CLASSES
    const char *station_dirs[]={"\\Sessions\\0\\Windows",WINE_AROS_WINSTATIONS_DIRECTORY};
    for(unsigned i=0;i<sizeof(station_dirs)/sizeof(station_dirs[0]);++i)CHECK(wine_aros_namespace_directory(&object_namespace,station_dirs[i],0xf000f));
    CHECK(wine_aros_winstations_init(&server_winstations,&object_namespace,&server_atoms));
    CHECK(wine_aros_shared_init(&shared_objects,&shared_session_backing,write_session_backing,WINE_AROS_SESSION_INITIAL_SIZE));
    CHECK(wine_aros_classes_init(&server_classes,&server_atoms,&shared_objects));
    CHECK(wine_aros_desktops_init(&server_desktops,&server_winstations,&shared_objects,&threads));
#ifdef WCON_CLIPBOARD_LIBRARY
    const struct wine_aros_user_ops user_ops={NULL,user_identity_allocate,user_identity_release,user_identity_query};
    CHECK(wine_aros_users_init(&server_users,&shared_objects,&user_ops));
#else
    /* GUI identities require the shared resident service. */
    CHECK(0);
#endif
    CHECK(wine_aros_desktops_roots(&server_desktops,&server_users,&server_classes));
    CHECK(wine_aros_queues_init(&server_queues,&server_desktops,NULL,wait_clock));
#ifdef WCON_CLIPBOARD_LIBRARY
    clipboard_library=OpenLibrary((CONST_STRPTR)WCON_CLIPBOARD_LIBRARY,1);CHECK(clipboard_library);
    CHECK(wine_aros_clipboard_init(&server_clipboard,clipboard_library,clipboard_request,clipboard_window));
    CHECK(clipboard_attached==1);
    const struct wine_aros_sent_ops sent_ops={NULL,sent_request,sent_resolve,wait_clock,sent_publish,sent_hung};
    CHECK(wine_aros_sent_init(&server_sent,server_clipboard.client,&sent_ops));
    CHECK(wine_aros_queues_sent(&server_queues,&server_sent,sent_receive));
#ifdef WCON_CLIPBOARD_DEVICE
    clipboard_worker=pc_worker_create(WCON_CLIPBOARD_DEVICE,0);CHECK(clipboard_worker);
    CHECK(wine_aros_clipboard_publisher(&server_clipboard,NULL,clipboard_changed));
#endif

#endif
    CHECK(native_inputs_start());
    check_region_algebra();

#endif
#endif
    pthread_t thread;CHECK(!pthread_create(&thread,NULL,client,NULL));
    unsigned index=0,nt_count=0;uint64_t offset=0;int described=0,published=0;
    while(!__atomic_load_n(&finished,__ATOMIC_ACQUIRE) || children) {
#ifdef WCON_SERVER_CLASSES
        CHECK(!wine_aros_queues_timers_poll(&server_queues));
#ifdef WCON_CLIPBOARD_LIBRARY
        CHECK(!wine_aros_queues_activity(&server_queues,NULL,queue_activity_publish));
        CHECK(!wine_aros_sent_poll(&server_sent));
#endif
        CHECK(native_inputs_poll());
#ifdef WCON_CLIPBOARD_DEVICE
        CHECK(clipboard_poll());
#endif

#endif
        CHECK(update_kuser());
        CHECK(wine_aros_tls_poll(&tls));
        if(!tls.exclusive)service_children();
#ifdef WCON_CLIPBOARD_DEVICE
        if(!tls.exclusive)clipboard_service_held();
#endif
        if(waits.count)CHECK(wine_aros_waits_poll(&waits));
#ifdef WCON_VENUS
        venus_poll();
#endif
        struct AROSRestrictedWork work;
        if(!tls.exclusive && deferred_head) {
            struct deferred_work *held=deferred_head;deferred_head=held->next;
            if(!deferred_head)deferred_tail=&deferred_head;
            work=held->work;free(held);
        } else if(!
#if WCON_RESTRICTED_API >= 32
            api->take_domain(domain,&work)
#else
            api->take(&work)
#endif
            ) { KrnSwitch();continue; }
        if(tls.exclusive && work.channel!=wine_aros_tls_owner(&tls)) {
            struct deferred_work *held=malloc(sizeof(*held));CHECK(held);
            held->next=NULL;held->work=work;*deferred_tail=held;deferred_tail=&held->next;
            continue;
        }
        uint64_t words[32];CHECK(work.length==256);memcpy(words,work.bytes,256);
        if(tls.exclusive && !(words[0]==3 && words[1]==0xd && words[2]==21))
            CHECK(wine_aros_tls_cancel(&tls,work.channel)); /* owner is stopped at this request */
        if(words[0]==10) {
            CHECK(index<region_count && !described && words[1]==index && !published);
            memset(work.bytes,0,256);memcpy(work.bytes,&regions[index].base,8);memcpy(work.bytes+8,&regions[index].size,8);
            described=1;CHECK(complete_work(&work));
        } else if(words[0]==11) {
            CHECK(index<region_count && described && words[1]==index && words[2]==offset && offset<regions[index].size && !published);
            memcpy(work.bytes,regions[index].bytes+offset,256);offset+=256;
            if(offset==regions[index].size) { ++index;offset=0;described=0; }
            CHECK(complete_work(&work));
        } else if(words[0]==12) {
            CHECK(index==region_count && !published && words[1]>=STACK_BYTES && !(words[1]&15));publish(&pe[0],&regions[0]);publish(&pe[1],&regions[1]);published=1;
#ifdef WCON_WOW64
            publish(&wow_pe,&regions[wow_index]);
#endif
            CHECK(wine_aros_thread_bind(&threads,main_object,work.channel,TEB));
            CHECK(wine_aros_thread_set_schedule(&threads,main_object,__atomic_load_n(&main_affinity,__ATOMIC_ACQUIRE),8,8));
            uint64_t memory=(uint64_t)AvailMem(MEMF_TOTAL);
            CHECK(wine_aros_system_basic(&system_info,memory,__atomic_load_n(&main_affinity,__ATOMIC_ACQUIRE),
                0x10000,AROS_RESTRICTED_CODE_END-1,4096,65536));
            bug("[WCONSYS] managed_bytes=%lu affinity=%lx processors=%u page=4096 granule=65536\n",
                (unsigned long)memory,(unsigned long)__atomic_load_n(&main_affinity,__ATOMIC_ACQUIRE),system_info.basic[56]);
            create_kuser();
#ifdef WCON_ARM64EC
            ec_bitmap_create();
#endif
            uint64_t reply[32]={ldr,TEB,PEB,words[1],EXE+pe[1].entry,start,regions[2].base,EXE,words[1]-STACK_BYTES,threads.process_id,wine_aros_thread_id(main_object),0,PEB,system_info.basic[56]};
#ifdef WCON_ARM64EC
            reply[14]=EC_BITMAP_BASE;ec_stack(&reply[15],&reply[16]);
#endif
#if WCON_RESTRICTED_API>=33
            reply[17]=exception_dispatcher;reply[18]=emulation_dispatcher;reply[19]=alert_create(wine_aros_thread_id(main_object));
#endif
            reply[20]=regions[3].base;
            memcpy(work.bytes,reply,256);CHECK(complete_work(&work));
            bug("[WCONPROCESS] entering real LdrInitializeThunk\n");
        } else if(words[0]==20) {
            struct native_thread *t=children;
            while(t && t->id!=words[2])t=t->next;
            CHECK(published && t && !t->configured && !wine_aros_thread_by_channel(&threads,work.channel));
            CHECK(words[1]>=STACK_BYTES && !(words[1]&15));
            t->channel=work.channel;t->configured=1;
            uint64_t reply[32]={ldr,t->teb,PEB,words[1],t->entry,start,0,0,words[1]-STACK_BYTES,threads.process_id,t->id,1,t->argument};
#ifdef WCON_ARM64EC
            reply[14]=EC_BITMAP_BASE;ec_stack(&reply[15],&reply[16]);
#endif
#if WCON_RESTRICTED_API>=33
            reply[17]=exception_dispatcher;reply[18]=emulation_dispatcher;reply[19]=alert_create(t->id);
#endif
            memcpy(work.bytes,reply,256);CHECK(complete_work(&work));
#ifdef WCON_WOW64
        } else if(words[0]==22) {
            struct native_thread *t=children;
            while(t && t->channel!=work.channel)t=t->next;
            CHECK(t && t->configured && !t->ready && t->teb_snapshot && words[2]==t->id);
            CHECK(words[1]==t->teb_uploaded && t->teb_uploaded<WINE_AROS_WOW64_TEB_BYTES);
            memcpy(work.bytes,t->teb_snapshot+t->teb_uploaded,256);t->teb_uploaded+=256;
            if(t->teb_uploaded==WINE_AROS_WOW64_TEB_BYTES){free(t->teb_snapshot);t->teb_snapshot=NULL;}
            CHECK(complete_work(&work));
#endif
#if WCON_RESTRICTED_API>=34
        } else if(words[0]==40) {
            /* Fault repair: first access to a lazily committed page. */
            static unsigned long demanded,declined;
            uint32_t status=wine_aros_vm_demand(&vm,words[1]);
            if(status && ++declined<=8)bug("[WCONVM] demand declined address=%lx esr=%lx status=%x\n",(unsigned long)words[1],(unsigned long)words[2],status);
            if(!status)++demanded;
            if(!status && !(demanded&(demanded-1)))bug("[WCONVM] demand pages=%lu\n",demanded);
            memset(work.bytes,0,256);memcpy(work.bytes,&status,4);CHECK(complete_work(&work));
#endif
        } else if(words[0]==21) {
            struct native_thread *t=children;
            while(t && t->channel!=work.channel)t=t->next;
            CHECK(t && t->configured && !t->ready && words[1]==t->teb);
#ifdef WCON_WOW64
            CHECK(t->teb_uploaded==WINE_AROS_WOW64_TEB_BYTES && !t->teb_snapshot);
#endif
            CHECK(api->suspend_thread(domain,t->channel)==0);
            memset(work.bytes,0,256);CHECK(complete_work(&work));t->ready=1;
#ifdef WCON_SERVER_TRANSPORT
#ifdef WCON_SERVER_CLASSES
        } else if(words[0]==31) {
            CHECK(published && wine_aros_thread_by_channel(&threads,work.channel));
            if(words[1]>=10 && words[1]<=12) {
                native_input_packet(work.channel,work.bytes);CHECK(complete_work(&work));continue;
            }
#ifdef WCON_VENUS
            if(words[1]==14) {
                uint32_t status=native_vulkan_present((uint32_t)words[2],words[3],words[4],(uint32_t)(words[5]>>32),(uint32_t)words[5],
                                                      (int32_t)(words[6]>>32),(int32_t)words[6]);
                memset(work.bytes,0,256);memcpy(work.bytes,&status,sizeof(status));CHECK(complete_work(&work));continue;
            }
#endif
            if(words[1]>=4 && words[1]<=9) {
                if(!native_surfaces.next)CHECK(native_surfaces_init());
                wc_surface_packet(&native_surfaces,work.channel,work.bytes);CHECK(complete_work(&work));continue;
            }
            unsigned bad_position=0;
            if(words[1]==13) {
                bad_position=words[3]>UINT32_MAX || words[4]>UINT32_MAX || words[5]!=1;
                for(unsigned i=6;i<32;i++)if(words[i])bad_position=1;
            }
            uint32_t status=words[2]>UINT32_MAX || bad_position?0xc000000du:
                native_window_dispatch(work.channel,words[1],(uint32_t)words[2],
                                       (uint32_t)words[3],(uint32_t)words[4]);
            bug("[WGUIWINDOW] action=%lu hwnd=%lx status=%lx\n",(unsigned long)words[1],(unsigned long)words[2],(unsigned long)status);
            memset(work.bytes,0,256);memcpy(work.bytes,&status,sizeof(status));CHECK(complete_work(&work));
#endif
        } else if(words[0]==30) {
            CHECK(published && wine_aros_thread_by_channel(&threads,work.channel));
#ifdef WCON_CLIPBOARD_DEVICE
            if(clipboard_hold(&work))continue;
#endif
#ifdef WCON_SERVER_ATOMS
            #ifdef WCON_SERVER_CLASSES
            const struct wine_aros_server_ops server_ops={NULL,execute_server};
#else
            const struct wine_aros_server_ops server_ops={&server_atoms,wine_aros_atoms_execute};
#endif
            wine_aros_server_dispatch(&server_channels,&server_ops,work.channel,work.bytes);
#else
            wine_aros_server_dispatch(&server_channels,NULL,work.channel,work.bytes);
#endif
            CHECK(complete_work(&work));
#endif
        } else {
            CHECK(published && words[0]==3);
            int tls_chunk=words[1]==0xd && words[2]==21 && words[3];
            int view_chunk=(words[1]==0x28 || words[1]==0x9e || words[1]==0x9b) && words[2]==12 && words[3];
            int registry_chunk=words[2]==24 || words[2]==22 || (words[2]==6 && words[15]);
            /* Count NT calls, not internal packet fragments; supervisor bounds runtime. */
            if(!view_chunk && !tls_chunk && !registry_chunk)CHECK(++nt_count);
            /* Yields and Venus calls are too frequent to trace */
            if(!view_chunk && !tls_chunk && !registry_chunk && words[1]!=0x46 && words[1]!=0x31 && words[1]!=0x1000 && words[1]!=0x1001)bug("[WCONPROCESS] NT id=%lx protocol=%lu args=%lx,%lx,%lx,%lx,%lx,%lx\n",(unsigned long)words[1],(unsigned long)words[2],(unsigned long)words[4],(unsigned long)words[5],(unsigned long)words[6],(unsigned long)words[7],(unsigned long)words[8],(unsigned long)words[9]);
#ifdef WCON_SERVER_ATOMS
            if((words[1]==0x47 || words[1]==0x14) && words[2]==35) {
                uint32_t atom=0,status=0xc000000du;
                uint64_t bytes=words[5];
                if(words[4] && words[6] && words[6]<=UINT64_MAX-2 && bytes && !(bytes&1)) {
                    status=bytes>192?0xc00000bbu:wine_aros_global_atom(&server_atoms,work.bytes+64,(unsigned)bytes,words[1]==0x47,&atom);
                }
                memset(work.bytes,0,256);memcpy(work.bytes,&status,4);memcpy(work.bytes+8,&atom,4);
                CHECK(complete_work(&work));
            } else if(words[1]==0x8c && words[2]==1) {
                unsigned char name[510];unsigned bytes=0;uint32_t count=0;
                uint32_t status=words[4]>UINT16_MAX?0xc000000du:wine_aros_global_atom_info(&server_atoms,(uint32_t)words[4],name,&bytes,&count);
                if(!status)wine_aros_global_atom_release(&server_atoms,(uint32_t)words[4]);
                memset(work.bytes,0,256);memcpy(work.bytes,&status,4);CHECK(complete_work(&work));
            } else
            if((words[1]==0x20 && words[2]==25) || (words[1]==0xc5 && words[2]==26)) {
                wine_aros_mutants_dispatch(&mutants,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0xbf && (words[2]==23 || words[2]==24)) {
                CHECK(wine_aros_thread_by_channel(&threads,work.channel));
                wine_aros_atom_query_dispatch(&atom_queries,work.channel,work.bytes);CHECK(complete_work(&work));
            } else
#endif
#ifdef WCON_VENUS
            if(words[1]==AVS_SYSCALL && words[2]==1) {
                venus_dispatch(&work,words);
            } else
#endif
#ifdef WCON_NET_BSP
            if(words[1]==0x1003 && words[2]==0x574e) {
                CHECK(api->thread_state(domain,work.channel)&AROS_RESTRICTED_THREAD_ACTIVE);
                net_dispatch(work.channel,work.bytes);CHECK(complete_work(&work));
            } else
#endif
#ifdef WCON_UNIX_HELPERS
            if(words[2]==WINE_AROS_UNIX_PROTOCOL && (words[1]==0x23 || words[1]==0x1002)) {
                CHECK(api->thread_state(domain,work.channel)&AROS_RESTRICTED_THREAD_ACTIVE);
                if(words[1]==0x23)wine_aros_unix_query(&unix_services.ops,work.channel,work.bytes);
                else wine_aros_unix_dispatch(&unix_services,work.channel,work.bytes);
                CHECK(complete_work(&work));
            } else
#endif
            if((words[1]==0xc6 || words[1]==0xec) && words[2]==38) {
                wine_aros_files_dispatch(&files,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==7 && words[2]==36) {
                unsigned type=wine_aros_handle_type(&handles,words[4]);
                uint32_t status=!type?0xc0000008u:
                    (type==WINE_AROS_FILE || type==WINE_AROS_DIRECTORY || type==WINE_AROS_OUTPUT)?0xc0000010u:0xc0000024u;
                if(words[5] || words[6] || words[7])status=0xc00000bbu;
                /* These handles have no device control provider. In particular,
                 * redirected stdout is not a ConDrv screen buffer. */
                memset(work.bytes,0,256);memcpy(work.bytes,&status,4);
                CHECK(complete_work(&work));
            } else if(words[1]==0xd && words[2]==21) {
                wine_aros_tls_dispatch(&tls,work.channel,work.bytes);
                CHECK(!tls.failed_release);
                CHECK(complete_work(&work));
            } else if((words[2]==2 && (words[1]==0x18 || words[1]==0x1e || words[1]==0x6b)) || (words[2]==3 && words[1]==0x23) || (words[2]==10 && words[1]==0x50)) {
                if(words[1]==0x18 || words[1]==0x1e || words[1]==0x6b)bug("[WCONVM] request id=%lx base=%lx size=%lx\n",(unsigned long)words[1],(unsigned long)words[12],(unsigned long)words[13]);
                uint64_t request=words[1],release=words[1]==0x1e && (words[7]&0x8000);
                wine_aros_vm_dispatch(&vm,work.bytes);
#ifdef WCON_ARM64EC
                {
                    uint64_t reply[4];memcpy(reply,work.bytes,sizeof(reply));
                    if(!reply[0] && request==0x6b && reply[3]) {
                        CHECK(ec_private_count<EC_PRIVATE_MAX);
                        ec_private[ec_private_count].base=reply[1];ec_private[ec_private_count++].size=reply[2];
                        CHECK(ec_bitmap_refresh());
                        bug("[WCONVM] ec code base=%lx size=%lx\n",(unsigned long)reply[1],(unsigned long)reply[2]);
                    } else if(!reply[0] && release) {
                        for(unsigned i=0;i<ec_private_count;++i)if(ec_private[i].base==reply[1]) {
                            ec_private[i]=ec_private[--ec_private_count];CHECK(ec_bitmap_refresh());break;
                        }
                    }
                }
#else
                (void)request;(void)release;
#endif
                if(words[1]==0x18 || words[1]==0x1e || words[1]==0x50 || words[1]==0x6b)bug("[WCONVM] id=%lx status=%x word1=%lx word2=%lx\n",(unsigned long)words[1],(unsigned)le32(work.bytes),(unsigned long)(le32(work.bytes+8)|((uint64_t)le32(work.bytes+12)<<32)),(unsigned long)(le32(work.bytes+16)|((uint64_t)le32(work.bytes+20)<<32)));
                CHECK(complete_work(&work));
            } else if((words[1]==4 || words[1]==0x5b) && words[2]==19) {
                CHECK(wine_aros_thread_by_channel(&threads,work.channel));
                CHECK(wine_aros_waits_dispatch(&waits,work.channel,work.bytes));CHECK(complete_work(&work));
            } else if(words[1]==0x2c && words[2]==1) {
                wine_aros_exit_dispatch(&process_exit,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0x53 && words[2]==1) {
                wine_aros_thread_terminate_dispatch(&threads,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0x10 && words[2]==1) {
                wine_aros_thread_object_query_dispatch(&threads,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0x25 && words[2]==1) {
                wine_aros_thread_query_dispatch(&threads,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0x1001 && words[2]==1) {
                /* __wine_dbg_write text, at most 192 bytes per request */
                uint64_t length=words[4]<=192?words[4]:192;char text[193];
                memcpy(text,work.bytes+64,length);text[length]=0;bug("%s",text);
                memset(work.bytes,0,256);CHECK(complete_work(&work));
            } else if(words[1]==0x46 && words[2]==1) {
                /* NtYieldExecution: the controller yields as well, so the
                 * native renderer threads the caller waits for can run */
                memset(work.bytes,0,256);CHECK(complete_work(&work));KrnSwitch();
            } else if(words[1]==0xb8 && words[2]==37) {
                wine_aros_thread_open_dispatch(&threads,work.channel,work.bytes);
                bug("[WCONTHREAD] open pid=%lx tid=%lx status=%x\n",(unsigned long)words[12],(unsigned long)words[13],(unsigned)le32(work.bytes));
                CHECK(complete_work(&work));
            } else if(words[1]==0x9a && words[2]==1) {
                wine_aros_thread_next_dispatch(&threads,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0x3c && words[2]==1) {
                /* NtDuplicateObject within this process (shared handle objects). */
                wine_aros_duplicate_dispatch(&threads,work.channel,work.bytes);
                bug("[WCONPROCESS] duplicate source=%lx status=%x handle=%lx\n",(unsigned long)words[5],(unsigned)le32(work.bytes),
                    (unsigned long)(le32(work.bytes+8)|((uint64_t)le32(work.bytes+12)<<32)));
                CHECK(complete_work(&work));
            } else if(words[1]==0x85 && words[2]==18) {
                create_thread(&work);
            } else if(words[1]==0x52 && words[2]==1) {
                const struct wine_aros_thread_ops thread_ops={NULL,resume_thread};
                wine_aros_thread_resume_dispatch(&threads,&thread_ops,work.bytes);CHECK(complete_work(&work));
#ifdef WCON_SERVER_ATOMS
            } else if((words[1]==0x83 && words[2]==17) || (words[1]==0xa && words[2]==1)) {
                wine_aros_semaphores_dispatch(&semaphores,work.bytes);
                CHECK(wine_aros_waits_poll(&waits));
                CHECK(complete_work(&work));
#endif
            } else if((words[1]==0x48 && words[2]==17) || ((words[1]==0xe || words[1]==0xd7) && words[2]==1)) {
                wine_aros_events_dispatch(&events,work.bytes);
                CHECK(wine_aros_waits_poll(&waits));
                CHECK(complete_work(&work));
            } else if((words[1]==0x43 && words[2]==14) || (words[1]==0xf8 && words[2]==1)) {
                const struct wine_aros_context_ops context_ops={NULL,test_user_apcs};
                wine_aros_context_dispatch(&context_ops,work.channel,work.bytes);
                bug("[WCONPROCESS] continue admission status=%lx flags=%lx\n",(unsigned long)le32(work.bytes),(unsigned long)words[12]);
                CHECK(complete_work(&work));
            } else if(((words[1]==6 || words[1]==8) && words[2]==15) ||
                      (words[1]==0x35 && words[2]==0x4449) ||
                      ((words[1]==0x11 || words[1]==0x27) && words[2]==16) ||
                      ((words[1]==0x33 || words[1]==0x55 || words[1]==0x3d || words[1]==0xbe) && words[2]==4) || (words[1]==0x49 && words[2]==5) || ((words[1]==0xf || words[1]==0x39) && words[2]==1)) {
                unsigned char requested_name[128];memcpy(requested_name,work.bytes+128,128);
                wine_aros_files_dispatch(&files,work.channel,work.bytes);
                if(le32(work.bytes)==0xc00000bbu && words[2]==4) {
                    char text[65];for(unsigned i=0;i<64;i++)text[i]=requested_name[2*i+1]?'?':requested_name[2*i];text[64]=0;
                    bug("[WCONFILE] refused id=%lx name=%s access=%lx options=%lx root=%lx attrs=%lx disposition=%lx share=%lx\n",
                        (unsigned long)words[1],text,(unsigned long)words[5],(unsigned long)words[3],(unsigned long)words[12],
                        (unsigned long)words[13],(unsigned long)words[11],(unsigned long)words[10]);
                }
                bug("[WCONPROCESS] file service id=%lx status=%lx\n",(unsigned long)words[1],(unsigned long)le32(work.bytes));
                CHECK(complete_work(&work));
            } else if(words[1]==0x6c && words[2]==1) {
                const uint64_t system_images[]={regions[0].base,regions[1].base};
                uint64_t status=wine_aros_views_same(&views,&vm,system_images,2,words[4],words[5]);
                memset(work.bytes,0,256);memcpy(work.bytes,&status,8);
                CHECK(complete_work(&work));
            } else if(((words[1]==0x28 || words[1]==0x2a || words[1]==0x9e || words[1]==0x9b) && words[2]==12) || (words[1]==0x15 && words[2]==13)) {
                wine_aros_views_dispatch(&views,work.channel,work.bytes);
                CHECK(complete_work(&work));
            } else if((words[1]==0x4a || words[1]==0x51) && words[2]==11) {
                wine_aros_sections_dispatch(&sections,work.bytes);
                bug("[WCONPROCESS] section service id=%lx status=%lx\n",(unsigned long)words[1],(unsigned long)le32(work.bytes));
                CHECK(complete_work(&work));
            } else if((words[1]==0x19 || words[1]==0x1c) && words[2]==9 && words[5]==12) {
                wine_aros_process_info_dispatch(&process_info,work.bytes);
                CHECK(complete_work(&work));
            } else if(words[1]==0x19 && words[2]==9) {
                wine_aros_image_info_dispatch(&image_info,work.bytes);
                bug("[WCONPROCESS] process image query status=%lx\n",(unsigned long)le32(work.bytes));
                CHECK(complete_work(&work));
            } else if((words[1]==0x21 || words[1]==0xb5 || words[1]==0x24 || words[1]==0x42) && words[2]==8) {
                wine_aros_token_dispatch(&token,work.bytes);
                bug("[WCONPROCESS] token query class=%lu status=%lx\n",(unsigned long)words[5],(unsigned long)le32(work.bytes));
                CHECK(complete_work(&work));
            } else if(words[1]==0x68 && words[2]==28) {
                const struct wine_aros_luid_ops ops={NULL,allocate_luid};
                wine_aros_luid_dispatch(&ops,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0x31 && words[2]==32) {
                wine_aros_performance_dispatch(NULL,wait_clock,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0xcc && words[2]==33) {
                wine_aros_timer_resolution_dispatch(work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0xf0 && words[2]==34) {
                static int timer_resolution_requested;
                wine_aros_set_timer_resolution_dispatch(&timer_resolution_requested,work.bytes);CHECK(complete_work(&work));
            } else if(words[1]==0x5a && words[2]==20) {
                const struct wine_aros_realtime_ops realtime_ops={NULL,realtime_snapshot};
                wine_aros_realtime_dispatch(&realtime_ops,work.bytes);CHECK(complete_work(&work));
            } else if((words[1]==0x36 || words[1]==0xcb) && words[2]==7) {
                wine_aros_system_dispatch(&system_info,work.bytes);
                bug("[WCONPROCESS] system service class=%lu status=%lx\n",(unsigned long)words[4],(unsigned long)le32(work.bytes));
                CHECK(complete_work(&work));
            } else if((words[1]==0x16 || words[1]==0x32 || words[1]==0x13) && words[2]==27) {
                wine_aros_registry_metadata(&registry,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if((words[1]==0x17 || words[1]==0x16 || words[1]==0x32 || words[1]==0x13) && words[2]==22) {
                wine_aros_registry_fetch(&registry,work.channel,work.bytes);CHECK(complete_work(&work));
            } else if(words[2]==6 && (words[1]==0x8f || words[1]==0x60 || words[1]==0xb0 || words[1]==0x12 || words[1]==0x17 || words[1]==0x1d || words[1]==0x58 || words[1]==0x37 || words[1]==0x7e || words[1]==0xb4 || words[1]==0x64
#ifdef WCON_NAMED_EVENTS
                || words[1]==0x40 || words[1]==0x48
#endif
                )) {
                struct wine_aros_name name={0};
                uint64_t status=wine_aros_name_push(&names,work.channel,work.bytes,&name);
                if(!status) {
                    if(words[1]==0x64) {
#if WCON_RESTRICTED_API>=33
                        const struct wine_aros_alert_ops alert_ops={NULL,resolve_alert,signal_alert};
                        uint32_t status=wine_aros_alert_many(&alert_ops,&name);
                        memset(work.bytes,0,256);memcpy(work.bytes,&status,4);
                        if(!status)CHECK(wine_aros_waits_poll(&waits));
#else
                        uint32_t status=0xc00000bbu;memset(work.bytes,0,256);memcpy(work.bytes,&status,4);
#endif
                    } else if(words[1]==0x58 || words[1]==0x37)
                        wine_aros_namespace_dispatch(&object_namespace,&name,work.bytes);
#ifdef WCON_NAMED_EVENTS
                    else if(words[1]==0x40 || words[1]==0x48)
                        wine_aros_events_named(&events,&object_namespace,&name,work.bytes);
#endif
#ifdef WCON_SERVER_ATOMS
                    else if(words[1]==0x7e || words[1]==0xb4)
                        wine_aros_mutants_named(&mutants,work.channel,&name,work.bytes);
#endif
                    else wine_aros_registry_dispatch_channel(&registry,work.channel,&name,work.bytes);
                    free(name.bytes);
                } else { memset(work.bytes,0,256);memcpy(work.bytes,&status,8); }
                if(!registry_chunk)bug("[WCONPROCESS] named service id=%lx status=%lx pending_names=%u\n",(unsigned long)words[1],(unsigned long)le32(work.bytes),names.count);
                CHECK(complete_work(&work));
#if WCON_RESTRICTED_API>=33
            } else if(words[1]==0x67 && words[2]==1) {
                /* NtAlertThreadByThreadId: set the target's alert event and let
                 * the wait coordinator complete a parked NtWaitForAlertByThreadId. */
                uint64_t handle=alert_handle(words[4]);
                uint32_t status=handle?wine_aros_event_set(&events,handle,NULL):0xc000000bu;
                if(!status)CHECK(wine_aros_waits_poll(&waits));
                memset(work.bytes,0,256);memcpy(work.bytes,&status,4);CHECK(complete_work(&work));
#endif
            } else if(words[1]==0x93 && words[2]==1) {
                /* NtFlushInstructionCache. Code reaches execution only through a
                 * W^X protection transition, and the kernel's executable
                 * publication already cleans data and invalidates instruction
                 * caches on every CPU. The current process needs no further work;
                 * other process handles are not provided by this controller. */
                uint32_t status=(words[4]==UINT64_MAX)?0u:0xc0000008u;
                memset(work.bytes,0,256);memcpy(work.bytes,&status,4);CHECK(complete_work(&work));
            } else if(words[1]==0x89 && words[2]==1) {
                /* NtCreateUserProcess is not provided by this process-local
                 * controller. Return an actual capability failure so Wine can
                 * use its desktop-root fallback; no child/handle is fabricated. */
                memset(work.bytes,0,256);uint32_t status=0xc00000bbu;
                memcpy(work.bytes,&status,4);CHECK(complete_work(&work));
            } else {
                /* Exploration stop: leave the actual call pending for debugger
                 * inspection. Supervisor bounds the run; no synthetic NT success. */
                bug("[WCONPROCESS] unsupported NT service held for debugger id=%lx\n",(unsigned long)words[1]);
                for(;;) Delay(50);
            }
        }
    }
    CHECK(!pthread_join(thread,NULL));
    /* Preserve the actual execution failure before strict cleanup can reject
     * resources left by that failure. Cleanup still requires the same zeros. */
#if WCON_RESTRICTED_API>=33
    bug("[WCONPROCESS] returned status=%ld value=%lx calls=%u denied=%lu rejected=%lu exceptions=%lu; native execution returned\n",(long)result.status,(unsigned long)result.value,nt_count,(unsigned long)result.denied,(unsigned long)result.rejected,(unsigned long)result.exceptions);
#else
    bug("[WCONPROCESS] returned status=%ld value=%lx calls=%u denied=%lu rejected=%lu; native execution returned\n",(long)result.status,(unsigned long)result.value,nt_count,(unsigned long)result.denied,(unsigned long)result.rejected);
#endif
    bug("[WCONPROCESS] exit pc=%lx esr=%lx far=%lx\n",(unsigned long)result.pc,(unsigned long)result.esr,(unsigned long)result.far);
#ifdef WCON_SERVER_CLASSES
    native_surfaces_close();
    unsigned native_left=native_window_count;native_windows_close();native_inputs_close();
    bug("[WGUIWINDOW] rundown live=%u forced=%u opened=%u closed=%u\n",native_window_count,native_left,native_opened,native_closed);
#endif
#ifdef WCON_SERVER_CLASSES
    CHECK(!native_left && native_opened==native_closed);
#endif
    /* Application errors still need complete domain/provider teardown before
     * the qualification contract rejects the nonzero exit or missing output. */
    int provider_profile_ok=1;
    int execution_ok=!result.status && !result.denied && !result.rejected &&
        process_exit.started && process_exit.first_phase && process_exit.final_phase && !process_exit.exit_status;
#ifdef WGUI_LIFECYCLE
    execution_ok=execution_ok && !joined_workers && !worker_exits && stdout_binding.bytes==sizeof(WGUI_LIFECYCLE_OUTPUT)-1;
#else
    bug("[WCONPROCESS] workers joined=%u exits=%u stdout_bytes=%lu\n",joined_workers,(unsigned)worker_exits,(unsigned long)stdout_binding.bytes);
    execution_ok=execution_ok && joined_workers==WCON_CONSOLE_THREADS && !worker_exits && stdout_binding.bytes==WCON_CONSOLE_BYTES;
#endif
    CHECK(!children && !waits.count && !waits.head && !names.pending && !names.count);
#ifdef WCON_SERVER_TRANSPORT
    wine_aros_server_destroy(&server_channels);
    CHECK(!server_channels.head && !server_channels.count);
#ifdef WCON_SERVER_ATOMS
#ifdef WCON_SERVER_CLASSES
    CHECK(server_queues.hardware_enqueued==server_queues.hardware_accepted+server_queues.hardware_discarded);
#ifdef WGUI_LIFECYCLE
    CHECK(server_queues.hardware_discarded==server_queues.hardware_window_retired);
#else
    CHECK(!server_queues.hardware_discarded && !server_queues.hardware_window_retired);
#endif
    bug("[WCONHW] pending=%lu enqueued=%llu accepted=%llu discarded=%llu window_retired=%llu\n",
        (unsigned long)server_queues.hardware_messages,(unsigned long long)server_queues.hardware_enqueued,
        (unsigned long long)server_queues.hardware_accepted,(unsigned long long)server_queues.hardware_discarded,
        (unsigned long long)server_queues.hardware_window_retired);
#ifdef WCON_CLIPBOARD_LIBRARY
    CHECK(wine_aros_sent_destroy(&server_sent));
    CHECK(!server_sent.client && !server_sent.threads && !server_sent.sending && !server_sent.receiving);
    CHECK(wine_aros_queues_sent(&server_queues,&server_sent,NULL));
    bug("[WCONSENT] threads=0 sending=0 receiving=0 PASS\n");
#endif
    CHECK(wine_aros_queues_destroy(&server_queues));
    CHECK(!server_queues.head && !server_queues.live && !server_queues.active && !server_queues.messages && !server_queues.message_bytes && !server_queues.hardware_messages && !server_queues.timers);
    bug("[WCONQUEUE] live=0 active=0 PASS\n");
    bug("[WCONTIMER] live=0 PASS\n");
    bug("[WCONMSG] pending=0 bytes=0 PASS\n");
#ifdef WCON_CLIPBOARD_LIBRARY
#ifdef WCON_CLIPBOARD_DEVICE
    clipboard_service_held();CHECK(!clipboard_held && !clipboard_held_count);
    clipboard_refresh_wanted=0;clipboard_refresh_done=0;
    if(clipboard_job && clipboard_operation==PCW_IMPORT)
        CHECK(!pc_worker_cancel(clipboard_worker,clipboard_job));
    uint64_t clipboard_deadline=wait_clock(NULL)+UINT64_C(5000000);
    while(clipboard_pending || clipboard_job) {
        CHECK(clipboard_poll() && wait_clock(NULL)<clipboard_deadline);KrnSwitch();
    }
    CHECK(!pc_worker_stop(clipboard_worker));
    struct pc_worker_result clipboard_state;
    do {
        CHECK(!pc_worker_poll(clipboard_worker,&clipboard_state) && wait_clock(NULL)<clipboard_deadline);
        if(clipboard_state.state!=PCW_STOPPED)KrnSwitch();
    } while(clipboard_state.state!=PCW_STOPPED);
    CHECK(!clipboard_state.ports && !clipboard_state.requests && !clipboard_state.devices && !clipboard_state.native_request);
    CHECK(!pc_worker_join(clipboard_worker));clipboard_worker=NULL;
    bug("[WGUICLIPWORKER] exports=%llu native_version=%ld queued=0 active=0 joined=1 ports=0 requests=0 devices=0 imports=%llu held=0\n",
        (unsigned long long)clipboard_exports,(long)clipboard_native_version,(unsigned long long)clipboard_imports);
#endif
#endif
    CHECK(wine_aros_desktops_destroy(&server_desktops));
    CHECK(!server_desktops.head && !server_desktops.live && !server_desktops.bindings && !server_desktops.binding_count && !server_desktops.default_handle);
#ifndef WGUI_LIFECYCLE
    /* Retain the fixture criterion, but finish resource teardown first. */
    provider_profile_ok=server_atoms.live==23;
#endif
    if(provider_profile_ok)bug("[WCONPROP] global_atoms=%lu PASS\n",(unsigned long)server_atoms.live);
    else bug("[WCONPROP] global_atoms=%lu profile_mismatch=1\n",(unsigned long)server_atoms.live);
    bug("[WCONDESKTOP] live=0 bindings=0 default=0 PASS\n");
    CHECK(wine_aros_user_clients_destroy(&server_users));
    CHECK(!server_users.clients && !server_desktops.root_count && !server_users.live);
    CHECK(wine_aros_users_destroy(&server_users));
    CHECK(!server_users.entries && !server_users.count);
    bug("[WCONUSER] live=0 roots=0 PASS\n");
#ifdef WCON_CLIPBOARD_LIBRARY
    CHECK(!wine_aros_clipboard_destroy(&server_clipboard) && !server_clipboard.client && !clipboard_attached);
    CloseLibrary(clipboard_library);clipboard_library=NULL;
    bug("[WGUICLIPBOARD] attached=0 library=0 PASS\n");
#endif
    CHECK(wine_aros_winstations_destroy(&server_winstations));
    CHECK(!server_winstations.live && !server_winstations.head && !server_winstations.current);
    bug("[WCONWINSTA] live=0 current=0 PASS\n");
    CHECK(!shared_objects.poisoned);
#if defined(WCON_ARM64EC) && !defined(WCON_VENUS)
    /* The pinned x64 graph imports kernel32/kernelbase/ntdll only. No user32
     * class cache is created by this console; require its exact absence. A
     * Venus x64 program loads user32 through dxgi, like the ARM64 one. */
    CHECK(!server_classes.live && !server_classes.classes && !shared_objects.live);
#elif WCON_CONSOLE_CLASSES==1
    CHECK(shared_objects.next_id>=6);
#elif WCON_CONSOLE_CLASSES==0
    CHECK(!server_classes.live && !server_classes.classes && !shared_objects.live);
#else
    /* Custom console APIs may initialize only part of user32. Their own
     * assertions qualify behavior; normal teardown must still drain all
     * classes and shared objects below. No full GUI-cache claim is made. */
    bug("[WCONCLASS] custom-cache classes=%u slots=%u next=%lu observed\n",
        server_classes.live,shared_objects.live,(unsigned long)shared_objects.next_id);
#endif
    /* Builtin user32 classes are process-owned caches. Window users have
     * drained; destroy their owner before requiring the zero-resource state. */
    CHECK(wine_aros_classes_destroy(&server_classes));
    CHECK(!server_classes.live && !server_classes.classes && !shared_objects.live);
#ifndef WGUI_LIFECYCLE
    bug("[WCONATOMS] user_live=%u\n",(unsigned)server_atoms.user_live);
    for(uint32_t atom=0xc001;atom<=0xffff;++atom) {
        unsigned char name[510];unsigned bytes=0;uint32_t count=0;char text[64];unsigned n=0;
        if(wine_aros_user_atom_info(&server_atoms,atom,name,&bytes,&count))continue;
        for(unsigned i=0;i+1<bytes && n<sizeof(text)-1;i+=2)text[n++]=name[i+1]?'?':(char)name[i];
        text[n]=0;bug("[WCONATOMS] atom=%lx count=%lu name=%s\n",(unsigned long)atom,(unsigned long)count,text);
        /* Registered window messages (imm32's MSIME set) live until process exit by design;
         * a retained reference is the leak. */
        CHECK(count==1);
    }
    CHECK(server_atoms.user_live>=28);
#endif
    CHECK(wine_aros_shared_destroy(&shared_objects));
    CHECK(!shared_objects.slots && !shared_objects.live && !shared_objects.write);
    bug("[WCONSHARED] live=0 slots=0 PASS\n");
    bug("[WCONCLASS] live=0 poisoned=0 PASS\n");
#endif
    wine_aros_semaphores_destroy(&semaphores);
    CHECK(wine_aros_mutants_destroy(&mutants));
    CHECK(!mutants.head && !mutants.live && !mutants.name_bytes);
    bug("[WCONMUTANT] live=0 names=0 PASS\n");
    CHECK(!atom_queries.count && !atom_queries.head);
    wine_aros_atom_queries_destroy(&atom_queries);
    bug("[WCONATOM] pending=0 PASS\n");
    wine_aros_atoms_destroy(&server_atoms);CHECK(!server_atoms.entries && !server_atoms.user_entries && !server_atoms.lower && !server_atoms.live && !server_atoms.user_live);
#endif
#endif
    CHECK(!deferred_head && !tls.exclusive && wine_aros_tls_destroy(&tls));
    CHECK(!tls.head && !tls.failed_release);
    bug("[WCONTLS] clears=%lu pending=0 deferred=0 PASS\n",(unsigned long)tls.completed);
    struct AROSRestrictedWork orphan;CHECK(!api->take(&orphan));
    CHECK(wine_aros_thread_finish(&threads,main_object,(uint32_t)result.status));
    wine_aros_waits_destroy(&waits);CHECK(!waits.count && !waits.head);
    CHECK(wine_aros_threads_destroy(&threads));
    wine_aros_names_destroy(&names);CHECK(!names.pending && !names.count);
#ifdef WCON_UNIX_HELPERS
    wine_aros_unix_destroy(&unix_services);
#endif
    CHECK(wine_aros_views_destroy(&views));
#ifdef WCON_UNIX_HELPERS
    CHECK(!unix_images);pom_certs_destroy(&public_roots);
#ifdef WCON_NET_BSP
    if(SocketBase){CloseLibrary(SocketBase);SocketBase=NULL;}
    bug("[WCONNET] sockets=0 provider_closed=1 PASS\n");
#endif
    bug("[WCONCERT] transfers=0 modules=0 roots=0 PASS\n");
#endif
    wine_aros_sections_destroy(&sections);CHECK(!anonymous_shared_live);
    CHECK(!files.reads && !files.read_count && !files.directories && !files.directory_count);wine_aros_files_destroy(&files);CHECK(!stdout_binding.leases);
#ifdef WCON_VENUS
    CHECK(!stderr_leases);
#endif
CHECK(!registry.queries && !registry.query_count);wine_aros_registry_destroy(&registry);
    CHECK(!registry.nodes && !registry.queries && !registry.query_count && !registry.value_bytes);
    bug("[WCONREG] pending=0 bytes=0 PASS\n");
#if WCON_RESTRICTED_API>=33
    alerts_close();
#endif
    wine_aros_events_destroy(&events);
#ifdef WCON_NAMED_EVENTS
    CHECK(!events.named && !events.named_live && !events.name_bytes);
    bug("[WCONNAMED] events=0 names_bytes=0 PASS\n");
#endif
    wine_aros_namespace_destroy(&object_namespace);
#ifdef WCON_SHARED_SESSION
    CHECK(!shared_session_backing && shared_session_closed==1);
    bug("[WCONSESSION] backing=%u closed=1 PASS\n",WINE_AROS_SESSION_INITIAL_SIZE);
#endif
    wine_aros_handles_destroy(&handles);CHECK(!handles.objects);
    CHECK(kuser_backing && kuser.initialized && !kuser.failed && kuser.updates);
    CHECK(wine_aros_vm_forget_image(&vm,WINE_AROS_KUSER_BASE));
    CHECK(api->release_memory(domain,WINE_AROS_KUSER_BASE));CHECK(api->close_shared(kuser_backing));kuser_backing=0;
    bug("[WCONKUSER] updates=%lu readonly=1 closed=1 PASS\n",(unsigned long)kuser.updates);
#ifdef WCON_ARM64EC
    CHECK(!ec_views && ec_bitmap_backing);
    CHECK(wine_aros_vm_forget_image(&vm,EC_BITMAP_BASE));
    CHECK(api->release_memory(domain,EC_BITMAP_BASE));CHECK(api->close_shared(ec_bitmap_backing));ec_bitmap_backing=0;
    free(ec_bitmap_data);ec_bitmap_data=NULL;
#endif
#ifdef WCON_VENUS
    venus_shutdown();
#endif
    CHECK(wine_aros_vm_destroy(&vm));CHECK(api->close_domain(domain)==1);
    for(unsigned i=0;i<region_count;++i) free(regions[i].bytes);
#ifndef WCON_PAIR_PROCESS
    struct AROSRestrictedLifetime life;api->lifetime(&life);
    CHECK(!life.live && !life.pending && !life.pages && !life.domains && !life.shared_objects &&
          !life.metadata_pages && !life.table_pages && !life.waits && !life.timed_waits && !life.suspended_threads);
#endif
    CloseLibrary((struct Library *)UtilityBase);UtilityBase=NULL;
    CHECK(execution_ok && provider_profile_ok);
#ifdef WGUI_LIFECYCLE
    bug("[WGUIPROCESS] PASS windows_arm64=1 gui=1 threads_joined=0 exit=0 stdout_bytes=%lu pending=0 retained_pages=0\n",(unsigned long)(sizeof(WGUI_LIFECYCLE_OUTPUT)-1));
#else
#ifdef WCON_ARM64EC
    bug("[WXLTPROCESS] PASS windows_x64=1 threads_joined=%u exit=0 stdout_bytes=%u pending=0 retained_pages=0\n",(unsigned)WCON_CONSOLE_THREADS,(unsigned)WCON_CONSOLE_BYTES);
#elif defined(WCON_WOW64)
    bug("[WCONPROCESS] PASS windows_x86=1 threads_joined=%u exit=0 stdout_bytes=%u pending=0 retained_pages=0\n",(unsigned)WCON_CONSOLE_THREADS,(unsigned)WCON_CONSOLE_BYTES);
#else
    bug("[WCONPROCESS] PASS windows_arm64=1 threads_joined=%u exit=0 stdout_bytes=%u pending=0 retained_pages=0\n",(unsigned)WCON_CONSOLE_THREADS,(unsigned)WCON_CONSOLE_BYTES);
#endif
#endif
    return 0;
}

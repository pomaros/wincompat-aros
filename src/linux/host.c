/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * LinuxHost: runs unmodified aarch64 Linux/musl programs (Wine's unix side,
 * wineserver) inside AROS restricted domains. This file owns processes,
 * threads, the service loop and the system-call table. */
#include <sys/stat.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/kernel.h>
#include <proto/task.h>
#include <aros/debug.h>
#include <aros/apple/startup.h>
#include <aros/apple/jit.h>
#include <pthread.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "host.h"
#include "hostio.h"

APTR KernelBase, TaskResBase;
/* The service loop keeps large buffers on its stack; Run gives 4 KiB by default. */
int __stack = 4 * 1024 * 1024;
static void *all_cpus;

/* Programs launched by the WineDev agent inherit its CPU 0 pinning; the
 * controller and every guest thread must be free to use all CPUs. */
static int use_all_cpus;
static void unpin(void)
{
    /* SMP stays opt-in (--smp): the kernel loses interrupt signals and task
     * contexts across CPUs under this load; CPU 0 is reliable meanwhile. */
    if (all_cpus && use_all_cpus) SetTaskAffinity(NULL, all_cpus);
}
const struct AROSRestrictedAPI *api;
static intptr_t kernel_jit_mode;

int host_denies_protection(int prot)
{
    /* Older kernels do not report a JIT mode. On those kernels the memory
     * service remains authoritative for the protections it implements. */
    return (prot & 6) == 6 && kernel_jit_mode == AROS_APPLE_JIT_NONE;
}

/* Elapsed API boundaries include scheduling, not only kernel CPU time. */
static uint64_t profile_now(void);
enum { API_TAKE, API_COMPLETE, API_WAKE, API_COUNT };
static uint64_t prof_api_us[API_COUNT], prof_api_n[API_COUNT];
static void profile_api(unsigned operation, uint64_t start)
{
    if (start) {
        prof_api_us[operation] += now_us() - start;
        ++prof_api_n[operation];
    }
}
/* Below the call number: the kind of file a read or write worked on, the
 * copies to and from the guest, the kind of mapping, and the slowest call. */
enum { PD_COPY_IN, PD_COPY_OUT, PD_MAP_ANON, PD_MAP_MEMFILE, PD_MAP_SHARED, PD_MAP_PRIVATE, PD_COUNT };
static const char *const prof_detail_name[PD_COUNT] = {"copy-in", "copy-out", "map-anon", "map-memfile", "map-shared", "map-private"};
static const char *const prof_type_name[] = {"disk", "dir", "mem", "pipe", "sock", "epoll", "eventfd", "null", "zero", "random",
    "console", "procdir", "display", "inet", "netlink", "ntsync", "ntobj"};
enum { PROF_TYPES = sizeof(prof_type_name) / sizeof(prof_type_name[0]) };
static uint64_t prof_detail_us[PD_COUNT], prof_detail_n[PD_COUNT];
static uint64_t prof_rw_us[2][PROF_TYPES], prof_rw_n[2][PROF_TYPES];
static struct { uint64_t us; long nr; int pid; char what[96]; } prof_slowest;
/* Exact totals for the first 16 distinct (process, directory) pairs in an
 * interval. Overflow is explicit; this is evidence, not a directory cache. */
static struct { uint64_t us, calls; int pid; char path[MAX_PATH]; } prof_dirs[16];
static uint64_t prof_dirs_other_us, prof_dirs_other_calls;
static void profile_directory(int pid, const char *path, uint64_t us)
{
    for (unsigned i = 0; i < 16; ++i) {
        if (prof_dirs[i].calls && (prof_dirs[i].pid != pid || strcmp(prof_dirs[i].path, path))) continue;
        if (!prof_dirs[i].calls) {
            prof_dirs[i].pid = pid;
            snprintf(prof_dirs[i].path, sizeof(prof_dirs[i].path), "%s", path);
        }
        ++prof_dirs[i].calls; prof_dirs[i].us += us;
        return;
    }
    ++prof_dirs_other_calls; prof_dirs_other_us += us;
}
static void profile_detail(unsigned kind, uint64_t start)
{
    if (start) { prof_detail_us[kind] += now_us() - start; ++prof_detail_n[kind]; }
}
static void profile_slow(uint64_t us, long nr, int pid, const char *what)
{
    if (us <= prof_slowest.us) return;
    prof_slowest.us = us; prof_slowest.nr = nr; prof_slowest.pid = pid;
    snprintf(prof_slowest.what, sizeof(prof_slowest.what), "%s", what ? what : "");
}
static int profile_take_domain(uint64_t domain, struct AROSRestrictedWork *work)
{
    uint64_t start = profile_now();
    int result = api->take_domain(domain, work);
    profile_api(API_TAKE, start);
    return result;
}
static int profile_complete(const struct AROSRestrictedWork *work)
{
    uint64_t start = profile_now();
    int result = api->complete(work);
    profile_api(API_COMPLETE, start);
    return result;
}
static int profile_wake(uint64_t domain, uint64_t channel)
{
    uint64_t start = profile_now();
    int result = api->wake_thread(domain, channel);
    profile_api(API_WAKE, start);
    return result;
}
struct proc *procs;
/* For reports: the descriptors that hold f, as " pid:fd". */
void file_holders_text(struct file *f, char *out, size_t size)
{
    size_t n = 0;
    out[0] = 0;
    for (struct proc *p = procs; p; p = p->next)
        for (unsigned i = 0; i < p->fd_capacity; ++i)
            if (p->fds[i].f == f && n + 16 < size) n += (size_t)snprintf(out + n, size - n, " %d:%u", p->pid, i);
}
struct thread *all_threads;
volatile uint64_t world_changes;
extern const unsigned char LinuxStub[], LinuxStubEnd[];
extern const unsigned char LinuxServedStub[], LinuxServedStubEnd[];

/* ---- served mode -------------------------------------------------------------------
 * API 38: a Linux thread's call is handled by its own native task, on the CPU
 * the thread runs on, instead of being queued for the service loop. Every
 * handler runs under one lock, so the code below this point still sees one
 * thread at a time; what goes away is the queue, the poll of every address
 * space, the completion and wake calls, and the cross-CPU round trip for
 * each call. A call that cannot finish stays on the pending list, as before,
 * and its thread sleeps; whoever changes the world runs the retry scan and
 * hands the sleeper its answer. The main thread keeps the clockwork going:
 * display, sockets, deadlines, reaping, the report. */
static int served_mode;
static pthread_mutex_t controller_gate = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t worker_turn = PTHREAD_COND_INITIALIZER;
static struct Task *served_worker;  /* sampled by the independent watchdog */
uint64_t host_handler_wait_us;
static struct thread *serving;      /* the thread whose handler holds the lock */
/* The first task runs what has a clock: deadlines, the display, the sockets.
 * Handlers take the lock one after another without a pause, and a task that
 * merely competes with them can wait a long time for it; so while the first
 * task asks, the handlers stand back. */
static int first_task_waits;
/* A handler holds the lock for microseconds, and dozens of threads want it.
 * Handing it over by sleeping and waking put every call behind one wake-up
 * (some 40 us) and capped the whole session near 20000 calls a second, with
 * the lock free most of the time. The lock is therefore one atomic word,
 * taken without a call when it is free: 0 free, 1 held, 2 held with
 * sleepers. A waiter on a multi-CPU machine watches the word for a short
 * while before it sleeps; the watch makes no call, so eight CPUs can spin
 * on it without entering the kernel. Sleepers use the gate and its
 * condition, and the holder wakes one only when the word says there is one.
 * --lock-spin-us N sets the watch; 0 goes straight to sleep. */
static unsigned big_lock_spin_us = 200;
static int controller_word;
uint64_t big_lock_spun, big_lock_slept;
extern unsigned host_ncpu;
static int big_lock_try(void)
{
    int expected = 0;
    return !__atomic_load_n(&first_task_waits, __ATOMIC_RELAXED) &&
        __atomic_compare_exchange_n(&controller_word, &expected, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}
static void big_lock(void)
{
    if (big_lock_try()) return;
    if (host_ncpu > 1 && big_lock_spin_us) {
        uint64_t deadline = 0;
        for (unsigned turn = 1;; ++turn) {
            if (!__atomic_load_n(&controller_word, __ATOMIC_RELAXED) && big_lock_try()) { ++big_lock_spun; return; }
            if ((turn & 255) == 0) {
                uint64_t now = now_us();
                if (!deadline) deadline = now + big_lock_spin_us;
                else if (now >= deadline) break;
            }
            __asm__ volatile("yield");
        }
    }
    pthread_mutex_lock(&controller_gate);
    for (;;) {
        /* Mark sleepers before sleeping: the holder then takes the gate to wake one. */
        if (!first_task_waits && __atomic_exchange_n(&controller_word, 2, __ATOMIC_ACQUIRE) == 0) break;
        pthread_cond_wait(&worker_turn, &controller_gate);
    }
    pthread_mutex_unlock(&controller_gate);
    ++big_lock_slept;
}
static void big_unlock(void)
{
    __atomic_store_n(&served_worker, NULL, __ATOMIC_RELAXED);
    if (__atomic_exchange_n(&controller_word, 0, __ATOMIC_RELEASE) == 2) {
        pthread_mutex_lock(&controller_gate);
        pthread_cond_signal(&worker_turn);
        pthread_mutex_unlock(&controller_gate);
    }
}
void host_lock(void) { big_lock(); }
/* A handler steps out of the lock for a native call that needs none of the
 * controller's state, and back in. The thread it serves stays the one being
 * served: other handlers set and clear `serving` meanwhile. */
void *host_io_leave(void)
{
    struct thread *me = serving;
    if (!served_mode || !me) return NULL;
    serving = NULL;
    big_unlock();
    return me;
}
void host_io_enter(void *token)
{
    if (!token) return;
    big_lock();
    serving = token;
    __atomic_store_n(&served_worker, serving->worker_task, __ATOMIC_RELEASE);
}
void host_unlock(void) { big_unlock(); }

/* Jobs for the first task (hostio.h, net.c): the caller holds the lock and
 * waits, so there is one job at a time and the job sees the state it would
 * have seen in the service loop. The first task takes them while it sleeps
 * between two rounds of its clockwork and while it waits for the lock. */
unsigned host_fs_generation;
int host_native_io, host_no_ntsync;
static long epoll_cap_ms;
static struct Task *first_task;
static void (*host_job)(void *);
static void *host_job_argument;
static int host_job_state;          /* 0 none, 1 posted, 2 done */
static pthread_mutex_t host_job_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t host_job_posted = PTHREAD_COND_INITIALIZER, host_job_finished = PTHREAD_COND_INITIALIZER;
void host_run(void (*job)(void *), void *argument)
{
    if (!served_mode || !first_task || FindTask(NULL) == first_task) { job(argument); return; }
    pthread_mutex_lock(&host_job_lock);
    host_job = job; host_job_argument = argument; host_job_state = 1;
    pthread_cond_signal(&host_job_posted);
    while (host_job_state != 2) pthread_cond_wait(&host_job_finished, &host_job_lock);
    host_job_state = 0;
    pthread_mutex_unlock(&host_job_lock);
}
/* First task only. Runs a posted job; sleeps up to wait_us for one when there is none. */
static void host_jobs(unsigned wait_us)
{
    pthread_mutex_lock(&host_job_lock);
    if (host_job_state != 1 && wait_us) {
        struct timespec t = {0, (long)wait_us * 1000};
        pthread_cond_timedwait_relative_np(&host_job_posted, &host_job_lock, &t);
    }
    if (host_job_state == 1) {
        host_job(host_job_argument);
        host_job_state = 2;
        pthread_cond_signal(&host_job_finished);
    }
    pthread_mutex_unlock(&host_job_lock);
}
/* The first task's way to the lock: a handler that holds it may be waiting for this task. */
static void big_lock_first(void)
{
    __atomic_store_n(&first_task_waits, 1, __ATOMIC_RELEASE);
    for (;;) {
        int expected = 0;
        if (__atomic_compare_exchange_n(&controller_word, &expected, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) break;
        /* A worker can own the controller while waiting for native I/O
         * or a job on this task. Sleep until a job arrives or the next
         * clock tick so lower-priority native I/O providers can run. */
        host_jobs(1000);
    }
    __atomic_store_n(&first_task_waits, 0, __ATOMIC_RELEASE);
    /* Handlers that stood back while this task asked sleep on the gate. */
    pthread_mutex_lock(&controller_gate);
    __atomic_store_n(&controller_word, 2, __ATOMIC_RELAXED);
    pthread_mutex_unlock(&controller_gate);
}
static int complete_work(struct thread *t, const struct AROSRestrictedWork *work);
static struct thread *thread_by_channel(uint64_t channel);

#define EXIT_THREAD 0x7e7e
#define KSTACK 16384
#define FSTACK 65536

const char *volatile host_doing = "start";
volatile uint64_t host_doing_arg;
static volatile uint64_t loop_count;
static int watchdog_stop;
/* The main Process, for the watchdog's stack dumps. */
static struct Task *main_task;
#include <aros/aarch64/cpucontext.h>
#include <proto/debug.h>
#include <libraries/debug.h>
struct Library *DebugBase;
/* "module:symbol+offset" for an address, through debug.library. */
static void where(uint64_t a, char *out, size_t cap)
{
    char *mod = NULL, *sym = NULL; void *start = NULL;
    if (DebugBase && DecodeLocation((APTR)(uintptr_t)a, DL_ModuleName, (IPTR)&mod, DL_SymbolName, (IPTR)&sym,
                                    DL_SymbolStart, (IPTR)&start, TAG_DONE))
        snprintf(out, cap, "%s:%s+%llx", mod ? mod : "?", sym ? sym : "?", (unsigned long long)(a - (uint64_t)(uintptr_t)start));
    else snprintf(out, cap, "%llx", (unsigned long long)a);
}
/* Diagnostic: file mappings per address space, newest first on lookup, so a
 * blocked call's return addresses can be named as file+offset. */
struct maplog { struct mm *mm; uint64_t start, len, off; char name[40]; };
static struct maplog maplogs[4096];
static unsigned maplog_next;
void maplog_add(struct mm *mm, uint64_t start, uint64_t len, uint64_t off, const char *path)
{
    struct maplog *m = &maplogs[maplog_next++ % 4096];
    const char *b = strrchr(path, '/');
    m->mm = mm; m->start = start; m->len = len; m->off = off;
    snprintf(m->name, sizeof(m->name), "%s", b ? b + 1 : path);
}
static void maplog_name(struct mm *mm, uint64_t a, char *out, size_t cap)
{
    for (unsigned i = 0; i < 4096; ++i) {
        struct maplog *m = &maplogs[(maplog_next - 1 - i) % 4096];
        if (m->mm == mm && a >= m->start && a < m->start + m->len) {
            snprintf(out, cap, "%s+%llx", m->name, (unsigned long long)(a - m->start + m->off));
            return;
        }
    }
    snprintf(out, cap, "%llx", (unsigned long long)a);
}
/* The caller frame (w[14]) and return address (w[15]) musl sends with each
 * request; walk the frame-pointer chain in the caller's memory. */
static void log_call_stack(struct call *c)
{
    if (!c->p || !c->p->mm || !c->w[15]) return;
    char line[1024], w[96];
    int o = snprintf(line, sizeof(line), "[LX]     stack pid %d tid %d:", c->p->pid, c->t ? c->t->tid : 0);
    maplog_name(c->p->mm, c->w[15], w, sizeof(w));
    o += snprintf(line + o, sizeof(line) - o, " %s", w);
    uint64_t fp = c->w[14];
    for (int i = 0; i < 24 && fp && !(fp & 7) && o < (int)sizeof(line) - 100; ++i) {
        uint64_t pair[2];
        if (!mm_read(c->p->mm, fp, pair, 16)) break;
        if (!pair[1]) break;
        maplog_name(c->p->mm, pair[1], w, sizeof(w));
        o += snprintf(line + o, sizeof(line) - o, " %s", w);
        if (pair[0] <= fp) break;
        fp = pair[0];
    }
    LOG("%s\n", line);
}
/* Print where the stuck main Process waits: its saved context and the
 * frame-pointer chain of its stack (return addresses to symbolize). */
static void dump_task_stack(struct Task *t, const char *role)
{
    if (!t || !(t->tc_Flags & TF_ETASK) || !t->tc_UnionETask.tc_ETask) return;
    struct ExceptionContext *ctx = t->tc_UnionETask.tc_ETask->et_RegFrame;
    if (!ctx) return;
    char line[512];
    if (!DebugBase) DebugBase = OpenLibrary((CONST_STRPTR)"debug.library", 0);
    char w1[128];
    where(ctx->pc, w1, sizeof(w1));
    bug("[LXWD] %s state %u sigwait %08lx sigrecvd %08lx pc %s\n", role, (unsigned)t->tc_State, (unsigned long)t->tc_SigWait,
        (unsigned long)t->tc_SigRecvd, w1);
    /* A running task can change its stack while it is being observed. */
    if (t != main_task && t->tc_State != TS_WAIT) return;
    where(ctx->lr, w1, sizeof(w1));
    bug("[LXWD]   lr %s\n", w1);
    bug("[LXWD]   x0 %llx x1 %llx x2 %llx x3 %llx x8 %llx x16 %llx x17 %llx sp %llx\n", (unsigned long long)ctx->x[0],
        (unsigned long long)ctx->x[1], (unsigned long long)ctx->x[2], (unsigned long long)ctx->x[3], (unsigned long long)ctx->x[8],
        (unsigned long long)ctx->x[16], (unsigned long long)ctx->x[17], (unsigned long long)ctx->sp);
    int o = snprintf(line, sizeof(line), "[LXWD] frames");
    uint64_t fp = ctx->fp, lo = (uint64_t)(uintptr_t)t->tc_SPLower, hi = (uint64_t)(uintptr_t)t->tc_SPUpper;
    for (int i = 0; i < 16 && fp >= lo && fp + 16 <= hi && !(fp & 7) && o < (int)sizeof(line) - 24; ++i) {
        uint64_t next = ((uint64_t *)(uintptr_t)fp)[0], ret = ((uint64_t *)(uintptr_t)fp)[1];
        char w[128]; where(ret, w, sizeof(w));
        bug("[LXWD]   frame %s\n", w);
        o += snprintf(line + o, sizeof(line) - o, " %llx", (unsigned long long)ret);
        if (next <= fp) break;
        fp = next;
    }
    bug("%s\n", line);
}

static void *watchdog(void *unused)
{
    (void)unused;
    uint64_t last = 0; int still = 0;
    while (!__atomic_load_n(&watchdog_stop, __ATOMIC_ACQUIRE)) {
        usleep(1000000);
        if (__atomic_load_n(&watchdog_stop, __ATOMIC_ACQUIRE)) break;
        if (loop_count == last) {
            if (++still == 5) {
                bug("[LXWD] service loop stuck in %s (%llx)\n", host_doing, (unsigned long long)host_doing_arg);
                dump_task_stack(main_task, "main");
                struct Task *owner = __atomic_load_n(&served_worker, __ATOMIC_ACQUIRE);
                if (owner) dump_task_stack(owner, "served worker");
            } else if (still > 5 && !(still % 30)) {
                bug("[LXWD] still stuck in %s (%llx)\n", host_doing, (unsigned long long)host_doing_arg);
            }
        }
        else { still = 0; last = loop_count; }
    }
    return NULL;
}

char host_reserve_env[64];
uint64_t host_hwcap = 0x1ff, host_hwcap2, host_idregs[40];
unsigned host_ncpu = 1;

/* What the kernel recorded at EL1 stands for every CPU. */
static void read_cpu_identity(void)
{
    host_ncpu = KrnGetCPUCount();
    if (!host_ncpu) host_ncpu = 1;
    intptr_t v = KrnGetSystemAttr(KATTR_HWCap);
    if (v && v != -1) host_hwcap = (uint64_t)v;
    v = KrnGetSystemAttr(KATTR_HWCap2);
    if (v != -1) host_hwcap2 = (uint64_t)v;
    const struct AROSAppleCPUIDRegisters *r = (const void *)KrnGetSystemAttr(AROS_APPLE_KATTR_CPU_ID_REGISTERS);
    if (!r || (intptr_t)r == -1 || !r->midr) { LOG("[LX] no CPU identification registers\n"); return; }
    const uint64_t t[][2] = {
        {0x4000, r->midr}, {0x4020, r->pfr0}, {0x4021, r->pfr1}, {0x4024, r->zfr0},
        {0x4030, r->isar0}, {0x4031, r->isar1}, {0x4032, r->isar2},
        {0x4038, r->mmfr0}, {0x4039, r->mmfr1}, {0x403a, r->mmfr2}, {0x5801, r->ctr}};
    size_t n = 0;
    for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); ++i) { host_idregs[n++] = t[i][0]; host_idregs[n++] = t[i][1]; }
    host_idregs[n] = 0;
    host_hwcap |= 1UL << 11; /* HWCAP_CPUID: the kernel emulates EL0 reads of the ID registers */
    LOG("[LX] cpu midr %llx isar0 %llx hwcap %llx hwcap2 %llx, %u CPUs\n", (unsigned long long)r->midr,
        (unsigned long long)r->isar0, (unsigned long long)host_hwcap, (unsigned long long)host_hwcap2, host_ncpu);
}

/* The kernel refuses domain memory over its own boot allocation, which can
 * sit just above 4 GiB where Wine allocates bottom-up. Find that range. */
uint64_t host_refused_lo, host_refused_hi, reserve_failures;
/* The kernel's own range starts at 4 GiB and is contiguous: find its end by
 * bisection on 64 KiB granules (each refused probe costs a CPU rendezvous). */
static void probe_reserved(uint64_t domain)
{
    const uint64_t G = 0x10000;
    uint64_t lo = 0x100000000ULL, hi = 0x200000000ULL; /* lo refused?, hi admitted */
    if (api->reserve_memory(domain, lo, G)) { api->release_memory(domain, lo); return; }
    while (hi - lo > G) {
        uint64_t mid = lo + (((hi - lo) / G) / 2) * G;
        if (api->reserve_memory(domain, mid, G)) { api->release_memory(domain, mid); hi = mid; }
        else lo = mid;
    }
    host_refused_lo = 0x100000000ULL; host_refused_hi = hi;
    snprintf(host_reserve_env, sizeof(host_reserve_env), "WINEPRELOADRESERVE=100000000-%llx", (unsigned long long)hi);
}

static int next_pid = 100;
static uint64_t next_seed = 1;
static uint64_t epoch_us;
static uint64_t clock_counter_frequency;
static int clock_counter_enabled = 1;
#define CLOCK_COUNTER_REPLY UINT64_C(0x41524f53434c4b31)
static int trace_syscalls, trace_from_pid, trace_pid, trace_net;
static unsigned trace_file_changes;
static const char *trace_exe; /* --trace-exe: trace the processes whose command line contains it */
static const char *trace_exe2; /* --trace-exe2: a second command line to trace, such as the wineserver */
static unsigned trace_exe_left = 3000000;
static uint64_t probe_addr;

/* ---- utilities -------------------------------------------------------------------- */
void yield_cpu(void) { KrnSwitch(); }
/* Monotonic microseconds from the CPU's counter. The C library's clock goes
 * through timer.device, which from any CPU but the first interrupts the first
 * one; the controller reads the time several times per call. */
uint64_t now_us(void)
{
    static uint64_t frequency;
    uint64_t ticks;
    if (!frequency) __asm__ volatile("mrs %0,cntfrq_el0" : "=r"(frequency));
    __asm__ volatile("isb; mrs %0,cntvct_el0" : "=r"(ticks) :: "memory");
    return ticks / frequency * 1000000ULL + ticks % frequency * 1000000ULL / frequency;
}
static uint64_t clock_counter(void)
{
    uint64_t ticks;
    __asm__ volatile("isb; mrs %0,cntvct_el0" : "=r"(ticks) :: "memory");
    return ticks;
}
/* The kernel debug console stalls when both CPUs write to it, so the
 * controller logs to files on WORK. The FAT handler treats an open file as
 * in use, so text is buffered and appended by open/write/close about once a
 * second; the agent can read the files between appends. */
struct logbuf { const char *path; char *data; size_t len, cap; };
static struct logbuf host_log = {"VMWORK0:lx-host.log"}, console_file;
static int log_serial = 0, file_faults, file_output;
/* --arguments FILE: more arguments for the program, one per line, appended
 * to those on the command line. A Shell line holds about 500 characters,
 * and a browser's switches alone can pass that. */
static const char *arguments_file;
static uint64_t log_flushed_at;
static void log_append(struct logbuf *b, const char *s, size_t n)
{
    if (!b->path) return;
    if (b->len + n > b->cap) {
        size_t cap = (b->len + n) * 2 + 4096;
        char *d = realloc(b->data, cap);
        if (!d) return;
        b->data = d; b->cap = cap;
    }
    memcpy(b->data + b->len, s, n);
    b->len += n;
}
static void log_flush_one(struct logbuf *b)
{
    if (!b->path || !b->len) return;
    BPTR f = Open((CONST_STRPTR)b->path, MODE_READWRITE);
    if (!f) return;
    Seek(f, 0, OFFSET_END);
    Write(f, b->data, (LONG)b->len);
    Close(f);
    b->len = 0;
}
static void log_flush(int force)
{
    uint64_t t = now_us();
    if (!force && t - log_flushed_at < 1000000) return;
    log_flushed_at = t;
    log_flush_one(&host_log);
    log_flush_one(&console_file);
}
void logf_(const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(buf) - 1) n = sizeof(buf) - 1;
    log_append(&host_log, buf, (size_t)n);
    /* The serial console is the observation channel that needs neither the
     * filesystem nor the guest agent: mirror the lines a host monitor acts on. */
    static const char *const mirrored[] = {"[LX] rate", "[LX] done", "[LX] run ", "[LX] cpu", "[LXOUT]", "[LX] pid ",
                                           "[LX] exec", "[LXWD]", "[LX] display", "[LX] rename", NULL};
    int mirror = log_serial || (strstr(buf, " exits status") != NULL);
    for (int i = 0; !mirror && mirrored[i]; ++i) mirror = !strncmp(buf, mirrored[i], strlen(mirrored[i]));
    if (file_faults && !strncmp(buf, "[LX] pid ", 9) &&
        (strstr(buf, " fault at ") || strstr(buf, " exception esr "))) mirror = 0;
    /* A traced program writes megabytes; its output is already in --log. */
    if (file_output && !strncmp(buf, "[LXOUT]", 7)) mirror = 0;
    if (mirror) bug("%s", buf);
}
static char console_line[512];
static size_t console_len;
void console_write(const void *data, size_t n)
{
    const char *s = data;
    log_append(&console_file, s, n);
    for (size_t i = 0; i < n; ++i) {
        if (s[i] == '\n' || console_len == sizeof(console_line) - 2) {
            console_line[console_len] = 0;
            LOG("[LXOUT] %s\n", console_line);
            console_len = 0;
            if (s[i] == '\n') continue;
        }
        console_line[console_len++] = s[i];
    }
}

struct file *file_new(enum ftype t)
{
    struct file *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    f->refs = 1;
    f->type = t;
    f->native = -1;
    return f;
}
struct file *file_get(struct file *f) { if (f) ++f->refs; return f; }
void file_put(struct file *f)
{
    if (!f || --f->refs > 0) return;
    epoll_forget_file(f);
    switch (f->type) {
    case F_DISK: disk_untrack(f); break;
    case F_MEM: case F_DMA: memfile_put(f->mf); break;
    case F_PIPE:
        if (f->pipe_write) --f->pipe->writers; else --f->pipe->readers;
        if (--f->pipe->refs <= 0) { free(f->pipe->data); free(f->pipe); }
        break;
    case F_SOCK: sock_release(f->sock); break;
    case F_EPOLL: epoll_release(f->ep); break;
    case F_OSS: oss_close(f); break;
    case F_DISPLAY: display_release(f->disp); break;
    case F_INET: net_close(f); break;
    case F_NETLINK: net_netlink_close(f); break;
    case F_NTSYNC: case F_NTOBJ: ntsync_release(f); break;
    default: break;
    }
    if (f->snap) dirsnap_put(f->snap);
    else {
        for (size_t i = 0; i < f->nnames; ++i) free(f->names[i]);
        free(f->names);
        free(f->types);
    }
    free(f);
    changed();
}

/* ---- processes and threads ------------------------------------------------------------ */
static struct proc *proc_new(int ppid)
{
    struct proc *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    p->fd_limit = DEFAULT_FDS;
    p->fd_max = MAX_FDS;
    p->pid = next_pid++;
    p->ppid = ppid;
    p->pgid = p->pid;
    p->umask = 022;
    strcpy(p->cwd, "/");
    p->next = procs;
    procs = p;
    return p;
}
static struct proc *proc_find(int pid)
{
    for (struct proc *p = procs; p; p = p->next) if (p->pid == pid) return p;
    return NULL;
}

/* Every process in this controller has uid 1000 and shares its trusted Wine
 * session. Lookup never crosses controllers/domains owned by another host. */
static long sys_process_vm(struct call *c, int write)
{
    uint64_t *a = c->w + 2;
    uint64_t local[2048], remote[2048], totals[2] = {0, 0};
    if (a[5]) return -22;
    for (unsigned side = 0; side < 2; ++side) {
        uint64_t *v = side ? remote : local, count = side ? a[4] : a[2];
        if (count > 1024) return -22;
        if (count && !mm_read(c->p->mm, side ? a[3] : a[1], v, (size_t)count * 16)) return -14;
        for (uint64_t i = 0; i < count; ++i) {
            uint64_t len = v[2 * i + 1];
            if (len > INT64_MAX - totals[side]) return -22;
            totals[side] += len;
        }
        if (!totals[side]) return 0;
    }
    struct proc *target = proc_find((int)a[0]);
    if (!target) {
        for (struct thread *t = all_threads; t; t = t->all_next)
            if (t->tid == (int)a[0] && !t->finished) { target = t->p; break; }
    }
    if (!target || target->exiting || target->zombie || !target->mm) return -3;
    unsigned char bytes[PAGE];
    uint64_t li = 0, ri = 0, lo = 0, ro = 0, done = 0;
    while (li < a[2] && ri < a[4]) {
        if (lo == local[2 * li + 1]) { ++li; lo = 0; continue; }
        if (ro == remote[2 * ri + 1]) { ++ri; ro = 0; continue; }
        uint64_t lb = local[2 * li], rb = remote[2 * ri];
        if (lo > UINT64_MAX - lb || ro > UINT64_MAX - rb) break;
        uint64_t la = lb + lo, ra = rb + ro;
        uint64_t count = local[2 * li + 1] - lo;
        if (count > remote[2 * ri + 1] - ro) count = remote[2 * ri + 1] - ro;
        if (count > PAGE - (la & (PAGE - 1))) count = PAGE - (la & (PAGE - 1));
        if (count > PAGE - (ra & (PAGE - 1))) count = PAGE - (ra & (PAGE - 1));
        if (count > UINT64_MAX - la || count > UINT64_MAX - ra) break;
        struct mm *source = write ? c->p->mm : target->mm;
        struct mm *destination = write ? target->mm : c->p->mm;
        if (!mm_read(source, write ? la : ra, bytes, (size_t)count) ||
            !mm_write(destination, write ? ra : la, bytes, (size_t)count)) break;
        lo += count; ro += count; done += count;
    }
    return done ? (long)done : -14;
}
static struct mm *mm_create(void)
{
    struct mm *mm = calloc(1, sizeof(*mm));
    if (!mm) return NULL;
    uint64_t d = served_mode ? api->create_domain(LinuxServedStub, (size_t)(LinuxServedStubEnd - LinuxServedStub), 0) :
        api->create_domain(LinuxStub, (size_t)(LinuxStubEnd - LinuxStub), 0);
    if (!d) { free(mm); LOG("[LX] create_domain failed\n"); return NULL; }
    mm_init(mm, d);
    return mm;
}

/* Native workers are pooled and never exit: deleting a task context while the
 * other CPU may still reference it corrupts reused contexts on SMP (kernel
 * defect to fix). A worker runs one Linux thread at a time. */
struct worker {
    struct worker *next;
    pthread_t native;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    struct thread *job;
    int stop;
};
static struct worker *idle_workers;
static pthread_mutex_t pool_lock = PTHREAD_MUTEX_INITIALIZER;

static int serve_call(void *context, unsigned char bytes[256]);
static void *worker_main(void *opaque)
{
    struct worker *w = opaque;
    struct Task *task = FindTask(NULL);
    unpin();
    /* As in main(): this Process resolves its absolute AROS paths itself.
     * With the C library's resolver, every DOS path call of this task ran in
     * a temporary "DOS context call" process (the native file layer calls DOS here). */
    if (!SetTaskPathResolver(NULL)) bug("[LX] worker path resolver still installed\n");
    for (;;) {
        pthread_mutex_lock(&w->lock);
        while (!w->job && !w->stop) pthread_cond_wait(&w->wake, &w->lock);
        if (w->stop) { pthread_mutex_unlock(&w->lock); break; }
        struct thread *t = w->job;
        pthread_mutex_unlock(&w->lock);
        t->worker_task = task;
        t->ran = served_mode ?
            api->run_served(t->p->mm->domain, t->seed, KSTACK, FSTACK, &t->result, serve_call, t) :
            api->run_domain_stacks(t->p->mm->domain, t->seed, KSTACK, FSTACK, &t->result);
        if (!t->ran)
            bug("[LXFAIL] restricted execution rejected pid=%ld tid=%ld last=%llu(%llx,%llx,%llx)\n",
                (long)t->p->pid,(long)t->tid,(unsigned long long)t->last_nr,
                (unsigned long long)t->last_args[0],(unsigned long long)t->last_args[1],
                (unsigned long long)t->last_args[2]);
        pthread_mutex_lock(&w->lock);
        w->job = NULL;
        pthread_mutex_unlock(&w->lock);
        pthread_mutex_lock(&pool_lock);
        w->next = idle_workers;
        idle_workers = w;
        pthread_mutex_unlock(&pool_lock);
        __atomic_store_n(&t->finished, 1, __ATOMIC_RELEASE);
    }
    return NULL;
}
/* After every guest thread has been reaped, all workers are in the idle list.
 * Join them before closing task-owned libraries or unloading this image. */
static unsigned worker_pool_close(void)
{
    pthread_mutex_lock(&pool_lock);
    struct worker *list = idle_workers;
    idle_workers = NULL;
    pthread_mutex_unlock(&pool_lock);
    for (struct worker *w = list; w; w = w->next) {
        pthread_mutex_lock(&w->lock);
        w->stop = 1;
        pthread_cond_signal(&w->wake);
        pthread_mutex_unlock(&w->lock);
    }
    unsigned count = 0;
    while (list) {
        struct worker *w = list;
        list = w->next;
        if (pthread_join(w->native, NULL)) {
            bug("[LX] worker join failed during shutdown\n");
            abort();
        }
        pthread_cond_destroy(&w->wake);
        pthread_mutex_destroy(&w->lock);
        free(w); ++count;
    }
    return count;
}
static int worker_run(struct thread *t)
{
    pthread_mutex_lock(&pool_lock);
    struct worker *w = idle_workers;
    if (w) idle_workers = w->next;
    pthread_mutex_unlock(&pool_lock);
    if (!w) {
        w = calloc(1, sizeof(*w));
        if (!w) return 0;
        pthread_mutex_init(&w->lock, NULL);
        pthread_cond_init(&w->wake, NULL);
        if (pthread_create(&w->native, NULL, worker_main, w)) { free(w); return 0; }
    }
    pthread_mutex_lock(&w->lock);
    w->job = t;
    pthread_cond_signal(&w->wake);
    pthread_mutex_unlock(&w->lock);
    return 1;
}
static struct thread *thread_new(struct proc *p, int tid, const uint64_t start[6])
{
    struct thread *t = calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->p = p;
    t->tid = tid;
    t->seed = next_seed++;
    memcpy(t->start, start, sizeof(t->start));
    if (served_mode) {
        pthread_mutex_t *lock = malloc(sizeof(*lock));
        pthread_cond_t *wake = malloc(sizeof(*wake));
        if (!lock || !wake) { free(lock); free(wake); free(t); return NULL; }
        pthread_mutex_init(lock, NULL);
        pthread_cond_init(wake, NULL);
        t->reply_lock = lock; t->reply_wake = wake;
    }
    t->next = p->threads;
    p->threads = t;
    ++p->nthreads;
    t->all_next = all_threads;
    all_threads = t;
    if (!worker_run(t)) {
        LOG("[LX] no worker for thread %d\n", tid);
        t->finished = 1;
    }
    return t;
}

/* ---- pending calls ---------------------------------------------------------------------- */
struct pending { struct pending *next; struct call *c; };
/* One call record per request and one pending record per blocked call,
 * recycled: the C library's allocator takes a native lock on every trip, and
 * a native lock from a program is three supervisor calls. */
static struct call *call_pool;
static struct pending *pending_pool;
static struct call *call_new(void)
{
    struct call *c = call_pool;
    if (!c) return calloc(1, sizeof(*c));
    call_pool = (struct call *)c->t;
    memset(c, 0, sizeof(*c));
    return c;
}
static void call_free(struct call *c)
{
    c->t = (struct thread *)call_pool;
    call_pool = c;
}
static struct pending *pending_new(void)
{
    struct pending *pp = pending_pool;
    if (!pp) return calloc(1, sizeof(*pp));
    pending_pool = pp->next;
    memset(pp, 0, sizeof(*pp));
    return pp;
}
static void pending_free(struct pending *pp)
{
    pp->next = pending_pool;
    pending_pool = pp;
}
static struct pending *pending_list;
/* The earliest deadline among the blocked calls, or 0: a handler that sees it
 * pass runs the retry scan itself instead of leaving it to the first task. */
static uint64_t pending_deadline;
struct fwait { struct fwait *next; struct call *c; struct mm *mm; uint64_t addr, since; uint32_t bitset; int woken; };
static struct fwait *futex_waiters;

/* musl publishes the current thread mask with each request. A blocked signal
 * may travel with a completed reply for libc to retain, but must not turn a
 * sleeping syscall into EINTR. Untagged clients retain the old protocol. */
static uint64_t call_signal_mask(const struct call *c)
{
    return c->w[29] == UINT64_C(0x41524f535349474d) ? c->w[30] : 0;
}

static void reply(struct call *c, long value)
{
    struct thread *t = c->t;
    if (t) t->waiting = 0;
    if (c->traced)
        LOG("[LXEND] %llu %d.%d nr %llu = %lx\n", (unsigned long long)now_us(), c->p ? c->p->pid : 0,
            t ? t->tid : 0, (unsigned long long)c->w[1], value);
    c->w[0] = (uint64_t)value;
    /* A pending signal travels with the reply of a system call only. libc
     * reads the signal word after a system call; after its own requests (the
     * exception report 0x10001, the execution grant 0x10002) it does not, and
     * a signal handed over with such a reply was lost for good: Wine's SIGUSR1
     * for a system APC vanished, the thread never finished its asynchronous
     * write, and the browser waited minutes for a wait that polls the server. */
    /* A signal the thread has blocked stays pending here, as it does in a
     * Linux kernel, until a request shows it unblocked (libc publishes its
     * mask with each request). It used to be handed to libc to keep; libc
     * raises what it keeps when the program changes its mask, but not when
     * the return from an exception handler restores it, and a thread that
     * then went to sleep in a wait never saw the signal. */
    uint64_t ready = t && c->w[1] < 0x10000 ? t->pending_signals & ~call_signal_mask(c) : 0;
    if (ready) {
        int sig = __builtin_ctzll(ready) + 1;
        t->pending_signals &= ~(1ULL << (sig - 1));
        c->w[31] = (uint64_t)sig;
    } else c->w[31] = 0;
    memcpy(c->work.bytes, c->w, 256);
    c->work.length = 256;
    if (served_mode) {
        /* an exit reply has dropped c->t; the channel still names the thread */
        if (!complete_work(t ? t : thread_by_channel(c->work.channel), &c->work))
            LOG("[LX] reply without a thread, channel %llu\n", (unsigned long long)c->work.channel);
        return;
    }
    if (!profile_complete(&c->work)) LOG("[LX] complete failed channel %llu\n", (unsigned long long)c->work.channel);
    else if (c->domain) profile_wake(c->domain, c->work.channel);
}
static void reply_exit_thread(struct call *c)
{
    if (c->t) c->t->waiting = 0;
    c->w[1] = EXIT_THREAD;
    c->t = NULL;
    reply(c, 0);
}
static void futex_forget(struct call *c)
{
    c->futex = NULL;
    for (struct fwait **l = &futex_waiters; *l;) {
        if ((*l)->c == c) { struct fwait *w = *l; *l = w->next; free(w); }
        else l = &(*l)->next;
    }
}
/* Finish every blocked call of a thread (thread or process ending, signal). */
static void cancel_pending_of(struct thread *t, long value, int exit_thread)
{
    for (struct pending **l = &pending_list; *l;) {
        struct call *c = (*l)->c;
        if (c->t == t) {
            struct pending *p = *l;
            *l = p->next;
            futex_forget(c);
            if (exit_thread) reply_exit_thread(c); else reply(c, value);
            ntsync_forget(c); call_free(c);
            pending_free(p);
        } else l = &(*l)->next;
    }
}

/* The last wakes, to say at an audit rescue whether one was ever sent for the word. */
static struct { struct mm *mm; uint64_t addr, when; int woken; } wake_ring[256];
static unsigned wake_next;
static long futex_wake(struct mm *mm, uint64_t addr, int n, uint32_t bitset)
{
    int woken = 0;
    for (struct fwait *w = futex_waiters; w && woken < n; w = w->next)
        if (!w->woken && w->mm == mm && w->addr == addr && (w->bitset & bitset)) { w->woken = 1; ++woken; }
    if (woken) changed();
    wake_ring[wake_next % 256].mm = mm; wake_ring[wake_next % 256].addr = addr;
    wake_ring[wake_next % 256].when = now_us(); wake_ring[wake_next++ % 256].woken = woken;
    return woken;
}

/* ---- process exit ----------------------------------------------------------------- */
static void proc_exit(struct proc *p, int status);
static void mm_release_domain(struct mm *mm);

struct dying_mm { struct dying_mm *next; struct mm *mm; };
static struct dying_mm *dying_mms;

/* ---- shared file mappings ------------------------------------------------
 * Writable/readable disk views share kernel-backed memory files by inode.
 * Writeback commits these pages; descriptor I/O observes the same backing. */
enum { SCR_IO, SCR_CTL, SCR_POLL, SCR_MAP, SCR_FLUSH, SCR_COUNT };
static unsigned char *scratch(int slot, size_t n);
struct diskcache {
    struct diskcache *next;
    uint64_t ino;
    struct memfile *mf;
    unsigned char *loaded;
    size_t pages;
    unsigned refs;
};
static struct diskcache *diskcaches;
struct shmap { struct shmap *next; struct mm *mm; uint64_t addr, len, off; struct file *f; struct diskcache *cache; };
static struct shmap *shmaps;

static void diskcache_put(struct diskcache *cache)
{
    if (!cache || --cache->refs) return;
    struct diskcache **p = &diskcaches;
    while (*p && *p != cache) p = &(*p)->next;
    if (*p) *p = cache->next;
    memfile_put(cache->mf);
    free(cache->loaded);
    free(cache);
}
static struct diskcache *diskcache_get(struct file *f, uint64_t off, uint64_t len)
{
    struct diskcache *cache;
    if (off > UINT64_MAX - len || off + len > UINT64_MAX - (PAGE - 1)) return NULL;
    uint64_t end = (off + len + PAGE - 1) & ~(PAGE - 1);
    for (cache = diskcaches; cache && cache->ino != f->ino; cache = cache->next) ;
    if (!cache) {
        cache = calloc(1, sizeof(*cache));
        if (!cache) return NULL;
        cache->mf = memfile_new();
        if (!cache->mf) { free(cache); return NULL; }
        cache->ino = f->ino; cache->next = diskcaches; diskcaches = cache;
    }
    ++cache->refs;
    size_t pages = end / PAGE;
    if (pages > cache->pages) {
        unsigned char *loaded = realloc(cache->loaded, pages);
        if (!loaded) goto fail;
        memset(loaded + cache->pages, 0, pages - cache->pages);
        cache->loaded = loaded; cache->pages = pages;
    }
    if (end > cache->mf->size && !memfile_resize(cache->mf, end)) goto fail;
    unsigned char *buf = scratch(SCR_MAP, 1 << 20);
    if (!buf) goto fail;
    for (uint64_t at = off; at < end;) {
        if (cache->loaded[at / PAGE]) { at += PAGE; continue; }
        uint64_t hi = at + PAGE;
        while (hi < end && hi - at < (1u << 20) && !cache->loaded[hi / PAGE]) hi += PAGE;
        size_t bytes = hi - at;
        memset(buf, 0, bytes);
        uint64_t pos = at;
        long got = fs_read(f, buf, bytes, &pos);
        if (got < 0 || memfile_pwrite(cache->mf, buf, bytes, at) != (long)bytes) goto fail;
        memset(cache->loaded + at / PAGE, 1, bytes / PAGE);
        at = hi;
    }
    return cache;
fail:
    diskcache_put(cache);
    return NULL;
}

void disk_forget(struct file *f);
static int shmap_write(struct shmap *s, const unsigned char *b, size_t n, uint64_t at)
{
    disk_forget(s->f);
    if (lseek(s->f->native, (off_t)at, SEEK_SET) < 0) return 0;
    while (n) {
        ssize_t done = write(s->f->native, b, n);
        if (done <= 0) return 0;
        b += done; n -= (size_t)done;
    }
    return 1;
}
static int shmap_flush(struct shmap *s)
{
    struct stat st;
    if (s->cache && (s->f->flags & 3) == 0) return 1;
    if (s->f->native < 0 || fstat(s->f->native, &st)) return 0;
    uint64_t size = (uint64_t)st.st_size;
    if (s->off >= size) return 1;
    uint64_t len = s->len < size - s->off ? s->len : size - s->off;
    unsigned char *b = scratch(SCR_FLUSH, 1 << 20);
    if (!b) return 0;
    for (uint64_t o = 0; o < len; o += 1 << 20) {
        size_t k = len - o < (1u << 20) ? (size_t)(len - o) : (1u << 20);
        if (s->cache) {
            if (memfile_pread(s->cache->mf, b, k, s->off + o) != (long)k ||
                !shmap_write(s, b, k, s->off + o)) return 0;
            continue;
        }
        if (!mm_read(s->mm, s->addr + o, b, k)) {
            /* a page gone: write back what is still mapped, page by page */
            for (size_t q = 0; q < k; q += PAGE) {
                size_t kk = k - q < PAGE ? k - q : PAGE;
                if (!mm_read(s->mm, s->addr + o + q, b, kk)) continue;
                uint64_t pos = s->off + o + q;
                if (!shmap_write(s, b, kk, pos)) return 0;
            }
            continue;
        }
        if (!shmap_write(s, b, k, s->off + o)) return 0;
    }
    return 1;
}
/* Write back the shared views of mm overlapping [lo, hi); drop the ones
 * the range covers entirely when drop is set. */
static int shmap_sync(struct mm *mm, uint64_t lo, uint64_t hi, int drop)
{
    int ok = 1;
    for (struct shmap **l = &shmaps; *l;) {
        struct shmap *s = *l;
        if (s->mm != mm || s->addr >= hi || s->addr + s->len <= lo) { l = &s->next; continue; }
        if (!shmap_flush(s)) ok = 0;
        if (drop && lo <= s->addr && s->addr + s->len <= hi) { *l = s->next; file_put(s->f); diskcache_put(s->cache); free(s); }
        else l = &s->next;
    }
    return ok;
}
/* FlushFileBuffers reaches fsync through Wine. Commit every view of the
 * underlying file, including views held by another process or descriptor. */
static long shmap_sync_file(struct file *f)
{
    for (struct shmap *s = shmaps; s; s = s->next)
        if (s->f->ino == f->ino && !shmap_flush(s)) return -5;
    return f->native >= 0 && fsync(f->native) == 0 ? 0 : -5;
}
/* Debugger anchor (tools/lxsym.py shmap_add): x5 = prot, x6 = path. */
__attribute__((noinline, used)) static void shmap_add(struct mm *mm, uint64_t base, uint64_t len, uint64_t off,
                                                       struct file *f, int prot, const char *path)
{
    (void)path;
    if (!(prot & 2) && (f->flags & 3) == 0) return; /* read-only view of a read-only file */
    struct shmap *sm = calloc(1, sizeof(*sm));
    if (sm) { sm->mm = mm; sm->addr = base; sm->len = len; sm->off = off; sm->f = file_get(f); sm->next = shmaps; shmaps = sm; }
}
static long shmap_map(struct mm *mm, uint64_t addr, uint64_t len, int prot,
                      int flags, struct file *f, uint64_t off)
{
    if ((off & (PAGE - 1)) || !len || len > UINT64_MAX - (PAGE - 1)) return -22;
    if ((f->flags & 3) == 1 || ((prot & 2) && (f->flags & 3) == 0)) return -13;
    len = (len + PAGE - 1) & ~(PAGE - 1);
    struct shmap *sm = calloc(1, sizeof(*sm));
    if (!sm) return -12;
    struct diskcache *cache = diskcache_get(f, off, len);
    if (!cache) { free(sm); return -12; }
    /* Hold the cache before replacing a view that might be its last owner. */
    if (flags & 0x10) shmap_sync(mm, addr, addr + len, 1);
    long base = mm_mmap(mm, addr, len, prot, flags, cache->mf, off);
    if (base < 0) { diskcache_put(cache); free(sm); return base; }
    sm->mm = mm; sm->addr = base; sm->len = len; sm->off = off;
    sm->f = file_get(f); sm->cache = cache; sm->next = shmaps; shmaps = sm;
    return base;
}
static int shmap_fork(struct mm *parent, struct mm *child)
{
    for (struct shmap *s = shmaps; s; s = s->next) {
        if (s->mm != parent) continue;
        struct shmap *copy = malloc(sizeof(*copy));
        if (!copy) return 0;
        *copy = *s; copy->mm = child; copy->f = file_get(s->f);
        if (copy->cache) ++copy->cache->refs;
        copy->next = shmaps; shmaps = copy;
    }
    return 1;
}
void shmap_truncate(struct file *f, uint64_t size)
{
    for (struct diskcache *c = diskcaches; c; c = c->next) {
        if (c->ino != f->ino || size >= c->mf->size) continue;
        /* Keep the mapping extent, but do not resurrect truncated bytes on
         * later growth or when an overlapping view is opened. */
        uint64_t extent = c->mf->size;
        memfile_resize(c->mf, size);
        c->mf->size = extent;
    }
}
void shmap_overlay(struct file *f, void *buf, uint64_t at, size_t n, int write)
{
    for (struct diskcache *c = diskcaches; c; c = c->next) {
        if (c->ino != f->ino) continue;
        uint64_t end = at + n;
        if (end > c->mf->size) end = c->mf->size;
        for (uint64_t pos = at; pos < end;) {
            size_t k = PAGE - pos % PAGE;
            if (k > end - pos) k = end - pos;
            if (c->loaded[pos / PAGE]) {
                unsigned char *p = (unsigned char *)buf + pos - at;
                if (write) memfile_pwrite(c->mf, p, k, pos);
                else memfile_pread(c->mf, p, k, pos);
            }
            pos += k;
        }
    }
    /* Executable views retain the private publication path. */
    for (struct shmap *s = shmaps; s; s = s->next) {
        if (s->cache || s->f->ino != f->ino) continue;
        uint64_t lo = at > s->off ? at : s->off, hi = at + n < s->off + s->len ? at + n : s->off + s->len;
        if (lo >= hi) continue;
        unsigned char *p = (unsigned char *)buf + (lo - at);
        uint64_t va = s->addr + (lo - s->off);
        if (write) mm_write(s->mm, va, p, (size_t)(hi - lo));
        else mm_read(s->mm, va, p, (size_t)(hi - lo));
    }
}

static void mm_release_domain(struct mm *mm)
{
    shmap_sync(mm, 0, ~0ULL, 1);
    struct dying_mm *d = calloc(1, sizeof(*d));
    d->mm = mm;
    d->next = dying_mms;
    dying_mms = d;
}
static void reap_mms(void)
{
    for (struct dying_mm **l = &dying_mms; *l;) {
        struct dying_mm *d = *l;
        int busy = 0;
        for (struct thread *t = all_threads; t; t = t->all_next)
            if (t->p && t->p->mm == d->mm) busy = 1; /* not yet reaped */
        /* Close only once every thread has left the domain by itself: the
         * kernel's cancellation of live threads is not used. */
        if (busy) { l = &d->next; continue; }
        int r = api->close_domain(d->mm->domain);
        if (r == 1 || r == -1) {
            /* reclaimed by the kernel: drop our bookkeeping only */
            mm_forget(d->mm);
            free(d->mm);
            *l = d->next;
            free(d);
            (void)busy;
        } else l = &d->next;
    }
}

static void notify_parent(struct proc *p)
{
    struct proc *parent = proc_find(p->ppid);
    if (parent && !parent->zombie) {
        struct child_wait *w = calloc(1, sizeof(*w));
        w->pid = p->pid;
        w->status = p->exit_status;
        w->next = parent->dead_children;
        parent->dead_children = w;
        changed();
    }
}

static void proc_exit(struct proc *p, int status)
{
    if (p->exiting) return;
    p->exiting = 1;
    p->exit_status = status;
    LOG("[LX] process %d exits status %x\n", p->pid, status);
    for (struct thread *t = p->threads; t; t = t->next) cancel_pending_of(t, 0, 1);
    fd_destroy(p);
    if (p->vfork_parent) { p->vfork_parent->vfork_done = 1; p->vfork_parent = NULL; }
    if (p->mm_owner) mm_release_domain(p->mm);
    p->zombie = 1;
    for (struct proc *c = procs; c; c = c->next) if (c->ppid == p->pid) c->ppid = 1;
    notify_parent(p);
    changed();
}

/* ---- thread start ----------------------------------------------------------------- */
static struct thread *thread_by_seed(uint64_t seed)
{
    for (struct thread *t = all_threads; t; t = t->all_next) if (t->seed == seed && !t->started) return t;
    return NULL;
}
static struct thread *thread_by_channel(uint64_t channel)
{
    for (struct thread *t = all_threads; t; t = t->all_next) if (t->channel == channel && t->started && !t->finished) return t;
    return NULL;
}
static struct thread *thread_by_tid(int tid)
{
    for (struct thread *t = all_threads; t; t = t->all_next) if (t->tid == tid && !t->finished) return t;
    return NULL;
}

/* ---- execve ------------------------------------------------------------------------ */
static char **read_vector(struct mm *mm, uint64_t addr)
{
    size_t n = 0, cap = 16;
    char **v = calloc(cap, sizeof(*v));
    if (!addr) return v;
    for (;;) {
        uint64_t ptr;
        if (!mm_read(mm, addr + n * 8, &ptr, 8)) break;
        if (!ptr) break;
        char *s = malloc(32768);
        if (!mm_string(mm, ptr, s, 32768)) { free(s); break; }
        if (n + 2 >= cap) { cap *= 2; v = realloc(v, cap * sizeof(*v)); }
        v[n++] = realloc(s, strlen(s) + 1);
        v[n] = NULL;
        if (n > 4096) break;
    }
    return v;
}
static void free_vector(char **v)
{
    for (size_t i = 0; v && v[i]; ++i) free(v[i]);
    free(v);
}

static long do_execve(struct call *c, const char *path_in, char **argv, char **envp)
{
    struct proc *p = c->p;
    char lp[MAX_PATH];
    long rc = path_resolve(p, -100, path_in, lp, 1);
    if (rc) return rc;
    unsigned char st[128];
    if (fs_stat_path(p, -100, lp, 0, st)) return -2;
    struct mm *old = p->mm;
    int owned = p->mm_owner;
    struct mm *mm = mm_create();
    if (!mm) return -12;
    p->mm = mm;
    uint64_t start[6];
    rc = elf_exec(p, lp, argv, envp, start);
    if (rc) {
        p->mm = old;
        api->close_domain(mm->domain);
        mm_release_domain(mm);
        return rc;
    }
    p->mm_owner = 1;
    for (int i = 0; i < p->fd_capacity; ++i) if (p->fds[i].f && p->fds[i].cloexec) fd_close(p, i);
    if (p->vfork_parent) { p->vfork_parent->vfork_done = 1; p->vfork_parent = NULL; changed(); }
    /* every old thread ends; the caller gets EXIT_THREAD */
    struct thread *keep = p->threads;
    for (struct thread *t = keep; t; t = t->next) {
        if (t != c->t) cancel_pending_of(t, 0, 1);
        t->p = NULL;
    }
    struct thread *old_threads = p->threads;
    p->threads = NULL;
    p->nthreads = 0;
    /* old threads still reference the old mm through a detached proc */
    struct proc *ghost = calloc(1, sizeof(*ghost));
    ghost->pid = -1;
    ghost->mm = old;
    ghost->zombie = 1;
    ghost->exiting = 1;
    for (struct thread *t = old_threads; t; t = t->next) t->p = ghost;
    ghost->threads = old_threads;
    if (owned) mm_release_domain(old);
    thread_new(p, p->pid, start);
    c->p = ghost;
    return 0;
}

/* ---- clone ------------------------------------------------------------------------- */
#define CLONE_VM 0x100
#define CLONE_VFORK 0x4000
#define CLONE_THREAD 0x10000
#define CLONE_SETTLS 0x80000
#define CLONE_PARENT_SETTID 0x100000
#define CLONE_CHILD_CLEARTID 0x200000
#define CLONE_CHILD_SETTID 0x1000000

static long do_clone(struct call *c)
{
    struct proc *p = c->p;
    uint64_t flags = c->w[2], stack = c->w[3], ptid = c->w[4], tls = c->w[5], ctid = c->w[6];
    uint64_t entry = c->w[8], func = c->w[9], arg = c->w[10];
    if (c->retried) {
        /* a vfork parent waiting for its child to exec or exit */
        /* the child shares our mailbox until its borrowing thread has ended */
        struct proc *child = proc_find((int)c->w[30]);
        if (child && child->vfork_tid && thread_by_tid(child->vfork_tid)) return BLOCK;
        return (long)c->w[30];
    }
    if ((flags & CLONE_THREAD) && (flags & CLONE_VM)) {
        int tid = next_pid++;
        uint64_t start[6] = {entry, stack, func, arg, tls, tls};
        struct thread *t = thread_new(p, tid, start);
        if (!t) return -12;
        if (flags & CLONE_PARENT_SETTID) mm_write(p->mm, ptid, &tid, 4);
        if (flags & CLONE_CHILD_SETTID) mm_write(p->mm, ctid, &tid, 4);
        if (flags & CLONE_CHILD_CLEARTID) t->clear_tid = ctid;
        return tid;
    }
    struct proc *child = proc_new(p->pid);
    if (!child) return -12;
    child->pgid = p->pgid;
    strcpy(child->cwd, p->cwd);
    strcpy(child->exe, p->exe);
    memcpy(child->cmd, p->cmd, sizeof(child->cmd)); /* until it execs: a daemon that forks keeps its name */
    memcpy(child->auxv, p->auxv, sizeof(child->auxv)); child->auxv_words = p->auxv_words;
    child->umask = p->umask;
    if (fd_copy(child, p) < 0) { child->exiting = child->zombie = 1; return -12; }
    if (flags & CLONE_VM) {
        /* vfork: the child borrows our address space until exec or exit */
        child->mm = p->mm;
        child->mm_owner = 0;
        child->vfork_parent = p;
        uint64_t start[6] = {entry, stack, func, arg, tls, tls};
        /* its own tid: after exec the new main thread takes the pid */
        child->vfork_tid = next_pid++;
        thread_new(child, child->vfork_tid, start);
        c->w[30] = (uint64_t)child->pid;
        if (flags & CLONE_VFORK) return BLOCK;
        return child->pid;
    }
    /* fork: entry = resume point, func = saved-register block (also the sp), tls = thread pointer */
    struct mm *mm = mm_create();
    if (!mm) { fd_destroy(child); child->exiting = child->zombie = 1; return -12; }
    uint64_t t0 = now_us();
    if (!mm_fork(p->mm, mm) || !shmap_fork(p->mm, mm)) {
        LOG("[LX] fork copy failed\n");
        fd_destroy(child);
        api->close_domain(mm->domain);
        mm_release_domain(mm);
        child->exiting = child->zombie = 1;
        return -12;
    }
    child->mm = mm;
    child->mm_owner = 1;
    LOG("[LX] fork %d -> %d in %llu ms\n", p->pid, child->pid, (unsigned long long)((now_us() - t0) / 1000));
    uint64_t start[6] = {entry, func, func, 0, 0, arg}; /* arg carries the thread pointer */
    thread_new(child, child->pid, start);
    return child->pid;
}

/* ---- helpers for system calls ---------------------------------------------------------- */
/* Reusable per-purpose buffers. Freeing large blocks makes Exec change page
 * protections, and each change meets the other CPU in a rendezvous: one per
 * read(2) was the controller's dominant cost. These only grow. */
static unsigned char *scratch(int slot, size_t n)
{
    static unsigned char *buf[SCR_COUNT];
    static size_t cap[SCR_COUNT];
    if (!n) n = 1;
    if (n > cap[slot]) {
        size_t want = n < 65536 ? 65536 : n;
        unsigned char *b = realloc(buf[slot], want);
        if (!b) return NULL;
        buf[slot] = b; cap[slot] = want;
    }
    return buf[slot];
}
#define free_scratch(p) ((void)(p))
static long read_path(struct call *c, uint64_t addr, char *out)
{
    if (!addr) return -14;
    if (!mm_string(c->p->mm, addr, out, MAX_PATH)) return -14;
    return 0;
}
static long put_ts(struct mm *mm, uint64_t addr, uint64_t us)
{
    int64_t ts[2] = {(int64_t)(us / 1000000), (int64_t)(us % 1000000) * 1000};
    return mm_write(mm, addr, ts, 16) ? 0 : -14;
}
static int get_timeout(struct mm *mm, uint64_t addr, uint64_t *us)
{
    int64_t ts[2];
    if (!mm_read(mm, addr, ts, 16)) return 0;
    *us = (uint64_t)ts[0] * 1000000ULL + (uint64_t)ts[1] / 1000ULL;
    return 1;
}
uint64_t realtime_us(void) { return epoch_us + now_us(); }

static long rw_file(struct call *c, struct file *f, int write, unsigned char *buf, size_t n, uint64_t *pos)
{
    switch (f->type) {
    case F_PIPE:
        if (write != f->pipe_write) return -9;
        return write ? pipe_write(f, buf, n) : pipe_read(f, buf, n);
    case F_INET:
        return write ? net_send(f, buf, n, 0, NULL, 0) : net_recv(f, buf, n, 0, NULL, NULL);
    case F_NETLINK:
        return write ? net_netlink_send(f, buf, n, (uint32_t)c->p->pid) : net_netlink_recv(f, buf, n, 0);
    case F_SOCK: {
        if (write) return sock_sendmsg(c->p, f, buf, n, NULL, 0);
        struct file **fds; int nfds;
        long r = sock_recvmsg(c->p, f, buf, n, 0, &fds, &nfds);
        for (int i = 0; i < nfds; ++i) file_put(fds[i]);
        free(fds);
        return r;
    }
    case F_EVENTFD:
        if (n < 8) return -22;
        if (write) {
            uint64_t v; memcpy(&v, buf, 8);
            f->counter += v;
            changed();
            return 8;
        }
        if (!f->counter) return (f->flags & 04000) ? -11 : BLOCK;
        memcpy(buf, &f->counter, 8);
        f->counter = 0;
        changed();
        return 8;
    case F_NTSYNC: case F_NTOBJ: return -22;
    case F_CONSOLE:
        if (write) { console_write(buf, n); return (long)n; }
        return 0;
    case F_OSS: return write ? oss_write(f, buf, n) : -9;
    case F_DISPLAY:
        if (write) return display_write(f->disp, buf, n);
        {
            long r = display_read(f->disp, buf, n);
            if (r == -11 && !(f->flags & 04000)) return BLOCK;
            return r;
        }
    default:
        if (!write && (f->flags & 3) == 1) return -9;
        if (write && (f->flags & 3) == 0 && f->type == F_DISK) return -9;
        return write ? fs_write(f, buf, n, pos) : fs_read(f, buf, n, pos);
    }
}

static long profile_rw(struct call *c, struct file *f, int write, unsigned char *buf, size_t n, uint64_t *pos)
{
    uint64_t start = profile_now();
    long r = rw_file(c, f, write, buf, n, pos);
    if (start && (unsigned)f->type < PROF_TYPES) {
        uint64_t us = now_us() - start;
        prof_rw_us[write][f->type] += us; ++prof_rw_n[write][f->type];
        profile_slow(us, write ? 64 : 63, c->p->pid, f->path);
    }
    return r;
}
/* read(2)/write(2)/pread/pwrite with guest buffers */
/* --wine-requests TEXT: count the Wine server requests of the processes whose
 * command line contains TEXT and is not a Chromium child (no "--type="), by
 * request code, the main thread apart from the others. A Wine request is one
 * 64-byte write to the thread's request pipe whose first word is the code; the
 * names are `enum request` of the Wine tree in use. A message loop that spins
 * shows here as the few requests it repeats. */
static const char *wine_requests;
static uint32_t wine_req_main[400], wine_req_other[400];
#define WINE_SIGS 512
/* --wine-gap CODE:WORD:VALUE (decimal code, word index 0..7 of the request, hex value) */
static uint32_t wine_gap_code, wine_gap_word, wine_gap_value, wine_gap_hist[8], wine_gap_tidn[8];
static int wine_gap_tid[8];
static uint64_t wine_gap_last;
struct wine_sig { uint32_t sig[6], count; };
static struct wine_sig wine_req_sigs[WINE_SIGS], wine_reply_sigs[WINE_SIGS];
static void wine_sig_note(struct wine_sig *table, const uint32_t sig[6])
{
    unsigned h = 0;
    for (int i = 0; i < 6; ++i) h = h * 31 + sig[i];
    for (int probe = 0; probe < 16; ++probe) {
        struct wine_sig *s = &table[(h + probe) % WINE_SIGS];
        if (s->count && memcmp(s->sig, sig, sizeof(s->sig))) continue;
        if (!s->count) memcpy(s->sig, sig, sizeof(s->sig));
        ++s->count;
        return;
    }
}
static void wine_request_note(struct call *c, struct file *f, uint64_t addr, size_t n)
{
    uint32_t code;
    if (!wine_requests || n != 64 || (f->type != F_PIPE && f->type != F_SOCK)) return;
    if (!c->p || !c->t || !strstr(c->p->cmd, wine_requests) || strstr(c->p->cmd, "--type=")) return;
    if (!mm_read(c->p->mm, addr, &code, 4) || code >= 400) return;
    int main_thread = c->t->tid == c->p->pid;
    ++(main_thread ? wine_req_main : wine_req_other)[code];
    uint32_t words[8];
    if (!mm_read(c->p->mm, addr, words, sizeof(words))) return;
    uint32_t sig[6] = { code | (main_thread ? 0 : 0x10000u), words[3], words[4], words[5], words[6], words[7] };
    wine_sig_note(wine_req_sigs, sig);
    if (wine_gap_code == code + 1 && words[wine_gap_word & 7] == wine_gap_value) {
        /* --wine-gap: the time between two such requests, whoever sends them */
        static const uint32_t limit_us[7] = { 1000, 3000, 6000, 8000, 10000, 14000, 20000 };
        uint64_t now = now_us(), gap = wine_gap_last ? now - wine_gap_last : 0;
        int b = 0;
        while (b < 7 && gap >= limit_us[b]) ++b;
        if (wine_gap_last) ++wine_gap_hist[b];
        wine_gap_last = now;
        int slot = -1;
        for (int i = 0; i < 8; ++i) if (wine_gap_tid[i] == c->t->tid || (!wine_gap_tid[i] && slot < 0)) { slot = i; if (wine_gap_tid[i]) break; }
        if (slot >= 0) { wine_gap_tid[slot] = c->t->tid; ++wine_gap_tidn[slot]; }
    }
    c->t->wine_last_code = code + 1;
}
/* The reply to a main-thread request: its error and first two words, by request code. */
static void wine_reply_note(struct call *c, uint64_t addr)
{
    uint32_t words[8];
    if (!wine_requests || !c->t || !c->p || c->t->tid != c->p->pid || !c->t->wine_last_code) return;
    if (!mm_read(c->p->mm, addr, words, sizeof(words))) return;
    /* error, then the reply's words 2 to 4 and 6: for get_message the window, the message, the low words of wparam and lparam */
    uint32_t sig[6] = { c->t->wine_last_code - 1, words[0], words[2], words[3], words[4], words[6] };
    c->t->wine_last_code = 0;
    wine_sig_note(wine_reply_sigs, sig);
}
static void wine_sig_report(const char *who, struct wine_sig *table)
{
    for (int k = 0; k < 10; ++k) {
        struct wine_sig *best = NULL;
        for (int i = 0; i < WINE_SIGS; ++i) if (table[i].count && (!best || table[i].count > best->count)) best = &table[i];
        if (!best) break;
        LOG("[LX]   wine %s %u x code %u%s: %x %x %x %x %x\n", who, best->count, best->sig[0] & 0xffff, best->sig[0] & 0x10000u ? " (other thread)" : "",
            best->sig[1], best->sig[2], best->sig[3], best->sig[4], best->sig[5]);
        best->count = 0;
    }
    memset(table, 0, WINE_SIGS * sizeof(*table));
}
static void wine_request_report(const char *who, uint32_t *n)
{
    char text[400]; size_t used = 0; unsigned long total = 0;
    text[0] = 0;
    for (int i = 0; i < 400; ++i) total += n[i];
    for (int k = 0; k < 12; ++k) {
        int best = -1;
        for (int i = 0; i < 400; ++i) if (n[i] && (best < 0 || n[i] > n[best])) best = i;
        if (best < 0) break;
        used += (size_t)snprintf(text + used, sizeof(text) - used, " %d:%u", best, n[best]);
        n[best] = 0;
    }
    memset(n, 0, 400 * sizeof(*n));
    LOG("[LX] wine requests %s: %lu, top%s\n", who, total, text);
}
static long sys_rw(struct call *c, long fd, uint64_t addr, size_t n, int write, uint64_t *pos)
{
    struct file *f = fd_get(c->p, fd);
    if (!f) return -9;
    if (write) wine_request_note(c, f, addr, n);
    /* Regular files can satisfy a large request in bounded scratch chunks.
     * Returning our buffer size as a short read truncates PE section loads. */
    if ((f->type == F_DISK || f->type == F_MEM) && n > (8u << 20)) {
        size_t total = 0;
        if (n > 0x7ffff000u) n = 0x7ffff000u;
        while (total < n) {
            size_t k = n - total;
            if (k > (8u << 20)) k = 8u << 20;
            uint64_t at = pos ? *pos + total : 0;
            long got = sys_rw(c, fd, addr + total, k, write, pos ? &at : NULL);
            if (got <= 0) return total ? (long)total : got;
            total += (size_t)got;
            if ((size_t)got < k) break;
        }
        return (long)total;
    }
    if (n > (8u << 20)) n = 8u << 20;
    /* A disk transfer leaves the lock (fs.c): its buffer must be this
     * thread's own, and the file must outlive a close by another thread. */
    int outside = f->type == F_DISK && served_mode && c->t;
    unsigned char *buf;
    if (outside) {
        if (n > c->t->io_cap) {
            size_t want = n < 65536 ? 65536 : n;
            unsigned char *grown = realloc(c->t->io_buf, want);
            if (!grown) return -12;
            c->t->io_buf = grown; c->t->io_cap = want;
        }
        buf = c->t->io_buf;
    } else buf = scratch(SCR_IO, n);
    if (!buf) return -12;
    uint64_t t0 = profile_now();
    if (write && n && !mm_read(c->p->mm, addr, buf, n)) return -14;
    if (write) profile_detail(PD_COPY_IN, t0);
    if (outside) file_get(f);
    fs_unlocked_io = outside;
    long r = profile_rw(c, f, write, buf, n, pos);
    fs_unlocked_io = 0;
    if (outside) file_put(f);
    /* The process may have been ended by another thread meanwhile. */
    if (outside && (c->p->exiting || !c->p->mm)) return r;
    t0 = profile_now();
    if (!write && r > 0 && !mm_write(c->p->mm, addr, buf, (size_t)r)) r = -14;
    if (!write) profile_detail(PD_COPY_OUT, t0);
    return r;
}
static long sys_rwv(struct call *c, long fd, uint64_t iov, long cnt, int write, uint64_t *pos)
{
    if (cnt < 0 || cnt > 1024) return -22;
    uint64_t v[2 * 1024];
    if (cnt && !mm_read(c->p->mm, iov, v, (size_t)cnt * 16)) return -14;
    size_t total = 0;
    for (long i = 0; i < cnt; ++i) total += v[2 * i + 1];
    if (total > (8u << 20)) total = 8u << 20;
    struct file *f = fd_get(c->p, fd);
    if (!f) return -9;
    if (write && cnt) wine_request_note(c, f, v[0], (size_t)v[1]);
    unsigned char *buf = scratch(SCR_IO, total);
    if (!buf) return -12;
    size_t o = 0;
    if (write)
        for (long i = 0; i < cnt && o < total; ++i) {
            size_t k = v[2 * i + 1] < total - o ? v[2 * i + 1] : total - o;
            if (k && !mm_read(c->p->mm, v[2 * i], buf + o, k)) {  return -14; }
            o += k;
        }
    long r = profile_rw(c, f, write, buf, total, pos);
    if (!write && r > 0) {
        o = 0;
        for (long i = 0; i < cnt && o < (size_t)r; ++i) {
            size_t k = v[2 * i + 1] < (size_t)r - o ? v[2 * i + 1] : (size_t)r - o;
            if (k && !mm_write(c->p->mm, v[2 * i], buf + o, k)) { r = -14; break; }
            o += k;
        }
    }
    
    return r;
}

static long inet_msg(struct call *c, struct file *f, uint64_t msgaddr, int flags, int send);
static long sys_sendmsg(struct call *c, long fd, uint64_t msgaddr, int flags)
{
    struct file *f = fd_get(c->p, fd);
    if (!f) return -9;
    if (f->type == F_INET || f->type == F_NETLINK) return inet_msg(c, f, msgaddr, flags, 1);
    if (f->type != F_SOCK) return -88;
    unsigned char h[56];
    if (!mm_read(c->p->mm, msgaddr, h, 56)) return -14;
    uint64_t iov, iovlen, ctl, ctllen;
    memcpy(&iov, h + 16, 8); memcpy(&iovlen, h + 24, 8); memcpy(&ctl, h + 32, 8); memcpy(&ctllen, h + 40, 8);
    if (iovlen > 1024) return -22;
    uint64_t v[2 * 1024];
    if (iovlen && !mm_read(c->p->mm, iov, v, iovlen * 16)) return -14;
    size_t total = 0;
    for (uint64_t i = 0; i < iovlen; ++i) total += v[2 * i + 1];
    if (total > (4u << 20)) return -90;
    unsigned char *buf = scratch(SCR_IO, total);
    size_t o = 0;
    for (uint64_t i = 0; i < iovlen; ++i) {
        if (v[2 * i + 1] && !mm_read(c->p->mm, v[2 * i], buf + o, v[2 * i + 1])) {  return -14; }
        o += v[2 * i + 1];
    }
    struct file *fds[64];
    int nfds = 0;
    if (ctl && ctllen >= 16) {
        unsigned char *cb = scratch(SCR_CTL, ctllen);
        if (!mm_read(c->p->mm, ctl, cb, ctllen)) {   return -14; }
        size_t off = 0;
        while (off + 16 <= ctllen) {
            uint64_t len; int level, type;
            memcpy(&len, cb + off, 8); memcpy(&level, cb + off + 8, 4); memcpy(&type, cb + off + 12, 4);
            if (len < 16 || off + len > ctllen) break;
            if (level == 1 && type == 1)
                for (size_t k = 16; k + 4 <= len && nfds < 64; k += 4) {
                    int fdn; memcpy(&fdn, cb + off + k, 4);
                    struct file *sf = fd_get(c->p, fdn);
                    if (!sf) {   return -9; }
                    fds[nfds++] = sf;
                }
            off += (len + 7) & ~7ULL;
        }
        
    }
    (void)flags;
    long r = sock_sendmsg(c->p, f, buf, total, fds, nfds);
    if (r == BLOCK && (flags & 0x40)) r = -11;
    
    return r;
}
/* sendmsg/recvmsg on an AF_INET socket: gather or scatter the iovec, with
 * msg_name as the datagram address; no control messages. */
static long inet_msg(struct call *c, struct file *f, uint64_t msgaddr, int flags, int send)
{
    unsigned char h[56];
    if (!mm_read(c->p->mm, msgaddr, h, 56)) return -14;
    uint64_t name, namelen, iov, iovlen;
    memcpy(&name, h, 8); memcpy(&namelen, h + 8, 8); memcpy(&iov, h + 16, 8); memcpy(&iovlen, h + 24, 8);
    if (iovlen > 1024) return -22;
    uint64_t v[2 * 1024];
    if (iovlen && !mm_read(c->p->mm, iov, v, iovlen * 16)) return -14;
    size_t total = 0;
    for (uint64_t i = 0; i < iovlen; ++i) total += v[2 * i + 1];
    if (total > (4u << 20)) total = 4u << 20;
    unsigned char *buf = scratch(SCR_IO, total), sa[28] = {0};
    if (send) {
        size_t o = 0;
        for (uint64_t i = 0; i < iovlen && o < total; ++i) {
            size_t k = v[2 * i + 1] < total - o ? v[2 * i + 1] : total - o;
            if (k && !mm_read(c->p->mm, v[2 * i], buf + o, k)) return -14;
            o += k;
        }
        if (f->type == F_NETLINK) return net_netlink_send(f, buf, total, (uint32_t)c->p->pid);
        size_t sl = namelen < sizeof(sa) ? (size_t)namelen : sizeof(sa);
        if (name && namelen >= 8 && !mm_read(c->p->mm, name, sa, sl)) return -14;
        return net_send(f, buf, total, flags, name && namelen >= 8 ? sa : NULL,
                        name ? sl : 0);
    }
    uint32_t sl = 0;
    long r;
    if (f->type == F_NETLINK) {
        int save = f->flags;
        if (flags & 0x40) f->flags |= 04000;
        r = net_netlink_recv(f, buf, total, flags & 2);
        f->flags = save;
        uint32_t nlsa[4] = {16, 0, 0, 0};
        memcpy(sa, nlsa, 12); sl = 12;
    } else r = net_recv(f, buf, total, flags, name ? sa : NULL, &sl);
    if (r < 0 || r == BLOCK) return r;
    size_t o = 0;
    for (uint64_t i = 0; i < iovlen && o < (size_t)r; ++i) {
        size_t k = v[2 * i + 1] < (size_t)r - o ? v[2 * i + 1] : (size_t)r - o;
        if (k && !mm_write(c->p->mm, v[2 * i], buf + o, k)) return -14;
        o += k;
    }
    if (name) {
        uint32_t nl = sl < namelen ? sl : (uint32_t)namelen;
        mm_write(c->p->mm, name, sa, nl);
        uint32_t full = sl;
        mm_write(c->p->mm, msgaddr + 8, &full, 4);
    }
    uint64_t zero = 0; uint32_t mflags = 0;
    mm_write(c->p->mm, msgaddr + 40, &zero, 8);
    mm_write(c->p->mm, msgaddr + 48, &mflags, 4);
    return r;
}
static long sys_recvmsg(struct call *c, long fd, uint64_t msgaddr, int flags)
{
    struct file *f = fd_get(c->p, fd);
    if (!f) return -9;
    if (f->type == F_INET || f->type == F_NETLINK) return inet_msg(c, f, msgaddr, flags, 0);
    if (f->type != F_SOCK) return -88;
    unsigned char h[56];
    if (!mm_read(c->p->mm, msgaddr, h, 56)) return -14;
    uint64_t iov, iovlen, ctl, ctllen;
    memcpy(&iov, h + 16, 8); memcpy(&iovlen, h + 24, 8); memcpy(&ctl, h + 32, 8); memcpy(&ctllen, h + 40, 8);
    if (iovlen > 1024) return -22;
    uint64_t v[2 * 1024];
    if (iovlen && !mm_read(c->p->mm, iov, v, iovlen * 16)) return -14;
    size_t total = 0;
    for (uint64_t i = 0; i < iovlen; ++i) total += v[2 * i + 1];
    if (total > (4u << 20)) total = 4u << 20;
    unsigned char *buf = scratch(SCR_IO, total);
    struct file **fds = NULL;
    int nfds = 0;
    int save = f->flags;
    if (flags & 0x40) f->flags |= 04000;
    long r = sock_recvmsg(c->p, f, buf, total, flags & 2, &fds, &nfds);
    f->flags = save;
    if (r < 0 || r == BLOCK) {  return r; }
    size_t o = 0;
    for (uint64_t i = 0; i < iovlen && o < (size_t)r; ++i) {
        size_t k = v[2 * i + 1] < (size_t)r - o ? v[2 * i + 1] : (size_t)r - o;
        if (k && !mm_write(c->p->mm, v[2 * i], buf + o, k)) {  return -14; }
        o += k;
    }
    
    uint64_t outctl = 0;
    uint32_t mflags = 0;
    if (nfds) {
        size_t need = 16 + (size_t)nfds * 4;
        if (ctl && ctllen >= need) {
            unsigned char cb[16 + 64 * 4];
            uint64_t len = need; int level = 1, type = 1;
            memcpy(cb, &len, 8); memcpy(cb + 8, &level, 4); memcpy(cb + 12, &type, 4);
            for (int i = 0; i < nfds; ++i) {
                int nfd = fd_alloc(c->p, 0, fds[i], (flags & 0x40000000) != 0);
                if (nfd < 0) { file_put(fds[i]); nfd = -1; }
                memcpy(cb + 16 + i * 4, &nfd, 4);
            }
            mm_write(c->p->mm, ctl, cb, need);
            outctl = (need + 7) & ~7ULL;
        } else {
            for (int i = 0; i < nfds; ++i) file_put(fds[i]);
            mflags |= 8; /* MSG_CTRUNC */
        }
    }
    free(fds);
    mm_write(c->p->mm, msgaddr + 40, &outctl, 8);
    mm_write(c->p->mm, msgaddr + 48, &mflags, 4);
    return r;
}
static long read_sockaddr(struct call *c, uint64_t addr, uint64_t len, char *path)
{
    unsigned char sa[112];
    memset(sa, 0, sizeof(sa));
    if (len > sizeof(sa)) len = sizeof(sa);
    if (len < 2 || !mm_read(c->p->mm, addr, sa, len)) return -14;
    uint16_t fam; memcpy(&fam, sa, 2);
    if (fam != 1) return -97;
    if (!sa[2] && len > 3) { snprintf(path, MAX_PATH, "/tmp/.abstract/%.*s", (int)(len - 3), sa + 3); return 0; }
    snprintf(path, MAX_PATH, "%.*s", (int)(len - 2), sa + 2);
    return 0;
}
static long write_sockaddr(struct call *c, uint64_t addr, uint64_t lenaddr, const char *path)
{
    if (!addr || !lenaddr) return 0;
    uint32_t cap;
    if (!mm_read(c->p->mm, lenaddr, &cap, 4)) return -14;
    unsigned char sa[112] = {1, 0};
    size_t pl = strlen(path);
    if (pl > 107) pl = 107;
    memcpy(sa + 2, path, pl);
    uint32_t len = (uint32_t)(2 + pl + (pl ? 1 : 0));
    mm_write(c->p->mm, addr, sa, cap < len ? cap : len);
    mm_write(c->p->mm, lenaddr, &len, 4);
    return 0;
}

static long sys_poll(struct call *c, uint64_t fdsaddr, uint64_t nfds, uint64_t tsaddr, int ms_mode, long ms)
{
    if (nfds > 4096) return -22;
    unsigned char *pf = scratch(SCR_POLL, nfds * 8 + 8);
    if (nfds && !mm_read(c->p->mm, fdsaddr, pf, nfds * 8)) {  return -14; }
    int ready = 0;
    for (uint64_t i = 0; i < nfds; ++i) {
        int fd; short ev, rev = 0;
        memcpy(&fd, pf + i * 8, 4); memcpy(&ev, pf + i * 8 + 4, 2);
        if (fd >= 0) {
            struct file *f = fd_get(c->p, fd);
            if (!f) rev = 32;
            else rev = (short)(file_poll(f) & ((unsigned short)ev | 8 | 16));
            if (rev) ++ready;
        }
        memcpy(pf + i * 8 + 6, &rev, 2);
    }
    if (!ready) {
        uint64_t tmo = UINT64_MAX;
        if (ms_mode) { if (ms >= 0) tmo = (uint64_t)ms * 1000; }
        else if (tsaddr) { if (!get_timeout(c->p->mm, tsaddr, &tmo)) {  return -14; } }
        if (tmo == 0 || (c->deadline && now_us() >= c->deadline)) {
            mm_write(c->p->mm, fdsaddr, pf, nfds * 8);
            
            return 0;
        }
        if (!c->deadline && tmo != UINT64_MAX) c->deadline = now_us() + tmo;
        
        return BLOCK;
    }
    mm_write(c->p->mm, fdsaddr, pf, nfds * 8);
    
    return ready;
}

/* pselect6: readiness over three fd_sets (1024 bits each), as poll does. */
static long sys_pselect(struct call *c, uint64_t nfds, uint64_t ra, uint64_t wa, uint64_t ea, uint64_t tsaddr)
{
    if (nfds > 1024) return -22;
    uint64_t in[3][16] = {{0}}, out[3][16] = {{0}};
    uint64_t addr[3] = {ra, wa, ea};
    size_t bytes = ((nfds + 63) / 64) * 8;
    for (int k = 0; k < 3; ++k) if (addr[k] && bytes && !mm_read(c->p->mm, addr[k], in[k], bytes)) return -14;
    long ready = 0;
    for (uint64_t fd = 0; fd < nfds; ++fd) {
        int want = 0;
        for (int k = 0; k < 3; ++k) if (in[k][fd / 64] & (1ULL << (fd % 64))) want |= 1 << k;
        if (!want) continue;
        struct file *f = fd_get(c->p, (long)fd);
        if (!f) return -9;
        unsigned r = file_poll(f);
        if ((want & 1) && (r & (1 | 16 | 8))) { out[0][fd / 64] |= 1ULL << (fd % 64); ++ready; }
        if ((want & 2) && (r & (4 | 8))) { out[1][fd / 64] |= 1ULL << (fd % 64); ++ready; }
        if ((want & 4) && (r & 2)) { out[2][fd / 64] |= 1ULL << (fd % 64); ++ready; }
    }
    if (!ready) {
        uint64_t tmo = UINT64_MAX;
        if (tsaddr && !get_timeout(c->p->mm, tsaddr, &tmo)) return -14;
        if (!(tmo == 0 || (c->deadline && now_us() >= c->deadline))) {
            if (!c->deadline && tmo != UINT64_MAX) c->deadline = now_us() + tmo;
            return BLOCK;
        }
    }
    for (int k = 0; k < 3; ++k) if (addr[k] && bytes) mm_write(c->p->mm, addr[k], out[k], bytes);
    return ready;
}

static int auditing;
static long sys_futex(struct call *c)
{
    struct mm *mm = c->p->mm;
    uint64_t addr = c->w[2];
    int op = (int)c->w[3] & 127;
    uint32_t val = (uint32_t)c->w[4];
    if (op == 0 || op == 9) { /* WAIT, WAIT_BITSET */
        if (c->retried) {
            struct fwait *w = c->futex;
            if (w) {
                if (w->woken) { futex_forget(c); return 0; }
                if (c->deadline && now_us() >= c->deadline) { futex_forget(c); return -110; }
                /* Audit: a word that no longer holds the awaited value means its
                 * writer's wake never reached this waiter. EAGAIN is a legal answer. */
                uint32_t now_value;
                if (auditing && mm_read(mm, addr, &now_value, 4) && now_value != val) {
                    uint64_t t = now_us(), last = 0; int last_woken = -1;
                    for (unsigned i = 0; i < 256; ++i)
                        if (wake_ring[i].mm == mm && wake_ring[i].addr == addr && wake_ring[i].when > last) { last = wake_ring[i].when; last_woken = wake_ring[i].woken; }
                    if (val == 0)
                        LOG("[LX] futex %llx of pid %d tid %d: awaited 0, holds %x, waiting %llu us; last wake %lld us ago woke %d\n",
                            (unsigned long long)addr, c->p->pid, c->t ? c->t->tid : 0, now_value,
                            (unsigned long long)(t - w->since), last ? (long long)(t - last) : -1LL, last_woken);
                    futex_forget(c); return -11;
                }
                return BLOCK;
            }
            return 0;
        }
        uint32_t cur;
        if (!mm_read(mm, addr, &cur, 4)) return -14;
        if (cur != val) return -11;
        if (c->w[5]) {
            uint64_t t;
            if (!get_timeout(mm, c->w[5], &t)) return -14;
            if (op == 0) c->deadline = now_us() + t;
            else c->deadline = (c->w[3] & 256) ? now_us() + (t > realtime_us() ? t - realtime_us() : 0) : t;
            if (!c->deadline) c->deadline = 1;
        }
        struct fwait *w = calloc(1, sizeof(*w));
        if (!w) return -12;
        w->c = c; w->mm = mm; w->addr = addr; w->since = now_us();
        w->bitset = op == 9 ? (uint32_t)c->w[7] : 0xffffffffu;
        w->next = futex_waiters;
        futex_waiters = w;
        c->futex = w;
        return BLOCK;
    }
    if (op == 1 || op == 10) return futex_wake(mm, addr, (int)val, op == 10 ? (uint32_t)c->w[7] : 0xffffffffu);
    if (op == 3 || op == 4) { /* REQUEUE, CMP_REQUEUE */
        if (op == 4) {
            uint32_t cur;
            if (!mm_read(mm, addr, &cur, 4)) return -14;
            if (cur != (uint32_t)c->w[7]) return -11;
        }
        long woken = futex_wake(mm, addr, (int)val, 0xffffffffu);
        long moved = 0, limit = (long)c->w[5];
        for (struct fwait *w = futex_waiters; w && moved < limit; w = w->next)
            if (!w->woken && w->mm == mm && w->addr == addr) { w->addr = c->w[6]; ++moved; }
        return woken + moved;
    }
    return -38;
}

static long sys_wait4(struct call *c)
{
    struct proc *p = c->p;
    long pid = (long)c->w[2];
    int options = (int)c->w[4];
    for (struct child_wait **l = &p->dead_children; *l; l = &(*l)->next) {
        struct child_wait *w = *l;
        if (pid > 0 && w->pid != pid) continue;
        if (c->w[3]) mm_write(p->mm, c->w[3], &w->status, 4);
        int got = w->pid;
        *l = w->next;
        free(w);
        struct proc *z = proc_find(got);
        if (z) z->reaped = 1;
        return got;
    }
    int any = 0;
    for (struct proc *q = procs; q; q = q->next)
        if (q->ppid == p->pid && !q->zombie && (pid <= 0 || q->pid == pid)) any = 1;
    if (!any) return -10;
    if (options & 1) return 0;
    return BLOCK;
}

static long deliver_signal(struct proc *target, struct thread *t, int sig)
{
    if (sig == 0) return 0;
    if (sig < 1 || sig > 64) return -22;
    if (sig == 9) { proc_exit(target, 9); return 0; }
    if (!t) {
        for (struct thread *x = target->threads; x; x = x->next) if (!x->finished) { t = x; if (x->tid == target->pid) break; }
    }
    if (!t) return 0;
    t->pending_signals |= 1ULL << (sig - 1);
    static unsigned signals_logged;
    int interrupted = -1;
    /* interrupt a blocked call so the signal arrives now */
    for (struct pending *pp = pending_list; pp; pp = pp->next)
        if (pp->c->t == t) {
            if (call_signal_mask(pp->c) & (1ULL << (sig - 1))) break;
            if (ntsync_completed(pp->c)) break;
            interrupted = (int)pp->c->w[1];
            struct pending **l;
            for (l = &pending_list; *l != pp; l = &(*l)->next) ;
            *l = pp->next;
            struct call *bc = pp->c;
            futex_forget(bc);
            reply(bc, -4);
            ntsync_forget(bc); call_free(bc);
            pending_free(pp);
            break;
        }
    if (signals_logged < 2000) {
        ++signals_logged;
        LOG("[LX] signal %d to %d.%d interrupts %d\n", sig, target->pid, t->tid, interrupted);
    }
    changed();
    return 0;
}

/* ---- the system-call table ------------------------------------------------------------ */
/* A program is about to be examined by the Wine debugger: it crashed. Write
 * down what only this side knows, between two marker lines that
 * tools/bnet-lab.py crash collects: for every process its last exceptions
 * (fault address, page state, the file mapped at the pc and at the address),
 * and for the one that started the debugger the native stack of each thread
 * that waits in a call. Wine's own report (backtrace, registers, modules)
 * goes to the session log. */
static void crash_record(struct proc *starter, char **argv)
{
    static unsigned serial;
    char line[400]; int o = 0;
    for (char **v = argv; v && *v && o < (int)sizeof(line) - 2; ++v) o += snprintf(line + o, sizeof(line) - o, " %s", *v);
    LOG("[LX] CRASH BEGIN %u at %llu us: pid %d, child of %d, runs%s\n", ++serial, (unsigned long long)now_us(),
        starter->pid, starter->ppid, line);
    for (struct proc *q = procs; q; q = q->next) {
        if (q->zombie || !q->exceptions) continue;
        int crashed = q->pid == starter->ppid || q == starter->vfork_parent;
        LOG("[LX] CRASH process %d%s, %llu exceptions, %d threads: %s\n", q->pid, crashed ? " (started the debugger)" : "",
            (unsigned long long)q->exceptions, q->nthreads, q->cmd);
        uint64_t count = q->exceptions < 16 ? q->exceptions : 16;
        for (uint64_t i = q->exceptions - count; i < q->exceptions; ++i) {
            char at[96], on[96];
            maplog_name(q->mm, q->recent[i % 16].pc, at, sizeof(at));
            maplog_name(q->mm, q->recent[i % 16].far, on, sizeof(on));
            LOG("[LX] CRASH   tid %d esr %llx pc %s address %s %s\n", q->recent[i % 16].tid,
                (unsigned long long)q->recent[i % 16].esr, at, on, q->recent[i % 16].why);
        }
        if (!crashed) continue;
        for (struct pending *pp = pending_list; pp; pp = pp->next) {
            if (pp->c->p != q) continue;
            LOG("[LX] CRASH   tid %d waits in call %llu (%llx, %llx, %llx)\n", pp->c->t ? pp->c->t->tid : 0,
                (unsigned long long)pp->c->w[1], (unsigned long long)pp->c->w[2], (unsigned long long)pp->c->w[3],
                (unsigned long long)pp->c->w[4]);
            log_call_stack(pp->c);
        }
    }
    LOG("[LX] CRASH END %u\n", serial);
}
/* CLONE_CHILD_CLEARTID: a thread that ends clears the word and wakes one waiter. */
static void thread_clear_tid(struct mm *mm, struct thread *t)
{
    if (!t || !t->clear_tid) return;
    int zero = 0;
    mm_write(mm, t->clear_tid, &zero, 4);
    futex_wake(mm, t->clear_tid, 1, 0xffffffffu);
    t->clear_tid = 0;
}
long sys_dispatch(struct call *c)
{
    struct proc *p = c->p;
    struct mm *mm = p->mm;
    uint64_t *a = c->w + 2;
    long nr = (long)c->w[1];
    char path[MAX_PATH], path2[MAX_PATH];
    long rc;
    if ((trace_syscalls || (trace_from_pid && p->pid >= trace_from_pid)) && !c->retried)
        LOG("[LXSYS] %d/%d %ld(%llx,%llx,%llx,%llx,%llx,%llx)\n", p->pid, c->t ? c->t->tid : 0, nr,
            (unsigned long long)a[0], (unsigned long long)a[1], (unsigned long long)a[2], (unsigned long long)a[3],
            (unsigned long long)a[4], (unsigned long long)a[5]);
    switch (nr) {
    case 17: { /* getcwd */
        size_t l = strlen(p->cwd) + 1;
        if (a[1] < l) return -34;
        return mm_write(mm, a[0], p->cwd, l) ? (long)l : -14;
    }
    case 19: { /* eventfd2 */
        struct file *f = file_new(F_EVENTFD);
        f->counter = a[0];
        f->flags = 2 | ((a[1] & 04000) ? 04000 : 0);
        int fd = fd_alloc(p, 0, f, (a[1] & 02000000) != 0);
        if (fd < 0) file_put(f);
        return fd;
    }
    case 20: { /* epoll_create1 */
        struct file *f = file_new(F_EPOLL);
        f->ep = epoll_new();
        int fd = fd_alloc(p, 0, f, (a[0] & 02000000) != 0);
        if (fd < 0) file_put(f);
        return fd;
    }
    case 21: { /* epoll_ctl */
        struct file *ef = fd_get(p, (long)a[0]), *f = fd_get(p, (long)a[2]);
        if (!ef || ef->type != F_EPOLL || !f) return -9;
        uint32_t ev = 0; uint64_t data = 0;
        if ((int)a[1] != 2 && a[3]) {
            unsigned char e[16];
            if (!mm_read(mm, a[3], e, 16)) return -14;
            memcpy(&ev, e, 4); memcpy(&data, e + 8, 8);
        }
        return epoll_ctl_(ef->ep, (int)a[1], (int)a[2], f, ev, data);
    }
    case 22: { /* epoll_pwait */
        struct file *ef = fd_get(p, (long)a[0]);
        if (!ef || ef->type != F_EPOLL) return -9;
        int max = (int)a[2];
        if (max <= 0 || max > 1024) return -22;
        uint32_t ev[1024]; uint64_t data[1024];
        long n = epoll_collect(p, ef->ep, ev, data, max);
        if (!n) {
            long ms = (long)(int)a[3];
            if (epoll_cap_ms && (ms < 0 || ms > epoll_cap_ms)) ms = epoll_cap_ms; /* --epoll-cap-ms experiment */
            if (ms == 0 || (c->deadline && now_us() >= c->deadline)) return 0;
            if (!c->deadline && ms > 0) c->deadline = now_us() + (uint64_t)ms * 1000;
            return BLOCK;
        }
        unsigned char out[16 * 1024];
        memset(out, 0, (size_t)n * 16);
        for (long i = 0; i < n; ++i) { memcpy(out + i * 16, &ev[i], 4); memcpy(out + i * 16 + 8, &data[i], 8); }
        return mm_write(mm, a[1], out, (size_t)n * 16) ? n : -14;
    }
    case 23: { /* dup */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        int fd = fd_alloc(p, 0, file_get(f), 0);
        if (fd < 0) file_put(f);
        return fd;
    }
    case 24: { /* dup3 */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f || a[1] >= p->fd_limit) return -9;
        if (a[0] == a[1] || (a[2] & ~02000000ULL)) return -22;
        return fd_install(p, (unsigned)a[1], f, (a[2] & 02000000) != 0);
    }
    case 25: { /* fcntl */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        switch ((int)a[1]) {
        case 0: case 1030: {
            if (a[2] >= p->fd_limit) return -22;
            int fd = fd_alloc(p, (int)a[2], file_get(f), (int)a[1] == 1030);
            if (fd < 0) file_put(f);
            return fd;
        }
        case 1: return p->fds[a[0]].cloexec ? 1 : 0;
        case 2: p->fds[a[0]].cloexec = a[2] & 1; return 0;
        case 3: return f->flags & (3 | 02000 | 04000);
        case 4: f->flags = (f->flags & 3) | ((int)a[2] & (02000 | 04000)); return 0;
        case 5: case 36: { short t = 2; return mm_write(mm, a[2], &t, 2) ? 0 : -14; }
        case 6: case 7: case 37: case 38: return 0;
        case 1031: case 1032: return 65536;
        default: return 0;
        }
    }
    case 29: { /* ioctl */
        if (c->nt_wait) return ntsync_ioctl(c, NULL, (uint32_t)a[1], a[2]);
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        if (f->type == F_OSS) return oss_ioctl(f, mm, (uint32_t)a[1], a[2]);
        if (f->type == F_NTSYNC || f->type == F_NTOBJ)
            return ntsync_ioctl(c, f, (uint32_t)a[1], a[2]);
        switch (a[1]) {
        case 0x5421: { int on; if (!mm_read(mm, a[2], &on, 4)) return -14; if (on) f->flags |= 04000; else f->flags &= ~04000; return 0; }
        case 0x541b: {
            int n = 0;
            if (f->type == F_PIPE) n = (int)f->pipe->count;
            if (f->type == F_INET) { long r = net_fionread(f); if (r < 0) return r; n = (int)r; }
            return mm_write(mm, a[2], &n, 4) ? 0 : -14;
        }
        case 0x8910: case 0x8913: case 0x8915: case 0x8919: case 0x891b: case 0x8921: case 0x8927: case 0x8933: {
            if (f->type != F_INET && f->type != F_NETLINK && f->type != F_SOCK) return -25;
            unsigned char ifr[40];
            if (!mm_read(mm, a[2], ifr, 40)) return -14;
            rc = net_if_ioctl(a[1], ifr);
            if (!rc && !mm_write(mm, a[2], ifr, 40)) return -14;
            return rc;
        }
        case 0x5451: p->fds[a[0]].cloexec = 1; return 0;
        case 0x5450: p->fds[a[0]].cloexec = 0; return 0;
        default: return -25;
        }
    }
    case 32: return 0; /* flock */
    case 5: case 6: case 7: return -95; /* setxattr: EOPNOTSUPP */
    case 8: case 9: case 10: return -61; /* getxattr: ENODATA */
    case 11: case 12: case 13: return 0; /* listxattr */
    /* removexattr: no attributes are kept, as for setxattr. Wine clears a
     * file's DOS attributes this way when it copies one, and takes ENOTSUP
     * (EOPNOTSUPP) for "not on this file system"; ENOSYS was an error. */
    case 14: case 15: case 16: return -95;
    case 223: return 0; /* fadvise64: advice only */
    case 33: return -1; /* mknodat */
    case 34: if ((rc = read_path(c, a[1], path))) return rc; return fs_mkdirat(p, (int)a[0], path, (int)a[2]);
    case 35: if ((rc = read_path(c, a[1], path))) return rc; return fs_unlinkat(p, (int)a[0], path, (int)a[2]);
    case 36: /* symlinkat */
        if ((rc = read_path(c, a[0], path)) || (rc = read_path(c, a[2], path2))) return rc;
        return fs_symlinkat(p, path, (int)a[1], path2);
    case 37: return -1; /* linkat: EPERM */
    case 38: case 276: /* renameat, renameat2 */
        if ((rc = read_path(c, a[1], path)) || (rc = read_path(c, a[3], path2))) return rc;
        if (nr == 276 && (a[4] & 1)) { unsigned char st[128]; if (!fs_stat_path(p, (int)a[2], path2, 0x100, st)) return -17; }
        rc = fs_renameat(p, (int)a[0], path, (int)a[2], path2);
        if (rc) LOG("[LX] rename pid %d nr %d flags %llx %s -> %s = %ld\n", p->pid, nr, (unsigned long long)(nr == 276 ? a[4] : 0), path, path2, rc);
        return rc;
    case 43: case 44: { /* statfs, fstatfs */
        struct file *f = NULL;
        if (nr == 43) { if ((rc = read_path(c, a[0], path))) return rc; }
        else if (!(f = fd_get(p, (long)a[0]))) return -9;
        uint64_t s[15];
        if ((rc = fs_statfs(p, f, nr == 43 ? path : NULL, s))) return rc;
        return mm_write(mm, a[1], s, 120) ? 0 : -14;
    }
    case 46: { struct file *f = fd_get(p, (long)a[0]); if (!f) return -9; return fs_truncate(f, a[1]); }
    case 47: return 0; /* fallocate */
    case 48: case 439: if ((rc = read_path(c, a[1], path))) return rc; return fs_faccessat(p, (int)a[0], path, (int)a[2]);
    case 49: { /* chdir */
        if ((rc = read_path(c, a[0], path))) return rc;
        char lp[MAX_PATH]; unsigned char st[128];
        if ((rc = path_resolve(p, -100, path, lp, 1))) return rc;
        if ((rc = fs_stat_path(p, -100, lp, 0, st))) return rc;
        strcpy(p->cwd, lp);
        return 0;
    }
    case 50: { struct file *f = fd_get(p, (long)a[0]); if (!f) return -9; if (f->type != F_DIR && f->type != F_PROCDIR) return -20; strcpy(p->cwd, f->path); return 0; }
    case 52: { /* fchmod */
        struct file *f = fd_get(p, (long)a[0]);
        return f ? fs_chmod(p, 0, NULL, f, (unsigned)a[1]) : -9;
    }
    case 53: { /* fchmodat */
        if ((rc = read_path(c, a[1], path))) return rc;
        return fs_chmod(p, (int)a[0], path, NULL, (unsigned)a[2]);
    }
    case 54: case 55: return 0; /* fchownat, fchown */
    case 88: { /* utimensat(dirfd, path or NULL for the descriptor itself, times, flags) */
        int64_t times[4];
        if (a[2] && !mm_read(mm, a[2], times, sizeof(times))) return -14;
        if (!a[1]) {
            struct file *f = fd_get(p, (long)(int)a[0]);
            return f ? fs_utimens(p, 0, NULL, f, a[2] ? times : NULL) : -9;
        }
        if ((rc = read_path(c, a[1], path))) return rc;
        return fs_utimens(p, (int)a[0], path, NULL, a[2] ? times : NULL);
    }
    case 56: { /* openat */
        if ((rc = read_path(c, a[1], path))) return rc;
        struct file *f;
        uint64_t t0 = profile_now();
        rc = fs_openat(p, (int)a[0], path, (int)a[2], (int)a[3], &f);
        if (t0) profile_slow(now_us() - t0, 56, p->pid, path);
        if (rc) return rc;
        int fd = fd_alloc(p, 0, f, (a[2] & 02000000) != 0);
        if (fd < 0) file_put(f);
        return fd;
    }
    case 57: if (!fd_get(p, (long)a[0])) return -9; fd_close(p, (int)a[0]); return 0;
    case 59: { /* pipe2 */
        struct pipebuf *b = pipe_new();
        if (!b) return -12;
        struct file *r = file_new(F_PIPE), *w = file_new(F_PIPE);
        r->pipe = w->pipe = b; b->refs = 2; b->readers = 1; b->writers = 1;
        w->pipe_write = 1;
        r->flags = 0 | ((a[1] & 04000) ? 04000 : 0);
        w->flags = 1 | ((a[1] & 04000) ? 04000 : 0);
        int ce = (a[1] & 02000000) != 0;
        int fr = fd_alloc(p, 0, r, ce), fw = fr >= 0 ? fd_alloc(p, 0, w, ce) : -24;
        if (fw < 0) { if (fr >= 0) fd_close(p, fr); else file_put(r); file_put(w); return -24; }
        int v[2] = {fr, fw};
        return mm_write(mm, a[0], v, 8) ? 0 : -14;
    }
    case 61: {
        struct file *f = fd_get(p, (long)a[0]); if (!f) return -9;
        uint64_t start = profile_now();
        long result = fs_getdents(p, f, a[1], a[2]);
        if (start) profile_directory(p->pid, f->path, now_us() - start);
        return result;
    }
    case 62: { struct file *f = fd_get(p, (long)a[0]); if (!f) return -9; return fs_lseek(f, (int64_t)a[1], (int)a[2]); }
    case 63: { long r = sys_rw(c, (long)a[0], a[1], a[2], 0, NULL); if (r == 64) wine_reply_note(c, a[1]); return r; }
    case 64: return sys_rw(c, (long)a[0], a[1], a[2], 1, NULL);
    case 65: return sys_rwv(c, (long)a[0], a[1], (long)a[2], 0, NULL);
    case 66: return sys_rwv(c, (long)a[0], a[1], (long)a[2], 1, NULL);
    case 67: { uint64_t pos = a[3]; return sys_rw(c, (long)a[0], a[1], a[2], 0, &pos); }
    case 68: { uint64_t pos = a[3]; return sys_rw(c, (long)a[0], a[1], a[2], 1, &pos); }
    case 69: { uint64_t pos = a[3]; return sys_rwv(c, (long)a[0], a[1], (long)a[2], 0, &pos); }
    case 70: { uint64_t pos = a[3]; return sys_rwv(c, (long)a[0], a[1], (long)a[2], 1, &pos); }
    case 71: { /* sendfile */
        struct file *out = fd_get(p, (long)a[0]), *in = fd_get(p, (long)a[1]);
        if (!out || !in) return -9;
        size_t n = a[3] > (1u << 20) ? (1u << 20) : a[3];
        unsigned char *b = scratch(SCR_IO, n);
        uint64_t pos = 0;
        if (a[2]) mm_read(mm, a[2], &pos, 8);
        long r = fs_read(in, b, n, a[2] ? &pos : NULL);
        if (r > 0) r = rw_file(c, out, 1, b, (size_t)r, NULL);
        if (r > 0 && a[2]) mm_write(mm, a[2], &pos, 8);
        
        return r;
    }
    case 73: return sys_poll(c, a[0], a[1], a[2], 0, 0); /* ppoll */
    case 72: return sys_pselect(c, a[0], a[1], a[2], a[3], a[4]); /* pselect6 */
    case 78: { /* readlinkat */
        if ((rc = read_path(c, a[1], path))) return rc;
        char out[MAX_PATH];
        rc = fs_readlinkat(p, (int)a[0], path, out, sizeof(out));
        if (rc < 0) return rc;
        size_t n = (size_t)rc < a[3] ? (size_t)rc : a[3];
        return mm_write(mm, a[2], out, n) ? (long)n : -14;
    }
    case 79: { /* newfstatat */
        unsigned char st[128];
        if (a[1] && (rc = read_path(c, a[1], path))) return rc;
        if (!a[1]) path[0] = 0;
        if ((rc = fs_stat_path(p, (int)a[0], path, (int)a[3], st))) return rc;
        return mm_write(mm, a[2], st, 128) ? 0 : -14;
    }
    case 80: {
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        unsigned char st[128];
        if ((rc = fs_fstat(f, st))) return rc;
        return mm_write(mm, a[1], st, 128) ? 0 : -14;
    }
    case 81: /* sync has no error return */
        for (struct shmap *s = shmaps; s; s = s->next) {
            shmap_flush(s);
            if (s->f->native >= 0) fsync(s->f->native);
        }
        return 0;
    case 82: case 83: { /* fsync, fdatasync */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        if (f->type == F_MEM) return 0;
        if (f->type != F_DISK && f->type != F_DIR) return -22;
        return shmap_sync_file(f);
    }
    case 93: { /* exit */
        struct thread *t = c->t;
        thread_clear_tid(mm, t);
        int live = 0;
        for (struct thread *x = p->threads; x; x = x->next) if (x != t && !x->finished) ++live;
        if (!live) proc_exit(p, ((int)a[0] & 0xff) << 8);
        c->w[1] = EXIT_THREAD;
        return 0;
    }
    case 94: proc_exit(p, ((int)a[0] & 0xff) << 8); c->w[1] = EXIT_THREAD; return 0;
    case 96: c->t->clear_tid = a[0]; return c->t->tid;
    case 98: return sys_futex(c);
    case 99: return 0; /* set_robust_list */
    case 101: case 115: { /* nanosleep, clock_nanosleep */
        uint64_t req = nr == 101 ? a[0] : a[2];
        if (c->retried) return (c->deadline && now_us() >= c->deadline) ? 0 : BLOCK;
        uint64_t t;
        if (!get_timeout(mm, req, &t)) return -14;
        if (nr == 115 && (a[1] & 1)) { /* TIMER_ABSTIME */
            uint64_t base = a[0] == 0 ? realtime_us() : now_us();
            t = t > base ? t - base : 0;
        }
        if (!t) return 0;
        c->deadline = now_us() + t;
        return BLOCK;
    }
    case 113: { /* clock_gettime; optional counter anchor for libc's fast path */
        uint64_t before = clock_counter_enabled ? clock_counter() : 0;
        uint64_t us = a[0] == 0 || a[0] == 5 ? realtime_us() : now_us();
        uint64_t after = clock_counter_enabled ? clock_counter() : 0;
        long result = put_ts(mm, a[1], us);
        /* An interrupted sample must not install an inaccurate time origin.
         * The anchor deliberately uses the counter AFTER GetUpTime, so the
         * interpolated result cannot run ahead of that native clock. */
        if (!result && clock_counter_enabled && clock_counter_frequency >= 100000 &&
            after >= before && after - before <= clock_counter_frequency / 100000) {
            c->w[8] = CLOCK_COUNTER_REPLY;
            c->w[9] = clock_counter_frequency;
            c->w[10] = after;
            c->w[11] = us;
            c->w[12] = a[0];
            c->w[13] = after - before;
        }
        return result;
    }
    case 114: return a[1] ? put_ts(mm, a[1], 1) : 0;
    case 122: return 0;
    case 123: { /* sched_getaffinity: every CPU the kernel runs, as /sys/devices/system/cpu says */
        uint64_t m = host_ncpu >= 64 ? ~0ULL : (1ULL << host_ncpu) - 1; size_t n = a[1] < 8 ? a[1] : 8;
        return mm_write(mm, a[2], &m, n) ? 8 : -14; }
    case 124: return 0; /* served caller yields after releasing controller ownership */
    case 129: { /* kill */
        long pid = (long)a[0];
        if (pid <= 0) pid = p->pid;
        struct proc *q = proc_find((int)pid);
        if (!q || q->zombie) return -3;
        return deliver_signal(q, NULL, (int)a[1]);
    }
    case 130: case 131: { /* tkill, tgkill */
        int tid = (int)(nr == 130 ? a[0] : a[1]), sig = (int)(nr == 130 ? a[1] : a[2]);
        struct thread *t = thread_by_tid(tid);
        if (!t || !t->p) return -3;
        return deliver_signal(t->p, t, sig);
    }
    case 153: return (long)(now_us() / 10000);
    case 154: return 0; /* setpgid */
    case 155: return p->pgid;
    case 156: return p->pid;
    case 157: p->pgid = p->pid; return p->pid; /* setsid */
    case 160: { /* uname */
        char u[6 * 65];
        memset(u, 0, sizeof(u));
        strcpy(u, "Linux"); strcpy(u + 65, "aros"); strcpy(u + 130, "6.1.0-pomaros");
        strcpy(u + 195, "#1 SMP"); strcpy(u + 260, "aarch64");
        return mm_write(mm, a[0], u, sizeof(u)) ? 0 : -14;
    }
    case 163: case 164: case 261: { /* getrlimit, setrlimit, prlimit64 */
        int res = (int)(nr == 261 ? a[1] : a[0]);
        if (res < 0 || res >= 16) return -22;
        struct proc *target = p;
        if (nr == 261 && a[0]) {
            target = proc_find((int)a[0]);
            if (a[0] > INT32_MAX || !target || target->zombie) return -3;
        }
        uint64_t in = nr == 164 ? a[1] : nr == 261 ? a[2] : 0;
        uint64_t out = nr == 163 ? a[1] : nr == 261 ? a[3] : 0;
        if ((nr == 163 && !out) || (nr == 164 && !in)) return -14;
        uint64_t next[2], lim[2] = {UINT64_MAX, UINT64_MAX};
        if (in && !mm_read(mm, in, next, sizeof(next))) return -14;
        if (in && next[0] > next[1]) return -22;
        if (res == 7) {
            lim[0] = target->fd_limit; lim[1] = target->fd_max;
            if (in && (next[1] > MAX_FDS || next[1] > target->fd_max)) return -1;
        }
        if (res == 3) lim[0] = 8 << 20;
        if (out && !mm_write(mm, out, lim, sizeof(lim))) return -14;
        if (in && res == 7) return fd_set_limits(target, next[0], next[1]);
        return 0;
    }
    case 140: case 141: return 0; /* setpriority, getpriority */
    /* No Linux resource accounting is exposed yet. Fabricated zero switch
     * counters make Wine's NtYieldExecution report NO_YIELD_PERFORMED even
     * when the native scheduler ran another task. Let callers use their
     * unsupported-accounting fallback instead of returning false data. */
    case 165: return -38; /* getrusage: ENOSYS */
    case 166: { unsigned old = p->umask; p->umask = (unsigned)a[0] & 0777; return old; }
    case 167: return 0; /* prctl */
    case 168: { unsigned z = 0; if (a[0]) mm_write(mm, a[0], &z, 4); if (a[1]) mm_write(mm, a[1], &z, 4); return 0; }
    case 169: { uint64_t us = realtime_us(); int64_t tv[2] = {(int64_t)(us / 1000000), (int64_t)(us % 1000000)}; return a[0] && !mm_write(mm, a[0], tv, 16) ? -14 : 0; }
    case 172: return p->pid;
    case 173: return p->ppid;
    case 174: case 175: case 176: case 177: return 1000;
    case 178: return c->t->tid;
    case 179: {
        unsigned char s[112] = {0};
        uint64_t up = now_us() / 1000000, total = (uint64_t)AvailMem(MEMF_TOTAL), fr = (uint64_t)AvailMem(MEMF_ANY); uint16_t procsn = 50; uint32_t unit = 1;
        memcpy(s, &up, 8); memcpy(s + 32, &total, 8); memcpy(s + 40, &fr, 8); memcpy(s + 80, &procsn, 2); memcpy(s + 104, &unit, 4);
        return mm_write(mm, a[0], s, 112) ? 0 : -14;
    }
    case 198: { /* socket */
        struct file *f;
        if ((rc = (a[0] == 2 || a[0] == 10) ? net_socket((int)a[0], (int)a[1], (int)a[2], &f) :
                  a[0] == 16 ? net_netlink_socket((int)a[1], (int)a[2], &f) : sock_socket((int)a[0], (int)a[1], &f))) return rc;
        int fd = fd_alloc(p, 0, f, (a[1] & 02000000) != 0);
        if (fd < 0) file_put(f);
        return fd;
    }
    case 199: { /* socketpair */
        if (a[0] != 1) return -97;
        struct file *x, *y;
        if ((rc = sock_pair((int)a[1], &x, &y))) return rc;
        int ce = (a[1] & 02000000) != 0;
        int fx = fd_alloc(p, 0, x, ce), fy = fx >= 0 ? fd_alloc(p, 0, y, ce) : -24;
        if (fy < 0) { if (fx >= 0) fd_close(p, fx); else file_put(x); file_put(y); return -24; }
        int v[2] = {fx, fy};
        return mm_write(mm, a[3], v, 8) ? 0 : -14;
    }
    case 200: case 203: { /* bind, connect */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        if (f->type == F_NETLINK) return 0;
        if (f->type == F_INET) {
            unsigned char sa[28] = {0};
            size_t sl = a[2] < sizeof(sa) ? (size_t)a[2] : sizeof(sa);
            if (sl < 8 || !mm_read(mm, a[1], sa, sl)) return -14;
            return nr == 200 ? net_bind(f, sa, sl) : net_connect(f, sa, sl);
        }
        if (f->type != F_SOCK) return -88;
        if ((rc = read_sockaddr(c, a[1], a[2], path))) return rc;
        return nr == 200 ? sock_bind(p, f, path) : sock_connect(p, f, path);
    }
    case 201: { struct file *f = fd_get(p, (long)a[0]); if (!f) return -9; if (f->type == F_INET) return net_listen(f, (int)a[1]); if (f->type != F_SOCK) return -88; return sock_listen(f); }
    case 202: case 242: { /* accept, accept4 */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        struct file *nf;
        if (f->type == F_INET) {
            unsigned char peer[28]; uint32_t pl = 0, cap;
            if ((rc = net_accept(f, &nf, peer, &pl))) return rc;
            if (nr == 242 && (a[3] & 04000)) nf->flags |= 04000;
            int fd = fd_alloc(p, 0, nf, nr == 242 && (a[3] & 02000000));
            if (fd < 0) { file_put(nf); return fd; }
            if (a[1] && a[2] && mm_read(mm, a[2], &cap, 4)) { mm_write(mm, a[1], peer, cap < pl ? cap : pl); mm_write(mm, a[2], &pl, 4); }
            return fd;
        }
        if (f->type != F_SOCK) return -88;
        if ((rc = sock_accept(f, &nf))) return rc;
        if (nr == 242 && (a[3] & 04000)) nf->flags |= 04000;
        int fd = fd_alloc(p, 0, nf, nr == 242 && (a[3] & 02000000));
        if (fd < 0) { file_put(nf); return fd; }
        write_sockaddr(c, a[1], a[2], "");
        return fd;
    }
    case 204: case 205: {
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        if (f->type == F_NETLINK) {
            uint32_t sa[3] = {16, (uint32_t)p->pid, 0}, l = 12, cap;
            if (!mm_read(mm, a[2], &cap, 4)) return -14;
            mm_write(mm, a[1], sa, cap < l ? cap : l);
            return mm_write(mm, a[2], &l, 4) ? 0 : -14;
        }
        if (f->type == F_INET) {
            unsigned char sa[28]; uint32_t l = 0, cap;
            if ((rc = net_name(f, nr == 205, sa, &l))) return rc;
            if (!mm_read(mm, a[2], &cap, 4)) return -14;
            mm_write(mm, a[1], sa, cap < l ? cap : l);
            return mm_write(mm, a[2], &l, 4) ? 0 : -14;
        }
        if (f->type != F_SOCK) return -88;
        return write_sockaddr(c, a[1], a[2], sock_name(f->sock, nr == 205));
    }
    case 206: { /* sendto */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        if (f->type == F_NETLINK) {
            size_t n = a[2] > 65536 ? 65536 : a[2];
            unsigned char *b = scratch(SCR_IO, n);
            if (n && !mm_read(mm, a[1], b, n)) return -14;
            return net_netlink_send(f, b, n, (uint32_t)p->pid);
        }
        if (f->type == F_INET) {
            size_t n = a[2] > (4u << 20) ? (4u << 20) : a[2];
            unsigned char *b = scratch(SCR_IO, n), sa[28] = {0};
            if (n && !mm_read(mm, a[1], b, n)) return -14;
            size_t sl = a[5] < sizeof(sa) ? (size_t)a[5] : sizeof(sa);
            if (a[4] && (sl < 8 || !mm_read(mm, a[4], sa, sl))) return -14;
            return net_send(f, b, n, (int)a[3], a[4] ? sa : NULL, a[4] ? sl : 0);
        }
        if (f->type != F_SOCK) return -88;
        size_t n = a[2] > (4u << 20) ? (4u << 20) : a[2];
        unsigned char *b = scratch(SCR_IO, n);
        if (n && !mm_read(mm, a[1], b, n)) {  return -14; }
        rc = sock_sendmsg(p, f, b, n, NULL, 0);
        if (rc == BLOCK && (a[3] & 0x40)) rc = -11;
        
        return rc;
    }
    case 207: { /* recvfrom */
        struct file *f = fd_get(p, (long)a[0]);
        if (!f) return -9;
        if (f->type == F_NETLINK) {
            size_t n = a[2] > (4u << 20) ? (4u << 20) : a[2];
            unsigned char *b = scratch(SCR_IO, n);
            int save = f->flags;
            if (a[3] & 0x40) f->flags |= 04000;
            rc = net_netlink_recv(f, b, n, a[3] & 2);
            f->flags = save;
            if (rc > 0 && !mm_write(mm, a[1], b, (size_t)rc)) return -14;
            if (rc >= 0 && a[4] && a[5]) { uint32_t sa[3] = {16, 0, 0}, l = 12, cap; if (mm_read(mm, a[5], &cap, 4)) { mm_write(mm, a[4], sa, cap < l ? cap : l); mm_write(mm, a[5], &l, 4); } }
            return rc;
        }
        if (f->type == F_INET) {
            size_t n = a[2] > (4u << 20) ? (4u << 20) : a[2];
            unsigned char *b = scratch(SCR_IO, n), sa[28]; uint32_t sl = 0, cap;
            rc = net_recv(f, b, n, (int)a[3], a[4] ? sa : NULL, &sl);
            if (rc > 0 && !mm_write(mm, a[1], b, (size_t)rc)) return -14;
            if (rc >= 0 && a[4] && a[5] && mm_read(mm, a[5], &cap, 4)) { mm_write(mm, a[4], sa, cap < sl ? cap : sl); mm_write(mm, a[5], &sl, 4); }
            return rc;
        }
        if (f->type != F_SOCK) return -88;
        size_t n = a[2] > (4u << 20) ? (4u << 20) : a[2];
        unsigned char *b = scratch(SCR_IO, n);
        struct file **fds; int nfds;
        int save = f->flags;
        if (a[3] & 0x40) f->flags |= 04000;
        rc = sock_recvmsg(p, f, b, n, a[3] & 2, &fds, &nfds);
        f->flags = save;
        for (int i = 0; i < nfds; ++i) file_put(fds[i]);
        free(fds);
        if (rc > 0 && !mm_write(mm, a[1], b, (size_t)rc)) rc = -14;
        
        return rc;
    }
    case 208: { /* setsockopt */
        struct file *f = fd_get(p, (long)a[0]);
        if (f && f->type == F_INET) {
            unsigned char v[16] = {0};
            uint32_t l = a[4] < 16 ? (uint32_t)a[4] : 16;
            if (l && !mm_read(mm, a[3], v, l)) return -14;
            return net_setsockopt(f, (int)a[1], (int)a[2], v, l);
        }
        return 0;
    }
    case 209: { /* getsockopt */
        int level = (int)a[1], opt = (int)a[2];
        uint32_t len;
        if (!mm_read(mm, a[4], &len, 4)) return -14;
        {
            struct file *f = fd_get(p, (long)a[0]);
            if (f && f->type == F_INET) {
                unsigned char v[16]; uint32_t l = 0;
                if ((rc = net_getsockopt(f, level, opt, v, &l))) return rc;
                mm_write(mm, a[3], v, len < l ? len : l);
                return mm_write(mm, a[4], &l, 4) ? 0 : -14;
            }
        }
        if (level == 1 && opt == 17) { /* SO_PEERCRED */
            int cred[3] = {p->pid, 1000, 1000};
            mm_write(mm, a[3], cred, len < 12 ? len : 12);
            len = 12;
        } else {
            int v = 0;
            if (level == 1 && opt == 3) { struct file *f = fd_get(p, (long)a[0]); v = f && f->sock ? 1 : 0; }
            if (level == 1 && (opt == 7 || opt == 8)) v = 65536;
            mm_write(mm, a[3], &v, len < 4 ? len : 4);
            len = 4;
        }
        mm_write(mm, a[4], &len, 4);
        return 0;
    }
    case 210: { struct file *f = fd_get(p, (long)a[0]); if (!f) return -9; if (f->type == F_INET) return net_shutdown(f, (int)a[1]); if (f->type != F_SOCK) return -88; return sock_shutdown(f, (int)a[1]); }
    case 211: return sys_sendmsg(c, (long)a[0], a[1], (int)a[2]);
    case 212: return sys_recvmsg(c, (long)a[0], a[1], (int)a[2]);
    case 214: return mm_brk(mm, a[0]);
    case 215:
        shmap_sync(mm, a[0], a[0] + a[1], 1);
        rc = mm_munmap(mm, a[0], a[1]);
        /* Word 8: a detached thread unmaps its own stack and ends here. It is
         * as dead as one that calls exit: the C library's thread-list lock is
         * its clear-tid word, and the next thread to start or end waits on it. */
        if (c->w[8] == 1) { thread_clear_tid(mm, c->t); c->w[1] = EXIT_THREAD; }
        return rc;
    case 216: return -12; /* mremap */
    case 220: return do_clone(c);
    case 221: { /* execve */
        if ((rc = read_path(c, a[0], path))) return rc;
        char **argv = read_vector(mm, a[1]), **envp = read_vector(mm, a[2]);
        for (char **v = argv; v && *v; ++v)
            if (strstr(*v, "winedbg")) { crash_record(p, argv); break; }
        rc = do_execve(c, path, argv, envp);
        free_vector(argv);
        free_vector(envp);
        if (!rc) c->w[1] = EXIT_THREAD;
        return rc;
    }
    case 222: { /* mmap */
        uint64_t addr = a[0], len = a[1], off = a[5];
        int prot = (int)a[2], flags = (int)a[3];
        long fd = (long)(int)a[4];
        /* Check before MAP_FIXED can replace an existing file or anonymous
         * mapping. A lazy reservation must not promise a forbidden access. */
        if (len && host_denies_protection(prot)) return -13; /* EACCES */
        if (flags & 0x20) {
            if (flags & 1) { /* shared anonymous: backed by a memory file so fork shares it */
                struct memfile *m = memfile_new();
                if (!m || !memfile_resize(m, len)) return -12;
                rc = mm_mmap(mm, addr, len, prot, flags, m, 0);
                memfile_put(m);
                return rc;
            }
            uint64_t t0 = profile_now();
            rc = mm_mmap(mm, addr, len, prot, flags, NULL, 0);
            profile_detail(PD_MAP_ANON, t0);
            return rc;
        }
        uint64_t t0 = profile_now();
        struct file *f = fd_get(p, fd);
        if (!f) return -9;
        /* Linux keeps an unwritten MAP_PRIVATE page coherent with its file, and
         * Wine's read-only section views rely on it: memory files are mapped
         * as views of the same pages, private or shared. */
        if (f->type == F_DMA || (f->type == F_MEM && !(prot & 4) && !(off & (PAGE - 1)))) {
            rc = mm_mmap(mm, addr, len, prot, flags, f->mf, off);
            if (rc >= 0) maplog_add(mm, (uint64_t)rc, len, off, f->path);
            profile_detail(PD_MAP_MEMFILE, t0);
            return rc;
        }
        if (f->type != F_MEM && f->type != F_DISK && f->type != F_ZERO) return -19;
        if (f->type == F_DISK && (flags & 1) && !(prot & 4)) {
            rc = shmap_map(mm, addr, len, prot, flags, f, off);
            if (rc >= 0) maplog_add(mm, (uint64_t)rc, len, off, f->path);
            profile_detail(PD_MAP_SHARED, t0);
            if (t0) profile_slow(now_us() - t0, 222, p->pid, f->path);
            return rc;
        }
        if (flags & 0x10) shmap_sync(mm, addr, addr + len, 1); /* MAP_FIXED replaces older views */
        rc = mm_mmap(mm, addr, len, 3, flags & ~1, NULL, 0);
        if (rc < 0) return rc;
        uint64_t base = (uint64_t)rc;
        if (f->type != F_ZERO) {
            unsigned char *b = scratch(SCR_MAP, 1 << 20);
            for (uint64_t o = 0; o < len; o += 1 << 20) {
                size_t k = len - o < (1u << 20) ? (size_t)(len - o) : (1u << 20);
                uint64_t pos = off + o;
                long got = fs_read(f, b, k, &pos);
                if (got <= 0) break;
                if (!mm_write(mm, base + o, b, (size_t)got)) {  mm_munmap(mm, base, len); return -14; }
                if ((size_t)got < k) break;
            }
            
        }
        if (prot != 3) {
            long r2 = mm_mprotect(mm, base, len, prot);
            if (r2 < 0) { mm_munmap(mm, base, len); return r2; }
        }
        /* Publish only initialized views. fs_read overlays registered views;
         * registering earlier makes this view's zero pages hide the disk data. */
        if ((flags & 1) && f->type == F_DISK) shmap_add(mm, base, len, off, f, prot, f->path);
        maplog_add(mm, base, len, off, f->path);
        profile_detail(PD_MAP_PRIVATE, t0);
        if (t0) profile_slow(now_us() - t0, 222, p->pid, f->path);
        return (long)base;
    }
    case 226: return mm_mprotect(mm, a[0], a[1], (int)a[2]);
    case 227: return shmap_sync(mm, a[0], a[0] + a[1], 0) ? 0 : -5; /* msync */
    case 232: return 0; /* mincore */
    case 233: /* MADV_POPULATE_READ / MADV_POPULATE_WRITE */
        if (a[2] == 22 || a[2] == 23) return mm_populate(mm, a[0], a[1], a[2] == 23);
        return 0;
    case 260: return sys_wait4(c);
    case 270: case 271: return sys_process_vm(c, nr == 271);
    case 278: { /* getrandom */
        if (a[2] & ~3ULL) return -22; /* GRND_NONBLOCK | GRND_RANDOM */
        size_t n = a[1] > 65536 ? 65536 : a[1];
        unsigned char b[65536];
        struct file r = {.type = F_RANDOM};
        long got = fs_read(&r, b, n, NULL);
        if (got <= 0) return got;
        return mm_write(mm, a[0], b, (size_t)got) ? got : -14;
    }
    case 279: { /* memfd_create */
        struct file *f = file_new(F_MEM);
        f->mf = memfile_new();
        f->flags = 2;
        f->ino = (uintptr_t)f->mf;
        if (a[0] && mm_string(mm, a[0], path, 200)) snprintf(f->path, sizeof(f->path), "/memfd:%s", path);
        int fd = fd_alloc(p, 0, f, (a[1] & 1) != 0);
        if (fd < 0) file_put(f);
        return fd;
    }
    case 283: return 0; /* membarrier */
    case 291: case 293: case 435: return -38; /* statx, rseq, clone3 */
    case 0x10001: { /* a synchronous exception this thread took (esr, far, pc) */
        char why[160] = "";
        uint64_t far = a[1];
        if (((a[0] >> 26) & 0x38) == 0x20 && p->mm) mm_describe(p->mm, far, why, sizeof(why));
        unsigned slot = (unsigned)(p->exceptions % 16);
        p->recent[slot].esr = a[0]; p->recent[slot].far = far; p->recent[slot].pc = a[2]; p->recent[slot].tid = c->t->tid;
        snprintf(p->recent[slot].why, sizeof(p->recent[slot].why), "%s", why);
        if (p->exceptions++ < 64) {
            LOG("[LX] pid %d tid %d exception esr %llx far %llx pc %llx %s\n", p->pid, c->t->tid,
                (unsigned long long)a[0], (unsigned long long)far, (unsigned long long)a[2], why);
        }
        return 0;
    }
    case 0x10002: { /* libc: a fetch from a non-executable page (far) */
        int granted = p->mm ? mm_exec_grant(p->mm, a[0]) : 0;
        if (granted != 2) return granted;
        /* The page has execution and the fetch still faulted: this thread
         * is in its JIT write state and the kernel did not switch it back.
         * A served call runs on the thread's own task, so the task can
         * leave the write state itself. The same fetch failing again right
         * after is a real fault. */
        static uint64_t resyncs;
        if (!served_mode || !serving || serving != c->t) return 0;
        if (c->t->exec_resync_at == a[0] && ++c->t->exec_resync_count > 2) {
            LOG("[LX] pid %d tid %d fetch at %llx still faults after the JIT state was restored\n",
                p->pid, c->t->tid, (unsigned long long)a[0]);
            return 0;
        }
        if (c->t->exec_resync_at != a[0]) { c->t->exec_resync_at = a[0]; c->t->exec_resync_count = 0; }
        AROSAppleJitWriteProtect(0);
        ++resyncs;
        if ((resyncs & (resyncs - 1)) == 0)
            LOG("[LX] pid %d tid %d JIT execute state restored at %llx, %llu so far\n",
                p->pid, c->t->tid, (unsigned long long)a[0], (unsigned long long)resyncs);
        return 1;
    }
    case 0x10000:
        LOG("[LX] pid %d tid %d fatal signal %llu pc %llx far %llx\n", p->pid, c->t->tid,
            (unsigned long long)a[0], (unsigned long long)a[1], (unsigned long long)a[2]);
        return 0;
    default:
        LOG("[LX] pid %d unsupported syscall %ld (%llx, %llx, %llx)\n", p->pid, nr,
            (unsigned long long)a[0], (unsigned long long)a[1], (unsigned long long)a[2]);
        return -38;
    }
}

/* ---- the service loop ------------------------------------------------------------------ */
/* Where the controller's time goes, per report interval. */
static int profile_enabled = 1;
static uint64_t profile_now(void) { return profile_enabled ? now_us() : 0; }
static uint64_t prof_nr_us[512], prof_nr_n[512];
static uint64_t prof_retry_us[512], prof_retry_n[512];
static uint64_t prof_fault_us, prof_fault_n;
enum { PH_TAKE, PH_DISPLAY, PH_LOG, PH_RETRY, PH_REAP, PH_SWITCH, PH_COUNT };
static uint64_t prof_phase_us[PH_COUNT];
static const char *const phase_name[PH_COUNT] = {"take+handle", "display", "log", "retry", "reap", "switch"};
static void profile_report(uint64_t interval_us)
{
    char line[400];
    int n = snprintf(line, sizeof(line), "[LX] time/%llums:", (unsigned long long)(interval_us / 1000));
    for (int i = 0; i < PH_COUNT; ++i)
        n += snprintf(line + n, sizeof(line) - n, " %s %llu", phase_name[i], (unsigned long long)(prof_phase_us[i] / 1000));
    LOG("%s\n", line);
    LOG("[LX] API wall ms(count): take %llu(%llu) complete %llu(%llu) wake %llu(%llu)\n",
        (unsigned long long)(prof_api_us[API_TAKE] / 1000), (unsigned long long)prof_api_n[API_TAKE],
        (unsigned long long)(prof_api_us[API_COMPLETE] / 1000), (unsigned long long)prof_api_n[API_COMPLETE],
        (unsigned long long)(prof_api_us[API_WAKE] / 1000), (unsigned long long)prof_api_n[API_WAKE]);
    memset(prof_api_us, 0, sizeof(prof_api_us)); memset(prof_api_n, 0, sizeof(prof_api_n));
    n = snprintf(line, sizeof(line), "[LX] syscalls ms(count):");
    for (int k = 0; k < 8; ++k) {
        int best = -1;
        for (int i = 0; i < 512; ++i) if (prof_nr_us[i] && (best < 0 || prof_nr_us[i] > prof_nr_us[best])) best = i;
        if (best < 0) break;
        n += snprintf(line + n, sizeof(line) - n, " %d:%llu(%llu)", best, (unsigned long long)(prof_nr_us[best] / 1000),
            (unsigned long long)prof_nr_n[best]);
        prof_nr_us[best] = 0;
    }
    LOG("%s\n", line);
    memset(prof_nr_us, 0, sizeof(prof_nr_us)); memset(prof_nr_n, 0, sizeof(prof_nr_n));
    n = snprintf(line, sizeof(line), "[LX] retry ms(count):");
    for (int k = 0; k < 8; ++k) {
        int best = -1;
        for (int i = 0; i < 512; ++i) if (prof_retry_us[i] && (best < 0 || prof_retry_us[i] > prof_retry_us[best])) best = i;
        if (best < 0) break;
        n += snprintf(line + n, sizeof(line) - n, " %d:%llu(%llu)", best, (unsigned long long)(prof_retry_us[best] / 1000),
                      (unsigned long long)prof_retry_n[best]);
        prof_retry_us[best] = 0;
    }
    LOG("%s\n", line);
    memset(prof_retry_us, 0, sizeof(prof_retry_us)); memset(prof_retry_n, 0, sizeof(prof_retry_n));
    for (int w = 0; w < 2; ++w) {
        n = snprintf(line, sizeof(line), "[LX] %s ms(count):", w ? "write" : "read");
        for (int i = 0; i < PROF_TYPES; ++i)
            if (prof_rw_n[w][i])
                n += snprintf(line + n, sizeof(line) - n, " %s:%llu(%llu)", prof_type_name[i],
                              (unsigned long long)(prof_rw_us[w][i] / 1000), (unsigned long long)prof_rw_n[w][i]);
        LOG("%s\n", line);
    }
    n = snprintf(line, sizeof(line), "[LX] detail ms(count):");
    for (int i = 0; i < PD_COUNT; ++i)
        n += snprintf(line + n, sizeof(line) - n, " %s:%llu(%llu)", prof_detail_name[i],
                      (unsigned long long)(prof_detail_us[i] / 1000), (unsigned long long)prof_detail_n[i]);
    LOG("%s\n", line);
    LOG("[LX] memory: %llu partial unmaps, %llu threads held, %llu ms, %llu pages copied; %llu pages committed ahead\n",
        (unsigned long long)mm_stat[MS_PARTIAL], (unsigned long long)mm_stat[MS_HELD],
        (unsigned long long)(mm_stat[MS_PARTIAL_US] / 1000), (unsigned long long)mm_stat[MS_COPIED],
        (unsigned long long)mm_stat[MS_AROUND]);
    {
        size_t total = 0, most = 0; int most_pid = 0;
        for (struct proc *q = procs; q; q = q->next) {
            if (q->zombie || !q->mm || !q->mm_owner) continue;
            size_t k = mm_region_count(q->mm);
            total += k;
            if (k > most) { most = k; most_pid = q->pid; }
        }
        LOG("[LX] mmap ms: choose address %llu, replace %llu, reserve %llu; %llu remapped in place (%llu pages), %llu holes punched, %llu pages decommitted; %llu regions, %llu in pid %d\n",
            (unsigned long long)(mm_stat[MS_PICK_US] / 1000), (unsigned long long)(mm_stat[MS_REPLACE_US] / 1000),
            (unsigned long long)(mm_stat[MS_RESERVE_US] / 1000), (unsigned long long)mm_stat[MS_IN_PLACE],
            (unsigned long long)mm_stat[MS_IN_PLACE_PAGES], (unsigned long long)mm_stat[MS_HOLES],
            (unsigned long long)mm_stat[MS_DECOMMITTED], (unsigned long long)total, (unsigned long long)most, most_pid);
    }
    memset(mm_stat, 0, sizeof(mm_stat));
    LOG("[LX] slowest: %llu us, nr %ld, pid %d, %s\n", (unsigned long long)prof_slowest.us, prof_slowest.nr,
        prof_slowest.pid, prof_slowest.what);
    memset(prof_rw_us, 0, sizeof(prof_rw_us)); memset(prof_rw_n, 0, sizeof(prof_rw_n));
    memset(prof_detail_us, 0, sizeof(prof_detail_us)); memset(prof_detail_n, 0, sizeof(prof_detail_n));
    memset(&prof_slowest, 0, sizeof(prof_slowest));
    for (unsigned rank = 0; rank < 4; ++rank) {
        int best = -1;
        for (unsigned i = 0; i < 16; ++i)
            if (prof_dirs[i].calls && (best < 0 || prof_dirs[i].us > prof_dirs[best].us)) best = (int)i;
        if (best < 0) break;
        LOG("[LX] directory: %llu us, %llu calls, pid %d, %s\n",
            (unsigned long long)prof_dirs[best].us, (unsigned long long)prof_dirs[best].calls,
            prof_dirs[best].pid, prof_dirs[best].path);
        prof_dirs[best].calls = 0;
    }
    if (prof_dirs_other_calls)
        LOG("[LX] directory overflow: %llu us, %llu calls\n",
            (unsigned long long)prof_dirs_other_us, (unsigned long long)prof_dirs_other_calls);
    memset(prof_dirs, 0, sizeof(prof_dirs));
    prof_dirs_other_us = prof_dirs_other_calls = 0;
    LOG("[LX] faults ms(count): %llu(%llu)\n",
        (unsigned long long)(prof_fault_us / 1000), (unsigned long long)prof_fault_n);
    prof_fault_us = prof_fault_n = 0;
    memset(prof_phase_us, 0, sizeof(prof_phase_us));
}

static void handle(struct AROSRestrictedWork *work)
{
    uint64_t w[32];
    memcpy(w, work->bytes, 256);
    if (w[0] == 2) {
        struct thread *t = thread_by_seed(w[1]);
        uint64_t r[32] = {0};
        if (t && t->p) {
            t->started = 1;
            t->channel = work->channel;
            memcpy(r, t->start, sizeof(t->start));
        }
        memcpy(work->bytes, r, 256);
        work->length = 256;
        if (served_mode) complete_work(serving, work); else profile_complete(work);
        return;
    }
    if (w[0] == 3) { /* demand commit: far, esr, elr */
        uint64_t fault_started = profile_now();
        struct thread *t = serving ? serving : thread_by_channel(work->channel);
        int ok = t && t->p && mm_fault(t->p->mm, w[1], (w[2] >> 6) & 1);
        if (!ok && t) {
            /* Keep the first faults and periodic evidence of a loop. The fault
             * reply is independent of how often its diagnostic is written. */
            uint64_t count = ++t->refused_faults;
            if (count <= 16 || (count & (count - 1)) == 0) {
                char why[160] = "no process", location[80] = "";
                if (t->p && t->p->mm) {
                    mm_describe(t->p->mm, w[1], why, sizeof(why));
                    maplog_name(t->p->mm, w[3], location, sizeof(location));
                }
                LOG("[LX] pid %d tid %d %s fault at %llx pc %llx refused: %s count=%llu at=%s cmd=%.100s\n",
                    t->p ? t->p->pid : 0, t->tid, (w[2] >> 6) & 1 ? "write" : "read",
                    (unsigned long long)w[1], (unsigned long long)w[3], why,
                    (unsigned long long)count, location, t->p ? t->p->cmd : "");
            }
        }
        uint64_t r[32] = {ok ? 0u : 1u};
        memcpy(work->bytes, r, 256);
        work->length = 256;
        if (served_mode) complete_work(serving, work); else profile_complete(work);
        if (profile_enabled) { prof_fault_us += now_us() - fault_started; ++prof_fault_n; }
        return;
    }
    struct call *c = call_new();
    memcpy(c->w, w, 256);
    c->work = *work;
    c->t = serving ? serving : thread_by_channel(work->channel);
    c->p = c->t ? c->t->p : NULL;
    c->domain = c->p && c->p->mm ? c->p->mm->domain : 0;
    if (!c->t || !c->p || w[0] != 1) {
        LOG("[LX] stray request kind %llu channel %llu\n", (unsigned long long)w[0], (unsigned long long)work->channel);
        reply_exit_thread(c);
        ntsync_forget(c); call_free(c);
        return;
    }
    if (c->p->exiting) { reply_exit_thread(c); ntsync_forget(c); call_free(c); return; }
    DOING("syscall", w[1] | ((uint64_t)c->p->pid << 32));
    c->t->last_nr = w[1];
    memcpy(c->t->last_args, w + 2, sizeof(c->t->last_args));
    ++c->p->ncalls; c->p->last_nr = w[1]; c->p->last_a0 = w[2]; c->p->last_a1 = w[3];
    if (w[1] < 512) ++c->p->nr_n[w[1]];
    uint64_t t_call = profile_now();
    uint64_t copied_before = mm_stat[MS_COPIED], held_before = mm_stat[MS_HELD];
    long r = sys_dispatch(c);
    if (profile_enabled && w[1] < 512) {
        uint64_t elapsed = now_us() - t_call;
        prof_nr_us[w[1]] += elapsed; ++prof_nr_n[w[1]];
        /* Bound the diagnostic: identify expensive mapping operations without
         * tracing every page or retaining any guest contents. The service
         * lock makes these counter deltas local to this call. */
        static unsigned slow_maps;
        if ((w[1] == 222 || w[1] == 215) && elapsed >= 100000 && slow_maps < 32) {
            ++slow_maps;
            LOG("[LX] slow-map pid %d tid %d nr %llu args %llx %llx %llx %llx %llx %llx result %lx us %llu copied_pages %llu held %llu\n",
                c->p->pid, c->t->tid, (unsigned long long)w[1],
                (unsigned long long)w[2], (unsigned long long)w[3],
                (unsigned long long)w[4], (unsigned long long)w[5],
                (unsigned long long)w[6], (unsigned long long)w[7], r,
                (unsigned long long)elapsed,
                (unsigned long long)(mm_stat[MS_COPIED] - copied_before),
                (unsigned long long)(mm_stat[MS_HELD] - held_before));
        }
    }
    if (trace_file_changes && c->p->mm && r != BLOCK) {
        unsigned nr = (unsigned)w[1];
        int mutation = (nr >= 5 && nr <= 7) || (nr >= 14 && nr <= 16) ||
            (nr >= 34 && nr <= 38) || nr == 48 || (nr >= 52 && nr <= 55) || nr == 276;
        int refused = (nr == 56 || nr == 79 || nr == 80) && (r == -1 || r == -13 || r == -30);
        if (mutation || refused) {
            char first[MAX_PATH] = "", second[MAX_PATH] = "";
            if (nr == 7 || nr == 16 || nr == 52 || nr == 55 || nr == 80) {
                struct file *f = fd_get(c->p, (long)w[2]);
                if (f) snprintf(first, sizeof(first), "%s", f->path);
            } else mm_string(c->p->mm, (nr == 5 || nr == 6 || nr == 14 || nr == 15 || nr == 36) ? w[2] : w[3], first, sizeof(first));
            if (nr == 37 || nr == 38 || nr == 276) mm_string(c->p->mm, w[5], second, sizeof(second));
            else if (nr == 36) mm_string(c->p->mm, w[4], second, sizeof(second));
            LOG("[LXFSOP] %llu %d.%d nr %u (%llx,%llx,%llx,%llx,%llx) = %ld %s -> %s\n",
                (unsigned long long)now_us(), c->p->pid, c->t->tid, nr,
                (unsigned long long)w[2], (unsigned long long)w[3], (unsigned long long)w[4],
                (unsigned long long)w[5], (unsigned long long)w[6], r, first, second);
            if (!--trace_file_changes) LOG("[LXFSOP] capture limit reached\n");
        }
    }
    if (probe_addr && c->p->pid == trace_pid && c->p->mm && r != BLOCK) {
        static char last[200];
        char why[160], now[200]; unsigned char data[4] = {0};
        mm_describe(c->p->mm, probe_addr, why, sizeof(why));
        int ok = api->read_domain(c->p->mm->domain, probe_addr, data, sizeof(data));
        snprintf(now, sizeof(now), "%s; kernel read %s", why, ok ? "ok" : "refused");
        if (strcmp(now, last)) {
            LOG("[LX] probe %d after nr %llu (%llx, %llx): %s\n", c->p->pid, (unsigned long long)w[1],
                (unsigned long long)w[2], (unsigned long long)w[3], now);
            snprintf(last, sizeof(last), "%s", now);
        }
    }
    int net_nr = (w[1] >= 198 && w[1] <= 212) || w[1] == 242 || w[1] == 72 || w[1] == 73 || w[1] == 22 || w[1] == 20 || w[1] == 21;
    int by_exe = trace_exe && trace_exe_left && (strstr(c->p->cmd, trace_exe) ||
        (trace_exe2 && strstr(c->p->cmd, trace_exe2)) || c->p->pid == trace_pid);
    if (by_exe) --trace_exe_left;
    if ((by_exe || (trace_from_pid && c->p->pid >= trace_from_pid) || c->p->pid == trace_pid) && (by_exe || r != BLOCK) && (!trace_net || net_nr)) {
        char name[96] = "";
        if (w[1] == 56 || w[1] == 79 || w[1] == 48 || w[1] == 78 || w[1] == 34 || w[1] == 35 || w[1] == 38 || w[1] == 276) mm_string(c->p->mm, w[3], name, sizeof(name));
        else if ((w[1] == 64 || w[1] == 66) && c->p->mm) {
            /* A Wine server request starts with its request code: name it in the trace. */
            uint64_t a = w[2 + 1]; uint32_t code = 0;
            if (w[1] == 66 && !api->read_domain(c->p->mm->domain, a, &a, sizeof(a))) a = 0;
            if (a && api->read_domain(c->p->mm->domain, a, &code, sizeof(code))) snprintf(name, sizeof(name), "req %u", code);
        }
        name[sizeof(name) - 1] = 0;
        LOG("[LXRET] %llu %d.%d nr %llu (%llx, %llx, %llx, %llx) = %lx %s\n", (unsigned long long)now_us(), c->p->pid, c->t ? c->t->tid : 0, (unsigned long long)w[1],
            (unsigned long long)w[2], (unsigned long long)w[3], (unsigned long long)w[4], (unsigned long long)w[5], r, name);
    }
    /* As Linux: a call that would sleep while a signal is pending fails with
     * EINTR and carries the signal. Otherwise a signal sent between two calls
     * (Wine's SIGUSR1 for a system APC, which ntsync waits rely on) waited for
     * a reply that a sleeping call never gave, and the thread slept forever.
     * A vfork parent waits for its child whatever happens. */
    if (r == BLOCK && c->t && (c->t->pending_signals & ~call_signal_mask(c)) && w[1] < 512 && w[1] != 220 && w[1] != 435) {
        futex_forget(c);
        reply(c, -4);
        ntsync_forget(c); call_free(c);
        return;
    }
    if (r == BLOCK) {
        c->traced = by_exe;
        struct pending *pp = pending_new();
        c->t->waiting = 1;
        pp->c = c;
        pp->next = pending_list;
        pending_list = pp;
        if (c->deadline && (!pending_deadline || c->deadline < pending_deadline)) pending_deadline = c->deadline;
        return;
    }
    if (c->w[1] == EXIT_THREAD) reply_exit_thread(c);
    else reply(c, r);
    ntsync_forget(c); call_free(c);
}

#ifndef FORCE_AUDIT
#define FORCE_AUDIT 0
#endif
static int audit_enabled = FORCE_AUDIT; /* --audit; FORCE_AUDIT builds ignore --no-audit */
static uint64_t rescued_calls;
static void retry_pending(int force)
{
    static uint64_t seen;
    oss_pump();
    uint64_t t = now_us();
    int due = force || seen != world_changes;
    pending_deadline = 0;
    for (struct pending *pp = pending_list; pp; pp = pp->next) {
        if (!pp->c->deadline) continue;
        if (t >= pp->c->deadline) due = 1;
        else if (!pending_deadline || pp->c->deadline < pending_deadline) pending_deadline = pp->c->deadline;
    }
    /* Audit pass: four times a second every blocked call is retried whatever
     * the gates below say. A call that completes only because of the audit
     * was left asleep by a state change that did not reach it; it is logged
     * as rescued, with its syscall number, so the missing wake can be found. */
    static uint64_t last_audit;
    static unsigned rescued_logged;
    int audit = audit_enabled && t - last_audit > 250000;
    if (audit) last_audit = t;
    if (!due && !audit) return;
    int gate_due = due;
    seen = world_changes;
    for (struct pending **l = &pending_list; *l;) {
        struct pending *pp = *l;
        struct call *c = pp->c;
        int skipped = 0;
        if (!ntsync_retry_needed(c, t)) skipped = 1;
        /* Unrelated pipe/socket traffic cannot complete a registered futex
         * wait. Requeue preserves this record; wake marks it, and signal/exit
         * cancellation removes both the record and the pending call. */
        if (c->futex && !c->futex->woken && (!c->deadline || t < c->deadline)) skipped = 2;
        /* Unrelated Wine traffic cannot satisfy an empty blocking pipe read.
         * Check the live descriptor each time: close/replacement, O_NONBLOCK,
         * incoming bytes and the last writer closing must still be retried. */
        if (c->w[1] == 63) {
            struct file *f = fd_get(c->p, (long)c->w[2]);
            if (f && f->type == F_PIPE && !f->pipe_write && !(f->flags & 0x800) &&
                !f->pipe->count && f->pipe->writers) skipped = 3;
        }
        if ((skipped || !gate_due) && !audit) { l = &pp->next; continue; }
        int timed = c->deadline && t >= c->deadline;
        c->retried = 1;
        auditing = audit;
        DOING("retry", c->w[1] | ((uint64_t)c->p->pid << 32));
        uint64_t t_call = profile_now(), nr = c->w[1];
        long r = sys_dispatch(c);
        if (profile_enabled && nr < 512) { prof_retry_us[nr] += now_us() - t_call; ++prof_retry_n[nr]; }
        auditing = 0;
        if (r == BLOCK) { l = &pp->next; continue; }
        if (audit && (skipped || !gate_due) && !timed) {
            ++rescued_calls;
            if (rescued_logged < 400) {
                ++rescued_logged;
                LOG("[LX] rescued pid %d tid %d nr %llu (%llx, %llx, %llx) gate %d result %ld\n", c->p ? c->p->pid : 0,
                    c->t ? c->t->tid : 0, (unsigned long long)nr, (unsigned long long)c->w[2], (unsigned long long)c->w[3],
                    (unsigned long long)c->w[4], skipped, r);
            }
        }
        *l = pp->next;
        if (c->w[1] == EXIT_THREAD) reply_exit_thread(c);
        else reply(c, r);
        ntsync_forget(c); call_free(c);
        pending_free(pp);
    }
}

static void reap_threads(void)
{
    for (struct thread **l = &all_threads; *l;) {
        struct thread *t = *l;
        if (!__atomic_load_n(&t->finished, __ATOMIC_ACQUIRE)) { l = &t->all_next; continue; }
        /* A failed run leaves result zeroed. Zero status alone does not prove
         * that the guest requested an exit; retain the run result too. */
        LOG("[LXEXIT] %llu pid %d tid %d ran %d status %lld last %llu(%llx,%llx,%llx) esr %llx far %llx pc %llx\n",
            (unsigned long long)now_us(), t->p ? t->p->pid : -1, t->tid, t->ran,
            (long long)t->result.status, (unsigned long long)t->last_nr,
            (unsigned long long)t->last_args[0], (unsigned long long)t->last_args[1],
            (unsigned long long)t->last_args[2], (unsigned long long)t->result.esr,
            (unsigned long long)t->result.far, (unsigned long long)t->result.pc);
        cancel_pending_of(t, 0, 1);
        struct proc *p = t->p;
        if (p) {
            for (struct thread **pl = &p->threads; *pl; pl = &(*pl)->next)
                if (*pl == t) { *pl = t->next; break; }
            --p->nthreads;
            /* Losing a native continuation can strand a userspace mutex.
             * Report an abnormal process exit instead of leaving peers hung
             * or reporting success from a zero-initialized kernel result. */
            if (!t->ran && !p->exiting && p->pid != -1) proc_exit(p, 6);
            if (!p->nthreads && !p->exiting && p->pid != -1) proc_exit(p, t->result.status < 0 ? 0x80 | 11 : 0);
        }
        *l = t->all_next;
        free(t->io_buf);
        if (t->reply_lock) {
            pthread_mutex_destroy(t->reply_lock); pthread_cond_destroy(t->reply_wake);
            free(t->reply_lock); free(t->reply_wake);
        }
        free(t);
        changed();
    }
}

static int live_processes(void)
{
    int n = 0;
    for (struct proc *p = procs; p; p = p->next) if (!p->zombie) ++n;
    return n;
}

/* A thread with an unanswered request cannot submit another: a space is
 * polled only when one of its threads is outside a call. That includes vfork
 * children borrowing the domain; they are not in its owner's list. Dying
 * domains are drained separately without this optimization. */
static unsigned request_epoch;
static int mm_can_request(struct mm *mm)
{
    return mm->request_epoch == request_epoch;
}

/* Hand a thread the answer to its call. Its own handler picks it up when it
 * returns; a thread that sleeps on a blocked call is woken. */
static int complete_work(struct thread *t, const struct AROSRestrictedWork *work)
{
    if (!t) return 0;
    memcpy(t->reply, work->bytes, 256);
    if (t == serving) { t->reply_ready = 1; return 1; }
    pthread_mutex_lock(t->reply_lock);
    t->reply_ready = 1;
    pthread_cond_signal(t->reply_wake);
    pthread_mutex_unlock(t->reply_lock);
    return 1;
}
static void retry_pending(int audit);
/* The kernel returned this thread's call to its own task. */
static int serve_call(void *context, unsigned char bytes[256])
{
    struct thread *t = context;
    struct AROSRestrictedWork work;
    uint64_t kind, channel;
    memcpy(&kind, bytes, 8);
    if (kind == AROS_RESTRICTED_DEBUG_EVENT) {
        /* The kernel stopped this thread for the debugger: it waits here,
         * outside the lock, until the debugger lets it go. */
        uint64_t event[4], deliver;
        memcpy(event, bytes, sizeof(event));
        deliver = (uint64_t)gdb_event(t, event);
        memcpy(bytes, &deliver, 8);
        return 1;
    }
    memcpy(&channel, bytes + 16, 8);
    memcpy(work.bytes, bytes, 256);
    work.length = 256; work.token = 0;
    work.channel = kind == 2 ? channel : t->channel;
    uint64_t nr;
    memcpy(&nr, bytes + 8, sizeof(nr));
    int yield_after_reply = kind == 1 && nr == 124;
    uint64_t waited = profile_now();
    big_lock();
    __atomic_store_n(&served_worker, t->worker_task, __ATOMIC_RELEASE);
    host_handler_wait_us = waited ? now_us() - waited : 0;
    if (waited) { prof_api_us[API_TAKE] += host_handler_wait_us; ++prof_api_n[API_TAKE]; }
    ++loop_count;
    serving = kind == 2 ? NULL : t;     /* a start request names its thread by seed */
    t->reply_ready = 0;
    uint64_t before = world_changes;
    handle(&work);
    if (kind == 2 && !t->reply_ready) {
        /* handle() completed the start request through the seed lookup */
        memcpy(t->reply, work.bytes, 256);
        t->reply_ready = 1;
    }
    /* Whoever changed something gives the blocked calls their chance, and so
     * does whoever is here when a deadline passes. */
    if (world_changes != before || (pending_deadline && now_us() >= pending_deadline)) retry_pending(0);
    serving = NULL;
    int ready = t->reply_ready;
    big_unlock();
    /* A served syscall returns on the calling task. Merely acknowledging
     * sched_yield does not reschedule it. Never yield with ownership held:
     * the task we let run may itself need this controller. */
    if (ready && yield_after_reply) KrnSwitch();
    if (!ready) {
        pthread_mutex_lock(t->reply_lock);
        while (!t->reply_ready) pthread_cond_wait(t->reply_wake, t->reply_lock);
        pthread_mutex_unlock(t->reply_lock);
    }
    memcpy(bytes, t->reply, 256);
    return 1;
}

/* The periodic report: rates, the profile, sockets, blocked calls, processes. */
static void serve_report(uint64_t *last_report, uint64_t *profile_started)
{
        *last_report = now_us();
        int pend = 0;
        for (struct pending *pp = pending_list; pp; pp = pp->next) ++pend;
        {
            static uint64_t prev_calls, prev_loops, prev_t;
            uint64_t calls = 0, t = now_us();
            for (struct proc *q = procs; q; q = q->next) calls += q->ncalls;
            if (prev_t && t > prev_t)
                LOG("[LX] rate: %llu calls/s, %llu loops/s\n", (unsigned long long)((calls - prev_calls) * 1000000 / (t - prev_t)),
                    (unsigned long long)((loop_count - prev_loops) * 1000000 / (t - prev_t)));
            if (profile_enabled && t > *profile_started) {
                profile_report(t - *profile_started);
                *profile_started = t;
            }
            prev_calls = calls; prev_loops = loop_count; prev_t = t;
        }
        LOG("[LX] alive: %d processes, %d blocked calls\n", live_processes(), pend);
        {
            static uint64_t spun_before, slept_before;
            LOG("[LX] controller lock: %llu taken after a spin, %llu after a sleep\n",
                (unsigned long long)(big_lock_spun - spun_before), (unsigned long long)(big_lock_slept - slept_before));
            spun_before = big_lock_spun; slept_before = big_lock_slept;
        }
        net_report();
        if (wine_requests) {
            wine_request_report("main thread", wine_req_main); wine_request_report("other threads", wine_req_other);
            wine_sig_report("request", wine_req_sigs); wine_sig_report("reply", wine_reply_sigs);
            if (wine_gap_code) {
                LOG("[LX]   wine gap ms <1:%u <3:%u <6:%u <8:%u <10:%u <14:%u <20:%u more:%u; senders %d:%u %d:%u %d:%u %d:%u %d:%u\n",
                    wine_gap_hist[0], wine_gap_hist[1], wine_gap_hist[2], wine_gap_hist[3], wine_gap_hist[4], wine_gap_hist[5], wine_gap_hist[6], wine_gap_hist[7],
                    wine_gap_tid[0], wine_gap_tidn[0], wine_gap_tid[1], wine_gap_tidn[1], wine_gap_tid[2], wine_gap_tidn[2], wine_gap_tid[3], wine_gap_tidn[3], wine_gap_tid[4], wine_gap_tidn[4]);
                memset(wine_gap_hist, 0, sizeof(wine_gap_hist)); memset(wine_gap_tidn, 0, sizeof(wine_gap_tidn)); memset(wine_gap_tid, 0, sizeof(wine_gap_tid));
            }
        }
        {
            /* Local sockets whose data has waited more than two seconds. */
            extern uint64_t sock_unread_age(struct file *f, size_t *queued, unsigned *poll_now);
            extern void epoll_watch_text(struct file *f, char *out, size_t size);
            struct file *seen[64]; int nseen = 0;
            for (struct proc *q = procs; q; q = q->next)
                for (unsigned i = 0; i < q->fd_capacity; ++i) {
                    struct file *f = q->fds[i].f;
                    size_t queued = 0; unsigned poll_now = 0;
                    if (!f || f->type != F_SOCK) continue;
                    uint64_t age = sock_unread_age(f, &queued, &poll_now);
                    if (age < 2000000) continue;
                    int known = 0;
                    for (int k = 0; k < nseen; ++k) if (seen[k] == f) known = 1;
                    if (known || nseen == 64) continue;
                    seen[nseen++] = f;
                    char holders[256], watches[512];
                    file_holders_text(f, holders, sizeof(holders));
                    epoll_watch_text(f, watches, sizeof(watches));
                    LOG("[LX]   unread local socket: %lu bytes for %llu ms, poll %x, held%s watched%s\n", (unsigned long)queued,
                        (unsigned long long)(age / 1000), poll_now, holders, watches);
                }
        }
        ntsync_report();
        LOG("[LX] rescued calls: %llu\n", (unsigned long long)rescued_calls);
        for (struct proc *q = procs; probe_addr && q; q = q->next)
            if (!q->zombie && q->pid == trace_pid && q->mm) {
                char why[160]; unsigned char data[16];
                mm_describe(q->mm, probe_addr, why, sizeof(why));
                int ok = api->read_domain(q->mm->domain, probe_addr, data, sizeof(data));
                LOG("[LX] probe %d %llx: %s; kernel read %s %02x%02x%02x%02x\n", q->pid, (unsigned long long)probe_addr, why,
                    ok ? "ok" : "refused", data[0], data[1], data[2], data[3]);
            }
        for (struct pending *pp = pending_list; pp; pp = pp->next) {
            LOG("[LX]   blocked pid %d tid %d nr %llu (%llx, %llx, %llx, %llx)\n", pp->c->p ? pp->c->p->pid : 0,
                pp->c->t ? pp->c->t->tid : 0, (unsigned long long)pp->c->w[1], (unsigned long long)pp->c->w[2],
                (unsigned long long)pp->c->w[3], (unsigned long long)pp->c->w[4], (unsigned long long)pp->c->w[5]);
            /* A futex wait asleep for a second on a word that no longer holds the awaited
             * value has probably missed its wake (a contended lock word changes hands
             * within milliseconds and is not reported). */
            if (pp->c->futex && pp->c->p && pp->c->p->mm) {
                struct fwait *fw = pp->c->futex;
                uint32_t word = 0; uint64_t t = now_us(), last = 0; int last_woken = -1;
                int ok = mm_read(pp->c->p->mm, fw->addr, &word, 4);
                for (unsigned i = 0; i < 256; ++i)
                    if (wake_ring[i].mm == fw->mm && wake_ring[i].addr == fw->addr && wake_ring[i].when > last) { last = wake_ring[i].when; last_woken = wake_ring[i].woken; }
                if ((!ok || word != (uint32_t)pp->c->w[4]) && t - fw->since >= 1000000)
                    LOG("[LX]     futex word %s %x, awaited %x, waiting %llu ms, marked woken %d; last wake %lld ms ago woke %d\n",
                        ok ? "holds" : "unreadable", word, (uint32_t)pp->c->w[4], (unsigned long long)((t - fw->since) / 1000),
                        fw->woken, last ? (long long)((t - last) / 1000) : -1LL, last_woken);
            }
            log_call_stack(pp->c);
        }
        for (struct proc *q = procs; q; q = q->next)
            if (!q->zombie) {
                /* The busiest calls of each process in this interval name a spinning loop. */
                char top[120]; int n = 0; top[0] = 0;
                for (int k = 0; k < 4; ++k) {
                    int best = -1;
                    for (int i = 0; i < 512; ++i) if (q->nr_n[i] && (best < 0 || q->nr_n[i] > q->nr_n[best])) best = i;
                    if (best < 0) break;
                    n += snprintf(top + n, sizeof(top) - n, " %d:%u", best, q->nr_n[best]);
                    q->nr_n[best] = 0;
                }
                memset(q->nr_n, 0, sizeof(q->nr_n));
                /* Threads outside a system call are running or waiting for the CPU. */
                int outside = 0;
                for (struct thread *th = q->threads; th; th = th->next) if (!th->waiting) ++outside;
                LOG("[LX]   process %d: %d of %d threads outside calls\n", q->pid, outside, q->nthreads);
                LOG("[LX]   process %d: %llu calls, top%s, last %llu(%llx, %llx) %s\n", q->pid, (unsigned long long)q->ncalls, top,
                    (unsigned long long)q->last_nr, (unsigned long long)q->last_a0, (unsigned long long)q->last_a1, q->cmd);
            }
    }

/* Served mode: no request reaches this thread. It runs what has no caller. */
static void serve_clockwork(void)
{
    uint64_t last_report = now_us(), profile_started = last_report;
    for (;;) {
        big_lock_first();
        ++loop_count;
        display_pump();
        linux_venus_pump();
        net_tick();
        log_flush(0);
        retry_pending(0);
        reap_threads();
        reap_mms();
        int done = !live_processes() && !all_threads && !dying_mms && !pending_list;
        if (!done && now_us() - last_report > 10000000) serve_report(&last_report, &profile_started);
        big_unlock();
        if (done) break;
        /* a millisecond between rounds, cut short by every job */
        uint64_t until = now_us() + 1000;
        for (uint64_t t = now_us(); t < until; t = now_us()) host_jobs((unsigned)(until - t));
    }
}

static void serve(void)
{
    struct AROSRestrictedWork work;
    uint64_t last_report = now_us(), profile_started = last_report;
    for (;;) {
        int did = 0;
        ++loop_count;
        DOING("loop", 0);
        uint64_t t0 = profile_now(), t1;
        /* one pass over the threads, not one per process */
        ++request_epoch;
        for (struct thread *t = all_threads; t; t = t->all_next)
            if (t->p && t->p->mm && !t->waiting) t->p->mm->request_epoch = request_epoch;
        for (struct proc *p = procs; p; p = p->next) {
            if (p->zombie || !p->mm || !p->mm_owner || !mm_can_request(p->mm)) continue;
            for (int k = 0; k < 64 && profile_take_domain(p->mm->domain, &work); ++k) { handle(&work); did = 1; }
        }
        /* domains whose owner exec'd away still finish their requests */
        for (struct dying_mm *d = dying_mms; d; d = d->next)
            while (profile_take_domain(d->mm->domain, &work)) { handle(&work); did = 1; }
        t1 = profile_now(); prof_phase_us[PH_TAKE] += t1 - t0; t0 = t1;
        if (display_pump()) did = 1;
        if (linux_venus_pump()) did = 1;
        net_tick();
        t1 = profile_now(); prof_phase_us[PH_DISPLAY] += t1 - t0; t0 = t1;
        log_flush(0);
        t1 = profile_now(); prof_phase_us[PH_LOG] += t1 - t0; t0 = t1;
        retry_pending(0);
        t1 = profile_now(); prof_phase_us[PH_RETRY] += t1 - t0; t0 = t1;
        DOING("reap_threads", 0);
        reap_threads();
        DOING("reap_mms", 0);
        reap_mms();
        t1 = profile_now(); prof_phase_us[PH_REAP] += t1 - t0; t0 = t1;
        DOING("loop", 1);
        if (!live_processes() && !all_threads && !dying_mms && !pending_list) break;
        if (now_us() - last_report > 10000000) serve_report(&last_report, &profile_started);
        if (!did) { t0 = profile_now(); KrnSwitch(); prof_phase_us[PH_SWITCH] += profile_now() - t0; }
    }
}

struct inherited_dma { int native_fd; unsigned guest_fd; };

static int parse_inherited_dma(const char *spec, struct inherited_dma *entry)
{
    char *sep, *end;
    long native_fd = strtol(spec, &sep, 10);
    if (sep == spec || *sep != ':' || native_fd < 3 || native_fd > INT_MAX) return 0;
    long guest_fd = strtol(sep + 1, &end, 10);
    if (end == sep + 1 || *end || guest_fd < 3 || guest_fd >= MAX_FDS) return 0;
    *entry = (struct inherited_dma){ .native_fd = (int)native_fd, .guest_fd = (unsigned)guest_fd };
    return 1;
}

static long inherit_dma(struct proc *p, const struct inherited_dma *entry)
{
    if (fd_get(p, entry->guest_fd)) return -17;
    struct file *f = NULL;
    long rc = dma_import_file(entry->native_fd, &f);
    if (rc) return rc;
    rc = fd_install(p, entry->guest_fd, f, 0);
    file_put(f);
    if (rc < 0) return rc;
    return close(entry->native_fd) == 0 ? 0 : -5;
}

/* LinuxHost [--root DIR] [--dma-fd NATIVE:GUEST]... [options] -- /linux/path args... */
int main(int argc, char **argv)
{
    KernelBase = OpenResource((CONST_STRPTR)"kernel.resource");
    if (!KernelBase) return 20;
    TaskResBase = OpenResource((CONST_STRPTR)"task.resource");
    if (TaskResBase) {
        all_cpus = KrnAllocCPUMask();
        if (all_cpus) {
            KrnClearCPUMask(all_cpus);
            /* --cpus FIRST-LAST: the processors the Linux threads and the
             * controller's own tasks may use, instead of all of them. On a
             * machine with slow and fast cores the boot core is a slow one,
             * and work that calls the system all the time stays where its
             * handlers are: there. */
            unsigned first = 0, last = KrnGetCPUCount() - 1;
            for (int k = 1; k + 1 < argc && strcmp(argv[k], "--"); ++k)
                if (!strcmp(argv[k], "--cpus")) {
                    unsigned a = 0, b = 0;
                    if (sscanf(argv[k + 1], "%u-%u", &a, &b) == 2 && a <= b && b < KrnGetCPUCount()) { first = a; last = b; }
                }
            for (unsigned cpu = first; cpu <= last; ++cpu) KrnGetCPUMask(cpu, all_cpus);
            unpin();
        }
    }
    /* posixc routes every DOS path call of its Tasks through RunWithContext,
     * which creates a Process per Lock/Open (and a CPU rendezvous to free its
     * segment). The controller only uses absolute AROS paths and never
     * chdirs, so its Process resolves them natively. */
    if (!SetTaskPathResolver(NULL)) bug("[LX] path resolver still installed\n");
    intptr_t pointer = KrnGetSystemAttr(AROS_RESTRICTED_KATTR_API);
    if (!pointer || pointer == -1) { bug("[LX] no restricted API\n"); return 20; }
    api = (const void *)pointer;
    kernel_jit_mode = KrnGetSystemAttr(AROS_APPLE_KATTR_JIT_MODE);
    /* The debug service (API 40) is optional: only --gdb needs it. */
    if (api->version < 39 || api->size < offsetof(struct AROSRestrictedAPI, debug_domain)) { bug("[LX] restricted API %u lacks reservation slicing (need 39)\n", api->version); return 20; }
    /* Convert the native wall clock to a monotonic origin exactly once.
     * Subtracting uptime twice makes every warm launch move UTC backwards. */
    epoch_us = (uint64_t)time(NULL) * 1000000ULL - now_us();
    __asm__ volatile("mrs %0,cntfrq_el0" : "=r"(clock_counter_frequency));
    char *envv[128];
    int envc = 0;
    struct inherited_dma inherited[16];
    size_t inherited_count = 0;
    const char *cwd = "/", *logname = NULL, *entropy_seed = NULL, *venus_socket = NULL;
    /* Before --root opens anything: every descriptor comes from one file layer */
    for (int k = 1; k < argc && strcmp(argv[k], "--"); ++k)
        if (!strcmp(argv[k], "--native-io")) host_native_io = 1;
    int i = 1;
    for (; i < argc; ++i) {
        if (!strcmp(argv[i], "--")) { ++i; break; }
        if (!strcmp(argv[i], "--root") && i + 1 < argc) fs_init(argv[++i]);
        else if (!strcmp(argv[i], "--venus") && i + 1 < argc) venus_socket = argv[++i];
        else if (!strcmp(argv[i], "--dma-fd")) {
            if (i + 1 >= argc || inherited_count == sizeof(inherited) / sizeof(inherited[0]) ||
                !parse_inherited_dma(argv[++i], &inherited[inherited_count])) {
                bug("[LX] expected --dma-fd NATIVE:GUEST\n");
                return 10;
            }
            ++inherited_count;
        }
        else if (!strcmp(argv[i], "--trace")) trace_syscalls = 1;
        else if (!strcmp(argv[i], "--no-profile")) profile_enabled = 0;
        else if (!strcmp(argv[i], "--no-audit")) audit_enabled = FORCE_AUDIT;
        else if (!strcmp(argv[i], "--audit")) audit_enabled = 1;
        else if (!strcmp(argv[i], "--no-clock-counter")) clock_counter_enabled = 0;
        else if (!strcmp(argv[i], "--file-faults")) file_faults = 1;
        else if (!strcmp(argv[i], "--file-output")) file_output = 1;
        else if (!strcmp(argv[i], "--arguments") && i + 1 < argc) arguments_file = argv[++i];
        else if (!strcmp(argv[i], "--lock-spin-us") && i + 1 < argc) big_lock_spin_us = (unsigned)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--smp")) use_all_cpus = 1;
        else if (!strcmp(argv[i], "--cpus") && i + 1 < argc) ++i; /* read before the tasks start */
        else if (!strcmp(argv[i], "--served")) served_mode = net_one_task = 1;
        else if (!strcmp(argv[i], "--trace-from") && i + 1 < argc) trace_from_pid = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--trace-pid") && i + 1 < argc) trace_pid = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--trace-net")) trace_net = 1;
        else if (!strcmp(argv[i], "--native-io")) host_native_io = 1;
        else if (!strcmp(argv[i], "--no-ntsync")) host_no_ntsync = 1;
        else if (!strcmp(argv[i], "--readahead")) fs_no_readahead = 0;
        else if (!strcmp(argv[i], "--dircache")) fs_no_dircache = 0;
        else if (!strcmp(argv[i], "--no-dircache")) fs_no_dircache = 1;
        else if (!strcmp(argv[i], "--trace-file-changes")) trace_file_changes = 20000;
        else if (!strcmp(argv[i], "--epoll-cap-ms") && i + 1 < argc) epoll_cap_ms = atol(argv[++i]);
        else if (!strcmp(argv[i], "--trace-exe") && i + 1 < argc) trace_exe = argv[++i];
        else if (!strcmp(argv[i], "--trace-exe2") && i + 1 < argc) trace_exe2 = argv[++i];
        else if (!strcmp(argv[i], "--wine-requests") && i + 1 < argc) wine_requests = argv[++i];
        else if (!strcmp(argv[i], "--wine-gap") && i + 1 < argc) {
            unsigned code = 0, word = 0, value = 0;
            if (sscanf(argv[++i], "%u:%u:%x", &code, &word, &value) == 3) { wine_gap_code = code + 1; wine_gap_word = word; wine_gap_value = value; }
        }
        else if (!strcmp(argv[i], "--trace-http")) net_trace_http = 1;
        else if (!strcmp(argv[i], "--gdb") && i + 1 < argc) gdb_port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--gdb-pid") && i + 1 < argc) gdb_target_pid = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--gdb-exe") && i + 1 < argc) gdb_target_exe = argv[++i];
        else if (!strcmp(argv[i], "--http-forward") && i + 1 < argc) {
            if (!net_http_forward(argv[++i])) { bug("[LX] invalid HTTP forward endpoint\n"); return 10; }
        }
        else if (!strcmp(argv[i], "--probe") && i + 1 < argc) probe_addr = strtoull(argv[++i], NULL, 16);
        else if (!strcmp(argv[i], "--env") && i + 1 < argc && envc < 120) envv[envc++] = argv[++i];
        else if (!strcmp(argv[i], "--cwd") && i + 1 < argc) cwd = argv[++i];
        else if (!strcmp(argv[i], "--log") && i + 1 < argc) logname = argv[++i];
        else if (!strcmp(argv[i], "--host-log") && i + 1 < argc) host_log.path = argv[++i];
        else if (!strcmp(argv[i], "--entropy-seed") && i + 1 < argc) entropy_seed = argv[++i];
        else break;
    }
    if (i >= argc) { bug("[LX] usage: LinuxHost [options] -- /path/to/exe args\n"); return 10; }
    if (arguments_file) {
        FILE *list = fopen(arguments_file, "r");
        if (!list) { bug("[LX] cannot read --arguments %s\n", arguments_file); return 10; }
        int capacity = argc + 64, count = argc;
        char **extended = malloc((size_t)(capacity + 1) * sizeof(*extended));
        char line[1024];
        if (!extended) { fclose(list); return 20; }
        memcpy(extended, argv, (size_t)argc * sizeof(*extended));
        while (fgets(line, sizeof(line), list)) {
            size_t length = strlen(line);
            while (length && (line[length - 1] == '\n' || line[length - 1] == '\r')) line[--length] = 0;
            if (!length) continue;
            if (count == capacity) {
                capacity *= 2;
                char **larger = realloc(extended, (size_t)(capacity + 1) * sizeof(*extended));
                if (!larger) { fclose(list); return 20; }
                extended = larger;
            }
            if (!(extended[count++] = strdup(line))) { fclose(list); return 20; }
        }
        fclose(list);
        extended[count] = NULL;
        argv = extended; argc = count;
    }
    static const char *defaults[] = {"PATH=/usr/bin:/bin", "HOME=/home/aros", "USER=aros", "LOGNAME=aros", "TMPDIR=/tmp", "LANG=C.UTF-8", NULL};
    for (int d = 0; defaults[d]; ++d) {
        size_t k = strchr(defaults[d], '=') - defaults[d] + 1;
        int have = 0;
        for (int e = 0; e < envc; ++e) if (!strncmp(envv[e], defaults[d], k)) have = 1;
        if (!have) envv[envc++] = (char *)defaults[d];
    }
    envv[envc] = NULL;
    if (logname) { DeleteFile((CONST_STRPTR)logname); console_file.path = logname; }
    DeleteFile((CONST_STRPTR)host_log.path);
    if (entropy_seed && !fs_seed_random(entropy_seed)) {
        LOG("[LX] cannot consume entropy seed\n");
        log_flush(1);
        return 20;
    }
    for (int e = 0; e < envc; ++e) if (!strncmp(envv[e], "LXRUN=", 6)) LOG("[LX] run %s\n", envv[e] + 6);
    /* the debugger's anchor: every LinuxHost symbol is main + (symbol - main) */
    LOG("[LX] run text main %p\n", (void *)main);
    if (served_mode && api->version < 38) { bug("[LX] --served needs restricted API 38\n"); return 20; }
    /* The first thread may call before this one has finished setting up. */
    first_task = FindTask(NULL);
    if (served_mode) big_lock();
    struct proc *p = proc_new(1);
    if (!p) return 20;
    p->mm = mm_create();
    if (!p->mm) return 20;
    p->mm_owner = 1;
    probe_reserved(p->mm->domain);
    read_cpu_identity();
    net_init();
    LOG("[LX] kernel-reserved range: %s\n", host_reserve_env[0] ? host_reserve_env : "none");
    snprintf(p->cwd, sizeof(p->cwd), "%s", cwd);
    for (int fd = 0; fd < 3; ++fd) {
        struct file *f = file_new(F_CONSOLE);
        f->flags = fd ? 1 : 0;
        if (!f || fd_alloc(p, 0, f, 0) != fd) { file_put(f); return 20; }
    }
    for (size_t n = 0; n < inherited_count; ++n) {
        long error = inherit_dma(p, &inherited[n]);
        if (error) {
            bug("[LX] DMA fd %d -> %u failed: %ld\n",
                inherited[n].native_fd, inherited[n].guest_fd, error);
            fd_destroy(p);
            return 20;
        }
    }
    uint64_t start[6];
    char lp[MAX_PATH];
    long rc = path_resolve(p, -100, argv[i], lp, 1);
    if (!rc) rc = elf_exec(p, lp, argv + i, envv, start);
    if (rc) { bug("[LX] exec %s failed: %ld\n", argv[i], rc); return 20; }
    if (venus_socket && !linux_venus_start(p, venus_socket)) {
        bug("[LX] cannot start Venus on %s\n", venus_socket);
        proc_exit(p, 20 << 8);
        net_finish();
        if (served_mode) big_unlock();
        log_flush(1);
        return 20;
    }
    thread_new(p, p->pid, start);
    pthread_t wd;
    main_task = FindTask(NULL);
    int wd_started = pthread_create(&wd, NULL, watchdog, NULL) == 0;
    bug("[LX] ready api=%u pid=%d%s\n", api->version, p->pid, served_mode ? " served" : "");
    LOG("[LX] configuration served=%d smp=%d native_io=%d audit=%d\n",
        served_mode, use_all_cpus, host_native_io, audit_enabled);
    LOG("[LX] ntsync enabled=%d\n", !host_no_ntsync);
    LOG("[LX] clock realtime_us=%llu uptime_us=%llu\n",
        (unsigned long long)realtime_us(), (unsigned long long)now_us());
    if (served_mode) gdb_start();
    else if (gdb_port) LOG("[LXGDB] --gdb needs --served\n");
    if (served_mode) { big_unlock(); serve_clockwork(); } else serve();
    /* The controller's text must remain loaded until its observer exits. */
    __atomic_store_n(&watchdog_stop, 1, __ATOMIC_RELEASE);
    if (wd_started) pthread_join(wd, NULL);
    unsigned joined_workers = worker_pool_close();
    linux_venus_finish();
    display_finish();
    net_finish();
    if (DebugBase) { CloseLibrary(DebugBase); DebugBase = NULL; }
    if (all_cpus) { KrnFreeCPUMask(all_cpus); all_cpus = NULL; }
    LOG("[LX] native cleanup workers_joined=%u libraries_closed=1\n", joined_workers);
    int status = p->exit_status;
    ntsync_report();
    bug("[LX] done status=%x\n", status);
    log_flush(1);
    int signal_number = status & 0x7f;
    if (signal_number) return 128 + signal_number;
    return (status >> 8) & 0xff;
}

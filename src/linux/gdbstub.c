/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * GDB remote stub of the Linux personality (--gdb PORT).
 *
 * One debugger connects over TCP and debugs one Linux process of the
 * session: its threads, registers, memory, hardware breakpoints and single
 * steps. The stub depends on the kernel's restricted-domain debug service
 * (API 40) only, never on the Linux personality the debugged program runs
 * on: it keeps working when a system call is what is broken.
 *
 * All-stop: when one thread stops, the stub suspends the others before it
 * reports. A thread stopped by the kernel waits in gdb_event(), on its own
 * native task; a suspended thread is parked by the kernel or kept out of
 * its domain at the end of the call it is in. Breakpoints are the CPU's
 * hardware breakpoints (at most AROS_RESTRICTED_DEBUG_BREAKPOINTS): no code
 * is written, so shared and read-only text can be broken on.
 *
 * The target is the process named by --gdb-exe (first live process whose
 * command line contains the text) or --gdb-pid, else the oldest process; "monitor target
 * PID" changes it for the next connection and vAttach for this one. */
#include <proto/exec.h>
#define SocketBase gdb_socket_base
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "host.h"
#include "hostio.h"

struct Library *gdb_socket_base;
int gdb_port;
int gdb_target_pid;
const char *gdb_target_exe;

static pthread_mutex_t gdb_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gdb_resumed = PTHREAD_COND_INITIALIZER;
static volatile int gdb_attached_pid;   /* 0: nobody debugs; events take their ordinary course */
static volatile unsigned gdb_events;    /* stops not yet seen by the stub */

static int client = -1;
static int no_ack, running, want_faults;
static int cur_g, cur_c;                /* threads chosen by Hg / Hc */
static uint64_t breakpoints[AROS_RESTRICTED_DEBUG_BREAKPOINTS];
static unsigned breakpoint_count;

/* ---- the debugged thread's side -------------------------------------------- */

/* Called on the thread's own native task, outside the controller's lock,
 * when the kernel stopped it. Returns what the kernel shall do: 0 resume,
 * 1 hand the exception to the program. */
int gdb_event(struct thread *t, const uint64_t event[4])
{
    int deliver;
    pthread_mutex_lock(&gdb_lock);
    if (!gdb_attached_pid || !t->p || t->p->pid != gdb_attached_pid) {
        pthread_mutex_unlock(&gdb_lock);
        return 1;
    }
    t->dbg_esr = event[1]; t->dbg_far = event[2]; t->dbg_pc = event[3];
    t->dbg_reported = 0; t->dbg_deliver = 0; t->dbg_stop = 1;
    ++gdb_events;
    while (t->dbg_stop) pthread_cond_wait(&gdb_resumed, &gdb_lock);
    deliver = t->dbg_deliver;
    pthread_mutex_unlock(&gdb_lock);
    return deliver;
}

/* ---- threads of the target ------------------------------------------------- */

static struct proc *target(void)
{
    for (struct proc *p = procs; p; p = p->next)
        if (p->pid == gdb_attached_pid && p->mm && !p->zombie && !p->reaped) return p;
    return NULL;
}
static struct thread *thread_of(struct proc *p, int tid)
{
    struct thread *first = NULL;
    for (struct thread *t = p->threads; t; t = t->next) {
        if (t->finished || !t->started) continue;
        if (t->tid == tid) return t;
        if (!first || t->tid == p->pid) first = t;
    }
    return tid <= 0 ? first : NULL;
}
static int context_get(struct proc *p, struct thread *t, struct AROSRestrictedDebugContext *c)
{
    return api->debug_context(p->mm->domain, t->channel, c, 0);
}
/* Controller lock held. Suspend every thread that is not already held and
 * wait until its registers can be read: a thread running in its domain is
 * parked by its CPU a moment after the request. */
static void stop_all(struct proc *p)
{
    struct AROSRestrictedDebugContext c;
    for (struct thread *t = p->threads; t; t = t->next) {
        if (t->finished || !t->started || t->dbg_stop || t->dbg_suspended) continue;
        if (api->suspend_thread(p->mm->domain, t->channel) >= 0) t->dbg_suspended = 1;
    }
    for (unsigned tries = 0; tries < 200; ++tries) {
        int unread = 0;
        for (struct thread *t = p->threads; t; t = t->next)
            if (!t->finished && t->started && t->dbg_suspended && !context_get(p, t, &c)) ++unread;
        if (!unread) break;
        host_unlock(); usleep(1000); host_lock();
    }
}
/* Controller lock held. action: per thread, 0 stay stopped, 'c' continue,
 * 's' step, 'C' continue and hand the pending exception to the program. */
static void resume_thread_as(struct proc *p, struct thread *t, int action)
{
    if (!action) return;
    if (action == 's') api->debug_step(p->mm->domain, t->channel, 1);
    if (t->dbg_suspended) {
        api->resume_thread(p->mm->domain, t->channel);
        t->dbg_suspended = 0;
    }
    pthread_mutex_lock(&gdb_lock);
    if (t->dbg_stop) {
        t->dbg_deliver = action == 'C';
        t->dbg_stop = 0;
        pthread_cond_broadcast(&gdb_resumed);
    }
    pthread_mutex_unlock(&gdb_lock);
}
static void load_breakpoints(struct proc *p)
{
    if (p) api->debug_breakpoints(p->mm->domain, breakpoints, breakpoint_count);
}
static void detach(void)
{
    struct proc *p = target();
    pthread_mutex_lock(&gdb_lock);
    gdb_attached_pid = 0;               /* new stops take their ordinary course */
    pthread_mutex_unlock(&gdb_lock);
    breakpoint_count = 0;
    if (p) {
        api->debug_breakpoints(p->mm->domain, NULL, 0);
        api->debug_domain(p->mm->domain, 0);
        for (struct thread *t = p->threads; t; t = t->next) {
            if (t->finished || !t->started) continue;
            if (t->dbg_stop || t->dbg_suspended) api->debug_step(p->mm->domain, t->channel, 0);
            resume_thread_as(p, t, 'c');
        }
    }
    running = 0;
}
static int attach(int pid)
{
    struct proc *p = NULL;
    for (struct proc *q = procs; q; q = q->next) {
        if (!q->mm || q->zombie || q->reaped) continue;
        if (pid ? q->pid != pid : gdb_target_exe && !strstr(q->cmd, gdb_target_exe)) continue;
        if (!p || q->pid < p->pid) p = q;      /* the oldest that qualifies */
    }
    if (!p || !api->debug_domain(p->mm->domain, AROS_RESTRICTED_DEBUG_BREAK | (want_faults ? AROS_RESTRICTED_DEBUG_FAULTS : 0))) {
        return 0;
    }
    pthread_mutex_lock(&gdb_lock);
    gdb_attached_pid = p->pid;
    pthread_mutex_unlock(&gdb_lock);
    stop_all(p);
    struct thread *t = thread_of(p, 0);
    cur_g = cur_c = t ? t->tid : 0;
    running = 0;
    LOG("[LXGDB] attached pid %d (%s), %d threads\n", p->pid, p->cmd, p->nthreads);
    return 1;
}

/* ---- protocol ---------------------------------------------------------------- */

static const char hex[] = "0123456789abcdef";
static int unhex(int c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}
static char *put_hex(char *o, const void *data, size_t n)
{
    const unsigned char *b = data;
    for (size_t i = 0; i < n; ++i) { *o++ = hex[b[i] >> 4]; *o++ = hex[b[i] & 15]; }
    *o = 0;
    return o;
}
static size_t get_hex(const char *s, void *data, size_t cap)
{
    unsigned char *b = data;
    size_t n = 0;
    while (n < cap && unhex(s[0]) >= 0 && unhex(s[1]) >= 0) { b[n++] = (unsigned char)(unhex(s[0]) << 4 | unhex(s[1])); s += 2; }
    return n;
}
static int send_all(const char *data, size_t n)
{
    while (n) {
        LONG k = send(client, (APTR)data, (LONG)n, 0);
        if (k <= 0) return 0;
        data += k; n -= (size_t)k;
    }
    return 1;
}
static char out[65536 + 64];
/* Replies are framed where the command runs (the first task) and sent by
 * the stub's own task afterwards: a bsdsocket descriptor belongs to the
 * task that opened the library. */
static char sendq[2 * sizeof(out)];
static size_t sendq_n;
static void reply_n(const char *body, size_t n)
{
    unsigned sum = 0;
    if (n > sizeof(out) || sendq_n + n + 4 > sizeof(sendq)) n = 0;
    char *frame = sendq + sendq_n;
    frame[0] = '$';
    memcpy(frame + 1, body, n);
    for (size_t i = 0; i < n; ++i) sum += (unsigned char)body[i];
    frame[n + 1] = '#'; frame[n + 2] = hex[(sum >> 4) & 15]; frame[n + 3] = hex[sum & 15];
    sendq_n += n + 4;
}
static void flush_replies(void)
{
    if (sendq_n) send_all(sendq, sendq_n);
    sendq_n = 0;
}
/* The kernel takes domain control calls from the controller's first task
 * (or a thread inside its handler): every command runs there, as a job,
 * with the controller's lock held by this task meanwhile. */
static void on_first(void (*job)(void *), void *argument)
{
    host_lock();
    host_run(job, argument);
    host_unlock();
    flush_replies();
}
static void reply(const char *body) { reply_n(body, strlen(body)); }

/* Register file of the target description below: x0-x30, sp, pc, cpsr,
 * v0-v31, fpsr, fpcr. */
#define REG_BYTES (33 * 8 + 4 + 32 * 16 + 8)
static void regs_pack(const struct AROSRestrictedDebugContext *c, unsigned char *b)
{
    uint32_t v;
    memcpy(b, c->context.x, 31 * 8);
    memcpy(b + 248, &c->context.sp, 8);
    memcpy(b + 256, &c->context.pc, 8);
    v = (uint32_t)c->pstate; memcpy(b + 264, &v, 4);
    memcpy(b + 268, c->context.simd, 32 * 16);
    v = (uint32_t)c->context.fpsr; memcpy(b + 780, &v, 4);
    v = (uint32_t)c->context.fpcr; memcpy(b + 784, &v, 4);
}
static void regs_unpack(struct AROSRestrictedDebugContext *c, const unsigned char *b)
{
    uint32_t v;
    memcpy(c->context.x, b, 31 * 8);
    memcpy(&c->context.sp, b + 248, 8);
    memcpy(&c->context.pc, b + 256, 8);
    memcpy(&v, b + 264, 4); c->context.nzcv = v & 0xf0000000u;
    memcpy(c->context.simd, b + 268, 32 * 16);
    memcpy(&v, b + 780, 4); c->context.fpsr = v;
    memcpy(&v, b + 784, 4); c->context.fpcr = v;
}
static size_t reg_span(unsigned n, size_t *offset)
{
    if (n < 33) { *offset = n * 8; return 8; }
    if (n == 33) { *offset = 264; return 4; }
    if (n < 66) { *offset = 268 + (n - 34) * 16; return 16; }
    if (n < 68) { *offset = 780 + (n - 66) * 4; return 4; }
    return 0;
}
static const char target_xml[] =
    "<?xml version=\"1.0\"?><!DOCTYPE target SYSTEM \"gdb-target.dtd\"><target version=\"1.0\">"
    "<architecture>aarch64</architecture><osabi>GNU/Linux</osabi>"
    "<feature name=\"org.gnu.gdb.aarch64.core\">"
    "<reg name=\"x0\" bitsize=\"64\"/><reg name=\"x1\" bitsize=\"64\"/><reg name=\"x2\" bitsize=\"64\"/><reg name=\"x3\" bitsize=\"64\"/>"
    "<reg name=\"x4\" bitsize=\"64\"/><reg name=\"x5\" bitsize=\"64\"/><reg name=\"x6\" bitsize=\"64\"/><reg name=\"x7\" bitsize=\"64\"/>"
    "<reg name=\"x8\" bitsize=\"64\"/><reg name=\"x9\" bitsize=\"64\"/><reg name=\"x10\" bitsize=\"64\"/><reg name=\"x11\" bitsize=\"64\"/>"
    "<reg name=\"x12\" bitsize=\"64\"/><reg name=\"x13\" bitsize=\"64\"/><reg name=\"x14\" bitsize=\"64\"/><reg name=\"x15\" bitsize=\"64\"/>"
    "<reg name=\"x16\" bitsize=\"64\"/><reg name=\"x17\" bitsize=\"64\"/><reg name=\"x18\" bitsize=\"64\"/><reg name=\"x19\" bitsize=\"64\"/>"
    "<reg name=\"x20\" bitsize=\"64\"/><reg name=\"x21\" bitsize=\"64\"/><reg name=\"x22\" bitsize=\"64\"/><reg name=\"x23\" bitsize=\"64\"/>"
    "<reg name=\"x24\" bitsize=\"64\"/><reg name=\"x25\" bitsize=\"64\"/><reg name=\"x26\" bitsize=\"64\"/><reg name=\"x27\" bitsize=\"64\"/>"
    "<reg name=\"x28\" bitsize=\"64\"/><reg name=\"x29\" bitsize=\"64\"/><reg name=\"x30\" bitsize=\"64\"/>"
    "<reg name=\"sp\" bitsize=\"64\" type=\"data_ptr\"/><reg name=\"pc\" bitsize=\"64\" type=\"code_ptr\"/>"
    "<reg name=\"cpsr\" bitsize=\"32\"/></feature>"
    "<feature name=\"org.gnu.gdb.aarch64.fpu\">"
    "<reg name=\"v0\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v1\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v2\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v3\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"v4\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v5\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v6\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v7\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"v8\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v9\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v10\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v11\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"v12\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v13\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v14\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v15\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"v16\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v17\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v18\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v19\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"v20\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v21\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v22\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v23\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"v24\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v25\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v26\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v27\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"v28\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v29\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v30\" bitsize=\"128\" type=\"uint128\"/><reg name=\"v31\" bitsize=\"128\" type=\"uint128\"/>"
    "<reg name=\"fpsr\" bitsize=\"32\"/><reg name=\"fpcr\" bitsize=\"32\"/></feature></target>";

/* One piece of a qXfer object: 'm' more follows, 'l' last. */
static void xfer(const char *data, size_t total, const char *range)
{
    unsigned long offset = 0, length = 0;
    sscanf(range, "%lx,%lx", &offset, &length);
    if (length > sizeof(out) - 2) length = sizeof(out) - 2;
    if (offset >= total) { reply("l"); return; }
    size_t n = total - offset < length ? total - offset : length;
    out[0] = offset + n < total ? 'm' : 'l';
    memcpy(out + 1, data + offset, n);
    reply_n(out, n + 1);
}

static int stop_signal(uint64_t esr)
{
    unsigned ec = (unsigned)(esr >> 26) & 63;
    return ec == 0x3c || ec == 0x30 || ec == 0x32 || ec == 0x34 ? 5 : ec == 0 || ec == 0x18 ? 4 : ec == 0x2c ? 8 : 11;
}
/* Controller lock held. Reports why the target is stopped. */
static void report_stop(struct proc *p, struct thread *t, int signal)
{
    if (!p) { reply("W00"); return; }
    if (t) cur_g = cur_c = t->tid;
    snprintf(out, sizeof(out), "T%02xthread:%x;", signal, t ? t->tid : cur_g);
    reply(out);
}
/* While the target runs: has a thread stopped, or the process gone? */
static void poll_target(void)
{
    if (!running) return;
    struct proc *p = target();
    if (!p) {
        running = 0; gdb_attached_pid = 0;
        reply("W00");
        return;
    }
    struct thread *hit = NULL;
    pthread_mutex_lock(&gdb_lock);
    if (gdb_events) {
        for (struct thread *t = p->threads; t; t = t->next)
            if (t->dbg_stop && !t->dbg_reported && !hit) hit = t;
        if (hit) hit->dbg_reported = 1;
        gdb_events = 0;
        for (struct thread *t = p->threads; t; t = t->next) if (t->dbg_stop && !t->dbg_reported) ++gdb_events;
    }
    pthread_mutex_unlock(&gdb_lock);
    if (hit) {
        stop_all(p);
        running = 0;
        report_stop(p, hit, stop_signal(hit->dbg_esr));
    }
}
static void interrupt_target(void)
{
    struct proc *p = target();
    if (p) stop_all(p);
    running = 0;
    report_stop(p, p ? thread_of(p, cur_c) ? thread_of(p, cur_c) : thread_of(p, 0) : NULL, 2);
}
/* vCont actions "c", "s:tid", "C0b:tid", ...: the first that names the
 * thread or names none applies to it. */
static void resume(const char *actions)
{
    struct proc *p = target();
    if (!p) { reply("W00"); return; }
    load_breakpoints(p);
    for (struct thread *t = p->threads; t; t = t->next) {
        if (t->finished || !t->started) continue;
        int action = 0;
        for (const char *a = actions; a && *a && !action; ) {
            int kind = *a, tid = -1;
            const char *end = strchr(a, ';'), *colon = strchr(a, ':');
            if (colon && (!end || colon < end)) {
                const char *id = colon + 1;
                if (*id == 'p') { id = strchr(id, '.'); id = id ? id + 1 : ""; }
                tid = !strncmp(id, "-1", 2) ? -1 : (int)strtol(id, NULL, 16);
            }
            if (tid <= 0 || tid == t->tid) action = kind == 'S' ? 's' : kind;
            a = end ? end + 1 : NULL;
        }
        if (action == 'c' || action == 's' || action == 'C') resume_thread_as(p, t, action);
    }
    running = 1;
}

static void monitor(const char *command)
{
    char text[8192];
    size_t o = 0;
    if (!strncmp(command, "procs", 5)) {
        for (struct proc *p = procs; p && o < sizeof(text) - 200; p = p->next)
            if (p->mm && !p->zombie) o += (size_t)snprintf(text + o, sizeof(text) - o, "%d%s %d threads %s\n", p->pid, p->pid == gdb_attached_pid ? "*" : "", p->nthreads, p->cmd);
    } else if (!strncmp(command, "target ", 7)) {
        gdb_target_pid = atoi(command + 7); gdb_target_exe = NULL;
        o = (size_t)snprintf(text, sizeof(text), "next connection debugs pid %d\n", gdb_target_pid);
    } else if (!strncmp(command, "faults ", 7)) {
        want_faults = !strncmp(command + 7, "on", 2);
        struct proc *p = target();
        if (p) api->debug_domain(p->mm->domain, AROS_RESTRICTED_DEBUG_BREAK | (want_faults ? AROS_RESTRICTED_DEBUG_FAULTS : 0));
        o = (size_t)snprintf(text, sizeof(text), "stop on every fault the program would handle: %s\n", want_faults ? "on" : "off");
    } else if (!strncmp(command, "maps", 4)) {
        struct proc *p = target();
        size_t n = 0;
        char *maps = p ? mm_maps_text(p->mm, &n) : NULL;
        if (maps) { o = n < sizeof(text) - 1 ? n : sizeof(text) - 1; memcpy(text, maps, o); free(maps); }
    } else if (!strncmp(command, "exe", 3)) {
        struct proc *p = target();
        if (p) o = (size_t)snprintf(text, sizeof(text), "%s\n", p->exe);
    } else o = (size_t)snprintf(text, sizeof(text), "procs | target PID | exe | faults on|off | maps\n");
    if (o > (sizeof(out) - 1) / 2) o = (sizeof(out) - 1) / 2;
    put_hex(out, text, o);
    reply(out);
}

static void packet(char *p);
static void packet_job(void *p) { packet(p); }
static void poll_job(void *unused) { (void)unused; poll_target(); }
static void interrupt_job(void *unused) { (void)unused; interrupt_target(); }
static void detach_job(void *unused) { (void)unused; detach(); }
static void attach_job(void *result) { *(int *)result = attach(gdb_target_pid); }
static void packet(char *p)
{
    struct AROSRestrictedDebugContext c;
    unsigned char regs[REG_BYTES];
    struct proc *tp;
    struct thread *t;
    switch (p[0]) {
    case '?':
        tp = target(); report_stop(tp, tp ? thread_of(tp, cur_g) : NULL, 5);        return;
    case 'q':
        if (!strncmp(p, "qSupported", 10)) { reply("PacketSize=10000;qXfer:features:read+;qXfer:auxv:read+;qXfer:exec-file:read+;vContSupported+;QStartNoAckMode+;hwbreak+"); return; }
        if (!strncmp(p, "qXfer:features:read:target.xml:", 31)) { xfer(target_xml, sizeof(target_xml) - 1, p + 31); return; }
        if (!strncmp(p, "qXfer:auxv:read::", 17)) {
            if ((tp = target()) && tp->auxv_words) xfer((const char *)tp->auxv, tp->auxv_words * 8, p + 17); else reply("E01");
            return;
        }
        if (!strncmp(p, "qXfer:exec-file:read:", 21)) {
            char *range = strchr(p + 21, ':');
            if ((tp = target()) && range) xfer(tp->exe, strlen(tp->exe), range + 1); else reply("E01");
            return;
        }
        if (!strcmp(p, "qProcessInfo")) {
            static const char triple[] = "aarch64-unknown-linux-musl";
            int o = snprintf(out, sizeof(out), "pid:%x;ostype:linux;endian:little;ptrsize:8;triple:", gdb_attached_pid);
            *put_hex(out + o, triple, sizeof(triple) - 1) = 0;
            strcat(out, ";");
            reply(out);
            return;
        }
        if (!strcmp(p, "qC")) { snprintf(out, sizeof(out), "QC%x", cur_g); reply(out); return; }
        if (!strcmp(p, "qAttached") || !strncmp(p, "qAttached:", 10)) { reply("1"); return; }
        if (!strcmp(p, "qfThreadInfo")) {
            size_t o = 0;
            out[o++] = 'm';
            if ((tp = target()))
                for (t = tp->threads; t && o < sizeof(out) - 16; t = t->next)
                    if (!t->finished && t->started) o += (size_t)snprintf(out + o, sizeof(out) - o, "%s%x", o > 1 ? "," : "", t->tid);
            out[o] = 0; reply(out);
            return;
        }
        if (!strcmp(p, "qsThreadInfo")) { reply("l"); return; }
        if (!strncmp(p, "qThreadExtraInfo,", 17)) {
            char text[64];
            int tid = (int)strtol(p + 17, NULL, 16);
            tp = target(); t = tp ? thread_of(tp, tid) : NULL;
            snprintf(text, sizeof(text), "%s", !t ? "gone" : t->dbg_stop ? "stopped" : context_get(tp, t, &c) && (c.state & AROS_RESTRICTED_DEBUG_IN_HANDLER) ? "in a system call" : "suspended");
            put_hex(out, text, strlen(text)); reply(out);
            return;
        }
        if (!strncmp(p, "qRcmd,", 6)) {
            char command[128];
            size_t k = get_hex(p + 6, command, sizeof(command) - 1);
            command[k] = 0;
            monitor(command);
            return;
        }
        break;
    case 'Q':
        if (!strcmp(p, "QStartNoAckMode")) { reply("OK"); no_ack = 1; return; }
        break;
    case 'H': {
        int tid = !strncmp(p + 2, "-1", 2) ? 0 : (int)strtol(p + 2, NULL, 16);
        if (p[1] == 'g') { if (tid > 0) cur_g = tid; } else if (p[1] == 'c') cur_c = tid;
        reply("OK");
        return;
    }
    case 'T': {
        tp = target(); t = tp ? thread_of(tp, (int)strtol(p + 1, NULL, 16)) : NULL;        reply(t ? "OK" : "E01");
        return;
    }
    case 'g': case 'p': case 'G': case 'P': {
        tp = target(); t = tp ? thread_of(tp, cur_g) : NULL;
        int ok = t && context_get(tp, t, &c);
        if (ok) {
            size_t offset, span;
            regs_pack(&c, regs);
            if (p[0] == 'g') put_hex(out, regs, sizeof(regs));
            else if (p[0] == 'p') {
                span = reg_span((unsigned)strtoul(p + 1, NULL, 16), &offset);
                if (span) put_hex(out, regs + offset, span); else ok = 0;
            } else {
                if (p[0] == 'G') ok = get_hex(p + 1, regs, sizeof(regs)) == sizeof(regs);
                else {
                    char *eq = strchr(p, '=');
                    span = reg_span((unsigned)strtoul(p + 1, NULL, 16), &offset);
                    ok = eq && span && get_hex(eq + 1, regs + offset, span) == span;
                }
                if (ok) { regs_unpack(&c, regs); ok = api->debug_context(tp->mm->domain, t->channel, &c, 1); }
                if (ok) strcpy(out, "OK");
            }
        }
        reply(ok ? out : "E01");
        return;
    }
    case 'm': case 'M': {
        unsigned long long address = 0, length = 0;
        static unsigned char data[32768];
        char *colon = strchr(p, ':');
        sscanf(p + 1, "%llx,%llx", &address, &length);
        if (length > sizeof(data)) length = sizeof(data);
        tp = target();
        int ok = tp != NULL;
        if (ok && p[0] == 'm') {
            /* A debugger reads across the end of a mapping: give it what is there. */
            size_t got = 0;
            while (got < length) {
                size_t k = (size_t)(PAGE - ((address + got) & (PAGE - 1)));
                if (k > length - got) k = (size_t)(length - got);
                if (!mm_read(tp->mm, address + got, data + got, k)) break;
                got += k;
            }
            ok = got > 0 || !length;
            put_hex(out, data, got);
        } else if (ok) {
            ok = colon && get_hex(colon + 1, data, (size_t)length) == length && mm_write(tp->mm, address, data, (size_t)length);
            strcpy(out, "OK");
        }
        reply(ok ? out : "E14");
        return;
    }
    case 'Z': case 'z': {
        unsigned long long address = 0;
        unsigned i;
        if (p[1] != '0' && p[1] != '1') break;      /* instruction breakpoints only */
        sscanf(p + 3, "%llx", &address);
        for (i = 0; i < breakpoint_count && breakpoints[i] != address; ++i) ;
        if (p[0] == 'Z' && i == breakpoint_count) {
            if (breakpoint_count == AROS_RESTRICTED_DEBUG_BREAKPOINTS) { reply("E28"); return; }
            breakpoints[breakpoint_count++] = address;
        } else if (p[0] == 'z' && i < breakpoint_count) breakpoints[i] = breakpoints[--breakpoint_count];
        tp = target();
        int ok = tp && api->debug_breakpoints(tp->mm->domain, breakpoints, breakpoint_count);
        if (!ok && p[0] == 'Z') --breakpoint_count;
        reply(ok ? "OK" : "E28");
        return;
    }
    case 'c': resume("c"); return;
    case 's': { char a[24]; snprintf(a, sizeof(a), "s:%x", cur_c > 0 ? cur_c : cur_g); resume(a); return; }
    case 'C': resume("C"); return;
    case 'v':
        if (!strcmp(p, "vCont?")) { reply("vCont;c;C;s;S"); return; }
        if (!strncmp(p, "vCont;", 6)) { resume(p + 6); return; }
        if (!strncmp(p, "vAttach;", 8)) {
            int pid = (int)strtol(p + 8, NULL, 16);
            detach();
            if (attach(pid)) { tp = target(); report_stop(tp, tp ? thread_of(tp, 0) : NULL, 5); }
            else reply("E01");
            return;
        }
        if (!strcmp(p, "vMustReplyEmpty")) { reply(""); return; }
        break;
    case 'D': detach(); reply("OK"); return;
    case 'k': detach(); return;
    }
    reply("");
}

/* Reads what the debugger sent: packets, acknowledgements, the interrupt byte. */
static int serve_input(void)
{
    static char in[70000];
    static size_t have;
    LONG k = recv(client, (APTR)(in + have), (LONG)(sizeof(in) - have - 1), 0);
    if (k < 0) LOG("[LXGDB] receive failed, errno %ld (%lu bytes held)\n", (long)Errno(), (unsigned long)have);
    if (k <= 0) return 0;
    have += (size_t)k;
    for (;;) {
        size_t i = 0;
        while (i < have && in[i] != '$' && in[i] != 3) ++i;
        if (i == have) { have = 0; return 1; }
        if (in[i] == 3) {
            memmove(in, in + i + 1, have - i - 1); have -= i + 1;
            if (running) on_first(interrupt_job, NULL);
            continue;
        }
        char *hash = memchr(in + i, '#', have - i);
        if (!hash || (size_t)(hash - in) + 3 > have) {
            memmove(in, in + i, have - i); have -= i;
            return have < sizeof(in) - 1;
        }
        size_t n = (size_t)(hash - (in + i + 1)), used = (size_t)(hash - in) + 3;
        static char body[70000];
        memcpy(body, in + i + 1, n); body[n] = 0;
        memmove(in, in + used, have - used); have -= used;
        if (!no_ack) send_all("+", 1);
        on_first(packet_job, body);
    }
}

static void *gdb_main(void *unused)
{
    (void)unused;
    gdb_socket_base = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!gdb_socket_base) { LOG("[LXGDB] no bsdsocket.library\n"); return NULL; }
    LONG listener = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    struct sockaddr_in address = {0};
    address.sin_len = sizeof(address); address.sin_family = AF_INET;
    address.sin_port = htons((unsigned short)gdb_port);
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (listener < 0 || bind(listener, (struct sockaddr *)&address, sizeof(address)) || listen(listener, 1)) {
        LOG("[LXGDB] cannot listen on port %d\n", gdb_port);
        return NULL;
    }
    LOG("[LXGDB] listening on port %d\n", gdb_port);
    for (;;) {
        socklen_t length = sizeof(address);
        client = (int)accept(listener, (struct sockaddr *)&address, &length);
        if (client < 0) { usleep(100000); continue; }
        setsockopt(client, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        no_ack = 0; breakpoint_count = 0;
        int attached = 0;
        on_first(attach_job, &attached);
        if (!attached) LOG("[LXGDB] no process to debug (pid %d, exe %s)\n", gdb_target_pid, gdb_target_exe ? gdb_target_exe : "-");
        unsigned rounds = 0;
        while (attached) {
            /* bsdsocket numbers are system-wide and pass FD_SETSIZE: size the
             * set for the number accept() returned, as net.c does. */
            static ULONG readable[0x10000 / 32];
            struct timeval wait = {0, 10000};
            if (client >= 0x10000) { LOG("[LXGDB] descriptor %d out of range\n", client); break; }
            memset(readable, 0, (size_t)(client / 32 + 1) * 4);
            readable[client / 32] |= 1UL << (client % 32);
            LONG ready = WaitSelect(client + 1, (fd_set *)readable, NULL, NULL, &wait, NULL);
            if (ready < 0) { LOG("[LXGDB] wait failed, errno %ld, descriptor %d, round %u, attached %d\n", (long)Errno(), client, rounds, gdb_attached_pid); break; }
            ++rounds;
            if (ready > 0 && !serve_input()) break;
            if (running) on_first(poll_job, NULL);
        }
        if (gdb_attached_pid) on_first(detach_job, NULL);
        CloseSocket(client); client = -1;
        LOG("[LXGDB] debugger disconnected\n");
    }
    return NULL;
}

void gdb_start(void)
{
    pthread_t thread;
    if (gdb_port <= 0) return;
    if (api->version < 40 ||
        api->size < offsetof(struct AROSRestrictedAPI, debug_breakpoints) + sizeof(api->debug_breakpoints)) {
        LOG("[LXGDB] the kernel has no debug service (restricted API %u, need 40)\n", api->version);
        return;
    }
    if (pthread_create(&thread, NULL, gdb_main, NULL)) LOG("[LXGDB] cannot start\n");
}

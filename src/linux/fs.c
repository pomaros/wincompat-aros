/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Linux file namespace for guest processes.
 *   /tmp, /dev/shm  in-memory tree; files are shared memory files
 *   /dev/...        null, zero, random, urandom, tty (absent)
 *   /proc/...       self/exe, self/fd/N, cpuinfo, meminfo, self/maps
 *   everything else the disk tree under ROOT (VMWORK0:linux by default)
 * The disk is FAT: characters FAT or AROS cannot store are escaped as %XX,
 * and a symbolic link is a small file named <name>.@sl holding its target. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <utime.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/entropy.h>
#include <dos/exall.h>
#include "host.h"
#include "hostio.h"
struct Library *EntropyBase;
/* Optional one-use seed from the launcher's OS CSPRNG. The VM's firmware
 * does not currently deliver a hardware seed to entropy.resource. */
int fs_seed_random(const char *path)
{
    unsigned char seed[65];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(seed, 1, sizeof(seed), f);
    int ok = n == 64 && !ferror(f);
    fclose(f);
    if (ok && !EntropyBase) EntropyBase = OpenResource((CONST_STRPTR)"entropy.resource");
    ok = ok && EntropyBase && DeleteFile((CONST_STRPTR)path);
    if (ok) {
        AddEntropy(seed, 64, 256);
        LOG("[LX] random provider entropy.resource seeded from one-use launch file; sources=%lu\n",
            (unsigned long)GetEntropyInfo());
    }
    for (size_t i = 0; i < sizeof(seed); ++i) ((volatile unsigned char *)seed)[i] = 0;
    return ok;
}
struct disk_orphan { int refs, fd; char path[MAX_PATH * 2]; };
static long disk_unlink_open(const char *lp, const char *np);
static struct file *disk_files; /* every open F_DISK file (fs_renameat) */
static void timeset_report(const char *lp, unsigned char st[128]);
/* Every refused disk operation returns through here: one debugger breakpoint
 * (tools/lxsym.py fs_fail) sees the error (x0), the operation (x1) and the
 * path (x2) with the caller's stack. */
__attribute__((noinline, used)) long fs_fail(long err, const char *what, const char *path)
{
    __asm__ volatile("" ::: "memory");
    LOG("[LXFS] %s %s failed %ld native errno=%d\n", what, path, err, errno);
    return err;
}
/* A file open for writing is locked by its handle: the AROS handler refuses
 * Lock/Examine on it and posixc's readdir leaves it out. Linux still lists
 * and stats it, so these answers come from the open handle. */
static int disk_known(struct file *f);
static unsigned pmode_of(const char *lp, unsigned type_and_default);
static struct file *disk_open_at(const char *lp)
{
    for (struct file *f = disk_files; f; f = f->disk_next)
        if (!f->orphan && f->native >= 0 && !strcmp(f->path, lp)) return f;
    return NULL;
}
/* The same lock also refuses a second open of that file. Every access seeks
 * to its own file position, so a second Linux open can share the native
 * handle: dup the one already open, a writable one when writes are wanted. */
static int disk_share(const char *lp, int want_write)
{
    struct file *best = NULL;
    for (struct file *f = disk_files; f; f = f->disk_next) {
        if (f->orphan || f->native < 0 || strcmp(f->path, lp)) continue;
        int w = (f->native_mode & O_ACCMODE) != O_RDONLY;
        if (!best || (want_write && w)) best = f;
    }
    if (!best || (want_write && (best->native_mode & O_ACCMODE) == O_RDONLY)) return -1;
    return dup(best->native);
}

#define LX_ENOENT 2
#define LX_EIO 5
#define LX_EBADF 9
#define LX_EACCES 13
#define LX_EEXIST 17
#define LX_ENOTDIR 20
#define LX_EISDIR 21
#define LX_EINVAL 22
#define LX_ENOSPC 28
#define LX_ESPIPE 29
#define LX_ENAMETOOLONG 36
#define LX_ENOTEMPTY 39
#define LX_ELOOP 40
#define LX_EXDEV 18

static long disk_io_error(struct file *f,const char *operation,uint64_t offset,size_t count,int native_error)
{
    long error;
    switch (native_error) {
    case ENOSPC: error=28;break;
    case EFBIG: error=27;break;
    case EOVERFLOW: error=75;break;
    case EINVAL: error=22;break;
    case EACCES: error=13;break;
    case EBADF: error=9;break;
    case EROFS: error=30;break;
    case ENOMEM: error=12;break;
    case EINTR: error=4;break;
    default: error=5;break;
    }
    LOG("[LXFSIO] op=%s offset=%llu count=%llu native_errno=%d linux_errno=%ld path=%s\n",
        operation,(unsigned long long)offset,(unsigned long long)count,native_error,error,f->path);
    return -error;
}

#define S_DIR 0040000
#define S_REG 0100000
#define S_LNK 0120000
#define S_CHR 0020000
#define S_FIFO 0010000
#define S_SOCK 0140000

#define SYMSUFFIX ".@sl"

/* Shared directory listings are on (--no-dircache turns them off): with
 * disk transfers out of the lock, listings were the first thing left under
 * it, and launches from the same starting state went from 25-31 s to 24-25 s.
 * The read-ahead window is off (--readahead): it passes its test but showed
 * no gain. */
#ifndef FS_READAHEAD
#define FS_READAHEAD 0
#endif
#ifndef FS_DIRCACHE
#define FS_DIRCACHE 1
#endif
int fs_no_readahead = !FS_READAHEAD, fs_no_dircache = !FS_DIRCACHE;
static char root[256] = "VMWORK0:linux";

void fs_init(const char *r) { if (r && *r) snprintf(root, sizeof(root), "%s", r); }

static uint64_t hash_path(const char *s)
{
    uint64_t h = 1469598103934665603ULL;
    while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211ULL; }
    return h | 1;
}

/* Inode numbers. Wine identifies files by (device, inode): its sharing
 * checks, file mappings and rename logic all key on it. A number derived
 * from the path gave a file created under a renamed file's old name that
 * file's identity (CASC's new temp index "had a user-mapped section"). A
 * path gets a fresh number when first seen, keeps it across renames and
 * loses it when unlinked. */
#define INOTAB 4096
static struct inoent { struct inoent *next; uint64_t ino; char path[]; } *inotab[INOTAB];
static uint64_t next_ino = 0x10000;
static struct inoent **ino_slot(const char *lp) { return &inotab[hash_path(lp) % INOTAB]; }
static uint64_t ino_of(const char *lp)
{
    struct inoent **head = ino_slot(lp);
    for (struct inoent *e = *head; e; e = e->next) if (!strcmp(e->path, lp)) return e->ino;
    struct inoent *e = malloc(sizeof(*e) + strlen(lp) + 1);
    if (!e) return hash_path(lp);
    strcpy(e->path, lp); e->ino = next_ino++; e->next = *head; *head = e;
    return e->ino;
}
static int ino_under(const char *path, const char *top)
{
    size_t n = strlen(top);
    return !strncmp(path, top, n) && (path[n] == 0 || path[n] == '/');
}
/* Remove lp and everything below it; with to, re-add them under to. */
static void ino_move(const char *lp, const char *to)
{
    struct inoent *moved = NULL;
    size_t n = strlen(lp);
    for (int i = 0; i < INOTAB; ++i)
        for (struct inoent **l = &inotab[i]; *l;) {
            struct inoent *e = *l;
            if (ino_under(e->path, lp) || (to && ino_under(e->path, to))) {
                *l = e->next;
                if (to && ino_under(e->path, lp)) { e->next = moved; moved = e; } else free(e);
            } else l = &e->next;
        }
    while (moved) {
        struct inoent *e = moved; moved = e->next;
        char np[MAX_PATH];
        snprintf(np, sizeof(np), "%s%s", to, e->path + n);
        struct inoent *f = malloc(sizeof(*f) + strlen(np) + 1);
        if (f) { strcpy(f->path, np); f->ino = e->ino; struct inoent **head = ino_slot(np); f->next = *head; *head = f; }
        free(e);
    }
}

/* ---- in-memory tree (/tmp, /dev/shm) ------------------------------------- */
struct mnode {
    struct mnode *next;
    char path[MAX_PATH];
    int type;                 /* S_DIR, S_REG, S_LNK, S_SOCK */
    struct memfile *mf;
    char *link;
    void *sock;               /* bound listening socket */
    unsigned mode;
    uint64_t mtime;
};
static struct mnode *mtree;

static int is_mem_path(const char *p)
{
    return !strcmp(p, "/tmp") || !strncmp(p, "/tmp/", 5) ||
           !strcmp(p, "/dev/shm") || !strncmp(p, "/dev/shm/", 9);
}
static struct mnode *mfind(const char *p)
{
    if (!strcmp(p, "/tmp") || !strcmp(p, "/dev/shm")) {
        static struct mnode tmpdir = {.type = S_DIR, .mode = 01777};
        snprintf(tmpdir.path, sizeof(tmpdir.path), "%s", p);
        return &tmpdir;
    }
    for (struct mnode *n = mtree; n; n = n->next) if (!strcmp(n->path, p)) return n;
    return NULL;
}
static int parent_exists(const char *p)
{
    char d[MAX_PATH];
    snprintf(d, sizeof(d), "%s", p);
    char *s = strrchr(d, '/');
    if (!s || s == d) return 1;
    *s = 0;
    if (is_mem_path(d)) { struct mnode *n = mfind(d); return n && n->type == S_DIR; }
    return 1;
}
static struct mnode *mcreate(const char *p, int type)
{
    struct mnode *n = calloc(1, sizeof(*n));
    if (!n) return NULL;
    snprintf(n->path, sizeof(n->path), "%s", p);
    n->type = type;
    n->mode = type == S_DIR ? 0700 : 0600;
    n->mtime = now_us();
    n->next = mtree;
    mtree = n;
    return n;
}
static void mremove(struct mnode *n)
{
    for (struct mnode **l = &mtree; *l; l = &(*l)->next)
        if (*l == n) { *l = n->next; break; }
    if (n->mf) memfile_put(n->mf);
    free(n->link);
    free(n);
}
/* used by ipc.c for bound unix sockets */
int mem_bind_socket(const char *path, void *sock)
{
    if (!is_mem_path(path)) return -LX_EACCES;
    if (mfind(path)) return -98; /* EADDRINUSE */
    if (!parent_exists(path)) return -LX_ENOENT;
    struct mnode *n = mcreate(path, S_SOCK);
    if (!n) return -12;
    n->sock = sock;
    return 0;
}
void *mem_find_socket(const char *path)
{
    struct mnode *n = mfind(path);
    return n && n->type == S_SOCK ? n->sock : NULL;
}
void mem_forget_socket(void *sock)
{
    for (struct mnode *n = mtree; n; n = n->next) if (n->sock == sock) n->sock = NULL;
}

/* ---- native names ------------------------------------------------------------ */
static int bad_char(unsigned char c)
{
    return c < 32 || c == ':' || c == '\\' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || c == '%';
}
static void encode_component(const char *in, char *out, size_t cap)
{
    size_t o = 0, n = strlen(in);
    for (size_t i = 0; i < n && o + 4 < cap; ++i) {
        unsigned char c = (unsigned char)in[i];
        int trailing = (i == n - 1) && (c == '.' || c == ' ') && strcmp(in, ".") && strcmp(in, "..");
        if (bad_char(c) || trailing) o += snprintf(out + o, cap - o, "%%%02X", c);
        else out[o++] = (char)c;
    }
    out[o] = 0;
}
static void decode_component(const char *in, char *out, size_t cap)
{
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 1 < cap; ++i) {
        if (in[i] == '%' && in[i + 1] && in[i + 2]) {
            unsigned v;
            if (sscanf(in + i + 1, "%2X", &v) == 1) { out[o++] = (char)v; i += 2; continue; }
        }
        out[o++] = in[i];
    }
    out[o] = 0;
}
int native_path(const char *lp, char *out, size_t cap)
{
    size_t o = (size_t)snprintf(out, cap, "%s", root);
    if (o >= cap) return 0;
    const char *p = lp;
    while (*p == '/') ++p;
    while (*p) {
        const char *e = strchr(p, '/');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        char comp[256], enc[800];
        if (len >= sizeof(comp)) return 0;
        memcpy(comp, p, len); comp[len] = 0;
        encode_component(comp, enc, sizeof(enc));
        /* In DOS a slash immediately after a device or assign means parent. */
        const char *separator = o && (out[o - 1] == ':' || out[o - 1] == '/') ? "" : "/";
        o += (size_t)snprintf(out + o, cap - o, "%s%s", separator, enc);
        if (o >= cap) return 0;
        p += len;
        while (*p == '/') ++p;
    }
    return 1;
}

/* Positive directory/link lookups avoid DOS packets for every path component.
 * Namespace mutations invalidate their affected subtrees, retaining unrelated
 * library and drive-prefix lookups. Missing paths and regular files are not
 * cached. As with this controller's directory snapshots, native changes made
 * outside the controller are not an independently watched namespace. */
#define KCACHE 4096
static struct kentry { char *path; int kind; char *target; } kcache[KCACHE];
static unsigned khash(const char *s) { unsigned h = 2166136261u; while (*s) h = (h ^ (unsigned char)*s++) * 16777619u; return h; }
static void kcache_invalidate(const char *lp)
{
    size_t n = strlen(lp);
    for (int i = 0; i < KCACHE; ++i) {
        struct kentry *e = &kcache[i];
        /* Native disk names are case-insensitive; several Linux spellings
         * can therefore refer to the same cached native directory or link. */
        if (e->path && !strncasecmp(e->path, lp, n) &&
            (!e->path[n] || e->path[n] == '/' || (n == 1 && lp[0] == '/'))) {
            free(e->path); free(e->target); e->path = e->target = NULL;
        }
    }
}
static int kcache_get(const char *lp, char *target, size_t tcap)
{
    struct kentry *e = &kcache[khash(lp) % KCACHE];
    if (!e->path || strcmp(e->path, lp)) return 0;
    if (target && e->target) snprintf(target, tcap, "%s", e->target);
    return e->kind;
}
static void kcache_put(const char *lp, int kind, const char *target)
{
    struct kentry *e = &kcache[khash(lp) % KCACHE];
    free(e->path); free(e->target);
    e->path = strdup(lp); e->kind = kind; e->target = target ? strdup(target) : NULL;
}

/* Native existence: 0 none, S_DIR, S_REG, S_LNK (via the link file). */
static char kind_path[MAX_PATH * 2];
static int disk_kind_uncached(const char *lp, char *target, size_t tcap);
/* What the native file system said of a path that is a regular file or does
 * not exist. Wine asks about the same paths again and again while it looks
 * for a module, and each question is a millisecond. An answer stands while
 * no call that changes the file system has gone through the controller
 * (hostio.h) and for a second at most, since files also arrive from outside. */
struct sentry { char *path; int kind; uint64_t size, mtime, when; unsigned generation; };
#define SCACHE 4096
static struct sentry scache[SCACHE];
static struct stat kind_stat;
static int kind_stat_valid;
static struct sentry *scache_find(const char *lp)
{
    struct sentry *e = &scache[khash(lp) % SCACHE];
    if (!e->path || e->generation != host_fs_generation || strcmp(e->path, lp) ||
        now_us() - e->when > 1000000) return NULL;
    return e;
}
static void scache_put(const char *lp, int kind, uint64_t size, uint64_t mtime)
{
    struct sentry *e = &scache[khash(lp) % SCACHE];
    if (!e->path || strcmp(e->path, lp)) { free(e->path); e->path = strdup(lp); }
    e->kind = kind; e->size = size; e->mtime = mtime; e->when = now_us(); e->generation = host_fs_generation;
}
static int disk_kind(const char *lp, char *target, size_t tcap)
{
    int kind = kcache_get(lp, target, tcap);
    if (kind) return kind;
    struct sentry *known = scache_find(lp);
    if (known && !disk_open_at(lp)) return known->kind;
    char t[MAX_PATH];
    kind_stat_valid = 0;
    kind = disk_kind_uncached(lp, t, sizeof(t));
    if (!kind) scache_put(lp, 0, 0, 0);
    else if (kind == S_REG && kind_stat_valid) scache_put(lp, S_REG, (uint64_t)kind_stat.st_size, (uint64_t)kind_stat.st_mtime);
    if (kind == S_DIR) kcache_put(lp, kind, NULL);
    else if (kind == S_LNK) kcache_put(lp, kind, t);
    if (target && kind == S_LNK) snprintf(target, tcap, "%s", t);
    return kind;
}
static int disk_kind_uncached(const char *lp, char *target, size_t tcap)
{
    /* An attached open disk handle proves the current regular-file identity.
     * Native stat otherwise tries a lock which that same open may refuse. */
    if (disk_open_at(lp)) return S_REG;
    char *np = kind_path;
    if (!native_path(lp, np, sizeof(kind_path))) return 0;
    DOING(np, 0x5);
    struct stat st;
    if (!strcmp(lp, "/") || !stat(np, &st)) {
        if (!strcmp(lp, "/")) return S_DIR;
        kind_stat = st; kind_stat_valid = 1;
        return S_ISDIR(st.st_mode) ? S_DIR : S_REG;
    }
    char lnk[MAX_PATH * 2 + 8];
    snprintf(lnk, sizeof(lnk), "%s" SYMSUFFIX, np);
    int fd = open(lnk, O_RDONLY);
    if (fd < 0) return 0;
    if (target) {
        ssize_t n = read(fd, target, tcap - 1);
        target[n > 0 ? n : 0] = 0;
    }
    close(fd);
    return S_LNK;
}

/* ---- procfs ------------------------------------------------------------------ */
static struct proc *proc_of(struct proc *self, const char *pidpart, const char **rest)
{
    if (!strncmp(pidpart, "self", 4)) { *rest = pidpart + 4; return self; }
    if (!strncmp(pidpart, "thread-self", 11)) { *rest = pidpart + 11; return self; }
    char *end;
    long pid = strtol(pidpart, &end, 10);
    if (end == pidpart) return NULL;
    *rest = end;
    for (struct proc *q = procs; q; q = q->next) if (q->pid == pid && !q->zombie) return q;
    return NULL;
}
/* readlink for /proc entries: 1 found (target set), 0 not a proc link */
static int proc_link(struct proc *self, const char *p, char *out, size_t cap)
{
    if (strncmp(p, "/proc/", 6)) return 0;
    const char *rest;
    struct proc *q = proc_of(self, p + 6, &rest);
    if (!q) return 0;
    if (!strcmp(rest, "/exe")) { snprintf(out, cap, "%s", q->exe); return 1; }
    if (!strcmp(rest, "/cwd")) { snprintf(out, cap, "%s", q->cwd); return 1; }
    if (!strncmp(rest, "/fd/", 4)) {
        int fd = atoi(rest + 4);
        struct file *f = fd_get(q, fd);
        if (!f) return 0;
        if (f->path[0]) snprintf(out, cap, "%s", f->path);
        else snprintf(out, cap, f->type == F_PIPE ? "pipe:[%llu]" : "socket:[%llu]", (unsigned long long)(uintptr_t)f);
        return 1;
    }
    return 0;
}
static char *proc_text(struct proc *self, const char *p, size_t *len)
{
    if (!strncmp(p, "/proc/net/", 10)) return net_proc_text(p, len);
    char *buf = malloc(8192);
    if (!buf) return NULL;
    buf[0] = 0;
    if (!strcmp(p, "/proc/cpuinfo")) {
        size_t o = 0;
        for (unsigned i = 0; i < host_ncpu && o + 600 < 8192; ++i)
            o += (size_t)snprintf(buf + o, 8192 - o,
                "processor\t: %d\nBogoMIPS\t: 48.00\nFeatures\t: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm jscvt fcma lrcpc dcpop sha3 asimddp sha512 asimdfhm dit uscat ilrcpc flagm ssbs sb paca pacg dcpodp flagm2 frint\n"
                "CPU implementer\t: 0x61\nCPU architecture: 8\nCPU variant\t: 0x0\nCPU part\t: 0x000\nCPU revision\t: 0\n\n", i);
    } else if (!strcmp(p, "/proc/meminfo")) {
        /* The machine's memory as exec counts it: programs size their caches and judge their requirements from it. */
        unsigned long long total = (unsigned long long)AvailMem(MEMF_TOTAL) / 1024, avail = (unsigned long long)AvailMem(MEMF_ANY) / 1024;
        snprintf(buf, 8192, "MemTotal:       %8llu kB\nMemFree:        %8llu kB\nMemAvailable:   %8llu kB\nSwapTotal:             0 kB\nSwapFree:              0 kB\n", total, avail, avail);
    } else if (!strncmp(p, "/proc/", 6)) {
        const char *rest;
        struct proc *q = proc_of(self, p + 6, &rest);
        if (!q) { free(buf); return NULL; }
        if (!strcmp(rest, "/maps")) { free(buf); return mm_maps_text(q->mm, len); }
        if ( !strcmp(rest, "/environ") || !strcmp(rest, "/cmdline") || !strcmp(rest, "/mountinfo") || !strcmp(rest, "/mounts")) ;
        else if (!strcmp(rest, "/stat")) snprintf(buf, 8192, "%d (wine) R %d %d %d 0 -1 0 0 0 0 0 0 0 0 0 20 0 1 0 0 0 0\n", q->pid, q->ppid, q->pgid, q->pgid);
        else if (!strcmp(rest, "/status")) snprintf(buf, 8192, "Name:\twine\nState:\tR (running)\nTgid:\t%d\nPid:\t%d\nPPid:\t%d\nTracerPid:\t0\nUid:\t1000\t1000\t1000\t1000\nGid:\t1000\t1000\t1000\t1000\n", q->pid, q->pid, q->ppid);
        else { free(buf); return NULL; }
    } else if (!strcmp(p, "/proc/mounts") || !strcmp(p, "/etc/mtab")) {
        snprintf(buf, 8192, "rootfs / rootfs rw 0 0\ntmpfs /tmp tmpfs rw 0 0\n");
    } else { free(buf); return NULL; }
    *len = strlen(buf);
    return buf;
}

/* /sys/devices/system/cpu as Wine reads it: CPU list, topology (one
 * package, one thread per core) and MIDR. */
static char *sys_text(const char *p, size_t *len)
{
    static const char base[] = "/sys/devices/system/cpu/";
    if (strncmp(p, base, sizeof(base) - 1)) return NULL;
    const char *r = p + sizeof(base) - 1;
    char *buf = malloc(256);
    if (!buf) return NULL;
    unsigned cpu;
    int used = 0;
    if (!strcmp(r, "online") || !strcmp(r, "present") || !strcmp(r, "possible"))
        snprintf(buf, 256, host_ncpu > 1 ? "0-%u\n" : "0\n", host_ncpu - 1);
    else if (sscanf(r, "cpu%u/%n", &cpu, &used) == 1 && used && cpu < host_ncpu) {
        const char *f = r + used;
        if (!strcmp(f, "topology/physical_package_id")) snprintf(buf, 256, "0\n");
        else if (!strcmp(f, "topology/core_id") || !strcmp(f, "topology/thread_siblings_list") ||
                 !strcmp(f, "topology/core_cpus_list")) snprintf(buf, 256, "%u\n", cpu);
        else if (!strcmp(f, "topology/thread_siblings") || !strcmp(f, "topology/core_cpus"))
            snprintf(buf, 256, "%llx\n", 1ULL << cpu);
        else if (!strcmp(f, "regs/identification/midr_el1") && host_idregs[0] == 0x4000)
            snprintf(buf, 256, "0x%016llx\n", (unsigned long long)host_idregs[1]);
        else { free(buf); return NULL; }
    } else { free(buf); return NULL; }
    *len = strlen(buf);
    return buf;
}

/* ---- resolution ----------------------------------------------------------------- */
static void push(char *out, const char *comp)
{
    size_t n = strlen(out);
    if (n > 1 || (n == 1 && out[0] != '/')) strcat(out, "/");
    else if (!n) strcat(out, "/");
    strcat(out, comp);
}
static void pop(char *out)
{
    char *s = strrchr(out, '/');
    if (!s) { strcpy(out, "/"); return; }
    if (s == out) out[1] = 0;
    else *s = 0;
}

/* Linux absolute path, symbolic links resolved (the last one only when follow). */
int path_resolve(struct proc *p, int dirfd, const char *in, char *out, int follow)
{
    char work[MAX_PATH * 2];
    if (!in[0]) {
        if (fd_get(p, dirfd)) { snprintf(out, MAX_PATH, "%s", p->fds[dirfd].f->path); return 0; }
        return -LX_ENOENT;
    }
    if (in[0] == '/') snprintf(work, sizeof(work), "%s", in);
    else {
        const char *base = p->cwd;
        if (dirfd != -100) {
            if (!fd_get(p, dirfd)) return -LX_EBADF;
            base = p->fds[dirfd].f->path;
        }
        snprintf(work, sizeof(work), "%s/%s", base, in);
    }
    int links = 0;
    char cur[MAX_PATH * 2];
    strcpy(cur, "/");
    char *rest = work;
    for (;;) {
        while (*rest == '/') ++rest;
        if (!*rest) break;
        char *e = strchr(rest, '/');
        size_t len = e ? (size_t)(e - rest) : strlen(rest);
        char comp[256];
        if (len >= sizeof(comp)) return -LX_ENAMETOOLONG;
        memcpy(comp, rest, len); comp[len] = 0;
        rest += len;
        if (!strcmp(comp, ".")) continue;
        if (!strcmp(comp, "..")) { pop(cur); continue; }
        push(cur, comp);
        int last = 1;
        for (char *q = rest; *q; ++q) if (*q != '/') { last = 0; break; }
        if (last && !follow) continue;
        char target[MAX_PATH];
        int kind = 0;
        if (proc_link(p, cur, target, sizeof(target))) kind = S_LNK;
        else if (is_mem_path(cur)) {
            struct mnode *n = mfind(cur);
            if (n && n->type == S_LNK) { kind = S_LNK; snprintf(target, sizeof(target), "%s", n->link); }
        } else if (strncmp(cur, "/proc", 5) && strncmp(cur, "/dev", 4) && strncmp(cur, "/sys", 4)) {
            kind = disk_kind(cur, target, sizeof(target));
        }
        if (kind != S_LNK) continue;
        if (++links > 40) return -LX_ELOOP;
        if (target[0] == '[' || !strncmp(target, "pipe:", 5) || !strncmp(target, "socket:", 7)) continue;
        char next[MAX_PATH * 2];
        pop(cur);
        if (target[0] == '/') snprintf(next, sizeof(next), "%s%s", target, rest);
        else snprintf(next, sizeof(next), "%s/%s%s", cur, target, rest);
        if (target[0] == '/') strcpy(cur, "/");
        snprintf(work, sizeof(work), "%s", next);
        rest = work;
        if (target[0] == '/') continue;
        /* relative: next already contains cur; restart from root */
        strcpy(cur, "/");
    }
    if (strlen(cur) >= MAX_PATH) return -LX_ENAMETOOLONG;
    strcpy(out, cur);
    return 0;
}

/* ---- stat --------------------------------------------------------------------- */
static void put32(unsigned char *b, size_t o, uint32_t v) { memcpy(b + o, &v, 4); }
static void put64(unsigned char *b, size_t o, uint64_t v) { memcpy(b + o, &v, 8); }
static void fill_stat(unsigned char st[128], uint64_t ino, unsigned mode, uint64_t size, uint64_t mtime_s, uint64_t rdev)
{
    memset(st, 0, 128);
    put64(st, 0, 0x801);          /* st_dev */
    put64(st, 8, ino);
    put32(st, 16, mode);
    put32(st, 20, 1);             /* nlink */
    put32(st, 24, 1000);
    put32(st, 28, 1000);
    put64(st, 32, rdev);
    put64(st, 48, size);
    put32(st, 56, 4096);
    put64(st, 64, (size + 511) / 512);
    put64(st, 72, mtime_s); put64(st, 88, mtime_s); put64(st, 104, mtime_s);
}

static int dev_kind(const char *p)
{
    if (!strcmp(p, "/dev/mixer")) return 5;
    if (!strcmp(p, "/dev/dsp")) return 6;
    if (!strcmp(p, "/dev/null")) return 1;
    if (!strcmp(p, "/dev/zero")) return 2;
    if (!strcmp(p, "/dev/urandom") || !strcmp(p, "/dev/random")) return 3;
    if (!strcmp(p, "/dev") || !strcmp(p, "/proc") || !strcmp(p, "/proc/self") || !strcmp(p, "/proc/self/fd") || !strcmp(p, "/sys")) return 4;
    return 0;
}

long fs_stat_path(struct proc *p, int dirfd, const char *path, int flags, unsigned char st[128])
{
    char lp[MAX_PATH];
    int follow = !(flags & 0x100);
    if (!path[0] && (flags & 0x1000)) {
        if (!fd_get(p, dirfd)) return -LX_EBADF;
        return fs_fstat(p->fds[dirfd].f, st);
    }
    long rc = path_resolve(p, dirfd, path, lp, follow);
    if (rc) return rc;
    if (!strcmp(lp, "/dev/ntsync") && host_no_ntsync) return -LX_ENOENT;
    if (!strcmp(lp, "/dev/ntsync")) { fill_stat(st, ino_of(lp), S_CHR | 0600, 0, 0, 0); return 0; }
    int dk = dev_kind(lp);
    if (dk == 4) { fill_stat(st, ino_of(lp), S_DIR | 0555, 0, 0, 0); return 0; }
    if (dk == 5 || dk == 6) { fill_stat(st, ino_of(lp), S_CHR | 0666, 0, 0, dk == 5 ? 0xe00 : 0xe03); return 0; }
    if (dk) { fill_stat(st, ino_of(lp), S_CHR | 0666, 0, 0, dk == 1 ? 0x103 : dk == 2 ? 0x105 : 0x109); return 0; }
    char target[MAX_PATH];
    if (proc_link(p, lp, target, sizeof(target))) {
        fill_stat(st, ino_of(lp), S_LNK | 0777, strlen(target), 0, 0);
        return 0;
    }
    if (!strncmp(lp, "/proc/", 6)) {
        size_t len;
        char *t = proc_text(p, lp, &len);
        if (t) { free(t); fill_stat(st, ino_of(lp), S_REG | 0444, 0, 0, 0); return 0; }
        const char *rest;
        struct proc *q = proc_of(p, lp + 6, &rest);
        if (q && (!*rest || !strcmp(rest, "/fd"))) { fill_stat(st, ino_of(lp), S_DIR | 0555, 0, 0, 0); return 0; }
        return -LX_ENOENT;
    }
    if (!strncmp(lp, "/sys/", 5) || !strncmp(lp, "/dev/", 5)) {
        if (!is_mem_path(lp)) return -LX_ENOENT;
    }
    if (is_mem_path(lp)) {
        struct mnode *n = mfind(lp);
        if (!n) return -LX_ENOENT;
        uint64_t size = n->mf ? n->mf->size : n->link ? strlen(n->link) : 0;
        fill_stat(st, ino_of(lp), n->type | n->mode, size, n->mtime / 1000000, 0);
        return 0;
    }
    int kind = disk_kind(lp, target, sizeof(target));
    if (!kind) return -LX_ENOENT;
    if (kind == S_LNK) { fill_stat(st, ino_of(lp), S_LNK | 0777, strlen(target), 0, 0); return 0; }
    if (kind == S_DIR) { fill_stat(st, ino_of(lp), pmode_of(lp, S_DIR | 0755), 4096, 0, 0); return 0; }
    char np[MAX_PATH * 2];
    native_path(lp, np, sizeof(np));
    struct stat ns;
    /* The attached handle already identifies this name. Query it directly:
     * a native path stat may first wait for a lock that our writable open
     * itself prevents. Detached/replaced handles are excluded by disk_open_at. */
    struct file *held = disk_open_at(lp);
    struct sentry *known = held ? NULL : scache_find(lp);
    if (known && known->kind == S_REG) {
        fill_stat(st, ino_of(lp), pmode_of(lp, S_REG | 0755), known->size, known->mtime, 0);
        timeset_report(lp, st);
        return 0;
    }
    if (held) {
        if (!disk_known(held)) return -LX_ENOENT;
        fill_stat(st, ino_of(lp), pmode_of(lp, S_REG | 0755), held->known_size, held->known_mtime, 0);
        timeset_report(lp, st);
        return 0;
    }
    if (stat(np, &ns)) return -LX_ENOENT;
    fill_stat(st, ino_of(lp), pmode_of(lp, S_REG | 0755), (uint64_t)ns.st_size, (uint64_t)ns.st_mtime, 0);
    timeset_report(lp, st);
    return 0;
}

/* ---- file times ------------------------------------------------------------------
 * A program that installs or updates files sets their times and later
 * compares them with what it recorded; an updater that finds another time
 * takes the file for damaged and installs it again, at every start. The
 * native file system stamps a written file when it is closed, and refuses to
 * date a file that is open, so a time set meanwhile is kept here, reported by
 * stat, and written to the file once nothing holds it open. */
struct timeset { struct timeset *next; char path[MAX_PATH]; int64_t mtime; };
static struct timeset *timesets;
static struct timeset **timeset_find(const char *lp)
{
    struct timeset **l = &timesets;
    while (*l && strcmp((*l)->path, lp)) l = &(*l)->next;
    return l;
}
static void timeset_report(const char *lp, unsigned char st[128])
{
    struct timeset *t = *timeset_find(lp);
    if (t) { put64(st, 72, (uint64_t)t->mtime); put64(st, 88, (uint64_t)t->mtime); put64(st, 104, (uint64_t)t->mtime); }
}
static void timeset_apply(const char *lp)
{
    struct timeset **l = timeset_find(lp), *t = *l;
    if (!t || disk_open_at(lp)) return;
    char np[MAX_PATH * 2];
    if (!native_path(lp, np, sizeof(np))) return;
    struct utimbuf times = {(time_t)t->mtime, (time_t)t->mtime};
    if (utime(np, &times)) return; /* kept, and reported, until it can be written */
    ++DISK_GEN(ino_of(lp));
    *l = t->next;
    free(t);
}
static void timeset_moved(const char *from, const char *to)
{
    size_t n = strlen(from);
    for (struct timeset *t = timesets; t; t = t->next) {
        if (strncmp(t->path, from, n) || (t->path[n] && t->path[n] != '/')) continue;
        char moved[MAX_PATH];
        snprintf(moved, sizeof(moved), "%s%s", to, t->path + n);
        snprintf(t->path, sizeof(t->path), "%s", moved);
    }
}
/* utimensat and futimens: times is {atime s, atime ns, mtime s, mtime ns} or
 * NULL for now. Only the modification time exists natively. */
/* ---- file modes ------------------------------------------------------------------
 * The native file system has no Unix modes, and Wine keeps a file's NT
 * security descriptor in its mode: setting a descriptor is a chmod, reading it
 * back is a stat. Without modes every descriptor a program set was lost, and
 * the Battle.net Agent, finding the rights it had just given its folder
 * missing, declared its installation broken and reinstalled itself at every
 * start. Modes set here are kept in a table, written to /.lxmodes at the root
 * of the Linux tree (one "mode path" line per change, the last one wins) and
 * reported by stat. Paths that were never changed keep the default. */
int fs_load_file(const char *lp, unsigned char **data, size_t *size);
struct pmode { struct pmode *next; char *path; unsigned mode; };
static struct pmode *pmodes[1024];
static int pmodes_loaded;
static unsigned pmode_hash(const char *s) { unsigned h = 5381; while (*s) h = h * 33 + (unsigned char)*s++; return h % 1024; }
static struct pmode **pmode_slot(const char *lp)
{
    struct pmode **l = &pmodes[pmode_hash(lp)];
    while (*l && strcmp((*l)->path, lp)) l = &(*l)->next;
    return l;
}
static void pmode_put(const char *lp, unsigned mode)
{
    struct pmode **l = pmode_slot(lp);
    if (!*l) {
        struct pmode *m = calloc(1, sizeof(*m));
        if (!m || !(m->path = strdup(lp))) { free(m); return; }
        *l = m;
    }
    (*l)->mode = mode & 07777;
}
/* The table file is a journal: every change appends a line and the last line
 * of a path wins. Left alone it only grows (26 MiB and 188 801 lines for
 * 22 046 paths after two weeks of launches) and every start reads all of it.
 * When more than half of it is superseded lines, write the current table to a
 * new file and put it in place of the journal, unless another controller
 * appended to the journal in the meantime. */
static void pmode_compact(const char *np, size_t journal_size)
{
    char tmp[MAX_PATH * 2 + 8];
    snprintf(tmp, sizeof(tmp), "%s.new", np);
    FILE *out = fopen(tmp, "w");
    if (!out) return;
    int ok = 1;
    for (unsigned b = 0; b < 1024 && ok; ++b)
        for (struct pmode *m = pmodes[b]; m && ok; m = m->next)
            if (m->mode != 0755 && fprintf(out, "%o %s\n", m->mode, m->path) < 0) ok = 0;
    if (fclose(out)) ok = 0;
    struct stat st;
    if (ok && !stat(np, &st) && (size_t)st.st_size == journal_size && !remove(np) && !rename(tmp, np)) return;
    remove(tmp);
}
static void pmode_load(void)
{
    if (pmodes_loaded) return;
    pmodes_loaded = 1;
    unsigned char *data; size_t size;
    if (!fs_load_file("/.lxmodes", &data, &size)) return;
    char *line = (char *)data;
    unsigned long lines = 0, paths = 0;
    while (line && *line) {
        char *end = strchr(line, '\n');
        if (end) *end = 0;
        char *space = strchr(line, ' ');
        if (space && space[1] == '/') {
            if (!*pmode_slot(space + 1)) ++paths;
            pmode_put(space + 1, (unsigned)strtoul(line, NULL, 8));
            ++lines;
        }
        line = end ? end + 1 : NULL;
    }
    free(data);
    char np[MAX_PATH * 2];
    if (lines > 4096 && lines > 2 * paths && native_path("/.lxmodes", np, sizeof(np))) pmode_compact(np, size);
}
static void pmode_set(const char *lp, unsigned mode)
{
    pmode_load();
    struct pmode *known = *pmode_slot(lp);
    /* Wine sets the same descriptor again and again: write changes only */
    if (known ? known->mode == (mode & 07777) : (mode & 07777) == 0755) return;
    pmode_put(lp, mode);
    char np[MAX_PATH * 2], text[MAX_PATH + 16];
    if (!native_path("/.lxmodes", np, sizeof(np))) return;
    int fd = open(np, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;
    int n = snprintf(text, sizeof(text), "%o %s\n", mode & 07777, lp);
    if (n > 0 && lseek(fd, 0, SEEK_END) >= 0) write(fd, text, (size_t)n);
    close(fd);
}
/* A new file or directory takes the mode its creator asked for, as on Linux
 * (Wine passes the one its inherited security descriptor gives). A path
 * reused after a delete must not keep the old file's mode either. */
static void pmode_created(const char *lp, unsigned mode)
{
    pmode_load();
    struct pmode *known = *pmode_slot(lp);
    if (!known && (mode & 07777) == 0755) return;
    if (known && known->mode == (mode & 07777)) return;
    pmode_set(lp, (mode & 07777) == 0755 && known ? 0755 : mode);
}
/* The mode stat reports for a disk path: its type with the kept permissions, or the default */
static unsigned pmode_of(const char *lp, unsigned type_and_default)
{
    pmode_load();
    struct pmode *m = *pmode_slot(lp);
    return m ? (type_and_default & 0170000) | m->mode : type_and_default;
}
static void pmode_moved(const char *from, const char *to)
{
    pmode_load();
    size_t n = strlen(from);
    for (unsigned b = 0; b < 1024; ++b)
        for (struct pmode *m = pmodes[b]; m; m = m->next) {
            if (strncmp(m->path, from, n) || (m->path[n] && m->path[n] != '/')) continue;
            char moved[MAX_PATH];
            snprintf(moved, sizeof(moved), "%s%s", to, m->path + n);
            pmode_set(moved, m->mode);
        }
}
long fs_chmod(struct proc *p, int dirfd, const char *path, struct file *f, unsigned mode)
{
    char lp[MAX_PATH];
    if (f) {
        if ((f->type != F_DISK && f->type != F_DIR) || f->orphan) return 0;
        snprintf(lp, sizeof(lp), "%s", f->path);
    } else {
        long rc = path_resolve(p, dirfd, path, lp, 1);
        if (rc) return rc;
        if (is_mem_path(lp) || dev_kind(lp)) return 0;
        if (!disk_kind(lp, NULL, 0)) return -LX_ENOENT;
    }
    pmode_set(lp, mode);
    return 0;
}

long fs_utimens(struct proc *p, int dirfd, const char *path, struct file *f, const int64_t *times)
{
    char lp[MAX_PATH];
    if (f) {
        if (f->type != F_DISK || f->orphan) return 0;
        snprintf(lp, sizeof(lp), "%s", f->path);
    } else {
        long rc = path_resolve(p, dirfd, path, lp, 1);
        if (rc) return rc;
        if (is_mem_path(lp) || dev_kind(lp)) return 0;
        int kind = disk_kind(lp, NULL, 0);
        if (!kind) return -LX_ENOENT;
        if (kind != S_REG) return 0;
    }
    int64_t now = (int64_t)(realtime_us() / 1000000);
    if (times && times[3] == 0x3ffffffe) return 0; /* UTIME_OMIT */
    int64_t mtime = !times || times[3] == 0x3fffffff ? now : times[2];
    struct timeset **l = timeset_find(lp);
    if (!*l) {
        *l = calloc(1, sizeof(**l));
        if (!*l) return -12;
        snprintf((*l)->path, sizeof((*l)->path), "%s", lp);
    }
    (*l)->mtime = mtime;
    timeset_apply(lp);
    return 0;
}

unsigned disk_ino_gen[4096];
/* Size and time of an open disk file. Only this controller writes the files it
 * opens, so an answer stays true until a write, truncation or time change on
 * the same inode, through any descriptor, bumps its generation. */
static int disk_known(struct file *f)
{
    if (f->known && f->known_gen == DISK_GEN(f->ino)) return 1;
    struct stat ns;
    if (fstat(f->native, &ns)) return 0;
    f->known_size = (uint64_t)ns.st_size; f->known_mtime = (uint64_t)ns.st_mtime;
    f->known_gen = DISK_GEN(f->ino); f->known = 1;
    return 1;
}
/* After this descriptor changed the file: others forget, this one knows. */
static void disk_changed(struct file *f, uint64_t size)
{
    ++DISK_GEN(f->ino);
    f->known_size = size; f->known_mtime = realtime_us() / 1000000;
    f->known_gen = DISK_GEN(f->ino); f->known = 1;
}
void disk_forget(struct file *f) { ++DISK_GEN(f->ino); f->known = 0; }

long fs_fstat(struct file *f, unsigned char st[128])
{
    switch (f->type) {
    case F_DISK: {
        if (!disk_known(f)) return -LX_EIO;
        fill_stat(st, f->ino, f->orphan ? S_REG | 0755 : pmode_of(f->path, S_REG | 0755), f->known_size, f->known_mtime, 0);
        if (f->orphan) put32(st, 20, 0);
        else timeset_report(f->path, st);
        return 0;
    }
    case F_MEM: fill_stat(st, f->ino, S_REG | 0600, f->mf->size, 0, 0); return 0;
    case F_DMA: fill_stat(st, f->ino, S_REG | (f->mf->dma_writable ? 0600 : 0400), f->mf->size, 0, 0); return 0;
    case F_DIR: fill_stat(st, f->ino, pmode_of(f->path, S_DIR | 0755), 4096, 0, 0); return 0;
    case F_PROCDIR: fill_stat(st, f->ino, S_DIR | 0755, 4096, 0, 0); return 0;
    case F_PIPE: fill_stat(st, (uintptr_t)f->pipe, S_FIFO | 0600, 0, 0, 0); return 0;
    case F_SOCK: fill_stat(st, (uintptr_t)f->sock, S_SOCK | 0777, 0, 0, 0); return 0;
    case F_OSS: fill_stat(st, f->ino, S_CHR | 0666, 0, 0, f->pcm ? 0xe03 : 0xe00); return 0;
    case F_NTSYNC: fill_stat(st, (uintptr_t)f->nt, S_CHR | 0600, 0, 0, 0); return 0;
    case F_NTOBJ: fill_stat(st, (uintptr_t)f->nt, S_REG | 0600, 0, 0, 0); return 0;
    case F_CONSOLE: fill_stat(st, 2, S_CHR | 0620, 0, 0, 0x8800); return 0;
    case F_NULL: fill_stat(st, 3, S_CHR | 0666, 0, 0, 0x103); return 0;
    case F_ZERO: fill_stat(st, 4, S_CHR | 0666, 0, 0, 0x105); return 0;
    case F_RANDOM: fill_stat(st, 5, S_CHR | 0666, 0, 0, 0x109); return 0;
    default: fill_stat(st, (uintptr_t)f, 0600, 0, 0, 0); return 0;
    }
}

/* Linux AArch64 statfs layout. Disk-backed objects share ROOT's volume;
 * querying ROOT avoids locking a file already held open for writing. Virtual
 * namespaces retain their separate capacity model; they are not disk space. */
long fs_statfs(struct proc *p, struct file *f, const char *path, uint64_t st[15])
{
    char lp[MAX_PATH];
    int disk;
    if (f) {
        disk = f->type == F_DISK ||
            (f->type == F_DIR && !is_mem_path(f->path) && !dev_kind(f->path));
    } else {
        if (!path[0]) return -LX_ENOENT;
        long rc = path_resolve(p, -100, path, lp, 1);
        if (rc) return rc;
        unsigned char status[128];
        if ((rc = fs_stat_path(p, -100, lp, 0, status))) return rc;
        disk = !is_mem_path(lp) && !dev_kind(lp) && strncmp(lp, "/proc/", 6) && strncmp(lp, "/sys/", 5);
    }
    uint64_t result[15] = {0x01021994, 4096, 1 << 24, 1 << 23, 1 << 23, 1 << 20, 1 << 19, 0, 255, 4096, 0};
    if (disk) {
        struct statvfs volume;
        if (statvfs(root, &volume)) return -LX_EIO;
        uint64_t unit = volume.f_frsize;
        if (!unit || volume.f_blocks < 0 || volume.f_bfree < 0 || volume.f_bavail < 0 ||
            volume.f_bfree > volume.f_blocks || volume.f_bavail > volume.f_bfree ||
            (uint64_t)volume.f_blocks > UINT64_MAX / unit) return -LX_EIO;
        /* statvfs does not supply a filesystem magic, inode counts or mount
         * flags. Leave those unknown rather than advertise tmpfs for disk. */
        memset(result, 0, sizeof(result));
        result[1] = result[9] = unit;
        result[2] = volume.f_blocks;
        result[3] = volume.f_bfree;
        result[4] = volume.f_bavail;
        result[8] = 255; /* namespace component limit, not statvfs's placeholder31 */
    }
    memcpy(st, result, sizeof(result));
    return 0;
}

/* ---- directories ---------------------------------------------------------------- */
/* Listings of disk directories, shared by the descriptors that list the same
 * directory. A program that looks names up without regard to case lists a
 * directory for every name it does not find at once, the same few
 * directories thousands of times. A listing stands until a name is added to
 * or removed from the directory through the controller (hostio.h tells), a
 * directory above it is renamed or removed, or it is a second old: names
 * also arrive from outside. Keyed by native path, compared without case as
 * the native volumes do. */
struct dirsnap { int refs; char *path; char **names; unsigned char *types; size_t n; uint64_t when; };
#define DCACHE 256
static struct dirsnap *dcache[DCACHE];
static unsigned dhash(const char *s, size_t n)
{
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; ++i) { unsigned char c = (unsigned char)s[i]; if (c >= 'A' && c <= 'Z') c += 32; h = (h ^ c) * 16777619u; }
    return h;
}
void dirsnap_put(struct dirsnap *s)
{
    if (!s || --s->refs > 0) return;
    for (size_t i = 0; i < s->n; ++i) free(s->names[i]);
    free(s->names); free(s->types); free(s->path); free(s);
}
static void dcache_drop(unsigned slot) { dirsnap_put(dcache[slot]); dcache[slot] = NULL; }
void fs_dir_changed(const char *np)
{
    /* the directory that holds the name */
    const char *cut = strrchr(np, '/');
    size_t parent = cut ? (size_t)(cut - np) : 0, n = strlen(np);
    if (parent) {
        unsigned slot = dhash(np, parent) % DCACHE;
        struct dirsnap *s = dcache[slot];
        if (s && strlen(s->path) == parent && !strncasecmp(s->path, np, parent)) dcache_drop(slot);
    }
    /* and, when the name is a directory, itself and everything below it */
    for (unsigned i = 0; i < DCACHE; ++i) {
        struct dirsnap *s = dcache[i];
        if (s && !strncasecmp(s->path, np, n) && (!s->path[n] || s->path[n] == '/')) dcache_drop(i);
    }
}
static struct dirsnap *dcache_find(const char *np)
{
    struct dirsnap *s = dcache[dhash(np, strlen(np)) % DCACHE];
    if (fs_no_dircache || !s || strcasecmp(s->path, np) || now_us() - s->when > 1000000) return NULL;
    return s;
}
static void dir_share(struct file *f, struct dirsnap *s)
{
    ++s->refs;
    f->snap = s; f->names = s->names; f->types = s->types; f->nnames = s->n;
}
/* f holds a listing of its own: make it the directory's shared one. */
static void dcache_keep(struct file *f, const char *np)
{
    struct dirsnap *s = calloc(1, sizeof(*s));
    if (!s) return;
    s->path = strdup(np);
    if (!s->path) { free(s); return; }
    s->names = f->names; s->types = f->types; s->n = f->nnames; s->when = now_us();
    s->refs = 2;                /* the table and f */
    f->snap = s;
    unsigned slot = dhash(np, strlen(np)) % DCACHE;
    dcache_drop(slot);
    dcache[slot] = s;
}

static void dir_add(struct file *f, const char *name, unsigned char type)
{
    if (!(f->nnames & 63)) {
        f->names = realloc(f->names, (f->nnames + 64) * sizeof(*f->names));
        f->types = realloc(f->types, f->nnames + 64);
    }
    f->names[f->nnames] = strdup(name);
    f->types[f->nnames] = type;
    ++f->nnames;
}
/* Fetch names and types together, without a posixc descriptor lookup and
 * directory-stream transition for every entry. ExAll also provides DOS's
 * fallback for handlers without a native bulk enumeration packet. */
static long disk_dir_snapshot_here(struct file *f, const char *np);
struct dir_snapshot_job { struct file *f; const char *np; long result; };
static void dir_snapshot_do(void *p) { struct dir_snapshot_job *j = p; j->result = disk_dir_snapshot_here(j->f, j->np); }
/* DOS locks by name, like the C library's calls, on the first task (hostio.h). */
static long disk_dir_snapshot(struct file *f, const char *np)
{
    struct dir_snapshot_job j = {f, np, 0};
    if (host_native_io) dir_snapshot_do(&j); else host_run(dir_snapshot_do, &j);
    return j.result;
}
static long disk_dir_snapshot_here(struct file *f, const char *np)
{
    enum { BYTES = 16384 };
    BPTR lock = Lock((CONST_STRPTR)np, ACCESS_READ);
    if (!lock) return -LX_ENOENT;
    struct ExAllControl *control = AllocDosObject(DOS_EXALLCONTROL, NULL);
    struct ExAllData *buffer = malloc(BYTES);
    long result = 0;
    if (!control || !buffer) { result = -12; goto done; }
    for (;;) {
        control->eac_Entries = 0;
        BOOL more = ExAll(lock, buffer, BYTES, ED_TYPE, control);
        LONG error = IoErr();
        struct ExAllData *entry = buffer;
        size_t minimum = offsetof(struct ExAllData, ed_Type) + sizeof(entry->ed_Type);
        if (control->eac_Entries > BYTES / minimum) result = -LX_EIO;
        for (ULONG i = 0; !result && i < control->eac_Entries; ++i) {
            uintptr_t at = (uintptr_t)entry, lo = (uintptr_t)buffer, hi = lo + BYTES;
            if (at < lo || at > hi - minimum || (at & (sizeof(void *) - 1))) { result = -LX_EIO; break; }
            uintptr_t name_at = (uintptr_t)entry->ed_Name;
            if (name_at < lo || name_at >= hi || !memchr(entry->ed_Name, 0, hi - name_at)) { result = -LX_EIO; break; }
            const char *native_name = (const char *)entry->ed_Name;
            if (strcmp(native_name, ".") && strcmp(native_name, "..")) {
                char raw[512], name[512];
                size_t n = strlen(native_name), suffix = strlen(SYMSUFFIX);
                unsigned char type = entry->ed_Type > 0 ? 4 : 8;
                if (n >= sizeof(raw)) { result = -LX_ENAMETOOLONG; break; }
                memcpy(raw, native_name, n + 1);
                if (n > suffix && !strcmp(raw + n - suffix, SYMSUFFIX)) { raw[n - suffix] = 0; type = 10; }
                decode_component(raw, name, sizeof(name));
                dir_add(f, name, type);
            }
            entry = entry->ed_Next;
        }
        if (result) {
            if (more) ExAllEnd(lock, buffer, BYTES, ED_TYPE, control);
            break;
        }
        if (!more) { if (error != ERROR_NO_MORE_ENTRIES) result = -LX_EIO; break; }
    }
done:
    free(buffer);
    if (control) FreeDosObject(DOS_EXALLCONTROL, control);
    UnLock(lock);
    return result;
}
static long dir_snapshot(struct proc *p, struct file *f, const char *lp)
{
    char np[MAX_PATH * 2];
    int disk = !is_mem_path(lp) && strncmp(lp, "/proc", 5) && strncmp(lp, "/sys", 4) && strcmp(lp, "/dev");
    if (disk) {
        native_path(lp, np, sizeof(np));
        struct dirsnap *kept = dcache_find(np);
        if (kept) { dir_share(f, kept); return 0; }
    }
    dir_add(f, ".", 4);
    dir_add(f, "..", 4);
    if (is_mem_path(lp)) {
        size_t n = strlen(lp);
        for (struct mnode *m = mtree; m; m = m->next)
            if (!strncmp(m->path, lp, n) && m->path[n] == '/' && !strchr(m->path + n + 1, '/'))
                dir_add(f, m->path + n + 1, m->type == S_DIR ? 4 : m->type == S_LNK ? 10 : m->type == S_SOCK ? 12 : 8);
        return 0;
    }
    if (!strncmp(lp, "/proc/", 6)) {
        const char *rest;
        struct proc *q = proc_of(p, lp + 6, &rest);
        if (q && !strcmp(rest, "/fd")) {
            for (unsigned i = 0; i < q->fd_capacity; ++i) if (q->fds[i].f) {
                char b[16]; snprintf(b, sizeof(b), "%u", i); dir_add(f, b, 10);
            }
            return 0;
        }
    }
    if (!strcmp(lp, "/dev")) { dir_add(f, "mixer", 2); dir_add(f, "dsp", 2); dir_add(f, "null", 2); dir_add(f, "zero", 2); dir_add(f, "urandom", 2); dir_add(f, "shm", 4); return 0; }
    if (!strncmp(lp, "/proc", 5) || !strncmp(lp, "/sys", 4)) return 0;
    DOING(np, 0x0d);
    long result = disk_dir_snapshot(f, np);
    if (result) return result;
    size_t ll = strlen(lp);
    for (struct file *o = disk_files; o; o = o->disk_next) {
        if (o->orphan || o->native < 0 || strncmp(o->path, lp, ll) || o->path[ll] != '/' || strchr(o->path + ll + 1, '/')) continue;
        int listed = 0;
        for (size_t k = 0; k < f->nnames && !listed; ++k) listed = !strcmp(f->names[k], o->path + ll + 1);
        if (!listed) dir_add(f, o->path + ll + 1, 8);
    }
    dcache_keep(f, np);
    return 0;
}

long fs_getdents(struct proc *p, struct file *f, uint64_t buf, size_t n)
{
    (void)p;
    if (f->type != F_DIR && f->type != F_PROCDIR) return -LX_ENOTDIR;
    if (f->dir_pending) {
        f->dir_pending = 0;
        long rc = dir_snapshot(p, f, f->path);
        if (rc) return rc;
    }
    unsigned char *out = malloc(n);
    if (!out) return -12;
    size_t o = 0;
    while (f->dirpos < f->nnames) {
        const char *name = f->names[f->dirpos];
        size_t reclen = (19 + strlen(name) + 1 + 7) & ~7ULL;
        if (o + reclen > n) break;
        uint64_t ino = hash_path(name) ^ f->ino, off = f->dirpos + 1;
        uint16_t rl = (uint16_t)reclen;
        memset(out + o, 0, reclen);
        memcpy(out + o, &ino, 8);
        memcpy(out + o + 8, &off, 8);
        memcpy(out + o + 16, &rl, 2);
        out[o + 18] = f->types[f->dirpos];
        strcpy((char *)out + o + 19, name);
        o += reclen;
        ++f->dirpos;
    }
    if (!o && f->dirpos < f->nnames) { free(out); return -LX_EINVAL; }
    long rc = (long)o;
    if (o && !mm_write(p->mm, buf, out, o)) rc = -14;
    free(out);
    return rc;
}

/* ---- open ---------------------------------------------------------------------- */
#define O_ACC 3
#define LO_CREAT 0100
#define LO_EXCL 0200
#define LO_TRUNC 01000
#define LO_APPEND 02000
#define LO_NONBLOCK 04000
#define LO_DIRECTORY 040000
#define LO_NOFOLLOW 0100000
#define LO_PATH 010000000
#define LO_TMPFILE 020000000

static int disk_mkdirs_parent(const char *np)
{
    (void)np;
    return 0;
}

long fs_openat(struct proc *p, int dirfd, const char *path, int flags, int mode, struct file **out)
{
    (void)mode;
    char lp[MAX_PATH];
    if (flags & LO_TMPFILE) {
        struct file *f = file_new(F_MEM);
        if (!f) return -12;
        f->mf = memfile_new();
        f->flags = flags & (O_ACC | LO_APPEND | LO_NONBLOCK);
        f->ino = (uintptr_t)f->mf;
        *out = f;
        return 0;
    }
    long rc = path_resolve(p, dirfd, path, lp, !(flags & LO_NOFOLLOW));
    if (rc) return rc;
    int dk = dev_kind(lp);
    if (dk) {
        struct file *f = file_new(dk == 1 ? F_NULL : dk == 2 ? F_ZERO : dk == 3 ? F_RANDOM : dk == 4 ? F_PROCDIR : F_OSS);
        if (!f) return -12;
        snprintf(f->path, sizeof(f->path), "%s", lp);
        f->flags = flags & (O_ACC | LO_APPEND | LO_NONBLOCK);
        f->ino = ino_of(lp);
        if (f->type == F_OSS && (rc = oss_open(f, dk == 5))) { file_put(f); return rc; }
        if (dk == 4 && (rc = dir_snapshot(p, f, lp))) { file_put(f); return rc; }
        *out = f;
        return 0;
    }
    if (!strcmp(lp, "/dev/ntsync")) return host_no_ntsync ? -LX_ENOENT : ntsync_open(out);
    if (!strcmp(lp, "/dev/tty")) return -6; /* ENXIO */
    if (!strcmp(lp, "/dev/aros-display")) {
        void *d = display_new(p->pid);
        if (!d) return -19;
        struct file *f = file_new(F_DISPLAY);
        f->disp = d;
        f->flags = 2 | (flags & LO_NONBLOCK);
        snprintf(f->path, sizeof(f->path), "%s", lp);
        *out = f;
        return 0;
    }
    if (!strncmp(lp, "/proc/", 6)) {
        size_t len;
        char *t = proc_text(p, lp, &len);
        if (t) {
            struct file *f = file_new(F_MEM);
            f->mf = memfile_new();
            memfile_pwrite(f->mf, t, len, 0);
            free(t);
            snprintf(f->path, sizeof(f->path), "%s", lp);
            f->ino = ino_of(lp);
            *out = f;
            return 0;
        }
        const char *rest;
        struct proc *q = proc_of(p, lp + 6, &rest);
        if (q && (!*rest || !strcmp(rest, "/fd"))) {
            struct file *f = file_new(F_PROCDIR);
            snprintf(f->path, sizeof(f->path), "%s", lp);
            f->ino = ino_of(lp);
            if ((rc = dir_snapshot(q, f, lp))) { file_put(f); return rc; }
            *out = f;
            return 0;
        }
        return -LX_ENOENT;
    }
    if (!strncmp(lp, "/sys/", 5)) {
        size_t len;
        char *t = sys_text(lp, &len);
        if (!t) return -LX_ENOENT;
        struct file *f = file_new(F_MEM);
        f->mf = memfile_new();
        memfile_pwrite(f->mf, t, len, 0);
        free(t);
        snprintf(f->path, sizeof(f->path), "%s", lp);
        f->ino = ino_of(lp);
        *out = f;
        return 0;
    }
    if (!strncmp(lp, "/dev/", 5) && !is_mem_path(lp)) return -LX_ENOENT;
    if (is_mem_path(lp)) {
        struct mnode *n = mfind(lp);
        if (n && (flags & LO_CREAT) && (flags & LO_EXCL)) return -LX_EEXIST;
        if (!n) {
            if (!(flags & LO_CREAT)) return -LX_ENOENT;
            if (!parent_exists(lp)) return -LX_ENOENT;
            n = mcreate(lp, S_REG);
            if (!n) return -12;
            n->mf = memfile_new();
            n->mode = mode & 07777;
        }
        if (n->type == S_DIR) {
            if ((flags & O_ACC) != 0) return -LX_EISDIR;
            struct file *f = file_new(F_DIR);
            snprintf(f->path, sizeof(f->path), "%s", lp);
            f->ino = ino_of(lp);
            if ((rc = dir_snapshot(p, f, lp))) { file_put(f); return rc; }
            *out = f;
            return 0;
        }
        if (flags & LO_DIRECTORY) return -LX_ENOTDIR;
        if (n->type == S_SOCK) return -6;
        struct file *f = file_new(F_MEM);
        f->mf = n->mf;
        ++n->mf->refs;
        if ((flags & LO_TRUNC) && (flags & O_ACC)) memfile_resize(f->mf, 0);
        f->flags = flags & (O_ACC | LO_APPEND | LO_NONBLOCK);
        snprintf(f->path, sizeof(f->path), "%s", lp);
        f->ino = ino_of(lp);
        *out = f;
        return 0;
    }
    char np[MAX_PATH * 2], target[MAX_PATH];
    if (!native_path(lp, np, sizeof(np))) return -LX_ENAMETOOLONG;
    int kind = disk_kind(lp, target, sizeof(target));
    if (kind == S_LNK) {
        if (flags & LO_PATH) {
            struct file *f = file_new(F_NULL);
            snprintf(f->path, sizeof(f->path), "%s", lp);
            *out = f;
            return 0;
        }
        return -LX_ELOOP;
    }
    if (kind && (flags & LO_CREAT) && (flags & LO_EXCL)) return -LX_EEXIST;
    if (kind == S_DIR || (!kind && (flags & LO_DIRECTORY))) {
        if (!kind) return -LX_ENOENT;
        if ((flags & O_ACC) != 0) return -LX_EISDIR;
        /* Wine opens a directory for every file it looks up or watches and
         * rarely lists it; reading a large one takes milliseconds. The
         * entries are read when they are first asked for. */
        struct file *f = file_new(F_DIR);
        snprintf(f->path, sizeof(f->path), "%s", lp);
        f->ino = ino_of(lp);
        f->dir_pending = 1;
        *out = f;
        return 0;
    }
    if (flags & LO_DIRECTORY) return -LX_ENOTDIR;
    if (!kind && !(flags & LO_CREAT)) return -LX_ENOENT;
    if (flags & LO_PATH) {
        struct file *f = file_new(F_NULL);
        snprintf(f->path, sizeof(f->path), "%s", lp);
        f->ino = ino_of(lp);
        *out = f;
        return 0;
    }
    int nf = 0;
    switch (flags & O_ACC) { case 0: nf = O_RDONLY; break; case 1: nf = O_WRONLY; break; default: nf = O_RDWR; }
    if (flags & LO_CREAT) nf |= O_CREAT;
    if (flags & LO_TRUNC) nf |= O_TRUNC;
    disk_mkdirs_parent(np);
    DOING(np, nf);
    int fd = open(np, nf, 0644), reopen_mode = nf & ~(O_CREAT | O_TRUNC);
    if (fd < 0) {
        int shared = disk_share(lp, (nf & O_ACCMODE) != O_RDONLY);
        if (shared >= 0) {
            if ((nf & O_TRUNC) && ftruncate(shared, 0)) {
                int error = errno; close(shared); errno = error;
            } else fd = shared;
        }
    }
    if (fd < 0 && (flags & O_ACC) == 2 && !(flags & LO_CREAT)) { fd = open(np, O_RDONLY); reopen_mode = O_RDONLY; }
    if (fd < 0) return errno == ENOENT ? -LX_ENOENT : errno == EEXIST ? -LX_EEXIST : fs_fail(-LX_EACCES, "open", lp);
    struct file *f = file_new(F_DISK);
    f->native = fd;
    f->native_mode = reopen_mode;
    f->disk_next = disk_files; disk_files = f;
    f->flags = flags & (O_ACC | LO_APPEND | LO_NONBLOCK);
    snprintf(f->path, sizeof(f->path), "%s", lp);
    f->ino = ino_of(lp);
    if (!kind && (flags & LO_CREAT)) pmode_created(lp, (unsigned)mode & ~p->umask);
    if (flags & (LO_TRUNC | LO_CREAT)) ++DISK_GEN(f->ino);
    if (flags & LO_TRUNC) shmap_truncate(f, 0);
    *out = f;
    return 0;
}

int fs_load_file(const char *lp, unsigned char **data, size_t *size)
{
    char np[MAX_PATH * 2];
    if (!native_path(lp, np, sizeof(np))) return 0;
    int fd = open(np, O_RDONLY);
    if (fd < 0) return 0;
    struct stat st;
    if (fstat(fd, &st)) { close(fd); return 0; }
    unsigned char *b = malloc((size_t)st.st_size + 1);
    if (!b) { close(fd); return 0; }
    size_t got = 0;
    while (got < (size_t)st.st_size) {
        ssize_t n = read(fd, b + got, (size_t)st.st_size - got);
        if (n <= 0) break;
        got += (size_t)n;
    }
    close(fd);
    *data = b;
    *size = got;
    return 1;
}

/* ---- namespace changes ---------------------------------------------------------- */
long fs_mkdirat(struct proc *p, int dirfd, const char *path, int mode)
{
    char lp[MAX_PATH];
    long rc = path_resolve(p, dirfd, path, lp, 0);
    if (rc) return rc;
    if (is_mem_path(lp)) {
        if (mfind(lp)) return -LX_EEXIST;
        if (!parent_exists(lp)) return -LX_ENOENT;
        struct mnode *n = mcreate(lp, S_DIR);
        if (n) n->mode = mode & 07777;
        return n ? 0 : -12;
    }
    if (disk_kind(lp, NULL, 0)) return -LX_EEXIST;
    char np[MAX_PATH * 2];
    native_path(lp, np, sizeof(np));
    if (mkdir(np, 0755)) return errno == ENOENT ? -LX_ENOENT : -LX_EACCES;
    pmode_created(lp, (unsigned)mode & ~p->umask);
    return 0;
}

long fs_unlinkat(struct proc *p, int dirfd, const char *path, int flags)
{
    char lp[MAX_PATH];
    long rc = path_resolve(p, dirfd, path, lp, 0);
    if (rc) return rc;
    int isdir = flags & 0x200;
    if (is_mem_path(lp)) {
        struct mnode *n = mfind(lp);
        if (!n || n == mfind("/tmp")) return -LX_ENOENT;
        if (isdir && n->type != S_DIR) return -LX_ENOTDIR;
        if (!isdir && n->type == S_DIR) return -LX_EISDIR;
        if (isdir) {
            size_t len = strlen(lp);
            for (struct mnode *m = mtree; m; m = m->next)
                if (!strncmp(m->path, lp, len) && m->path[len] == '/') return -LX_ENOTEMPTY;
        }
        mremove(n);
        kcache_invalidate(lp);
        ino_move(lp, NULL);
        return 0;
    }
    char np[MAX_PATH * 2], target[MAX_PATH];
    native_path(lp, np, sizeof(np));
    int kind = disk_kind(lp, target, sizeof(target));
    if (!kind) return -LX_ENOENT;
    if (kind == S_LNK) {
        char lnk[MAX_PATH * 2 + 8];
        snprintf(lnk, sizeof(lnk), "%s" SYMSUFFIX, np);
        if (unlink(lnk)) return -LX_EACCES;
        kcache_invalidate(lp);
        ino_move(lp, NULL);
        return 0;
    }
    if (isdir) {
        if (kind != S_DIR) return -LX_ENOTDIR;
        if (rmdir(np)) return fs_fail(errno == ENOTEMPTY ? -LX_ENOTEMPTY : -LX_EACCES, "rmdir", lp);
        kcache_invalidate(lp);
        ino_move(lp, NULL);
        return 0;
    }
    if (kind == S_DIR) return -LX_EISDIR;
    rc = disk_unlink_open(lp, np);
    if (rc) return rc;
    kcache_invalidate(lp);
    ino_move(lp, NULL);
    return 0;
}

/* AROS file systems refuse to examine, rename or move a file another handle
 * holds open; Linux allows it. A rename closes the native handles on the
 * moved path (reads and writes seek to f->pos each time, so nothing is
 * lost), renames, and reopens them under the new name. */
void disk_untrack(struct file *f)
{
    free(f->ra_buf); f->ra_buf = NULL; f->ra_valid = 0;
    for (struct file **l = &disk_files; *l; l = &(*l)->disk_next)
        if (*l == f) { *l = f->disk_next; break; }
    if (f->orphan) {
        struct disk_orphan *o = f->orphan;
        if (!--o->refs) { close(o->fd); unlink(o->path); free(o); }
    } else if (f->native >= 0) {
        close(f->native);
        f->native = -1;
        timeset_apply(f->path);
    }
}
static int under(const char *path, const char *top)
{
    size_t n = strlen(top);
    return !strncmp(path, top, n) && (path[n] == 0 || path[n] == '/');
}
static void disk_release_handles(const char *lp)
{
    for (struct file *f = disk_files; f; f = f->disk_next)
        if (!f->orphan && f->native >= 0 && under(f->path, lp)) { close(f->native); f->native = -1; }
}
static void disk_reacquire_handles(const char *from, const char *to)
{
    size_t n = strlen(from);
    /* FAT write handles require an exclusive lock. Reopen writable handles
     * before read-only aliases, otherwise the latter's shared lock prevents
     * the writable open and dup silently inherits a non-writable backing. */
    for (int writable = 1; writable >= 0; --writable)
    for (struct file *f = disk_files; f; f = f->disk_next) {
        if (f->orphan || f->native != -1 || !under(f->path, from)) continue; /* -2: detached */
        if (((f->native_mode & O_ACCMODE) != O_RDONLY) != writable) continue;
        if (to) {
            char moved[MAX_PATH];
            snprintf(moved, sizeof(moved), "%s%s", to, f->path + n);
            snprintf(f->path, sizeof(f->path), "%s", moved);
        }
        char np[MAX_PATH * 2];
        native_path(f->path, np, sizeof(np));
        f->native = open(np, f->native_mode);
        if (f->native < 0) {
            /* a second handle on the file: share the one reopened first */
            struct file *g = disk_files;
            for (; g; g = g->disk_next)
                if (g != f && !g->orphan && g->native >= 0 && !strcmp(g->path, f->path)) break;
            if (g && (!writable || (g->native_mode & O_ACCMODE) != O_RDONLY))
                f->native = dup(g->native);
        }
        if (f->native < 0) LOG("[LX] rename: reopening %s failed\n", f->path);
    }
}

/* Keep removed files outside the guest root until their last open reference
 * closes. Direct reads and shared-view writeback retain the original inode. */
static long disk_unlink_open(const char *lp, const char *np)
{
    if (!disk_open_at(lp)) return unlink(np) ? fs_fail(-LX_EACCES, "unlink", lp) : 0;
    struct disk_orphan *o = calloc(1, sizeof(*o));
    if (!o) return -12;
    static unsigned sequence;
    snprintf(o->path, sizeof(o->path), "%s.@unlinked-%llx-%u", root,
        (unsigned long long)now_us(), ++sequence);
    int mode = O_RDONLY;
    for (struct file *f = disk_files; f; f = f->disk_next)
        if (!f->orphan && !strcmp(f->path, lp) && (f->native_mode & O_ACCMODE) != O_RDONLY) mode = O_RDWR;
    disk_release_handles(lp);
    if (rename(np, o->path)) {
        disk_reacquire_handles(lp, NULL); free(o);
        return fs_fail(-LX_EACCES, "unlink move", lp);
    }
    o->fd = open(o->path, mode);
    if (o->fd < 0) {
        rename(o->path, np); disk_reacquire_handles(lp, NULL); free(o);
        return fs_fail(-LX_EACCES, "unlink reopen", lp);
    }
    for (struct file *f = disk_files; f; f = f->disk_next)
        if (!f->orphan && f->native == -1 && !strcmp(f->path, lp)) {
            f->orphan = o; f->native = o->fd; ++o->refs;
        }
    return 0;
}

long fs_renameat(struct proc *p, int od, const char *op, int nd, const char *npth)
{
    char a[MAX_PATH], b[MAX_PATH];
    long rc = path_resolve(p, od, op, a, 0);
    if (rc) return rc;
    rc = path_resolve(p, nd, npth, b, 0);
    if (rc) return rc;
    if (is_mem_path(a) != is_mem_path(b)) return -LX_EXDEV;
    if (is_mem_path(a)) {
        struct mnode *n = mfind(a);
        if (!n) return -LX_ENOENT;
        struct mnode *old = mfind(b);
        if (old && old != n) mremove(old);
        size_t la = strlen(a);
        for (struct mnode *m = mtree; m; m = m->next)
            if (m != n && !strncmp(m->path, a, la) && m->path[la] == '/') {
                char np2[MAX_PATH];
                snprintf(np2, sizeof(np2), "%s%s", b, m->path + la);
                snprintf(m->path, sizeof(m->path), "%s", np2);
            }
        snprintf(n->path, sizeof(n->path), "%s", b);
        kcache_invalidate(a); kcache_invalidate(b);
        ino_move(a, b);
        return 0;
    }
    char na[MAX_PATH * 2], nb[MAX_PATH * 2], target[MAX_PATH];
    native_path(a, na, sizeof(na));
    native_path(b, nb, sizeof(nb));
    int kind = disk_kind(a, target, sizeof(target));
    if (!kind) return -LX_ENOENT;
    if (!strcmp(a, b)) return 0;
    if (kind == S_LNK) strcat(na, SYMSUFFIX);
    int bk = disk_kind(b, NULL, 0);
    if (kind == S_DIR && bk && bk != S_DIR) return -LX_ENOTDIR;
    if (kind != S_DIR && bk == S_DIR) return -LX_EISDIR;
    /* Preserve an open target through the same owned backing used by unlink.
     * Its handles keep their data/inode while the source takes its name. */
    if (bk == S_REG) {
        rc = disk_unlink_open(b, nb);
        if (rc) return rc;
    }
    else if (bk == S_LNK) { char lnk[MAX_PATH * 2 + 8]; snprintf(lnk, sizeof(lnk), "%s" SYMSUFFIX, nb); unlink(lnk); }
    else if (bk == S_DIR) rmdir(nb);
    if (kind == S_LNK) strcat(nb, SYMSUFFIX);
    disk_release_handles(a);
    disk_release_handles(b);
    int ok = rename(na, nb) == 0;
    kcache_invalidate(a); kcache_invalidate(b);
    if (!ok) LOG("[LX] rename %s -> %s failed: %s\n", na, nb, strerror(errno));
    disk_reacquire_handles(b, NULL);
    disk_reacquire_handles(a, ok ? b : NULL);
    if (ok) { ino_move(a, b); timeset_moved(a, b); pmode_moved(a, b); }
    return ok ? 0 : fs_fail(-LX_EACCES, "rename", a);
}

long fs_readlinkat(struct proc *p, int dirfd, const char *path, char *out, size_t cap)
{
    char lp[MAX_PATH];
    long rc = path_resolve(p, dirfd, path, lp, 0);
    if (rc) return rc;
    if (proc_link(p, lp, out, cap)) return (long)strlen(out);
    if (is_mem_path(lp)) {
        struct mnode *n = mfind(lp);
        if (!n) return -LX_ENOENT;
        if (n->type != S_LNK) return -LX_EINVAL;
        snprintf(out, cap, "%s", n->link);
        return (long)strlen(out);
    }
    int kind = disk_kind(lp, out, cap);
    if (!kind) return -LX_ENOENT;
    if (kind != S_LNK) return -LX_EINVAL;
    return (long)strlen(out);
}

long fs_symlinkat(struct proc *p, const char *target, int dirfd, const char *path)
{
    char lp[MAX_PATH];
    long rc = path_resolve(p, dirfd, path, lp, 0);
    if (rc) return rc;
    if (is_mem_path(lp)) {
        if (mfind(lp)) return -LX_EEXIST;
        struct mnode *n = mcreate(lp, S_LNK);
        if (!n) return -12;
        n->link = strdup(target);
        return 0;
    }
    if (disk_kind(lp, NULL, 0)) return -LX_EEXIST;
    char np[MAX_PATH * 2], lnk[MAX_PATH * 2 + 8];
    native_path(lp, np, sizeof(np));
    snprintf(lnk, sizeof(lnk), "%s" SYMSUFFIX, np);
    int fd = open(lnk, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return errno == ENOENT ? -LX_ENOENT : -LX_EACCES;
    write(fd, target, strlen(target));
    close(fd);
    kcache_invalidate(lp);
    return 0;
}

long fs_faccessat(struct proc *p, int dirfd, const char *path, int mode)
{
    unsigned char st[128];
    (void)mode;
    return fs_stat_path(p, dirfd, path, 0, st);
}

/* ---- data --------------------------------------------------------------------- */
/* The transfer itself, a packet to the file system and its answer, does not
 * need the controller's lock: every other thread waited for it meanwhile,
 * and file transfers were a third of the time the lock was held. What the
 * controller knows of the file is read before and updated after, under the
 * lock; two transfers on one file may now cross, as they may on Linux. */
int fs_unlocked_io;
static long disk_transfer(int write, int native, void *buf, size_t n, uint64_t at, int unlocked)
{
    if (!unlocked || !host_native_io) return write ? io_pwrite(native, buf, n, (off_t)at) : io_pread(native, buf, n, (off_t)at);
    if (write) ++host_fs_generation;
    void *token = host_io_leave();
    long r = write ? pwrite(native, buf, n, (off_t)at) : pread(native, buf, n, (off_t)at);
    int error = errno;
    host_io_enter(token);
    errno = error;
    return r;
}

/* Read-ahead. A program that reads a file in small pieces, one after the
 * other, made one native read per piece: a packet to the file system each,
 * a million for a large program's start. From the second piece on, the
 * controller reads a window ahead and serves the following pieces from it,
 * as a kernel's page cache does. A window belongs to one open file and
 * stands while nothing has changed the file through the controller
 * (DISK_GEN); a window that stopped short of its size saw the end of the
 * file, and says so for as long. A file can also change behind the
 * controller's back (another AROS program writes it), so a window is used
 * for 50 ms at most: long enough for a run of reads, short for a program
 * that polls a file. Reads that jump about, and large ones, go to the file
 * system as before. */
#define RA_WINDOW 65536u
#define RA_FRESH_US 50000u
static long disk_pread(struct file *f, void *buf, size_t n, uint64_t at, int unlocked)
{
    if (n >= RA_WINDOW / 4 || fs_no_readahead) { f->ra_follow = 0; return disk_transfer(0, f->native, buf, n, at, unlocked); }
    if (f->ra_valid && f->ra_gen == DISK_GEN(f->ino) && at >= f->ra_at &&
        now_us() - f->ra_when < RA_FRESH_US) {
        uint64_t end = f->ra_at + f->ra_len;
        if (at + n <= end || (f->ra_len < RA_WINDOW && at <= end)) {
            size_t k = at + n <= end ? n : (size_t)(end - at);
            memcpy(buf, f->ra_buf + (at - f->ra_at), k);
            f->ra_follow = at + k + 1;
            return (long)k;
        }
    }
    int follows = f->ra_follow && at + 1 == f->ra_follow;
    if (follows && !f->ra_buf) f->ra_buf = malloc(RA_WINDOW);
    if (!follows || !f->ra_buf) {
        long r = io_pread(f->native, buf, n, (off_t)at);
        f->ra_follow = r > 0 ? at + (uint64_t)r + 1 : 0;
        return r;
    }
    f->ra_valid = 0;
    long got = io_pread(f->native, f->ra_buf, RA_WINDOW, (off_t)at);
    if (got < 0) return got;
    f->ra_at = at; f->ra_len = (unsigned)got; f->ra_gen = DISK_GEN(f->ino); f->ra_valid = 1;
    f->ra_when = now_us();
    size_t k = (size_t)got < n ? (size_t)got : n;
    memcpy(buf, f->ra_buf, k);
    f->ra_follow = at + k + 1;
    return (long)k;
}
long fs_read(struct file *f, void *buf, size_t n, uint64_t *pos)
{
    uint64_t at = pos ? *pos : f->pos;
    long r;
    int unlocked = fs_unlocked_io;
    fs_unlocked_io = 0;
    switch (f->type) {
    case F_DISK:
        r = disk_pread(f, buf, n, at, unlocked);
        if (r < 0) return disk_io_error(f,"pread",at,n,errno);
        if (r > 0) shmap_overlay(f, buf, at, (size_t)r, 0);
        break;
    case F_MEM: r = memfile_pread(f->mf, buf, n, at); break;
    case F_NULL: return 0;
    case F_ZERO: memset(buf, 0, n); return (long)n;
    case F_RANDOM: {
        if (!n) return 0;
        if (!EntropyBase) {
            EntropyBase = OpenResource((CONST_STRPTR)"entropy.resource");
            if (!EntropyBase) return -LX_EIO;
            LOG("[LX] random provider entropy.resource sources=%lu\n", (unsigned long)GetEntropyInfo());
        }
        /* The native resource owns the CSPRNG and its seed lifecycle. Never
         * substitute timer-derived bytes if that provider is unavailable. */
        size_t count = n > 65536 ? 65536 : n;
        LONG got = GetEntropy(buf, (ULONG)count);
        return got == (LONG)count ? got : -LX_EIO;
    }
    case F_DIR: case F_PROCDIR: return -LX_EISDIR;
    default: return -LX_EINVAL;
    }
    if (r > 0 && !pos) f->pos += (uint64_t)r;
    return r;
}

long fs_write(struct file *f, const void *buf, size_t n, uint64_t *pos)
{
    long r;
    int unlocked = fs_unlocked_io;
    fs_unlocked_io = 0;
    switch (f->type) {
    case F_DISK: {
        uint64_t at = pos ? *pos : f->pos;
        if (!n) return 0;
        if (!disk_known(f)) return fs_fail(-LX_EIO, "write stat", f->path);
        uint64_t size = f->known_size;
        if (!pos && (f->flags & LO_APPEND)) at = size;
        /* AmigaDOS cannot seek past the end of a file: a write there (Wine's
         * grow_file extends files this way) first extends the file */
        if (at > size && ftruncate(f->native, (off_t)at)) {
            int error=errno;disk_forget(f);
            return disk_io_error(f,"extend",at,n,error);
        }
        /* An append, or a write beyond the end, depends on the size from
         * one end to the other: those keep the lock. */
        r = disk_transfer(1, f->native, (void *)buf, n, at, unlocked && !(f->flags & LO_APPEND) && at <= size);
        if (r < 0) { int error=errno;disk_forget(f);return disk_io_error(f,"pwrite",at,n,error); }
        /* another writer may have grown the file meanwhile */
        if (f->known && f->known_gen == DISK_GEN(f->ino) && f->known_size > size) size = f->known_size;
        disk_changed(f, at + (uint64_t)r > size ? at + (uint64_t)r : size);
        if (r > 0) shmap_overlay(f, (void *)buf, at, (size_t)r, 1);
        if (!pos) f->pos = at + (uint64_t)r;
        return r;
    }
    case F_MEM: {
        uint64_t at = pos ? *pos : ((f->flags & LO_APPEND) ? f->mf->size : f->pos);
        r = memfile_pwrite(f->mf, buf, n, at);
        if (r > 0 && !pos) f->pos = at + (uint64_t)r;
        return r;
    }
    case F_NULL: case F_ZERO: case F_RANDOM: return (long)n;
    case F_CONSOLE: console_write(buf, n); return (long)n;
    case F_DIR: case F_PROCDIR: return -LX_EISDIR;
    default: return -LX_EINVAL;
    }
}

long fs_truncate(struct file *f, uint64_t size)
{
    if (f->type == F_MEM) return memfile_resize(f->mf, size) ? 0 : -LX_ENOSPC;
    if (f->type == F_DISK) {
        if (ftruncate(f->native, (off_t)size)) {
            int error=errno;disk_forget(f);return disk_io_error(f,"ftruncate",size,0,error);
        }
        disk_changed(f, size);
        shmap_truncate(f, size);
        return 0;
    }
    return -LX_EINVAL;
}

long fs_lseek(struct file *f, int64_t off, int whence)
{
    int64_t base;
    switch (f->type) {
    case F_DISK: case F_MEM: case F_NULL: case F_ZERO: break;
    case F_DMA:
        if (off || (whence != 0 && whence != 2)) return -LX_EINVAL;
        return whence == 2 ? (long)f->mf->size : 0;
    case F_DIR: case F_PROCDIR:
        if (whence == 0 && off == 0) { f->dirpos = 0; return 0; }
        if (whence == 0 && off >= 0) { f->dirpos = (size_t)off; return off; }
        return -LX_EINVAL;
    default: return -LX_ESPIPE;
    }
    if (whence == 0) base = 0;
    else if (whence == 1) base = (int64_t)f->pos;
    else if (whence == 2) {
        if (f->type == F_MEM) base = (int64_t)f->mf->size;
        else if (f->type == F_DISK) { if (!disk_known(f)) return -LX_EIO; base = (int64_t)f->known_size; }
        else base = 0;
    } else return -LX_EINVAL;
    if (base + off < 0) return -LX_EINVAL;
    f->pos = (uint64_t)(base + off);
    return (long)f->pos;
}

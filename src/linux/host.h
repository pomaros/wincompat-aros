/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Linux personality for AROS restricted domains. One native controller task
 * serves the Linux system calls of every guest process; each process is one
 * restricted domain, each thread one native task running in it. */
#ifndef LINUX_HOST_H
#define LINUX_HOST_H
#include <stdint.h>
#include <stddef.h>
#include <aros/apple/restricted.h>

#define PAGE 4096ULL
/* Counters of the memory layer, reported and cleared with the profile:
 * partial unmaps (each one holds the process's threads and rebuilds the
 * kernel reservation), threads held, time spent, pages copied to rebuild,
 * and pages committed ahead of a fault. */
enum { MS_PARTIAL, MS_HELD, MS_PARTIAL_US, MS_COPIED, MS_AROUND, MS_PICK_US, MS_REPLACE_US, MS_RESERVE_US, MS_IN_PLACE, MS_IN_PLACE_PAGES, MS_DECOMMITTED, MS_HOLES, MS_COUNT };
extern uint64_t mm_stat[MS_COUNT];
#define CHUNK 65536ULL
#define MAX_FDS (1U << 20)
#define DEFAULT_FDS 4096
#define MAX_PATH 1024

extern const struct AROSRestrictedAPI *api;
int host_denies_protection(int prot);
extern uint64_t now_us(void);
void yield_cpu(void);        /* let another ready task run on this CPU */
extern uint64_t realtime_us(void);
/* Current served handler's admission delay; read only while ownership is held. */
extern uint64_t host_handler_wait_us;
extern void logf_(const char *fmt, ...);
#define LOG(...) logf_(__VA_ARGS__)
/* last native operation of the service loop, for the watchdog */
extern const char *volatile host_doing;
extern volatile uint64_t host_doing_arg;
#define DOING(what, arg) (host_doing = (what), host_doing_arg = (uint64_t)(arg))

/* ---- guest memory ---------------------------------------------------- */
struct memfile;
struct region {
    struct region *next;
    uint64_t start, len;
    unsigned char *state;      /* per page: 0 uncommitted, else 0x80|prot */
    struct memfile *mf;        /* retained shared backing */
    uint64_t mf_off;           /* file offset of the region start */
    int shared_prot;
    int private_file;         /* memfd MAP_PRIVATE: detach on first write */
    int lazy, lazy_prot;       /* demand-committed: untouched pages take lazy_prot */
};
struct mm {
    uint64_t domain;
    struct region *regions;
    struct region *hit;        /* the region the last lookup found: faults and copies come in runs */
    unsigned request_epoch;    /* service loop pass that last saw a thread of this space outside a call */
    uint64_t brk_start, brk_end;
    uint64_t next_dynamic;     /* top-down cursor for mmap(NULL) */
};
int mm_init(struct mm *mm, uint64_t domain);
size_t mm_region_count(struct mm *mm);
void mm_destroy(struct mm *mm);
void mm_forget(struct mm *mm);
char *mm_maps_text(struct mm *mm, size_t *len);
int mm_read(struct mm *mm, uint64_t addr, void *buf, size_t n);
void maplog_add(struct mm *mm, uint64_t start, uint64_t len, uint64_t off, const char *path); /* diagnostic */
int mm_write(struct mm *mm, uint64_t addr, const void *buf, size_t n);
int mm_string(struct mm *mm, uint64_t addr, char *buf, size_t cap);
long mm_mmap(struct mm *mm, uint64_t addr, uint64_t len, int prot, int flags, struct memfile *shared, uint64_t offset);
long mm_munmap(struct mm *mm, uint64_t addr, uint64_t len);
long mm_mprotect(struct mm *mm, uint64_t addr, uint64_t len, int prot);
long mm_populate(struct mm *mm, uint64_t addr, uint64_t len, int write);
long mm_brk(struct mm *mm, uint64_t addr);
int mm_fork(struct mm *parent, struct mm *child);
int mm_is_mapped(struct mm *mm, uint64_t addr, uint64_t len);
int mm_fault(struct mm *mm, uint64_t addr, int write);
int mm_exec_grant(struct mm *mm, uint64_t addr);
void mm_describe(struct mm *mm, uint64_t addr, char *out, size_t cap);

/* ---- memory files (tmpfs, memfd): shared backing in 64 KiB objects ---- */
struct memfile {
    int refs;
    uint64_t size;
    size_t nchunks;
    uint64_t *obj;
    uint64_t dma_object;
    int dma_writable;
};
struct memfile *memfile_new(void);
void memfile_put(struct memfile *m);
int memfile_resize(struct memfile *m, uint64_t size);
long memfile_pread(struct memfile *m, void *buf, size_t n, uint64_t off);
long memfile_pwrite(struct memfile *m, const void *buf, size_t n, uint64_t off);

/* ---- files ------------------------------------------------------------ */
enum ftype { F_DISK, F_DIR, F_MEM, F_PIPE, F_SOCK, F_EPOLL, F_EVENTFD, F_NULL, F_ZERO, F_RANDOM, F_CONSOLE, F_PROCDIR, F_DISPLAY, F_INET, F_NETLINK, F_NTSYNC, F_NTOBJ, F_OSS, F_DMA };
struct pipebuf {
    int refs;
    unsigned char *data;
    size_t cap, head, count;
    int readers, writers;
};
struct sock;
struct epoll;
struct disk_orphan;
struct file {
    int refs;
    enum ftype type;
    int flags;                  /* O_ACCMODE | O_APPEND | O_NONBLOCK */
    uint64_t pos;
    char path[MAX_PATH];        /* Linux path, for fstat/readlink/proc */
    int native;                 /* F_DISK: posixc descriptor */
    struct disk_orphan *orphan; /* unlinked disk backing, shared until last close */
    struct memfile *mf;         /* F_MEM, F_DMA */
    struct pipebuf *pipe;       /* F_PIPE */
    int pipe_write;
    struct sock *sock;          /* F_SOCK */
    struct epoll *ep;           /* F_EPOLL */
    uint64_t counter;           /* F_EVENTFD */
    struct pcm *pcm;            /* F_OSS playback stream, NULL for the mixer */
    void *disp;                 /* F_DISPLAY */
    void *nl;                   /* F_NETLINK: queued route replies */
    void *nt;                   /* F_NTSYNC/F_NTOBJ: device context or object */
    int inet_type, inet_state;  /* F_INET: SOCK_STREAM/SOCK_DGRAM, connect state; native = bsdsocket descriptor */
    int inet_domain;            /* F_INET: Linux AF_INET (2) or AF_INET6 (10) */
    int inet_shut_wr;           /* F_INET: this end has shut its sending side down */
    int inet_err;               /* F_INET: failed connect (negative errno), reported once by SO_ERROR or connect */
    int inet_connect_wait;         /* a blocking connect() is parked until the outcome */
    /* F_DIR / F_PROCDIR: a snapshot of entries */
    char **names; unsigned char *types; size_t nnames, dirpos;
    struct dirsnap *snap;       /* F_DIR on disk: names and types belong to this shared listing */
    int dir_pending;            /* F_DIR on disk: the entries are read at the first getdents */
    uint64_t ino;
    struct file *disk_next;     /* F_DISK: every open disk file, for renames */
    int native_mode;            /* F_DISK: open(2) flags to reopen it (no create/truncate) */
    /* F_DISK: what fstat said, valid while disk_ino_gen[ino] still equals known_gen */
    uint64_t known_size, known_mtime;
    unsigned known_gen;
    int known;
    /* F_DISK: read-ahead window (fs.c), valid while DISK_GEN(ino) equals ra_gen */
    unsigned char *ra_buf;
    uint64_t ra_at, ra_when;
    uint64_t ra_follow;         /* where the last read ended, plus one; 0 none */
    unsigned ra_len, ra_gen, ra_valid;
};
/* Import a borrowed native fd on the LinuxHost controller task. Share or
 * duplicate the resulting file description to transfer it again. */
long dma_import_file(int native_fd, struct file **out);
long dma_import_memory(void *base, uint64_t size, int writable, struct file **out);
/* Bumped for an inode whenever its data, size or time changes through any descriptor. */
extern unsigned disk_ino_gen[4096];
#define DISK_GEN(ino) disk_ino_gen[(ino) & 4095]
void disk_untrack(struct file *f);
/* A disk transfer leaves the controller's lock (host.c) when its caller set
 * fs_unlocked_io: the buffer is the calling thread's own and the file is
 * held. fs_read and fs_write take the permission at entry. */
extern int fs_unlocked_io;
void *host_io_leave(void);
void host_io_enter(void *token);
void dirsnap_put(struct dirsnap *s);
struct fdslot { struct file *f; int cloexec; };
struct file *file_new(enum ftype t);
struct file *file_get(struct file *f);
void file_put(struct file *f);
int file_readable(struct file *f);   /* poll readiness bits, Linux POLL* */

/* ---- AF_INET sockets (net.c, bsdsocket.library) -------------------------- */
extern int net_trace_http;
extern int net_one_task;      /* served mode: every socket call runs on the network task */
int net_init(void);
void net_finish(void); /* controller task, after all workers have joined */
int net_http_forward(const char *endpoint);
void net_tick(void);
void net_report(void);
long net_socket(int domain, int type, int proto, struct file **out);
void net_close(struct file *f);
long net_bind(struct file *f, const unsigned char *sa, size_t len);
long net_listen(struct file *f, int backlog);
long net_connect(struct file *f, const unsigned char *sa, size_t len);
long net_accept(struct file *f, struct file **out, unsigned char *peer, uint32_t *peerlen);
long net_send(struct file *f, const void *data, size_t n, int lflags, const unsigned char *sa, size_t salen);
long net_recv(struct file *f, void *data, size_t n, int lflags, unsigned char *from, uint32_t *fromlen);
long net_shutdown(struct file *f, int how);
long net_name(struct file *f, int peer, unsigned char *out, uint32_t *len);
long net_setsockopt(struct file *f, int level, int opt, const void *val, uint32_t len);
long net_getsockopt(struct file *f, int level, int opt, void *val, uint32_t *len);
long net_fionread(struct file *f);
unsigned net_poll(struct file *f);
long net_netlink_socket(int type, int proto, struct file **out);
void net_netlink_close(struct file *f);
long net_netlink_send(struct file *f, const unsigned char *data, size_t n, uint32_t pid);
long net_netlink_recv(struct file *f, unsigned char *out, size_t n, int peek);
unsigned net_netlink_poll(struct file *f);
long net_if_ioctl(unsigned long req, unsigned char ifr[40]);
char *net_proc_text(const char *p, size_t *len);

/* ---- processes and threads --------------------------------------------- */
struct proc;
struct thread {
    uint32_t wine_last_code;    /* --wine-requests: code + 1 of the request whose reply is awaited */
    unsigned char *io_buf;      /* disk transfers made without the controller's lock */
    size_t io_cap;
    struct thread *next;        /* in proc */
    struct thread *all_next;
    struct proc *p;
    int tid;
    uint64_t seed, channel;
    uint64_t start[6];          /* pc, sp, x0, x1, x2, tpidr */
    uint64_t clear_tid;
    volatile int finished, ran, started;
    int waiting;               /* service loop owns an unanswered syscall */
    uint64_t pending_signals;
    struct Task *worker_task;   /* worker remains alive until watchdog shutdown */
    void *native;               /* pthread_t */
    struct AROSRestrictedResult result;
    /* Served mode: the answer to the call this thread waits for, written by
     * whichever thread completes it, and what the thread sleeps on. */
    unsigned char reply[256];
    volatile int reply_ready;
    void *reply_lock, *reply_wake; /* pthread_mutex_t *, pthread_cond_t * */
    uint64_t refused_faults;        /* total service refusals for this thread */
    uint64_t exec_resync_at;        /* last fetch address whose JIT execute state was restored */
    unsigned exec_resync_count;     /* consecutive restorations at that address */
    uint64_t last_nr, last_args[3]; /* retained until reaping, including failed runs */
    /* gdbstub.c: a stop the kernel reported for the debugger (under its own
     * lock), and whether the stub suspended the thread. */
    volatile int dbg_stop;
    int dbg_reported, dbg_deliver, dbg_suspended;
    uint64_t dbg_esr, dbg_far, dbg_pc;
};
struct child_wait { struct child_wait *next; int pid, status; };
struct proc {
    struct proc *next;
    int pid, ppid, pgid;
    struct mm *mm;
    int mm_owner;               /* 0 while a vfork child borrows its parent's */
    struct proc *vfork_parent;  /* blocked in clone until exec or exit */
    int vfork_done;
    int vfork_tid;              /* the borrowing thread; the parent waits for it to end */
    struct fdslot *fds;
    unsigned fd_capacity, fd_hint;
    uint64_t fd_limit, fd_max;
    char cwd[MAX_PATH];
    char exe[MAX_PATH];
    char cmd[160];              /* argv summary, for reports */
    struct thread *threads;
    int nthreads;
    int exiting, exit_status, reaped, zombie;
    struct child_wait *dead_children;
    unsigned umask;
    uint64_t sig_ignored;       /* signals the process ignores (for kill) */
    uint64_t ncalls, last_nr, last_a0, last_a1; /* for the periodic report */
    uint32_t nr_n[512];  /* calls per syscall number since the last report */
    uint64_t auxv[48];   /* the auxiliary vector of the last exec, AT_NULL included */
    unsigned auxv_words;
    uint64_t exceptions; /* synchronous exceptions reported by musl */
    /* The last of them, kept when the log has stopped listing them: written
     * out when a debugger is started, which is what a crash does next. */
    struct { uint64_t esr, far, pc; int tid; char why[100]; } recent[16];
};
struct file *fd_get(struct proc *p, long fd);
int fd_alloc(struct proc *p, int start, struct file *f, int cloexec);
void fd_close(struct proc *p, int fd);
int fd_install(struct proc *p, unsigned fd, struct file *f, int cloexec);
int fd_copy(struct proc *dst, const struct proc *src);
void fd_destroy(struct proc *p);
long fd_set_limits(struct proc *p, uint64_t soft, uint64_t hard);
extern struct proc *procs;
extern struct thread *all_threads;

/* gdbstub.c: the debugger's door (--gdb PORT). */
extern int gdb_port, gdb_target_pid;
extern const char *gdb_target_exe;
void gdb_start(void);
int gdb_event(struct thread *t, const uint64_t event[4]);
/* The controller's lock, for a task that is neither a handler nor the first task. */
void host_lock(void);
void host_unlock(void);

/* ---- work ------------------------------------------------------------------ */
/* A syscall either completes now (returns a value) or blocks: the handler
 * returns BLOCK and the work item is retried when anything changes or its
 * deadline passes. */
#define BLOCK ((long)-0x7fff0000L) /* never a valid result or errno */
struct call {
    struct thread *t;
    struct proc *p;
    uint64_t w[32];             /* request words; reply written back */
    uint64_t deadline;          /* 0: none; absolute microseconds */
    uint64_t domain;            /* to wake the caller after the reply */
    struct fwait *futex;        /* registered wait; owned by the service loop */
    void *nt_wait;             /* registered ntsync wait, retaining object files */
    int retried;
    int traced;                 /* traced call that slept: log its late reply */
    struct AROSRestrictedWork work;
};
long sys_dispatch(struct call *c);
extern volatile uint64_t world_changes;
static inline void changed(void) { ++world_changes; }

/* ntsync.c: Linux's NT synchronization ioctl ABI. */
long ntsync_open(struct file **out);
void ntsync_release(struct file *f);
long ntsync_ioctl(struct call *c, struct file *f, uint32_t request, uint64_t address);
void ntsync_forget(struct call *c);
int ntsync_completed(const struct call *c);
int ntsync_retry_needed(const struct call *c, uint64_t now);
void ntsync_report(void);

/* fs.c */
int path_resolve(struct proc *p, int dirfd, const char *in, char *out, int follow);
int native_path(const char *linux_path, char *out, size_t cap);
long fs_openat(struct proc *p, int dirfd, const char *path, int flags, int mode, struct file **out);
long fs_stat_path(struct proc *p, int dirfd, const char *path, int flags, unsigned char st[128]);
long fs_fstat(struct file *f, unsigned char st[128]);
long fs_statfs(struct proc *p, struct file *f, const char *path, uint64_t st[15]);
long fs_getdents(struct proc *p, struct file *f, uint64_t buf, size_t n);
long fs_mkdirat(struct proc *p, int dirfd, const char *path, int mode);
long fs_unlinkat(struct proc *p, int dirfd, const char *path, int flags);
long fs_renameat(struct proc *p, int od, const char *op, int nd, const char *np);
long fs_readlinkat(struct proc *p, int dirfd, const char *path, char *out, size_t cap);
long fs_symlinkat(struct proc *p, const char *target, int dirfd, const char *path);
long fs_faccessat(struct proc *p, int dirfd, const char *path, int mode);
long fs_utimens(struct proc *p, int dirfd, const char *path, struct file *f, const int64_t *times);
long fs_chmod(struct proc *p, int dirfd, const char *path, struct file *f, unsigned mode);
long fs_read(struct file *f, void *buf, size_t n, uint64_t *pos);
/* shared file mappings (host.c): reads and writes through a descriptor see
 * and update the mapped bytes of the same file */
void shmap_truncate(struct file *f, uint64_t size);
void shmap_overlay(struct file *f, void *buf, uint64_t at, size_t n, int write);
long fs_write(struct file *f, const void *buf, size_t n, uint64_t *pos);
long fs_truncate(struct file *f, uint64_t size);
long fs_lseek(struct file *f, int64_t off, int whence);
int fs_load_file(const char *linux_path, unsigned char **data, size_t *size);
void fs_init(const char *root);
int fs_seed_random(const char *native_path);
void console_write(const void *buf, size_t n);

/* ipc.c */
struct pipebuf *pipe_new(void);
long pipe_read(struct file *f, void *buf, size_t n);
long pipe_write(struct file *f, const void *buf, size_t n);
long sock_socket(int domain, int type, struct file **out);
long sock_pair(int type, struct file **a, struct file **b);
long sock_bind(struct proc *p, struct file *f, const char *path);
long sock_listen(struct file *f);
long sock_accept(struct file *f, struct file **out);
long sock_connect(struct proc *p, struct file *f, const char *path);
long sock_sendmsg(struct proc *p, struct file *f, const void *data, size_t n, struct file **fds, int nfds);
long sock_recvmsg(struct proc *p, struct file *f, void *data, size_t n, int peek, struct file ***fds, int *nfds);
long sock_shutdown(struct file *f, int how);
void sock_release(struct sock *s);
unsigned sock_poll(struct sock *s);
const char *sock_name(struct sock *s, int peer);
int linux_venus_start(struct proc *proc, const char *path);
int linux_venus_pump(void);
void linux_venus_finish(void);
unsigned file_poll(struct file *f);
struct epoll *epoll_new(void);
long epoll_ctl_(struct epoll *ep, int op, int fd, struct file *f, uint32_t events, uint64_t data);
long epoll_collect(struct proc *p, struct epoll *ep, uint32_t *events, uint64_t *datas, int max);
void epoll_release(struct epoll *ep);
void epoll_forget_file(struct file *f);

void oss_pump(void);
long oss_open(struct file *f, int mixer);
void oss_close(struct file *f);
long oss_write(struct file *f, const uint8_t *data, size_t length);
int oss_poll(struct file *f);
long oss_ioctl(struct file *f, struct mm *mm, uint32_t request, uint64_t addr);

/* display.c */
void *display_new(int pid);
void display_release(void *d);
void display_finish(void); /* after all guest files and workers have closed */
long display_write(void *d, const unsigned char *buf, size_t n);
long display_read(void *d, unsigned char *buf, size_t n);
unsigned display_poll(void *d);
int display_pump(void);

/* elf.c */
extern char host_reserve_env[64];
/* The CPU as Linux describes it: hwcaps, CPU count, and the identification
 * registers (pairs of Windows "CP" key, value; the kernel emulates their
 * EL0 reads in restricted domains, as Linux does). */
extern uint64_t host_hwcap, host_hwcap2, host_idregs[40];
extern unsigned host_ncpu;
/* Range the kernel keeps for itself inside the low window; never asked for. */
extern uint64_t host_refused_lo, host_refused_hi;
/* Reservations the kernel refused: each one costs a CPU rendezvous. */
extern uint64_t reserve_failures;
long elf_exec(struct proc *p, const char *path, char *const argv[], char *const envp[], uint64_t start[6]);

#endif

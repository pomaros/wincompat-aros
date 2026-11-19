/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * AF_INET and AF_INET6 sockets for the Linux personality, backed by
 * bsdsocket.library.
 *
 * Every native socket is non-blocking and owned by the controller's main
 * Process (bsdsocket descriptors belong to the opener). A Linux blocking call
 * that would block returns BLOCK and is retried when the world changes;
 * net_tick() turns native readiness changes into world changes. The file can
 * travel between processes with SCM_RIGHTS like any other, which wineserver
 * needs to wait on sockets for its clients. */
#include <proto/exec.h>
#define BSDSOCKET_ROADSHOW_DNS
#include <proto/bsdsocket.h>
#include <libraries/bsdsocket.h>
#include <aros/debug.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include <pthread.h>
static void net_run(void (*job)(void *), void *argument);
static unsigned net_poll_here(struct file *f);
static void net_polled_refresh(struct file *f);
void file_holders_text(struct file *f, char *out, size_t size);
void epoll_watch_text(struct file *f, char *out, size_t size);
extern int net_one_task;

/* Linux poll bits */
#define P_IN 1
#define P_OUT 4
#define P_ERR 8
#define P_HUP 16
#define P_RDHUP 0x2000

struct Library *SocketBase;
int net_trace_http;

enum { N_NEW, N_CONNECTING, N_CONNECTED, N_LISTENING };
#define MAX_INET 256
static struct file *inet_files[MAX_INET];
static unsigned inet_ready[MAX_INET];
static unsigned inet_waiting[MAX_INET];
static uint64_t last_tick;
static struct sockaddr_in http_forward;
static int nifs;

/* Explicit development proxy for repeatable HTTP CDN downloads. TLS and
 * loopback traffic (including Wine/Agent IPC) retain their original route. */
int net_http_forward(const char *endpoint)
{
    unsigned a, b, c, d, port;
    char extra;
    if (sscanf(endpoint, "%u.%u.%u.%u:%u%c", &a, &b, &c, &d, &port, &extra) != 5 ||
        a > 255 || b > 255 || c > 255 || d > 255 || !port || port > 65535) return 0;
    http_forward.sin_family = AF_INET;
    http_forward.sin_len = sizeof(http_forward);
    http_forward.sin_addr.s_addr = htonl((a << 24) | (b << 16) | (c << 8) | d);
    http_forward.sin_port = htons(port);
    return 1;
}

/* Called on the socket owner. AROSTCP may start after the controller. */
static int open_socket_library(void)
{
    if (SocketBase) return 1;
    SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!SocketBase) return 0;
    nifs = 0; /* Refresh any interface table built while offline. */
    return 1;
}

static int net_init_here(void)
{
    if (open_socket_library()) return 1;
    LOG("[LX] bsdsocket.library unavailable at startup\n");
    return 0;
}

void net_finish(void)
{
    /* The controller's first task opened this per-task library instance. */
    unsigned tracked = 0;
    for (unsigned i = 0; i < MAX_INET; ++i) if (inet_files[i]) ++tracked;
    LOG("[LX] network cleanup tracked_sockets=%u\n", tracked);
    if (SocketBase) { CloseLibrary(SocketBase); SocketBase = NULL; }
}

/* BSD errno (AROSTCP) to Linux errno */
static long lerr(void)
{
    LONG e = Errno();
    switch (e) {
    case 35: return -11;            /* EWOULDBLOCK */
    case 36: return -115;                  /* EINPROGRESS */
    case 37: return -114;                  /* EALREADY */
    case 38: return -88;                   /* ENOTSOCK */
    case 39: return -89;                   /* EDESTADDRREQ */
    case 40: return -90;                   /* EMSGSIZE */
    case 42: return -92;                   /* ENOPROTOOPT */
    case 43: return -93;                   /* EPROTONOSUPPORT */
    case 45: return -95;                   /* EOPNOTSUPP */
    case 47: return -97;                   /* EAFNOSUPPORT */
    case 48: return -98;                   /* EADDRINUSE */
    case 49: return -99;                   /* EADDRNOTAVAIL */
    case 50: return -100;                  /* ENETDOWN */
    case 51: return -101;                  /* ENETUNREACH */
    case 53: return -103;                  /* ECONNABORTED */
    case 54: return -104;                  /* ECONNRESET */
    case 55: return -105;                  /* ENOBUFS */
    case 56: return -106;                  /* EISCONN */
    case 57: return -107;                  /* ENOTCONN */
    case 60: return -110;                  /* ETIMEDOUT */
    case 61: return -111;                  /* ECONNREFUSED */
    case 64: return -112;                  /* EHOSTDOWN */
    case 65: return -113;                  /* EHOSTUNREACH */
    case 32: return -32;                   /* EPIPE */
    case 22: return -22;
    case 9: return -9;
    case 13: return -13;
    case 4: return -4;
    default: return e > 0 && e < 35 ? -(long)e : -5;
    }
}
static long soerr_to_linux(int e)
{
    if (!e) return 0;
    /* same table, from an SO_ERROR value */
    switch (e) {
    case 60: return -110; case 61: return -111; case 65: return -113; case 51: return -101;
    case 54: return -104; case 64: return -112; case 53: return -103; case 50: return -100;
    default: return e < 35 ? -(long)e : -5;
    }
}

static void track(struct file *f)
{
    for (int i = 0; i < MAX_INET; ++i) if (!inet_files[i]) { inet_files[i] = f; inet_ready[i] = inet_waiting[i] = 0; return; }
}
/* What poll would say of each socket, as last asked of the socket library.
 * In served mode poll and epoll run on any task and read this; the first
 * task refreshes it after each operation on a socket and every tick. */
static unsigned inet_polled[MAX_INET];
static unsigned char inet_polled_valid[MAX_INET];
static void await_native(int fd, unsigned events)
{
    for (int i = 0; i < MAX_INET; ++i)
        if (inet_files[i] && inet_files[i]->native == fd) { inet_waiting[i] |= events; return; }
}
static void untrack(struct file *f)
{
    for (int i = 0; i < MAX_INET; ++i) if (inet_files[i] == f) { inet_files[i] = NULL; inet_polled_valid[i] = 0; }
}

static long net_socket_here(int domain, int type, int proto, struct file **out)
{
    int base = type & 0xf;
    if (domain != 2 && domain != 10) return -97;
    if (!open_socket_library()) return -97;
    if (base != 1 && base != 2) return -94; /* ESOCKTNOSUPPORT */
    LONG s = socket(domain == 2 ? AF_INET : AF_INET6,
                    base == 1 ? SOCK_STREAM : SOCK_DGRAM, proto);
    if (s < 0) return lerr();
    LONG one = 1;
    IoctlSocket(s, FIONBIO, (char *)&one);
    struct file *f = file_new(F_INET);
    if (!f) { CloseSocket(s); return -12; }
    f->native = (int)s;
    f->inet_type = base;
    f->inet_domain = domain;
    f->inet_state = N_NEW;
    f->flags |= 2;
    if (type & 04000) f->flags |= 04000;
    track(f);
    *out = f;
    return 0;
}

static void net_close_here(struct file *f)
{
    untrack(f);
    if (SocketBase && f->native >= 0) CloseSocket(f->native);
    f->native = -1;
}

union net_address {
    struct sockaddr address;
    struct sockaddr_in v4;
    struct sockaddr_in6 v6;
};

/* Linux sockaddr layouts use a 16-bit family. BSD uses the same first two
 * bytes for length and its native family number. The remaining IPv4 and IPv6
 * fields have matching layouts. */
static long to_bsd(int domain, const unsigned char *l, size_t len,
                   union net_address *b, socklen_t *bl)
{
    uint16_t fam;
    if (len < 8) return -22;
    memcpy(&fam, l, 2);
    if (fam != domain) return -97;
    memset(b, 0, sizeof(*b));
    if (domain == 2) {
        b->v4.sin_len = sizeof(b->v4);
        b->v4.sin_family = AF_INET;
        memcpy(&b->v4.sin_port, l + 2, 2);
        memcpy(&b->v4.sin_addr, l + 4, 4);
        *bl = sizeof(b->v4);
    } else {
        if (len < 28) return -22;
        b->v6.sin6_len = sizeof(b->v6);
        b->v6.sin6_family = AF_INET6;
        memcpy(&b->v6.sin6_port, l + 2, 2);
        memcpy(&b->v6.sin6_flowinfo, l + 4, 4);
        memcpy(&b->v6.sin6_addr, l + 8, 16);
        memcpy(&b->v6.sin6_scope_id, l + 24, 4);
        *bl = sizeof(b->v6);
    }
    return 0;
}
static size_t to_linux(int domain, const union net_address *b, unsigned char l[28])
{
    size_t len = domain == 2 ? 16 : 28;
    uint16_t fam = (uint16_t)domain;
    memset(l, 0, len);
    memcpy(l, &fam, 2);
    if (domain == 2) {
        memcpy(l + 2, &b->v4.sin_port, 2);
        memcpy(l + 4, &b->v4.sin_addr, 4);
    } else {
        memcpy(l + 2, &b->v6.sin6_port, 2);
        memcpy(l + 4, &b->v6.sin6_flowinfo, 4);
        memcpy(l + 8, &b->v6.sin6_addr, 16);
        memcpy(l + 24, &b->v6.sin6_scope_id, 4);
    }
    return len;
}

/* bsdsocket numbers come from fd.library and are system-wide, so they pass
 * FD_SETSIZE (64) as soon as other tasks hold descriptors: an fd_set on the
 * stack then takes FD_SET writes past its end (they flipped bits of saved
 * return addresses). The sets here cover every number fd.library hands out. */
#define NET_FD_LIMIT 0x10000
#define NET_FD_WORDS (NET_FD_LIMIT / 32)
static ULONG set_r[NET_FD_WORDS], set_w[NET_FD_WORDS], set_e[NET_FD_WORDS];
static void bits_clear(ULONG *set, int maxfd) { memset(set, 0, (size_t)(maxfd / 32 + 1) * 4); }
static void bit_set(ULONG *set, int fd) { set[fd / 32] |= 1UL << (fd % 32); }
static int bit_isset(const ULONG *set, int fd) { return (set[fd / 32] >> (fd % 32)) & 1; }

static unsigned native_ready(int s, unsigned want)
{
    if (s < 0 || s >= NET_FD_LIMIT) return 0;
    bits_clear(set_r, s); bits_clear(set_w, s); bits_clear(set_e, s);
    if (want & P_IN) bit_set(set_r, s);
    if (want & P_OUT) bit_set(set_w, s);
    bit_set(set_e, s);
    struct timeval tv = {0, 0};
    LONG selected = WaitSelect(s + 1, (fd_set *)set_r, (fd_set *)set_w, (fd_set *)set_e, &tv, NULL);
    unsigned ready = selected > 0 ? (bit_isset(set_r, s) ? P_IN : 0) |
        (bit_isset(set_w, s) ? P_OUT : 0) | (bit_isset(set_e, s) ? P_ERR : 0) : 0;
    await_native(s, want & ~ready);
    return ready;
}

static long net_bind_here(struct file *f, const unsigned char *sa, size_t len)
{
    union net_address b; socklen_t bl;
    long rc = to_bsd(f->inet_domain, sa, len, &b, &bl);
    if (rc) return rc;
    rc = bind(f->native, &b.address, bl) < 0 ? lerr() : 0;
    if (net_trace_http && f->inet_domain == 2)
        LOG("[LXNET] bind fd=%d address=%08x port=%u result=%ld\n",
            f->native, (unsigned)ntohl(b.v4.sin_addr.s_addr),
            (unsigned)ntohs(b.v4.sin_port), rc);
    return rc;
}

static long net_listen_here(struct file *f, int backlog)
{
    if (listen(f->native, backlog) < 0) {
        long rc = lerr();
        if (net_trace_http) LOG("[LXNET] listen fd=%d result=%ld\n", f->native, rc);
        return rc;
    }
    if (net_trace_http && f->inet_domain == 2) {
        struct sockaddr_in local;
        socklen_t len = sizeof(local);
        if (!getsockname(f->native, (struct sockaddr *)&local, &len))
            LOG("[LXNET] listen fd=%d address=%08x port=%u\n", f->native,
                (unsigned)ntohl(local.sin_addr.s_addr), (unsigned)ntohs(local.sin_port));
    }
    f->inet_state = N_LISTENING; /* readable when a connection waits */
    return 0;
}

/* A non-blocking connect completes when the socket turns writable; Linux
 * programs see that through poll and read SO_ERROR, without a second
 * connect(). The outcome is taken here, once: AROSTCP clears SO_ERROR when
 * it is read, so a failure is kept for the program's SO_ERROR or connect. */
static void connect_finish(struct file *f)
{
    LONG err = 0; socklen_t el = sizeof(err);
    getsockopt(f->native, SOL_SOCKET, SO_ERROR, &err, &el);
    f->inet_state = err ? N_NEW : N_CONNECTED;
    f->inet_err = err ? (int)soerr_to_linux((int)err) : 0;
    changed();
}

static long net_connect_here(struct file *f, const unsigned char *sa, size_t len)
{
    /* A parked blocking connect runs again when the socket turns writable.
     * Another path (a poll, SO_ERROR) may have taken the outcome first: the
     * socket is then connected or failed, and this call is still that one
     * connect, not a second one on a connected socket. */
    if (f->inet_connect_wait && f->inet_state != N_CONNECTING) {
        f->inet_connect_wait = 0;
        long e = f->inet_err; f->inet_err = 0;
        return e;
    }
    if (f->inet_state == N_CONNECTING) {
        unsigned r = native_ready(f->native, P_OUT);
        if (!(r & (P_OUT | P_ERR))) return (f->flags & 04000) ? -114 : BLOCK;
        connect_finish(f);
        f->inet_connect_wait = 0;
        long e = f->inet_err; f->inet_err = 0;
        return e; /* the outcome of this connect, as a blocking connect returns it */
    }
    if (f->inet_err) { long e = f->inet_err; f->inet_err = 0; return e; }
    if (f->inet_state == N_CONNECTED && f->inet_type == 1) return -106;
    union net_address b; socklen_t bl;
    long rc = to_bsd(f->inet_domain, sa, len, &b, &bl);
    if (rc) return rc;
    if (f->inet_domain == 2 && http_forward.sin_port && f->inet_type == 1 &&
        b.v4.sin_port == htons(80) &&
        (ntohl(b.v4.sin_addr.s_addr) >> 24) != 127) b.v4 = http_forward;
    int connected = connect(f->native, &b.address, bl) == 0;
    rc = connected ? 0 : lerr();
    if (net_trace_http && f->inet_domain == 2 &&
        (ntohl(b.v4.sin_addr.s_addr) >> 24) == 127)
        LOG("[LXNET] connect fd=%d port=%u result=%ld\n", f->native,
            (unsigned)ntohs(b.v4.sin_port), rc);
    if (connected) { f->inet_state = N_CONNECTED; return 0; }
    if (rc == -115) {
        f->inet_state = N_CONNECTING;
        await_native(f->native, P_OUT);
        if (f->flags & 04000) return -115;
        f->inet_connect_wait = 1;
        return BLOCK;
    }
    return rc;
}

static long net_accept_here(struct file *f, struct file **out, unsigned char *peer, uint32_t *peerlen)
{
    union net_address b;
    socklen_t bl = sizeof(b);
    LONG s = accept(f->native, &b.address, &bl);
    if (s < 0) {
        long rc = lerr();
        if (rc == -11) await_native(f->native, P_IN);
        return rc == -11 && !(f->flags & 04000) ? BLOCK : rc;
    }
    LONG one = 1;
    IoctlSocket(s, FIONBIO, (char *)&one);
    struct file *n = file_new(F_INET);
    if (!n) { CloseSocket(s); return -12; }
    n->native = (int)s; n->inet_type = 1; n->inet_domain = f->inet_domain;
    n->inet_state = N_CONNECTED; n->flags |= 2;
    track(n);
    if (peer) *peerlen = (uint32_t)to_linux(f->inet_domain, &b, peer);
    *out = n;
    return 0;
}

/* Optional local HTTP start-line diagnostics; never log headers or bodies. */
static void trace_http(struct file *f, const void *data, size_t n, LONG sent)
{
    if (!net_trace_http || f->inet_domain != 2 || n == 0) return;
    const char *s = data;
    int start = n >= 5 && !(memcmp(s, "GET ", 4) && memcmp(s, "POST ", 5) &&
        memcmp(s, "PUT ", 4) && memcmp(s, "HTTP/", 5) &&
        (n < 7 || memcmp(s, "DELETE ", 7)));
    struct sockaddr_in peer, local;
    socklen_t len = sizeof(peer);
    if (getpeername(f->native, (struct sockaddr *)&peer, &len)) return;
    if (!start) {
        /* A short or failed send on any socket: a request the peer may never see whole. */
        if (sent < (LONG)n)
            LOG("[LXHTTP] short send fd=%d peer=%08x:%u sent=%ld/%lu\n", f->native,
                (unsigned)ntohl(peer.sin_addr.s_addr), (unsigned)ntohs(peer.sin_port), (long)sent, (unsigned long)n);
        return;
    }
    len = sizeof(local);
    if (getsockname(f->native, (struct sockaddr *)&local, &len)) return;
    size_t count = 0;
    while (count < n && count < 160 && s[count] != '\r' && s[count] != '\n') ++count;
    LOG("[LXHTTP] %llu %u -> %08x:%u sent=%ld/%lu %.*s\n", (unsigned long long)now_us(), (unsigned)ntohs(local.sin_port),
        (unsigned)ntohl(peer.sin_addr.s_addr), (unsigned)ntohs(peer.sin_port), (long)sent, (unsigned long)n, (int)count, s);
}

static long net_send_here(struct file *f, const void *data, size_t n, int lflags, const unsigned char *sa, size_t salen)
{
    LONG flags = (lflags & 1) ? MSG_OOB : 0;
    LONG r;
    if (sa && salen) {
        union net_address b; socklen_t bl;
        long rc = to_bsd(f->inet_domain, sa, salen, &b, &bl);
        if (rc) return rc;
        r = sendto(f->native, (APTR)data, (LONG)n, flags, &b.address, bl);
    } else r = send(f->native, (APTR)data, (LONG)n, flags);
    if (r >= 0) { trace_http(f, data, n, r); changed(); return r; }
    long rc = lerr();
    if (net_trace_http && rc == -11)
        LOG("[LXHTTP] %llu send fd=%d would block, %lu bytes%s\n", (unsigned long long)now_us(), f->native,
            (unsigned long)n, (f->flags & 04000) || (lflags & 0x40) ? " (nonblocking)" : "");
    if (rc == -11) await_native(f->native, P_OUT);
    if (rc == -11 && !(f->flags & 04000) && !(lflags & 0x40)) return BLOCK;
    return rc;
}

static long net_recv_here(struct file *f, void *data, size_t n, int lflags, unsigned char *from, uint32_t *fromlen)
{
    LONG flags = ((lflags & 2) ? MSG_PEEK : 0) | ((lflags & 1) ? MSG_OOB : 0);
    union net_address b;
    socklen_t bl = sizeof(b);
    LONG r = from ? recvfrom(f->native, data, (LONG)n, flags, &b.address, &bl)
                  : recv(f->native, data, (LONG)n, flags);
    if (r >= 0) {
        if (from) *fromlen = (uint32_t)to_linux(f->inet_domain, &b, from);
        return r;
    }
    long rc = lerr();
    if (rc == -11) await_native(f->native, P_IN);
    if (rc == -11 && !(f->flags & 04000) && !(lflags & 0x40)) return BLOCK;
    return rc;
}

static long net_shutdown_here(struct file *f, int how)
{
    if (shutdown(f->native, how) < 0) return lerr();
    if (how == 1 || how == 2) f->inet_shut_wr = 1;
    return 0;
}

static long net_name_here(struct file *f, int peer, unsigned char *out, uint32_t *len)
{
    union net_address b;
    socklen_t bl = sizeof(b);
    LONG r = peer ? getpeername(f->native, &b.address, &bl) :
                    getsockname(f->native, &b.address, &bl);
    if (r < 0) return lerr();
    *len = (uint32_t)to_linux(f->inet_domain, &b, out);
    return 0;
}

/* Linux (level, option) to the BSD pair; 0 when unknown. */
static int map_opt(int level, int opt, LONG *bl, LONG *bo)
{
    if (level == 1) { /* SOL_SOCKET */
        *bl = SOL_SOCKET;
        switch (opt) {
        case 2: *bo = SO_REUSEADDR; return 1;
        case 3: *bo = SO_TYPE; return 1;
        case 4: *bo = SO_ERROR; return 1;
        case 6: *bo = SO_BROADCAST; return 1;
        case 7: *bo = SO_SNDBUF; return 1;
        case 8: *bo = SO_RCVBUF; return 1;
        case 9: *bo = SO_KEEPALIVE; return 1;
        case 10: *bo = SO_OOBINLINE; return 1;
        case 13: *bo = SO_LINGER; return 1;
        default: return 0;
        }
    }
    if (level == 6 && (opt == 1)) { *bl = IPPROTO_TCP; *bo = TCP_NODELAY; return 1; }
    if (level == 41 && opt == 26) { *bl = IPPROTO_IPV6; *bo = IPV6_V6ONLY; return 1; }
    return 0;
}

static long net_setsockopt_here(struct file *f, int level, int opt, const void *val, uint32_t len)
{
    LONG bl, bo;
    if (!map_opt(level, opt, &bl, &bo)) return 0; /* accepted, no effect */
    if (bo == SO_ERROR || bo == SO_TYPE) return -92;
    return setsockopt(f->native, bl, bo, (APTR)val, (LONG)len) < 0 ? 0 : 0;
}

static long net_getsockopt_here(struct file *f, int level, int opt, void *val, uint32_t *len)
{
    LONG bl, bo, v = 0; socklen_t vl = sizeof(v);
    if (level == 1 && opt == 3) { v = f->inet_type; memcpy(val, &v, 4); *len = 4; return 0; }
    if (!map_opt(level, opt, &bl, &bo)) { memset(val, 0, 4); *len = 4; return 0; }
    if (bo == SO_ERROR && f->inet_state == N_CONNECTING && (native_ready(f->native, P_OUT) & (P_OUT | P_ERR)))
        connect_finish(f);
    if (bo == SO_ERROR && f->inet_err) {
        v = -f->inet_err; f->inet_err = 0;
        memcpy(val, &v, 4); *len = 4;
        return 0;
    }
    if (getsockopt(f->native, bl, bo, &v, &vl) < 0) return lerr();
    if (bo == SO_ERROR) v = (LONG)-soerr_to_linux((int)v);
    memcpy(val, &v, 4);
    *len = 4;
    return 0;
}

static long net_fionread_here(struct file *f)
{
    LONG n = 0;
    if (IoctlSocket(f->native, FIONREAD, (char *)&n) < 0) return lerr();
    return n;
}

static unsigned net_poll_here(struct file *f)
{
    if (f->native < 0) return P_ERR;
    if (f->inet_type == 1 && f->inet_state == N_NEW) return P_OUT;
    unsigned r = native_ready(f->native, P_IN | P_OUT);
    if (f->inet_type == 1 && f->inet_state == N_CONNECTING) {
        if (r & (P_OUT | P_ERR)) connect_finish(f);
        else r &= ~P_IN;
    }
    if (f->inet_err) r |= P_ERR;
    if ((r & P_IN) && f->inet_type == 1 && f->inet_state == N_CONNECTED) {
        /* readable with nothing to read: the peer closed */
        LONG n = 0;
        if (IoctlSocket(f->native, FIONREAD, (char *)&n) == 0 && n == 0) {
            char c;
            LONG got = recv(f->native, &c, 1, MSG_PEEK);
            /* Linux reports POLLHUP once both directions are closed. A peer
             * that closed first is end of file: readable, and POLLRDHUP for
             * whoever asked. POLLHUP cannot be masked, so reporting it here
             * made the Wine server, which stops asking for POLLIN after the
             * end of file, return from epoll_wait forever. */
            if (got == 0) r |= P_RDHUP | (f->inet_shut_wr ? P_HUP : 0);
        }
    }
    if (r & P_ERR) r |= P_IN | P_OUT;
    return r;
}

/* Called from the service loop: report native readiness changes as world
 * changes, at most every 2 ms, so blocked calls on sockets are retried. */
static void net_tick_here(void)
{
    if (!SocketBase) return;
    uint64_t t = now_us();
    if (t - last_tick < 2000) return;
    last_tick = t;
    /* First, and whatever the combined select below says: each socket's own answer. */
    if (net_one_task) {
        int moved = 0;
        for (int i = 0; i < MAX_INET; ++i) {
            struct file *f = inet_files[i];
            if (!f) continue;
            unsigned polled = net_poll_here(f);
            if (!inet_polled_valid[i] || polled != inet_polled[i]) { inet_polled[i] = polled; inet_polled_valid[i] = 1; moved = 1; }
        }
        if (moved) changed();
    }
    int maxfd = -1;
    for (int i = 0; i < MAX_INET; ++i) {
        struct file *f = inet_files[i];
        if (f && f->native >= 0 && f->native < NET_FD_LIMIT && f->native > maxfd) maxfd = f->native;
    }
    if (maxfd < 0) return;
    bits_clear(set_r, maxfd); bits_clear(set_w, maxfd);
    for (int i = 0; i < MAX_INET; ++i) {
        struct file *f = inet_files[i];
        if (!f || f->native < 0 || f->native >= NET_FD_LIMIT) continue;
        bit_set(set_r, f->native); bit_set(set_w, f->native);
    }
    struct timeval tv = {0, 0};
    if (WaitSelect(maxfd + 1, (fd_set *)set_r, (fd_set *)set_w, NULL, &tv, NULL) < 0) return;
    int change = 0;
    for (int i = 0; i < MAX_INET; ++i) {
        struct file *f = inet_files[i];
        if (!f || f->native < 0 || f->native >= NET_FD_LIMIT) continue;
        unsigned now = (bit_isset(set_r, f->native) ? P_IN : 0) | (bit_isset(set_w, f->native) ? P_OUT : 0);
        /* A caller can observe not-ready between two equal tick samples.
         * Its next readiness must wake pending calls even without an edge. */
        if (now & inet_waiting[i]) { inet_waiting[i] &= ~now; change = 1; }
        if (now != inet_ready[i]) { inet_ready[i] = now; change = 1; }
    }
    if (change) changed();
}

/* Periodic report: every socket with its connect state and the readiness the
 * last tick saw, so a request that never completes can be matched to its socket. */
static void net_report_here(void)
{
    int n = 0;
    for (int i = 0; i < MAX_INET; ++i) {
        struct file *f = inet_files[i];
        if (!f) continue;
        ++n;
        union net_address peer; socklen_t pl = sizeof(peer);
        LONG pending = -1;
        memset(&peer, 0, sizeof(peer));
        if (f->native >= 0) { getpeername(f->native, &peer.address, &pl); IoctlSocket(f->native, FIONREAD, (char *)&pending); }
        char holders[256], watches[512];
        file_holders_text(f, holders, sizeof(holders));
        epoll_watch_text(f, watches, sizeof(watches));
        LOG("[LX]   socket %d native %d domain %d type %d state %d err %d ready %x polled %x waiting %x unread %ld peer %08x:%u refs %d held%s watched%s\n", i, f->native,
            f->inet_domain, f->inet_type, f->inet_state, f->inet_err, inet_ready[i], inet_polled_valid[i] ? inet_polled[i] : 0xffu, inet_waiting[i], (long)pending,
            f->inet_domain == 2 ? (unsigned)ntohl(peer.v4.sin_addr.s_addr) : 0,
            f->inet_domain == 2 ? (unsigned)ntohs(peer.v4.sin_port) : 0,
            f->refs, holders, watches);
    }
    LOG("[LX] sockets: %d of %d slots\n", n, MAX_INET);
}

/* ---- interfaces: netlink route dumps, SIOCGIF* and /proc/net ---------------
 * Linux programs list interfaces through NETLINK_ROUTE (musl's getifaddrs and
 * if_nameindex) and the SIOCGIF* ioctls; Wine's nsiproxy dereferences a NULL
 * if_nameindex() when netlink is missing. The table is lo plus the AROSTCP
 * IPv4 interface, read once from SIOCGIFCONF. */
#include <net/if.h>

struct lx_if { char name[16]; int index; uint32_t addr, mask; uint8_t mac[6]; int loopback; };
static struct lx_if ifs[2];

static void load_interfaces_here(void);
static void load_interfaces_thunk(void *unused) { (void)unused; load_interfaces_here(); }
static void load_interfaces(void) { net_run(load_interfaces_thunk, NULL); }
static void load_interfaces_here(void)
{
    open_socket_library();
    if (nifs) return;
    memset(ifs, 0, sizeof(ifs));
    strcpy(ifs[0].name, "lo"); ifs[0].index = 1; ifs[0].loopback = 1;
    ifs[0].addr = htonl(0x7f000001); ifs[0].mask = htonl(0xff000000);
    strcpy(ifs[1].name, "eth0"); ifs[1].index = 2;
    ifs[1].addr = htonl(0x0a00020f); ifs[1].mask = htonl(0xffffff00); /* QEMU user network default */
    static const uint8_t mac[6] = {0x52, 0x54, 0x00, 0x12, 0x34, 0x56};
    memcpy(ifs[1].mac, mac, 6);
    nifs = 2;
    if (!SocketBase) return;
    LONG s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return;
    char buf[1024];
    struct ifconf ic;
    ic.ifc_len = sizeof(buf); ic.ifc_buf = buf;
    if (IoctlSocket(s, SIOCGIFCONF, (char *)&ic) == 0) {
        for (char *p = buf; p < buf + ic.ifc_len;) {
            struct ifreq *r = (struct ifreq *)p;
            size_t salen = r->ifr_addr.sa_len > sizeof(struct sockaddr) ? r->ifr_addr.sa_len : sizeof(struct sockaddr);
            if (r->ifr_addr.sa_family == AF_INET) {
                uint32_t a = ((struct sockaddr_in *)&r->ifr_addr)->sin_addr.s_addr;
                if ((ntohl(a) >> 24) != 127 && a) {
                    struct ifreq m = *r;
                    ifs[1].addr = a;
                    if (IoctlSocket(s, SIOCGIFNETMASK, (char *)&m) == 0)
                        ifs[1].mask = ((struct sockaddr_in *)&m.ifr_addr)->sin_addr.s_addr;
                    break;
                }
            }
            p += IFNAMSIZ + salen;
        }
    }
    CloseSocket(s);
    LOG("[LX] interfaces: lo, eth0 %u.%u.%u.%u/%u.%u.%u.%u\n", ntohl(ifs[1].addr) >> 24, (ntohl(ifs[1].addr) >> 16) & 255,
        (ntohl(ifs[1].addr) >> 8) & 255, ntohl(ifs[1].addr) & 255, ntohl(ifs[1].mask) >> 24, (ntohl(ifs[1].mask) >> 16) & 255,
        (ntohl(ifs[1].mask) >> 8) & 255, ntohl(ifs[1].mask) & 255);
}
static int prefix_len(uint32_t mask) { return __builtin_popcount(ntohl(mask)); }
static unsigned lx_flags(const struct lx_if *i)
{
    return i->loopback ? (1 | 8 | 0x40 | 0x10000) : (1 | 2 | 0x40 | 0x1000 | 0x10000);
}

/* netlink buffers */
struct nlq { unsigned char *data; size_t len, cap, off; };
static void nl_put(struct nlq *q, const void *p, size_t n)
{
    size_t need = q->len + ((n + 3) & ~3UL);
    if (need > q->cap) { q->cap = need * 2 + 512; q->data = realloc(q->data, q->cap); }
    memcpy(q->data + q->len, p, n);
    memset(q->data + q->len + n, 0, ((n + 3) & ~3UL) - n);
    q->len = need;
}
static void nl_attr(unsigned char *msg, size_t *len, uint16_t type, const void *p, uint16_t n)
{
    uint16_t al = (uint16_t)(4 + n);
    memcpy(msg + *len, &al, 2); memcpy(msg + *len + 2, &type, 2);
    memcpy(msg + *len + 4, p, n);
    memset(msg + *len + al, 0, ((al + 3) & ~3U) - al);
    *len += (al + 3) & ~3U;
}
static void nl_msg(struct nlq *q, uint16_t type, uint32_t seq, uint32_t pid, unsigned char *msg, size_t len)
{
    uint32_t l = (uint32_t)len; uint16_t flags = 2; /* NLM_F_MULTI */
    memcpy(msg, &l, 4); memcpy(msg + 4, &type, 2); memcpy(msg + 6, &flags, 2);
    memcpy(msg + 8, &seq, 4); memcpy(msg + 12, &pid, 4);
    nl_put(q, msg, len);
}

long net_netlink_socket(int type, int proto, struct file **out)
{
    if (proto != 0) return -93; /* only NETLINK_ROUTE */
    struct file *f = file_new(F_NETLINK);
    if (!f) return -12;
    f->nl = calloc(1, sizeof(struct nlq));
    f->flags |= 2;
    if (type & 04000) f->flags |= 04000;
    load_interfaces();
    *out = f;
    return 0;
}
void net_netlink_close(struct file *f)
{
    struct nlq *q = f->nl;
    if (q) { free(q->data); free(q); }
    f->nl = NULL;
}
static long net_netlink_send_here(struct file *f, const unsigned char *data, size_t n, uint32_t pid)
{
    struct nlq *q = f->nl;
    size_t off = 0;
    while (off + 16 <= n) {
        uint32_t len, seq; uint16_t type, flags;
        memcpy(&len, data + off, 4); memcpy(&type, data + off + 4, 2); memcpy(&flags, data + off + 6, 2); memcpy(&seq, data + off + 8, 4);
        if (len < 16 || off + len > n) break;
        unsigned char family = len > 16 ? data[off + 16] : 0;
        unsigned char msg[256];
        if (type == 18) { /* RTM_GETLINK */
            for (int i = 0; i < nifs; ++i) {
                size_t l = 16;
                memset(msg, 0, sizeof(msg));
                uint16_t arp = ifs[i].loopback ? 772 : 1;
                int32_t idx = ifs[i].index; uint32_t fl = lx_flags(&ifs[i]), change = 0xffffffff;
                msg[l] = 0; memcpy(msg + l + 2, &arp, 2); memcpy(msg + l + 4, &idx, 4); memcpy(msg + l + 8, &fl, 4); memcpy(msg + l + 12, &change, 4);
                l += 16;
                nl_attr(msg, &l, 3, ifs[i].name, (uint16_t)(strlen(ifs[i].name) + 1));
                nl_attr(msg, &l, 1, ifs[i].mac, 6);
                static const uint8_t bcast[6] = {255, 255, 255, 255, 255, 255};
                nl_attr(msg, &l, 2, ifs[i].loopback ? ifs[i].mac : bcast, 6);
                uint32_t mtu = ifs[i].loopback ? 65536 : 1500; nl_attr(msg, &l, 4, &mtu, 4);
                uint8_t oper = 6; nl_attr(msg, &l, 16, &oper, 1);
                nl_msg(q, 16, seq, pid, msg, l);
            }
        } else if (type == 22) { /* RTM_GETADDR */
            if (family == 0 || family == 2)
                for (int i = 0; i < nifs; ++i) {
                    size_t l = 16;
                    memset(msg, 0, sizeof(msg));
                    msg[l] = 2; msg[l + 1] = (unsigned char)prefix_len(ifs[i].mask); msg[l + 2] = 0x80; msg[l + 3] = ifs[i].loopback ? 254 : 0;
                    uint32_t idx = (uint32_t)ifs[i].index; memcpy(msg + l + 4, &idx, 4);
                    l += 8;
                    nl_attr(msg, &l, 1, &ifs[i].addr, 4);
                    nl_attr(msg, &l, 2, &ifs[i].addr, 4);
                    if (!ifs[i].loopback) { uint32_t b = ifs[i].addr | ~ifs[i].mask; nl_attr(msg, &l, 4, &b, 4); }
                    nl_attr(msg, &l, 3, ifs[i].name, (uint16_t)(strlen(ifs[i].name) + 1));
                    nl_msg(q, 20, seq, pid, msg, l);
                }
        } else if (!(flags & 0x300)) { /* not a dump: acknowledge */
            memset(msg, 0, 36);
            int32_t err = 0; memcpy(msg + 16, &err, 4); memcpy(msg + 20, data + off, 16);
            uint32_t l = 36; uint16_t t = 2, fl = 0;
            memcpy(msg, &l, 4); memcpy(msg + 4, &t, 2); memcpy(msg + 6, &fl, 2); memcpy(msg + 8, &seq, 4); memcpy(msg + 12, &pid, 4);
            nl_put(q, msg, 36);
            off += (len + 3) & ~3U;
            continue;
        }
        { /* NLMSG_DONE */
            memset(msg, 0, 20);
            nl_msg(q, 3, seq, pid, msg, 20);
        }
        off += (len + 3) & ~3U;
    }
    changed();
    return (long)n;
}
long net_netlink_recv(struct file *f, unsigned char *out, size_t n, int peek)
{
    struct nlq *q = f->nl;
    if (q->off >= q->len) return (f->flags & 04000) ? -11 : BLOCK;
    size_t take = 0;
    while (q->off + take + 16 <= q->len) {
        uint32_t l; memcpy(&l, q->data + q->off + take, 4);
        size_t al = (l + 3) & ~3U;
        if (take + al > n) break;
        take += al;
    }
    if (!take) { uint32_t l; memcpy(&l, q->data + q->off, 4); take = n < l ? n : l; }
    memcpy(out, q->data + q->off, take);
    if (!peek) {
        q->off += take;
        if (q->off >= q->len) q->off = q->len = 0;
    }
    return (long)take;
}
unsigned net_netlink_poll(struct file *f)
{
    struct nlq *q = f->nl;
    return (q && q->off < q->len ? P_IN : 0) | P_OUT;
}

/* SIOCGIF* on a socket, Linux struct ifreq (40 bytes) in and out */
static long net_if_ioctl_here(unsigned long req, unsigned char ifr[40])
{
    load_interfaces();
    const struct lx_if *i = NULL;
    if (req == 0x8910) { /* SIOCGIFNAME: by index */
        int32_t idx; memcpy(&idx, ifr + 16, 4);
        for (int k = 0; k < nifs; ++k) if (ifs[k].index == idx) i = &ifs[k];
        if (!i) return -19;
        memset(ifr, 0, 16); strcpy((char *)ifr, i->name);
        return 0;
    }
    for (int k = 0; k < nifs; ++k) if (!strncmp((char *)ifr, ifs[k].name, 16)) i = &ifs[k];
    if (!i) return -19; /* ENODEV */
    memset(ifr + 16, 0, 24);
    uint16_t two = 2;
    switch (req) {
    case 0x8913: { uint16_t fl = (uint16_t)lx_flags(i); memcpy(ifr + 16, &fl, 2); return 0; } /* SIOCGIFFLAGS */
    case 0x8921: { int32_t mtu = i->loopback ? 65536 : 1500; memcpy(ifr + 16, &mtu, 4); return 0; } /* SIOCGIFMTU */
    case 0x8933: { int32_t idx = i->index; memcpy(ifr + 16, &idx, 4); return 0; } /* SIOCGIFINDEX */
    case 0x8927: { uint16_t arp = i->loopback ? 772 : 1; memcpy(ifr + 16, &arp, 2); memcpy(ifr + 18, i->mac, 6); return 0; } /* SIOCGIFHWADDR */
    case 0x8915: memcpy(ifr + 16, &two, 2); memcpy(ifr + 20, &i->addr, 4); return 0; /* SIOCGIFADDR */
    case 0x891b: memcpy(ifr + 16, &two, 2); memcpy(ifr + 20, &i->mask, 4); return 0; /* SIOCGIFNETMASK */
    case 0x8919: { uint32_t b = i->addr | ~i->mask; memcpy(ifr + 16, &two, 2); memcpy(ifr + 20, &b, 4); return 0; } /* SIOCGIFBRDADDR */
    default: return -25;
    }
}

/* /proc/net text */
static char * net_proc_text_here(const char *p, size_t *len)
{
    if (!strcmp(p, "/proc/net/pnp")) {
        /* This Linux proc file can be the target of /etc/resolv.conf.
         * Snapshot the live native resolver configuration on every open. */
        const char header[] = "# nameservers from AROSTCP\n";
        struct List *servers = NULL;
        if (open_socket_library() && SocketBase->lib_NegSize >= 89 * LIB_VECTSIZE)
            servers = ObtainDomainNameServerList();
        size_t bytes = sizeof(header);
        struct DomainNameServerNode *node;
        if (servers) {
            ForeachNode(servers, node)
                bytes += strlen((char *)node->dnsn_Address) + sizeof("nameserver\n");
        }
        char *text = malloc(bytes);
        if (text) {
            memcpy(text, header, sizeof(header));
            char *end = text + sizeof(header) - 1;
            if (servers) {
                ForeachNode(servers, node)
                    end += sprintf(end, "nameserver %s\n", (char *)node->dnsn_Address);
            }
            *len = (size_t)(end - text);
        }
        if (servers) ReleaseDomainNameServerList(servers);
        return text;
    }
    load_interfaces();
    char *b = malloc(2048);
    if (!b) return NULL;
    if (!strcmp(p, "/proc/net/dev")) {
        int o = snprintf(b, 2048, "Inter-|   Receive                                                |  Transmit\n"
            " face |bytes    packets errs drop fifo frame compressed multicast|bytes    packets errs drop fifo colls carrier compressed\n");
        for (int i = 0; i < nifs; ++i)
            o += snprintf(b + o, 2048 - o, "%6s:       0       0    0    0    0     0          0         0        0       0    0    0    0     0       0          0\n", ifs[i].name);
    } else if (!strcmp(p, "/proc/net/route")) {
        uint32_t gw = (ifs[1].addr & ifs[1].mask) | htonl(2);
        snprintf(b, 2048, "Iface\tDestination\tGateway \tFlags\tRefCnt\tUse\tMetric\tMask\t\tMTU\tWindow\tIRTT\n"
            "eth0\t00000000\t%08X\t0003\t0\t0\t0\t00000000\t0\t0\t0\n"
            "eth0\t%08X\t00000000\t0001\t0\t0\t0\t%08X\t0\t0\t0\n", gw, ifs[1].addr & ifs[1].mask, ifs[1].mask);
    } else if (!strcmp(p, "/proc/net/arp")) {
        snprintf(b, 2048, "IP address       HW type     Flags       HW address            Mask     Device\n");
    } else { free(b); return NULL; }
    *len = strlen(b);
    return b;
}

/* ---- one task for the socket library -------------------------------------------------
 * bsdsocket.library belongs to the task that opened it: its descriptors and
 * its waits exist for that task only. In served mode every Linux thread's own
 * task handles its calls, so the functions above are handed to the
 * controller's first task (host_run), which opened the library. */
int net_one_task;
void host_run(void (*job)(void *), void *argument);
static void net_run(void (*job)(void *), void *argument)
{
    if (net_one_task) host_run(job, argument); else job(argument);
}

struct net_init_args {  int result; };
static void net_init_thunk(void *p) { struct net_init_args *a = p; (void)a; a->result = net_init_here(); }
int net_init(void)
{
    struct net_init_args a = {0};
    net_run(net_init_thunk, &a);
    return a.result;
}

struct net_socket_args { int domain; int type; int proto; struct file **out; long result; };
static void net_socket_thunk(void *p) { struct net_socket_args *a = p; (void)a; a->result = net_socket_here(a->domain, a->type, a->proto, a->out); if (net_one_task && !a->result && a->out && *a->out) net_polled_refresh(*a->out); }
long net_socket(int domain, int type, int proto, struct file **out)
{
    struct net_socket_args a = {domain, type, proto, out};
    net_run(net_socket_thunk, &a);
    return a.result;
}

struct net_close_args { struct file *f; };
static void net_close_thunk(void *p) { struct net_close_args *a = p; (void)a; net_close_here(a->f); }
void net_close(struct file *f)
{
    struct net_close_args a = {f};
    net_run(net_close_thunk, &a);
}

struct net_bind_args { struct file *f; const unsigned char *sa; size_t len; long result; };
static void net_bind_thunk(void *p) { struct net_bind_args *a = p; (void)a; a->result = net_bind_here(a->f, a->sa, a->len); if (net_one_task && a->f) net_polled_refresh(a->f); }
long net_bind(struct file *f, const unsigned char *sa, size_t len)
{
    struct net_bind_args a = {f, sa, len};
    net_run(net_bind_thunk, &a);
    return a.result;
}

struct net_listen_args { struct file *f; int backlog; long result; };
static void net_listen_thunk(void *p) { struct net_listen_args *a = p; (void)a; a->result = net_listen_here(a->f, a->backlog); if (net_one_task && a->f) net_polled_refresh(a->f); }
long net_listen(struct file *f, int backlog)
{
    struct net_listen_args a = {f, backlog};
    net_run(net_listen_thunk, &a);
    return a.result;
}

struct net_connect_args { struct file *f; const unsigned char *sa; size_t len; long result; };
static void net_connect_thunk(void *p) { struct net_connect_args *a = p; (void)a; a->result = net_connect_here(a->f, a->sa, a->len); if (net_one_task && a->f) net_polled_refresh(a->f); }
long net_connect(struct file *f, const unsigned char *sa, size_t len)
{
    struct net_connect_args a = {f, sa, len};
    net_run(net_connect_thunk, &a);
    return a.result;
}

struct net_accept_args { struct file *f; struct file **out; unsigned char *peer; uint32_t *peerlen; long result; };
static void net_accept_thunk(void *p) { struct net_accept_args *a = p; (void)a; a->result = net_accept_here(a->f, a->out, a->peer, a->peerlen); if (net_one_task && a->f) net_polled_refresh(a->f); if (net_one_task && a->out && a->result >= 0 && *a->out) net_polled_refresh(*a->out); }
long net_accept(struct file *f, struct file **out, unsigned char *peer, uint32_t *peerlen)
{
    struct net_accept_args a = {f, out, peer, peerlen};
    net_run(net_accept_thunk, &a);
    return a.result;
}

struct net_send_args { struct file *f; const void *data; size_t n; int lflags; const unsigned char *sa; size_t salen; long result; };
static void net_send_thunk(void *p) { struct net_send_args *a = p; (void)a; a->result = net_send_here(a->f, a->data, a->n, a->lflags, a->sa, a->salen); if (net_one_task && a->f) net_polled_refresh(a->f); }
long net_send(struct file *f, const void *data, size_t n, int lflags, const unsigned char *sa, size_t salen)
{
    struct net_send_args a = {f, data, n, lflags, sa, salen};
    net_run(net_send_thunk, &a);
    return a.result;
}

struct net_recv_args { struct file *f; void *data; size_t n; int lflags; unsigned char *from; uint32_t *fromlen; long result; };
static void net_recv_thunk(void *p) { struct net_recv_args *a = p; (void)a; a->result = net_recv_here(a->f, a->data, a->n, a->lflags, a->from, a->fromlen); if (net_one_task && a->f) net_polled_refresh(a->f); }
long net_recv(struct file *f, void *data, size_t n, int lflags, unsigned char *from, uint32_t *fromlen)
{
    struct net_recv_args a = {f, data, n, lflags, from, fromlen};
    net_run(net_recv_thunk, &a);
    return a.result;
}

struct net_shutdown_args { struct file *f; int how; long result; };
static void net_shutdown_thunk(void *p) { struct net_shutdown_args *a = p; (void)a; a->result = net_shutdown_here(a->f, a->how); if (net_one_task && a->f) net_polled_refresh(a->f); }
long net_shutdown(struct file *f, int how)
{
    struct net_shutdown_args a = {f, how};
    net_run(net_shutdown_thunk, &a);
    return a.result;
}

struct net_name_args { struct file *f; int peer; unsigned char *out; uint32_t *len; long result; };
static void net_name_thunk(void *p) { struct net_name_args *a = p; (void)a; a->result = net_name_here(a->f, a->peer, a->out, a->len); }
long net_name(struct file *f, int peer, unsigned char *out, uint32_t *len)
{
    struct net_name_args a = {f, peer, out, len};
    net_run(net_name_thunk, &a);
    return a.result;
}

struct net_setsockopt_args { struct file *f; int level; int opt; const void *val; uint32_t len; long result; };
static void net_setsockopt_thunk(void *p) { struct net_setsockopt_args *a = p; (void)a; a->result = net_setsockopt_here(a->f, a->level, a->opt, a->val, a->len); }
long net_setsockopt(struct file *f, int level, int opt, const void *val, uint32_t len)
{
    struct net_setsockopt_args a = {f, level, opt, val, len};
    net_run(net_setsockopt_thunk, &a);
    return a.result;
}

struct net_getsockopt_args { struct file *f; int level; int opt; void *val; uint32_t *len; long result; };
static void net_getsockopt_thunk(void *p) { struct net_getsockopt_args *a = p; (void)a; a->result = net_getsockopt_here(a->f, a->level, a->opt, a->val, a->len); if (net_one_task && a->f) net_polled_refresh(a->f); }
long net_getsockopt(struct file *f, int level, int opt, void *val, uint32_t *len)
{
    struct net_getsockopt_args a = {f, level, opt, val, len};
    net_run(net_getsockopt_thunk, &a);
    return a.result;
}

struct net_fionread_args { struct file *f; long result; };
static void net_fionread_thunk(void *p) { struct net_fionread_args *a = p; (void)a; a->result = net_fionread_here(a->f); }
long net_fionread(struct file *f)
{
    struct net_fionread_args a = {f};
    net_run(net_fionread_thunk, &a);
    return a.result;
}

struct net_poll_args { struct file *f; unsigned result; };
static void net_poll_thunk(void *p) { struct net_poll_args *a = p; (void)a; a->result = net_poll_here(a->f); }
static void net_polled_refresh(struct file *f)
{
    for (int i = 0; i < MAX_INET; ++i)
        if (inet_files[i] == f) {
            unsigned polled = net_poll_here(f);
            /* a blocked poll or epoll learns of readiness only through changed() */
            if (!inet_polled_valid[i] || polled != inet_polled[i]) changed();
            inet_polled[i] = polled; inet_polled_valid[i] = 1;
            return;
        }
}
unsigned net_poll(struct file *f)
{
    if (net_one_task)
        for (int i = 0; i < MAX_INET; ++i)
            if (inet_files[i] == f && inet_polled_valid[i]) return inet_polled[i];
    struct net_poll_args a = {f};
    net_run(net_poll_thunk, &a);
    return a.result;
}

struct net_tick_args { int unused; };
static void net_tick_thunk(void *p) { struct net_tick_args *a = p; (void)a; net_tick_here(); }
void net_tick(void)
{
    struct net_tick_args a;
    net_run(net_tick_thunk, &a);
}

struct net_if_ioctl_args { unsigned long req; unsigned char *ifr; long result; };
static void net_if_ioctl_thunk(void *p) { struct net_if_ioctl_args *a = p; (void)a; a->result = net_if_ioctl_here(a->req, a->ifr); }
long net_if_ioctl(unsigned long req, unsigned char ifr[40])
{
    struct net_if_ioctl_args a = {req, ifr};
    net_run(net_if_ioctl_thunk, &a);
    return a.result;
}

struct net_report_args { int unused; };
static void net_report_thunk(void *p) { struct net_report_args *a = p; (void)a; net_report_here(); }
void net_report(void)
{
    struct net_report_args a = {0};
    net_run(net_report_thunk, &a);
}

struct net_netlink_send_args { struct file *f; const unsigned char *data; size_t n; uint32_t pid; long result; };
static void net_netlink_send_thunk(void *p) { struct net_netlink_send_args *a = p; (void)a; a->result = net_netlink_send_here(a->f, a->data, a->n, a->pid); }
long net_netlink_send(struct file *f, const unsigned char *data, size_t n, uint32_t pid)
{
    struct net_netlink_send_args a = {f, data, n, pid};
    net_run(net_netlink_send_thunk, &a);
    return a.result;
}

struct net_proc_text_args { const char *p; size_t *len; char * result; };
static void net_proc_text_thunk(void *p) { struct net_proc_text_args *a = p; (void)a; a->result = net_proc_text_here(a->p, a->len); }
char * net_proc_text(const char *p, size_t *len)
{
    struct net_proc_text_args a = {p, len};
    net_run(net_proc_text_thunk, &a);
    return a.result;
}

/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * AF_INET sockets for the Linux personality, backed by bsdsocket.library.
 *
 * Every native socket is non-blocking and owned by the controller's main
 * Process (bsdsocket descriptors belong to the opener). A Linux blocking call
 * that would block returns BLOCK and is retried when the world changes;
 * net_tick() turns native readiness changes into world changes. The file can
 * travel between processes with SCM_RIGHTS like any other, which wineserver
 * needs to wait on sockets for its clients. */
#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

/* Linux poll bits */
#define P_IN 1
#define P_OUT 4
#define P_ERR 8
#define P_HUP 16
#define P_RDHUP 0x2000

struct Library *SocketBase;

enum { N_NEW, N_CONNECTING, N_CONNECTED };
#define MAX_INET 256
static struct file *inet_files[MAX_INET];
static unsigned inet_ready[MAX_INET];
static uint64_t last_tick;

int net_init(void)
{
    SocketBase = OpenLibrary((CONST_STRPTR)"bsdsocket.library", 4);
    if (!SocketBase) LOG("[LX] no bsdsocket.library: AF_INET sockets unavailable\n");
    return SocketBase != NULL;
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
    for (int i = 0; i < MAX_INET; ++i) if (!inet_files[i]) { inet_files[i] = f; inet_ready[i] = 0; return; }
}
static void untrack(struct file *f)
{
    for (int i = 0; i < MAX_INET; ++i) if (inet_files[i] == f) inet_files[i] = NULL;
}

long net_socket(int domain, int type, int proto, struct file **out)
{
    int base = type & 0xf;
    if (domain != 2) return -97;
    if (!SocketBase) return -97;
    if (base != 1 && base != 2) return -94; /* ESOCKTNOSUPPORT */
    LONG s = socket(AF_INET, base == 1 ? SOCK_STREAM : SOCK_DGRAM, proto);
    if (s < 0) return lerr();
    LONG one = 1;
    IoctlSocket(s, FIONBIO, (char *)&one);
    struct file *f = file_new(F_INET);
    if (!f) { CloseSocket(s); return -12; }
    f->native = (int)s;
    f->inet_type = base;
    f->inet_state = N_NEW;
    f->flags |= 2;
    if (type & 04000) f->flags |= 04000;
    track(f);
    *out = f;
    return 0;
}

void net_close(struct file *f)
{
    untrack(f);
    if (SocketBase && f->native >= 0) CloseSocket(f->native);
    f->native = -1;
}

/* Linux struct sockaddr_in (family u16 LE) to the BSD layout (len, family). */
static long to_bsd(const unsigned char *l, size_t len, struct sockaddr_in *b)
{
    uint16_t fam;
    if (len < 8) return -22;
    memcpy(&fam, l, 2);
    if (fam != 2) return -97;
    memset(b, 0, sizeof(*b));
    b->sin_len = sizeof(*b);
    b->sin_family = AF_INET;
    memcpy(&b->sin_port, l + 2, 2);
    memcpy(&b->sin_addr, l + 4, 4);
    return 0;
}
static size_t to_linux(const struct sockaddr_in *b, unsigned char l[16])
{
    memset(l, 0, 16);
    uint16_t fam = 2;
    memcpy(l, &fam, 2);
    memcpy(l + 2, &b->sin_port, 2);
    memcpy(l + 4, &b->sin_addr, 4);
    return 16;
}

static unsigned native_ready(int s, unsigned want)
{
    fd_set r, w, e;
    FD_ZERO(&r); FD_ZERO(&w); FD_ZERO(&e);
    if (want & P_IN) FD_SET(s, &r);
    if (want & P_OUT) FD_SET(s, &w);
    FD_SET(s, &e);
    struct timeval tv = {0, 0};
    if (WaitSelect(s + 1, &r, &w, &e, &tv, NULL) <= 0) return 0;
    return (FD_ISSET(s, &r) ? P_IN : 0) | (FD_ISSET(s, &w) ? P_OUT : 0) | (FD_ISSET(s, &e) ? P_ERR : 0);
}

long net_bind(struct file *f, const unsigned char *sa, size_t len)
{
    struct sockaddr_in b;
    long rc = to_bsd(sa, len, &b);
    if (rc) return rc;
    return bind(f->native, (struct sockaddr *)&b, sizeof(b)) < 0 ? lerr() : 0;
}

long net_listen(struct file *f, int backlog)
{
    return listen(f->native, backlog) < 0 ? lerr() : 0;
}

long net_connect(struct file *f, const unsigned char *sa, size_t len)
{
    if (f->inet_state == N_CONNECTING) {
        unsigned r = native_ready(f->native, P_OUT);
        if (!(r & (P_OUT | P_ERR))) return (f->flags & 04000) ? -114 : BLOCK;
        LONG err = 0; socklen_t el = sizeof(err);
        getsockopt(f->native, SOL_SOCKET, SO_ERROR, &err, &el);
        f->inet_state = err ? N_NEW : N_CONNECTED;
        changed();
        return soerr_to_linux((int)err);
    }
    if (f->inet_state == N_CONNECTED && f->inet_type == 1) return -106;
    struct sockaddr_in b;
    long rc = to_bsd(sa, len, &b);
    if (rc) return rc;
    if (connect(f->native, (struct sockaddr *)&b, sizeof(b)) == 0) { f->inet_state = N_CONNECTED; return 0; }
    rc = lerr();
    if (rc == -115) {
        f->inet_state = N_CONNECTING;
        return (f->flags & 04000) ? -115 : BLOCK;
    }
    return rc;
}

long net_accept(struct file *f, struct file **out, unsigned char *peer, uint32_t *peerlen)
{
    struct sockaddr_in b;
    socklen_t bl = sizeof(b);
    LONG s = accept(f->native, (struct sockaddr *)&b, &bl);
    if (s < 0) {
        long rc = lerr();
        return rc == -11 && !(f->flags & 04000) ? BLOCK : rc;
    }
    LONG one = 1;
    IoctlSocket(s, FIONBIO, (char *)&one);
    struct file *n = file_new(F_INET);
    if (!n) { CloseSocket(s); return -12; }
    n->native = (int)s; n->inet_type = 1; n->inet_state = N_CONNECTED; n->flags |= 2;
    track(n);
    if (peer) *peerlen = (uint32_t)to_linux(&b, peer);
    *out = n;
    return 0;
}

long net_send(struct file *f, const void *data, size_t n, int lflags, const unsigned char *sa, size_t salen)
{
    LONG flags = (lflags & 1) ? MSG_OOB : 0;
    LONG r;
    if (sa && salen) {
        struct sockaddr_in b;
        long rc = to_bsd(sa, salen, &b);
        if (rc) return rc;
        r = sendto(f->native, (APTR)data, (LONG)n, flags, (struct sockaddr *)&b, sizeof(b));
    } else r = send(f->native, (APTR)data, (LONG)n, flags);
    if (r >= 0) { changed(); return r; }
    long rc = lerr();
    if (rc == -11 && !(f->flags & 04000) && !(lflags & 0x40)) return BLOCK;
    return rc;
}

long net_recv(struct file *f, void *data, size_t n, int lflags, unsigned char *from, uint32_t *fromlen)
{
    LONG flags = ((lflags & 2) ? MSG_PEEK : 0) | ((lflags & 1) ? MSG_OOB : 0);
    struct sockaddr_in b;
    socklen_t bl = sizeof(b);
    LONG r = from ? recvfrom(f->native, data, (LONG)n, flags, (struct sockaddr *)&b, &bl)
                  : recv(f->native, data, (LONG)n, flags);
    if (r >= 0) {
        if (from) *fromlen = (uint32_t)to_linux(&b, from);
        return r;
    }
    long rc = lerr();
    if (rc == -11 && !(f->flags & 04000) && !(lflags & 0x40)) return BLOCK;
    return rc;
}

long net_shutdown(struct file *f, int how)
{
    return shutdown(f->native, how) < 0 ? lerr() : 0;
}

long net_name(struct file *f, int peer, unsigned char *out, uint32_t *len)
{
    struct sockaddr_in b;
    socklen_t bl = sizeof(b);
    LONG r = peer ? getpeername(f->native, (struct sockaddr *)&b, &bl) : getsockname(f->native, (struct sockaddr *)&b, &bl);
    if (r < 0) return lerr();
    *len = (uint32_t)to_linux(&b, out);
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
    return 0;
}

long net_setsockopt(struct file *f, int level, int opt, const void *val, uint32_t len)
{
    LONG bl, bo;
    if (!map_opt(level, opt, &bl, &bo)) return 0; /* accepted, no effect */
    if (bo == SO_ERROR || bo == SO_TYPE) return -92;
    return setsockopt(f->native, bl, bo, (APTR)val, (LONG)len) < 0 ? 0 : 0;
}

long net_getsockopt(struct file *f, int level, int opt, void *val, uint32_t *len)
{
    LONG bl, bo, v = 0; socklen_t vl = sizeof(v);
    if (level == 1 && opt == 3) { v = f->inet_type; memcpy(val, &v, 4); *len = 4; return 0; }
    if (!map_opt(level, opt, &bl, &bo)) { memset(val, 0, 4); *len = 4; return 0; }
    if (getsockopt(f->native, bl, bo, &v, &vl) < 0) return lerr();
    if (bo == SO_ERROR) v = (LONG)-soerr_to_linux((int)v);
    memcpy(val, &v, 4);
    *len = 4;
    return 0;
}

long net_fionread(struct file *f)
{
    LONG n = 0;
    if (IoctlSocket(f->native, FIONREAD, (char *)&n) < 0) return lerr();
    return n;
}

unsigned net_poll(struct file *f)
{
    if (f->native < 0) return P_ERR;
    if (f->inet_type == 1 && f->inet_state == N_NEW) return P_OUT;
    unsigned r = native_ready(f->native, P_IN | P_OUT);
    if (f->inet_type == 1 && f->inet_state == N_CONNECTING) r &= ~P_IN;
    if ((r & P_IN) && f->inet_type == 1 && f->inet_state == N_CONNECTED) {
        /* readable with nothing to read: the peer closed */
        LONG n = 0;
        if (IoctlSocket(f->native, FIONREAD, (char *)&n) == 0 && n == 0) {
            char c;
            LONG got = recv(f->native, &c, 1, MSG_PEEK);
            if (got == 0) r |= P_HUP | P_RDHUP;
        }
    }
    if (r & P_ERR) r |= P_IN | P_OUT;
    return r;
}

/* Called from the service loop: report native readiness changes as world
 * changes, at most every 2 ms, so blocked calls on sockets are retried. */
void net_tick(void)
{
    if (!SocketBase) return;
    uint64_t t = now_us();
    if (t - last_tick < 2000) return;
    last_tick = t;
    int any = 0, maxfd = -1;
    fd_set r, w;
    FD_ZERO(&r); FD_ZERO(&w);
    for (int i = 0; i < MAX_INET; ++i) {
        struct file *f = inet_files[i];
        if (!f || f->native < 0) continue;
        FD_SET(f->native, &r); FD_SET(f->native, &w);
        if (f->native > maxfd) maxfd = f->native;
        any = 1;
    }
    if (!any) return;
    struct timeval tv = {0, 0};
    if (WaitSelect(maxfd + 1, &r, &w, NULL, &tv, NULL) < 0) return;
    int change = 0;
    for (int i = 0; i < MAX_INET; ++i) {
        struct file *f = inet_files[i];
        if (!f || f->native < 0) continue;
        unsigned now = (FD_ISSET(f->native, &r) ? P_IN : 0) | (FD_ISSET(f->native, &w) ? P_OUT : 0);
        if (now != inet_ready[i]) { inet_ready[i] = now; change = 1; }
    }
    if (change) changed();
}

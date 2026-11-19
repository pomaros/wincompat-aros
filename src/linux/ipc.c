/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Pipes, AF_UNIX sockets with descriptor passing, eventfd readiness and
 * epoll, all inside the controller. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

#define LX_EAGAIN 11
#define LX_EINVAL 22
#define LX_EPIPE 32
#define LX_ENOTCONN 107
#define LX_EISCONN 106
#define LX_ECONNREFUSED 111
#define LX_EAFNOSUPPORT 97
#define LX_EOPNOTSUPP 95
#define LX_ENOENT 2
#define LX_EBADF 9

#define P_IN 1
#define P_PRI 2
#define P_OUT 4
#define P_ERR 8
#define P_HUP 16
#define P_RDHUP 0x2000

int mem_bind_socket(const char *path, void *sock);
void *mem_find_socket(const char *path);
void mem_forget_socket(void *sock);

/* ---- pipes ---------------------------------------------------------------------- */
struct pipebuf *pipe_new(void)
{
    struct pipebuf *b = calloc(1, sizeof(*b));
    if (!b) return NULL;
    b->cap = 65536;
    b->data = malloc(b->cap);
    if (!b->data) { free(b); return NULL; }
    return b;
}
long pipe_read(struct file *f, void *buf, size_t n)
{
    struct pipebuf *b = f->pipe;
    if (!b->count) {
        if (!b->writers) return 0;
        return (f->flags & 04000) ? -LX_EAGAIN : BLOCK;
    }
    if (n > b->count) n = b->count;
    for (size_t i = 0; i < n; ++i) ((unsigned char *)buf)[i] = b->data[(b->head + i) % b->cap];
    b->head = (b->head + n) % b->cap;
    b->count -= n;
    changed();
    return (long)n;
}
long pipe_write(struct file *f, const void *buf, size_t n)
{
    struct pipebuf *b = f->pipe;
    if (!b->readers) return -LX_EPIPE;
    size_t space = b->cap - b->count;
    if (!space) return (f->flags & 04000) ? -LX_EAGAIN : BLOCK;
    /* writes up to PIPE_BUF are atomic */
    if (n <= 4096 && n > space) return (f->flags & 04000) ? -LX_EAGAIN : BLOCK;
    if (n > space) n = space;
    for (size_t i = 0; i < n; ++i) b->data[(b->head + b->count + i) % b->cap] = ((const unsigned char *)buf)[i];
    b->count += n;
    changed();
    return (long)n;
}

/* ---- unix sockets ---------------------------------------------------------------- */
struct msg {
    struct msg *next;
    unsigned char *data;
    size_t len, off;
    struct file **fds;
    int nfds;
};
enum sstate { S_NEW, S_BOUND, S_LISTEN, S_CONN, S_CLOSED };
struct sock {
    int refs;
    int type;
    enum sstate state;
    struct sock *peer;
    struct msg *head, *tail;
    size_t queued;
    uint64_t unread_since;      /* when the receive queue last went from empty to not empty */
    struct sock **backlog;
    int nbacklog;
    int shut_rd, shut_wr, peer_gone;
    char path[MAX_PATH], peerpath[MAX_PATH];
};

static struct sock *sock_alloc(int type)
{
    struct sock *s = calloc(1, sizeof(*s));
    if (s) { s->type = type; s->refs = 1; }
    return s;
}
static void msg_free(struct msg *m)
{
    for (int i = 0; i < m->nfds; ++i) if (m->fds[i]) file_put(m->fds[i]);
    free(m->fds);
    free(m->data);
    free(m);
}
void sock_release(struct sock *s)
{
    if (!s) return;
    if (s->peer) { s->peer->peer_gone = 1; s->peer->peer = NULL; s->peer = NULL; }
    while (s->head) { struct msg *m = s->head; s->head = m->next; msg_free(m); }
    for (int i = 0; i < s->nbacklog; ++i) sock_release(s->backlog[i]);
    free(s->backlog);
    if (s->state == S_LISTEN || s->state == S_BOUND) mem_forget_socket(s);
    free(s);
    changed();
}

long sock_socket(int domain, int type, struct file **out)
{
    int base = type & 0xf;
    if (domain != 1) return -LX_EAFNOSUPPORT;
    if (base != 1 && base != 2 && base != 5) return -LX_EINVAL;
    struct file *f = file_new(F_SOCK);
    if (!f) return -12;
    f->sock = sock_alloc(base);
    if (!f->sock) { file_put(f); return -12; }
    if (type & 04000) f->flags |= 04000;
    f->flags |= 2;
    *out = f;
    return 0;
}
long sock_pair(int type, struct file **a, struct file **b)
{
    int base = type & 0xf;
    struct file *fa = file_new(F_SOCK), *fb = file_new(F_SOCK);
    if (!fa || !fb) return -12;
    fa->sock = sock_alloc(base); fb->sock = sock_alloc(base);
    fa->sock->peer = fb->sock; fb->sock->peer = fa->sock;
    fa->sock->state = fb->sock->state = S_CONN;
    fa->flags = fb->flags = 2 | ((type & 04000) ? 04000 : 0);
    *a = fa; *b = fb;
    return 0;
}
long sock_bind(struct proc *p, struct file *f, const char *path)
{
    char lp[MAX_PATH];
    long rc = path_resolve(p, -100, path, lp, 0);
    if (rc) return rc;
    rc = mem_bind_socket(lp, f->sock);
    if (rc) return rc;
    f->sock->state = S_BOUND;
    snprintf(f->sock->path, sizeof(f->sock->path), "%s", lp);
    snprintf(f->path, sizeof(f->path), "%s", lp);
    return 0;
}
long sock_listen(struct file *f)
{
    if (f->sock->state != S_BOUND && f->sock->state != S_LISTEN) return -LX_EINVAL;
    f->sock->state = S_LISTEN;
    return 0;
}
long sock_accept(struct file *f, struct file **out)
{
    struct sock *s = f->sock;
    if (s->state != S_LISTEN) return -LX_EINVAL;
    if (!s->nbacklog) return (f->flags & 04000) ? -LX_EAGAIN : BLOCK;
    struct file *nf = file_new(F_SOCK);
    if (!nf) return -12;
    struct sock *c = s->backlog[0];
    memmove(s->backlog, s->backlog + 1, (size_t)(--s->nbacklog) * sizeof(*s->backlog));
    nf->sock = c;
    nf->flags = 2;
    snprintf(c->path, sizeof(c->path), "%s", s->path);
    *out = nf;
    changed();
    return 0;
}
long sock_connect(struct proc *p, struct file *f, const char *path)
{
    char lp[MAX_PATH];
    long rc = path_resolve(p, -100, path, lp, 1);
    if (rc) return rc;
    if (f->sock->state == S_CONN) return -LX_EISCONN;
    struct sock *l = mem_find_socket(lp);
    if (!l) return -LX_ECONNREFUSED;
    if (l->state != S_LISTEN) return -LX_ECONNREFUSED;
    struct sock *server = sock_alloc(f->sock->type);
    if (!server) return -12;
    struct sock **nb = realloc(l->backlog, (size_t)(l->nbacklog + 1) * sizeof(*nb));
    if (!nb) { free(server); return -12; }
    l->backlog = nb;
    l->backlog[l->nbacklog++] = server;
    server->peer = f->sock; f->sock->peer = server;
    server->state = f->sock->state = S_CONN;
    snprintf(f->sock->peerpath, sizeof(f->sock->peerpath), "%s", lp);
    changed();
    return 0;
}
long sock_sendmsg(struct proc *p, struct file *f, const void *data, size_t n, struct file **fds, int nfds)
{
    (void)p;
    struct sock *s = f->sock;
    if (s->state != S_CONN) return s->peer_gone ? -LX_EPIPE : -LX_ENOTCONN;
    if (s->shut_wr || !s->peer || s->peer_gone) return -LX_EPIPE;
    struct sock *d = s->peer;
    if (d->queued > (1u << 20) && n) return (f->flags & 04000) ? -LX_EAGAIN : BLOCK;
    struct msg *m = calloc(1, sizeof(*m));
    if (!m) return -12;
    if (n) {
        m->data = malloc(n);
        if (!m->data) { free(m); return -12; }
        memcpy(m->data, data, n);
    }
    m->len = n;
    if (nfds) {
        m->fds = calloc((size_t)nfds, sizeof(*m->fds));
        if (!m->fds) { msg_free(m); return -12; }
        for (int i = 0; i < nfds; ++i) m->fds[i] = file_get(fds[i]);
        m->nfds = nfds;
    }
    if (d->tail) d->tail->next = m; else d->head = m;
    d->tail = m;
    if (!d->unread_since) d->unread_since = now_us();
    d->queued += n;
    changed();
    return (long)n;
}
long sock_recvmsg(struct proc *p, struct file *f, void *data, size_t n, int peek, struct file ***fds, int *nfds)
{
    (void)p;
    struct sock *s = f->sock;
    *nfds = 0;
    *fds = NULL;
    if (!s->head) {
        if (s->peer_gone || s->shut_rd || s->state != S_CONN) return 0;
        return (f->flags & 04000) ? -LX_EAGAIN : BLOCK;
    }
    struct msg *m = s->head;
    size_t avail = m->len - m->off;
    size_t k = n < avail ? n : avail;
    memcpy(data, m->data + m->off, k);
    if (peek) return (long)k;
    if (m->nfds) {
        *fds = m->fds;
        *nfds = m->nfds;
        m->fds = NULL;
        m->nfds = 0;
    }
    if (s->type != 1) m->off = m->len; /* datagram: the rest is discarded */
    else m->off += k;
    s->queued -= k;
    if (m->off >= m->len) {
        s->head = m->next;
        if (!s->head) { s->tail = NULL; s->unread_since = 0; }
        msg_free(m);
    }
    changed();
    return (long)k;
}
long sock_shutdown(struct file *f, int how)
{
    struct sock *s = f->sock;
    if (how == 0 || how == 2) s->shut_rd = 1;
    if (how == 1 || how == 2) { s->shut_wr = 1; if (s->peer) s->peer->peer_gone = 1; }
    changed();
    return 0;
}
unsigned sock_poll(struct sock *s)
{
    unsigned r = 0;
    if (s->state == S_LISTEN) return s->nbacklog ? P_IN : 0;
    if (s->head) r |= P_IN;
    if (s->state == S_CONN && s->peer && !s->peer_gone && !s->shut_wr && s->peer->queued <= (1u << 20)) r |= P_OUT;
    if (s->peer_gone || s->shut_rd) r |= P_IN | P_HUP | P_RDHUP;
    if (s->state == S_NEW || s->state == S_BOUND) r |= P_OUT;
    return r;
}
const char *sock_name(struct sock *s, int peer)
{
    return peer ? s->peerpath : s->path;
}

/* ---- readiness -------------------------------------------------------------------- */
unsigned file_poll(struct file *f)
{
    switch (f->type) {
    case F_PIPE:
        if (!f->pipe_write) return (f->pipe->count ? P_IN : 0) | (!f->pipe->writers ? P_HUP : 0);
        return (f->pipe->count < f->pipe->cap ? P_OUT : 0) | (!f->pipe->readers ? P_ERR : 0);
    case F_SOCK: return sock_poll(f->sock);
    case F_EVENTFD: return (f->counter ? P_IN : 0) | P_OUT;
    case F_EPOLL: {
        uint32_t ev; uint64_t d;
        return epoll_collect(NULL, f->ep, &ev, &d, 1) > 0 ? P_IN : 0;
    }
    case F_CONSOLE: return P_OUT;
    case F_OSS: return oss_poll(f);
    case F_DISPLAY: return display_poll(f->disp);
    case F_INET: return net_poll(f);
    case F_NETLINK: return net_netlink_poll(f);
    default: return P_IN | P_OUT;
    }
}

/* ---- epoll ---------------------------------------------------------------------- */
struct watch {
    struct watch *next;
    int fd;
    struct file *f;
    uint32_t events;
    uint64_t data;
    int disabled;
    unsigned last;
};
struct epoll { struct watch *list; struct epoll *next; };
static struct epoll *epolls;

struct epoll *epoll_new(void)
{
    struct epoll *ep = calloc(1, sizeof(*ep));
    if (ep) { ep->next = epolls; epolls = ep; }
    return ep;
}
void epoll_release(struct epoll *ep)
{
    if (!ep) return;
    struct epoll **link = &epolls;
    while (*link && *link != ep) link = &(*link)->next;
    if (*link) *link = ep->next;
    while (ep->list) { struct watch *w = ep->list; ep->list = w->next; free(w); }
    free(ep);
}
long epoll_ctl_(struct epoll *ep, int op, int fd, struct file *f, uint32_t events, uint64_t data)
{
    struct watch **l = &ep->list;
    while (*l && !((*l)->fd == fd && (*l)->f == f)) l = &(*l)->next;
    if (op == 1) {
        if (*l) return -17;
        struct watch *w = calloc(1, sizeof(*w));
        if (!w) return -12;
        w->fd = fd; w->f = f; w->events = events; w->data = data;
        w->next = ep->list;
        ep->list = w;
        changed();
        return 0;
    }
    if (!*l) return -LX_ENOENT;
    if (op == 2) { struct watch *w = *l; *l = w->next; free(w); return 0; }
    if (op == 3) { (*l)->events = events; (*l)->data = data; (*l)->disabled = 0; (*l)->last = 0; changed(); return 0; }
    return -LX_EINVAL;
}
/* p == NULL: readiness probe only, no state change */
long epoll_collect(struct proc *p, struct epoll *ep, uint32_t *events, uint64_t *datas, int max)
{
    int n = 0;
    struct watch *last = NULL;
    for (struct watch *w = ep->list; w && n < max; w = w->next) {
        if (w->disabled) continue;
        unsigned r = file_poll(w->f) & (w->events | P_ERR | P_HUP);
        if (!r) { w->last = 0; continue; }
        if (p) {
            w->last = r;
            if (w->events & 0x40000000u) w->disabled = 1;
        }
        events[n] = r;
        datas[n] = w->data;
        ++n;
        last = w;
    }
    /* Linux moves reported watches behind the others. Without that, a caller
     * that takes max events at a time (the Wine server takes 128) is served
     * the same ready watches forever and never sees the ones further down. */
    if (p && n == max && last && last->next) {
        struct watch *head = ep->list, *tail = last->next;
        while (tail->next) tail = tail->next;
        ep->list = last->next;
        last->next = NULL;
        tail->next = head;
    }
    return n;
}
/* For reports: how long the oldest unread message of a local socket has waited, in
 * microseconds, with the bytes queued and what a poll of the file says now.
 * Zero when nothing waits. Data that stays unread for seconds under a reader's
 * watch is a wake that did not reach the reader. */
uint64_t sock_unread_age(struct file *f, size_t *queued, unsigned *poll_now)
{
    struct sock *s = f->sock;
    if (!s || !s->head || !s->unread_since) return 0;
    *queued = s->queued; *poll_now = file_poll(f);
    return now_us() - s->unread_since;
}
/* For reports: every epoll watch on f, as " ep<epoll>:fd<fd>/ev<events>[/off]". */
void epoll_watch_text(struct file *f, char *out, size_t size)
{
    size_t n = 0;
    out[0] = 0;
    int e = 0;
    for (struct epoll *ep = epolls; ep; ep = ep->next, ++e)
        for (struct watch *w = ep->list; w; w = w->next)
            if (w->f == f && n + 40 < size)
                n += (size_t)snprintf(out + n, size - n, " ep%d:fd%d/ev%x%s", e, w->fd, w->events, w->disabled ? "/off" : "");
}
/* Watches belong to the open file description, surviving dup/fork and the
 * original descriptor's close. Drop them before its final reference is freed;
 * otherwise allocator/descriptor reuse can resurrect an old watch. */
void epoll_forget_file(struct file *f)
{
    for (struct epoll *ep = epolls; ep; ep = ep->next) {
        struct watch **link = &ep->list;
        while (*link) {
            struct watch *w = *link;
            if (w->f == f) { *link = w->next; free(w); }
            else link = &w->next;
        }
    }
}

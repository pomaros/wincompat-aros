/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * Linux address-space semantics over restricted-domain reservations.
 * A private mapping is one kernel reservation; a shared mapping of a memory
 * file is one reservation per 64 KiB chunk, each attached to that chunk's
 * shared object, so the same bytes appear in every process that maps it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <proto/exec.h>
#include <proto/fd.h>
#include "host.h"

#define LOW_BASE 0x10000ULL
#define LOW_END 0x200000000ULL
#define DYN_BASE 0x200000000ULL
#define DYN_END 0x400000000ULL
#define HIGH_BASE 0x500000000ULL
#define HIGH_END 0x2000000000ULL
#define WIDE_BASE 0x10000000000ULL
#define WIDE_END 0x400000000000ULL

#define ST_COMMITTED 0x80
#define ST_LAZY 0x40 /* uncommitted, demand commit with the low bits */
/* An unmapped piece of an anonymous region. The kernel reservation cannot be
 * cut, and rebuilding it around the piece means holding every thread of the
 * process and copying each page that stays; so the reservation stays whole,
 * the piece gives its pages back, and nothing sees it as mapped any more. A
 * later anonymous mapping there takes the pages over in place. */
#define ST_HOLE 0x20
/* A committed page mapped writable and executable that the CPU has fetched
 * from: the kernel holds it in its JIT class. Until then such a page is
 * plain writable memory (see kprot). */
#define ST_EXEC 0x10
#define FAULT_AROUND 8
uint64_t mm_stat[MS_COUNT];
static long munmap_rebuild(struct mm *mm, uint64_t addr, uint64_t len);
#define STATE_CHUNK 512ULL /* pages per lazily allocated state block */

#define EFAULT_ 14
#define ENOMEM_ 12
#define EINVAL_ 22
#define EEXIST_ 17

/* Per-page state is kept in blocks of STATE_CHUNK pages, allocated on first
 * commit, so huge PROT_NONE reservations cost almost nothing. */
struct state_blocks { size_t n; unsigned char **block; };
static struct state_blocks *blocks_of(const struct region *r) { return (struct state_blocks *)r->state; }

static unsigned char page_state(const struct region *r, uint64_t page)
{
    struct state_blocks *b = blocks_of(r);
    size_t i = page / STATE_CHUNK;
    if (!b || i >= b->n || !b->block[i]) return 0;
    return b->block[i][page % STATE_CHUNK];
}
static int set_state(struct region *r, uint64_t page, unsigned char v)
{
    struct state_blocks *b = blocks_of(r);
    size_t i = page / STATE_CHUNK;
    if (!b) {
        size_t n = (r->len / PAGE + STATE_CHUNK - 1) / STATE_CHUNK;
        b = calloc(1, sizeof(*b));
        if (!b) return 0;
        b->block = calloc(n ? n : 1, sizeof(*b->block));
        if (!b->block) { free(b); return 0; }
        b->n = n;
        r->state = (unsigned char *)b;
    }
    if (!b->block[i]) {
        if (!v) return 1;
        b->block[i] = calloc(STATE_CHUNK, 1);
        if (!b->block[i]) return 0;
    }
    b->block[i][page % STATE_CHUNK] = v;
    return 1;
}
static void free_state(struct region *r)
{
    struct state_blocks *b = blocks_of(r);
    if (!b) return;
    for (size_t i = 0; i < b->n; ++i) free(b->block[i]);
    free(b->block);
    free(b);
    r->state = NULL;
}

static int window_of(uint64_t a, uint64_t len, uint64_t *lo, uint64_t *hi)
{
    if (a < host_refused_hi && host_refused_lo < a + len) return 0;
    static const uint64_t w[4][2] = {{LOW_BASE, LOW_END}, {DYN_BASE, DYN_END}, {HIGH_BASE, HIGH_END}, {WIDE_BASE, WIDE_END}};
    for (int i = 0; i < 4; ++i)
        if (a >= w[i][0] && a < w[i][1] && len <= w[i][1] - a) {
            if (lo) *lo = w[i][0];
            if (hi) *hi = w[i][1];
            return 1;
        }
    return 0;
}

/* Kernel protection for a Linux PROT_* combination. Writable and executable
 * memory starts writable only. Most of it is never executed by the CPU: a
 * translator (Box64, FEX) hands the program's own writable code pages to its
 * generated code as data, and under a per-thread write/execute switch that
 * code could not store into a page of its own class. mm_exec_grant raises a
 * page to the kernel's JIT class when the CPU first fetches from it. */
static unsigned kprot(int prot)
{
    int r = prot & 1, w = prot & 2, x = prot & 4;
    if (!r && !w && !x) return 0;
    if (x && w) return 3;
    if (x) return 5;
    if (w) return 3;
    return 1;
}

int mm_init(struct mm *mm, uint64_t domain)
{
    memset(mm, 0, sizeof(*mm));
    mm->domain = domain;
    mm->next_dynamic = DYN_END;
    mm->hit = NULL;
    return 1;
}

static void region_unlink(struct mm *mm, struct region *r)
{
    if (mm->hit == r) mm->hit = NULL;
    for (struct region **l = &mm->regions; *l; l = &(*l)->next)
        if (*l == r) { *l = r->next; return; }
}
static void region_insert(struct mm *mm, struct region *r)
{
    struct region **l = &mm->regions;
    while (*l && (*l)->start < r->start) l = &(*l)->next;
    r->next = *l;
    *l = r;
}

static void release_region(struct mm *mm, struct region *r)
{
    if (r->mf) {
        api->release_memory(mm->domain, r->start);
        memfile_put(r->mf);
    } else {
        for (int tries = 0; tries < 1000 && !api->release_memory(mm->domain, r->start); ++tries) ;
    }
    free_state(r);
}

void mm_destroy(struct mm *mm)
{
    while (mm->regions) {
        struct region *r = mm->regions;
        mm->regions = r->next;
        mm->hit = NULL;
        release_region(mm, r);
        free(r);
    }
}

/* A controller copy does not take the guest's demand-page fault. Materialize
 * accessible lazy pages on a failed copy, then let the kernel recheck access. */
static void copy_fault_pages(struct mm *mm, uint64_t addr, size_t n, int write)
{
    if (!n || n > UINT64_MAX - addr) return;
    uint64_t last = (addr + n - 1) & ~(PAGE - 1);
    for (uint64_t a = addr & ~(PAGE - 1);; a += PAGE) {
        mm_fault(mm, a, write);
        if (a == last) break;
    }
}

int mm_read(struct mm *mm, uint64_t addr, void *buf, size_t n)
{
    unsigned char *p = buf;
    while (n) {
        size_t k = n > 65536 ? 65536 : n;
        if (!api->read_domain(mm->domain, addr, p, k)) {
            copy_fault_pages(mm, addr, k, 0);
            if (!api->read_domain(mm->domain, addr, p, k)) return 0;
        }
        addr += k; p += k; n -= k;
    }
    return 1;
}
int mm_write(struct mm *mm, uint64_t addr, const void *buf, size_t n)
{
    const unsigned char *p = buf;
    while (n) {
        size_t k = n > 65536 ? 65536 : n;
        if (!api->write_domain(mm->domain, addr, p, k)) {
            copy_fault_pages(mm, addr, k, 1);
            if (!api->write_domain(mm->domain, addr, p, k)) return 0;
        }
        addr += k; p += k; n -= k;
    }
    return 1;
}
int mm_string(struct mm *mm, uint64_t addr, char *buf, size_t cap)
{
    size_t got = 0;
    while (got < cap) {
        size_t k = PAGE - ((addr + got) & (PAGE - 1));
        if (k > cap - got) k = cap - got;
        if (!mm_read(mm, addr + got, buf + got, k)) {
            /* the string may end before an unreadable page: read bytewise */
            size_t i;
            for (i = 0; i < k; ++i)
                if (!mm_read(mm, addr + got + i, buf + got + i, 1)) return 0;
                else if (!buf[got + i]) return 1;
            return 0;
        }
        for (size_t i = 0; i < k; ++i) if (!buf[got + i]) return 1;
        got += k;
    }
    return 0;
}

size_t mm_region_count(struct mm *mm)
{
    size_t n = 0;
    for (struct region *r = mm->regions; r; r = r->next) ++n;
    return n;
}
static struct region *find(struct mm *mm, uint64_t a)
{
    struct region *r = mm->hit;
    if (r && a >= r->start && a - r->start < r->len) return r;
    /* the list is sorted by address */
    for (r = mm->regions; r && r->start <= a; r = r->next)
        if (a - r->start < r->len) return mm->hit = r;
    return NULL;
}
int mm_is_mapped(struct mm *mm, uint64_t addr, uint64_t len)
{
    for (uint64_t a = addr & ~(PAGE - 1); a < addr + len; a += PAGE) {
        struct region *r = find(mm, a);
        if (!r || page_state(r, (a - r->start) / PAGE) == ST_HOLE) return 0;
    }
    return 1;
}
static int overlaps_any(struct mm *mm, uint64_t a, uint64_t len)
{
    for (struct region *r = mm->regions; r; r = r->next)
        if (a < r->start + r->len && r->start < a + len) return 1;
    return 0;
}
/* 1 when [a, a + len) holds a mapped page; holes do not count. */
static int overlaps(struct mm *mm, uint64_t a, uint64_t len)
{
    for (struct region *r = mm->regions; r && r->start < a + len; r = r->next) {
        if (a >= r->start + r->len) continue;
        uint64_t lo = a > r->start ? a : r->start, hi = a + len < r->start + r->len ? a + len : r->start + r->len;
        if (!blocks_of(r)) return 1;
        for (uint64_t pg = (lo - r->start) / PAGE; pg < (hi - r->start) / PAGE; ++pg)
            if (page_state(r, pg) != ST_HOLE) return 1;
    }
    return 0;
}

/* Commit one private page with the final Linux protection. */
static int commit_page(struct mm *mm, struct region *r, uint64_t a, int prot)
{
    unsigned k = kprot(prot);
    unsigned first = k == 5 ? 1 : k;
    if (!api->commit_memory(mm->domain, a, first)) return 0;
    if (k != first && !api->protect_memory(mm->domain, a, k)) return 0;
    return set_state(r, (a - r->start) / PAGE, ST_COMMITTED | (prot & 7));
}

/* Allocate a free range: top-down in the dynamic window, then the high window. */
static int window_refused[3], window_ok[3];
static uint64_t pick(struct mm *mm, uint64_t len, uint64_t align)
{
    static const uint64_t w[3][2] = {{WIDE_BASE, WIDE_END - 0x100000000ULL}, {HIGH_BASE, HIGH_END}, {DYN_BASE, DYN_END}};
    for (int i = 0; i < 3; ++i) {
        if (window_refused[i]) continue;
        /* The list is sorted: visit each gap once and retain the highest
         * suitable address. Restarting a full scan at every occupied range
         * made a sequence of small mmap calls cubic in the region count. */
        uint64_t bottom = w[i][0], candidate = 0;
        if (len > w[i][1] - bottom) continue;
        for (struct region *r = mm->regions; ; r = r->next) {
            uint64_t top = r && r->start < w[i][1] ? r->start : w[i][1];
            if (top >= bottom && top - bottom >= len) {
                uint64_t at = (top - len) & ~(align - 1);
                if (at >= bottom) candidate = at;
            }
            if (!r || r->start >= w[i][1]) break;
            if (r->start + r->len > bottom) bottom = r->start + r->len;
            if (bottom >= w[i][1]) break;
        }
        if (!candidate) continue;
        /* Probe each window once: the kernel admits it for every domain. */
        if (window_ok[i]) return candidate;
        if (api->reserve_memory(mm->domain, candidate, len)) {
            api->release_memory(mm->domain, candidate); window_ok[i] = 1; return candidate;
        }
        LOG("[LX] window %d refused at %llx\n", i, (unsigned long long)candidate);
        window_refused[i] = 1;
    }
    return 0;
}

/* A shared mapping is one reservation per piece of a 64 KiB chunk of the
 * file, attached at the piece's page offset inside that chunk's object. */
static unsigned shared_kprot(int prot, int private_file)
{
    if (private_file) return kprot((prot & ~2) | ((prot & 2) ? 1 : 0));
    return (prot & 2) ? 3 : (prot & 1) ? 1 : 0;
}

static long map_shared(struct mm *mm, uint64_t a, uint64_t len, int prot,
                       struct memfile *mf, uint64_t offset, int private_file,
                       const struct region *source)
{
    if (!mf->dma_object && mf->nchunks * CHUNK < offset + len) {
        uint64_t keep = mf->size;
        if (!memfile_resize(mf, offset + len)) return -ENOMEM_;
        mf->size = keep;
    }
    unsigned k = shared_kprot(prot, private_file);
    /* The caller has cleared this interval. Its pieces arrive in address
     * order: find the insertion point once instead of walking all earlier
     * regions again for every private page. */
    struct region **insert = &mm->regions;
    while (*insert && (*insert)->start < a) insert = &(*insert)->next;
    uint64_t done = 0;
    while (done < len) {
        uint64_t pos = offset + done, in = pos % CHUNK, n = CHUNK - in;
        uint64_t object = mf->dma_object ? mf->dma_object : mf->obj[pos / CHUNK];
        uint64_t first = (mf->dma_object ? pos : in) / PAGE;
        if (n > len - done) n = len - done;
        /* Independent page reservations let a private write detach just its
         * page without replacing untouched pages or their live file backing. */
        if (private_file && n > PAGE) n = PAGE;
        uint64_t va = a + done;
        struct region *r = calloc(1, sizeof(*r));
        if (!r) { if (done) mm_munmap(mm, a, done); return -ENOMEM_; }
        int reserved = api->reserve_memory(mm->domain, va, n);
        if (!reserved ||
            !api->attach_shared_at(mm->domain, va, object, first)) {
            LOG("[LX] shared attach failed at %llx offset %llx\n", (unsigned long long)va, (unsigned long long)pos);
            if (reserved) api->release_memory(mm->domain, va);
            free(r);
            if (done) mm_munmap(mm, a, done);
            return -ENOMEM_;
        }
        r->start = va; r->len = n; r->mf = mf; r->mf_off = pos; r->shared_prot = prot;
        r->private_file = private_file;
        if (k || private_file || mf->dma_object || (source && source->state)) {
            for (uint64_t pg = 0; pg < n; pg += PAGE) {
                unsigned char state = source ? page_state(source, (va + pg - source->start) / PAGE) : 0;
                unsigned access = state ? shared_kprot(state & 7, private_file) : k;
                if ((!state || set_state(r, pg / PAGE, state)) &&
                    api->commit_shared(mm->domain, va + pg, access)) continue;
                api->release_memory(mm->domain, va);
                free_state(r);
                free(r);
                if (done) mm_munmap(mm, a, done);
                return -ENOMEM_;
            }
        }
        ++mf->refs;
        r->next = *insert;
        *insert = r;
        insert = &r->next;
        done += n;
    }
    return (long)a;
}

/* Unmap [addr, end) by giving its pages back inside reservations that stay.
 * Returns 0, having changed nothing, when a region cut by the range is not
 * plain anonymous memory. */
static int punch_holes(struct mm *mm, uint64_t addr, uint64_t end)
{
    for (struct region *r = mm->regions; r && r->start < end; r = r->next) {
        if (addr >= r->start + r->len) continue;
        int whole = addr <= r->start && end >= r->start + r->len;
        if (!whole && (!r->lazy || r->mf || r->private_file)) return 0;
    }
    for (struct region *r = mm->regions, *next; r && r->start < end; r = next) {
        next = r->next;
        if (addr >= r->start + r->len) continue;
        if (addr <= r->start && end >= r->start + r->len) {
            region_unlink(mm, r);
            release_region(mm, r);
            free(r);
            continue;
        }
        uint64_t lo = addr > r->start ? addr : r->start, hi = end < r->start + r->len ? end : r->start + r->len;
        for (uint64_t pg = (lo - r->start) / PAGE; pg < (hi - r->start) / PAGE; ++pg) {
            unsigned char s = page_state(r, pg);
            if ((s & ST_COMMITTED) && !api->decommit_memory(mm->domain, r->start + pg * PAGE))
                LOG("[LX] decommit failed at %llx\n", (unsigned long long)(r->start + pg * PAGE));
            if (s & ST_COMMITTED) ++mm_stat[MS_DECOMMITTED];
            if (s != ST_HOLE) set_state(r, pg, ST_HOLE);
        }
        ++mm_stat[MS_HOLES];
    }
    return 1;
}

/* MAP_FIXED of fresh anonymous memory over part of one anonymous region:
 * Wine commits, resets and re-protects pieces of its reserved areas this
 * way. The kernel reservation stays as it is; the pages go back to
 * untouched with the new protection. Replacing the reservation instead means
 * holding every thread of the process and copying each page that stays.
 * Returns 0 when the range is not of that kind. */
static int remap_in_place(struct mm *mm, uint64_t a, uint64_t len, int prot)
{
    struct region *r = find(mm, a);
    if (!r || !r->lazy || r->mf || r->private_file || a + len > r->start + r->len) return 0;
    if (a == r->start && len == r->len) return 0; /* the whole region: plain replacement holds nobody */
    unsigned char fresh = (prot & 7) == r->lazy_prot ? 0 : ST_LAZY | (prot & 7);
    for (uint64_t pg = (a - r->start) / PAGE, end = pg + len / PAGE; pg < end; ++pg) {
        unsigned char s = page_state(r, pg);
        if ((s & ST_COMMITTED) && !api->decommit_memory(mm->domain, r->start + pg * PAGE)) {
            LOG("[LX] decommit failed at %llx\n", (unsigned long long)(r->start + pg * PAGE));
            return 0;
        }
        if (s & ST_COMMITTED) ++mm_stat[MS_DECOMMITTED];
        if (s != fresh && !set_state(r, pg, fresh)) return 0;
    }
    ++mm_stat[MS_IN_PLACE]; mm_stat[MS_IN_PLACE_PAGES] += len / PAGE;
    return 1;
}

long mm_mmap(struct mm *mm, uint64_t addr, uint64_t len, int prot, int flags, struct memfile *shared, uint64_t offset)
{
    const int FIXED = 0x10, NOREPLACE = 0x100000;
    if (!len || len > UINT64_MAX - (PAGE - 1)) return -EINVAL_;
    len = (len + PAGE - 1) & ~(PAGE - 1);
    if (shared && offset > UINT64_MAX - len) return -EINVAL_;
    if (shared && shared->dma_object) {
        /* Linux MAP_SHARED_VALIDATE has type 3, as opposed to MAP_PRIVATE=2. */
        if (((flags & 0xf) != 1 && (flags & 0xf) != 3) ||
            (offset & (PAGE - 1)) || offset >= shared->size ||
            len > shared->size - offset)
            return -EINVAL_;
        if ((prot & 4) || ((prot & 2) && !shared->dma_writable)) return -13;
    }
    uint64_t align = PAGE;
    uint64_t a;
    if (flags & (FIXED | NOREPLACE)) {
        a = addr;
        if (a & (align - 1)) return -EINVAL_;
        /* the kernel's own range is taken, as if mapped; beyond the windows is beyond the address space */
        if (a < host_refused_hi && host_refused_lo < a + len) return (flags & NOREPLACE) ? -EEXIST_ : -ENOMEM_;
        if (!window_of(a, len, NULL, NULL)) return -ENOMEM_;
        uint64_t t0 = now_us();
        if ((flags & NOREPLACE) && overlaps(mm, a, len)) return -EEXIST_;
        if (!shared && !(flags & 0x8000) && remap_in_place(mm, a, len, prot)) {
            mm_stat[MS_REPLACE_US] += now_us() - t0;
            return (long)a;
        }
        /* a real reservation is needed here: holes go with what covers them */
        if (overlaps_any(mm, a, len)) {
            long rc = munmap_rebuild(mm, a, len);
            if (rc) return rc;
        }
        mm_stat[MS_REPLACE_US] += now_us() - t0;
    } else {
        a = 0;
        if (addr && !(addr & (align - 1)) && window_of(addr, len, NULL, NULL) && !overlaps_any(mm, addr, len)) a = addr;
        uint64_t t0 = now_us();
        if (!a) a = pick(mm, len, align);
        mm_stat[MS_PICK_US] += now_us() - t0;
        if (!a) return -ENOMEM_;
    }
    if (shared) return map_shared(mm, a, len, prot, shared, offset,
                                 !shared->dma_object && !!(flags & 2), NULL);
    uint64_t t_reserve = now_us();
    int reserved = api->reserve_memory(mm->domain, a, len);
    mm_stat[MS_RESERVE_US] += now_us() - t_reserve;
    if (!reserved) {
        if (!(reserve_failures++ % 256))
            LOG("[LX] reservation %llu refused at %llx+%llx flags %x\n", (unsigned long long)reserve_failures,
                (unsigned long long)a, (unsigned long long)len, flags);
        return (flags & NOREPLACE) ? -EEXIST_ : -ENOMEM_;
    }
    struct region *r = calloc(1, sizeof(*r));
    if (!r) { api->release_memory(mm->domain, a); return -ENOMEM_; }
    r->start = a; r->len = len;
    region_insert(mm, r);
    /* Anonymous reservations are zero-filled on first access, including small
     * thread stacks and heaps. Committing every sub-64-MiB mapping eagerly
     * consumes the page arena with pages the process never touches. Explicit
     * MAP_POPULATE retains the eager path. */
    if (!(flags & 0x8000)) { r->lazy = 1; r->lazy_prot = prot & 7; return (long)a; }
    if (prot & 7) {
        /* commit everything first, then one protection change for the range */
        unsigned k = kprot(prot), first = k == 5 ? 1 : k;
        if (k != first) {
            for (uint64_t p = 0; p < len; p += PAGE)
                if (!api->commit_memory(mm->domain, a + p, first) || !set_state(r, p / PAGE, ST_COMMITTED | (prot & 7))) {
                    LOG("[LX] commit failed at %llx (len %llx)\n", (unsigned long long)(a + p), (unsigned long long)len);
                    mm_munmap(mm, a, len);
                    return -ENOMEM_;
                }
            if (api->protect_range(mm->domain, a, len / PAGE, k) != len / PAGE) { mm_munmap(mm, a, len); return -ENOMEM_; }
            return (long)a;
        }
        for (uint64_t p = 0; p < len; p += PAGE)
            if (!commit_page(mm, r, a + p, prot)) {
                LOG("[LX] commit failed at %llx (len %llx)\n", (unsigned long long)(a + p), (unsigned long long)len);
                mm_munmap(mm, a, len);
                return -ENOMEM_;
            }
    }
    return (long)a;
}

/* Slice private reservation metadata; retained physical pages never move.
 * Prepare all controller-side state before touching the removed interval. */
static long split_private(struct mm *mm, struct region *r, uint64_t ua, uint64_t ub)
{
    uint64_t end=r->start+r->len;
    uint64_t lo=ua>r->start ? ua : r->start, hi=ub<end ? ub : end;
    struct region *parts[2]={NULL,NULL};
    uint64_t bounds[2][2]={{r->start,lo},{hi,end}};
    for (unsigned i=0;i<2;++i) {
        if (bounds[i][0]==bounds[i][1]) continue;
        parts[i]=calloc(1,sizeof(*parts[i]));
        if (!parts[i]) goto failed;
        parts[i]->start=bounds[i][0];parts[i]->len=bounds[i][1]-bounds[i][0];
        parts[i]->lazy=r->lazy;parts[i]->lazy_prot=r->lazy_prot;
    }
    struct state_blocks *b=blocks_of(r);
    for (size_t bi=0;b && bi<b->n;++bi) {
        if (!b->block[bi]) continue;
        for (uint64_t i=0;i<STATE_CHUNK;++i) {
            unsigned char state=b->block[bi][i];
            uint64_t a=r->start+(bi*STATE_CHUNK+i)*PAGE;
            if (!state || a>=end || (a>=lo && a<hi)) continue;
            struct region *part=parts[a<lo ? 0 : 1];
            if (!set_state(part,(a-part->start)/PAGE,state)) goto failed;
        }
    }
    for (uint64_t a=lo;a<hi;a+=PAGE) {
        uint64_t pg=(a-r->start)/PAGE;
        if (!(page_state(r,pg)&ST_COMMITTED)) continue;
        if (!api->decommit_memory(mm->domain,a)) goto failed;
        /* This page already has a state block, so recording its removal
         * cannot allocate. On later refusal the original neighbours remain
         * intact and successfully decommitted pages are explicit holes. */
        set_state(r,pg,ST_HOLE);++mm_stat[MS_DECOMMITTED];
    }
    if (!api->cut_memory(mm->domain,lo,hi-lo)) goto failed;
    region_unlink(mm,r);free_state(r);free(r);
    for (unsigned i=0;i<2;++i) if (parts[i]) region_insert(mm,parts[i]);
    return 0;
failed:
    for (unsigned i=0;i<2;++i) if (parts[i]) {free_state(parts[i]);free(parts[i]);}
    return -ENOMEM_;
}

static long munmap_held(struct mm *mm, uint64_t addr, uint64_t len)
{
    if (addr & (PAGE - 1)) return -EINVAL_;
    len = (len + PAGE - 1) & ~(PAGE - 1);
    uint64_t ua = addr, ub = addr + len;
    for (;;) {
        struct region *hit = NULL;
        for (struct region *r = mm->regions; r; r = r->next)
            if (ua < r->start + r->len && r->start < ub) { hit = r; break; }
        if (!hit) break;
        uint64_t s = hit->start, e = hit->start + hit->len;
        if (ua <= s && ub >= e) {
            region_unlink(mm, hit);
            release_region(mm, hit);
            free(hit);
            continue;
        }
        if (hit->mf) {
            /* re-attach the kept parts of the piece */
            struct memfile *mf = hit->mf;
            uint64_t off = hit->mf_off;
            int prot = hit->shared_prot;
            if (!api->release_memory(mm->domain, hit->start)) return -ENOMEM_;
            region_unlink(mm, hit);
            long left = ua > s ? map_shared(mm, s, ua - s, prot, mf, off, 0, hit) : 0;
            long right = left >= 0 && ub < e ?
                map_shared(mm, ub, e - ub, prot, mf, off + (ub - s), 0, hit) : 0;
            if (left < 0 || right < 0) {
                if (left > 0) mm_munmap(mm, s, ua - s);
                if (map_shared(mm, s, e - s, prot, mf, off, 0, hit) < 0)
                    LOG("[LX] could not restore shared reservation at %llx\n", (unsigned long long)s);
            }
            free_state(hit);
            free(hit);
            memfile_put(mf);
            if (left < 0 || right < 0) return left < 0 ? left : right;
            continue;
        }
        long rc = split_private(mm, hit, ua, ub);
        if (rc) return rc;
    }
    return 0;
}

/* A partial shared unmap rebuilds the enclosing kernel reservation. Hold
 * its address-space peers before saving any pages: retained pages must neither
 * disappear under a running thread nor lose writes made during the copy.
 * The service loop owns the thread list; new payloads cannot pass their initial
 * service handshake while this call is executing. Preserve prior suspend counts.
 */
static long hold_peers(struct mm *mm, uint64_t **held_out, size_t *count_out)
{
    *held_out = NULL; *count_out = 0;
    size_t capacity = 0, count = 0;
    for (struct thread *t = all_threads; t; t = t->all_next)
        if (t->p->mm == mm && t->channel && !t->finished) ++capacity;
    uint64_t *held = calloc(capacity ? capacity : 1, sizeof(*held));
    if (!held) return -ENOMEM_;
    long rc = 0;
    for (struct thread *t = all_threads; t; t = t->all_next) {
        if (t->p->mm != mm || !t->channel || t->finished) continue;
        if (api->suspend_thread(mm->domain, t->channel) < 0) {
            /* A thread may finish between the list inspection and the API. */
            if (!(api->thread_state(mm->domain, t->channel) & AROS_RESTRICTED_THREAD_ACTIVE)) continue;
            rc = -11; /* EAGAIN: no mapping has been changed. */
            break;
        }
        held[count++] = t->channel;
    }
    /* Suspend requests a remote scheduling IPI; PARKED is its acknowledgement. */
    uint64_t deadline = now_us() + 1000000;
    unsigned spins = 0;
    for (size_t i = 0; !rc && i < count; ++i) {
        for (;;) {
            unsigned state = api->thread_state(mm->domain, held[i]);
            if (!(state & AROS_RESTRICTED_THREAD_ACTIVE) ||
                (state & AROS_RESTRICTED_THREAD_PARKED)) break;
            if (now_us() >= deadline) { rc = -11; break; }
            /* A thread running on another CPU parks within microseconds. */
            if (++spins < 64) continue;
            /* The thread parks as soon as its CPU takes the interrupt, or as
             * soon as it runs again on this one: give the CPU away, do not
             * sleep a timer tick. */
            yield_cpu();
        }
    }
    if (rc) {
        while (count) api->resume_thread(mm->domain, held[--count]);
        free(held);
    } else { *held_out = held; *count_out = count; }
    return rc;
}

static void release_peers(struct mm *mm, uint64_t *held, size_t count)
{
    while (count) api->resume_thread(mm->domain, held[--count]);
    free(held);
}

long mm_munmap(struct mm *mm, uint64_t addr, uint64_t len)
{
    if ((addr & (PAGE - 1)) || len > UINT64_MAX - (PAGE - 1)) return -EINVAL_;
    len = (len + PAGE - 1) & ~(PAGE - 1);
    if (addr > UINT64_MAX - len) return -EINVAL_;
    uint64_t end = addr + len;
    int partial = 0;
    for (struct region *r = mm->regions; r; r = r->next)
        if (addr < r->start + r->len && r->start < end &&
            (addr > r->start || end < r->start + r->len)) { partial = 1; break; }
    if (!partial) return munmap_held(mm, addr, len);
    if (punch_holes(mm, addr, end)) return 0;
    return munmap_rebuild(mm, addr, len);
}

/* Unmap for good, rebuilding the kernel reservations around the range. */
static long munmap_rebuild(struct mm *mm, uint64_t addr, uint64_t len)
{
    uint64_t end = addr + len;
    int partial = 0, shared_partial = 0;
    for (struct region *r = mm->regions; r; r = r->next)
        if (addr < r->start + r->len && r->start < end &&
            (addr > r->start || end < r->start + r->len)) {
            partial = 1;
            if (r->mf) shared_partial = 1;
        }
    if (!partial) return munmap_held(mm, addr, len);
    uint64_t *held = NULL; size_t count = 0;
    uint64_t started = now_us();
    /* Shared pieces still detach/re-attach their kept portions. Private
     * slicing leaves retained PTEs live, so no peer suspension is needed. */
    long rc = shared_partial ? hold_peers(mm, &held, &count) : 0;
    if (rc) return rc;
    rc = munmap_held(mm, addr, len);
    if (shared_partial) release_peers(mm, held, count);
    ++mm_stat[MS_PARTIAL]; mm_stat[MS_HELD] += count; mm_stat[MS_PARTIAL_US] += now_us() - started;
    return rc;
}

long mm_mprotect(struct mm *mm, uint64_t addr, uint64_t len, int prot)
{
    if ((addr & (PAGE - 1)) || len > UINT64_MAX - (PAGE - 1)) return -EINVAL_;
    len = (len + PAGE - 1) & ~(PAGE - 1);
    if (addr > UINT64_MAX - len) return -EINVAL_;
    uint64_t end = addr + len;
    /* the whole range must be mapped */
    for (uint64_t a = addr; a < end;) {
        struct region *r = find(mm, a);
        if (!r) return -ENOMEM_;
        if (r->mf && r->mf->dma_object &&
            ((prot & 4) || ((prot & 2) && !r->mf->dma_writable))) return -13;
        a = r->start + r->len;
    }
    if (len && host_denies_protection(prot)) return -13; /* EACCES, including untouched pages */
    unsigned k = kprot(prot);
    for (uint64_t a = addr; a < end;) {
        struct region *r = find(mm, a);
        uint64_t hi = r->start + r->len < end ? r->start + r->len : end;
        if (r->mf) {
            if (r->private_file) {
                unsigned sk = kprot((prot & ~2) | ((prot & 2) ? 1 : 0));
                /* Private file regions contain exactly one page. */
                if (!api->protect_memory(mm->domain, a, sk)) return -ENOMEM_;
                r->shared_prot = prot;
                a = hi;
                continue;
            }
            unsigned sk = (prot & 2) ? 3 : (prot & 1) ? 1 : 0;
            for (; a < hi; a += PAGE) {
                uint64_t pg = (a - r->start) / PAGE;
                unsigned char previous = page_state(r, pg);
                if (!set_state(r, pg, ST_COMMITTED | (prot & 7))) return -ENOMEM_;
                if (!api->protect_memory(mm->domain, a, sk)) {
                    set_state(r, pg, previous);
                    return -ENOMEM_;
                }
            }
            continue;
        }
        if (r->lazy && a == r->start && hi == r->start + r->len) {
            /* whole lazy region: new default for untouched pages */
            r->lazy_prot = prot & 7;
        }
        while (a < hi) {
            uint64_t pg = (a - r->start) / PAGE;
            struct state_blocks *b = blocks_of(r);
            size_t bi = pg / STATE_CHUNK;
            int empty_block = !b || bi >= b->n || !b->block[bi];
            uint64_t block_end = r->start + (bi + 1) * STATE_CHUNK * PAGE;
            if (block_end > hi) block_end = hi;
            if (empty_block && (r->lazy ? (r->lazy_prot == (prot & 7)) : !(prot & 7))) { a = block_end; continue; }
            unsigned char st = page_state(r, pg);
            if (st == ST_HOLE) return -ENOMEM_;
            if (r->lazy && !(st & ST_COMMITTED)) {
                if ((st ? (st & 7) : r->lazy_prot) != (prot & 7)) set_state(r, pg, ST_LAZY | (prot & 7));
                a += PAGE;
                continue;
            }
            if (!st) {
                if ((prot & 7) && !commit_page(mm, r, a, prot)) {
                    LOG("[LX] mprotect commit failed %llx prot %d\n", (unsigned long long)a, prot);
                    return -ENOMEM_;
                }
                a += PAGE;
                continue;
            }
            if ((st & 7) != (prot & 7)) {
                /* extend over following committed pages that need the same change */
                uint64_t n = 1;
                while (a + n * PAGE < hi) {
                    unsigned char s2 = page_state(r, pg + n);
                    if (!(s2 & ST_COMMITTED) || (s2 & 7) == (prot & 7)) break;
                    ++n;
                }
                size_t done = api->protect_range(mm->domain, a, n, k);
                for (uint64_t i = 0; i < done; ++i) set_state(r, pg + i, ST_COMMITTED | (prot & 7));
                if (done != n) {
                    LOG("[LX] protect failed %llx %d->%d\n", (unsigned long long)(a + done * PAGE), st & 7, prot);
                    return -ENOMEM_;
                }
                a += n * PAGE;
                continue;
            }
            a += PAGE;
        }
    }
    return 0;
}

long mm_brk(struct mm *mm, uint64_t addr)
{
    (void)addr;
    return (long)mm->brk_end;
}

/* MADV_POPULATE_READ/WRITE establish accessible backing without changing its
 * bytes. In particular a signal frame cannot take a nested demand fault while
 * the kernel's exception context is active. Populate its alternate stack when
 * libc registers that stack, while ordinary service requests are permitted. */
long mm_populate(struct mm *mm, uint64_t addr, uint64_t len, int write)
{
    if ((addr & (PAGE - 1)) || len > UINT64_MAX - (PAGE - 1)) return -EINVAL_;
    len = (len + PAGE - 1) & ~(PAGE - 1);
    if (addr > UINT64_MAX - len) return -EINVAL_;
    for (uint64_t a = addr; a < addr + len; a += PAGE) {
        struct region *r = find(mm, a);
        if (!r) return -ENOMEM_;
        /* A private file's write population must also detach its COW page. */
        mm_fault(mm, a, write);
        unsigned char state = page_state(r, (a - r->start) / PAGE);
        unsigned prot;
        if (r->mf) {
            /* Shared views already have backing. A private write must have
             * detached above; the untouched private view remains read-only. */
            if (write && r->private_file) return -EFAULT_;
            prot = state ? (state & 7) : (unsigned)r->shared_prot;
        } else {
            if (!(state & ST_COMMITTED)) return -EFAULT_;
            prot = state & 7;
        }
        if (write ? !(prot & 2) : !(prot & 5)) return -EFAULT_;
    }
    return 0;
}

/* Duplicate an address space for fork: same reservations, same bytes. */
int mm_fork(struct mm *parent, struct mm *child)
{
    /* API 36 admits up to 64 KiB per domain copy. Keep reservation/protection
     * boundaries, but amortize admission and controller traps over a run. */
    enum { COPY_PAGES = 16 };
    unsigned char *buf = malloc(COPY_PAGES * PAGE);
    if (!buf) return 0;
    child->brk_start = parent->brk_start;
    child->brk_end = parent->brk_end;
    child->next_dynamic = parent->next_dynamic;
    for (struct region *r = parent->regions; r; r = r->next) {
        if (r->mf) {
            long rc = map_shared(child, r->start, r->len, r->shared_prot, r->mf,
                                 r->mf_off, r->private_file, r);
            if (rc < 0) { free(buf); return 0; }
            continue;
        }
        if (!api->reserve_memory(child->domain, r->start, r->len)) {
            LOG("[LX] fork reserve failed %llx\n", (unsigned long long)r->start);
            free(buf);
            return 0;
        }
        struct region *n = calloc(1, sizeof(*n));
        n->start = r->start; n->len = r->len;
        n->lazy = r->lazy; n->lazy_prot = r->lazy_prot;
        region_insert(child, n);
        struct state_blocks *b = blocks_of(r);
        if (!b) continue;
        for (size_t bi = 0; bi < b->n; ++bi) {
            if (!b->block[bi]) continue;
            for (uint64_t i = 0; i < STATE_CHUNK;) {
                unsigned char s = b->block[bi][i];
                if (!s) { ++i; continue; }
                uint64_t a = r->start + (bi * STATE_CHUNK + i) * PAGE;
                if (!(s & ST_COMMITTED)) { set_state(n, (a - n->start) / PAGE, s); ++i; continue; }
                int prot = s & 7;
                if (prot & 1) {
                    uint64_t count = 1;
                    while (count < COPY_PAGES && i + count < STATE_CHUNK &&
                        (b->block[bi][i + count] & (ST_COMMITTED | 1)) == (ST_COMMITTED | 1)) ++count;
                    int read_ok = api->read_domain(parent->domain, a, buf, count * PAGE);
                    int commit_ok = read_ok;
                    for (uint64_t j = 0; commit_ok && j < count; ++j)
                        commit_ok = api->commit_memory(child->domain, a + j * PAGE, 3);
                    int write_ok = commit_ok && api->write_domain(child->domain, a, buf, count * PAGE);
                    if (!write_ok) {
                        LOG("[LX] fork copy failed %llx pages=%llu read=%d commit=%d write=%d region=%llx+%llx state=%x\n",
                            (unsigned long long)a, (unsigned long long)count, read_ok, commit_ok, write_ok,
                            (unsigned long long)r->start, (unsigned long long)r->len, s);
                        free(buf);
                        return 0;
                    }
                    for (uint64_t j = 0; j < count; ++j)
                        set_state(n, (a - n->start) / PAGE + j, b->block[bi][i + j] & ~ST_EXEC);
                    i += count;
                } else {
                    commit_page(child, n, a, prot);
                    ++i;
                }
            }
            /* No child thread exists until mm_fork returns. Finish copying
             * before protecting contiguous runs, so one SMP rendezvous covers
             * the run instead of one rendezvous per read-only/code page. */
            for (uint64_t i = 0; i < STATE_CHUNK;) {
                unsigned char s = b->block[bi][i];
                unsigned k = kprot(s & 7);
                if (!(s & ST_COMMITTED) || !(s & 1) || k == 3) { ++i; continue; }
                uint64_t count = 1;
                while (i + count < STATE_CHUNK && b->block[bi][i + count] == s) ++count;
                uint64_t a = r->start + (bi * STATE_CHUNK + i) * PAGE;
                if (api->protect_range(child->domain, a, count, k) != count) {
                    LOG("[LX] fork protect failed %llx pages=%llu prot=%u\n",
                        (unsigned long long)a, (unsigned long long)count, k);
                    free(buf);
                    return 0;
                }
                i += count;
            }
        }
    }
    free(buf);
    return 1;
}

/* ---- memory files --------------------------------------------------------- */
struct memfile *memfile_new(void)
{
    struct memfile *m = calloc(1, sizeof(*m));
    if (m) m->refs = 1;
    return m;
}

long dma_import_memory(void *base, uint64_t size, int writable, struct file **out)
{
    if (api->version < 41 ||
        api->size < offsetof(struct AROSRestrictedAPI, import_dma) + sizeof(api->import_dma))
        return -38; /* ENOSYS */
    if (!base || !size || size > DYN_END - DYN_BASE || (size & (PAGE - 1))) return -EINVAL_;
    struct memfile *m = memfile_new();
    struct file *f = file_new(F_DMA);
    if (!m || !f || !(m->dma_object = api->import_dma(base, size, writable))) {
        memfile_put(m);
        file_put(f);
        return -ENOMEM_;
    }
    m->size = size;
    m->dma_writable = writable;
    f->mf = m;
    f->flags = writable ? 2 : 0;
    f->ino = m->dma_object;
    strcpy(f->path, "anon_inode:dmabuf");
    *out = f;
    return 0;
}

long dma_import_file(int native_fd, struct file **out)
{
    struct Library *FDBase = OpenLibrary((CONST_STRPTR)"fd.library", 53);
    if (!FDBase) return -38;
    /* Keep descriptor identity stable across the POSIX queries and the
     * mapping lease, even if the native producer closes its original. */
    int fd = fcntl(native_fd, F_DUPFD_CLOEXEC, 3);
    if (fd < 0) { CloseLibrary(FDBase); return -9; }

    int flags = fcntl(fd, F_GETFL);
    int writable = (flags & O_ACCMODE) == O_RDWR;
    struct fd_buffer_range range = { .length = PAGE, .write = writable };
    struct fd_lease lease = {0};
    APTR base = NULL;
    long rc = -19; /* ENODEV */
    if (flags >= 0 && !FD_AcquireBufferMapping(fd, &range, &lease, &base)) {
        off_t size = lseek(fd, 0, SEEK_END);
        rc = size > 0 ? dma_import_memory(base, size, writable, out) : -EINVAL_;
        FD_Release(&lease);
    }
    close(fd);
    CloseLibrary(FDBase);
    return rc;
}

void memfile_put(struct memfile *m)
{
    if (!m || --m->refs > 0) return;
    if (m->dma_object && !api->close_shared(m->dma_object))
        LOG("[LX] imported DMA object still busy at final release\n");
    for (size_t i = 0; i < m->nchunks; ++i)
        for (int t = 0; t < 1000 && !api->close_shared(m->obj[i]); ++t) ;
    free(m->obj);
    free(m);
}
int memfile_resize(struct memfile *m, uint64_t size)
{
    if (m->dma_object) return size == m->size;
    if (size > UINT64_MAX - (CHUNK - 1)) return 0;
    size_t need = (size + CHUNK - 1) / CHUNK;
    if (need > m->nchunks) {
        uint64_t *o = realloc(m->obj, need * sizeof(*o));
        if (!o) return 0;
        m->obj = o;
        while (m->nchunks < need) {
            uint64_t h = api->create_shared(CHUNK);
            if (!h) return 0;
            m->obj[m->nchunks++] = h;
        }
    }
    if (size < m->size) {
        /* zero the tail of the last kept chunk so a later grow reads zeros */
        static unsigned char zero[4096];
        uint64_t a = size;
        while (a < m->size && a < m->nchunks * CHUNK) {
            uint64_t k = CHUNK - (a % CHUNK);
            if (k > sizeof(zero)) k = sizeof(zero);
            if (k > m->size - a) k = m->size - a;
            api->write_shared(m->obj[a / CHUNK], a % CHUNK, zero, k);
            a += k;
        }
    }
    m->size = size;
    return 1;
}
long memfile_pread(struct memfile *m, void *buf, size_t n, uint64_t off)
{
    if (off >= m->size) return 0;
    if (n > m->size - off) n = m->size - off;
    size_t done = 0;
    while (done < n) {
        uint64_t a = off + done, k = CHUNK - (a % CHUNK);
        if (k > n - done) k = n - done;
        if (!api->read_shared(m->obj[a / CHUNK], a % CHUNK, (unsigned char *)buf + done, k)) return -5;
        done += k;
    }
    return (long)n;
}
long memfile_pwrite(struct memfile *m, const void *buf, size_t n, uint64_t off)
{
    if (off + n > m->size && !memfile_resize(m, off + n)) return -28;
    size_t done = 0;
    while (done < n) {
        uint64_t a = off + done, k = CHUNK - (a % CHUNK);
        if (k > n - done) k = n - done;
        if (!api->write_shared(m->obj[a / CHUNK], a % CHUNK, (const unsigned char *)buf + done, k)) return -5;
        done += k;
    }
    return (long)n;
}

/* The kernel reclaimed the whole domain: drop our bookkeeping only. */
void mm_forget(struct mm *mm)
{
    while (mm->regions) {
        struct region *r = mm->regions;
        mm->regions = r->next;
        mm->hit = NULL;
        if (r->mf) memfile_put(r->mf);
        free_state(r);
        free(r);
    }
}

/* Demand commit from the guest's repair handler: 1 committed, 0 refuse. */
/* One line on what the controller knows of an address, for refused faults. */
/* /proc/self/maps: the regions, adjacent ones merged, and the range the
 * kernel keeps. Address-space scanners (Wine's map_free_area) use it to step
 * over mappings they did not make instead of probing every granule. */
char *mm_maps_text(struct mm *mm, size_t *len)
{
    size_t cap = 4096, o = 0;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    uint64_t lo = 0, hi = 0;
    int kernel_done = !host_refused_hi;
    for (struct region *r = mm->regions;; r = r->next) {
        uint64_t s = r ? r->start : ~0ULL, e = r ? r->start + r->len : ~0ULL;
        if (!kernel_done && host_refused_lo <= s) {
            /* the kernel range sorts like a region */
            if (hi && host_refused_lo <= hi) { if (host_refused_hi > hi) hi = host_refused_hi; }
            else {
                if (hi) { if (cap - o < 96) { cap *= 2; char *n = realloc(buf, cap); if (!n) { free(buf); return NULL; } buf = n; }
                          o += (size_t)snprintf(buf + o, cap - o, "%llx-%llx rw-p 00000000 00:00 0\n", (unsigned long long)lo, (unsigned long long)hi); }
                lo = host_refused_lo; hi = host_refused_hi;
            }
            kernel_done = 1;
        }
        if (!r) break;
        if (hi && s <= hi) { if (e > hi) hi = e; continue; }
        if (hi) {
            if (cap - o < 96) { cap *= 2; char *n = realloc(buf, cap); if (!n) { free(buf); return NULL; } buf = n; }
            o += (size_t)snprintf(buf + o, cap - o, "%llx-%llx rw-p 00000000 00:00 0\n", (unsigned long long)lo, (unsigned long long)hi);
        }
        lo = s; hi = e;
    }
    if (hi) {
        if (cap - o < 96) { cap *= 2; char *n = realloc(buf, cap); if (!n) { free(buf); return NULL; } buf = n; }
        o += (size_t)snprintf(buf + o, cap - o, "%llx-%llx rw-p 00000000 00:00 0\n", (unsigned long long)lo, (unsigned long long)hi);
    }
    *len = o;
    return buf;
}

void mm_describe(struct mm *mm, uint64_t addr, char *out, size_t cap)
{
    uint64_t a = addr & ~(PAGE - 1);
    struct region *r = find(mm, a);
    if (!r) {
        uint64_t below = 0, above = UINT64_MAX;
        for (struct region *q = mm->regions; q; q = q->next) {
            if (q->start + q->len <= a && q->start + q->len > below) below = q->start + q->len;
            if (q->start > a && q->start < above) above = q->start;
        }
        snprintf(out, cap, "unmapped (free %llx-%llx)", (unsigned long long)below, (unsigned long long)above);
        return;
    }
    snprintf(out, cap, "region %llx+%llx %s%s page state %x lazy prot %d", (unsigned long long)r->start,
        (unsigned long long)r->len, r->mf ? "shared " : "", r->lazy ? "lazy" : "eager",
        page_state(r, (a - r->start) / PAGE), r->lazy_prot);
}

/* The kernel copies the backing without releasing the reservation and renews
 * matching pending write-fault tickets. A release/remap would invalidate the
 * fault continuation even if the replacement occupies the same address. */
static int private_file_write(struct mm *mm, struct region *r)
{
    uint64_t *held; size_t count;
    if (hold_peers(mm, &held, &count)) return 0;
    int ok = set_state(r, 0, ST_COMMITTED | (r->shared_prot & 7)) &&
        api->privatize_memory(mm->domain, r->start);
    if (ok) {
        struct memfile *mf = r->mf;
        r->mf = NULL; /* retain private_file for already queued peer faults */
        memfile_put(mf);
    } else free_state(r);
    release_peers(mm, held, count);
    return ok;
}

/* The CPU fetched an instruction from a page that is not executable. Grant
 * execution if the program mapped the page writable and executable and it
 * has not been granted yet; anything else is a real fault. */
int mm_exec_grant(struct mm *mm, uint64_t addr)
{
    static uint64_t grants, refusals;
    uint64_t a = addr & ~(PAGE - 1);
    struct region *r = find(mm, a);
    const char *why = NULL;
    unsigned char s = 0;
    if (!r) why = "unmapped";
    else if (r->mf) why = "file or shared mapping";
    else {
        s = page_state(r, (a - r->start) / PAGE);
        if (!(s & ST_COMMITTED)) why = "not committed";
        else if ((s & 6) != 6) why = "not writable and executable";
        else if (s & ST_EXEC) return 2; /* the page is executable: the thread's state is not */
        else if (host_denies_protection(7)) why = "no JIT mode";
        else if (api->protect_range(mm->domain, a, 1, 7) != 1) why = "kernel refused";
        else if (!set_state(r, (a - r->start) / PAGE, s | ST_EXEC)) why = "no state";
    }
    if (why) {
        if (++refusals <= 16 || (refusals & (refusals - 1)) == 0)
            LOG("[LX] execution not granted at %llx: %s, state %x, %llu refusals\n",
                (unsigned long long)addr, why, s, (unsigned long long)refusals);
        return 0;
    }
    ++grants;
    if ((grants & (grants - 1)) == 0)
        LOG("[LX] execution granted at %llx, %llu pages so far\n", (unsigned long long)a, (unsigned long long)grants);
    return 1;
}

int mm_fault(struct mm *mm, uint64_t addr, int write)
{
    uint64_t a = addr & ~(PAGE - 1);
    struct region *r = find(mm, a);
    if (!r) return 0;
    if (r->mf) return r->private_file && write && (r->shared_prot & 2) ? private_file_write(mm, r) : 0;
    /* Another thread may have queued the same write fault before the first
     * thread detached this page. The kernel renewed both matching tickets. */
    if (r->private_file && write && (page_state(r, (a-r->start)/PAGE) & 2)) return 1;
    if (!r->lazy) return 0;
    uint64_t pg = (a - r->start) / PAGE;
    unsigned char s = page_state(r, pg);
    /* A peer can commit this page after the CPU queued its fault. Retry a
     * permitted access without replacing the backing or clearing its data.
     * FAULT_RESUME still validates the kernel's reservation/generation ticket;
     * a current protection refusal must remain a real fault. */
    if (s & ST_COMMITTED) return write ? !!(s & 2) : !!(s & 5);
    if (s == ST_HOLE) return 0;
    int prot = (s & ST_LAZY) ? (s & 7) : r->lazy_prot;
    if (write ? !(prot & 2) : !(prot & 5)) return 0;
    if (!commit_page(mm, r, a, prot)) return 0;
    /* A fault costs the thread a round trip through the service loop, and
     * memory is touched in runs: commit the untouched pages that follow with
     * the same protection. A page with a state of its own (protected, guard,
     * already committed) ends the run. */
    /* An untouched page takes the region's protection, which the faulting
     * page shares only when it had no state of its own either. */
    for (uint64_t next = pg + 1; !s && next < r->len / PAGE && next - pg < FAULT_AROUND; ++next) {
        if (page_state(r, next)) break;
        if (!commit_page(mm, r, r->start + next * PAGE, prot)) break;
        ++mm_stat[MS_AROUND];
    }
    return 1;
}

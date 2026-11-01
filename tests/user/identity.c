/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "identity.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    struct PUIdentity storage[2], result, sentinel;
    struct PURegistry r = {0};
    uint32_t alpha = 0, beta = 0, next = 0xdeadbeef;
    assert(pu_init(&r, storage, 2));
    assert(!pu_init(&r, storage, 2));
    assert(pu_allocate(&r, 10, 101, 1001, 1, &alpha) == PU_OK);
    assert(pu_allocate(&r, 20, 102, 1002, 1, &beta) == PU_OK);
    assert(alpha != beta && r.live == 2);
    struct PUIdentity saved[2];memcpy(saved, storage, sizeof(saved));
    assert(pu_allocate(&r, 0, 1, 1, 1, &next) == PU_INVALID);
    assert(pu_allocate(&r, 1, 0, 1, 1, &next) == PU_INVALID);
    assert(pu_allocate(&r, 1, 1, 0, 1, &next) == PU_INVALID);
    assert(pu_allocate(&r, 1, 1, 1, 0, &next) == PU_INVALID);
    assert(pu_allocate(&r, 1, 1, 1, 1, NULL) == PU_INVALID);
    assert(next == 0xdeadbeef && r.live == 2 && !memcmp(saved, storage, sizeof(saved)));
    assert(pu_query(&r, alpha, &result) == PU_OK);
    assert(result.client == 10 && result.pid == 101 && result.tid == 1001 && result.type == 1);
    assert(pu_allocate(&r, 20, 102, 1002, 1, &next) == PU_LIMIT && next == 0xdeadbeef);
    assert(pu_release(&r, 20, alpha) == PU_DENIED && r.live == 2);
    memset(&sentinel, 0xa5, sizeof(sentinel));
    uint32_t invalid[] = {0, alpha & 0xffff, alpha | 1, alpha | 0xffff0000, 0x1001e, 0x10024};
    for (unsigned i = 0; i < sizeof(invalid)/sizeof(*invalid); ++i) {
        result = sentinel;
        assert(pu_query(&r, invalid[i], &result) == PU_NOT_FOUND);
        assert(!memcmp(&result, &sentinel, sizeof(result)));
    }
    uint32_t canonical = 0;
    uint32_t aliases[] = {alpha, alpha | 1, alpha & 0xffff, (alpha & 0xffff) | 1, alpha | 0xffff0000};
    for (unsigned i = 0; i < sizeof(aliases)/sizeof(*aliases); ++i) {
        assert(pu_resolve(&r, aliases[i], &canonical, &result) == PU_OK);
        assert(canonical == alpha && result.client == 10 && result.pid == 101 && result.tid == 1001);
    }
    assert(pu_detach(&r, 10) == 1 && r.live == 1);
    assert(pu_query(&r, alpha, &result) == PU_NOT_FOUND);
    assert(pu_allocate(&r, 20, 102, 1003, 1, &next) == PU_OK && next != alpha);
    assert((next & 0xffff) == (alpha & 0xffff));
    canonical = 0xdeadbeef;result = sentinel;
    assert(pu_resolve(&r, alpha, &canonical, &result) == PU_NOT_FOUND);
    assert(canonical == 0xdeadbeef && !memcmp(&result, &sentinel, sizeof(result)));
    assert(pu_resolve(&r, next & 0xffff, &canonical, &result) == PU_OK);
    assert(canonical == next && result.client == 20 && result.tid == 1003);
    assert(pu_query(&r, alpha, &result) == PU_NOT_FOUND);
    assert(pu_query(&r, beta, &result) == PU_OK && result.client == 20);
    assert(pu_detach(&r, 20) == 2 && r.live == 0);
    assert(!pu_detach(&r, 20));
    /* Exhaust every generation; a retired slot never wraps to an old HWND. */
    struct PUIdentity single[1]; struct PURegistry small = {0};
    assert(pu_init(&small, single, 1));
    for (unsigned i = 1; i <= 0xfffe; ++i) {
        assert(pu_allocate(&small, 1, 1, 1, 1, &next) == PU_OK);
        assert((next >> 16) == i);
        assert(pu_release(&small, 1, next) == PU_OK);
    }
    next = 123;
    assert(pu_allocate(&small, 2, 2, 2, 1, &next) == PU_LIMIT && next == 123);
    assert(!small.live && single[0].generation == 0xfffe);
    /* The final permitted index encodes below 0x10000; no handle truncation. */
    static struct PUIdentity full[PU_MAX];struct PURegistry maximum = {0};
    assert(!pu_init(&maximum, full, PU_MAX + 1));
    assert(pu_init(&maximum, full, PU_MAX));
    /* Retired exhausted slots must be skipped rather than recycled. */
    for (size_t i = 0; i < PU_MAX - 1; ++i) full[i].generation = 0xfffe;
    assert(pu_allocate(&maximum, 99, 99, 99, 1, &next) == PU_OK);
    assert((next & 0xffff) == PU_FIRST + (PU_MAX - 1) * 2);
    assert(pu_query(&maximum, next, &result) == PU_OK && result.client == 99);
    assert(pu_detach(&maximum, 99) == 1 && !maximum.live);
    return 0;
}

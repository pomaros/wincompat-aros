/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * smctest [ROUNDS]: code a program writes and runs itself. A translator
 * (FEX, Box64) translates the written code and must notice every later
 * write; the host must keep the page's contents and protections exact.
 * Each phase prints one line, and the first wrong value ends the run. */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef int (__cdecl *fn0)(void);
typedef int (__cdecl *fn1)(int);

/* mov eax, imm32; ret */
static void emit_const(unsigned char *p, unsigned value)
{
    p[0] = 0xb8; memcpy(p + 1, &value, 4); p[5] = 0xc3;
}

/* mov eax, [esp+4]; add eax, imm32; ret */
static void emit_add(unsigned char *p, unsigned value)
{
    static const unsigned char head[] = {0x8b, 0x44, 0x24, 0x04, 0x05};
    memcpy(p, head, 5); memcpy(p + 5, &value, 4); p[9] = 0xc3;
}

static int fail(const char *phase, unsigned round, unsigned got, unsigned want)
{
    printf("SMCTEST FAIL %s round %u got %08x want %08x\n", phase, round, got, want);
    return 1;
}

static int __cdecl target(int a, int b) { return a * 3 + b; }

int wmain(int argc, WCHAR **argv)
{
    unsigned rounds = argc > 1 ? (unsigned)_wtoi(argv[1]) : 2000;
    unsigned char *p = VirtualAlloc(NULL, 0x10000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!p) { printf("SMCTEST FAIL alloc %lu\n", (unsigned long)GetLastError()); return 1; }
    printf("SMCTEST region %p\n", (void *)p);

    /* 1. The same address rewritten and run again. */
    for (unsigned i = 0; i < rounds; ++i) {
        emit_const(p, 0x1000 + i);
        unsigned got = (unsigned)((fn0)p)();
        if (got != 0x1000 + i) return fail("rewrite", i, got, 0x1000 + i);
    }
    printf("SMCTEST rewrite ok\n");

    /* 2. Only the operand changes, through a pointer into the code. */
    emit_add(p + 0x100, 0);
    unsigned *operand = (unsigned *)(p + 0x105);
    for (unsigned i = 0; i < rounds; ++i) {
        *operand = i * 7;
        unsigned got = (unsigned)((fn1)(p + 0x100))(5);
        if (got != i * 7 + 5) return fail("operand", i, got, i * 7 + 5);
    }
    printf("SMCTEST operand ok\n");

    /* 3. Code on every page of the region, then data read back beside it. */
    for (unsigned page = 0; page < 16; ++page) {
        unsigned char *q = p + page * 0x1000 + 0x800;
        emit_const(q, 0xc0de0000 + page);
        unsigned marker = 0xda7a0000 + page;
        memcpy(q + 0x40, &marker, 4);
    }
    for (unsigned page = 0; page < 16; ++page) {
        unsigned char *q = p + page * 0x1000 + 0x800;
        unsigned got = (unsigned)((fn0)q)(), marker;
        if (got != 0xc0de0000 + page) return fail("pages", page, got, 0xc0de0000 + page);
        memcpy(&marker, q + 0x40, 4);
        if (marker != 0xda7a0000 + page) return fail("data", page, marker, 0xda7a0000 + page);
    }
    printf("SMCTEST pages ok\n");

    /* 4. Protection changes around a rewrite. */
    DWORD old;
    for (unsigned i = 0; i < 200; ++i) {
        if (!VirtualProtect(p, 0x1000, PAGE_EXECUTE_READ, &old)) return fail("protect-rx", i, GetLastError(), 0);
        unsigned previous = i ? 0x4000 + i - 1 : 0x1000 + rounds - 1;
        unsigned got = (unsigned)((fn0)p)();
        if (got != previous) return fail("protect-run", i, got, previous);
        if (!VirtualProtect(p, 0x1000, PAGE_EXECUTE_READWRITE, &old)) return fail("protect-rwx", i, GetLastError(), 0);
        emit_const(p, 0x4000 + i);
        got = (unsigned)((fn0)p)();
        if (got != 0x4000 + i) return fail("protect", i, got, 0x4000 + i);
    }
    printf("SMCTEST protect ok\n");

    /* 5. A trampoline as a hooking library builds it: the first bytes of a
     * real function copied into the region, followed by a jump back, with
     * its bookkeeping stored next to the code. */
    struct hook { void *original; void *trampoline; unsigned calls; unsigned magic; } *h = (void *)(p + 0x2000);
    unsigned char *t = p + 0x2100;
    for (unsigned i = 0; i < rounds; ++i) {
        h->original = (void *)target; h->trampoline = t; h->calls = i; h->magic = 0x486f6f6b;
        /* jmp rel32 to the function: the trampoline is the function. */
        t[0] = 0xe9;
        int rel = (int)((unsigned char *)target - (t + 5));
        memcpy(t + 1, &rel, 4);
        int got = ((int (__cdecl *)(int, int))h->trampoline)((int)i, 9);
        if (got != (int)i * 3 + 9) return fail("trampoline", i, (unsigned)got, i * 3 + 9);
        if (h->magic != 0x486f6f6b || h->calls != i || h->original != (void *)target)
            return fail("bookkeeping", i, h->magic, 0x486f6f6b);
        memset(t, 0xcc, 16);
    }
    printf("SMCTEST trampoline ok\n");
    printf("SMCTEST OK %u rounds\n", rounds);
    return 0;
}

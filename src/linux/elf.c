/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * execve for a fresh domain: maps the executable and its interpreter like the
 * Linux kernel does and builds the initial stack (argc, argv, envp, auxv). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"

struct ehdr { unsigned char ident[16]; uint16_t type, machine; uint32_t version; uint64_t entry, phoff, shoff; uint32_t flags; uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx; };
struct phdr { uint32_t type, flags; uint64_t offset, vaddr, paddr, filesz, memsz, align; };

#define PT_LOAD 1
#define PT_INTERP 3
#define PT_PHDR 6

struct loaded { uint64_t base, entry, phdr, phnum, end, lo; char interp[MAX_PATH]; };

static long load_image(struct mm *mm, const unsigned char *data, size_t size, struct loaded *out)
{
    const struct ehdr *e = (const void *)data;
    if (size < sizeof(*e) || memcmp(e->ident, "\177ELF", 4) || e->ident[4] != 2 || e->machine != 183) return -8; /* ENOEXEC */
    if (e->phoff + (uint64_t)e->phnum * sizeof(struct phdr) > size) return -8;
    const struct phdr *ph = (const void *)(data + e->phoff);
    uint64_t lo = UINT64_MAX, hi = 0;
    out->interp[0] = 0;
    out->phdr = 0;
    for (int i = 0; i < e->phnum; ++i) {
        if (ph[i].type == PT_LOAD) {
            uint64_t s = ph[i].vaddr & ~(PAGE - 1), en = (ph[i].vaddr + ph[i].memsz + PAGE - 1) & ~(PAGE - 1);
            if (s < lo) lo = s;
            if (en > hi) hi = en;
        } else if (ph[i].type == PT_INTERP && ph[i].offset + ph[i].filesz <= size && ph[i].filesz < MAX_PATH) {
            memcpy(out->interp, data + ph[i].offset, ph[i].filesz);
            out->interp[ph[i].filesz] = 0;
        } else if (ph[i].type == PT_PHDR) out->phdr = ph[i].vaddr;
    }
    if (lo >= hi) return -8;
    uint64_t base = 0;
    if (e->type == 3) { /* ET_DYN */
        long r = mm_mmap(mm, 0, hi - lo, 0, 0x22, NULL, 0);
        if (r < 0) return r;
        base = (uint64_t)r - lo;
    } else {
        long r = mm_mmap(mm, lo, hi - lo, 0, 0x22 | 0x10, NULL, 0);
        if (r < 0) return r;
    }
    for (int i = 0; i < e->phnum; ++i) {
        if (ph[i].type != PT_LOAD) continue;
        uint64_t s = (ph[i].vaddr & ~(PAGE - 1)) + base;
        uint64_t en = ((ph[i].vaddr + ph[i].memsz + PAGE - 1) & ~(PAGE - 1)) + base;
        /* The initial image must run before libc installs demand-fault
         * callbacks. Include zero-filled BSS in that bootstrap guarantee. */
        long r = mm_mmap(mm, s, en - s, 3, 0x22 | 0x10 | 0x8000, NULL, 0);
        if (r < 0) return r;
        if (ph[i].filesz) {
            if (ph[i].offset + ph[i].filesz > size) return -8;
            if (!mm_write(mm, ph[i].vaddr + base, data + ph[i].offset, ph[i].filesz)) return -14;
        }
        int prot = ((ph[i].flags & 4) ? 1 : 0) | ((ph[i].flags & 2) ? 2 : 0) | ((ph[i].flags & 1) ? 4 : 0);
        if (prot != 3) {
            r = mm_mprotect(mm, s, en - s, prot);
            if (r < 0) return r;
        }
    }
    if (!out->phdr) out->phdr = lo + e->phoff; /* first segment maps the headers */
    out->phdr += base;
    out->phnum = e->phnum;
    out->entry = e->entry + base;
    out->base = base;
    out->end = hi + base;
    out->lo = lo;
    return 0;
}

long elf_exec(struct proc *p, const char *path, char *const argv[], char *const envp[], uint64_t start[6])
{
    unsigned char *data;
    size_t size;
    if (!fs_load_file(path, &data, &size)) return -2;
    struct loaded exe, interp;
    memset(&interp, 0, sizeof(interp));
    long rc = load_image(p->mm, data, size, &exe);
    free(data);
    if (rc) return rc;
    maplog_add(p->mm, exe.lo + exe.base, exe.end - exe.lo - exe.base, exe.lo, path);
    if (exe.interp[0]) {
        char lp[MAX_PATH];
        rc = path_resolve(p, -100, exe.interp, lp, 1);
        if (rc) return rc;
        if (!fs_load_file(lp, &data, &size)) return -2;
        rc = load_image(p->mm, data, size, &interp);
        free(data);
        if (rc) return rc;
        maplog_add(p->mm, interp.lo + interp.base, interp.end - interp.lo - interp.base, interp.lo, lp);
    }
    p->mm->brk_start = p->mm->brk_end = exe.end;
    /* stack */
    const uint64_t stack_size = 2 << 20;
    long st = mm_mmap(p->mm, 0, stack_size, 3, 0x22 | 0x8000, NULL, 0);
    if (st < 0) return st;
    uint64_t top = (uint64_t)st + stack_size;
    /* strings and auxv built in a native image of the top of the stack */
    size_t argc = 0, envc = 0, strbytes = 0;
    while (argv[argc]) strbytes += strlen(argv[argc++]) + 1;
    while (envp[envc]) strbytes += strlen(envp[envc++]) + 1;
    /* Wine must never place memory in the range the kernel keeps for itself;
     * it reads this variable once and drops it, so every exec gets it again. */
    char **env2 = NULL;
    if (host_reserve_env[0]) {
        int have = 0;
        for (size_t i = 0; i < envc; ++i) if (!strncmp(envp[i], "WINEPRELOADRESERVE=", 19)) have = 1;
        if (!have) {
            env2 = calloc(envc + 2, sizeof(*env2));
            for (size_t i = 0; i < envc; ++i) env2[i] = envp[i];
            env2[envc++] = host_reserve_env;
            envp = env2;
            strbytes += strlen(host_reserve_env) + 1;
        }
    }
    strbytes += strlen(path) + 1 + 8 + 16;
    size_t area = (strbytes + 15) & ~15ULL;
    unsigned char *img = calloc(1, area);
    if (!img) { free(env2); return -12; }
    uint64_t strbase = top - area, cur = 0;
    uint64_t *argp = calloc(argc + 1, 8), *envpp = calloc(envc + 1, 8);
    for (size_t i = 0; i < argc; ++i) { argp[i] = strbase + cur; size_t l = strlen(argv[i]) + 1; memcpy(img + cur, argv[i], l); cur += l; }
    for (size_t i = 0; i < envc; ++i) { envpp[i] = strbase + cur; size_t l = strlen(envp[i]) + 1; memcpy(img + cur, envp[i], l); cur += l; }
    uint64_t execfn = strbase + cur; { size_t l = strlen(path) + 1; memcpy(img + cur, path, l); cur += l; }
    uint64_t platform = strbase + cur; memcpy(img + cur, "aarch64", 8); cur += 8;
    uint64_t random = strbase + cur;
    for (int i = 0; i < 16; ++i) img[cur + i] = (unsigned char)(now_us() >> (i % 8 * 8)) ^ (unsigned char)(i * 37);
    cur += 16;
    if (!mm_write(p->mm, strbase, img, area)) { free(img); free(argp); free(envpp); return -14; }
    free(img);
    uint64_t aux[][2] = {
        {3, exe.phdr}, {4, 56}, {5, exe.phnum}, {6, PAGE}, {7, interp.base}, {8, 0},
        {9, exe.entry}, {11, 1000}, {12, 1000}, {13, 1000}, {14, 1000}, {15, platform},
        {16, host_hwcap}, {17, 100}, {23, 0}, {25, random}, {26, host_hwcap2}, {31, execfn}, {51, 4096},
        {0, 0}};
    size_t naux = sizeof(aux) / sizeof(aux[0]);
    size_t words = 1 + argc + 1 + envc + 1 + naux * 2;
    uint64_t sp = (strbase - words * 8) & ~15ULL;
    uint64_t *v = calloc(words, 8);
    size_t w = 0;
    v[w++] = argc;
    for (size_t i = 0; i < argc; ++i) v[w++] = argp[i];
    v[w++] = 0;
    for (size_t i = 0; i < envc; ++i) v[w++] = envpp[i];
    v[w++] = 0;
    for (size_t i = 0; i < naux; ++i) { v[w++] = aux[i][0]; v[w++] = aux[i][1]; }
    /* kept for a debugger, which finds the program and its libraries from it */
    p->auxv_words = 0;
    for (size_t i = 0; i < naux && p->auxv_words + 2 <= sizeof(p->auxv) / sizeof(p->auxv[0]); ++i) {
        p->auxv[p->auxv_words++] = aux[i][0]; p->auxv[p->auxv_words++] = aux[i][1];
    }
    int ok = mm_write(p->mm, sp, v, words * 8);
    free(v); free(argp); free(envpp); free(env2);
    if (!ok) return -14;
    start[0] = exe.interp[0] ? interp.entry : exe.entry;
    start[1] = sp;
    start[2] = start[3] = start[4] = start[5] = 0;
    snprintf(p->exe, sizeof(p->exe), "%s", path);
    p->cmd[0] = 0;
    for (size_t i = 0; i < argc && strlen(p->cmd) < sizeof(p->cmd) - 2; ++i)
        snprintf(p->cmd + strlen(p->cmd), sizeof(p->cmd) - strlen(p->cmd), "%s%s", i ? " " : "", argv[i]);
    LOG("[LX] exec %s entry %llx sp %llx interp %s base %llx\n", path, (unsigned long long)start[0],
        (unsigned long long)sp, exe.interp[0] ? exe.interp : "-", (unsigned long long)interp.base);
    return 0;
}

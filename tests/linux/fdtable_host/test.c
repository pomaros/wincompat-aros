/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "host.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static int fail_alloc;
static unsigned alive;
static void *test_malloc(size_t n) { return fail_alloc ? NULL : malloc(n); }
static void *test_realloc(void *p, size_t n) { return fail_alloc ? NULL : realloc(p,n); }
struct file *file_get(struct file *f) { ++f->refs; return f; }
void file_put(struct file *f) { if (f && !--f->refs) { --alive; free(f); } }
static struct file *make_file(void) { struct file *f=calloc(1,sizeof(*f)); assert(f);f->refs=1;++alive;return f; }
#define malloc test_malloc
#define realloc test_realloc
#include "../../../src/linux/fdtable.c"
#undef malloc
#undef realloc
int main(void)
{
    struct proc p={.fd_limit=DEFAULT_FDS,.fd_max=MAX_FDS}, child={0};
    struct file *f=make_file();
    fail_alloc=1;assert(fd_alloc(&p,0,f,0)==-12);assert(f->refs==1&&!p.fds);fail_alloc=0;
    for(int i=0;i<4096;++i) assert(fd_alloc(&p,0,file_get(f),i&1)==i);
    assert(fd_alloc(&p,0,f,0)==-24);
    assert(fd_get(&p,4095)==f && !fd_get(&p,-1) && !fd_get(&p,MAX_FDS));
    fd_close(&p,73);fd_close(&p,12);
    assert(fd_alloc(&p,0,file_get(f),0)==12);
    assert(fd_alloc(&p,20,file_get(f),0)==73);
    assert(fd_set_limits(&p,16,MAX_FDS)==0);
    assert(fd_get(&p,4095)==f && fd_alloc(&p,0,f,0)==-24);
    assert(fd_set_limits(&p,MAX_FDS,MAX_FDS)==0);
    fail_alloc=1;assert(fd_install(&p,65536,f,1)==-12);assert(!fd_get(&p,65536));fail_alloc=0;
    assert(fd_install(&p,65536,f,1)==65536);
    assert(fd_install(&p,65536,f,0)==65536 && !p.fds[65536].cloexec);
    fail_alloc=1;assert(fd_copy(&child,&p)==-12 && !child.fds);fail_alloc=0;
    assert(fd_copy(&child,&p)==0 && child.fds!=p.fds);
    assert(child.fds[4095].cloexec==1 && child.fd_limit==MAX_FDS);
    fd_close(&child,4095);assert(fd_get(&p,4095)==f);
    assert(fd_set_limits(&p,8,7)==-22);
    assert(fd_set_limits(&p,4096,4096)==0);
    assert(fd_set_limits(&p,8192,8192)==-1);
    assert(fd_install(&p,4096,f,0)==-9 && fd_get(&p,65536)==f);
    assert(fd_set_limits(&child,MAX_FDS,MAX_FDS)==0);
    assert(fd_install(&child,MAX_FDS-1,f,1)==MAX_FDS-1);
    assert(fd_install(&child,MAX_FDS,f,0)==-9);
    fd_destroy(&p);fd_destroy(&child);fd_destroy(&p);
    assert(f->refs==1);file_put(f);assert(!alive);
    puts("FDTABLE_HOST PASS growth=4096 high=1048575 limits copy alias allocation-failure cleanup");
}

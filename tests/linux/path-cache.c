/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _GNU_SOURCE
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#define CHECK(x) do{if(!(x)){printf("PATH_CACHE FAIL line=%d errno=%d\n",__LINE__,errno);return 1;}}while(0)
static char base[256];
static void path(char out[512],const char *tail){snprintf(out,512,"%s/%s",base,tail);}
static int link_is(const char *name,const char *value)
{
    char buf[128];ssize_t n=readlink(name,buf,sizeof(buf));
    return n==(ssize_t)strlen(value) && !memcmp(buf,value,(size_t)n);
}
static int absent(const char *name)
{
    char buf[128];return readlink(name,buf,sizeof(buf))==-1 && errno==ENOENT;
}
static uint64_t usec(void)
{
    struct timespec t;if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
    return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;
}
int main(int argc,char **argv)
{
    CHECK(argc==2 && strlen(argv[1])<sizeof(base));strcpy(base,argv[1]);
    CHECK(mkdir(base,0700)==0);
    static const char *dirs[]={"a","a/b","a/b/c","a/b/c/d","a/b/c/d/e","old","old/child","Camel"};
    char p[512],q[512],r[512],deep[512],left[512],right[512];
    for(unsigned i=0;i<sizeof(dirs)/sizeof(*dirs);i++){path(p,dirs[i]);CHECK(mkdir(p,0700)==0);}
    path(deep,"a/b/c/d/e/dll-link");CHECK(symlink("library.dll",deep)==0 && link_is(deep,"library.dll"));
    path(left,"mutable-a");path(right,"mutable-b");
    int fd=open(left,O_CREAT|O_EXCL|O_RDWR,0600);CHECK(fd>=0 && write(fd,"x",1)==1);
    uint64_t start=usec();
    for(int i=0;i<8;i++){
        CHECK(rename(i%2?right:left,i%2?left:right)==0);
        for(int j=0;j<6;j++)CHECK(link_is(deep,"library.dll"));
    }
    uint64_t elapsed=usec()-start;
    char value=0;CHECK(pread(fd,&value,1,0)==1 && value=='x' && close(fd)==0);
    CHECK(unlink(left)==0);
    printf("PATH_CACHE_BENCH lookups=48 mutations=8 us=%llu\n",(unsigned long long)elapsed);
    path(p,"old/child/link");CHECK(symlink("one",p)==0 && link_is(p,"one"));
    path(q,"old");path(r,"new");CHECK(rename(q,r)==0 && absent(p));
    path(p,"new/child/link");CHECK(link_is(p,"one"));
    CHECK(unlink(p)==0 && symlink("two",p)==0 && link_is(p,"two"));
    path(q,"other-link");CHECK(symlink("three",q)==0 && link_is(q,"three"));
    CHECK(rename(p,q)==0 && absent(p) && link_is(q,"two"));
    CHECK(unlink(q)==0);
    path(p,"Camel/link");CHECK(symlink("case",p)==0 && link_is(p,"case"));
    path(q,"cAmEl");path(r,"moved");CHECK(rename(q,r)==0 && absent(p));
    path(p,"moved/link");CHECK(link_is(p,"case") && unlink(p)==0);
    CHECK(unlink(deep)==0);
    static const char *cleanup[]={"a/b/c/d/e","a/b/c/d","a/b/c","a/b","a","new/child","new","moved"};
    for(unsigned i=0;i<sizeof(cleanup)/sizeof(*cleanup);i++){path(p,cleanup[i]);CHECK(rmdir(p)==0);}
    CHECK(rmdir(base)==0);
    puts("PATH_CACHE PASS unrelated rename, open handle, moved directory, replaced link, case aliases, cleanup");
    return 0;
}

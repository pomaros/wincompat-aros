/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Exercise Linux getdents64 over the Native disk namespace. */
#define _GNU_SOURCE
#include <sys/syscall.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(x) do {if (!(x)) {printf("DIRECTORY FAIL line=%d errno=%d\n",__LINE__,errno);return 20;}} while (0)
static uint64_t micros(void)
{struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;}
static int enumerate(const char *path, int fixture, unsigned *entries)
{
    unsigned char buffer[512],seen[120]={0};unsigned count=0,special=0;size_t capacity=64;
    int fd=open(path,O_RDONLY|O_DIRECTORY);CHECK(fd>=0);
    for (;;) {
        long n=syscall(SYS_getdents64,fd,buffer,capacity);
        if(n<0 && errno==EINVAL && capacity<sizeof(buffer)){capacity=sizeof(buffer);continue;}
        CHECK(n>=0);
        if (!n) break;
        for (size_t at=0;at<(size_t)n;) {
            CHECK((size_t)n-at>=20);uint16_t size;memcpy(&size,buffer+at+16,2);
            CHECK(size>=24 && !(size&7) && size<=(size_t)n-at);
            const char *name=(const char *)buffer+at+19;unsigned type=buffer[at+18];
            CHECK(memchr(name,0,size-19));++count;
            if (fixture) {
                if (name[0]=='f' && strlen(name)==4) {
                    char *end;long number=strtol(name+1,&end,10);
                    CHECK(!*end && number>=0 && number<120 && !seen[number]++ && type==8);
                } else if (!strcmp(name,".")) {CHECK(type==4 && !(special&1));special|=1;}
                else if (!strcmp(name,"..")) {CHECK(type==4 && !(special&2));special|=2;}
                else if (!strcmp(name,"sub")) {CHECK(type==4 && !(special&4));special|=4;}
                else if (!strcmp(name,"alias")) {CHECK(type==10 && !(special&8));special|=8;}
                else if (!strcmp(name,".hidden")) {CHECK(type==8 && !(special&16));special|=16;}
                else if (!strcmp(name,"space name")) {CHECK(type==8 && !(special&32));special|=32;}
                else if (!strcmp(name,"caf\xc3\xa9")) {CHECK(type==8 && !(special&64));special|=64;}
                else CHECK(0);
            }
            at+=size;
        }
    }
    CHECK(close(fd)==0);
    if (fixture) {printf("DIRECTORY observed count=%u special=%u\n",count,special);for(unsigned i=0;i<120;++i)if(!seen[i])printf("DIRECTORY missing=f%03u\n",i);CHECK(special==127 && count==127);for(unsigned i=0;i<120;++i)CHECK(seen[i]==1);}
    *entries=count;return 0;
}
int main(int argc, char **argv)
{
    char path[]="/home/aros/dir-enumeration-XXXXXX",file[512];CHECK(mkdtemp(path));
    printf("DIRECTORY fixture_path=%s\n",path);
    int held=-1;
    for (unsigned i=0;i<120;++i) {
        snprintf(file,sizeof(file),"%s/f%03u",path,i);int fd=open(file,O_CREAT|O_EXCL|O_RDWR,0600);CHECK(fd>=0);
        CHECK(write(fd,"content",7)==7);if(i==7)held=fd;else CHECK(close(fd)==0);
    }
    const char *extra[]={".hidden","space name","caf\xc3\xa9"};
    for(unsigned i=0;i<3;++i){snprintf(file,sizeof(file),"%s/%s",path,extra[i]);int fd=open(file,O_CREAT|O_EXCL|O_WRONLY,0600);CHECK(fd>=0);CHECK(close(fd)==0);}
    snprintf(file,sizeof(file),"%s/sub",path);CHECK(mkdir(file,0700)==0);
    snprintf(file,sizeof(file),"%s/alias",path);CHECK(symlink("f007",file)==0);
    unsigned count;CHECK(enumerate(path,1,&count)==0);CHECK(close(held)==0);
    printf("DIRECTORY fixture entries=%u held_file=1 names_types=1\n",count);
    if (argc>2 || (argc==2 && strcmp(argv[1],"--fixture-only"))) return 2;
    uint64_t start=micros();
    const char *installed="/home/aros/.wine/drive_c/Program Files (x86)/Battle.net-before-alias/Battle.net.17986";
    unsigned expected=0;
    for(unsigned i=0;argc==1 && i<50;++i){CHECK(enumerate(installed,0,&count)==0);if(!i)expected=count;CHECK(count==expected);}
    printf("DIRECTORY installed scans=%u entries=%u elapsed_us=%llu\n",argc==1 ? 50 : 0,expected,(unsigned long long)(micros()-start));
    for(unsigned i=0;i<120;++i){snprintf(file,sizeof(file),"%s/f%03u",path,i);CHECK(unlink(file)==0);}
    for(unsigned i=0;i<3;++i){snprintf(file,sizeof(file),"%s/%s",path,extra[i]);CHECK(unlink(file)==0);}
    snprintf(file,sizeof(file),"%s/alias",path);CHECK(unlink(file)==0);
    snprintf(file,sizeof(file),"%s/sub",path);CHECK(rmdir(file)==0);CHECK(rmdir(path)==0);
    puts("DIRECTORY PASS");return 0;
}

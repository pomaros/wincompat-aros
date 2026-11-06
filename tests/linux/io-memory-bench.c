/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
static double now(void) { struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9; }
int main(int argc,char **argv)
{
    static unsigned char data[8192],got[8192]; static void *maps[2048];
    if(argc!=2)return 2;memset(data,0xa7,sizeof(data));
    int fd=open(argv[1],O_CREAT|O_TRUNC|O_RDWR,0600);if(fd<0)return 3;
    double t=now();
    for(int i=0;i<1024;i++)if(write(fd,data,sizeof(data))!=sizeof(data))return 4;
    printf("BENCH write-8MiB %.6f seconds\n",now()-t);
    if(lseek(fd,0,SEEK_SET)<0)return 5;t=now();
    for(int i=0;i<1024;i++)if(read(fd,got,sizeof(got))!=sizeof(got)||memcmp(got,data,sizeof(data)))return 6;
    printf("BENCH read-8MiB %.6f seconds\n",now()-t);close(fd);unlink(argv[1]);
    for(int pass=0;pass<2;pass++) {
        if(pass)for(int i=0;i<2048;i++){maps[i]=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);if(maps[i]==MAP_FAILED)return 7;}
        t=now();for(int i=0;i<5000;i++){struct timespec ts;if(clock_gettime(CLOCK_MONOTONIC,&ts))return 8;}
        printf("BENCH clock-5000 mappings=%d %.6f seconds\n",pass?2048:0,now()-t);
    }
    for(int i=0;i<2048;i++)if(munmap(maps[i],4096))return 9;
    puts("BENCH PASS");return 0;
}

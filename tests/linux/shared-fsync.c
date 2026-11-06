/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
/* Read the file through native AROS during the observation window: another
 * Linux read in this controller sees its mapping overlay and is not evidence
 * that fsync persisted the bytes. */
int main(int argc,char **argv) {
 if(argc!=2)return 1;
 int fd=open(argv[1],O_CREAT|O_TRUNC|O_RDWR,0600);unsigned char zero[4096]={0};
 if(fd<0||write(fd,zero,sizeof(zero))!=sizeof(zero))return 2;
 unsigned char *p=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
 if(p==MAP_FAILED)return 3;p[31]=0xa7;p[4095]=0x5a;
 if(fsync(fd)){printf("SHARED-FSYNC FAIL errno=%d\n",errno);return 4;}
 puts("SHARED-FSYNC READY native observation window 30 seconds");fflush(stdout);
 sleep(30);
 if(munmap(p,4096)||close(fd))return 5;
 puts("SHARED-FSYNC EXIT native readback required");return 0;
}

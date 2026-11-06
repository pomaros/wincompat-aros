/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <errno.h>
#include <string.h>
int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    char path[512]; snprintf(path,sizeof(path),"%s/file",argv[1]);
    if (mkdir(argv[1],0700)) return 3;
    int a=open(path,O_CREAT|O_EXCL|O_RDWR,0600);
    unsigned char data[4096]; memset(data,19,sizeof(data));
    if (a<0 || write(a,data,sizeof(data))!=sizeof(data)) return 4;
    int b=open(path,O_RDONLY); if(b<0) return 5;
    struct stat before,after; if(fstat(a,&before))return 6;
    unsigned char *v=mmap(0,4096,PROT_READ|PROT_WRITE,MAP_SHARED,a,0);
    if(v==MAP_FAILED || v[0]!=19)return 7;
    if(unlink(path)){printf("UNLINK-OPEN FAIL unlink errno=%d\n",errno);return 8;}
    if(!stat(path,&after)||errno!=ENOENT||fstat(b,&after)||after.st_ino!=before.st_ino||after.st_nlink!=0)return 9;
    if(rmdir(argv[1])){printf("UNLINK-OPEN FAIL rmdir errno=%d\n",errno);return 10;}
    if(mkdir(argv[1],0700)){printf("UNLINK-OPEN FAIL recreate-dir errno=%d\n",errno);return 10;}
    int c=open(path,O_CREAT|O_EXCL|O_RDWR,0600);memset(data,71,sizeof(data));
    if(c<0||write(c,data,sizeof(data))!=sizeof(data)||fstat(c,&after)||after.st_ino==before.st_ino)return 11;
    v[0]=37;if(msync(v,4096,MS_SYNC)||munmap(v,4096)||close(a))return 12;
    unsigned char byte=0;if(read(b,&byte,1)!=1||byte!=37)return 13;
    if(lseek(c,0,SEEK_SET)||read(c,&byte,1)!=1||byte!=71)return 14;
    if(close(b)||close(c)||unlink(path)||rmdir(argv[1]))return 15;
    puts("UNLINK-OPEN PASS removed name and directory, preserved old handles/mapping, independent replacement");return 0;
}

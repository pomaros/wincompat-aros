/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <string.h>
#define P 4096
#define N (3*65536)
int main(void) {
 const char *path="/home/aros/shared-alias.bin";
 int f=open(path,O_CREAT|O_TRUNC|O_RDWR,0600);static unsigned char zero[N];
 if(f<0||write(f,zero,N)!=N)return 1;
 volatile unsigned char *a=mmap(0,65536+2*P,3,MAP_SHARED,f,P);
 volatile unsigned char *b=mmap(0,N,3,MAP_SHARED,f,0);
 int ro=open(path,O_RDONLY);if(ro<0)return 2;
 volatile unsigned char *c=mmap(0,N,PROT_READ,MAP_SHARED,ro,0);
 if(a==MAP_FAILED||b==MAP_FAILED||c==MAP_FAILED)return 3;
 a[31]=167;b[2*P+19]=90;
 if(b[P+31]!=167||c[P+31]!=167||a[P+19]!=90){puts("SHARED-ALIAS FAIL overlapping views");return 4;}
 pid_t child=fork();if(child<0)return 5;
 if(!child){a[9]=201;_exit(msync((void*)a,65536+2*P,MS_SYNC)!=0);}
 int st;if(waitpid(child,&st,0)!=child||!WIFEXITED(st)||WEXITSTATUS(st)||b[P+9]!=201||c[P+9]!=201)return 6;
 if(pwrite(f,"Z",1,3*P+7)!=1||a[2*P+7]!='Z'||c[3*P+7]!='Z')return 7;
 /* Replacing part of one view must not write the private replacement back. */
 void *replacement=mmap((void*)(a+P),P,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0);
 if(replacement!=(void*)(a+P))return 8;
 memset(replacement,0xcc,P);
 if(fsync(f)||c[2*P+19]!=90)return 9;
 if(munmap((void*)a,65536+2*P)||munmap((void*)b,N)||munmap((void*)c,N)||close(ro)||close(f))return 10;
 f=open(path,O_RDONLY);if(f<0||read(f,zero,N)!=N)return 11;
 if(zero[P+31]!=167||zero[2*P+19]!=90||zero[P+9]!=201||zero[3*P+7]!='Z')return 12;
 close(f);
 f=open(path,O_RDWR);a=mmap(0,N,3,MAP_SHARED,f,0);
 if(a==MAP_FAILED||ftruncate(f,0)||ftruncate(f,N))return 13;
 if(a[P+31]||a[2*P+19])return 14;
 a[3]=9;
 int trunc=open(path,O_RDWR|O_TRUNC);if(trunc<0||ftruncate(trunc,N)||a[3])return 15;
 close(trunc);munmap((void*)a,N);close(f);unlink(path);puts("SHARED-ALIAS PASS overlap readonly fork descriptor I/O replacement persistence truncate");return 0;
}

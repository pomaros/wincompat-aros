/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Verified small-message round trips between real processes. */
#define _POSIX_C_SOURCE 200809L
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <poll.h>
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static pid_t active=-1;
static void cleanup(void){if(active>0)kill(active,SIGKILL);}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"UNIX_ROUNDTRIP FAIL line=%d\n",__LINE__);exit(1);}}while(0)
static uint64_t now(void){struct timespec t;CHECK(clock_gettime(CLOCK_MONOTONIC,&t)==0);return (uint64_t)t.tv_sec*1000000+t.tv_nsec/1000;}
static int receive(int fd,void*data,size_t bytes){unsigned char*p=data;while(bytes){struct pollfd ready={.fd=fd,.events=POLLIN};if(poll(&ready,1,2000)!=1)return 0;ssize_t n=read(fd,p,bytes);if(n<=0)return 0;p+=n;bytes-=n;}return 1;}
static int transmit(int fd,const void*data,size_t bytes){const unsigned char*p=data;while(bytes){ssize_t n=write(fd,p,bytes);if(n<=0)return 0;p+=n;bytes-=n;}return 1;}
static void phase(int sockets){int p[2],r[2];if(sockets){CHECK(socketpair(AF_UNIX,SOCK_STREAM,0,p)==0);r[0]=p[0];r[1]=p[1];}else CHECK(pipe(p)==0&&pipe(r)==0);
 active=fork();CHECK(active>=0);if(!active){int input=sockets?p[1]:p[0],output=sockets?p[1]:r[1];close(sockets?p[0]:p[1]);if(!sockets)close(r[0]);for(unsigned i=0;i<128;i++){uint32_t packet[6];if(!receive(input,packet,sizeof(packet))||packet[0]!=i||!transmit(output,packet,sizeof(packet)))_exit(2);}close(input);if(output!=input)close(output);_exit(0);}
 int to=sockets?p[0]:p[1],from=sockets?p[0]:r[0];close(sockets?p[1]:p[0]);if(!sockets)close(r[1]);uint64_t start=now();for(unsigned i=0;i<128;i++){uint32_t sent[6]={i,0x10203040,0x89abcdef,~i,i^0xdeadbeef,0x12345678},got[6];CHECK(transmit(to,sent,sizeof(sent)));CHECK(receive(from,got,sizeof(got)));CHECK(!memcmp(sent,got,sizeof(sent)));}uint64_t elapsed=now()-start;close(to);if(from!=to)close(from);int status;CHECK(waitpid(active,&status,0)==active&&WIFEXITED(status)&&WEXITSTATUS(status)==0);active=-1;printf("UNIX_ROUNDTRIP mode=%s count=128 bytes=24 elapsed_us=%llu average_us=%llu child=0\n",sockets?"socket":"pipe",(unsigned long long)elapsed,(unsigned long long)(elapsed/128));}
int main(void){CHECK(atexit(cleanup)==0);phase(0);phase(1);puts("UNIX_ROUNDTRIP PASS");return 0;}

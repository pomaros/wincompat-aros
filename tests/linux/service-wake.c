/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <stdatomic.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#define WORKERS 8
#define ROUNDS 128
static int commands[WORKERS][2], replies[2];
static atomic_int ready, finished;
static void pause_ms(long ms) { struct timespec t={ms/1000,(ms%1000)*1000000};while(nanosleep(&t,&t)&&errno==EINTR) {} }
static int transfer(int fd, void *buffer, size_t size, int writing)
{
    unsigned char *p=buffer;
    while(size) {
        ssize_t n=writing ? write(fd,p,size) : read(fd,p,size);
        if(n<0&&errno==EINTR) continue;
        if(n<=0) return 1;
        p+=n;size-=(size_t)n;
    }
    return 0;
}
static void *worker(void *arg)
{
    unsigned id=(unsigned)(uintptr_t)arg;
    atomic_fetch_add(&ready,1);
    for(unsigned round=0;round<ROUNDS;++round) {
        unsigned char command[2];
        if(transfer(commands[id][0],command,2,0)||command[0]!=round||command[1]!=id||
           transfer(replies[1],command,2,1)) return (void *)1;
    }
    return NULL;
}
static void *watchdog(void *unused)
{
    (void)unused;
    for(unsigned i=0;i<120&&!atomic_load(&finished);++i) pause_ms(500);
    if(!atomic_load(&finished)) {
        static const char message[]="SERVICE_WAKE WATCHDOG\n";
        write(1,message,sizeof(message)-1);_exit(124);
    }
    return NULL;
}
int main(void)
{
    pthread_t threads[WORKERS],guard;
    if(pipe(replies)||pthread_create(&guard,NULL,watchdog,NULL)) return 1;
    for(unsigned i=0;i<WORKERS;++i)
        if(pipe(commands[i])||pthread_create(&threads[i],NULL,worker,(void *)(uintptr_t)i)) return 2;
    while(atomic_load(&ready)!=WORKERS) pause_ms(1);
    puts("SERVICE_WAKE HOLD workers=8 seconds=8");fflush(stdout);
    pause_ms(8000);
    for(unsigned round=0;round<ROUNDS;++round) {
        unsigned seen=0;
        for(unsigned i=0;i<WORKERS;++i) {
            unsigned char command[2]={(unsigned char)round,(unsigned char)i};
            if(transfer(commands[i][1],command,2,1)) return 3;
        }
        for(unsigned i=0;i<WORKERS;++i) {
            unsigned char ack[2];
            if(transfer(replies[0],ack,2,0)||ack[0]!=round||ack[1]>=WORKERS||(seen&(1u<<ack[1]))) return 4;
            seen|=1u<<ack[1];
        }
        if(seen!=(1u<<WORKERS)-1) return 5;
    }
    for(unsigned i=0;i<WORKERS;++i) {
        void *result;
        if(pthread_join(threads[i],&result)||result) return 6;
        close(commands[i][0]);close(commands[i][1]);
    }
    close(replies[0]);close(replies[1]);atomic_store(&finished,1);
    if(pthread_join(guard,NULL)) return 7;
    puts("SERVICE_WAKE PASS workers=8 rounds=128 replies=1024 joined=9");
    return 0;
}

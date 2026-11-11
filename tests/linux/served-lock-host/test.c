/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>
#include <sched.h>
static atomic_int job_posted, job_done, owner_released, contender_entered;
static atomic_int entrants, ready;
static int priority_case;
static _Thread_local int first;
static atomic_int worker_yields;
static void KrnSwitch(void) { if(!first) ++worker_yields; sched_yield(); }
static void host_jobs(unsigned wait_us);
#include "actual.inc"
static void host_jobs(unsigned wait_us)
{
    (void)wait_us;
    if(priority_case && atomic_load(&job_posted)) {
        atomic_store(&job_done,1);
        while(!atomic_load(&owner_released)) sched_yield();
        /* Let a queued handler compete while the first task is waiting. */
        usleep(20000);
    } else sched_yield();
}
static void *owner(void *unused)
{
    (void)unused;big_lock();atomic_store(&job_posted,1);
    while(!atomic_load(&job_done)) sched_yield();
    big_unlock();atomic_store(&owner_released,1);return NULL;
}
static void *contender(void *unused)
{
    (void)unused;atomic_store(&ready,1);big_lock();
    assert(!atomic_exchange(&entrants,1));
    atomic_store(&contender_entered,1);atomic_store(&entrants,0);
    big_unlock();return NULL;
}
static unsigned total;
static void *worker(void *unused)
{
    (void)unused;
    for(unsigned i=0;i<5000;++i) {
        big_lock();assert(!atomic_exchange(&entrants,1));
        ++total;atomic_store(&entrants,0);big_unlock();
    }
    return NULL;
}
int main(void)
{
    alarm(30);first=1;priority_case=1;
    for(unsigned i=0;i<20;++i) {
        pthread_t a,b;
        job_posted=job_done=owner_released=contender_entered=ready=0;
        assert(!pthread_create(&a,NULL,owner,NULL));
        while(!atomic_load(&job_posted)) sched_yield();
        assert(!pthread_create(&b,NULL,contender,NULL));
        while(!atomic_load(&ready)) sched_yield();
        big_lock_first();assert(!atomic_load(&contender_entered));
        big_unlock();pthread_join(a,NULL);pthread_join(b,NULL);
        assert(atomic_load(&contender_entered));
    }
    priority_case=0;
    pthread_t workers[8];
    for(unsigned i=0;i<8;++i) assert(!pthread_create(&workers[i],NULL,worker,NULL));
    for(unsigned i=0;i<5000;++i) {
        big_lock_first();assert(!atomic_exchange(&entrants,1));
        ++total;atomic_store(&entrants,0);big_unlock();
    }
    for(unsigned i=0;i<8;++i) pthread_join(workers[i],NULL);
    assert(total==45000);assert(!atomic_load(&worker_yields));
    puts("SERVED_LOCK HOST_PASS native-job priority20 ownership45000 ordinary_yields0");
    return 0;
}

/* cpubench: the same fixed work on 1, 2, 4 and 8 threads; wall time tells how many cores really run. */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static void *work(void *arg)
{
    uint64_t x=(uintptr_t)arg+0x9e3779b97f4a7c15ull, s=0;
    for(uint64_t i=0;i<400000000ull;++i){ x^=x<<13; x^=x>>7; x^=x<<17; s+=x; }
    return (void *)(uintptr_t)s;
}
int main(void)
{
    static const int counts[]={1,2,4,8};
    for(int k=0;k<4;++k){ int n=counts[k]; pthread_t t[8]; double t0=now();
        for(int i=0;i<n;++i) pthread_create(&t[i],NULL,work,(void *)(uintptr_t)(i+1));
        for(int i=0;i<n;++i) pthread_join(t[i],NULL);
        double dt=now()-t0; printf("CPUBENCH %d threads: %.2f s wall, %.2f s per thread-unit\n",n,dt,dt/n); fflush(stdout); }
    return 0;
}

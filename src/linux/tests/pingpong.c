/* pingpong: round trips between two threads over a pipe pair and over a mutex/condition, and bare system calls. */
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <sys/syscall.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static int a[2],b[2];
static void *echo(void *arg){ long n=(long)arg; char c; for(long i=0;i<n;++i){ if(read(a[0],&c,1)!=1)break; if(write(b[1],&c,1)!=1)break; } return 0; }
static pthread_mutex_t m=PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv=PTHREAD_COND_INITIALIZER; static int turn;
static void *cecho(void *arg){ long n=(long)arg; pthread_mutex_lock(&m); for(long i=0;i<n;++i){ while(turn!=1)pthread_cond_wait(&cv,&m); turn=0; pthread_cond_broadcast(&cv);} pthread_mutex_unlock(&m); return 0; }
int main(void)
{
    long n=3000; pthread_t t; char c='x';
    double t0=now(); for(long i=0;i<20000;++i) syscall(SYS_getppid); double t1=now();
    printf("PINGPONG bare call (getppid): %.1f us\n",(t1-t0)*1e6/20000); fflush(stdout);
    pipe(a); pipe(b); pthread_create(&t,NULL,echo,(void*)n);
    t0=now(); for(long i=0;i<n;++i){ write(a[1],&c,1); read(b[0],&c,1); } t1=now(); pthread_join(t,NULL);
    printf("PINGPONG pipe round trip: %.1f us (%ld trips)\n",(t1-t0)*1e6/n,n); fflush(stdout);
    pthread_create(&t,NULL,cecho,(void*)n);
    t0=now(); pthread_mutex_lock(&m); for(long i=0;i<n;++i){ turn=1; pthread_cond_broadcast(&cv); while(turn!=0)pthread_cond_wait(&cv,&m);} pthread_mutex_unlock(&m); t1=now(); pthread_join(t,NULL);
    printf("PINGPONG condition round trip: %.1f us (%ld trips)\n",(t1-t0)*1e6/n,n);
    return 0;
}

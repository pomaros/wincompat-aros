/* Two compute-bound threads for N seconds: the load a translated program puts on both CPUs. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static volatile int stop;
static void *spin(void *u) { volatile unsigned long x = 0; while (!stop) ++x; return u; }
int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 60, threads = argc > 2 ? atoi(argv[2]) : 2;
    pthread_t t[8];
    for (int i = 0; i < threads && i < 8; ++i) pthread_create(&t[i], NULL, spin, NULL);
    struct timespec s = {n, 0}; nanosleep(&s, NULL);
    stop = 1;
    for (int i = 0; i < threads && i < 8; ++i) pthread_join(t[i], NULL);
    puts("SPIN DONE");
    return 0;
}

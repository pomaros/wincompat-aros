/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <pthread.h>
#define mainCRTStartup wcon_mainCRTStartup
#include "../w-con/console.c"
#undef mainCRTStartup
static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static volatile unsigned calls;
static void initialize(void) { ++calls; }
void mainCRTStartup(void)
{
    pthread_mutexattr_t attr;
    pthread_mutex_t recursive;
    if (pthread_once(&once, initialize) || pthread_once(&once, initialize) || calls != 1) fail(60);
    if (pthread_mutex_lock(&mutex) || !mutex.initialized) fail(61);
    if (pthread_mutex_unlock(&mutex) || pthread_mutex_destroy(&mutex) || mutex.initialized) fail(62);
    if (pthread_mutexattr_init(&attr) || pthread_mutexattr_settype(&attr, 77) != 22) fail(63);
    if (pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE) || pthread_mutex_init(&recursive, &attr)) fail(64);
    if (pthread_mutex_lock(&recursive) || pthread_mutex_lock(&recursive)) fail(65);
    if (recursive.section.RecursionCount != 2) fail(66);
    if (pthread_mutex_unlock(&recursive) || pthread_mutex_unlock(&recursive)) fail(67);
    if (recursive.section.RecursionCount || pthread_mutex_destroy(&recursive)) fail(68);
    if (pthread_mutexattr_destroy(&attr)) fail(69);
    /* Original console output is reachable only after all adapter checks. */
    wcon_mainCRTStartup();
}

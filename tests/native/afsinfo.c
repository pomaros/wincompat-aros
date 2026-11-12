/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * afsinfo PATH: the counters of the AFS+ handler that serves PATH: calls,
 * device reads and writes, heap, read cache size, hits and misses. Run it
 * before and after a measurement to see what the measurement cost. */
#include <stdio.h>
#include <proto/dos.h>
#include <dos/dos.h>
#include "afsplus_client.h"

int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: afsinfo PATH\n"); return 5; }
    BPTR lock = Lock((CONST_STRPTR)argv[1], SHARED_LOCK);
    if (!lock) { printf("cannot lock %s\n", argv[1]); return 10; }
    struct AfsplusArosCounters c = { .struct_size = sizeof(c) };
    LONG error = afsplus_client_counters(afsplus_client_lock_port(lock), &c);
    UnLock(lock);
    if (error) { printf("counters: error %ld\n", (long)error); return 10; }
    printf("AFSINFO calls %llu failed %llu device_reads %llu device_writes %llu flushes %llu\n",
        (unsigned long long)c.calls, (unsigned long long)c.failed_calls, (unsigned long long)c.device_reads,
        (unsigned long long)c.device_writes, (unsigned long long)c.device_flushes);
    printf("AFSINFO heap %llu peak %llu cache_blocks %llu hits %llu misses %llu\n",
        (unsigned long long)c.heap_bytes, (unsigned long long)c.heap_peak_bytes, (unsigned long long)c.cache_blocks,
        (unsigned long long)c.cache_hits, (unsigned long long)c.cache_misses);
    return 0;
}

/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

/* Compare actual Windows UTC against a host-supplied interval, independent
 * of the guest clock used to implement Wine's relative waits. */
int main(int argc, char **argv)
{
    if (argc != 3) return 2;
    unsigned long long lower = strtoull(argv[1], NULL, 10);
    unsigned long long upper = strtoull(argv[2], NULL, 10);
    if (!lower || upper < lower) return 2;
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER ticks;
    ticks.LowPart = ft.dwLowDateTime;
    ticks.HighPart = ft.dwHighDateTime;
    unsigned long long unix_ms = (ticks.QuadPart - 116444736000000000ULL) / 10000;
    int okay = unix_ms >= lower && unix_ms <= upper;
    printf("WINDOWS_UTC unix_ms=%llu lower=%llu upper=%llu RESULT=%s\n",
           unix_ms, lower, upper, okay ? "PASS" : "FAIL");
    return okay ? 0 : 1;
}

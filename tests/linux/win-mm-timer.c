/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
static HANDLE done;
static volatile LONG callbacks;
static void CALLBACK tick(UINT timer, UINT message, DWORD_PTR user, DWORD_PTR a, DWORD_PTR b)
{
    (void)timer; (void)message; (void)user; (void)a; (void)b;
    if (InterlockedIncrement(&callbacks) >= 5) SetEvent(done);
}
int main(void)
{
    TIMECAPS caps = {0};
    MMRESULT caps_result = timeGetDevCaps(&caps, sizeof(caps));
    MMRESULT begin = timeBeginPeriod(1);
    done = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!done) return 2;
    ULONGLONG start = GetTickCount64();
    UINT timer = timeSetEvent(16, 1, tick, 0, TIME_PERIODIC|TIME_KILL_SYNCHRONOUS);
    DWORD wait = timer ? WaitForSingleObject(done, 5000) : WAIT_FAILED;
    MMRESULT killed = timer ? timeKillEvent(timer) : TIMERR_NOCANDO;
    MMRESULT end = timeEndPeriod(1);
    int ok = !caps_result && !begin && timer && wait == WAIT_OBJECT_0 &&
        callbacks >= 5 && !killed && !end;
    printf("MM_TIMER caps=%u min=%u max=%u begin=%u timer=%u wait=%lu callbacks=%ld kill=%u end=%u elapsed=%llu %s\n",
        caps_result, caps.wPeriodMin, caps.wPeriodMax, begin, timer, wait,
        callbacks, killed, end, (unsigned long long)(GetTickCount64()-start), ok ? "PASS" : "FAIL");
    CloseHandle(done);
    return !ok;
}

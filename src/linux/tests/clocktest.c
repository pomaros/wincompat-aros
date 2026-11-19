/* clocktest: do the Windows clocks and waits agree with the wall clock?
 * Each line gives, for a wait asked in milliseconds, what the system time, the tick
 * count, the performance counter and the processor's time stamp counter say it lasted. */
#include <windows.h>
#include <stdio.h>
#include <intrin.h>
static double ft_ms(void) { FILETIME f; GetSystemTimeAsFileTime(&f); return (((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime) / 10000.0; }
static double qpc_ms(void) { LARGE_INTEGER c, f; QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f); return c.QuadPart * 1000.0 / f.QuadPart; }
static void line(const char *what, int asked, double f0, ULONGLONG k0, double q0, unsigned long long r0)
{
    printf("CLOCKTEST %-22s asked %4d ms: system %7.1f tick %5llu qpc %7.1f tsc %llu\n", what, asked, ft_ms() - f0,
        GetTickCount64() - k0, qpc_ms() - q0, (unsigned long long)(__rdtsc() - r0));
    fflush(stdout);
}
#define BEGIN double f0 = ft_ms(), q0 = qpc_ms(); ULONGLONG k0 = GetTickCount64(); unsigned long long r0 = __rdtsc()
int wmain(void)
{
    HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL), tm = CreateWaitableTimerW(NULL, TRUE, NULL);
    LARGE_INTEGER due;
    static const int waits[] = { 10, 100, 1000 };
    for (int i = 0; i < 3; ++i) {
        { BEGIN; Sleep(waits[i]); line("Sleep", waits[i], f0, k0, q0, r0); }
        { BEGIN; WaitForSingleObject(ev, waits[i]); line("WaitForSingleObject", waits[i], f0, k0, q0, r0); }
        { BEGIN; MsgWaitForMultipleObjects(1, &ev, FALSE, waits[i], QS_ALLINPUT); line("MsgWaitForMultiple", waits[i], f0, k0, q0, r0); }
        { BEGIN; due.QuadPart = -10000LL * waits[i]; SetWaitableTimer(tm, &due, 0, NULL, NULL, FALSE); WaitForSingleObject(tm, INFINITE); line("waitable timer", waits[i], f0, k0, q0, r0); }
    }
    { BEGIN; UINT_PTR id = SetTimer(NULL, 0, 200, NULL); MSG m; int n = 0; while (n < 5 && GetMessageW(&m, NULL, 0, 0)) if (m.message == WM_TIMER) ++n; KillTimer(NULL, id); line("5 x SetTimer(200)", 1000, f0, k0, q0, r0); }
    { BEGIN; volatile unsigned x = 0; for (unsigned i = 0; i < 200000000u; ++i) x += i; line("200M additions", 0, f0, k0, q0, r0); }
    return 0;
}

/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Pinned Qt5.15 x86 MSVC QElapsedTimer ABI, without a GUI/event loop. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
typedef void (__attribute__((thiscall)) *action_fn)(void*);
typedef int64_t (__attribute__((thiscall)) *elapsed_fn)(const void*);
static void report(const char *s){DWORD wrote;HANDLE f=CreateFileW(L"C:\\cef-probe\\qt-clock.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);if(f!=INVALID_HANDLE_VALUE){WriteFile(f,s,(DWORD)strlen(s),&wrote,NULL);CloseHandle(f);}fputs(s,stdout);fflush(stdout);}
int main(void){
 report("QT_CLOCK entered\r\n");HMODULE core=LoadLibraryW(L"Qt5Core.dll");if(!core){printf("QT_CLOCK load_error=%lu\n",GetLastError());return 2;}
 action_fn construct=(action_fn)GetProcAddress(core,"??0QElapsedTimer@@QAE@XZ"),start=(action_fn)GetProcAddress(core,"?start@QElapsedTimer@@QAEXXZ");
 elapsed_fn elapsed=(elapsed_fn)GetProcAddress(core,"?elapsed@QElapsedTimer@@QBE_JXZ"),nsecs=(elapsed_fn)GetProcAddress(core,"?nsecsElapsed@QElapsedTimer@@QBE_JXZ");
 if(!construct||!start||!elapsed||!nsecs){FreeLibrary(core);return 3;}
 /* QElapsedTimer has exactly two qint64 members in the pinned public header. */
 int64_t timer[2];construct(timer);LARGE_INTEGER f,a,b;BOOL frequency=QueryPerformanceFrequency(&f),first=QueryPerformanceCounter(&a);ULONGLONG begin=GetTickCount64();start(timer);
 report("QT_CLOCK loaded, sampling Sleep(1000)\r\n");Sleep(1000);
 BOOL second=QueryPerformanceCounter(&b);int64_t ms=elapsed(timer),ns=nsecs(timer);ULONGLONG ticks=GetTickCount64()-begin;
 char text[512];int result=frequency&&first&&second&&f.QuadPart>0&&b.QuadPart>a.QuadPart&&ticks>=500&&ticks<10000&&ms>=500&&ms<10000&&ns>=500000000&&ns<10000000000LL?0:4;
 snprintf(text,sizeof(text),"QT_CLOCK frequency=%lld qpc_delta=%lld ticks_ms=%llu qt_ms=%lld qt_ns=%lld raw=%lld,%lld result=%d\r\n",(long long)f.QuadPart,(long long)(b.QuadPart-a.QuadPart),(unsigned long long)ticks,(long long)ms,(long long)ns,(long long)timer[0],(long long)timer[1],result);report(text);FreeLibrary(core);return result;
}

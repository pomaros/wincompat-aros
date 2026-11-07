/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Keep one Wine session alive for bounded, sequential diagnostic runs. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define REQUEST L"C:\\cef-probe\\request.txt"
#define LOGFILE L"C:\\cef-probe\\runner.log"
#define LIMIT_MS (20*60*1000)

static void report(const char *fmt,...)
{
    char text[512];va_list args;DWORD wrote;
    int prefix=snprintf(text,sizeof(text),"t=%llu ",(unsigned long long)GetTickCount64());
    if (prefix<0 || (size_t)prefix>=sizeof(text)) return;
    va_start(args,fmt);int n=vsnprintf(text+prefix,sizeof(text)-prefix,fmt,args);va_end(args);
    if (n<0) return;
    n+=prefix;
    if ((size_t)n>=sizeof(text)) n=sizeof(text)-1;
    HANDLE f=CreateFileW(LOGFILE,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
        NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f!=INVALID_HANDLE_VALUE) {WriteFile(f,text,n,&wrote,NULL);CloseHandle(f);}
}

/* A complete request is ID\nCOMMAND\nEND\n. Partial live transfers are ignored. */
static DWORD request(WCHAR *command,size_t capacity,DWORD previous)
{
    char text[4096],*separator,*end,*number_end;DWORD got=0;
    HANDLE f=CreateFileW(REQUEST,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) return 0;
    DWORD size=GetFileSize(f,NULL);
    BOOL ok=size<sizeof(text) && ReadFile(f,text,size,&got,NULL);
    CloseHandle(f);
    if (!ok || got!=size || size<8 || memchr(text,0,size)) return 0;
    text[size]=0;
    separator=strchr(text,'\n');
    if (!separator) return 0;
    *separator=0;
    unsigned long id=strtoul(text,&number_end,10);
    if (number_end==text || *number_end || !id || id>0x7fffffff || id<=previous) return 0;
    for (char *digit=text;*digit;++digit) if (*digit<'0' || *digit>'9') return 0;
    end=strstr(separator+1,"\nEND\n");
    if (!end || end[5] || end==separator+1) return 0;
    *end=0;
    if (strchr(separator+1,'\n') || strchr(separator+1,'\r')) return 0;
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,separator+1,-1,command,(int)capacity)) return 0;
    return (DWORD)id;
}

int main(void)
{
    WCHAR command[4096];DWORD previous=0,limit_ms=LIMIT_MS;PROCESS_INFORMATION child={0};
    char duration[16];DWORD length=GetEnvironmentVariableA("WIN_PROBE_RUN_SECONDS",duration,sizeof(duration));
    if (length) {
        char *end;unsigned long seconds=length<sizeof(duration) ? strtoul(duration,&end,10) : 0;
        if (seconds<60 || seconds>3600 || *end) {report("INVALID_RUN_SECONDS\r\n");return 8;}
        limit_ms=1000*seconds;
    }
    ULONGLONG deadline=GetTickCount64()+limit_ms;
    CreateDirectoryW(L"C:\\cef-probe",NULL);
    report("READY pid=%lu limit_ms=%lu\r\n",GetCurrentProcessId(),limit_ms);
    while (GetTickCount64()<deadline) {
        if (child.hProcess) {
            DWORD wait=WaitForSingleObject(child.hProcess,250);
            if (wait==WAIT_TIMEOUT) continue;
            DWORD status=0;
            if (wait==WAIT_OBJECT_0 && GetExitCodeProcess(child.hProcess,&status))
                report("EXIT job=%lu pid=%lu code=%lu\r\n",previous,child.dwProcessId,status);
            else report("WAIT_FAILED job=%lu error=%lu\r\n",previous,GetLastError());
            CloseHandle(child.hProcess);CloseHandle(child.hThread);ZeroMemory(&child,sizeof(child));
        }
        DWORD id=request(command,sizeof(command)/sizeof(*command),previous);
        if (!id) {Sleep(250);continue;}
        previous=id;
        if (!wcscmp(command,L"QUIT")) {report("QUIT job=%lu\r\n",id);return 0;}
        STARTUPINFOW startup={0};startup.cb=sizeof(startup);
        if (CreateProcessW(NULL,command,NULL,NULL,TRUE,0,NULL,NULL,&startup,&child))
            report("START job=%lu pid=%lu\r\n",id,child.dwProcessId);
        else {report("START_FAILED job=%lu error=%lu\r\n",id,GetLastError());ZeroMemory(&child,sizeof(child));}
    }
    if (child.hProcess) {
        report("DEADLINE job=%lu pid=%lu\r\n",previous,child.dwProcessId);
        TerminateProcess(child.hProcess,124);WaitForSingleObject(child.hProcess,3000);
        CloseHandle(child.hProcess);CloseHandle(child.hThread);
    }
    report("DEADLINE_EXIT\r\n");return 124;
}

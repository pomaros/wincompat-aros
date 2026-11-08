/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Keep one Wine session alive for bounded, sequential diagnostic runs. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define REQUEST L"C:\\cef-probe\\request.txt"
#define AUX_REQUEST L"C:\\cef-probe\\aux-request.txt"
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
static DWORD request(const WCHAR *path,WCHAR *command,size_t capacity,DWORD previous)
{
    char text[4096],*separator,*end,*number_end;DWORD got=0;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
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

static void close_child(PROCESS_INFORMATION *child,int stop)
{
    if (!child->hProcess) return;
    if (stop && WaitForSingleObject(child->hProcess,0)!=WAIT_OBJECT_0) {
        TerminateProcess(child->hProcess,124);WaitForSingleObject(child->hProcess,3000);
    }
    CloseHandle(child->hProcess);CloseHandle(child->hThread);
    ZeroMemory(child,sizeof(*child));
}

/* Act inside the already initialized runner: starting a second Windows tool
 * to stop a stalled application can itself wait on application initialization. */
static void terminate_request(DWORD job,const WCHAR *command)
{
    WCHAR *end;unsigned long pid=wcstoul(command+10,&end,10);
    if (!pid || *end || pid==GetCurrentProcessId()) {
        report("AUX_TERMINATE_REFUSED job=%lu\r\n",job);return;
    }
    HANDLE process=OpenProcess(PROCESS_TERMINATE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,(DWORD)pid);
    if (!process) {report("AUX_TERMINATE_FAILED job=%lu pid=%lu error=%lu\r\n",job,pid,GetLastError());return;}
    WCHAR path[1024];DWORD size=sizeof(path)/sizeof(*path);
    if (!QueryFullProcessImageNameW(process,0,path,&size)) {
        DWORD error=GetLastError();CloseHandle(process);
        report("AUX_TERMINATE_FAILED job=%lu pid=%lu error=%lu\r\n",job,pid,error);return;
    }
    BOOL okay=TerminateProcess(process,125);DWORD error=okay?0:GetLastError();CloseHandle(process);
    report("AUX_TERMINATE job=%lu pid=%lu result=%d error=%lu path=%ls\r\n",job,pid,okay,error,path);
}

int main(void)
{
    WCHAR command[4096];DWORD previous=0,limit_ms=LIMIT_MS;PROCESS_INFORMATION child={0};
    PROCESS_INFORMATION aux={0};DWORD aux_previous=0;ULONGLONG aux_deadline=0,aux_poll_at=0;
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
            if (wait!=WAIT_TIMEOUT) {
                DWORD status=0;
                if (wait==WAIT_OBJECT_0 && GetExitCodeProcess(child.hProcess,&status))
                    report("EXIT job=%lu pid=%lu code=%lu\r\n",previous,child.dwProcessId,status);
                else report("WAIT_FAILED job=%lu error=%lu\r\n",previous,GetLastError());
                close_child(&child,wait!=WAIT_OBJECT_0);
            }
        }
        if (aux.hProcess) {
            DWORD wait=WaitForSingleObject(aux.hProcess,0),status;
            if (wait==WAIT_OBJECT_0 && GetExitCodeProcess(aux.hProcess,&status)) {
                report("AUX_EXIT job=%lu pid=%lu code=%lu\r\n",aux_previous,aux.dwProcessId,status);
                close_child(&aux,0);
            } else if (wait!=WAIT_TIMEOUT || GetTickCount64()>=aux_deadline) {
                report("AUX_STOP job=%lu pid=%lu wait=%lu\r\n",aux_previous,aux.dwProcessId,wait);
                close_child(&aux,1);
            }
        }
        if (!aux.hProcess && GetTickCount64()>=aux_poll_at) {
            aux_poll_at=GetTickCount64()+1000;
            DWORD id=request(AUX_REQUEST,command,sizeof(command)/sizeof(*command),aux_previous);
            if (id) {
                aux_previous=id;STARTUPINFOW startup={0};startup.cb=sizeof(startup);
                if (!wcsncmp(command,L"TERMINATE ",10)) {terminate_request(id,command);continue;}
                if (CreateProcessW(NULL,command,NULL,NULL,TRUE,0,NULL,NULL,&startup,&aux)) {
                    aux_deadline=GetTickCount64()+180000;
                    report("AUX_START job=%lu pid=%lu\r\n",id,aux.dwProcessId);
                } else {
                    report("AUX_START_FAILED job=%lu error=%lu\r\n",id,GetLastError());
                    ZeroMemory(&aux,sizeof(aux));
                }
            }
        }
        if (child.hProcess) continue;
        DWORD id=request(REQUEST,command,sizeof(command)/sizeof(*command),previous);
        if (!id) {Sleep(250);continue;}
        previous=id;
        if (!wcscmp(command,L"QUIT")) {close_child(&aux,1);report("QUIT job=%lu\r\n",id);return 0;}
        STARTUPINFOW startup={0};startup.cb=sizeof(startup);
        if (CreateProcessW(NULL,command,NULL,NULL,TRUE,0,NULL,NULL,&startup,&child))
            report("START job=%lu pid=%lu\r\n",id,child.dwProcessId);
        else {report("START_FAILED job=%lu error=%lu\r\n",id,GetLastError());ZeroMemory(&child,sizeof(child));}
    }
    if (child.hProcess) {
        report("DEADLINE job=%lu pid=%lu\r\n",previous,child.dwProcessId);
        close_child(&child,1);
    }
    close_child(&aux,1);
    report("DEADLINE_EXIT\r\n");return 124;
}

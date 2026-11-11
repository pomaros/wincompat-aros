/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Check diagnostic job-tree cleanup without terminating unrelated processes. */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

static BOOL spawn(const WCHAR *mode,const WCHAR *event,DWORD flags,PROCESS_INFORMATION *child)
{
    WCHAR path[MAX_PATH],command[1024];STARTUPINFOW startup={0};startup.cb=sizeof(startup);
    if (!GetModuleFileNameW(NULL,path,MAX_PATH)) return FALSE;
    _snwprintf(command,1024,L"\"%ls\" %ls %ls",path,mode,event?event:L"");
    return CreateProcessW(NULL,command,NULL,NULL,TRUE,flags,NULL,NULL,&startup,child);
}

int wmain(int argc,WCHAR **argv)
{
    if (argc>=2) {
        if (!wcscmp(argv[1],L"--child") && argc==3) {
            PROCESS_INFORMATION leaf={0};
            HANDLE nested=CreateJobObjectW(NULL,NULL);
            if (!nested || !spawn(L"--leaf",argv[2],CREATE_SUSPENDED,&leaf)) return 20;
            if (!AssignProcessToJobObject(nested,leaf.hProcess) || ResumeThread(leaf.hThread)==(DWORD)-1)
                return 25;
            CloseHandle(leaf.hThread);CloseHandle(leaf.hProcess);
        } else if (!wcscmp(argv[1],L"--leaf") && argc==3) {
            HANDLE event=OpenEventW(EVENT_MODIFY_STATE,FALSE,argv[2]);
            if (!event) return 21;
            BOOL okay=SetEvent(event);CloseHandle(event);if (!okay) return 22;
        } else if (wcscmp(argv[1],L"--outside")) return 23;
        Sleep(60000);return 24;
    }
    int result=1;const char *stage="setup";
    HANDLE job=NULL,event=NULL,descendants[16]={0};DWORD count=0;
    PROCESS_INFORMATION child={0},outside={0};WCHAR name[128];
    _snwprintf(name,128,L"Local\\AROS-Job-%lu-%llu",GetCurrentProcessId(),
               (unsigned long long)GetTickCount64());
    event=CreateEventW(NULL,TRUE,FALSE,name);
    job=CreateJobObjectW(NULL,NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!event || !job || !SetInformationJobObject(job,JobObjectExtendedLimitInformation,
                                                  &limits,sizeof(limits))) goto done;
    stage="spawn";
    if (!spawn(L"--outside",NULL,0,&outside) ||
        !spawn(L"--child",name,CREATE_SUSPENDED,&child)) goto done;
    stage="assign";
    if (!AssignProcessToJobObject(job,child.hProcess) || ResumeThread(child.hThread)==(DWORD)-1) goto done;
    stage="leaf_ready";
    if (WaitForSingleObject(event,15000)!=WAIT_OBJECT_0) goto done;
    union {
        JOBOBJECT_BASIC_PROCESS_ID_LIST list;
        BYTE bytes[sizeof(JOBOBJECT_BASIC_PROCESS_ID_LIST)+16*sizeof(ULONG_PTR)];
    } ids;
    stage="query_tree";
    if (!QueryInformationJobObject(job,JobObjectBasicProcessIdList,&ids,sizeof(ids),NULL)) goto done;
    count=ids.list.NumberOfProcessIdsInList;
    if (count<2 || count>16 || count!=ids.list.NumberOfAssignedProcesses) {count=0;goto done;}
    stage="open_descendants";
    for (DWORD i=0;i<count;++i) {
        DWORD pid=(DWORD)ids.list.ProcessIdList[i];
        if (pid==outside.dwProcessId || pid==GetCurrentProcessId()) goto done;
        descendants[i]=OpenProcess(SYNCHRONIZE,FALSE,pid);
        if (!descendants[i]) goto done;
    }
    /* Closing the last non-inherited handle must stop the whole descendant tree. */
    stage="close_job";
    CloseHandle(job);job=NULL;
    if (WaitForMultipleObjects(count,descendants,TRUE,5000)!=WAIT_OBJECT_0) goto done;
    stage="unrelated_survives";
    if (WaitForSingleObject(outside.hProcess,0)!=WAIT_TIMEOUT) goto done;
    printf("JOB_RUNDOWN PASS descendants=%lu unrelated_alive=1\n",count);result=0;
done:
    if (result) printf("JOB_RUNDOWN FAIL stage=%s error=%lu descendants=%lu\n",stage,GetLastError(),count);
    if (job) CloseHandle(job);
    for (DWORD i=0;i<count;++i) if (descendants[i]) CloseHandle(descendants[i]);
    PROCESS_INFORMATION *owned[]={&child,&outside};
    for (unsigned i=0;i<2;++i) if (owned[i]->hProcess) {
        if (WaitForSingleObject(owned[i]->hProcess,0)==WAIT_TIMEOUT) {
            TerminateProcess(owned[i]->hProcess,124);WaitForSingleObject(owned[i]->hProcess,3000);
        }
        CloseHandle(owned[i]->hThread);CloseHandle(owned[i]->hProcess);
    }
    if (event) CloseHandle(event);
    return result;
}

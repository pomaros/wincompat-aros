/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Identify CEF process roles without retaining complete command lines. */
#include <windows.h>
#include <winternl.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <wchar.h>
typedef NTSTATUS (WINAPI *query_fn)(HANDLE,PROCESSINFOCLASS,PVOID,ULONG,PULONG);
typedef HRESULT (WINAPI *description_fn)(HANDLE,PWSTR *);
int main(void)
{
    query_fn query=(query_fn)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryInformationProcess");
    description_fn description=(description_fn)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetThreadDescription");
    if (!query || !description) return 2;
    HANDLE processes=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    HANDLE threads=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    if (processes==INVALID_HANDLE_VALUE || threads==INVALID_HANDLE_VALUE) return 3;
    PROCESSENTRY32W p={0};p.dwSize=sizeof(p);unsigned count=0;
    for (BOOL more=Process32FirstW(processes,&p);more;more=Process32NextW(processes,&p)) {
        if (_wcsicmp(p.szExeFile,L"Battle.net.exe")) continue;
        HANDLE process=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,p.th32ProcessID);
        PROCESS_BASIC_INFORMATION info={0};PEB peb={0};RTL_USER_PROCESS_PARAMETERS parameters={0};
        WCHAR command[8192]={0};SIZE_T got;
        BOOL okay=process && !query(process,ProcessBasicInformation,&info,sizeof(info),NULL) &&
            ReadProcessMemory(process,info.PebBaseAddress,&peb,sizeof(peb),&got) && got==sizeof(peb) &&
            ReadProcessMemory(process,peb.ProcessParameters,&parameters,sizeof(parameters),&got) && got==sizeof(parameters) &&
            parameters.CommandLine.Length<sizeof(command) && !(parameters.CommandLine.Length&1) &&
            ReadProcessMemory(process,parameters.CommandLine.Buffer,command,parameters.CommandLine.Length,&got) && got==parameters.CommandLine.Length;
        if (process) CloseHandle(process);
        if (!okay) {printf("CEF_ROLE pid=%lu query_failed error=%lu\n",p.th32ProcessID,GetLastError());continue;}
        const WCHAR *role=wcsstr(command,L"--type=");
        const char *kind=!role?"browser":!wcsncmp(role+7,L"renderer",8)?"renderer":!wcsncmp(role+7,L"utility",7)?"utility":"other";
        const WCHAR *client=wcsstr(command,L"--renderer-client-id=");
        unsigned long client_id=client?wcstoul(client+21,NULL,10):0;
        printf("CEF_ROLE pid=%lu role=%s renderer_client_id=%lu\n",p.th32ProcessID,kind,client_id);
        THREADENTRY32 e={0};e.dwSize=sizeof(e);
        for (BOOL next=Thread32First(threads,&e);next;next=Thread32Next(threads,&e)) {
            if (e.th32OwnerProcessID!=p.th32ProcessID) continue;
            HANDLE thread=OpenThread(THREAD_QUERY_INFORMATION,FALSE,e.th32ThreadID);
            PWSTR name=NULL;
            if (thread && SUCCEEDED(description(thread,&name)) && name &&
                (!wcscmp(name,L"CrRendererMain") || !wcscmp(name,L"CrBrowserMain") || !wcscmp(name,L"Chrome_IOThread")))
                printf("CEF_ROLE_THREAD pid=%lu tid=%lu name=%ls\n",p.th32ProcessID,e.th32ThreadID,name);
            if (name) LocalFree(name);
            if (thread) CloseHandle(thread);
        }
        ++count;
    }
    CloseHandle(threads);CloseHandle(processes);
    printf("CEF_ROLE DONE processes=%u\n",count);return count?0:4;
}

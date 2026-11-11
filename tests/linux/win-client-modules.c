/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Locate the real client's loaded libraries without changing its memory. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>
int main(void)
{
    DeleteFileW(L"C:\\cef-probe\\client-modules.txt");
    ULONGLONG end=GetTickCount64()+55000;
    int first=1;ULONGLONG progress=0;
    do {
        HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if(snapshot==INVALID_HANDLE_VALUE){printf("CLIENT_MODULES process_snapshot_error=%lu\n",GetLastError());return 2;}
        PROCESSENTRY32W process={0};process.dwSize=sizeof(process);
        BOOL more=Process32FirstW(snapshot,&process);
        while(more){
            if(first)printf("CLIENT_PROCESS pid=%lu name=%ls\n",process.th32ProcessID,process.szExeFile);
            if(!_wcsicmp(process.szExeFile,L"Battle.net.exe")){
                HANDLE modules=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,process.th32ProcessID);
                if(modules!=INVALID_HANDLE_VALUE){
                    MODULEENTRY32W entry={0};entry.dwSize=sizeof(entry);uintptr_t battle=0,cef=0,qt=0;
                    for(BOOL okay=Module32FirstW(modules,&entry);okay;okay=Module32NextW(modules,&entry)){
                        if(!_wcsicmp(entry.szModule,L"battle.net.dll"))battle=(uintptr_t)entry.modBaseAddr;
                        if(!_wcsicmp(entry.szModule,L"libcef.dll"))cef=(uintptr_t)entry.modBaseAddr;
                        if(!_wcsicmp(entry.szModule,L"Qt5Core.dll"))qt=(uintptr_t)entry.modBaseAddr;
                    }
                    CloseHandle(modules);
                    if(GetTickCount64()>=progress){
                        printf("CLIENT_SCAN pid=%lu battle=%lx cef=%lx\n",process.th32ProcessID,(unsigned long)battle,(unsigned long)cef);
                        fflush(stdout);progress=GetTickCount64()+5000;
                    }
                    if(battle&&cef){
                        char text[256];unsigned short magic=0;SIZE_T got=0;
                        HANDLE target=OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ,FALSE,process.th32ProcessID);
                        BOOL readable=target && ReadProcessMemory(target,(void*)battle,&magic,sizeof(magic),&got) && got==sizeof(magic) && magic==0x5a4d;
                        DWORD error=readable?0:GetLastError();
                        if (target && qt) {
                            unsigned char a[6], b[6]; SIZE_T na=0, nb=0;
                            BOOL okay=ReadProcessMemory(target,(void*)(qt+0x1df5f2),a,sizeof(a),&na)
                                && ReadProcessMemory(target,(void*)(qt+0x1df63a),b,sizeof(b),&nb)
                                && na==sizeof(a) && nb==sizeof(b);
                            if (okay) {
                                printf("CLIENT_QT_LOADED pid=%lu base=%lx timer_branches=",process.th32ProcessID,(unsigned long)qt);
                                for (unsigned i=0;i<sizeof(a);++i) printf("%02x",a[i]);
                                putchar('/');
                                for (unsigned i=0;i<sizeof(b);++i) printf("%02x",b[i]);
                                puts(" (offsets apply only to the pinned vendor build)");
                            } else printf("CLIENT_QT_LOADED read_error=%lu\n",GetLastError());
                        }
                        if(target)CloseHandle(target);
                        int size=snprintf(text,sizeof(text),"CLIENT_MODULES pid=%lu battle=%lx cef=%lx mz_read=%d read_error=%lu\r\n",process.th32ProcessID,(unsigned long)battle,(unsigned long)cef,readable,error);
                        HANDLE out=CreateFileW(L"C:\\cef-probe\\client-modules.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);
                        DWORD wrote=0;BOOL saved=out!=INVALID_HANDLE_VALUE && WriteFile(out,text,size,&wrote,NULL) && wrote==(DWORD)size;
                        if(out!=INVALID_HANDLE_VALUE)CloseHandle(out);CloseHandle(snapshot);
                        fputs(text,stdout);return saved?0:3;
                    }
                } else {printf("CLIENT_SCAN module_error=%lu pid=%lu\n",GetLastError(),process.th32ProcessID);fflush(stdout);}
            }
            more=Process32NextW(snapshot,&process);
        }
        CloseHandle(snapshot);first=0;fflush(stdout);Sleep(250);
    }while(GetTickCount64()<end);
    puts("CLIENT_MODULES not_ready");return 4;
}

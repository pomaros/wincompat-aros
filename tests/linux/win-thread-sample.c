/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Diagnostic i386 thread samples. Stack words are candidates, not unwound frames. */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>

static MODULEENTRY32W modules[512];
static unsigned module_count;
static void address(DWORD value)
{
    for (unsigned i=0;i<module_count;++i) {
        DWORD base=(DWORD)(ULONG_PTR)modules[i].modBaseAddr;
        if (value>=base && value-base<modules[i].modBaseSize) {
            printf(" %ls+%lx",modules[i].szModule,value-base); return;
        }
    }
    printf(" %08lx",value);
}
int main(int argc,char **argv)
{
    if(argc!=4) return 2;
    DWORD pid=strtoul(argv[1],NULL,0),tid=strtoul(argv[2],NULL,0);
    unsigned rounds=strtoul(argv[3],NULL,0);
    if((!pid && !tid) || !rounds || rounds>32) return 2;
    if(!pid) {
        HANDLE owner=OpenThread(THREAD_QUERY_INFORMATION,FALSE,tid);
        if(!owner) return 3;
        pid=GetProcessIdOfThread(owner);CloseHandle(owner);
        if(!pid) return 3;
        printf("THREAD_SAMPLE owner tid=%lu pid=%lu\n",tid,pid);
    }
    HANDLE process=OpenProcess(PROCESS_VM_READ|PROCESS_QUERY_INFORMATION,FALSE,pid);
    if(!process) return 3;
    DWORD tids[256];unsigned count=0;
    if(tid) tids[count++]=tid;
    else {
        HANDLE threads=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
        if(threads==INVALID_HANDLE_VALUE) return 4;
        THREADENTRY32 e={0};e.dwSize=sizeof(e);
        for(BOOL more=Thread32First(threads,&e);more;more=Thread32Next(threads,&e))
            if(e.th32OwnerProcessID==pid) {
                if(count==256) {CloseHandle(threads);CloseHandle(process);return 4;}
                tids[count++]=e.th32ThreadID;
            }
        CloseHandle(threads);
    }
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
    if(snap==INVALID_HANDLE_VALUE) return 5;
    MODULEENTRY32W entry={0};entry.dwSize=sizeof(entry);
    for(BOOL more=Module32FirstW(snap,&entry);more && module_count<512;more=Module32NextW(snap,&entry))
        modules[module_count++]=entry;
    CloseHandle(snap);
    typedef HRESULT (WINAPI *description_fn)(HANDLE,PWSTR *);
    description_fn description=(description_fn)(void *)GetProcAddress(
        GetModuleHandleW(L"kernel32.dll"),"GetThreadDescription");
    for(unsigned index=0;index<count;++index) {
      tid=tids[index];
      HANDLE thread=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_QUERY_INFORMATION,FALSE,tid);
      if(!thread) {printf("THREAD_SAMPLE unavailable tid=%lu error=%lu\n",tid,GetLastError());continue;}
      if(GetProcessIdOfThread(thread)!=pid) {CloseHandle(thread);return 4;}
      if(description) {
          PWSTR name=NULL;
          HRESULT hr=description(thread,&name);
          if(SUCCEEDED(hr) && name) {
              printf("THREAD_SAMPLE name tid=%lu value=%ls\n",tid,name);
              LocalFree(name);
          } else printf("THREAD_SAMPLE name tid=%lu error=%lx\n",tid,(unsigned long)hr);
      }
      for(unsigned n=0;n<rounds;++n) {
        CONTEXT c={0};c.ContextFlags=CONTEXT_CONTROL;
        DWORD words[512]={0};SIZE_T bytes=0;
        ULONGLONG start=GetTickCount64();
        printf("THREAD_SAMPLE begin pid=%lu tid=%lu round=%u\n",pid,tid,n);fflush(stdout);
        DWORD previous=SuspendThread(thread);
        if(previous==(DWORD)-1) return 6;
        BOOL context_ok=GetThreadContext(thread,&c);
        DWORD context_error=context_ok?0:GetLastError();
        /* Bound the larger stack capture at the committed region's end. */
        MEMORY_BASIC_INFORMATION region={0};SIZE_T wanted=0;
        if(context_ok && VirtualQueryEx(process,(void*)(ULONG_PTR)c.Esp,&region,sizeof(region))==sizeof(region) &&
            region.State==MEM_COMMIT && c.Esp>=(uintptr_t)region.BaseAddress &&
            c.Esp-(uintptr_t)region.BaseAddress<region.RegionSize) {
            SIZE_T available=region.RegionSize-(c.Esp-(uintptr_t)region.BaseAddress);
            wanted=available<sizeof(words)?available:sizeof(words);
        }
        BOOL read_ok=wanted && ReadProcessMemory(process,(void*)(ULONG_PTR)c.Esp,words,wanted,&bytes);
        /* Resume before formatting or output: neither can strand the target. */
        DWORD resumed=ResumeThread(thread);
        ULONGLONG elapsed=GetTickCount64()-start;
        printf("THREAD_SAMPLE end tid=%lu round=%u ms=%llu previous=%lu resumed=%lu context=%d error=%lu stack=%d bytes=%lu pc=",
               tid,n,elapsed,previous,resumed,context_ok,context_error,read_ok,bytes);
        address(c.Eip);printf(" sp=%08lx bp=%08lx candidates=",c.Esp,c.Ebp);
        if(read_ok) for(unsigned w=0;w<bytes/sizeof(DWORD);++w)
            for(unsigned i=0;i<module_count;++i) {
                DWORD base=(DWORD)(ULONG_PTR)modules[i].modBaseAddr;
                if(words[w]>=base && words[w]-base<modules[i].modBaseSize) {
                    printf(" [%u]",w);address(words[w]);break;
                }
            }
        printf(" frame_chain=");
        DWORD frame=c.Ebp;
        for(unsigned depth=0;read_ok && depth<64 && frame>=c.Esp;depth++) {
            SIZE_T offset=(SIZE_T)(frame-c.Esp);
            if(offset>bytes || bytes-offset<2*sizeof(DWORD) || offset%sizeof(DWORD)) break;
            DWORD *pair=(DWORD*)((unsigned char*)words+offset);
            printf(" {%08lx:",frame);address(pair[1]);
            if(bytes-offset>=6*sizeof(DWORD))
                printf(" slots=%08lx/%08lx/%08lx/%08lx",pair[2],pair[3],pair[4],pair[5]);
            putchar('}');
            if(pair[0]<=frame) break;
            frame=pair[0];
        }
        puts("");fflush(stdout);
        if(resumed==(DWORD)-1 || resumed!=previous+1 || !context_ok) return 7;
        if(n+1<rounds) Sleep(500);
      }
      CloseHandle(thread);
    }
    CloseHandle(process);
    puts("THREAD_SAMPLE DONE");return 0;
}

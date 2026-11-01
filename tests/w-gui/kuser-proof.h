/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <ddk/wdm.h>
static ULONGLONG kuser_read_time(const volatile KSYSTEM_TIME *time)
{
    for(UINT i=0;i<10000;++i) {
        ULONG high=(ULONG)__atomic_load_n(&time->High1Time,__ATOMIC_ACQUIRE);
        ULONG low=__atomic_load_n(&time->LowPart,__ATOMIC_ACQUIRE);
        if(high==(ULONG)__atomic_load_n(&time->High2Time,__ATOMIC_ACQUIRE))return ((ULONGLONG)high<<32)|low;
    }
    fail(530);return 0;
}
static void kuser_checks(void)
{
    const volatile KUSER_SHARED_DATA *data=(const void *)0x7ffe0000;
    MEMORY_BASIC_INFORMATION info;SIZE_T returned=0;
    if(NtQueryVirtualMemory((HANDLE)-1,(void *)data,MemoryBasicInformation,&info,sizeof(info),&returned) ||
       returned!=sizeof(info) || info.BaseAddress!=(void *)data || info.AllocationBase!=(void *)data ||
       info.RegionSize!=4096 || info.Type!=MEM_MAPPED || info.State!=MEM_COMMIT ||
       info.Protect!=PAGE_READONLY || info.AllocationProtect!=PAGE_READONLY)fail(531);
    if(data->NativeProcessorArchitecture!=PROCESSOR_ARCHITECTURE_ARM64 || data->NtMajorVersion!=10 || data->NtMinorVersion ||
       data->NtBuildNumber!=19045 || !data->ProductTypeIsValid || data->NtProductType!=NtProductWinNt ||
       data->TickCountMultiplier!=(1u<<24) || data->ActiveGroupCount!=1 ||
       data->ActiveProcessorCount!=NtCurrentTeb()->Peb->NumberOfProcessors ||
       memcmp((const void *)data->NtSystemRoot,L"C:\\windows",22))fail(532);
    SYSTEM_BASIC_INFORMATION basic;
    if(NtQuerySystemInformation(SystemBasicInformation,&basic,sizeof(basic),NULL) ||
       basic.MmNumberOfPhysicalPages!=data->NumberOfPhysicalPages ||
       (ULONG)basic.ActiveProcessorsAffinityMask!=data->ActiveProcessorAffinity)fail(533);
    void *base=(void *)data;SIZE_T size=4096;ULONG old=0;
    if(NtProtectVirtualMemory((HANDLE)-1,&base,&size,PAGE_READWRITE,&old)!=STATUS_SECTION_PROTECTION)fail(534);
    if(NtProtectVirtualMemory((HANDLE)-1,&base,&size,PAGE_EXECUTE_READ,&old)!=STATUS_SECTION_PROTECTION)fail(535);
    if(NtUnmapViewOfSection((HANDLE)-1,(void *)data)!=STATUS_NOT_MAPPED_VIEW)fail(536);
    if(NtQueryVirtualMemory((HANDLE)-1,(void *)data,MemoryBasicInformation,&info,sizeof(info),NULL) || info.Protect!=PAGE_READONLY)fail(537);
    LARGE_INTEGER counter,frequency;
    if(NtQueryPerformanceCounter(&counter,&frequency) || counter.QuadPart<0 || frequency.QuadPart!=10000000)fail(543);
    LARGE_INTEGER saved=counter,canary;canary.QuadPart=1234;
    if(NtQueryPerformanceCounter(NULL,&canary)!=STATUS_ACCESS_VIOLATION || canary.QuadPart!=1234)fail(544);
    ULONG start=NtGetTickCount(),last=start;UINT iterations=0;
    /* No NT calls, waits or mailbox exchanges in this bounded reader loop.
     * The controller must keep the real shared clock progressing on its own. */
    for(;iterations<40000000;++iterations) {
        ULONG next=NtGetTickCount();if((ULONG)(next-last)>10000)fail(538);last=next;
        if((ULONG)(last-start)>=20)break;
    }
    if(iterations==40000000 || (ULONG)(last-start)<20)fail(539);
    if(NtQueryPerformanceCounter(&counter,NULL) || counter.QuadPart<=saved.QuadPart)fail(545);
    ULONGLONG raw_interrupt=kuser_read_time(&data->InterruptTime);
    if((ULONGLONG)counter.QuadPart+10000000<raw_interrupt || (ULONGLONG)counter.QuadPart>raw_interrupt+10000000)fail(546);
    ULONGLONG interrupt=kuser_read_time(&data->InterruptTime)/10000;
    ULONGLONG ticks=__atomic_load_n(&data->TickCountQuad,__ATOMIC_ACQUIRE);
    if((ticks>interrupt?ticks-interrupt:interrupt-ticks)>1000 || (ULONG)(ticks-last)>1000)fail(540);
    LARGE_INTEGER before,after;if(NtQuerySystemTime(&before))fail(541);
    ULONGLONG utc=kuser_read_time(&data->SystemTime);
    if(NtQuerySystemTime(&after) || utc+10000000<(ULONGLONG)before.QuadPart || utc>(ULONGLONG)after.QuadPart+10000000)fail(542);
}

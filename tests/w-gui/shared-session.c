/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define __WINESRC__
#include <ntstatus.h>
#define WIN32_NO_STATUS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
#include <wine/server.h>
static DWORD WINAPI session_wait(HANDLE,DWORD);
#define WaitForSingleObject session_wait
#define mainCRTStartup wcon_mainCRTStartup
#include "../w-con/console.c"
#undef mainCRTStartup
#undef WaitForSingleObject
static void session_checks(void)
{
    static WCHAR parent[]=L"\\KernelObjects",child[]=L"__wine_session";
    UNICODE_STRING path={sizeof(parent)-2,sizeof(parent),parent};
    OBJECT_ATTRIBUTES attr;InitializeObjectAttributes(&attr,&path,0,NULL,NULL);
    HANDLE root,read,query,zero;
    if(NtOpenDirectoryObject(&root,1,&attr))fail(110);
    path=(UNICODE_STRING){sizeof(child)-2,sizeof(child),child};
    InitializeObjectAttributes(&attr,&path,0,root,NULL);
    if(NtOpenSection(&read,SECTION_MAP_READ,&attr))fail(111);
    if(NtOpenSection(&query,SECTION_QUERY|SECTION_MAP_READ,&attr))fail(112);
    if(NtOpenSection(&zero,0,&attr))fail(113);
    if(read==query || read==zero || query==zero)fail(114);
    SECTION_BASIC_INFORMATION info={0};SIZE_T length=0;
    if(NtQuerySection(read,SectionBasicInformation,&info,sizeof(info),&length)!=STATUS_ACCESS_DENIED)fail(115);
    if(info.Size.QuadPart || length)fail(116);
    if(NtQuerySection(zero,SectionBasicInformation,&info,sizeof(info),&length)!=STATUS_ACCESS_DENIED)fail(117);
    if(NtQuerySection(query,SectionBasicInformation,&info,sizeof(info)-1,&length)!=STATUS_INFO_LENGTH_MISMATCH || length!=sizeof(info))fail(118);
    if(NtQuerySection(query,SectionBasicInformation,&info,sizeof(info),&length))fail(119);
    SIZE_T expected=(sizeof(session_shm_t)+sizeof(object_shm_t)*512+4095)&~(SIZE_T)4095;
    if(info.BaseAddress || info.Attributes!=SEC_COMMIT || info.Size.QuadPart!=expected || length!=sizeof(info))fail(120);
    HANDLE bad=NULL;
    if(NtOpenSection(&bad,SECTION_MAP_WRITE,&attr)!=STATUS_ACCESS_DENIED || bad)fail(121);
    if(NtOpenDirectoryObject(&bad,1,&attr)!=STATUS_OBJECT_TYPE_MISMATCH || bad)fail(122);
    if(NtClose(root) || NtClose(read) || NtClose(zero))fail(123);
    /* Section remains valid after the directory and peer handles close. */
    if(NtQuerySection(query,SectionBasicInformation,&info,sizeof(info),&length))fail(124);
    if(NtClose(query))fail(125);
    if(NtQuerySection(query,SectionBasicInformation,&info,sizeof(info),&length)!=STATUS_INVALID_HANDLE)fail(126);
}
static DWORD WINAPI session_wait(HANDLE event,DWORD timeout)
{session_checks();return WaitForSingleObject(event,timeout);}
void mainCRTStartup(void)
{session_checks();wcon_mainCRTStartup();}

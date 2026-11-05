/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>

static void attributes(OBJECT_ATTRIBUTES *a,UNICODE_STRING *s,WCHAR *name)
{
    unsigned n=0;while(name[n])++n;
    s->Buffer=name;s->Length=n*sizeof(WCHAR);s->MaximumLength=s->Length;
    a->Length=sizeof(*a);a->RootDirectory=NULL;a->ObjectName=s;
    a->Attributes=OBJ_CASE_INSENSITIVE;a->SecurityDescriptor=NULL;a->SecurityQualityOfService=NULL;
}
static int equal(const WCHAR *a,unsigned bytes,const WCHAR *b)
{
    unsigned n=0;while(b[n])++n;
    if(bytes!=n*sizeof(WCHAR))return 0;
    for(unsigned i=0;i<n;++i)if(a[i]!=b[i])return 0;
    return 1;
}
void mainCRTStartup(void)
{
    static WCHAR path[]=L"\\??\\C:\\windows\\fonts";
    static WCHAR system[]=L"\\??\\C:\\windows\\fonts\\system.ttf";
    static WCHAR tahoma[]=L"\\??\\C:\\windows\\fonts\\tahoma.ttf";
    UNICODE_STRING name;OBJECT_ATTRIBUTES a;IO_STATUS_BLOCK io;HANDLE h=NULL;
    FILE_NETWORK_OPEN_INFORMATION info[2];
    attributes(&a,&name,system);if(NtQueryFullAttributesFile(&a,&info[0]) || info[0].EndOfFile.QuadPart<=0)ExitProcess(231);
    attributes(&a,&name,tahoma);if(NtQueryFullAttributesFile(&a,&info[1]) || info[1].EndOfFile.QuadPart<=0)ExitProcess(232);
    attributes(&a,&name,path);
    if(NtOpenFile(&h,FILE_LIST_DIRECTORY|SYNCHRONIZE,&a,&io,FILE_SHARE_READ|FILE_SHARE_WRITE,
                  FILE_DIRECTORY_FILE|FILE_SYNCHRONOUS_IO_NONALERT))ExitProcess(233);
    unsigned seen=0,ended=0;union {ULONGLONG align;BYTE bytes[512];} buffer;
    for(unsigned call=0;call<256;++call) {
        NTSTATUS status=NtQueryDirectoryFile(h,NULL,NULL,NULL,&io,buffer.bytes,sizeof(buffer.bytes),
                                            FileBothDirectoryInformation,FALSE,NULL,call==0);
        if(status==(NTSTATUS)0x80000006){ended=1;break;}
        if(status || !io.Information || io.Information>sizeof(buffer.bytes))ExitProcess(234);
        unsigned offset=0;
        for(unsigned record=0;record<16;++record) {
            if(offset+94>io.Information)ExitProcess(235);
            FILE_BOTH_DIR_INFORMATION *d=(void *)(buffer.bytes+offset);
            if((d->FileNameLength&1) || d->FileNameLength>io.Information-offset-94)ExitProcess(236);
            int which=equal(d->FileName,d->FileNameLength,L"system.ttf")?0:
                      equal(d->FileName,d->FileNameLength,L"tahoma.ttf")?1:-1;
            if(which>=0) {
                if((seen&(1u<<which)) || d->EndOfFile.QuadPart!=info[which].EndOfFile.QuadPart ||
                   d->AllocationSize.QuadPart!=info[which].AllocationSize.QuadPart)ExitProcess(237);
                seen|=1u<<which;
            }
            if(!d->NextEntryOffset)break;
            if((d->NextEntryOffset&7) || d->NextEntryOffset<94+d->FileNameLength ||
               d->NextEntryOffset>=io.Information-offset)ExitProcess(238);
            offset+=d->NextEntryOffset;
        }
    }
    if(seen!=3 || !ended)ExitProcess(239);
    if(NtQueryDirectoryFile(h,NULL,NULL,NULL,&io,buffer.bytes,sizeof(buffer.bytes),
                            FileBothDirectoryInformation,TRUE,NULL,TRUE) || !io.Information)ExitProcess(240);
    if(NtClose(h))ExitProcess(241);
    static const char text[]="[W-DIR] metadata=1 enumerate=1 restart=1 cleanup=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&written,NULL) || written!=sizeof(text)-1)ExitProcess(242);
    ExitProcess(0);
}

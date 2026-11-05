/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
static void attributes(OBJECT_ATTRIBUTES *a,UNICODE_STRING *s,WCHAR *name)
{unsigned n=0;while(name[n])++n;s->Buffer=name;s->Length=n*2;s->MaximumLength=s->Length;a->Length=sizeof(*a);a->RootDirectory=NULL;a->ObjectName=s;a->Attributes=OBJ_CASE_INSENSITIVE;a->SecurityDescriptor=NULL;a->SecurityQualityOfService=NULL;}
void mainCRTStartup(void)
{
    if(!CreateDirectoryW(L"C:\\DirCreateProbe",NULL))ExitProcess(281);
    DWORD attrs=GetFileAttributesW(L"C:\\DirCreateProbe");
    if(attrs==INVALID_FILE_ATTRIBUTES || !(attrs&FILE_ATTRIBUTE_DIRECTORY))ExitProcess(282);
    if(CreateDirectoryW(L"C:\\DirCreateProbe",NULL) || GetLastError()!=ERROR_ALREADY_EXISTS)ExitProcess(283);
    if(CreateDirectoryW(L"C:\\DirCreateMissing\\child",NULL) || GetLastError()!=ERROR_PATH_NOT_FOUND)ExitProcess(284);
    HANDLE f=CreateFileW(L"C:\\DirCreateFile.txt",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);DWORD bytes=0;
    if(f==INVALID_HANDLE_VALUE || !WriteFile(f,"keep",4,&bytes,NULL) || bytes!=4 || !CloseHandle(f))ExitProcess(285);
    if(CreateDirectoryW(L"C:\\DirCreateFile.txt",NULL) || GetLastError()!=ERROR_ALREADY_EXISTS)ExitProcess(286);
    f=CreateFileW(L"C:\\DirCreateFile.txt",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);char text[4];
    if(f==INVALID_HANDLE_VALUE || !ReadFile(f,text,4,&bytes,NULL) || bytes!=4 || text[0]!='k' || text[1]!='e' || text[2]!='e' || text[3]!='p' || !CloseHandle(f))ExitProcess(287);
    if(!CreateDirectoryW(L"C:\\DirCreateProbe\\child",NULL))ExitProcess(288);
    static WCHAR name[]=L"\\??\\C:\\DirCreateProbe";OBJECT_ATTRIBUTES a;UNICODE_STRING s;IO_STATUS_BLOCK io;HANDLE dir=NULL;
    attributes(&a,&s,name);
    if(NtOpenFile(&dir,FILE_LIST_DIRECTORY|SYNCHRONIZE,&a,&io,FILE_SHARE_READ|FILE_SHARE_WRITE,FILE_DIRECTORY_FILE|FILE_SYNCHRONOUS_IO_NONALERT))ExitProcess(289);
    unsigned found=0,ended=0;union{ULONGLONG align;BYTE bytes[512];} buffer;
    for(unsigned call=0;call<16;++call){
        NTSTATUS status=NtQueryDirectoryFile(dir,NULL,NULL,NULL,&io,buffer.bytes,sizeof(buffer.bytes),FileDirectoryInformation,TRUE,NULL,call==0);
        if(status==(NTSTATUS)0x80000006){ended=1;break;}
        if(status || io.Information<64 || io.Information>sizeof(buffer.bytes))ExitProcess(290);
        FILE_DIRECTORY_INFORMATION *d=(void *)buffer.bytes;
        if(d->FileNameLength==10 && d->FileName[0]=='c' && d->FileName[1]=='h' && d->FileName[2]=='i' && d->FileName[3]=='l' && d->FileName[4]=='d' && (d->FileAttributes&FILE_ATTRIBUTE_DIRECTORY))++found;
    }
    if(found!=1 || !ended || NtClose(dir))ExitProcess(291);
    /* Files/directories are intentional data in this disposable profile.
     * This gate closes every public handle; deletion is a separate API. */
    static const char output[]="[W-MKDIR] create=1 collision=1 parents=1 entries=1 handles_closed=1 PASS\n";
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),output,sizeof(output)-1,&bytes,NULL) || bytes!=sizeof(output)-1)ExitProcess(292);
    ExitProcess(0);
}

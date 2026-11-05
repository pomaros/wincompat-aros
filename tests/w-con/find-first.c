/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static int equal(const WCHAR *a,const WCHAR *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void scan(int extended)
{
    WIN32_FIND_DATAW d;HANDLE h=extended?FindFirstFileExW(L"C:\\FindProbe\\*",FindExInfoBasic,&d,FindExSearchNameMatch,NULL,FIND_FIRST_EX_LARGE_FETCH):FindFirstFileW(L"C:\\FindProbe\\*",&d);
    if(h==INVALID_HANDLE_VALUE)ExitProcess(311);
    unsigned file=0,child=0,calls=0;
    do {
        if(++calls>16)ExitProcess(312);
        if(equal(d.cFileName,L"a.txt")){if((d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||d.nFileSizeHigh||d.nFileSizeLow!=3)ExitProcess(313);++file;}
        else if(equal(d.cFileName,L"child")){if(!(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))ExitProcess(314);++child;}
        else if(!equal(d.cFileName,L".")&&!equal(d.cFileName,L".."))ExitProcess(315);
    }while(FindNextFileW(h,&d));
    if(GetLastError()!=ERROR_NO_MORE_FILES||file!=1||child!=1||!FindClose(h))ExitProcess(316);
}
void mainCRTStartup(void)
{
    DWORD n;
    if(!CreateDirectoryW(L"C:\\FindProbe",NULL)||!CreateDirectoryW(L"C:\\FindProbe\\child",NULL))ExitProcess(307);
    HANDLE f=CreateFileW(L"C:\\FindProbe\\a.txt",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE||!WriteFile(f,"abc",3,&n,NULL)||n!=3||!CloseHandle(f))ExitProcess(308);
    scan(0);scan(1);
    WIN32_FIND_DATAW d;
    if(FindFirstFileW(L"C:\\FindAbsent\\*",&d)!=INVALID_HANDLE_VALUE||GetLastError()!=ERROR_PATH_NOT_FOUND)ExitProcess(317);
    if(FindFirstFileW(L"C:\\FindProbe\\*.txt",&d)!=INVALID_HANDLE_VALUE||GetLastError()!=ERROR_NOT_SUPPORTED)ExitProcess(318);
    static const char text[]="[W-FIND] public=1 metadata=1 restart=1 end=1 closed=1 PASS\n";
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&n,NULL)||n!=sizeof(text)-1)ExitProcess(319);
    ExitProcess(0);
}

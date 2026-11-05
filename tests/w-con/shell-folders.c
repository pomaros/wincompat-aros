/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
extern LONG WINAPI SHGetFolderPathW(HWND,int,HANDLE,DWORD,WCHAR *);
static int equal(const WCHAR *a,const WCHAR *b)
{unsigned i=0;while(a[i] && a[i]==b[i] && i<259)++i;return !a[i] && !b[i];}
void mainCRTStartup(void)
{
    WCHAR path[260];
    if(!GetEnvironmentVariableW(L"ProgramData",path,260) || !equal(path,L"C:\\ProgramData"))ExitProcess(251);
    if(SHGetFolderPathW(NULL,0x23|0x4000,NULL,0,path) || !equal(path,L"C:\\ProgramData"))ExitProcess(252);
    if(SHGetFolderPathW(NULL,0x28|0x4000,NULL,0,path) || !equal(path,L"C:\\users\\aros"))ExitProcess(253);
    if(SHGetFolderPathW(NULL,0x1a|0x4000,NULL,0,path) || !equal(path,L"C:\\users\\aros\\AppData\\Roaming"))ExitProcess(254);
    if(SHGetFolderPathW(NULL,0x1c|0x4000,NULL,0,path) || !equal(path,L"C:\\users\\aros\\AppData\\Local"))ExitProcess(255);
    if(!GetTempPathW(260,path) || !equal(path,L"C:\\users\\aros\\AppData\\Local\\Temp\\"))ExitProcess(250);
    static const char text[]="[W-FOLDER] environment=1 common=1 user=1 temp=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&written,NULL) || written!=sizeof(text)-1)ExitProcess(249);
    ExitProcess(0);
}

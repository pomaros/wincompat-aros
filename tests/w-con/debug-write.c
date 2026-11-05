/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
__declspec(dllimport) int WINAPI __wine_dbg_write(const char *, unsigned int);
void mainCRTStartup(void)
{
    char text[384];
    for(unsigned i=0;i<sizeof(text)-1;i++)text[i]='A'+i%26;
    text[sizeof(text)-1]='\n';
    if(__wine_dbg_write(text,sizeof(text))!=sizeof(text))ExitProcess(191);
    if(__wine_dbg_write(text,0)!=0)ExitProcess(192);
    static const char marker[]="[W-DBG] write=384 empty=0 PASS\n";
    DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),marker,sizeof(marker)-1,&written,NULL) || written!=sizeof(marker)-1)ExitProcess(193);
    ExitProcess(0);
}

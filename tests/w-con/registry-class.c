/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
void mainCRTStartup(void)
{
    HKEY key=NULL;DWORD disposition=0;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,L"PomEmptyClass",0,NULL,0,KEY_ALL_ACCESS,NULL,&key,&disposition) ||
       !key || disposition!=REG_CREATED_NEW_KEY)ExitProcess(261);
    if(RegCloseKey(key))ExitProcess(262);
    key=NULL;disposition=0;
    if(RegCreateKeyExA(HKEY_CURRENT_USER,"PomEmptyClass",0,"",0,KEY_ALL_ACCESS,NULL,&key,&disposition) ||
       !key || disposition!=REG_OPENED_EXISTING_KEY)ExitProcess(263);
    if(RegCloseKey(key))ExitProcess(264);
    key=(HKEY)(ULONG_PTR)0x1234;disposition=0xdeadbeef;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,L"PomNonemptyClass",0,L"unsupported",0,KEY_ALL_ACCESS,NULL,&key,&disposition)!=ERROR_NOT_SUPPORTED ||
       key!=NULL || disposition!=0xdeadbeef)ExitProcess(265);
    key=(HKEY)(ULONG_PTR)0x1234;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,L"PomNonemptyClass",0,KEY_READ,&key)!=ERROR_FILE_NOT_FOUND ||
       key!=NULL)ExitProcess(266);
    /* These are owned volatile-profile keys. Close every public handle;
     * their metadata remains until profile destruction, as ordinary registry
     * data. Key deletion is a separate NT capability, not this class gate. */
    key=NULL;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,L"PomEmptyClass",0,KEY_READ,&key) || !key || RegCloseKey(key))ExitProcess(267);
    static const char text[]="[W-REGCLASS] null=1 empty=1 nonempty_refused=1 cleanup=1 PASS\n";DWORD written=0;
    if(!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,sizeof(text)-1,&written,NULL) || written!=sizeof(text)-1)ExitProcess(268);
    ExitProcess(0);
}

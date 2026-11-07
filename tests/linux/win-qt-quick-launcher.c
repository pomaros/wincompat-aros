/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>

int main(void)
{
    static const struct {const char *name,*value;} environment[]={
        {"QT_QUICK_BACKEND","software"}, {"QSG_INFO","1"},
        {"QT_DEBUG_PLUGINS","1"}, {"QT_FORCE_STDERR_LOGGING","1"},
        {"WINEDEBUG","-all,err+all,trace+debugstr"}
    };
    for (unsigned i=0;i<sizeof(environment)/sizeof(*environment);++i) {
        char before[256];DWORD n=GetEnvironmentVariableA(environment[i].name,before,sizeof(before));
        printf("QT-ENV %s before=%s\n",environment[i].name,
            !n ? "<unset>" : n>=sizeof(before) ? "<too long>" : before);
        if (!SetEnvironmentVariableA(environment[i].name,environment[i].value)) return 2;
    }
    WCHAR command[]=L"\"C:\\Program Files (x86)\\Battle.net-before-alias\\Battle.net.17986\\qml-probe.exe\" --verbose -I C:/cef-probe/qt-imports C:/cef-probe/qt-quick-input.qml";
    STARTUPINFOW startup={0};startup.cb=sizeof(startup);PROCESS_INFORMATION child={0};
    fflush(stdout);
    if (!CreateProcessW(NULL,command,NULL,NULL,TRUE,0,NULL,NULL,&startup,&child)) {
        printf("QT-LAUNCH failed error=%lu\n",GetLastError());return 3;
    }
    printf("QT-LAUNCH pid=%lu\n",child.dwProcessId);fflush(stdout);
    DWORD status=124;
    if (WaitForSingleObject(child.hProcess,12*60*1000)!=WAIT_OBJECT_0 ||
        !GetExitCodeProcess(child.hProcess,&status)) {
        TerminateProcess(child.hProcess,124);WaitForSingleObject(child.hProcess,3000);status=124;
    }
    CloseHandle(child.hThread);CloseHandle(child.hProcess);
    printf("QT-EXIT status=%lu\n",status);return (int)status;
}

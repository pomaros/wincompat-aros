/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Launch the local CEF scheduled-pump/OSR control without another console. */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
int wmain(int argc, wchar_t **argv)
{
    if (argc != 3 || !argv[1][0] || wcschr(argv[1], L'"')) return 2;
    size_t length=wcslen(argv[2]);
    if (!length || length>48) return 2;
    for (size_t i=0;i<length;++i)
        if (!((argv[2][i]>=L'a' && argv[2][i]<=L'z') || (argv[2][i]>=L'A' && argv[2][i]<=L'Z') ||
              (argv[2][i]>=L'0' && argv[2][i]<=L'9') || argv[2][i]==L'-' || argv[2][i]==L'_')) return 2;
    WCHAR command[32768];
    if (wcslen(argv[1])+100>=sizeof(command)/sizeof(*command)) return 2;
    swprintf(command,sizeof(command)/sizeof(*command),L"\"%ls\" --scheduled-pump --windowless --run-seconds=300",argv[1]);
    if (!SetEnvironmentVariableW(L"CEF_PROBE_LOG_LABEL",argv[2])) return 3;
    STARTUPINFOW startup={0};PROCESS_INFORMATION child={0};
    startup.cb=sizeof(startup);startup.dwFlags=STARTF_USESTDHANDLES;
    startup.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput=GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError=GetStdHandle(STD_ERROR_HANDLE);
    if (!CreateProcessW(NULL,command,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&startup,&child)) {
        printf("CEF_LAUNCH_FAILED error=%lu\n",GetLastError());return 4;
    }
    printf("CEF_LAUNCH_CREATED pid=%lu label=%ls\n",child.dwProcessId,argv[2]);fflush(stdout);
    CloseHandle(child.hThread);CloseHandle(child.hProcess);
    return 0;
}

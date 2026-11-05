/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#if !defined(__i386__)
#error This probe must execute as Windows x86
#endif
static const char message[]="[W-WOW] x86 entry and stdout PASS\n";
static const char *volatile payload=message;
void mainCRTStartup(void)
{
    DWORD written=0;
    BOOL ok=WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),payload,sizeof(message)-1,&written,NULL);
    ExitProcess(ok && written==sizeof(message)-1 ? 0 : 71);
}

/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/dos.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <aros/debug.h>
#include <string.h>
#ifdef WGUI_LIFECYCLE
#include "../../tests/w-gui/lifecycle-output.h"
#endif
int main(void)
{
    UBYTE ready[8];unsigned attempt;
    for(attempt=0;attempt<200;++attempt) {
        if(GetVar((CONST_STRPTR)"Sys/DesktopAccepted",ready,sizeof(ready),GVF_GLOBAL_ONLY)>0) break;
        Delay(5);
    }
    if(attempt==200) { bug("[WCONBOOT] FAIL desktop barrier\n");return 20; }
    Delay(500);
    /* Synchronous SYS_Output leaves ownership here. Read the closed output file
     * independently after the Windows process returns, not its request buffer. */
    CONST_STRPTR capture=(CONST_STRPTR)"VMWORK0:w-con-stdout.txt";
    BPTR output=Open(capture,MODE_NEWFILE);
    if(!output) {bug("[WCONBOOT] FAIL stdout open\n");return 20;}
    LONG rc=SystemTags((CONST_STRPTR)"VMWORK0:System/C/WineBootstrap",NP_StackSize,(IPTR)(256*1024),SYS_Output,(IPTR)output,SYS_Asynch,FALSE,TAG_DONE);
    if(!Close(output)) {bug("[WCONBOOT] FAIL stdout close\n");return 20;}
#ifdef WGUI_LIFECYCLE
    static const char expected[]=WGUI_LIFECYCLE_OUTPUT;
#else
    static const char expected[]="[W-CON] ARM64 file=roundtrip threads=2 synchronized=1 joined=2 PASS\n";
#endif
    char bytes[sizeof(expected)]={0};
    BPTR input=Open(capture,MODE_OLDFILE);
    if(!input) {bug("[WCONBOOT] FAIL stdout reopen\n");return 20;}
    LONG n=Read(input,bytes,sizeof(bytes));BOOL closed=Close(input);
    if(!closed || n!=sizeof(expected)-1 || memcmp(bytes,expected,sizeof(expected)-1)) {
        bug("[WCONBOOT] FAIL stdout bytes=%ld command-rc=%ld\n",(long)n,(long)rc);return 20;
    }
    bug("%s",bytes);
    bug("[WCONBOOT] stdout bytes=%ld verified=1\n",(long)n);
    bug("[WCONBOOT] observed-command-rc=%ld\n",(long)rc);return rc;
}

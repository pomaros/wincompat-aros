/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/dos.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <aros/debug.h>
int main(void)
{
    UBYTE ready[8];unsigned attempt;
    for(attempt=0;attempt<200;++attempt) {
        if(GetVar((CONST_STRPTR)"Sys/DesktopAccepted",ready,sizeof(ready),GVF_GLOBAL_ONLY)>0) break;
        Delay(5);
    }
    if(attempt==200) { bug("[WCONBOOT] FAIL desktop barrier\n");return 20; }
    Delay(500);
    LONG rc=SystemTags((CONST_STRPTR)"VMWORK0:System/C/WineBootstrap",NP_StackSize,(IPTR)(256*1024),TAG_DONE);
    bug("[WCONBOOT] observed-command-rc=%ld\n",(long)rc);return rc;
}

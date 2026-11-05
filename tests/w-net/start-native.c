/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/dos.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <aros/debug.h>
/* Diagnostic only: preserve the accepted distribution and start its existing
 * stack after desktop admission. Network processes and the resolver observer
 * are explicitly confined to CPU0; this does not qualify unpinned SMP networking. */
int main(void)
{
    unsigned attempt;unsigned char ready[8];
    for(attempt=0;attempt<1200;++attempt) {
        if(GetVar((CONST_STRPTR)"Sys/DesktopAccepted",ready,sizeof(ready),GVF_GLOBAL_ONLY)>0)break;
        Delay(5);
    }
    if(attempt==1200){bug("[WNETNATIVE] FAIL desktop admission\n");return 20;}
    Delay(100);
    LONG status=SystemTags((CONST_STRPTR)"Run >RAM:WineNet-stack.log <NIL: VMWORK0:System/C/WNet-SMP-Run 0 SYS:System/Network/AROSTCP/C/AROSTCP",TAG_DONE);
    if(status){bug("[WNETNATIVE] FAIL stack launch rc=%ld\n",(long)status);return 20;}
    status=SystemTags((CONST_STRPTR)"VMWORK0:System/C/WNet-SMP-Run 0 VMWORK0:System/C/WNet-Probe",TAG_DONE);
    if(!status && !SetVar((CONST_STRPTR)"Sys/WineNetworkAccepted",(CONST_STRPTR)"1",1,GVF_GLOBAL_ONLY)) {
        bug("[WNETNATIVE] FAIL publish network admission\n");return 20;
    }
    bug("[WNETNATIVE] observer rc=%ld\n",(long)status);
    return status?20:0;
}

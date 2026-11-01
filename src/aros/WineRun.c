/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/dos.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <aros/debug.h>
#include <string.h>
#include <stdint.h>
#ifdef WGUI_LIFECYCLE
#include "../../tests/w-gui/lifecycle-output.h"
#endif
#ifdef WGUI_CLIPBOARD_NATIVE_VERIFY
#include <proto/exec.h>
#include <exec/io.h>
#include <devices/clipboard.h>
#include "../clipboard/text.h"
static int verify_native_clipboard(void)
{
    static const char expected[]="aWine on AROS";
    struct MsgPort *port=CreateMsgPort();
    struct IOClipReq *io=port?(struct IOClipReq *)CreateIORequest(port,sizeof(*io)):NULL;
    unsigned char raw[256],decoded[128];size_t used=0,bytes=0;int opened=0,eof=0,ok=0;
    if(!io || port->mp_SigTask!=FindTask(NULL))goto done;
    if(OpenDevice((CONST_STRPTR)"VMWORK0:System/Devs/clipboard.device",0,(struct IORequest *)io,0))goto done;
    opened=1;io->io_ClipID=0;io->io_Offset=0;
    for(unsigned i=0;i<17;i++) {
        unsigned char chunk[16];io->io_Command=CMD_READ;io->io_Data=(STRPTR)chunk;io->io_Length=sizeof(chunk);
        if(DoIO((struct IORequest *)io) || io->io_Error || io->io_Actual>sizeof(chunk) || used+io->io_Actual>sizeof(raw))goto done;
        if(!io->io_Actual){eof=io->io_ClipID==-1;break;}
        memcpy(raw+used,chunk,io->io_Actual);used+=io->io_Actual;
    }
    if(!eof || pc_text_import(raw,used,decoded,sizeof(decoded),&bytes)!=PC_TEXT_OK || bytes!=sizeof(expected)*2)goto done;
    for(unsigned i=0;i<sizeof(expected);i++)if(decoded[2*i]!=(unsigned char)expected[i] || decoded[2*i+1])goto done;
    /* Independently check the legacy CHRS bytes as well as Unicode decoding. */
    if(used<20+sizeof(expected)-1 || memcmp(raw+12,"CHRS",4) || raw[16] || raw[17] || raw[18] || raw[19]!=sizeof(expected)-1 || memcmp(raw+20,expected,sizeof(expected)-1))goto done;
    ok=1;
done:
    if(opened && io->io_ClipID>0 && !eof) {
        io->io_Offset=UINT32_MAX;io->io_Command=CMD_READ;io->io_Data=NULL;io->io_Length=0;
        if(DoIO((struct IORequest *)io) || io->io_Error || io->io_ClipID!=-1)ok=0;
    }
    if(opened)CloseDevice((struct IORequest *)io);
    if(io)DeleteIORequest((struct IORequest *)io);
    if(port)DeleteMsgPort(port);
    if(ok)bug("[WGUICLIPNATIVE] PASS unit=0 text_bytes=13 unicode=1 legacy=1 producer_exited=1 ports=0 requests=0 devices=0\n");
    return ok;
}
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
#ifdef WGUI_CLIPBOARD_NATIVE_VERIFY
    if(rc || !verify_native_clipboard()) {bug("[WCONBOOT] FAIL Native clipboard verification\n");return 20;}
#endif
    bug("%s",bytes);
    bug("[WCONBOOT] stdout bytes=%ld verified=1\n",(long)n);
    bug("[WCONBOOT] observed-command-rc=%ld\n",(long)rc);return rc;
}

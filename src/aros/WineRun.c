/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/dos.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <aros/debug.h>
#include <string.h>
#include <stdint.h>
#include "session.h"
#ifdef WGUI_PAIR_VERIFY
#include <proto/kernel.h>
#include <proto/exec.h>
#include <pthread.h>
#ifdef WCON_DOMAIN_HEADER
#include WCON_DOMAIN_HEADER
#else
#include <aros/apple/restricted.h>
#endif
APTR KernelBase;
#endif
#include <stdlib.h>
#ifdef WGUI_LIFECYCLE
#include "../../tests/w-gui/lifecycle-output.h"
#endif
#ifdef WGUI_CLIPBOARD_NATIVE_VERIFY
#include <proto/exec.h>
#include <exec/io.h>
#include <devices/clipboard.h>
#include "../clipboard/text.h"
#ifdef WGUI_CLIPBOARD_ROUNDTRIP
#include <pthread.h>
#include "../clipboard/worker.h"
static unsigned feeder_stop,feeder_ok;
static void *native_clipboard_feeder(void *unused)
{
    (void)unused;
    static const unsigned char original[]={ 'a',0,'W',0,'i',0,'n',0,'e',0,' ',0,'o',0,'n',0,' ',0,'A',0,'R',0,'O',0,'S',0,0,0 };
    static const unsigned char replacement[]={ 'N',0,'a',0,'t',0,'i',0,'f',0,' ',0,'o',0,'n',0,' ',0,'A',0,'R',0,'O',0,'S',0,0,0 };
    struct pc_worker *worker=pc_worker_create("VMWORK0:System/Devs/clipboard.device",0);
    struct pc_worker_result r;uint64_t job=0;unsigned exporting=0,done=0;
    if(!worker)return NULL;
    for(unsigned attempt=0;attempt<4000 && !done;++attempt) {
        if(pc_worker_poll(worker,&r))break;
        if(__atomic_load_n(&feeder_stop,__ATOMIC_ACQUIRE)) {
            if(job)pc_worker_cancel(worker,job);
            break;
        }
        if(r.state==PCW_COMPLETE) {
            unsigned char *data=r.bytes?malloc(r.bytes):NULL;
            if(r.bytes && !data)break;
            if(pc_worker_collect(worker,job,data,r.bytes,&r)){free(data);break;}
            job=0;
            if(exporting) {
                if(r.status==PCW_OK && r.committed) {
                    bug("[WGUICLIPFEED] published=1 text=Natif_on_AROS native_version=%ld\n",(long)r.version);
                    __atomic_store_n(&feeder_ok,1,__ATOMIC_RELEASE);
                }
                free(data);done=1;continue;
            }
            if(r.status==PCW_OK && r.bytes==sizeof(original) && !memcmp(data,original,sizeof(original)))exporting=1;
            else if(r.status!=PCW_OK && r.status!=PCW_TEXT){free(data);break;}
            free(data);
            if(pc_worker_poll(worker,&r))break;
        }
        if(r.state==PCW_IDLE && pc_worker_submit(worker,exporting?PCW_EXPORT:PCW_IMPORT,
            exporting?replacement:NULL,exporting?sizeof(replacement):0,&job))break;
        Delay(1);
    }
    if(job)pc_worker_cancel(worker,job);
    pc_worker_stop(worker);
    for(unsigned attempt=0;attempt<500;++attempt) {
        if(pc_worker_poll(worker,&r))return NULL;
        if(r.state==PCW_STOPPED) {
            if(r.ports || r.requests || r.devices || pc_worker_join(worker)){__atomic_store_n(&feeder_ok,0,__ATOMIC_RELEASE);return NULL;}
            bug("[WGUICLIPFEED] joined=1 ports=0 requests=0 devices=0\n");return NULL;
        }
        Delay(1);
    }
    __atomic_store_n(&feeder_ok,0,__ATOMIC_RELEASE);return NULL;
}
#endif
static int verify_native_clipboard(void)
{
    #ifdef WGUI_CLIPBOARD_ROUNDTRIP
    static const char expected[]="Natif on AROS";
#else
    static const char expected[]="aWine on AROS";
#endif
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
#ifdef WGUI_DOCUMENT_VERIFY
static int document_fixture(unsigned verify,const char *session)
{
    static const char original[]="Wine on AROS",expected[]="aWine on AROS";
    const char *text=verify?expected:original;
#ifdef WGUI_PAIR_VERIFY
    if(verify && !strcmp(session,"beta"))text="cWine on AROS";
#endif
    unsigned count=(unsigned)strlen(text);unsigned char bytes[64]={0},actual[64];
    for(unsigned i=0;i<count;++i)bytes[i*2]=(unsigned char)text[i];
    char path[96];if(!pom_session_file(path,sizeof(path),"VMWORK0:w-gui-document",session,".txt"))return 0;
    BPTR file=Open((CONST_STRPTR)path,verify?MODE_OLDFILE:MODE_NEWFILE);
    if(!file)return 0;
    LONG transferred=verify?Read(file,actual,sizeof(actual)):Write(file,bytes,count*2);
    BOOL closed=Close(file);
    if(!closed || transferred!=(LONG)count*2 || (verify && memcmp(actual,bytes,count*2)))return 0;
    if(verify)bug("[WGUIDOCUMENT] PASS opened=1 edited=1 saved=1 reloaded=1 native_reread=1 bytes=26 producer_exited=1\n");
    return 1;
}
#endif
#ifdef WGUI_PAIR_VERIFY
struct pair_child {const char *name;LONG rc;};
static void *pair_run_child(void *opaque)
{
    struct pair_child *child=opaque;char command[96];
    snprintf(command,sizeof(command),"VMWORK0:System/C/WineRun %s",child->name);
    child->rc=SystemTags((CONST_STRPTR)command,NP_StackSize,(IPTR)(256*1024),SYS_Asynch,FALSE,TAG_DONE);
    return NULL;
}
static int pair_run(void)
{
    struct pair_child children[2]={{"alpha",-1},{"beta",-1}};pthread_t threads[2];
    for(unsigned i=0;i<2;++i)if(pthread_create(&threads[i],NULL,pair_run_child,&children[i]))return 20;
    for(unsigned i=0;i<2;++i)if(pthread_join(threads[i],NULL))return 20;
    if(children[0].rc || children[1].rc)return 20;
    KernelBase=OpenResource((CONST_STRPTR)"kernel.resource");if(!KernelBase)return 20;
    intptr_t pointer=KrnGetSystemAttr(AROS_RESTRICTED_KATTR_API);if(!pointer || pointer==-1)return 20;
    const struct AROSRestrictedAPI *api=(const void *)pointer;
    if(api->size!=sizeof(*api))return 20;
    struct AROSRestrictedLifetime life;api->lifetime(&life);
    if(life.live || life.pending || life.pages || life.domains || life.shared_objects ||
       life.metadata_pages || life.table_pages || life.waits || life.timed_waits || life.suspended_threads)return 20;
    bug("[WGUIPAIR] resources=0 pending=0 pages=0 domains=0 shared=0\n");
    bug("[WGUIPAIR] PASS launched=2 joined=2 alpha_exit=0 beta_exit=0\n");return 0;
}
#endif
int main(int argc,char **argv)
{
    const char *session=pom_session(argc,argv);if(!session)return 20;
#ifdef WGUI_PAIR_VERIFY
    if(!strcmp(session,"pair"))return pair_run();
#endif
    UBYTE ready[8];unsigned attempt;
    for(attempt=0;attempt<200;++attempt) {
        if(GetVar((CONST_STRPTR)"Sys/DesktopAccepted",ready,sizeof(ready),GVF_GLOBAL_ONLY)>0) break;
        Delay(5);
    }
    if(attempt==200) { bug("[WCONBOOT] FAIL desktop barrier\n");return 20; }
#ifdef WCON_NET_BSP
    for(attempt=0;attempt<1200;++attempt) {
        if(GetVar((CONST_STRPTR)"Sys/WineNetworkAccepted",ready,sizeof(ready),GVF_GLOBAL_ONLY)>0)break;
        Delay(5);
    }
    if(attempt==1200){bug("[WCONBOOT] FAIL native network admission\n");return 20;}
#endif
    Delay(500);
    /* Synchronous SYS_Output leaves ownership here. Read the closed output file
     * independently after the Windows process returns, not its request buffer. */
    char capture[96],command[96];
    if(!pom_session_file(capture,sizeof(capture),"VMWORK0:w-con-stdout",session,".txt"))return 20;
    int command_bytes=snprintf(command,sizeof(command),"VMWORK0:System/C/WineBootstrap%s%s",*session?" ":"",session);
    if(command_bytes<0 || (size_t)command_bytes>=sizeof(command))return 20;
    BPTR output=Open((CONST_STRPTR)capture,MODE_NEWFILE);
    if(!output) {bug("[WCONBOOT] FAIL stdout open\n");return 20;}
#ifdef WGUI_CLIPBOARD_ROUNDTRIP
    pthread_t feeder;
    if(pthread_create(&feeder,NULL,native_clipboard_feeder,NULL))return 20;
#endif
#ifdef WGUI_DOCUMENT_VERIFY
    if(!document_fixture(0,session))return 20;
#endif
    LONG rc=SystemTags((CONST_STRPTR)command,NP_StackSize,(IPTR)(256*1024),SYS_Output,(IPTR)output,SYS_Asynch,FALSE,TAG_DONE);
#ifdef WGUI_CLIPBOARD_ROUNDTRIP
    __atomic_store_n(&feeder_stop,1,__ATOMIC_RELEASE);
    if(pthread_join(feeder,NULL) || !__atomic_load_n(&feeder_ok,__ATOMIC_ACQUIRE))return 20;
#endif
#ifdef WGUI_DOCUMENT_VERIFY
    if(rc || !document_fixture(1,session))return 20;
#endif
    if(!Close(output)) {bug("[WCONBOOT] FAIL stdout close\n");return 20;}
#ifdef WGUI_LIFECYCLE
    static const char expected[]=WGUI_LIFECYCLE_OUTPUT;
#else
#ifdef WCON_ARM64EC
#ifdef WCON_CONSOLE_OUTPUT
    static const char expected[]=WCON_CONSOLE_OUTPUT;
#else
    static const char expected[]="[W-XLT] x64 file=roundtrip threads=2 synchronized=1 joined=2 PASS\n";
#endif
#else
#ifdef WCON_CONSOLE_OUTPUT
    static const char expected[]=WCON_CONSOLE_OUTPUT;
#else
    static const char expected[]="[W-CON] ARM64 file=roundtrip threads=2 synchronized=1 joined=2 PASS\n";
#endif
#endif
#endif
    char bytes[sizeof(expected)]={0};
    BPTR input=Open((CONST_STRPTR)capture,MODE_OLDFILE);
    if(!input) {bug("[WCONBOOT] FAIL stdout reopen\n");return 20;}
    LONG n=Read(input,bytes,sizeof(bytes));BOOL closed=Close(input);
    if(!closed || n!=sizeof(expected)-1 || memcmp(bytes,expected,sizeof(expected)-1)) {
        bug("[WCONBOOT] FAIL stdout bytes=%ld command-rc=%ld\n",(long)n,(long)rc);return 20;
    }
#ifdef WGUI_CLIPBOARD_NATIVE_VERIFY
    if(rc || !verify_native_clipboard()) {bug("[WCONBOOT] FAIL Native clipboard verification\n");return 20;}
#endif
#if defined(WCON_ARM64EC) && !defined(WCON_VENUS)
    /* The x64 console graph writes this file; a Venus program renders instead. */
    static const char expected_file[]="PomAROS Wine x64 file roundtrip\n";
    char file_bytes[sizeof(expected_file)]={0};
    BPTR file_input=Open((CONST_STRPTR)"VMWORK0:w-con-roundtrip.txt",MODE_OLDFILE);
    if(!file_input || rc) {if(file_input)Close(file_input);bug("[WXLTFILE] FAIL open or command status\n");return 20;}
    LONG file_n=Read(file_input,file_bytes,sizeof(file_bytes));BOOL file_closed=Close(file_input);
    if(!file_closed || file_n!=sizeof(expected_file)-1 || memcmp(file_bytes,expected_file,sizeof(expected_file)-1)) {
        bug("[WXLTFILE] FAIL bytes=%ld\n",(long)file_n);return 20;
    }
    bug("[WXLTFILE] bytes=%ld verified=1\n",(long)file_n);
#endif
    bug("%s",bytes);
#ifdef WGUI_DOCUMENT_VERIFY
    if(*session)bug("[WGUISESSION] PASS name=%s document_verified=1 stdout=%s\n",session,capture);
#endif
    bug("[WCONBOOT] stdout bytes=%ld verified=1\n",(long)n);
    bug("[WCONBOOT] observed-command-rc=%ld\n",(long)rc);return rc;
}

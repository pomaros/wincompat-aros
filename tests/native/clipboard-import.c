/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <proto/dos.h>
#include <aros/libcall.h>
#include <devices/clipboard.h>
#include <exec/io.h>
#include <stdio.h>
#include <string.h>
#include "service.h"
#include "worker.h"
static ULONG call(struct Library *base,struct PomClipRequest *r,unsigned operation)
{
    r->size=sizeof(*r);r->operation=operation;
    return AROS_LC1(ULONG,PomClipboardRequest,AROS_LCA(struct PomClipRequest *,r,A0),struct Library *,base,5,PomClipboard);
}
static int command(struct IOClipReq *io,unsigned op,void *data,unsigned length)
{io->io_Command=op;io->io_Data=(STRPTR)data;io->io_Length=length;return !DoIO((struct IORequest *)io) && !io->io_Error;}
static int publish(struct IOClipReq *io,const void *data,unsigned length)
{io->io_ClipID=0;io->io_Offset=0;return command(io,CMD_WRITE,(void *)data,length) && io->io_Actual==length && command(io,CMD_UPDATE,NULL,0);}
static int await(struct pc_worker *worker,unsigned state,struct pc_worker_result *result)
{
    for(unsigned i=0;i<200;i++) {
        if(pc_worker_poll(worker,result))return 0;
        if(result->state==state)return 1;
        if(result->state==PCW_STOPPED)return 0;
        Delay(1);
    }
    return 0;
}
int main(int argc,char **argv)
{
    static const unsigned char native[]={'F','O','R','M',0,0,0,14,'F','T','X','T','C','H','R','S',0,0,0,2,0xe9,10};
    static const unsigned char empty[]={'F','O','R','M',0,0,0,4,'F','T','X','T'};
    static const unsigned char expected[]={0xe9,0,13,0,10,0,0,0},old[]={65,0,0,0},newer[]={66,0,0,0};
    struct Library *base=NULL;struct pc_worker *worker=NULL;struct pc_worker_result result={0};
    struct PomClipRequest a={0},b={0};struct MsgPort *port=NULL;struct IOClipReq *io=NULL;
    unsigned char bytes[64];uint64_t job=0,stale=0,current=0,old_format=0;int opened=0,rc=20;
    const char *phase="startup";
    if(argc!=3)return 20;
    base=OpenLibrary((CONST_STRPTR)argv[1],1);if(!base)goto done;
    if(call(base,&a,PC_ATTACH) || call(base,&b,PC_ATTACH))goto done;
    a.thread=b.thread=1;a.window=b.window=42;
    port=CreateMsgPort();if(!port)goto done;
    io=(struct IOClipReq *)CreateIORequest(port,sizeof(*io));if(!io)goto done;
    if(OpenDevice((CONST_STRPTR)argv[2],1,(struct IORequest *)io,0))goto done;opened=1;
    worker=pc_worker_create(argv[2],1);if(!worker || !await(worker,PCW_IDLE,&result))goto done;
    phase="snapshot";
    if(call(base,&a,PC_OPEN) || call(base,&a,PC_EMPTY))goto done;
    a.format=13;a.bytes=(void *)old;a.length=sizeof(old);
    if(call(base,&a,PC_PUT) || call(base,&a,PC_CLOSE))goto done;stale=a.sequence;
    if(!publish(io,native,sizeof(native)) || pc_worker_submit(worker,PCW_IMPORT,NULL,0,&job))goto done;
    /* A second client changes Windows-side data while the sampled import is
     * outstanding. No test fixture injects bytes into the service for Native I/O. */
    phase="newer-local";
    if(call(base,&b,PC_OPEN) || call(base,&b,PC_EMPTY))goto done;
    b.format=13;b.bytes=(void *)newer;b.length=sizeof(newer);
    if(call(base,&b,PC_PUT))goto done;old_format=b.format_sequence;
    b.format=99;
    if(call(base,&b,PC_PUT) || call(base,&b,PC_CLOSE))goto done;current=b.sequence;
    if(!await(worker,PCW_COMPLETE,&result) || result.status || pc_worker_collect(worker,job,bytes,sizeof(bytes),&result) || result.bytes!=sizeof(expected) || memcmp(bytes,expected,sizeof(expected)))goto done;
    phase="reject-stale";a.sequence=stale;a.format=13;a.bytes=bytes;a.length=(uint32_t)result.bytes;
    if(call(base,&a,PC_EXTERNAL)!=PC_BUSY || a.sequence!=current || a.source!=PC_SOURCE_LOCAL)goto done;
    if(call(base,&b,PC_OPEN))goto done;
    b.format=13;b.bytes=bytes+32;b.capacity=32;
    if(call(base,&b,PC_GET) || b.length!=sizeof(newer) || memcmp(bytes+32,newer,sizeof(newer)))goto done;
    a.sequence=current;
    if(call(base,&a,PC_EXTERNAL)!=PC_BUSY || a.sequence!=current)goto done;
    if(call(base,&b,PC_CLOSE))goto done;
    phase="fresh-read";
    if(pc_worker_submit(worker,PCW_IMPORT,NULL,0,&job) || !await(worker,PCW_COMPLETE,&result) || result.status || pc_worker_collect(worker,job,bytes,sizeof(bytes),&result))goto done;
    phase="replace";a.sequence=current;a.length=(uint32_t)result.bytes;
    if(call(base,&a,PC_EXTERNAL) || a.sequence!=current+1 || a.source!=PC_SOURCE_EXTERNAL || a.owner_client || a.owner_window)goto done;
    if(call(base,&b,PC_OPEN))goto done;
    b.format=13;
    if(call(base,&b,PC_GET) || b.length!=sizeof(expected) || memcmp(bytes+32,expected,sizeof(expected)) || b.format_sequence==old_format)goto done;
    b.format=99;if(call(base,&b,PC_FORMATS) || b.length)goto done;
    b.format=13;b.bytes=(void *)newer;b.length=sizeof(newer);
    if(call(base,&b,PC_PUT) || b.source!=PC_SOURCE_LOCAL || call(base,&b,PC_CLOSE))goto done;
    phase="invalid-preserves";current=b.sequence;a.sequence=current;a.bytes=NULL;
    if(call(base,&a,PC_EXTERNAL)!=PC_INVALID || a.sequence!=current || a.source!=PC_SOURCE_LOCAL)goto done;
    a.bytes=bytes;a.length=1024*1024+1;
    if(call(base,&a,PC_EXTERNAL)!=PC_LIMIT || a.sequence!=current)goto done;
    phase="external-clear";a.sequence=current;a.format=0;a.length=0;a.bytes=NULL;
    if(call(base,&a,PC_EXTERNAL) || a.sequence!=current+1 || a.source!=PC_SOURCE_EXTERNAL)goto done;
    b.format=13;if(call(base,&b,PC_FORMATS) || b.length)goto done;
    phase="shutdown";
    if(pc_worker_stop(worker) || !await(worker,PCW_STOPPED,&result) || result.ports || result.requests || result.devices || pc_worker_join(worker))goto done;worker=NULL;
    rc=0;
done:
    if(worker){pc_worker_stop(worker);if(await(worker,PCW_STOPPED,&result))pc_worker_join(worker);else rc=20;}
    if(opened){publish(io,empty,sizeof(empty));CloseDevice((struct IORequest *)io);}
    if(io)DeleteIORequest((struct IORequest *)io);if(port)DeleteMsgPort(port);
    if(base){if(a.client && call(base,&a,PC_DETACH))rc=20;if(b.client && (call(base,&b,PC_DETACH) || b.client_count))rc=20;CloseLibrary(base);}
    if(!rc)puts("[WCLIPIMPORT] PASS native_read=1 stale_refused=1 lock_refused=1 atomic_replace=1 origin=1 cleared=1 joined=1 clients=0 resources=0");
    else printf("[WCLIPIMPORT] FAIL phase=%s\n",phase);
    return rc;
}

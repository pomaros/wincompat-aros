/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <proto/dos.h>
#include <exec/io.h>
#include <exec/tasks.h>
#include <devices/clipboard.h>
#include <aros/debug.h>
#include <stdio.h>
#include <string.h>
#include "worker.h"
static unsigned ticks;
static int command(struct IOClipReq *io,unsigned op,void *data,unsigned n)
{io->io_Command=op;io->io_Data=(STRPTR)data;io->io_Length=n;return !DoIO((struct IORequest *)io) && !io->io_Error;}
static const unsigned char native[]={'F','O','R','M',0,0,0,14,'F','T','X','T','C','H','R','S',0,0,0,2,0xe9,10};
static const unsigned char bad[]={'F','O','R','M',0,0,0,16,'F','T','X','T','U','T','F','8',0,0,0,3,0xed,0xa0,0x80,0};
static const unsigned char empty[]={'F','O','R','M',0,0,0,4,'F','T','X','T'};
static int publish(struct IOClipReq *io,const void *data,unsigned n)
{io->io_ClipID=0;io->io_Offset=0;return command(io,CMD_WRITE,(void *)data,n) && io->io_Actual==n && command(io,CMD_UPDATE,NULL,0);}
static int await(struct pc_worker *w,unsigned wanted,struct pc_worker_result *r)
{
    for(unsigned i=0;i<200;i++) {
        if(pc_worker_poll(w,r))return 0;
        if(r->state==wanted)return 1;
        if(r->state==PCW_STOPPED)return 0;
        ticks++;Delay(1);
    }
    return 0;
}
static int wait_io(struct pc_worker *w,struct pc_worker_result *r)
{
    for(unsigned i=0;i<200;i++) {
        if(pc_worker_poll(w,r) || r->state!=PCW_BUSY)return 0;
        struct Task *task=(struct Task *)r->native_task;
        if(r->io_active && task && task->tc_State==TS_WAIT && (task->tc_SigWait&SIGF_SINGLE))return 1;
        ticks++;Delay(1);
    }
    return 0;
}
int main(int argc,char **argv)
{
    static const unsigned char original[]={65,0,0xe9,0,0xac,0x20,0x3d,0xd8,0,0xde,13,0,10,0,0,0};
    static const unsigned char expected[]={0xe9,0,13,0,10,0,0,0};
    struct pc_worker *worker[2]={0};struct pc_worker_result r[2];uint64_t jobs[2]={0};
    struct MsgPort *port=NULL,*post=NULL;struct IOClipReq *io=NULL;
    unsigned char input[sizeof(original)],output[128];int opened=0,result=20;unsigned joined=0;
    const char *phase="open";
    if(argc!=2)return 20;
    port=CreateMsgPort();post=CreateMsgPort();if(!port || !post)goto done;
    io=(struct IOClipReq *)CreateIORequest(port,sizeof(*io));if(!io)goto done;
    if(OpenDevice((CONST_STRPTR)argv[1],1,(struct IORequest *)io,0))goto done;opened=1;
    phase="startup";
    for(unsigned i=0;i<2;i++) {
        worker[i]=pc_worker_create(argv[1],1);
        if(!worker[i] || !await(worker[i],PCW_IDLE,&r[i]) || !r[i].native_task || r[i].native_task==(uintptr_t)FindTask(NULL))goto done;
    }
    if(r[0].native_task==r[1].native_task)goto done;
    phase="export";memcpy(input,original,sizeof(input));
    if(pc_worker_submit(worker[0],PCW_EXPORT,input,sizeof(input),&jobs[0]))goto done;
    memset(input,0x55,sizeof(input));
    if(!await(worker[0],PCW_COMPLETE,&r[0]) || r[0].status || !r[0].committed || r[0].substitutions!=2 || r[0].version<=0)goto done;
    if(pc_worker_collect(worker[0],jobs[0],NULL,0,&r[0]) || pc_worker_cancel(worker[0],jobs[0])!=PCW_INVALID)goto done;
    phase="import";
    if(pc_worker_submit(worker[1],PCW_IMPORT,NULL,0,&jobs[1]) || !await(worker[1],PCW_COMPLETE,&r[1]) || r[1].status)goto done;
    memset(output,0x55,sizeof(output));
    if(pc_worker_collect(worker[1],jobs[1],output,1,&r[1])!=PCW_SMALL || output[0]!=0x55 || r[1].bytes!=sizeof(original))goto done;
    if(pc_worker_collect(worker[1],jobs[1],output,sizeof(output),&r[1]) || memcmp(output,original,sizeof(original)))goto done;
    phase="early-cancel";
    if(!command(io,CBD_POST,post,0) || pc_worker_submit(worker[0],PCW_IMPORT,NULL,0,&jobs[0]) || pc_worker_cancel(worker[0],jobs[0]))goto done;
    if(!await(worker[0],PCW_COMPLETE,&r[0]) || r[0].status!=PCW_CANCELLED || pc_worker_collect(worker[0],jobs[0],NULL,0,&r[0]))goto done;
    if(!publish(io,empty,sizeof(empty)))goto done;
    while(GetMsg(post)){}
    phase="two-posted";
    if(!command(io,CBD_POST,post,0))goto done;
    for(unsigned i=0;i<2;i++)if(pc_worker_submit(worker[i],PCW_IMPORT,NULL,0,&jobs[i]))goto done;
    for(unsigned i=0;i<2;i++)if(!wait_io(worker[i],&r[i]))goto done;
    if(!GetMsg(post))goto done;
    for(unsigned i=0;i<2;i++) {
        struct Task *task=(struct Task *)r[i].native_task;
        bug("[WCLIPWORKER] inspect slot=%u task=%p state=%p wait=%p saved_sp=%p reply_task=%p request=%p\n",i,task,
            &task->tc_State,&task->tc_SigWait,&task->tc_SPReg,(void *)r[i].reply_task_address,(void *)r[i].native_request);
    }
    Delay(250);
    phase="cancel-one";
    if(pc_worker_cancel(worker[0],jobs[0]) || !await(worker[0],PCW_COMPLETE,&r[0]) || r[0].status!=PCW_CANCELLED)goto done;
    if(pc_worker_collect(worker[0],jobs[0],NULL,0,&r[0]))goto done;
    for(unsigned i=0;i<10;i++) {
        if(pc_worker_poll(worker[1],&r[1]) || r[1].state!=PCW_BUSY)goto done;
        ticks++;Delay(1);
    }
    phase="unrelated-reader";
    if(!publish(io,native,sizeof(native)) || !await(worker[1],PCW_COMPLETE,&r[1]) || r[1].status)goto done;
    if(pc_worker_collect(worker[1],jobs[1],output,sizeof(output),&r[1]) || r[1].bytes!=sizeof(expected) || memcmp(output,expected,sizeof(expected)))goto done;
    phase="malformed";
    if(!publish(io,bad,sizeof(bad)) || pc_worker_submit(worker[1],PCW_IMPORT,NULL,0,&jobs[1]) || !await(worker[1],PCW_COMPLETE,&r[1]) || r[1].status!=PCW_TEXT || r[1].bytes)goto done;
    if(pc_worker_collect(worker[1],jobs[1],NULL,0,&r[1]))goto done;
    phase="stop-read";
    if(!command(io,CBD_POST,post,0) || pc_worker_submit(worker[1],PCW_IMPORT,NULL,0,&jobs[1]) || !wait_io(worker[1],&r[1]))goto done;
    if(!GetMsg(post) || pc_worker_stop(worker[1]))goto done;
    if(!await(worker[1],PCW_STOPPED,&r[1]) || r[1].ports || r[1].requests || r[1].devices || r[1].native_request)goto done;
    if(pc_worker_join(worker[1]))goto done;worker[1]=NULL;joined++;
    if(pc_worker_stop(worker[0]) || !await(worker[0],PCW_STOPPED,&r[0]) || r[0].ports || r[0].requests || r[0].devices)goto done;
    if(pc_worker_join(worker[0]))goto done;worker[0]=NULL;joined++;
    if(!publish(io,empty,sizeof(empty)) || ticks<10)goto done;
    result=0;
done:
    for(unsigned i=0;i<2;i++)if(worker[i]) {
        pc_worker_stop(worker[i]);
        if(!await(worker[i],PCW_STOPPED,&r[i]) && opened){publish(io,empty,sizeof(empty));await(worker[i],PCW_STOPPED,&r[i]);}
        if(r[i].state==PCW_STOPPED && !pc_worker_join(worker[i]))joined++;
    }
    if(opened){publish(io,empty,sizeof(empty));CloseDevice((struct IORequest *)io);}
    if(io)DeleteIORequest((struct IORequest *)io);
    if(post){while(GetMsg(post)){}DeleteMsgPort(post);}
    if(port)DeleteMsgPort(port);
    if(!result)printf("[WCLIPWORKER] PASS export=1 imports=2 early_cancel=1 isolated_cancel=1 stop_read=1 malformed=1 joined=2 resources=0 ticks=%u\n",ticks);
    else printf("[WCLIPWORKER] FAIL phase=%s joined=%u\n",phase,joined);
    return result;
}

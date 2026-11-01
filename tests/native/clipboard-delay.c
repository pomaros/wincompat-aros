/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Controlled posted clipboard read, debugger rendezvous and normal rescue. */
#include <proto/exec.h>
#include <proto/dos.h>
#include <exec/tasks.h>
#include <devices/clipboard.h>
#include <exec/io.h>
#include <exec/errors.h>
#include <aros/debug.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
struct connection {struct MsgPort *port;struct IOClipReq *request;int opened;};
static const char *path;
static unsigned ports,requests,devices;
static const unsigned char empty[]={'F','O','R','M',0,0,0,4,'F','T','X','T'};
static int command(struct IOClipReq *r,unsigned op,void *bytes,unsigned length)
{r->io_Command=op;r->io_Data=(STRPTR)bytes;r->io_Length=length;return !DoIO((struct IORequest *)r) && !r->io_Error;}
static int connect_device(struct connection *c)
{
    memset(c,0,sizeof(*c));c->port=CreateMsgPort();if(!c->port)return 0;ports++;
    c->request=(struct IOClipReq *)CreateIORequest(c->port,sizeof(*c->request));if(!c->request)return 0;requests++;
    if(OpenDevice((CONST_STRPTR)path,1,(struct IORequest *)c->request,0))return 0;
    c->opened=1;devices++;return c->port->mp_SigTask==FindTask(NULL);
}
static void close_device(struct connection *c)
{
    if(c->opened){CloseDevice((struct IORequest *)c->request);devices--;}
    if(c->request){DeleteIORequest((struct IORequest *)c->request);requests--;}
    if(c->port){DeleteMsgPort(c->port);ports--;}
}
static int publish(struct connection *c)
{
    c->request->io_ClipID=0;c->request->io_Offset=0;
    return command(c->request,CMD_WRITE,(void *)empty,sizeof(empty)) &&
        c->request->io_Actual==sizeof(empty) && command(c->request,CMD_UPDATE,NULL,0);
}
struct reader_state {struct connection connection;struct Task *task;unsigned entered,done,release;int ok,aborted;};
static void *reader(void *arg)
{
    struct reader_state *s=arg;unsigned char bytes[sizeof(empty)];
    s->task=FindTask(NULL);
    if(!connect_device(&s->connection))goto done;
    s->connection.request->io_ClipID=0;s->connection.request->io_Offset=0;
    __atomic_store_n(&s->entered,1,__ATOMIC_RELEASE);
    int success=command(s->connection.request,CMD_READ,bytes,sizeof(bytes));
    if(!success) {
        s->aborted=s->connection.request->io_Error==IOERR_ABORTED &&
            s->connection.request->io_Actual==0 && s->connection.request->io_ClipID==-1;
        goto done;
    }
    if(s->connection.request->io_Actual!=sizeof(bytes) || memcmp(bytes,empty,sizeof(bytes)))goto done;
    if(!command(s->connection.request,CMD_READ,bytes,sizeof(bytes)) || s->connection.request->io_Actual || s->connection.request->io_ClipID!=-1)goto done;
    s->ok=1;
done:
    /* The parent performs AbortIO only while this request is inside DoIO.
     * Keep it allocated until join so the test can inspect error/status. */
    __atomic_store_n(&s->done,1,__ATOMIC_RELEASE);
    while(!__atomic_load_n(&s->release,__ATOMIC_ACQUIRE))Delay(1);
    close_device(&s->connection);return NULL;
}
int main(int argc,char **argv)
{
    struct connection writer={0};struct reader_state state={0};struct MsgPort *post=NULL;
    struct Message *message=NULL;pthread_t task;int started=0,joined=0,result=20,rescued=0,expect_abort;
    const char *phase="open";
    if(argc!=3)return 20;path=argv[1];expect_abort=!strcmp(argv[2],"abort");
    if(!connect_device(&writer))goto done;
    post=CreateMsgPort();if(!post)goto done;ports++;
    writer.request->io_ClipID=0;
    phase="post";if(!command(writer.request,CBD_POST,post,0))goto done;
    phase="create";if(pthread_create(&task,NULL,reader,&state))goto done;started=1;
    phase="posted-read";
    for(unsigned i=0;i<100;i++) {
        message=GetMsg(post);if(message)break;Delay(1);
    }
    if(!message || !__atomic_load_n(&state.entered,__ATOMIC_ACQUIRE))goto done;
    Delay(5);
    if(__atomic_load_n(&state.done,__ATOMIC_ACQUIRE) || state.task==FindTask(NULL))goto done;
    bug("[WCLIPDELAY] inspect task=%p state=%p wait=%p saved_sp=%p reply_task=%p request=%p\n",
        state.task,&state.task->tc_State,&state.task->tc_SigWait,&state.task->tc_SPReg,
        &state.connection.port->mp_SigTask,state.connection.request);
    /* Independent host debugger stops both CPUs and reads the actual waiter.
     * Delay remains bounded if the observer fails; the parent rescues the read. */
    Delay(250);
    phase="abort";AbortIO((struct IORequest *)state.connection.request);
    for(unsigned i=0;i<10 && !__atomic_load_n(&state.done,__ATOMIC_ACQUIRE);i++)Delay(1);
    if(expect_abort) {
        if(!__atomic_load_n(&state.done,__ATOMIC_ACQUIRE) || !state.aborted)goto done;
    } else {
        if(__atomic_load_n(&state.done,__ATOMIC_ACQUIRE))goto done;
        if(!publish(&writer))goto done;rescued=1;
    }
    phase="join";__atomic_store_n(&state.release,1,__ATOMIC_RELEASE);if(pthread_join(task,NULL))goto done;joined=1;
    if(expect_abort?!state.aborted:!state.ok)goto done;
    if(!publish(&writer))goto done;
    result=0;
done:
    if(started && !joined) {
        if(publish(&writer))rescued=1;
        __atomic_store_n(&state.release,1,__ATOMIC_RELEASE);
        if(!pthread_join(task,NULL))joined=1;
    }
    if(post){while(GetMsg(post)){}DeleteMsgPort(post);ports--;}
    close_device(&writer);
    if(ports || requests || devices)result=20;
    if(!result)printf("[WCLIPDELAY] PASS abort=%u rescue=%u joined=1 ports=0 requests=0 devices=0\n",expect_abort,rescued);
    else printf("[WCLIPDELAY] FAIL phase=%s joined=%u\n",phase,joined);
    return result;
}

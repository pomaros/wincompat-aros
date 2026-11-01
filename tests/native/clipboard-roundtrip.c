/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Native clipboard.device substrate proof, not Windows clipboard execution. */
#include <proto/exec.h>
#include <devices/clipboard.h>
#include <exec/io.h>
#include <aros/debug.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
struct connection {struct MsgPort *port;struct IOClipReq *request;int opened;};
static unsigned ports,requests,devices;
static const char *device_path;
static int connect_clip(struct connection *c)
{
    memset(c,0,sizeof(*c));c->port=CreateMsgPort();if(!c->port)return 0;++ports;
    c->request=(struct IOClipReq *)CreateIORequest(c->port,sizeof(*c->request));if(!c->request)return 0;++requests;
    if(OpenDevice((CONST_STRPTR)device_path,1,(struct IORequest *)c->request,0))return 0;
    ++devices;c->opened=1;return c->port->mp_SigTask==FindTask(NULL);
}
static void disconnect_clip(struct connection *c)
{
    if(c->opened){CloseDevice((struct IORequest *)c->request);--devices;}
    if(c->request){DeleteIORequest((struct IORequest *)c->request);--requests;}
    if(c->port){DeleteMsgPort(c->port);--ports;}
    memset(c,0,sizeof(*c));
}
static int command(struct IOClipReq *r,unsigned cmd,void *data,unsigned length)
{
    r->io_Command=cmd;r->io_Data=(STRPTR)data;r->io_Length=length;
    return !DoIO((struct IORequest *)r) && !r->io_Error;
}
static LONG current_id(struct IOClipReq *r,unsigned cmd)
{return command(r,cmd,NULL,0)?r->io_ClipID:-1;}
static int publish(struct connection *c,const unsigned char *bytes,unsigned length,LONG *id)
{
    struct IOClipReq *r=c->request;r->io_ClipID=0;r->io_Offset=0;
    if(!command(r,CMD_WRITE,(void *)bytes,length) || r->io_Actual!=length)return 0;
    *id=r->io_ClipID;
    return *id>0 && command(r,CMD_UPDATE,NULL,0) && r->io_ClipID==-1 && current_id(r,CBD_CURRENTWRITEID)==*id;
}
struct reader {const unsigned char *expected;unsigned length;LONG id,read_id;struct Task *task;int ok;};
static void *read_clip(void *arg)
{
    struct reader *proof=arg;struct connection c;unsigned char bytes[64]={0},chunk[7];unsigned length=0;int ok=0,eof=0;
    proof->task=FindTask(NULL);
    if(!connect_clip(&c))goto done;
    if(current_id(c.request,CBD_CURRENTREADID)!=proof->id || current_id(c.request,CBD_CURRENTWRITEID)!=proof->id)goto done;
    c.request->io_ClipID=0;c.request->io_Offset=0;
    for(unsigned i=0;i<16;++i) {
        if(!command(c.request,CMD_READ,chunk,sizeof(chunk)))goto done;
        unsigned n=c.request->io_Actual;if(n>sizeof(chunk) || n>sizeof(bytes)-length)goto done;
        if(!n){eof=1;ok=c.request->io_ClipID==-1 && length==proof->length && !memcmp(bytes,proof->expected,length);break;}
        if(!length)proof->read_id=c.request->io_ClipID;
        memcpy(bytes+length,chunk,n);length+=n;
    }
    if(!eof)goto done;
    if(current_id(c.request,CBD_CURRENTWRITEID)!=proof->id)ok=0;
done:
    /* EOF releases the device's retained read semaphore. Drain before close if
     * a content check failed, without manufacturing a device completion. */
    if(c.opened && c.request->io_Command==CMD_READ && c.request->io_ClipID>0)
        for(unsigned i=0;i<16 && c.request->io_ClipID>0;++i)if(!command(c.request,CMD_READ,NULL,64))break;
    proof->ok=ok;disconnect_clip(&c);return NULL;
}
int main(int argc,char **argv)
{
    static const unsigned char first[]={'F','O','R','M',0,0,0,26,'F','T','X','T','C','H','R','S',0,0,0,13,'W','i','n','e',' ','o','n',' ','A','R','O','S','!',0};
    static const unsigned char second[]={'F','O','R','M',0,0,0,26,'F','T','X','T','C','H','R','S',0,0,0,13,'N','a','t','i','v','e',' ','s','h','a','r','e','d',0};
    static const unsigned char empty[]={'F','O','R','M',0,0,0,4,'F','T','X','T'};
    struct connection writer;unsigned joined=0,different_read_id=0;LONG old=0,id=0;int result=20;const char *phase="open";
    if(argc!=2)return 20;device_path=argv[1];
    if(!connect_clip(&writer))goto done;
    for(unsigned i=0;i<2;++i) {
        const unsigned char *bytes=i?second:first;unsigned length=i?sizeof(second):sizeof(first);
        phase="publish";if(!publish(&writer,bytes,length,&id) || id==old)goto done;old=id;
        for(unsigned reader=0;reader<2;++reader) {
            struct reader proof={bytes,length,id,0,NULL,0};pthread_t thread;
            phase="reader-create";if(pthread_create(&thread,NULL,read_clip,&proof))goto done;
            phase="reader-join";if(pthread_join(thread,NULL))goto done;++joined;
            phase="reader-content";if(!proof.ok || !proof.task || proof.task==FindTask(NULL) || current_id(writer.request,CBD_CURRENTWRITEID)!=id)goto done;
            if(proof.read_id!=id)different_read_id=1;
        }
    }
    phase="clear";if(!publish(&writer,empty,sizeof(empty),&id))goto done;
    phase="read-handle-version";if(!different_read_id)goto done;
    result=0;
done:
    if(result)bug("[WCLIPNATIVE] FAIL phase=%s joined=%u id=%ld io=%ld\n",phase,joined,(long)id,writer.request?(long)writer.request->io_Error:-1L);
    if(result && writer.opened && writer.request->io_Command==CMD_WRITE && writer.request->io_ClipID>0)command(writer.request,CMD_UPDATE,NULL,0);
    disconnect_clip(&writer);
    if(ports || requests || devices)return 20;
    if(!result)puts("[WCLIPNATIVE] PASS unit=1 writers=1 readers=4 joined=4 ftxt=1 version=1 read_ids=1 ports=0 requests=0 devices=0");
    return result;
}

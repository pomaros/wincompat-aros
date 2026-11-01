/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Actual Native clipboard.device text conversion; not Wine/device integration. */
#include <proto/exec.h>
#include <devices/clipboard.h>
#include <exec/io.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include "text.h"
struct connection {struct MsgPort *port;struct IOClipReq *request;int opened;};
static const char *path;
static unsigned ports,requests,devices;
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
static LONG version(struct IOClipReq *r)
{return command(r,CBD_CURRENTWRITEID,NULL,0)?r->io_ClipID:-1;}
static int publish(struct connection *c,const void *bytes,unsigned length,LONG *id)
{
    c->request->io_ClipID=0;c->request->io_Offset=0;
    if(!command(c->request,CMD_WRITE,(void *)bytes,length) || c->request->io_Actual!=length)return 0;
    *id=c->request->io_ClipID;
    return *id>0 && command(c->request,CMD_UPDATE,NULL,0) && c->request->io_ClipID==-1 && version(c->request)==*id;
}
struct proof {const unsigned char *expected;size_t length;LONG version;int status,ok;struct Task *task;};
static void *reader(void *arg)
{
    struct proof *p=arg;struct connection c;unsigned char raw[512],decoded[128];size_t used=0,needed;
    int eof=0;p->task=FindTask(NULL);
    if(!connect_device(&c))goto done;
    if(version(c.request)!=p->version)goto done;
    c.request->io_ClipID=0;c.request->io_Offset=0;
    for(unsigned i=0;i<65;i++) {
        unsigned char chunk[8];if(!command(c.request,CMD_READ,chunk,sizeof(chunk)))goto done;
        size_t n=c.request->io_Actual;if(n>sizeof(chunk) || used+n>sizeof(raw))goto done;
        if(!n){eof=c.request->io_ClipID==-1;break;}
        memcpy(raw+used,chunk,n);used+=n;
    }
    if(!eof || version(c.request)!=p->version)goto done;
    memset(decoded,0x55,sizeof(decoded));
    if(pc_text_import(raw,used,decoded,sizeof(decoded),&needed)!=p->status)goto done;
    if(p->status==PC_TEXT_OK) {
        if(needed!=p->length || memcmp(decoded,p->expected,needed))goto done;
    } else for(size_t i=0;i<sizeof(decoded);i++)if(decoded[i]!=0x55)goto done;
    p->ok=1;
done:
    /* Fixtures are at most512 bytes. Drain the test's retained read session on
     * assertion failure before closing; this is not general cancellation. */
    if(c.opened && c.request->io_Command==CMD_READ && c.request->io_ClipID>0)
        for(unsigned i=0;i<65 && c.request->io_ClipID>0;i++)if(!command(c.request,CMD_READ,NULL,8))break;
    close_device(&c);return NULL;
}
int main(int argc,char **argv)
{
    static const unsigned char unicode[]={65,0,0xe9,0,0xac,0x20,0x3d,0xd8,0,0xde,13,0,10,0,0,0};
    static const unsigned char native[]={ 'F','O','R','M',0,0,0,14,'F','T','X','T','C','H','R','S',0,0,0,2,0xe9,10 };
    static const unsigned char expected[]={0xe9,0,13,0,10,0,0,0};
    static const unsigned char malformed[]={ 'F','O','R','M',0,0,0,16,'F','T','X','T','U','T','F','8',0,0,0,3,0xed,0xa0,0x80,0 };
    static const unsigned char empty[]={ 'F','O','R','M',0,0,0,4,'F','T','X','T' };
    unsigned char exported[128];size_t bytes,substitutions;unsigned joined=0;
    struct connection c={0};LONG id=0,previous=0;int result=20;const char *phase="encode";
    if(argc!=2)return 20;path=argv[1];
    if(pc_text_export(unicode,sizeof(unicode),exported,sizeof(exported),&bytes,&substitutions)!=PC_TEXT_OK || substitutions!=2)goto done;
    phase="open";if(!connect_device(&c))goto done;
    for(unsigned i=0;i<3;i++) {
        const void *data=i==0?exported:i==1?native:malformed;
        unsigned length=i==0?(unsigned)bytes:i==1?sizeof(native):sizeof(malformed);
        struct proof proof={i==0?unicode:expected,i==0?sizeof(unicode):sizeof(expected),0,i==2?PC_TEXT_INVALID:PC_TEXT_OK,0,NULL};pthread_t task;
        phase="publish";if(!publish(&c,data,length,&id) || id==previous)goto done;previous=id;proof.version=id;
        phase="reader";if(pthread_create(&task,NULL,reader,&proof))goto done;
        phase="join";if(pthread_join(task,NULL))goto done;joined++;
        phase="decode";if(!proof.ok || !proof.task || proof.task==FindTask(NULL))goto done;
    }
    phase="clear";if(!publish(&c,empty,sizeof(empty),&id))goto done;
    if(joined!=3)goto done;
    result=0;
done:
    close_device(&c);if(ports || requests || devices)result=20;
    if(!result)puts("[WCLIPTEXT] PASS unit=1 unicode=1 legacy=1 malformed=1 substitutions=2 joined=3 ports=0 requests=0 devices=0");
    else printf("[WCLIPTEXT] FAIL phase=%s\n",phase);
    return result;
}

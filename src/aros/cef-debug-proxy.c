/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/kernel.h>
#include <proto/task.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <aros/debug.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
int __stack=131072;
struct Library *SocketBase;
APTR KernelBase,TaskResBase;
#define COUNT 8
#define CAP 16384
#define WORDS (65536/32)
static ULONG rb[WORDS],wb[WORDS];
struct buffer {char data[CAP];unsigned start,len;unsigned long long received,sent;};
struct connection {int front,back,pending,eof;unsigned id;time_t opened,last;struct buffer up,down;};
static struct connection cs[COUNT];
static int valid(int fd){return fd>=0 && fd<65536;}
static void mark(ULONG *bits,int fd,int *high){bits[fd/32]|=1UL<<(fd%32);if(fd>*high)*high=fd;}
static int ready(ULONG *bits,int fd){return (bits[fd/32]>>(fd%32))&1;}
static int nonblocking(int fd){ULONG one=1;return IoctlSocket(fd,FIONBIO,(char *)&one)==0;}
static void close_connection(struct connection *c,const char *why){bug("[CEFPROXY2] id=%u close=%s up_pending=%u down_pending=%u received=%llu/%llu sent=%llu/%llu\n",c->id,why,c->up.len,c->down.len,c->up.received,c->down.received,c->up.sent,c->down.sent);CloseSocket(c->front);CloseSocket(c->back);memset(c,0,sizeof(*c));c->front=c->back=-1;}
static int receive_bytes(int fd,struct buffer *b,unsigned id,const char *direction){
 if(b->start && b->start+b->len==CAP){memmove(b->data,b->data+b->start,b->len);b->start=0;}
 int n=recv(fd,b->data+b->start+b->len,CAP-b->start-b->len,0);
 if(n<0)return Errno()==35?1:-1;
 if(!n)return 0;
 b->len+=n;b->received+=n;(void)id;(void)direction;return 1;
}
static int send_bytes(int fd,struct buffer *b,unsigned id,const char *direction){
 int n=send(fd,b->data+b->start,b->len,0);
 if(n<0)return Errno()==35?1:0;
 if(!n)return 0;
 b->start+=n;b->len-=n;if(!b->len)b->start=0;
 b->sent+=n;(void)id;(void)direction;return 1;
}
int main(int argc,char **argv){
 char *tail=NULL;long seconds=argc>=2?strtol(argv[1],&tail,10):14400;
 if(argc>3 || (tail && *tail) || seconds<60 || seconds>43200)return 20;
 long port=9224;
 if(argc==3){port=strtol(argv[2],&tail,10);if(*tail || port<1024 || port>65535 || port==9222)return 20;}
 KernelBase=OpenResource((CONST_STRPTR)"kernel.resource");TaskResBase=OpenResource((CONST_STRPTR)"task.resource");if(!KernelBase||!TaskResBase)return 20;
 APTR mask=KrnAllocCPUMask();if(!mask)return 20;KrnClearCPUMask(mask);KrnGetCPUMask(0,mask);int pinned=SetTaskAffinity(NULL,mask);KrnFreeCPUMask(mask);if(!pinned)return 20;while(KrnGetCPUNumber()!=0)KrnSwitch();
 SocketBase=OpenLibrary((CONST_STRPTR)"bsdsocket.library",0);if(!SocketBase)return 20;
 int listener=socket(AF_INET,SOCK_STREAM,0);if(!valid(listener))return 21;
 struct sockaddr_in addr;memset(&addr,0,sizeof(addr));addr.sin_len=sizeof(addr);addr.sin_family=AF_INET;addr.sin_port=htons((unsigned short)port);
 if(bind(listener,(struct sockaddr *)&addr,sizeof(addr))||listen(listener,COUNT)||!nonblocking(listener)){CloseSocket(listener);return 22;}
 for(unsigned i=0;i<COUNT;i++)cs[i].front=cs[i].back=-1;
 time_t end=time(NULL)+seconds;unsigned next=0;bug("[CEFPROXY2] ready port=%ld loopback=9222 limit=%ld slots=%u\n",port,seconds,COUNT);
 while(time(NULL)<end){
  memset(rb,0,sizeof(rb));memset(wb,0,sizeof(wb));int high=listener;mark(rb,listener,&high);
  for(unsigned i=0;i<COUNT;i++){struct connection *c=&cs[i];if(c->front<0)continue;
   if(c->pending){mark(wb,c->back,&high);continue;}
   if(c->up.len<CAP)mark(rb,c->front,&high);
   if(!c->eof && c->down.len<CAP)mark(rb,c->back,&high);
   if(c->up.len)mark(wb,c->back,&high);
   if(c->down.len)mark(wb,c->front,&high);
  }
  struct timeval tv;memset(&tv,0,sizeof(tv));tv.tv_sec=1;if(WaitSelect(high+1,(fd_set *)rb,(fd_set *)wb,NULL,&tv,NULL)<0)break;
  for(unsigned i=0;i<COUNT;i++){struct connection *c=&cs[i];if(c->front<0)continue;
   if(c->pending){
    if(ready(wb,c->back)){int error=0; socklen_t n=sizeof(error);if(getsockopt(c->back,SOL_SOCKET,SO_ERROR,&error,&n)||error){close_connection(c,"connect-error");continue;}c->pending=0;bug("[CEFPROXY2] id=%u connected\n",c->id);}
    else if(time(NULL)-c->opened>10)close_connection(c,"connect-deadline");
    continue;
   }
   if(ready(rb,c->front)){int n=receive_bytes(c->front,&c->up,c->id,"host");if(n<=0){close_connection(c,n?"host-error":"host-eof");continue;}}
   if(ready(rb,c->back)){int n=receive_bytes(c->back,&c->down,c->id,"cef");if(n<0){close_connection(c,"cef-error");continue;}if(!n)c->eof=1;}
   if(c->up.len && ready(wb,c->back) && !send_bytes(c->back,&c->up,c->id,"cef")){close_connection(c,"send-cef");continue;}
   if(c->down.len && ready(wb,c->front) && !send_bytes(c->front,&c->down,c->id,"host")){close_connection(c,"send-host");continue;}
   if(c->eof && !c->down.len){close_connection(c,"cef-eof");continue;}
  }
  if(ready(rb,listener)){
   int front=accept(listener,NULL,NULL);if(!valid(front)){if(front>=0)CloseSocket(front);continue;}
   struct connection *c=NULL;for(unsigned i=0;i<COUNT;i++)if(cs[i].front<0){c=&cs[i];break;}
   if(!c){static unsigned refused;if(refused++<8)bug("[CEFPROXY2] admission full slots=%u\n",COUNT);CloseSocket(front);continue;}
   int back=socket(AF_INET,SOCK_STREAM,0);if(!valid(back)||!nonblocking(front)||!nonblocking(back)){if(back>=0)CloseSocket(back);CloseSocket(front);continue;}
   memset(c,0,sizeof(*c));c->front=front;c->back=back;c->id=++next;c->opened=c->last=time(NULL);
   addr.sin_port=htons(9222);addr.sin_addr.s_addr=htonl(0x7f000001);
   int r=connect(back,(struct sockaddr *)&addr,sizeof(addr));if(r && Errno()!=36){close_connection(c,"connect-immediate");continue;}c->pending=r!=0;
   bug("[CEFPROXY2] id=%u accepted front=%d back=%d pending=%d\n",c->id,front,back,c->pending);
  }
 }
 for(unsigned i=0;i<COUNT;i++)if(cs[i].front>=0)close_connection(&cs[i],"bound");CloseSocket(listener);CloseLibrary(SocketBase);bug("[CEFPROXY2] done\n");return 0;
}

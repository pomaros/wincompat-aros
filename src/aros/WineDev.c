/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
/* Development transport inside an owned QEMU guest. Uses the existing native
 * TCP stack; it is unrelated to Windows Winsock/HTTPS qualification. */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/kernel.h>
#include <proto/task.h>
#include <proto/bsdsocket.h>
#include <dos/dostags.h>
#include <dos/dosextens.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <aros/debug.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct Library *SocketBase;
APTR KernelBase,TaskResBase;
static uint32_t table[256];
static uint32_t crc(uint32_t v,const unsigned char *p,size_t n)
{while(n--)v=table[(v^*p++)&255]^(v>>8);return v;}
static uint32_t get32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(unsigned char *p,uint32_t v)
{for(unsigned i=0;i<4;++i)p[i]=(unsigned char)(v>>(i*8));}
static int read_all(int s,void *data,size_t n)
{
 unsigned char *p=data;
 while(n){int got=recv(s,p,(int)(n>32768?32768:n),0);if(got<=0)return 0;p+=got;n-=(size_t)got;}
 return 1;
}
static int write_all(int s,const void *data,size_t n)
{
 const unsigned char *p=data;
 while(n){int got=send(s,p,(int)(n>32768?32768:n),0);if(got<=0)return 0;p+=got;n-=(size_t)got;}
 return 1;
}
static int reply(int s,uint32_t status,uint32_t size,uint32_t sum,uint32_t result)
{unsigned char h[16];put32(h,status);put32(h+4,size);put32(h+8,sum);put32(h+12,result);return write_all(s,h,sizeof(h));}
static int owned_path(const char *p)
{
 if(strstr(p,"..")||strchr(p,'\n')||strchr(p,'\r'))return 0;
 return !strncmp(p,"VMWORK0:",8)||!strncmp(p,"RAM:WDev/",9);
}
/* A reader of a control file may briefly keep the destination locked. Keep
 * its old contents until the verified replacement has acquired its name. */
struct retained_file {struct retained_file *next;char path[272];};
static struct retained_file *retained_files;
static void cleanup_retained_files(void)
{
 struct retained_file **link=&retained_files;
 while(*link){
  struct retained_file *file=*link;
  if(DeleteFile((CONST_STRPTR)file->path)||IoErr()==ERROR_OBJECT_NOT_FOUND){
   *link=file->next;free(file);
  }else link=&file->next;
 }
}
static int install_file(const char *temporary,const char *path)
{
 struct retained_file *saved=malloc(sizeof(*saved));
 if(!saved){SetIoErr(ERROR_NO_FREE_STORE);return 0;}
 char previous[272];size_t length=strlen(path);int moved=0,ready=0;
 memcpy(previous,path,length);memcpy(previous+length,".wdev-old",10);
 for(unsigned attempt=0;attempt<250;++attempt){
  if(Rename((CONST_STRPTR)path,(CONST_STRPTR)previous)){moved=1;ready=1;break;}
  LONG error=IoErr();
  if(error==ERROR_OBJECT_NOT_FOUND){ready=1;break;}
  if(error!=ERROR_OBJECT_IN_USE){free(saved);SetIoErr(error);return 0;}
  Delay(1);
 }
 if(!ready){free(saved);SetIoErr(ERROR_OBJECT_IN_USE);return 0;}
 if(!Rename((CONST_STRPTR)temporary,(CONST_STRPTR)path)){
  LONG error=IoErr();
  if(moved&&!Rename((CONST_STRPTR)previous,(CONST_STRPTR)path))
   bug("[WDEV] rollback retained at %s error=%ld\n",previous,(long)IoErr());
  free(saved);SetIoErr(error);return 0;
 }
 if(moved&&!DeleteFile((CONST_STRPTR)previous)){
  memcpy(saved->path,previous,strlen(previous)+1);saved->next=retained_files;retained_files=saved;
  bug("[WDEV] installed; previous retained at %s error=%ld\n",previous,(long)IoErr());
 }else free(saved);
 return 1;
}
static BPTR read_installed(const char *path)
{
 for(unsigned attempt=0;attempt<250;++attempt){
  BPTR file=Open((CONST_STRPTR)path,MODE_OLDFILE);
  if(file)return file;
  if(IoErr()!=ERROR_OBJECT_IN_USE)return 0;
  Delay(1);
 }
 SetIoErr(ERROR_OBJECT_IN_USE);return 0;
}
int main(void)
{
 KernelBase=OpenResource((CONST_STRPTR)"kernel.resource");if(!KernelBase)return 20;
 TaskResBase=OpenResource((CONST_STRPTR)"task.resource");if(!TaskResBase)return 20;
 APTR mask=KrnAllocCPUMask();if(!mask)return 20;
 KrnClearCPUMask(mask);KrnGetCPUMask(0,mask);int pinned=SetTaskAffinity(NULL,mask);KrnFreeCPUMask(mask);if(!pinned)return 20;
 while(KrnGetCPUNumber()!=0)KrnSwitch();
 for(unsigned i=0;i<256;++i){uint32_t v=i;for(unsigned j=0;j<8;++j)v=(v>>1)^((v&1)?UINT32_C(0xedb88320):0);table[i]=v;}
 for(unsigned i=0;i<1500;++i){Forbid();int ready=FindPort((CONST_STRPTR)"AROSTCP")!=NULL;Permit();if(ready)break;Delay(1);}
 SocketBase=OpenLibrary((CONST_STRPTR)"bsdsocket.library",0);if(!SocketBase)return 20;
 struct sockaddr_in address;memset(&address,0,sizeof(address));address.sin_len=sizeof(address);address.sin_family=AF_INET;
 address.sin_port=htons(18861);address.sin_addr.s_addr=htonl(UINT32_C(0x0a000202));
 int stop=0,s;
reconnect:
 s=-1;
 for(unsigned i=0;i<120;++i){s=socket(AF_INET,SOCK_STREAM,0);if(s>=0&&!connect(s,(struct sockaddr *)&address,sizeof(address)))break;if(s>=0)CloseSocket(s);s=-1;Delay(50);}
 if(s<0){bug("[WDEV] reconnect retry\n");goto reconnect;}
 unsigned char buffer[4096],header[16];
 if(!reply(s,UINT32_C(0x57444556),1,0,0))goto done;
 bug("[WDEV] ready native_tcp=1 cpu=0 put_flush=1 final_readback=1\n");
 while(read_all(s,header,sizeof(header))){
  cleanup_retained_files();
  uint32_t kind=get32(header),length=get32(header+4),expected=get32(header+8),names=get32(header+12);
  if(kind==1){
   char path[256],temporary[272];
   if(!names||names>=sizeof(path)||length>UINT32_C(512)*1024*1024||!read_all(s,path,names))break;
   path[names]=0;if(strlen(path)!=names||!owned_path(path))break;
   memcpy(temporary,path,names);memcpy(temporary+names,".wdev-part",11);
   BPTR file=Open((CONST_STRPTR)temporary,MODE_NEWFILE);if(!file)break;
   uint32_t left=length,sum=UINT32_MAX;int okay=1;
   while(left){size_t n=left>sizeof(buffer)?sizeof(buffer):left;if(!read_all(s,buffer,n)){okay=0;break;}if(Write(file,buffer,(LONG)n)!=(LONG)n){okay=0;break;}sum=crc(sum,buffer,n);left-=(uint32_t)n;}
   if(!Close(file))okay=0;sum^=UINT32_MAX;
   if(!okay||left||sum!=expected){DeleteFile((CONST_STRPTR)temporary);break;}
   file=Open((CONST_STRPTR)temporary,MODE_OLDFILE);if(!file)break;
   uint32_t actual=0,verified=UINT32_MAX;LONG n;
   while((n=Read(file,buffer,sizeof(buffer)))>0){verified=crc(verified,buffer,(size_t)n);actual+=(uint32_t)n;}
   LONG closed=Close(file);okay=n==0&&closed;verified^=UINT32_MAX;
   if(!okay||actual!=length||verified!=expected){DeleteFile((CONST_STRPTR)temporary);break;}
   /* Windows must be stopped before replacing a DLL it could still read. */
   if(!install_file(temporary,path)){
    uint32_t error=(uint32_t)IoErr();DeleteFile((CONST_STRPTR)temporary);
    bug("[WDEV] replace refused error=%lu path=%s\n",(unsigned long)error,path);
    if(!reply(s,1,0,0,error))break;
    continue;
   }
   struct MsgPort *handler=DeviceProc((CONST_STRPTR)path);
   if(!handler || !DoPkt(handler,ACTION_FLUSH,0,0,0,0,0)){
    uint32_t error=(uint32_t)IoErr();
    bug("[WDEV] flush refused error=%lu path=%s\n",(unsigned long)error,path);
    if(!reply(s,1,0,0,error))break;
    continue;
   }
   /* Verify the installed name after the filesystem has committed it. The
    * temporary file alone does not prove a durable replacement. */
   file=read_installed(path);
   if(!file){
    uint32_t error=(uint32_t)IoErr();
    bug("[WDEV] readback refused error=%lu path=%s\n",(unsigned long)error,path);
    if(!reply(s,1,0,0,error))break;
    continue;
   }
   actual=0;verified=UINT32_MAX;
   while((n=Read(file,buffer,sizeof(buffer)))>0){verified=crc(verified,buffer,(size_t)n);actual+=(uint32_t)n;}
   closed=Close(file);verified^=UINT32_MAX;
   if(n || !closed || actual!=length || verified!=expected){
    bug("[WDEV] readback differs bytes=%lu expected=%lu path=%s\n",(unsigned long)actual,(unsigned long)length,path);
    if(!reply(s,2,actual,verified,(uint32_t)IoErr()))break;
    continue;
   }
   bug("[WDEV] put bytes=%lu crc=%08lx path=%s\n",(unsigned long)actual,(unsigned long)verified,path);
   if(!reply(s,0,actual,verified,0))break;
  }else if(kind==2){
   char command[1024];if(!length||length>=sizeof(command)||names||!read_all(s,command,length))break;
   command[length]=0;if(strlen(command)!=length)break;
   LONG result=SystemTags((CONST_STRPTR)command,TAG_END);
   bug("[WDEV] command rc=%ld text=%s\n",(long)result,command);
   if(!reply(s,0,0,0,(uint32_t)result))break;
  }else if(kind==5){
   /* get: names bytes of path; reply header (status, size, crc, 0), then the bytes */
   char path[256];
   if(length||!names||names>=sizeof(path)||!read_all(s,path,names))break;
   path[names]=0;
   /* a path outside the agent's area is refused, not a protocol error */
   if(strlen(path)!=names||!owned_path(path)){if(!reply(s,1,0,0,0))break;continue;}
   BPTR file=Open((CONST_STRPTR)path,MODE_OLDFILE);
   if(!file){if(!reply(s,1,0,0,0))break;continue;}
   struct FileInfoBlock *fib=AllocDosObject(DOS_FIB,NULL);
   uint32_t size=0;if(fib&&ExamineFH(file,fib))size=(uint32_t)fib->fib_Size;
   if(fib)FreeDosObject(DOS_FIB,fib);
   unsigned char *data=size?malloc(size):NULL;uint32_t got=0;LONG n=0;
   while(data&&got<size&&(n=Read(file,data+got,(LONG)(size-got)))>0)got+=(uint32_t)n;
   Close(file);
   uint32_t sum=crc(UINT32_MAX,data?data:buffer,got)^UINT32_MAX;
   int ok=reply(s,0,got,sum,0)&&(!got||write_all(s,data,got));
   free(data);if(!ok)break;
  }else if(kind==3){if(length||names||!reply(s,0,0,0,0))break;
  }else if(kind==4){stop=1;reply(s,0,0,0,0);break;
  }else break;
 }
done:
 CloseSocket(s);
 if(!stop){bug("[WDEV] disconnected; reconnecting\n");Delay(10);goto reconnect;}
 CloseLibrary(SocketBase);bug("[WDEV] closed\n");return 0;
}

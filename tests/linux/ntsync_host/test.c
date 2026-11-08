/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Production ioctl helper, with modeled protected memory and file descriptions. */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <asm-generic/ioctl.h>
#include <linux/ntsync.h>
#define LINUX_HOST_H
#define MAX_PATH 1024
static void test_log(const char *format, ...) { (void)format; }
#define LOG(...) test_log(__VA_ARGS__)
#define BLOCK ((long)-0x7fff0000L)
enum ftype { F_NTSYNC, F_NTOBJ };
struct file { int refs; enum ftype type; int flags; void *nt; char path[MAX_PATH]; };
struct mm { unsigned char memory[16384]; uint64_t readonly; };
struct proc { struct mm *mm; struct file *fds[256]; };
struct call { struct proc *p; uint64_t deadline; void *nt_wait; };
static uint64_t clock_us=1000000, changes;
static unsigned live_files, checks;
static void changed(void) { ++changes; }
static uint64_t now_us(void) { return clock_us; }
static uint64_t realtime_us(void) { return clock_us+1000000000000ULL; }
static int mm_read(struct mm*m,uint64_t at,void*out,size_t n) { if(at<64||at>sizeof(m->memory)||n>sizeof(m->memory)-at)return 0;memcpy(out,m->memory+at,n);return 1; }
static int mm_write(struct mm*m,uint64_t at,const void*in,size_t n) { if(at<64||at>sizeof(m->memory)||n>sizeof(m->memory)-at||(m->readonly&&at+n>m->readonly))return 0;memcpy(m->memory+at,in,n);return 1; }
static struct file *file_new(enum ftype type) {struct file*f=calloc(1,sizeof(*f));if(f){f->refs=1;f->type=type;++live_files;}return f;}
static struct file *file_get(struct file*f) {if(f)++f->refs;return f;}
static struct file *fd_get(struct proc*p,int fd) {return fd>=0&&fd<256?p->fds[fd]:NULL;}
static int fd_alloc(struct proc*p,int start,struct file*f,int cloexec) {(void)cloexec;for(int i=start;i<256;i++)if(!p->fds[i]){p->fds[i]=f;return i;}return -24;}
void ntsync_release(struct file*);
static void file_put(struct file*f) {if(f&&!--f->refs){ntsync_release(f);--live_files;free(f);}}
#include "../../../src/linux/ntsync.c"
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static struct mm memory;
static struct proc process={.mm=&memory};
static struct call operation={.p=&process};
static int device;
static long control(int fd,uint32_t req,void*args,size_t n) {CHECK(mm_write(&memory,128,args,n));long r=ntsync_ioctl(&operation,fd_get(&process,fd),req,128);CHECK(mm_read(&memory,128,args,n));return r;}
static int create(uint32_t req,uint32_t a,uint32_t b) {uint32_t v[2]={a,b};return (int)control(device,req,v,8);}
static void close_fd(int fd) {struct file*f=process.fds[fd];process.fds[fd]=NULL;file_put(f);}
static void set_event(int fd,int set) {uint32_t old=0;CHECK(control(fd,set?NTSYNC_IOC_EVENT_SET:NTSYNC_IOC_EVENT_RESET,&old,4)==0);}
static unsigned event_state(int fd) {struct ntsync_event_args a={0};CHECK(control(fd,NTSYNC_IOC_EVENT_READ,&a,sizeof(a))==0);return a.signaled;}
static struct call calls[12];
static uint64_t address(unsigned slot) {return 512+slot*256;}
static long begin(unsigned slot,int dev,const int*fds,unsigned count,unsigned alert,int all,uint32_t owner,uint64_t timeout,uint32_t flags) {
 CHECK(slot<12);struct call*c=&calls[slot];CHECK(!c->nt_wait);memset(c,0,sizeof(*c));c->p=&process;uint64_t at=address(slot);struct ntsync_wait_args a={.timeout=timeout,.objs=at+64,.count=count,.index=0xdeadbeef,.owner=owner,.alert=alert,.flags=flags};CHECK(mm_write(&memory,at,&a,sizeof(a)));CHECK(count<=64);CHECK(mm_write(&memory,at+64,fds,count*4));return ntsync_ioctl(c,fd_get(&process,dev),all?NTSYNC_IOC_WAIT_ALL:NTSYNC_IOC_WAIT_ANY,at);
}
static long resume(unsigned slot) {return ntsync_ioctl(&calls[slot],NULL,NTSYNC_IOC_WAIT_ANY,address(slot));}
static uint32_t index_of(unsigned slot) {struct ntsync_wait_args a;CHECK(mm_read(&memory,address(slot),&a,sizeof(a)));return a.index;}
static void cancel(unsigned slot) {ntsync_forget(&calls[slot]);CHECK(!calls[slot].nt_wait);}
int main(void) {
 CHECK(sizeof(struct ntsync_wait_args)==40);
 struct file*dev;CHECK(ntsync_open(&dev)==0);device=fd_alloc(&process,0,dev,1);CHECK(device==0);
 CHECK(create(NTSYNC_IOC_CREATE_SEM,3,2)==-22);CHECK(create(NTSYNC_IOC_CREATE_MUTEX,1,0)==-22);CHECK(create(NTSYNC_IOC_CREATE_MUTEX,0,1)==-22);
 int sem=create(NTSYNC_IOC_CREATE_SEM,1,2),auto_event=create(NTSYNC_IOC_CREATE_EVENT,0,0),manual=create(NTSYNC_IOC_CREATE_EVENT,1,0),mutex=create(NTSYNC_IOC_CREATE_MUTEX,0,0);CHECK(sem>0&&auto_event>0&&manual>0&&mutex>0);
 int one[]={sem};CHECK(begin(0,device,one,1,0,0,7,0,0)==0);CHECK(index_of(0)==0);CHECK(begin(0,device,one,1,0,0,7,0,0)==-110);
 uint32_t count=3;CHECK(control(sem,NTSYNC_IOC_SEM_RELEASE,&count,4)==-75);count=2;CHECK(control(sem,NTSYNC_IOC_SEM_RELEASE,&count,4)==0&&count==0);struct ntsync_sem_args sr={0};CHECK(control(sem,NTSYNC_IOC_SEM_READ,&sr,sizeof(sr))==0&&sr.count==2&&sr.max==2);
 one[0]=auto_event;CHECK(begin(0,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);set_event(auto_event,1);set_event(auto_event,0);CHECK(ntsync_completed(&calls[0]));CHECK(resume(0)==0);CHECK(!event_state(auto_event));
 CHECK(begin(0,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);set_event(auto_event,1);set_event(auto_event,1);CHECK(resume(0)==0);CHECK(event_state(auto_event));set_event(auto_event,0);
 CHECK(begin(0,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);CHECK(begin(1,device,one,1,0,0,8,UINT64_MAX,0)==BLOCK);uint32_t old=1;CHECK(control(auto_event,NTSYNC_IOC_EVENT_PULSE,&old,4)==0&&old==0);CHECK(!event_state(auto_event));CHECK(ntsync_completed(&calls[0])&&!ntsync_completed(&calls[1]));CHECK(resume(0)==0);cancel(1);
 one[0]=manual;CHECK(begin(0,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);CHECK(begin(1,device,one,1,0,0,8,UINT64_MAX,0)==BLOCK);old=1;CHECK(control(manual,NTSYNC_IOC_EVENT_PULSE,&old,4)==0&&old==0);CHECK(!event_state(manual));CHECK(resume(0)==0&&resume(1)==0);
 int all[]={sem,manual};CHECK(begin(0,device,all,2,0,1,9,0,0)==-110);CHECK(control(sem,NTSYNC_IOC_SEM_READ,&sr,sizeof(sr))==0&&sr.count==2);set_event(manual,1);CHECK(begin(0,device,all,2,0,1,9,0,0)==0);CHECK(control(sem,NTSYNC_IOC_SEM_READ,&sr,sizeof(sr))==0&&sr.count==1);CHECK(event_state(manual));
 one[0]=mutex;CHECK(begin(0,device,one,1,0,0,7,0,0)==0);CHECK(begin(0,device,one,1,0,0,7,0,0)==0);CHECK(begin(0,device,one,1,0,0,8,0,0)==-110);struct ntsync_mutex_args mr={.owner=8};CHECK(control(mutex,NTSYNC_IOC_MUTEX_UNLOCK,&mr,sizeof(mr))==-1);mr.owner=7;CHECK(control(mutex,NTSYNC_IOC_MUTEX_UNLOCK,&mr,sizeof(mr))==0&&mr.count==2);uint32_t owner=7;CHECK(control(mutex,NTSYNC_IOC_MUTEX_KILL,&owner,4)==0);CHECK(control(mutex,NTSYNC_IOC_MUTEX_READ,&mr,sizeof(mr))==-130&&mr.owner==0&&mr.count==0);CHECK(begin(0,device,one,1,0,0,8,0,0)==-130);CHECK(index_of(0)==0);mr.owner=8;CHECK(control(mutex,NTSYNC_IOC_MUTEX_UNLOCK,&mr,sizeof(mr))==0&&mr.count==1);
 set_event(auto_event,1);int duplicate[]={auto_event,auto_event};CHECK(begin(0,device,duplicate,2,0,1,7,0,0)==-22);CHECK(begin(0,device,duplicate,2,0,0,7,0,0)==0&&index_of(0)==0);CHECK(!event_state(auto_event));
 set_event(auto_event,1);one[0]=manual;set_event(manual,0);CHECK(begin(0,device,one,1,auto_event,1,7,0,0)==0&&index_of(0)==1);CHECK(!event_state(auto_event));set_event(manual,1);set_event(auto_event,1);CHECK(begin(0,device,one,1,auto_event,1,7,0,0)==0&&index_of(0)==0);CHECK(event_state(auto_event));set_event(auto_event,0);
 one[0]=auto_event;CHECK(begin(0,device,one,1,0,0,7,(clock_us+10)*1000,0)==BLOCK);clock_us+=11;set_event(auto_event,1);CHECK(resume(0)==-110);CHECK(event_state(auto_event));set_event(auto_event,0);
 CHECK(begin(0,device,one,1,0,0,7,(realtime_us()+20)*1000,1)==BLOCK);clock_us+=21;CHECK(resume(0)==-110);
 CHECK(begin(0,device,one,1,0,0,0,0,0)==-22);CHECK(begin(0,device,one,1,0,0,7,0,2)==-22);int bad[]={255};CHECK(begin(0,device,bad,1,0,0,7,0,0)==-22);
 struct file*dev2;CHECK(ntsync_open(&dev2)==0);int second=fd_alloc(&process,0,dev2,1);CHECK(begin(0,second,one,1,0,0,7,0,0)==-22);
 CHECK(begin(0,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);int alias=fd_alloc(&process,0,file_get(process.fds[auto_event]),1);close_fd(auto_event);set_event(alias,1);CHECK(resume(0)==0);CHECK(!event_state(alias));
 one[0]=alias;CHECK(begin(0,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);cancel(0);set_event(alias,1);CHECK(event_state(alias));
 memory.readonly=128;uint32_t previous=0;CHECK(ntsync_ioctl(&operation,process.fds[alias],NTSYNC_IOC_EVENT_RESET,128)==-14);memory.readonly=0;CHECK(event_state(alias));CHECK(ntsync_ioctl(&operation,process.fds[alias],NTSYNC_IOC_EVENT_READ,UINT64_MAX)==-14);(void)previous;
 /* The service loop skips registered waits until notification or deadline.
  * Other object traffic and canceled waits must preserve that decision. */
 CHECK(ntsync_retry_needed(&operation,clock_us));
 set_event(alias,0);one[0]=alias;
 CHECK(begin(11,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);
 for(unsigned i=0;i<100;++i) CHECK(!ntsync_retry_needed(&calls[11],clock_us+i));
 set_event(manual,1);CHECK(!ntsync_retry_needed(&calls[11],clock_us));
 set_event(alias,1);CHECK(ntsync_retry_needed(&calls[11],clock_us));
 set_event(alias,0);CHECK(ntsync_retry_needed(&calls[11],clock_us));
 CHECK(resume(11)==0);CHECK(ntsync_retry_needed(&calls[11],clock_us));
 CHECK(begin(11,device,one,1,0,0,7,(clock_us+100)*1000,0)==BLOCK);
 CHECK(!ntsync_retry_needed(&calls[11],clock_us+99));
 CHECK(ntsync_retry_needed(&calls[11],clock_us+100));clock_us+=100;
 CHECK(resume(11)==-110);
 CHECK(begin(11,device,one,1,0,0,7,UINT64_MAX,0)==BLOCK);
 cancel(11);CHECK(ntsync_retry_needed(&calls[11],clock_us));
 for(unsigned i=0;i<12;i++)cancel(i);for(int fd=0;fd<256;fd++)if(process.fds[fd])close_fd(fd);CHECK(live_files==0&&waiters==NULL);printf("NTSYNC_HOST PASS checks=%u changes=%llu\n",checks,(unsigned long long)changes);return 0;
}

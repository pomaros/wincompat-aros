/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Linux ntsync UAPI: real process sharing, grouped waits and controller cleanup. */
#define _GNU_SOURCE
#include <sys/ioctl.h>
#include <linux/ntsync.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <poll.h>
#include <signal.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
static pid_t active_child = -1;
static void cleanup(void) { if(active_child>0) kill(active_child,SIGKILL); }
#define CHECK(x) do {++checks;if(!(x)){fprintf(stderr,"NTSYNC FAIL line=%d errno=%d expression=%s\n",__LINE__,errno,#x);exit(1);}}while(0)
static uint64_t ns(clockid_t clock){struct timespec t;CHECK(clock_gettime(clock,&t)==0);return (uint64_t)t.tv_sec*1000000000ULL+t.tv_nsec;}
static int wait_objects(int device,int*objects,unsigned count,int all,unsigned owner,int alert,uint64_t timeout,unsigned flags,unsigned*index){struct ntsync_wait_args a={.timeout=timeout,.objs=(uintptr_t)objects,.count=count,.owner=owner,.alert=alert,.flags=flags};int r=ioctl(device,all?NTSYNC_IOC_WAIT_ALL:NTSYNC_IOC_WAIT_ANY,&a);if(index)*index=a.index;return r;}
static void set_event(int event){uint32_t previous;CHECK(ioctl(event,NTSYNC_IOC_EVENT_SET,&previous)==0);}
static char receive(int fd){struct pollfd p={.fd=fd,.events=POLLIN};CHECK(poll(&p,1,4000)==1);char c;CHECK(read(fd,&c,1)==1);return c;}
static void send(int fd,char c){CHECK(write(fd,&c,1)==1);}
int main(void){
 CHECK(atexit(cleanup)==0);
 int d=open("/dev/ntsync",O_RDONLY|O_CLOEXEC);CHECK(d>=0);CHECK(sizeof(struct ntsync_wait_args)==40);
 struct ntsync_sem_args sem={.count=0,.max=1};int s=ioctl(d,NTSYNC_IOC_CREATE_SEM,&sem);CHECK(s>=0);struct ntsync_event_args event={.manual=1,.signaled=0};int e=ioctl(d,NTSYNC_IOC_CREATE_EVENT,&event);CHECK(e>=0);event.manual=0;int a=ioctl(d,NTSYNC_IOC_CREATE_EVENT,&event);CHECK(a>=0);
 struct ntsync_mutex_args mutex={.owner=1,.count=1};int m=ioctl(d,NTSYNC_IOC_CREATE_MUTEX,&mutex);CHECK(m>=0);CHECK(fcntl(s,F_GETFD)&FD_CLOEXEC);
 int p[2],r[2];CHECK(pipe(p)==0&&pipe(r)==0);pid_t child=fork();if(child>0)active_child=child;CHECK(child>=0);
 if(!child){close(p[0]);close(r[0]);send(p[1],'R');int objs[]={e,s};unsigned index=99;CHECK(wait_objects(d,objs,2,1,2,0,ns(CLOCK_MONOTONIC)+3000000000ULL,0,&index)==0&&index==0);send(r[1],'W');objs[0]=s;CHECK(wait_objects(d,objs,1,0,2,a,ns(CLOCK_MONOTONIC)+3000000000ULL,0,&index)==0&&index==1);send(r[1],'A');close(p[1]);close(r[1]);_exit(0);}
 close(p[1]);close(r[1]);CHECK(receive(p[0])=='R');usleep(20000);set_event(e);uint32_t count=1;CHECK(ioctl(s,NTSYNC_IOC_SEM_RELEASE,&count)==0&&count==0);CHECK(receive(r[0])=='W');CHECK(ioctl(s,NTSYNC_IOC_SEM_READ,&sem)==0&&sem.count==0&&sem.max==1);usleep(20000);set_event(a);CHECK(receive(r[0])=='A');int status=0;CHECK(waitpid(child,&status,0)==child&&WIFEXITED(status)&&WEXITSTATUS(status)==0);active_child=-1;close(p[0]);close(r[0]);
 CHECK(ioctl(e,NTSYNC_IOC_EVENT_READ,&event)==0&&event.manual==1&&event.signaled==1);CHECK(ioctl(a,NTSYNC_IOC_EVENT_READ,&event)==0&&event.signaled==0);
 unsigned owner=1,index=99;CHECK(ioctl(m,NTSYNC_IOC_MUTEX_KILL,&owner)==0);errno=0;CHECK(ioctl(m,NTSYNC_IOC_MUTEX_READ,&mutex)==-1&&errno==EOWNERDEAD&&mutex.owner==0&&mutex.count==0);int one[]={m};errno=0;CHECK(wait_objects(d,one,1,0,2,0,0,0,&index)==-1&&errno==EOWNERDEAD&&index==0);mutex.owner=2;CHECK(ioctl(m,NTSYNC_IOC_MUTEX_UNLOCK,&mutex)==0&&mutex.count==1);
 int alias=dup(e);CHECK(alias>=0);int duplicate[]={e,alias};errno=0;CHECK(wait_objects(d,duplicate,2,1,2,0,0,0,&index)==-1&&errno==EINVAL);close(alias);
 int second=open("/dev/ntsync",O_RDONLY|O_CLOEXEC);CHECK(second>=0);one[0]=e;errno=0;CHECK(wait_objects(second,one,1,0,2,0,0,0,&index)==-1&&errno==EINVAL);close(second);
 one[0]=s;uint64_t started=ns(CLOCK_MONOTONIC);errno=0;CHECK(wait_objects(d,one,1,0,2,0,started+20000000ULL,0,&index)==-1&&errno==ETIMEDOUT);uint64_t elapsed=ns(CLOCK_MONOTONIC)-started;CHECK(elapsed>=20000000ULL&&elapsed<2000000000ULL);
 errno=0;CHECK(wait_objects(d,one,1,0,2,0,ns(CLOCK_REALTIME)+10000000ULL,NTSYNC_WAIT_REALTIME,&index)==-1&&errno==ETIMEDOUT);
 errno=0;CHECK(wait_objects(d,one,1,0,2,0,0,2,&index)==-1&&errno==EINVAL);int bad[]={1000};errno=0;CHECK(wait_objects(d,bad,1,0,2,0,0,0,&index)==-1&&errno==EINVAL);
 uint32_t previous=99;CHECK(ioctl(a,NTSYNC_IOC_EVENT_PULSE,&previous)==0&&previous==0);CHECK(ioctl(a,NTSYNC_IOC_EVENT_READ,&event)==0&&event.signaled==0);
 /* Kill a separate process after it announces an infinite wait. The bounded
  * parent poll and SIGKILL keep a failed child wait from hanging this fixture. */
 CHECK(pipe(p)==0);child=fork();if(child>0)active_child=child;CHECK(child>=0);if(!child){close(p[0]);send(p[1],'K');int objects[]={a};int result=wait_objects(d,objects,1,0,3,0,UINT64_MAX,0,NULL);_exit(result==0?11:12);}close(p[1]);CHECK(receive(p[0])=='K');usleep(20000);CHECK(kill(child,SIGKILL)==0);CHECK(waitpid(child,&status,0)==child&&WIFSIGNALED(status)&&WTERMSIG(status)==SIGKILL);active_child=-1;close(p[0]);set_event(a);CHECK(ioctl(a,NTSYNC_IOC_EVENT_READ,&event)==0&&event.signaled==1);
 close(m);close(a);close(e);close(s);close(d);printf("NTSYNC PASS checks=%u timeout_us=%llu child=0 killed=9\n",checks,(unsigned long long)(elapsed/1000));return 0;
}

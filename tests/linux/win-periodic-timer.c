/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Compare multimedia, timer-queue and waitable periodic notifications. */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <string.h>
static HANDLE ready;
static volatile LONG ticks;
static DWORD callback_tid;
static void notify(void){callback_tid=GetCurrentThreadId();InterlockedIncrement(&ticks);SetEvent(ready);}
static void CALLBACK multimedia(UINT id,UINT reserved,DWORD_PTR user,DWORD_PTR a,DWORD_PTR b){(void)id;(void)reserved;(void)user;(void)a;(void)b;notify();}
static void CALLBACK queued(PVOID user,BOOLEAN fired){(void)user;(void)fired;notify();}
static wchar_t path[128];
static void report(const char *text){DWORD wrote;HANDLE f=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);if(f!=INVALID_HANDLE_VALUE){WriteFile(f,text,(DWORD)strlen(text),&wrote,NULL);CloseHandle(f);}fputs(text,stdout);fflush(stdout);}
int main(int argc,char **argv){
 if(argc!=2||(strcmp(argv[1],"mm")&&strcmp(argv[1],"queue")&&strcmp(argv[1],"waitable")))return 2;
#ifdef __i386__
 swprintf(path,128,L"C:\\cef-probe\\periodic32-%hs.txt",argv[1]);
#else
 swprintf(path,128,L"C:\\cef-probe\\periodic-%hs.txt",argv[1]);
#endif
 report("PERIODIC_TIMER entered\r\n");
 ready=CreateEventW(NULL,FALSE,FALSE,NULL);if(!ready)return 3;
 HANDLE timer=NULL,queue=NULL;UINT mm=0;MMRESULT period=MMSYSERR_NOERROR;DWORD error=0;BOOL created=FALSE;int waitable=!strcmp(argv[1],"waitable");
 ULONGLONG begin=GetTickCount64();
 if(!strcmp(argv[1],"mm")){period=timeBeginPeriod(1);mm=timeSetEvent(16,1,multimedia,0,TIME_PERIODIC|TIME_CALLBACK_FUNCTION|TIME_KILL_SYNCHRONOUS);created=mm!=0;}
 else if(!strcmp(argv[1],"queue")){queue=CreateTimerQueue();created=queue&&CreateTimerQueueTimer(&timer,queue,queued,NULL,16,16,WT_EXECUTEDEFAULT);}
 else {timer=CreateWaitableTimerW(NULL,FALSE,NULL);LARGE_INTEGER due;due.QuadPart=-160000;created=timer&&SetWaitableTimer(timer,&due,16,NULL,NULL,FALSE);}
 if(!created)error=GetLastError();DWORD wait=WAIT_OBJECT_0;ULONGLONG end=GetTickCount64()+4000;
 while(created&&InterlockedCompareExchange(&ticks,0,0)<5){ULONGLONG now=GetTickCount64();if(now>=end){wait=WAIT_TIMEOUT;break;}wait=WaitForSingleObject(waitable?timer:ready,(DWORD)(end-now));if(wait!=WAIT_OBJECT_0)break;if(waitable)InterlockedIncrement(&ticks);}
 LONG count=InterlockedCompareExchange(&ticks,0,0);int result=created&&count>=5&&period==MMSYSERR_NOERROR?0:4;
 char text[512];snprintf(text,sizeof(text),"PERIODIC_TIMER mode=%s created=%d id=%u begin_period=%u count=%ld wait=%lu error=%lu callback_tid=%lu elapsed_ms=%llu result=%d\r\n",argv[1],created,mm,period,count,wait,error,callback_tid,(unsigned long long)(GetTickCount64()-begin),result);report(text);
 if(mm)timeKillEvent(mm);if(!strcmp(argv[1],"mm")&&period==MMSYSERR_NOERROR)timeEndPeriod(1);
 if(queue)DeleteTimerQueueEx(queue,INVALID_HANDLE_VALUE);else if(timer){CancelWaitableTimer(timer);CloseHandle(timer);}CloseHandle(ready);
 printf("PERIODIC_TIMER cleaned result=%d\n",result);return result;
}

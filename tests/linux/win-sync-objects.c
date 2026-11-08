/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Windows synchronization integration, including abandoned ownership and APCs. */
#include <windows.h>
#include <stdio.h>
static HANDLE semaphore,event,mutex;
static unsigned apcs;
static DWORD WINAPI release_worker(void*p){(void)p;LONG previous=-1;if(!ReleaseSemaphore(semaphore,2,&previous)||previous!=0)return 10;return SetEvent(event)?0:11;}
static DWORD WINAPI abandon_worker(void*p){(void)p;return WaitForSingleObject(mutex,2000)==WAIT_OBJECT_0?0:12;}
static void CALLBACK apc(ULONG_PTR value){if(value==0x1234)apcs++;}
#define CHECK(x) do{if(!(x)){printf("SYNC_OBJECTS FAIL line=%d error=%lu\n",__LINE__,GetLastError());return 1;}}while(0)
static void join(HANDLE thread,DWORD*status){if(WaitForSingleObject(thread,5000)!=WAIT_OBJECT_0||!GetExitCodeThread(thread,status))*status=99;CloseHandle(thread);}
int main(void){
 semaphore=CreateSemaphoreW(NULL,0,2,NULL);event=CreateEventW(NULL,FALSE,FALSE,NULL);mutex=CreateMutexW(NULL,FALSE,NULL);CHECK(semaphore&&event&&mutex);
 HANDLE thread=CreateThread(NULL,0,release_worker,NULL,0,NULL);CHECK(thread);HANDLE objects[]={semaphore,event};CHECK(WaitForMultipleObjects(2,objects,TRUE,5000)==WAIT_OBJECT_0);DWORD code;join(thread,&code);CHECK(code==0);CHECK(WaitForSingleObject(semaphore,0)==WAIT_OBJECT_0);CHECK(WaitForSingleObject(semaphore,0)==WAIT_TIMEOUT);CHECK(WaitForSingleObject(event,0)==WAIT_TIMEOUT);
 CHECK(WaitForSingleObject(mutex,0)==WAIT_OBJECT_0);CHECK(WaitForSingleObject(mutex,0)==WAIT_OBJECT_0);CHECK(ReleaseMutex(mutex)&&ReleaseMutex(mutex));thread=CreateThread(NULL,0,abandon_worker,NULL,0,NULL);CHECK(thread);join(thread,&code);CHECK(code==0);CHECK(WaitForSingleObject(mutex,2000)==WAIT_ABANDONED_0);CHECK(ReleaseMutex(mutex));
 CHECK(QueueUserAPC(apc,GetCurrentThread(),0x1234));CHECK(WaitForSingleObjectEx(event,2000,TRUE)==WAIT_IO_COMPLETION);CHECK(apcs==1);
 HANDLE timer=CreateWaitableTimerW(NULL,FALSE,NULL);CHECK(timer);LARGE_INTEGER due;due.QuadPart=-200000;CHECK(SetWaitableTimer(timer,&due,0,NULL,NULL,FALSE));CHECK(WaitForSingleObject(timer,2000)==WAIT_OBJECT_0);CHECK(CancelWaitableTimer(timer));CloseHandle(timer);
 HANDLE manual=CreateEventW(NULL,TRUE,TRUE,NULL);CHECK(manual);ULONGLONG begin=GetTickCount64();for(unsigned i=0;i<100;i++)CHECK(WaitForSingleObject(manual,0)==WAIT_OBJECT_0);ULONGLONG elapsed=GetTickCount64()-begin;CloseHandle(manual);CloseHandle(mutex);CloseHandle(event);CloseHandle(semaphore);printf("SYNC_OBJECTS PASS wait_all=1 semaphore=1 recursive=1 abandoned=1 apc=%u timer=1 warm100_ms=%llu\n",apcs,(unsigned long long)elapsed);return 0;
}

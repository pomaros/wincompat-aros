/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef void (__attribute__((thiscall))*ctor_fn)(void*,int*,char**,int);
typedef void (__attribute__((thiscall))*dtor_fn)(void*);
typedef int (__cdecl*exec_fn)(void);
typedef void (__cdecl*single_fn)(int,int,const void*,const char*);
static wchar_t output[160];
static HANDLE done;static HHOOK hook;static volatile LONG removed;
static unsigned long branch_a,branch_b;static ULONGLONG start;
static void report(int result,int qtcode){char text[256];DWORD wrote;int n=snprintf(text,sizeof(text),"QT_PRECISE result=%d qtcode=%d messages=%ld elapsed=%llu branch=%08lx/%08lx\r\n",result,qtcode,removed,(unsigned long long)(GetTickCount64()-start),branch_a,branch_b);HANDLE f=CreateFileW(output,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);if(f!=INVALID_HANDLE_VALUE){WriteFile(f,text,n,&wrote,NULL);CloseHandle(f);}}
static DWORD WINAPI guard(void*p){(void)p;if(WaitForSingleObject(done,120000)==WAIT_TIMEOUT){report(124,-1);TerminateProcess(GetCurrentProcess(),124);}return 0;}
static LRESULT CALLBACK observe(int code,WPARAM wp,LPARAM lp){LRESULT value=CallNextHookEx(hook,code,wp,lp);if(code>=0&&(wp&PM_REMOVE)){InterlockedIncrement(&removed);if(((MSG*)lp)->message==WM_TIMER)Sleep(15);}return value;}
int main(int argc,char**argv){swprintf(output,160,L"C:\\cef-probe\\qt-precise-%hs.txt",argc>1?argv[1]:"default");start=GetTickCount64();report(-1,-1);HMODULE m=LoadLibraryW(L"Qt5Core.dll");if(!m){report(3,-1);return 3;}memcpy(&branch_a,(char*)m+0x1df5f4,4);memcpy(&branch_b,(char*)m+0x1df63c,4);
 ctor_fn ctor=(ctor_fn)GetProcAddress(m,"??0QCoreApplication@@QAE@AAHPAPADH@Z");dtor_fn dtor=(dtor_fn)GetProcAddress(m,"??1QCoreApplication@@UAE@XZ");exec_fn execute=(exec_fn)GetProcAddress(m,"?exec@QCoreApplication@@SAHXZ");single_fn single=(single_fn)GetProcAddress(m,"?singleShot@QTimer@@SAXHW4TimerType@Qt@@PBVQObject@@PBD@Z");if(!ctor||!dtor||!execute||!single){report(4,-1);return 4;}
 _Alignas(16) unsigned char object[4096]={0};int qtargc=1;char*qtargv[]={argv[0],NULL};ctor(object,&qtargc,qtargv,0x050f01);done=CreateEventW(NULL,TRUE,FALSE,NULL);if(!done)return 5;hook=SetWindowsHookExW(WH_GETMESSAGE,observe,NULL,GetCurrentThreadId());if(!hook)return 6;
 HANDLE watcher=CreateThread(NULL,0,guard,NULL,0,NULL);if(!watcher)return 7;start=GetTickCount64();single(5000,0,object,"1quit()");report(-2,-1);int qtcode=execute();SetEvent(done);WaitForSingleObject(watcher,2000);UnhookWindowsHookEx(hook);CloseHandle(watcher);CloseHandle(done);dtor(object);report(qtcode?8:0,qtcode);FreeLibrary(m);return qtcode?8:0;}

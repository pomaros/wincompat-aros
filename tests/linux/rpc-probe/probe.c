/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include "probe.h"
static HANDLE output;
static void report(const char *fmt,...){char b[256];va_list a;va_start(a,fmt);int n=vsnprintf(b,sizeof(b)-2,fmt,a);va_end(a);if(n<0||n>=(int)sizeof(b)-2)ExitProcess(21);b[n++]='\r';b[n++]='\n';DWORD w;if(!WriteFile(output,b,n,&w,NULL)||w!=(DWORD)n)ExitProcess(22);FlushFileBuffers(output);}
static void check(BOOL yes,const char *phase){if(!yes){DWORD error=GetLastError();report("RPC FAIL phase=%s error=%lu",phase,error);ExitProcess(20);}}
void *__RPC_USER MIDL_user_allocate(size_t size){return malloc(size);}
void __RPC_USER MIDL_user_free(void *ptr){free(ptr);}
ULONG __cdecl server_Check(handle_t binding,ULONG count,byte *data){(void)binding;ULONG sum=0;for(ULONG i=0;i<count;i++)sum+=data[i];report("RPC SERVER_CALL count=%lu sum=%lu",count,sum);return sum;}
static LONG WINAPI exception(EXCEPTION_POINTERS *p){report("RPC EXCEPTION code=%08lx",p->ExceptionRecord->ExceptionCode);return EXCEPTION_EXECUTE_HANDLER;}
int WINAPI wWinMain(HINSTANCE a,HINSTANCE b,WCHAR *command,int show){
 (void)a;(void)b;(void)show;DWORD parent=0;BOOL child=swscanf(command,L"--child=%lu",&parent)==1;
 CreateDirectoryW(L"C:\\cef-probe",NULL);output=CreateFileW(child?L"C:\\cef-probe\\rpc-child.log":L"C:\\cef-probe\\rpc-parent.log",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);if(output==INVALID_HANDLE_VALUE)return 23;
 SetUnhandledExceptionFilter(exception);DWORD identity=child?parent:GetCurrentProcessId();WCHAR endpoint[96];swprintf(endpoint,96,L"aros-rpc-%lu",identity);report("RPC START child=%u pid=%lu",child,GetCurrentProcessId());
 if(child){
  RPC_WSTR string=NULL;RPC_BINDING_HANDLE binding=NULL;RPC_STATUS s=RpcStringBindingComposeW(NULL,(RPC_WSTR)L"ncalrpc",NULL,(RPC_WSTR)endpoint,NULL,&string);check(s==RPC_S_OK,"compose");s=RpcBindingFromStringBindingW(string,&binding);RpcStringFreeW(&string);check(s==RPC_S_OK,"binding");
  byte data[288];ULONG expected=0;for(unsigned i=0;i<sizeof(data);i++){data[i]=(byte)(i^0x5a);expected+=data[i];}
  report("RPC CLIENT_CALL count=288 expected=%lu",expected);ULONG result=client_Check(binding,sizeof(data),data);check(result==expected,"checksum");RpcBindingFree(&binding);report("RPC CLIENT PASS sum=%lu",result);CloseHandle(output);return 0;
 }
 RPC_STATUS s=RpcServerUseProtseqEpW((RPC_WSTR)L"ncalrpc",RPC_C_PROTSEQ_MAX_REQS_DEFAULT,(RPC_WSTR)endpoint,NULL);check(s==RPC_S_OK,"protseq");s=RpcServerRegisterIf(server_aros_rpc_probe_v1_0_s_ifspec,NULL,NULL);check(s==RPC_S_OK,"register");s=RpcServerListen(1,8,TRUE);check(s==RPC_S_OK,"listen");report("RPC LISTENING");
 WCHAR exe[MAX_PATH],args[MAX_PATH+64];DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);check(n&&n<MAX_PATH,"image");swprintf(args,MAX_PATH+64,L"\"%ls\" --child=%lu",exe,identity);STARTUPINFOW startup={0};startup.cb=sizeof(startup);PROCESS_INFORMATION process={0};check(CreateProcessW(exe,args,NULL,NULL,FALSE,0,NULL,NULL,&startup,&process),"child");CloseHandle(process.hThread);
 DWORD wait=WaitForSingleObject(process.hProcess,30000);if(wait!=WAIT_OBJECT_0){report("RPC CHILD_TIMEOUT wait=%lu",wait);TerminateProcess(process.hProcess,124);WaitForSingleObject(process.hProcess,3000);ExitProcess(24);}DWORD code;check(GetExitCodeProcess(process.hProcess,&code)&&code==0,"child-result");CloseHandle(process.hProcess);
 s=RpcMgmtStopServerListening(NULL);check(s==RPC_S_OK,"stop");s=RpcServerUnregisterIf(server_aros_rpc_probe_v1_0_s_ifspec,NULL,TRUE);check(s==RPC_S_OK,"unregister");report("RPC PASS cross-process NDR checksum, child exit, server closure");CloseHandle(output);return 0;
}

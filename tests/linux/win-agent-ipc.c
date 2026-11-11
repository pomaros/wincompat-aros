/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Exercise Agent-style dynamic port discovery and HTTP across Wine processes. */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static const char request[]="GET /probe HTTP/1.0\r\n\r\n";
static const char response[]="HTTP/1.0 200 OK\r\nContent-Length: 4\r\n\r\naros";
static ULONGLONG origin;
static void stamp(const char *phase)
{
    printf("IPC pid=%lu elapsed=%llu phase=%s\n",GetCurrentProcessId(),
        (unsigned long long)(GetTickCount64()-origin),phase);
    fflush(stdout);
}
static int ready(SOCKET s,int writing,DWORD milliseconds)
{
    fd_set set,errors;FD_ZERO(&set);FD_ZERO(&errors);FD_SET(s,&set);FD_SET(s,&errors);
    struct timeval timeout={(long)(milliseconds/1000),(long)(milliseconds%1000)*1000};
    return select(0,writing?NULL:&set,writing?&set:NULL,&errors,&timeout)>0 &&
        FD_ISSET(s,&set) && !FD_ISSET(s,&errors);
}
static int transfer(SOCKET s,char *bytes,size_t count,int writing)
{
    ULONGLONG end=GetTickCount64()+10000;
    while(count && GetTickCount64()<end) {
        if (!ready(s,writing,100)) continue;
        int n=writing?send(s,bytes,(int)count,0):recv(s,bytes,(int)count,0);
        if (n==SOCKET_ERROR && WSAGetLastError()==WSAEWOULDBLOCK) continue;
        if (n<=0) return 0;
        bytes+=n;count-=(size_t)n;
    }
    return !count;
}
static void filename(WCHAR *path,DWORD parent)
{
    _snwprintf(path,MAX_PATH,L"C:\\cef-probe\\ipc-port-%lu.txt",parent);
}
static unsigned agent_port(void)
{
    HANDLE file=CreateFileW(L"C:\\ProgramData\\Battle.net\\Agent\\Agent.dat",GENERIC_READ,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    if (file==INVALID_HANDLE_VALUE) return 0;
    char bytes[16]={0};DWORD got=0;
    BOOL ok=ReadFile(file,bytes,sizeof(bytes)-1,&got,NULL);CloseHandle(file);
    if (!ok || !got) return 0;
    char *tail;unsigned long port=strtoul(bytes,&tail,10);
    return port && port<=65535 && !*tail ? (unsigned)port : 0;
}
/* Publish job membership before the child can create renderer/helper processes.
 * The handle is not inheritable: a leftover debugger cannot keep the job alive. */
static BOOL start_in_job(HANDLE job, WCHAR *command, STARTUPINFOW *startup,
                        PROCESS_INFORMATION *child)
{
    if (!CreateProcessW(NULL,command,NULL,NULL,TRUE,CREATE_SUSPENDED,NULL,NULL,startup,child))
        return FALSE;
    if (!AssignProcessToJobObject(job,child->hProcess) || ResumeThread(child->hThread)==(DWORD)-1) {
        DWORD error=GetLastError();
        TerminateProcess(child->hProcess,124);
        WaitForSingleObject(child->hProcess,3000);
        CloseHandle(child->hThread);CloseHandle(child->hProcess);
        ZeroMemory(child,sizeof(*child));SetLastError(error);return FALSE;
    }
    return TRUE;
}
/* Diagnostic ordering experiment: let the actual Agent become responsive
 * before the actual client starts its much shorter retry window. */
static int warm_battle(int no_sandbox, int debug_browser)
{
    WCHAR agent_command[]=L"\"C:\\ProgramData\\Battle.net\\Agent\\Agent.9852\\Agent.exe\" --autoclosedelay=1800";
    WCHAR battle_command[1024]=L"\"C:\\Program Files (x86)\\Battle.net-before-alias\\Battle.net.exe\" --in-process-gpu --disable-gpu --disable-gpu-compositing --disable-software-rasterizer --disable-gpu-rasterization --use-gl=disabled --ipc-connection-timeout=600";
    if (no_sandbox) {
        wcscat(battle_command,L" --no-sandbox");
        stamp("BATTLE_CEF_NO_SANDBOX_EXPERIMENT");
    }
    if (debug_browser) {
        wcscat(battle_command,L" --remote-debugging-port=9222");
        stamp("BATTLE_CEF_DEBUG_PORT_9222");
    }
    /* Extra Chromium switches for one experiment; ';' separates them so the
     * value survives the native shell and the controller's --env option. */
    WCHAR extra[512];DWORD extra_length=GetEnvironmentVariableW(L"BATTLE_EXTRA_ARGS",extra,512);
    if (extra_length && extra_length<512 && wcslen(battle_command)+extra_length+2<1024) {
        for (WCHAR *c=extra;*c;++c) if (*c==L';') *c=L' ';
        wcscat(battle_command,L" ");wcscat(battle_command,extra);
        stamp("BATTLE_EXTRA_ARGS_APPLIED");
    }
    STARTUPINFOW startup={0};startup.cb=sizeof(startup);
    PROCESS_INFORMATION agent={0},battle={0};int result=20,responsive=0;unsigned port=0;
    HANDLE job=NULL;
    DWORD run_ms=45*60*1000;char duration[16];
    DWORD n=GetEnvironmentVariableA("BATTLE_WARM_RUN_SECONDS",duration,sizeof(duration));
    if (n) {
        if (n>=sizeof(duration)) return 27;
        char *tail;unsigned long seconds=strtoul(duration,&tail,10);
        if (*tail || seconds<60 || seconds>3600) return 27;
        run_ms=(DWORD)(seconds*1000);
    }
    printf("BATTLE-WARM run_seconds=%lu cef_no_sandbox=%d\n",run_ms/1000,no_sandbox);fflush(stdout);
    /* Wine ignores raw Unix QT_* settings. Set the Windows environment before
     * either child starts, so this experiment actually selects raster Qt. */
    if (!SetEnvironmentVariableA("QT_QUICK_BACKEND","software") ||
        !SetEnvironmentVariableA("QT_FORCE_STDERR_LOGGING","1") ||
        !SetEnvironmentVariableA("QSG_INFO","1")) return 26;
    job=CreateJobObjectW(NULL,NULL);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits={0};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))) {
        if (job) CloseHandle(job);
        return 28;
    }
    stamp("WINDOWS_QT_SOFTWARE_ENV_SET");
    stamp("AGENT_CREATE_BEGIN");
    if (!start_in_job(job,agent_command,&startup,&agent)) goto done;
    stamp("AGENT_CREATE_RETURN");
    ULONGLONG end=GetTickCount64()+600000;
    while (GetTickCount64()<end && WaitForSingleObject(agent.hProcess,0)==WAIT_TIMEOUT) {
        port=agent_port();
        if (!port) {Sleep(1000);continue;}
        SOCKET s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);u_long nonblocking=1;
        if (s==INVALID_SOCKET) break;
        struct sockaddr_in address={0};address.sin_family=AF_INET;
        address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);address.sin_port=htons((u_short)port);
        if (!ioctlsocket(s,FIONBIO,&nonblocking)) {
            int rc=connect(s,(struct sockaddr *)&address,sizeof(address)),error=WSAGetLastError();
            if (!rc || (error==WSAEWOULDBLOCK && ready(s,1,100))) {
                int length=sizeof(error);error=0;
                if (!getsockopt(s,SOL_SOCKET,SO_ERROR,(char *)&error,&length) && !error) {
                    char status[12];static const char get[]="GET / HTTP/1.0\r\nHost: 127.0.0.1\r\n\r\n";
                    responsive=transfer(s,(char *)get,sizeof(get)-1,1) &&
                        transfer(s,status,sizeof(status),0) && !memcmp(status,"HTTP/1.",7) &&
                        status[8]==' ' && status[9]>='1' && status[9]<='5';
                }
            }
        }
        closesocket(s);
        if (responsive) break;
        Sleep(1000);
    }
    if (!responsive) {result=21;goto done;}
    stamp("AGENT_HTTP_READY");
    if (agent_port()!=port) {result=25;goto done;}
    printf("BATTLE-WARM agent_port=%u\n",port);fflush(stdout);
    stamp("AGENT_PORT_FILE_VERIFIED");
    if (!start_in_job(job,battle_command,&startup,&battle)) {result=22;goto done;}
    stamp("BATTLE_CREATE_RETURN");
    DWORD waited=WaitForSingleObject(battle.hProcess,run_ms);
    if (waited!=WAIT_OBJECT_0) {
        printf("BATTLE-WARM main_wait=%lu error=%lu\n",waited,
               waited==WAIT_FAILED?GetLastError():0);fflush(stdout);
        result=23;goto done;
    }
    DWORD status;
    BOOL got_status=GetExitCodeProcess(battle.hProcess,&status);
    printf("BATTLE-WARM main_exit_read=%d status=%08lx error=%lu\n",
           got_status,got_status?status:0,got_status?0:GetLastError());fflush(stdout);
    result=got_status && !status ? 0 : 24;
done:;
    /* The diagnostic owns the complete Agent/client tree. A main-process-only
     * stop leaves renderers or WineDbg alive and prevents session retirement. */
    if (job) {
        BOOL terminated=TerminateJobObject(job,124);
        DWORD error=terminated?0:GetLastError();
        printf("BATTLE-WARM job_stop=%d error=%lu\n",terminated,error);fflush(stdout);
        if (!terminated) result=29;
        CloseHandle(job);
    }
    PROCESS_INFORMATION *children[]={&battle,&agent};
    for (size_t i=0;i<sizeof(children)/sizeof(*children);++i) {
        PROCESS_INFORMATION *child=children[i];
        if (!child->hProcess) continue;
        if (WaitForSingleObject(child->hProcess,0)==WAIT_TIMEOUT) {
            TerminateProcess(child->hProcess,124);WaitForSingleObject(child->hProcess,3000);
        }
        CloseHandle(child->hThread);CloseHandle(child->hProcess);
    }
    printf("BATTLE-WARM result=%d\n",result);fflush(stdout);return result;
}
static int serve(DWORD parent)
{
    int result=10;SOCKET listener=INVALID_SOCKET,peer=INVALID_SOCKET;
    WCHAR path[MAX_PATH];filename(path,parent);
    listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if (listener==INVALID_SOCKET) goto done;
    struct sockaddr_in address={0};address.sin_family=AF_INET;
    address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if (bind(listener,(struct sockaddr *)&address,sizeof(address)) || listen(listener,1)) goto done;
    int length=sizeof(address);
    if (getsockname(listener,(struct sockaddr *)&address,&length)) goto done;
    char port[16];DWORD size=(DWORD)snprintf(port,sizeof(port),"%u\n",ntohs(address.sin_port)),wrote;
    HANDLE file=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);
    if (file==INVALID_HANDLE_VALUE) goto done;
    int published=WriteFile(file,port,size,&wrote,NULL) && wrote==size && FlushFileBuffers(file);
    CloseHandle(file);
    if (!published) goto done;
    stamp("LISTEN_PUBLISHED");
    if (!ready(listener,0,120000)) {result=11;goto done;}
    peer=accept(listener,NULL,NULL);
    if (peer==INVALID_SOCKET) goto done;
    u_long nonblocking=1;
    if (ioctlsocket(peer,FIONBIO,&nonblocking)) goto done;
    char bytes[sizeof(request)];
    if (!transfer(peer,bytes,sizeof(request)-1,0) || memcmp(bytes,request,sizeof(request)-1)) {
        result=12;goto done;
    }
    if (!transfer(peer,(char *)response,sizeof(response)-1,1)) {result=13;goto done;}
    stamp("HTTP_SERVED");result=0;
done:
    if (peer!=INVALID_SOCKET) closesocket(peer);
    if (listener!=INVALID_SOCKET) closesocket(listener);
    printf("IPC server result=%d wsa=%d\n",result,WSAGetLastError());fflush(stdout);
    return result;
}
static int watch_battle_exit(const char *pid_text,const char *seconds_text)
{
    char *tail;
    unsigned long long pid=strtoull(pid_text,&tail,10);
    if (!pid || pid>0xffffffffULL || *tail) return 2;
    unsigned long seconds=strtoul(seconds_text,&tail,10);
    if (!seconds || seconds>120 || *tail) return 2;
    HANDLE process=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,(DWORD)pid);
    if (!process) return 3;
    WCHAR path[1024];DWORD length=1024;
    BOOL identified=QueryFullProcessImageNameW(process,0,path,&length);
    const WCHAR *name=identified?wcsrchr(path,L'\\'):NULL;
    if (!name || _wcsicmp(name+1,L"Battle.net.exe")) {CloseHandle(process);return 4;}
    printf("BATTLE_EXIT_WATCH READY pid=%lu seconds=%lu\n",(DWORD)pid,seconds);fflush(stdout);
    DWORD waited=WaitForSingleObject(process,seconds*1000),status=0;
    DWORD wait_error=waited==WAIT_FAILED?GetLastError():0;
    BOOL read=waited==WAIT_OBJECT_0 && GetExitCodeProcess(process,&status);
    DWORD read_error=waited==WAIT_OBJECT_0 && !read?GetLastError():0;
    printf("BATTLE_EXIT_WATCH pid=%lu wait=%lu wait_error=%lu read=%d status=%08lx read_error=%lu\n",
           (DWORD)pid,waited,wait_error,read,status,read_error);fflush(stdout);
    CloseHandle(process);return read?0:5;
}
int main(int argc,char **argv)
{
    if (argc==4 && !strcmp(argv[1],"--watch-battle-exit"))
        return watch_battle_exit(argv[2],argv[3]);
    origin=GetTickCount64();WSADATA data;
    if (WSAStartup(MAKEWORD(2,2),&data)) return 2;
    if (argc==3 && (!strcmp(argv[1],"--battle") || !strcmp(argv[1],"--battle-no-sandbox") || !strcmp(argv[1],"--battle-debug"))) {
        if (!SetEnvironmentVariableA("BATTLE_WARM_RUN_SECONDS",argv[2])) {WSACleanup();return 2;}
        argc=2;
    }
    if (argc==2) {
        int result;
        if (!strcmp(argv[1],"--battle")) result=warm_battle(0,0);
        else if (!strcmp(argv[1],"--battle-no-sandbox")) result=warm_battle(1,0);
        else if (!strcmp(argv[1],"--battle-debug")) result=warm_battle(0,1);
        else {char *tail;unsigned long parent=strtoul(argv[1],&tail,10);
            result=parent && !*tail ? serve((DWORD)parent) : 2;}
        WSACleanup();return result;
    }
    if (argc!=1) {WSACleanup();return 2;}
    DWORD parent=GetCurrentProcessId();WCHAR path[MAX_PATH],exe[MAX_PATH],command[512];
    filename(path,parent);DeleteFileW(path);
    GetModuleFileNameW(NULL,exe,MAX_PATH);
    _snwprintf(command,512,L"\"%ls\" %lu",exe,parent);
    STARTUPINFOW startup={0};startup.cb=sizeof(startup);PROCESS_INFORMATION child={0};
    int result=3;SOCKET client=INVALID_SOCKET;stamp("CREATE_BEGIN");
    if (!CreateProcessW(NULL,command,NULL,NULL,TRUE,0,NULL,NULL,&startup,&child)) goto done;
    stamp("CREATE_RETURN");
    unsigned port=0;ULONGLONG end=GetTickCount64()+180000;
    while (GetTickCount64()<end) {
        HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,0,NULL);
        if (file!=INVALID_HANDLE_VALUE) {
            char bytes[16]={0};DWORD got=0;
            BOOL ok=ReadFile(file,bytes,sizeof(bytes)-1,&got,NULL);CloseHandle(file);
            if (ok && got && bytes[got-1]=='\n') {
                char *tail;unsigned long value=strtoul(bytes,&tail,10);
                if (value && value<=65535 && *tail=='\n' && !tail[1]) {port=(unsigned)value;break;}
            }
        }
        if (WaitForSingleObject(child.hProcess,0)==WAIT_OBJECT_0) break;
        Sleep(100);
    }
    if (!port) {result=4;goto done;}
    stamp("PORT_DISCOVERED");printf("IPC port=%u\n",port);
    client=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);u_long nonblocking=1;
    if (client==INVALID_SOCKET || ioctlsocket(client,FIONBIO,&nonblocking)) {result=5;goto done;}
    struct sockaddr_in address={0};address.sin_family=AF_INET;
    address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);address.sin_port=htons((u_short)port);
    int connected=connect(client,(struct sockaddr *)&address,sizeof(address));
    if (connected==SOCKET_ERROR) {
        int error=WSAGetLastError(),length=sizeof(error);
        if (error!=WSAEWOULDBLOCK || !ready(client,1,10000) ||
            getsockopt(client,SOL_SOCKET,SO_ERROR,(char *)&error,&length) || error) {
            result=6;goto done;
        }
    }
    stamp("CONNECTED");
    char bytes[sizeof(response)];
    if (!transfer(client,(char *)request,sizeof(request)-1,1) ||
        !transfer(client,bytes,sizeof(response)-1,0) || memcmp(bytes,response,sizeof(response)-1)) {
        result=7;goto done;
    }
    stamp("HTTP_VERIFIED");
    DWORD status=124;
    if (WaitForSingleObject(child.hProcess,10000)!=WAIT_OBJECT_0 ||
        !GetExitCodeProcess(child.hProcess,&status) || status) {result=8;goto done;}
    result=0;
done:
    if (client!=INVALID_SOCKET) closesocket(client);
    if (child.hProcess) {
        if (WaitForSingleObject(child.hProcess,0)==WAIT_TIMEOUT) {
            TerminateProcess(child.hProcess,124);WaitForSingleObject(child.hProcess,3000);
        }
        CloseHandle(child.hThread);CloseHandle(child.hProcess);
    }
    DeleteFileW(path);WSACleanup();stamp(result?"FAIL":"PASS");
    printf("IPC result=%d\n",result);return result;
}

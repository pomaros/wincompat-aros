/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Standalone PE32 consumer of the installed CEF 108 C API. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include <wchar.h>
#include "include/capi/cef_app_capi.h"
#include "include/capi/cef_browser_capi.h"
#include "include/capi/cef_client_capi.h"
#include "include/capi/cef_render_process_handler_capi.h"
#include "include/capi/cef_render_handler_capi.h"

static __typeof__(&cef_execute_process) execute_process;
static __typeof__(&cef_initialize) initialize;
static __typeof__(&cef_do_message_loop_work) loop_work;
static __typeof__(&cef_shutdown) shutdown_cef;
static __typeof__(&cef_browser_host_create_browser) create_browser;
static cef_browser_t *open_browser;
static int closed, loaded, input_ok, load_error;
static int software_only,stay_open;
static int windowless,osr_painted,osr_saved;
static int embedded;
static HWND embedded_parent;
static int scheduled_pump,pump_running,pump_again,pump_ready;
static volatile LONG pump_failed;
static HWND pump_window;
static volatile LONG pump_requests;
static unsigned pump_calls,pump_timers,pump_fallbacks;
static int pump_timer_pending;
static DWORD navigation_id;
static unsigned run_seconds=300;
static wchar_t ipc_timeout[16];
static wchar_t event_log[128]=L"C:\\cef-probe\\events.log";
static const wchar_t *target=L"file:///C:/cef-probe/local.html";

/* This installed fork's export checks require 244-byte global settings and
 * its window copier reads 68 bytes. Public branch5359 has 240 and 60 bytes.
 * Only the verified common prefix is populated; all fork-specific fields
 * remain zero/default. Refuse any other platform API fingerprint below. */
union fork_settings { cef_settings_t common; unsigned char storage[244]; };
union fork_window { cef_window_info_t common; unsigned char storage[68]; };
_Static_assert(sizeof(cef_settings_t)==240,"pinned public settings ABI");
_Static_assert(offsetof(cef_settings_t,no_sandbox)==4,"common sandbox field");
_Static_assert(sizeof(cef_window_info_t)==60,"pinned public window ABI");
_Static_assert(offsetof(cef_window_info_t,windowless_rendering_enabled)==44,"pinned OSR prefix");
_Static_assert(sizeof(cef_browser_settings_t)==176,"installed browser settings ABI");

#define OBJECT(type,name) static struct { type c; volatile LONG refs; } name
OBJECT(cef_app_t,app);
OBJECT(cef_browser_process_handler_t,process_handler);
OBJECT(cef_render_process_handler_t,render_handler);
OBJECT(cef_client_t,client);
OBJECT(cef_life_span_handler_t,life);
OBJECT(cef_load_handler_t,load);
OBJECT(cef_display_handler_t,display);
OBJECT(cef_render_handler_t,paint_handler);

static void report(const char *format,...)
{
    char text[768];va_list ap;va_start(ap,format);
    int n=vsnprintf(text,sizeof(text)-3,format,ap);va_end(ap);
    if (n<0) return;
    if (n>(int)sizeof(text)-3) n=sizeof(text)-3;
    text[n++]='\r';text[n++]='\n';
    DWORD wrote;
    HANDLE f=CreateFileW(event_log,FILE_APPEND_DATA,
        FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f!=INVALID_HANDLE_VALUE) { WriteFile(f,text,n,&wrote,NULL);CloseHandle(f); }
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,n,&wrote,NULL);
}
#define PUMP_MESSAGE (WM_APP+35)
/* CEF's branch5359 external-pump example bounds idle work at 30 Hz.
 * Notifications alone do not guarantee another callback after each work call. */
#define PUMP_MAX_DELAY 33
static void arm_pump_timer(UINT delay)
{
    pump_timer_pending=SetTimer(pump_window,1,delay,NULL)!=0;
    if (!pump_timer_pending) {InterlockedExchange(&pump_failed,1);report("PUMP_TIMER_FAILED error=%lu",GetLastError());}
}
static void scheduled_work(void)
{
    if (!pump_ready) {pump_again=1;return;}
    if (pump_running) {pump_again=1;return;}
    pump_running=1;++pump_calls;loop_work();pump_running=0;
    if (pump_again) {
        pump_again=0;
        if (!PostMessageW(pump_window,PUMP_MESSAGE,0,0)) InterlockedExchange(&pump_failed,1);
    } else if (!pump_timer_pending) {++pump_fallbacks;arm_pump_timer(PUMP_MAX_DELAY);}
}
static LRESULT CALLBACK pump_procedure(HWND hwnd,UINT message,WPARAM w,LPARAM l)
{
    if (message==PUMP_MESSAGE) {
        KillTimer(hwnd,1);pump_timer_pending=0;
        if (!w) scheduled_work();
        else arm_pump_timer(w>PUMP_MAX_DELAY?PUMP_MAX_DELAY:(UINT)w);
        return 0;
    }
    if (message==WM_TIMER && w==1) {KillTimer(hwnd,1);pump_timer_pending=0;++pump_timers;scheduled_work();return 0;}
    return DefWindowProcW(hwnd,message,w,l);
}
static void CEF_CALLBACK schedule_work(cef_browser_process_handler_t *self,int64 delay)
{
    (void)self;
    LONG count=InterlockedIncrement(&pump_requests);
    if (count==1) report("PUMP_SCHEDULE_FIRST delay=%lld tid=%lu",(long long)delay,GetCurrentThreadId());
    DWORD ms=delay<=0 ? 0 : delay>0x7fffffff ? 0x7fffffff : (DWORD)delay;
    if (!PostMessageW(pump_window,PUMP_MESSAGE,ms,0)) {InterlockedExchange(&pump_failed,1);report("PUMP_POST_FAILED error=%lu",GetLastError());}
}
static int pump_error(void)
{return InterlockedCompareExchange(&pump_failed,0,0)!=0;}
static void pump_once(void)
{
    if (!scheduled_pump) {loop_work();Sleep(10);return;}
    DWORD wait=MsgWaitForMultipleObjectsEx(0,NULL,50,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    if (wait==WAIT_FAILED && !pump_error()) {InterlockedExchange(&pump_failed,1);report("PUMP_WAIT_FAILED error=%lu",GetLastError());}
    MSG message;
    for (unsigned i=0;i<64 && PeekMessageW(&message,NULL,0,0,PM_REMOVE);++i) {
        TranslateMessage(&message);DispatchMessageW(&message);
    }
}
static LONG CALLBACK exception_context(EXCEPTION_POINTERS *e)
{
    static volatile LONG reporting;
    if (e->ExceptionRecord->ExceptionCode!=EXCEPTION_BREAKPOINT ||
        InterlockedCompareExchange(&reporting,1,0)) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT *c=e->ContextRecord;
    report("BREAKPOINT pid=%lu tid=%lu pc=%08lx sp=%08lx bp=%08lx eax=%08lx ebx=%08lx ecx=%08lx edx=%08lx esi=%08lx edi=%08lx",
        GetCurrentProcessId(),GetCurrentThreadId(),c->Eip,c->Esp,c->Ebp,
        c->Eax,c->Ebx,c->Ecx,c->Edx,c->Esi,c->Edi);
    unsigned char bytes[32];SIZE_T n=0;
    uintptr_t at=c->Eip>=8 ? c->Eip-8 : c->Eip;
    if (ReadProcessMemory(GetCurrentProcess(),(void *)at,bytes,sizeof(bytes),&n)) {
        char hex[65];
        for (SIZE_T i=0;i<n;++i) snprintf(hex+2*i,3,"%02x",bytes[i]);
        report("BREAKPOINT_CODE at=%p bytes=%s",(void *)at,hex);
    }
    HMODULE module;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)(uintptr_t)c->Eip,&module)) {
        wchar_t path[MAX_PATH]={0};GetModuleFileNameW(module,path,MAX_PATH-1);
        report("BREAKPOINT_MODULE base=%p offset=%08lx path=%ls",module,
            c->Eip-(DWORD)(uintptr_t)module,path);
    } else report("BREAKPOINT_MODULE none");
    DWORD frame=c->Ebp;
    for (unsigned i=0;i<8 && frame && !(frame&3);++i) {
        DWORD pair[2];
        if (!ReadProcessMemory(GetCurrentProcess(),(void *)(uintptr_t)frame,pair,sizeof(pair),&n)) break;
        report("BREAKPOINT_FRAME index=%u frame=%08lx return=%08lx",i,frame,pair[1]);
        if (pair[0]<=frame) break;
        frame=pair[0];
    }
    InterlockedExchange(&reporting,0);
    return EXCEPTION_CONTINUE_SEARCH;
}
static volatile LONG *refs(cef_base_ref_counted_t *b)
{ return (volatile LONG *)((char *)b+b->size); }
static void CEF_CALLBACK add_ref(cef_base_ref_counted_t *b)
{ InterlockedIncrement(refs(b)); }
static int CEF_CALLBACK release(cef_base_ref_counted_t *b)
{ return InterlockedDecrement(refs(b))==0; }
static int CEF_CALLBACK has_one(cef_base_ref_counted_t *b)
{ return InterlockedCompareExchange(refs(b),0,0)==1; }
static int CEF_CALLBACK has_any(cef_base_ref_counted_t *b)
{ return InterlockedCompareExchange(refs(b),0,0)>0; }
/* Static objects retain one owner reference until after cef_shutdown. */
#define INIT(o) do { (o).refs=1;(o).c.base=(cef_base_ref_counted_t){ \
    sizeof((o).c),add_ref,release,has_one,has_any}; } while (0)
static cef_string_t string(const wchar_t *s)
{ return (cef_string_t){(char16 *)s,wcslen(s),NULL}; }
static void CEF_CALLBACK command_line(cef_app_t *self,const cef_string_t *type,
    cef_command_line_t *cmd)
{
    (void)self;
    cef_string_t a=string(L"disable-gpu"),b=string(L"disable-gpu-compositing");
    cmd->append_switch(cmd,&a);cmd->append_switch(cmd,&b);
    if (software_only) {
        cef_string_t raster=string(L"disable-software-rasterizer");
        cef_string_t gpu_raster=string(L"disable-gpu-rasterization");
        cef_string_t gl=string(L"use-gl"),disabled=string(L"disabled");
        cmd->append_switch(cmd,&raster);cmd->append_switch(cmd,&gpu_raster);
        cmd->append_switch_with_value(cmd,&gl,&disabled);
    }
    char process[40]="browser";
    if (type && type->length) {
        size_t n=type->length<sizeof(process)-1 ? type->length : sizeof(process)-1;
        for (size_t i=0;i<n;++i) process[i]=(char)type->str[i];
        process[n]=0;
    }
    report("COMMAND_LINE pid=%lu type=%s software_only=%d",GetCurrentProcessId(),process,software_only);
    if (ipc_timeout[0]) {
        cef_string_t ipc=string(L"ipc-connection-timeout"),seconds=string(ipc_timeout);
        cmd->append_switch_with_value(cmd,&ipc,&seconds);
        report("IPC_TIMEOUT_SECONDS=%ls",ipc_timeout);
    }
    cef_string_t key=string(L"log-file"),value=string(L"C:\\cef-probe\\chromium.log");
    cmd->append_switch_with_value(cmd,&key,&value);
}
static void CEF_CALLBACK after_created(cef_life_span_handler_t *self,cef_browser_t *b)
{
    (void)self;open_browser=b;b->base.add_ref(&b->base);
    report("BROWSER_CREATED pid=%lu",GetCurrentProcessId());
}
static void CEF_CALLBACK before_close(cef_life_span_handler_t *self,cef_browser_t *b)
{
    (void)self;(void)b;closed=1;report("BROWSER_CLOSED");
}
static void inspect_document(cef_frame_t *frame)
{
    cef_string_t script=string(L"console.log('CEF_PROBE_DIAG '+JSON.stringify({protocol:location.protocol,ready:document.readyState,hasFocus:document.hasFocus(),active:document.activeElement?document.activeElement.id:null,background:getComputedStyle(document.body).backgroundColor,entry:(()=>{let e=document.getElementById('entry');if(!e)return null;let r=e.getBoundingClientRect();return {x:r.x,y:r.y,w:r.width,h:r.height,type:e.type,readonly:e.readOnly,disabled:e.disabled}})(),button:(()=>{let e=document.getElementById('check');if(!e)return null;let r=e.getBoundingClientRect();return {x:r.x,y:r.y,w:r.width,h:r.height}})()}))");
    frame->execute_java_script(frame,&script,NULL,0);
}

static void poll_navigation(void)
{
    static ULONGLONG next_check;
    char text[4096],*line,*end,*number_end;DWORD bytes=0;
    WCHAR url[4096];ULONGLONG now=GetTickCount64();
    if (!open_browser || now<next_check) return;
    next_check=now+1000;
    HANDLE f=CreateFileW(L"C:\\cef-probe\\navigate.txt",GENERIC_READ,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) return;
    DWORD size=GetFileSize(f,NULL);
    BOOL ok=size<sizeof(text) && ReadFile(f,text,size,&bytes,NULL);
    CloseHandle(f);
    if (!ok || bytes!=size || size<8 || memchr(text,0,size)) return;
    text[size]=0;line=strchr(text,'\n');if (!line) return;
    *line=0;unsigned long id=strtoul(text,&number_end,10);
    if (number_end==text || *number_end || id<=navigation_id || id>0x7fffffff) return;
    for (char *digit=text;*digit;++digit) if (*digit<'0' || *digit>'9') return;
    end=strstr(line+1,"\nEND\n");if (!end || end[5] || end==line+1) return;
    *end=0;if (strchr(line+1,'\n') || strchr(line+1,'\r')) return;
    if (!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,line+1,-1,url,4096)) return;
    navigation_id=(DWORD)id;
    if (!wcscmp(url,L"QUIT")) {
        cef_browser_host_t *host=open_browser->get_host(open_browser);
        host->close_browser(host,1);host->base.release(&host->base);return;
    }
    cef_frame_t *frame=open_browser->get_main_frame(open_browser);
    if (!frame) {report("NAVIGATION_NO_FRAME id=%lu",navigation_id);return;}
    if (!wcscmp(url,L"INSPECT")) inspect_document(frame);
    else if (!wcsncmp(url,L"https://",8) || !wcsncmp(url,L"http://",7) || !wcsncmp(url,L"file:///",8)) {
        loaded=0;load_error=0;input_ok=0;
        cef_string_t target_url=string(url);frame->load_url(frame,&target_url);
        report("NAVIGATION_REQUEST id=%lu",navigation_id);
    } else report("NAVIGATION_REJECTED id=%lu",navigation_id);
    frame->base.release(&frame->base);
}

static void CEF_CALLBACK load_end(cef_load_handler_t *self,cef_browser_t *b,
    cef_frame_t *frame,int status)
{
    (void)self;(void)b;
    if (frame->is_main(frame)) {
        loaded=1;report("MAIN_LOAD_END status=%d navigation=%lu",status,navigation_id);
        inspect_document(frame);
    }
}
static void CEF_CALLBACK load_failed(cef_load_handler_t *self,cef_browser_t *b,
    cef_frame_t *frame,cef_errorcode_t error,const cef_string_t *text,
    const cef_string_t *url)
{
    (void)self;(void)b;(void)text;(void)url;
    if (frame->is_main(frame) && error!=ERR_ABORTED) { load_error=error;report("MAIN_LOAD_ERROR code=%d",error); }
}
static int CEF_CALLBACK console(cef_display_handler_t *self,cef_browser_t *b,
    cef_log_severity_t level,const cef_string_t *message,const cef_string_t *source,int line)
{
    (void)self;(void)b;(void)level;(void)source;(void)line;
    const wchar_t *diagnostic=L"CEF_PROBE_DIAG ";
    if (message && message->length<600 && message->length>=wcslen(diagnostic) &&
        !wmemcmp((wchar_t *)message->str,diagnostic,wcslen(diagnostic))) {
        wchar_t text[600];memcpy(text,message->str,message->length*sizeof(*text));text[message->length]=0;
        report("DOM_DIAG %ls",text);
    }
    const wchar_t *marker=L"CEF_PROBE_INPUT_OK";
    if (message && message->length==wcslen(marker) && !wmemcmp((wchar_t *)message->str,marker,message->length)) {
        input_ok=1;report("INPUT_OK");
    }
    return 0;
}
static cef_life_span_handler_t *CEF_CALLBACK get_life(cef_client_t *self)
{ (void)self;add_ref(&life.c.base);return &life.c; }
static cef_load_handler_t *CEF_CALLBACK get_load(cef_client_t *self)
{ (void)self;add_ref(&load.c.base);return &load.c; }
static cef_display_handler_t *CEF_CALLBACK get_display(cef_client_t *self)
{ (void)self;add_ref(&display.c.base);return &display.c; }
static void CEF_CALLBACK view_rect(cef_render_handler_t *self,cef_browser_t *browser,cef_rect_t *rect)
{
    (void)self;(void)browser;*rect=(cef_rect_t){0,0,800,600};
}
static void CEF_CALLBACK paint(cef_render_handler_t *self,cef_browser_t *browser,
    cef_paint_element_type_t type,size_t count,const cef_rect_t *dirty,const void *buffer,int width,int height)
{
    (void)self;(void)browser;(void)count;(void)dirty;
    if (type!=PET_VIEW || osr_painted || !buffer || width<=0 || height<=0 || width>2048 || height>2048) return;
    const unsigned char *pixels=buffer;size_t total=(size_t)width*height,blue=0;
    /* The maintained local fixture's body is #15283b. A blank browser frame
     * cannot satisfy this content check. It does not stand in for real input. */
    for (size_t i=0;i<total;++i)
        blue+=pixels[4*i]==59 && pixels[4*i+1]==40 && pixels[4*i+2]==21;
    report("OSR_PAINT width=%d height=%d fixture_pixels=%u",width,height,(unsigned)blue);
    if (!blue || blue<total/100) return;
    osr_painted=1;
    BITMAPFILEHEADER file={0};BITMAPINFOHEADER info={0};
    file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(info);file.bfSize=file.bfOffBits+(DWORD)(4*total);
    info.biSize=sizeof(info);info.biWidth=width;info.biHeight=-height;info.biPlanes=1;info.biBitCount=32;
    HANDLE out=CreateFileW(L"C:\\cef-probe\\osr.bmp",GENERIC_WRITE,FILE_SHARE_READ,NULL,
        CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);DWORD wrote;
    if (out!=INVALID_HANDLE_VALUE) {
        osr_saved=WriteFile(out,&file,sizeof(file),&wrote,NULL) && wrote==sizeof(file) &&
            WriteFile(out,&info,sizeof(info),&wrote,NULL) && wrote==sizeof(info) &&
            WriteFile(out,buffer,(DWORD)(4*total),&wrote,NULL) && wrote==4*total;
        CloseHandle(out);
    }
    report("OSR_FIXTURE painted=1 saved=%d",osr_saved);
}
static cef_render_handler_t *CEF_CALLBACK get_paint(cef_client_t *self)
{ (void)self;add_ref(&paint_handler.c.base);return &paint_handler.c; }
static void CEF_CALLBACK context_ready(cef_browser_process_handler_t *self)
{
    (void)self;report("CONTEXT_READY");
    union fork_window window={0};window.common.window_name=string(L"AROS CEF probe");
    window.common.style=WS_OVERLAPPEDWINDOW|WS_VISIBLE;
    window.common.bounds=(cef_rect_t){80,80,800,600};
    if (embedded) {
        window.common.style=WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|WS_CLIPCHILDREN|WS_TABSTOP;
        window.common.parent_window=embedded_parent;
        window.common.bounds=(cef_rect_t){0,0,800,600};
    }
    window.common.windowless_rendering_enabled=windowless;
    cef_browser_settings_t settings={0};settings.size=sizeof(settings);
    cef_string_t url=string(target);
    int requested=create_browser(&window.common,&client.c,&url,&settings,NULL,NULL);
    if (!requested) { load_error=1;closed=1;report("CREATE_BROWSER_FAILED"); }
    else report("BROWSER_REQUESTED");
}
static cef_browser_process_handler_t *CEF_CALLBACK get_process(cef_app_t *self)
{ (void)self;add_ref(&process_handler.c.base);return &process_handler.c; }
static void CEF_CALLBACK webkit_ready(cef_render_process_handler_t *self)
{ (void)self;report("WEBKIT_READY pid=%lu tick=%llu",GetCurrentProcessId(),(unsigned long long)GetTickCount64()); }
static void CEF_CALLBACK js_context(cef_render_process_handler_t *self,cef_browser_t *browser,
    cef_frame_t *frame,cef_v8context_t *context)
{
    (void)self;(void)browser;(void)context;
    report("JS_CONTEXT_READY pid=%lu main=%d tick=%llu",GetCurrentProcessId(),frame->is_main(frame),
        (unsigned long long)GetTickCount64());
}
static cef_render_process_handler_t *CEF_CALLBACK get_render(cef_app_t *self)
{ (void)self;add_ref(&render_handler.c.base);return &render_handler.c; }


int wmain(int argc,wchar_t **argv)
{
    CreateDirectoryW(L"C:\\cef-probe",NULL);
    wchar_t label[49];
    DWORD label_length=GetEnvironmentVariableW(L"CEF_PROBE_LOG_LABEL",label,49);
    if (label_length>=49) return 8;
    for (DWORD i=0;i<label_length;++i)
        if (!((label[i]>=L'a' && label[i]<=L'z') || (label[i]>=L'A' && label[i]<=L'Z') ||
              (label[i]>=L'0' && label[i]<=L'9') || label[i]==L'-' || label[i]==L'_')) return 8;
    if (label_length) swprintf(event_log,128,L"C:\\cef-probe\\events-%ls.log",label);
    if (!AddVectoredExceptionHandler(1,exception_context)) {
        report("EXCEPTION_OBSERVER_FAILED error=%lu",GetLastError());return 9;
    }
    wchar_t keep[4];
    stay_open=GetEnvironmentVariableW(L"CEF_PROBE_STAY_OPEN",keep,4)==1 && keep[0]==L'1';
    wchar_t mode[16];
    DWORD mode_length=GetEnvironmentVariableW(L"CEF_PROBE_RENDER",mode,16);
    software_only=mode_length>0 && mode_length<16 && !wcscmp(mode,L"software-only");
    DWORD ipc_length=GetEnvironmentVariableW(L"CEF_PROBE_IPC_TIMEOUT",ipc_timeout,16);
    if (ipc_length) {
        wchar_t *end;
        long seconds=ipc_length<16 ? wcstol(ipc_timeout,&end,10) : 0;
        if (seconds<1 || seconds>600 || *end) { report("INVALID_IPC_TIMEOUT");return 8; }
    }
    wchar_t duration[16];DWORD duration_length=GetEnvironmentVariableW(L"CEF_PROBE_RUN_SECONDS",duration,16);
    if (duration_length) {
        wchar_t *end;
        long seconds=duration_length<16 ? wcstol(duration,&end,10) : 0;
        if (seconds<30 || seconds>1200 || *end) {report("INVALID_RUN_SECONDS");return 8;}
        run_seconds=(unsigned)seconds;
    }
    if (argc>1 && wcsncmp(argv[1],L"--",2)) target=argv[1];
    for (int i=1;i<argc;++i) if (!wcscmp(argv[i],L"--windowless")) windowless=1;
    for (int i=1;i<argc;++i) if (!wcscmp(argv[i],L"--scheduled-pump")) scheduled_pump=1;
    for (int i=1;i<argc;++i) if (!wcscmp(argv[i],L"--embedded")) embedded=1;
    int explicit_duration=0;
    for (int i=1;i<argc;++i) if (!wcsncmp(argv[i],L"--run-seconds=",14)) {
        wchar_t *end;long seconds=wcstol(argv[i]+14,&end,10);
        if (seconds<30 || seconds>1200 || *end) {report("INVALID_RUN_SECONDS");return 8;}
        run_seconds=(unsigned)seconds;explicit_duration=1;
    }
    if (embedded && windowless) {report("INCOMPATIBLE_EMBEDDED_WINDOWLESS");return 8;}
    if (windowless && !explicit_duration && run_seconds>300) run_seconds=300;
    report("LOAD_LIBRARY pid=%lu tick=%llu",GetCurrentProcessId(),(unsigned long long)GetTickCount64());
    HMODULE dll=LoadLibraryW(L"libcef.dll");
    if (!dll) { report("DLL_LOAD_FAILED error=%lu",GetLastError());return 2; }
#define RESOLVE(v,n) do { (v)=(__typeof__(v))GetProcAddress(dll,n); \
    if (!(v)) { report("EXPORT_MISSING %s",n);return 3; } } while (0)
    RESOLVE(execute_process,"cef_execute_process");RESOLVE(initialize,"cef_initialize");
    RESOLVE(loop_work,"cef_do_message_loop_work");RESOLVE(shutdown_cef,"cef_shutdown");
    RESOLVE(create_browser,"cef_browser_host_create_browser");
    int (*version)(int)=(int (*)(int))GetProcAddress(dll,"cef_version_info");
    const char *(*api_hash)(int)=(const char *(*)(int))GetProcAddress(dll,"cef_api_hash");
    const char *hash=api_hash ? api_hash(0) : NULL;
    if (!hash || strcmp(hash,"d0ce589299a554603525cb9fd0abe907db55b65d")) {
        report("UNSUPPORTED_PLATFORM_API");return 7;
    }
    report("START pid=%lu cef_major=%d settings_size=%u tick=%llu",GetCurrentProcessId(),
        version ? version(0) : -1,(unsigned)sizeof(union fork_settings),(unsigned long long)GetTickCount64());
    INIT(app);INIT(process_handler);INIT(render_handler);INIT(client);INIT(life);INIT(load);INIT(display);
    INIT(paint_handler);
    app.c.on_before_command_line_processing=command_line;
    app.c.get_browser_process_handler=get_process;
    app.c.get_render_process_handler=get_render;
    render_handler.c.on_web_kit_initialized=webkit_ready;
    render_handler.c.on_context_created=js_context;
    process_handler.c.on_context_initialized=context_ready;
    if (scheduled_pump) process_handler.c.on_schedule_message_pump_work=schedule_work;
    client.c.get_life_span_handler=get_life;client.c.get_load_handler=get_load;
    client.c.get_display_handler=get_display;
    if (windowless) client.c.get_render_handler=get_paint;
    paint_handler.c.get_view_rect=view_rect;paint_handler.c.on_paint=paint;
    life.c.on_after_created=after_created;life.c.on_before_close=before_close;
    load.c.on_load_end=load_end;load.c.on_load_error=load_failed;
    display.c.on_console_message=console;
    cef_main_args_t args={GetModuleHandleW(NULL)};
    int child=execute_process(&args,&app.c,NULL);
    if (child>=0) { report("CHILD_EXIT pid=%lu code=%d",GetCurrentProcessId(),child);return child; }
    if (embedded) {
        WNDCLASSW cls={0};cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(NULL);
        cls.lpszClassName=L"AROS CEF embedded parent";
        if (!RegisterClassW(&cls)) {report("EMBED_CLASS_FAILED error=%lu",GetLastError());return 10;}
        RECT rect={0,0,800,600};
        if (!AdjustWindowRectEx(&rect,WS_OVERLAPPEDWINDOW,FALSE,0)) {report("EMBED_RECT_FAILED error=%lu",GetLastError());return 10;}
        embedded_parent=CreateWindowW(cls.lpszClassName,L"AROS CEF embedded fixture",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
            80,80,rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,cls.hInstance,NULL);
        if (!embedded_parent) {report("EMBED_PARENT_FAILED error=%lu",GetLastError());return 10;}
        POINT origin={0,0};ClientToScreen(embedded_parent,&origin);
        report("EMBED_PARENT hwnd=%p client_origin=%ld,%ld",embedded_parent,origin.x,origin.y);
    }
    if (scheduled_pump) {
        WNDCLASSW cls={0};cls.lpfnWndProc=pump_procedure;cls.hInstance=GetModuleHandleW(NULL);
        cls.lpszClassName=L"AROS CEF external pump";
        if (!RegisterClassW(&cls)) {report("PUMP_CLASS_FAILED error=%lu",GetLastError());return 10;}
        pump_window=CreateWindowW(cls.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,NULL,cls.hInstance,NULL);
        if (!pump_window) {report("PUMP_WINDOW_FAILED error=%lu",GetLastError());return 10;}
        report("PUMP_MODE scheduled=1 settings_offset=%u handler_offset=%u",
            (unsigned)offsetof(cef_settings_t,external_message_pump),
            (unsigned)offsetof(cef_browser_process_handler_t,on_schedule_message_pump_work));
    }
    union fork_settings settings={0};
    settings.common.size=sizeof(settings);settings.common.no_sandbox=1;
    settings.common.windowless_rendering_enabled=windowless;
    settings.common.external_message_pump=scheduled_pump;
    if (windowless) {DeleteFileW(L"C:\\cef-probe\\osr.bmp");report("OSR_MODE enabled=1");}
    if (!initialize(&args,&settings.common,&app.c,NULL)) { report("INITIALIZE_FAILED");return 4; }
    pump_ready=1;
    if (scheduled_pump && pump_again) {
        pump_again=0;
        if (!PostMessageW(pump_window,PUMP_MESSAGE,0,0)) InterlockedExchange(&pump_failed,1);
    }
    report("INITIALIZED tick=%llu run_seconds=%u",(unsigned long long)GetTickCount64(),run_seconds);
    ULONGLONG end=GetTickCount64()+1000ULL*run_seconds;
    ULONGLONG progress=0;
    while (!closed && !pump_error() && (windowless ? !(loaded && osr_painted) : (!input_ok || stay_open)) && GetTickCount64()<end) {
        pump_once();poll_navigation();
        if (scheduled_pump && GetTickCount64()>=progress) {
            report("PUMP_PROGRESS requests=%ld calls=%u timers=%u fallbacks=%u pending=%d failed=%d",pump_requests,pump_calls,pump_timers,pump_fallbacks,pump_again,pump_error());
            progress=GetTickCount64()+5000;
        }
    }
    if (!closed && open_browser) {
        cef_browser_host_t *host=open_browser->get_host(open_browser);
        host->close_browser(host,1);host->base.release(&host->base);
        end=GetTickCount64()+30000;
        while (!closed && GetTickCount64()<end) {pump_once();}
    }
    if (!closed) { report("CLOSE_TIMEOUT requests=%ld calls=%u timers=%u pending=%d failed=%d",pump_requests,pump_calls,pump_timers,pump_again,pump_error());return 5; }
    if (open_browser) open_browser->base.release(&open_browser->base);
    shutdown_cef();
    if (embedded && IsWindow(embedded_parent)) {
        if (!DestroyWindow(embedded_parent)) {report("EMBED_DESTROY_FAILED error=%lu",GetLastError());return 11;}
        report("EMBED_PARENT_CLOSED");
    }
    if (scheduled_pump) {
        DestroyWindow(pump_window);
        report("PUMP_SUMMARY requests=%ld calls=%u timers=%u fallbacks=%u failed=%d",pump_requests,pump_calls,pump_timers,pump_fallbacks,pump_error());
    }
    report("RESULT loaded=%d input=%d error=%d closed=%d osr=%d painted=%d saved=%d",
        loaded,input_ok,load_error,closed,windowless,osr_painted,osr_saved);
    return loaded && !load_error && !pump_error() && (!scheduled_pump || (pump_requests>0 && pump_calls>0)) &&
        (!windowless || (osr_painted && osr_saved)) ? 0 : 6;
}

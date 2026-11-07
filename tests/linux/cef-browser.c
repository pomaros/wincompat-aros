/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Standalone PE32 consumer of the installed CEF 108 C API. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stddef.h>
#include <string.h>
#include <wchar.h>
#include "include/capi/cef_app_capi.h"
#include "include/capi/cef_browser_capi.h"
#include "include/capi/cef_client_capi.h"
#include "include/capi/cef_render_process_handler_capi.h"

static __typeof__(&cef_execute_process) execute_process;
static __typeof__(&cef_initialize) initialize;
static __typeof__(&cef_do_message_loop_work) loop_work;
static __typeof__(&cef_shutdown) shutdown_cef;
static __typeof__(&cef_browser_host_create_browser) create_browser;
static cef_browser_t *open_browser;
static int closed, loaded, input_ok, load_error;
static int software_only;
static unsigned run_seconds=300;
static wchar_t ipc_timeout[16];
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
_Static_assert(sizeof(cef_browser_settings_t)==176,"installed browser settings ABI");

#define OBJECT(type,name) static struct { type c; volatile LONG refs; } name
OBJECT(cef_app_t,app);
OBJECT(cef_browser_process_handler_t,process_handler);
OBJECT(cef_render_process_handler_t,render_handler);
OBJECT(cef_client_t,client);
OBJECT(cef_life_span_handler_t,life);
OBJECT(cef_load_handler_t,load);
OBJECT(cef_display_handler_t,display);

static void report(const char *format,...)
{
    char text[768];va_list ap;va_start(ap,format);
    int n=vsnprintf(text,sizeof(text)-3,format,ap);va_end(ap);
    if (n<0) return;
    if (n>(int)sizeof(text)-3) n=sizeof(text)-3;
    text[n++]='\r';text[n++]='\n';
    DWORD wrote;
    HANDLE f=CreateFileW(L"C:\\cef-probe\\events.log",FILE_APPEND_DATA,
        FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f!=INVALID_HANDLE_VALUE) { WriteFile(f,text,n,&wrote,NULL);CloseHandle(f); }
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text,n,&wrote,NULL);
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
static void CEF_CALLBACK load_end(cef_load_handler_t *self,cef_browser_t *b,
    cef_frame_t *frame,int status)
{
    (void)self;(void)b;
    if (frame->is_main(frame)) { loaded=1;report("MAIN_LOAD_END status=%d",status); }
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
static void CEF_CALLBACK context_ready(cef_browser_process_handler_t *self)
{
    (void)self;report("CONTEXT_READY");
    union fork_window window={0};window.common.window_name=string(L"AROS CEF probe");
    window.common.style=WS_OVERLAPPEDWINDOW|WS_VISIBLE;
    window.common.bounds=(cef_rect_t){80,80,800,600};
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
    if (!AddVectoredExceptionHandler(1,exception_context)) {
        report("EXCEPTION_OBSERVER_FAILED error=%lu",GetLastError());return 9;
    }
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
    report("START pid=%lu cef_major=%d settings_size=%u",GetCurrentProcessId(),
        version ? version(0) : -1,(unsigned)sizeof(union fork_settings));
    INIT(app);INIT(process_handler);INIT(render_handler);INIT(client);INIT(life);INIT(load);INIT(display);
    app.c.on_before_command_line_processing=command_line;
    app.c.get_browser_process_handler=get_process;
    app.c.get_render_process_handler=get_render;
    render_handler.c.on_web_kit_initialized=webkit_ready;
    render_handler.c.on_context_created=js_context;
    process_handler.c.on_context_initialized=context_ready;
    client.c.get_life_span_handler=get_life;client.c.get_load_handler=get_load;
    client.c.get_display_handler=get_display;
    life.c.on_after_created=after_created;life.c.on_before_close=before_close;
    load.c.on_load_end=load_end;load.c.on_load_error=load_failed;
    display.c.on_console_message=console;
    cef_main_args_t args={GetModuleHandleW(NULL)};
    int child=execute_process(&args,&app.c,NULL);
    if (child>=0) { report("CHILD_EXIT pid=%lu code=%d",GetCurrentProcessId(),child);return child; }
    union fork_settings settings={0};
    settings.common.size=sizeof(settings);settings.common.no_sandbox=1;
    if (!initialize(&args,&settings.common,&app.c,NULL)) { report("INITIALIZE_FAILED");return 4; }
    report("INITIALIZED tick=%llu run_seconds=%u",(unsigned long long)GetTickCount64(),run_seconds);
    ULONGLONG end=GetTickCount64()+1000ULL*run_seconds;
    while (!closed && !input_ok && GetTickCount64()<end) { loop_work();Sleep(10); }
    if (!closed && open_browser) {
        cef_browser_host_t *host=open_browser->get_host(open_browser);
        host->close_browser(host,1);host->base.release(&host->base);
        end=GetTickCount64()+30000;
        while (!closed && GetTickCount64()<end) { loop_work();Sleep(10); }
    }
    if (!closed) { report("CLOSE_TIMEOUT");return 5; }
    if (open_browser) open_browser->base.release(&open_browser->base);
    shutdown_cef();
    report("RESULT loaded=%d input=%d error=%d closed=%d",loaded,input_ok,load_error,closed);
    return loaded && !load_error ? 0 : 6;
}

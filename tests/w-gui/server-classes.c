/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define __WINESRC__
#include <ntstatus.h>
#define WIN32_NO_STATUS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
#include <wine/server.h>
#include <wine/unixlib.h>
#include <pthread.h>
static DWORD WINAPI class_wait(HANDLE,DWORD);
static HANDLE WINAPI mutant_create_thread(LPSECURITY_ATTRIBUTES,SIZE_T,LPTHREAD_START_ROUTINE,LPVOID,DWORD,LPDWORD);
static void WINAPI class_exit(UINT);
#ifdef WGUI_TLS_PROOF
static BOOL WINAPI tls_start_event(HANDLE);
#define SetEvent tls_start_event
#endif
#define CreateThread mutant_create_thread
#define ExitProcess class_exit
#define WaitForSingleObject class_wait
#define mainCRTStartup wcon_mainCRTStartup
#include "../w-con/console.c"
#undef CreateThread
#undef mainCRTStartup
#undef WaitForSingleObject
#undef ExitProcess
#ifdef WGUI_TLS_PROOF
#undef SetEvent
#endif
static pthread_rwlock_t rwlock=PTHREAD_RWLOCK_INITIALIZER;
static HANDLE readers_ready,readers_release;
static unsigned readers;
static void reader_checks(void)
{
    if(pthread_rwlock_rdlock(&rwlock))fail(162);
    unsigned index=__atomic_fetch_add(&readers,1,__ATOMIC_SEQ_CST);
    if(index==0) {
        if(WaitForSingleObject(readers_ready,10000)!=WAIT_OBJECT_0)fail(163);
        if(pthread_rwlock_trywrlock(&rwlock)!=16 || pthread_rwlock_destroy(&rwlock)!=16)fail(164);
        if(!SetEvent(readers_release))fail(165);
    } else if(index==1) {
        if(!SetEvent(readers_ready) || WaitForSingleObject(readers_release,10000)!=WAIT_OBJECT_0)fail(166);
        if(pthread_rwlock_trywrlock(&rwlock)!=16)fail(167);
    } else fail(168);
    if(pthread_rwlock_unlock(&rwlock))fail(169);
}
#ifdef WGUI_TLS_PROOF
NTSTATUS __wine_aros_tls_padding_probe(ULONG *);
static DWORD tls_indices[70],ordinary_index,expanded_index;
static HANDLE tls_ready,tls_release;
static unsigned tls_arrivals;
static void tls_init(void)
{
    ordinary_index=expanded_index=TLS_OUT_OF_INDEXES;
    for(unsigned i=0;i<70;++i) {
        DWORD index=TlsAlloc();if(index==TLS_OUT_OF_INDEXES)fail(180);tls_indices[i]=index;
        if(index<64 && ordinary_index==TLS_OUT_OF_INDEXES)ordinary_index=index;
        if(index>=64 && expanded_index==TLS_OUT_OF_INDEXES)expanded_index=index;
    }
    if(ordinary_index==TLS_OUT_OF_INDEXES || expanded_index==TLS_OUT_OF_INDEXES)fail(181);
    if(!TlsSetValue(ordinary_index,(void *)0x1111) || !TlsSetValue(expanded_index,(void *)0x2222))fail(182);
    NtCurrentTeb()->TlsExpansionSlots[1023]=(void *)0x3333;
    tls_ready=CreateEventW(NULL,TRUE,FALSE,NULL);tls_release=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!tls_ready || !tls_release)fail(183);
    ULONG bad=1088;
    if(NtSetInformationThread((HANDLE)-2,ThreadZeroTlsCell,&bad,4)!=STATUS_INVALID_PARAMETER ||
       NtSetInformationThread((HANDLE)-2,ThreadZeroTlsCell,NULL,3)!=STATUS_INVALID_PARAMETER ||
       NtSetInformationThread((HANDLE)-2,ThreadZeroTlsCell,NULL,4)!=STATUS_ACCESS_VIOLATION ||
       NtSetInformationThread(NULL,ThreadZeroTlsCell,&ordinary_index,4)!=STATUS_NOT_SUPPORTED)fail(184);
    ULONG last=1087;
    if(__wine_aros_tls_padding_probe(&last) || NtCurrentTeb()->TlsExpansionSlots[1023])fail(196);
    NtCurrentTeb()->TlsExpansionSlots[1023]=(void *)0x3333;
}
static void tls_worker_checks(void)
{
    UINT64 id=(UINT64)NtCurrentTeb()->ClientId.UniqueThread;
    if(!TlsSetValue(ordinary_index,(void *)(id+0x1000)) || !TlsSetValue(expanded_index,(void *)(id+0x2000)))fail(185);
    NtCurrentTeb()->TlsExpansionSlots[1023]=(void *)(id+0x3000);
    unsigned n=__atomic_add_fetch(&tls_arrivals,1,__ATOMIC_SEQ_CST);
    if(n==2 && !SetEvent(tls_ready))fail(186);
    if(n>2 || WaitForSingleObject(tls_release,10000)!=WAIT_OBJECT_0)fail(187);
    if(TlsGetValue(ordinary_index) || TlsGetValue(expanded_index) || NtCurrentTeb()->TlsExpansionSlots[1023])fail(188);
}
static BOOL WINAPI tls_start_event(HANDLE event)
{
    if(WaitForSingleObject(tls_ready,10000)!=WAIT_OBJECT_0)fail(189);
    if(!TlsFree(ordinary_index) || !TlsFree(expanded_index))fail(190);
    ULONG last=1087;
    if(NtSetInformationThread((HANDLE)-2,ThreadZeroTlsCell,&last,4))fail(191);
    if(TlsGetValue(ordinary_index) || TlsGetValue(expanded_index) || NtCurrentTeb()->TlsExpansionSlots[1023])fail(192);
    if(!SetEvent(tls_release))fail(193);
    return SetEvent(event);
}
static void tls_cleanup(void)
{
    for(unsigned i=0;i<70;++i)if(tls_indices[i]!=ordinary_index && tls_indices[i]!=expanded_index && !TlsFree(tls_indices[i]))fail(194);
    if(!CloseHandle(tls_ready) || !CloseHandle(tls_release))fail(195);
}
#endif
static struct obj_locator create(const WCHAR *name,UINT64 instance,UINT *atom,UINT expected)
{
    struct obj_locator locator={0};
    SERVER_START_REQ(create_class)
    {
        req->local=1;req->atom=0;req->style=0x1234;req->instance=instance;
        req->client_ptr=0xabcdef0123456789;req->cls_extra=32;req->win_extra=16;req->name_offset=3;
        wine_server_add_data(req,name,52);
        if(wine_server_call(req)!=expected)fail(140);
        locator=reply->locator;*atom=reply->atom;
    }
    SERVER_END_REQ;
    return locator;
}
static void destroy(const WCHAR *name,UINT64 instance,UINT expected)
{
    SERVER_START_REQ(destroy_class)
    {
        req->atom=0;req->instance=instance;wine_server_add_data(req,name,52);
        if(wine_server_call(req)!=expected)fail(141);
        if(!expected && reply->client_ptr!=0xabcdef0123456789)fail(142);
    }
    SERVER_END_REQ;
}
static const shared_object_t *object(void *view,SIZE_T size,struct obj_locator locator)
{
    if(!locator.id || locator.offset>size || sizeof(shared_object_t)+32>size-locator.offset)fail(143);
    return (const shared_object_t *)((BYTE *)view+locator.offset);
}
static void check(const shared_object_t *obj,UINT64 id,UINT atom,UINT64 instance,const WCHAR *name)
{
    for(unsigned tries=0;tries<100000;++tries)
    {
        UINT64 seq=__atomic_load_n((const volatile UINT64 *)&obj->seq,__ATOMIC_ACQUIRE);
        if(seq&1)continue;
        UINT64 actual=__atomic_load_n((const volatile UINT64 *)&obj->id,__ATOMIC_RELAXED);
        unsigned valid=actual==id;
        if(id)
        {
            const class_shm_t *c=&obj->shm.class;
            valid=valid && c->atom==atom && c->style==0x1234 && c->instance==instance &&
                  c->cls_extra==32 && c->win_extra==16 && c->name_len==52 && c->name_offset==3;
            for(unsigned i=0;i<26;++i)if(c->name[i]!=name[i])valid=0;
            for(unsigned i=0;i<32;++i)if(c->extra[i])valid=0;
        }
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if(seq!=__atomic_load_n((const volatile UINT64 *)&obj->seq,__ATOMIC_RELAXED))continue;
        if(!valid)fail(144);
        return;
    }
    fail(145);
}
static void invalidated(const shared_object_t *obj,UINT64 old)
{
    for(unsigned tries=0;tries<100000;++tries) {
        UINT64 seq=__atomic_load_n((const volatile UINT64 *)&obj->seq,__ATOMIC_ACQUIRE);
        if(seq&1)continue;
        UINT64 id=__atomic_load_n((const volatile UINT64 *)&obj->id,__ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if(seq!=__atomic_load_n((const volatile UINT64 *)&obj->seq,__ATOMIC_RELAXED))continue;
        if(id==old)fail(153);
        return;
    }
    fail(154);
}
static void utf8_checks(void)
{
    static const WCHAR text[]={'A',0xe9,0xd83d,0xde00,0,'Z'};
    static const unsigned char expected[]={'A',0xc3,0xa9,0xf0,0x9f,0x98,0x80,0,'Z'};
    static const WCHAR malformed[]={0xd800,'X'};
    char output[16];memset(output,0x7e,sizeof(output));
    if(ntdll_wcstoumbs(text,6,output,sizeof(output),TRUE)!=9)fail(155);
    for(unsigned i=0;i<9;++i)if((unsigned char)output[i]!=expected[i])fail(156);
    if(output[9]!=0x7e)fail(157);
    memset(output,0x7e,sizeof(output));
    if(ntdll_wcstoumbs(text,6,output,2,FALSE)!=1 || output[0]!='A' || output[1]!=0x7e)fail(158);
    if(ntdll_wcstoumbs(malformed,2,output,sizeof(output),TRUE)!=-1)fail(159);
    if(ntdll_wcstoumbs(malformed,2,output,sizeof(output),FALSE)!=4 ||
       (unsigned char)output[0]!=0xef || (unsigned char)output[1]!=0xbf ||
       (unsigned char)output[2]!=0xbd || output[3]!='X')fail(160);
    if(ntdll_wcstoumbs(text,0,NULL,0,TRUE) || ntdll_wcstoumbs(text,6,NULL,0,FALSE) ||
       ntdll_wcstoumbs(text,0xffffffffu,output,sizeof(output),FALSE)!=-1)fail(161);
}
static HANDLE station_create(HANDLE root,const WCHAR *name,unsigned length)
{
    HANDLE handle=0;
    SERVER_START_REQ(create_winstation) {
        req->flags=0;req->access=STANDARD_RIGHTS_REQUIRED|WINSTA_ALL_ACCESS;req->attributes=OBJ_OPENIF|OBJ_CASE_INSENSITIVE;req->rootdir=wine_server_obj_handle(root);
        wine_server_add_data(req,name,length);
        if(wine_server_call(req))fail(234);handle=wine_server_ptr_handle(reply->handle);
    } SERVER_END_REQ;
    if(!handle)fail(235);return handle;
}
static void station_set(HANDLE handle)
{
    SERVER_START_REQ(set_process_winstation) {
        req->handle=wine_server_obj_handle(handle);if(wine_server_call(req))fail(236);
    } SERVER_END_REQ;
    SERVER_START_REQ(get_process_winstation) {
        if(wine_server_call(req) || wine_server_ptr_handle(reply->handle)!=handle)fail(237);
    } SERVER_END_REQ;
}
static void station_close(HANDLE handle,NTSTATUS expected)
{
    SERVER_START_REQ(close_winstation) {
        req->handle=wine_server_obj_handle(handle);if(wine_server_call(req)!=(unsigned)expected)fail(238);
    } SERVER_END_REQ;
}
static void station_checks(void)
{
    WCHAR directory[]=L"\\Sessions\\0\\Windows\\WindowStations";
    UNICODE_STRING name={sizeof(directory)-2,sizeof(directory),directory};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&name,0,0,0};HANDLE root,alias=0;
    if(NtOpenDirectoryObject(&root,0x0006 /* create object | traverse */,&attr))fail(239);
    SERVER_START_REQ(get_process_winstation) {
        if(wine_server_call(req) || reply->handle)fail(240);
    } SERVER_END_REQ;
    WCHAR first[]=L"WineFixture\u00c9",folded[]=L"winefixture\u00e9",other[]=L"WineFixtureOther";
    HANDLE a=station_create(root,first,sizeof(first)-2);
    SERVER_START_REQ(open_winstation) {
        req->access=MAXIMUM_ALLOWED;req->attributes=OBJ_CASE_INSENSITIVE;req->rootdir=wine_server_obj_handle(root);
        wine_server_add_data(req,folded,sizeof(folded)-2);
        if(wine_server_call(req))fail(241);alias=wine_server_ptr_handle(reply->handle);
    } SERVER_END_REQ;
    if(!alias || alias==a)fail(242);station_set(a);
    station_close(a,STATUS_ACCESS_DENIED);
    if(NtClose(a)!=STATUS_HANDLE_NOT_CLOSABLE)fail(243);
    SERVER_START_REQ(set_user_object_info) {
        req->handle=wine_server_obj_handle(a);req->flags=SET_USER_OBJECT_SET_FLAGS;req->obj_flags=WSF_VISIBLE;
        if(wine_server_call(req) || reply->old_obj_flags || reply->is_desktop)fail(244);
    } SERVER_END_REQ;
    WCHAR queried[32];
    SERVER_START_REQ(set_user_object_info) {
        req->handle=wine_server_obj_handle(alias);req->flags=0;req->obj_flags=0;wine_server_set_reply(req,queried,sizeof(queried));
        if(wine_server_call(req) || reply->is_desktop || reply->old_obj_flags!=WSF_VISIBLE || wine_server_reply_size(reply)!=sizeof(first)-2 || memcmp(queried,first,sizeof(first)-2))fail(245);
    } SERVER_END_REQ;
    station_close(alias,0);HANDLE b=station_create(root,other,sizeof(other)-2);station_set(b);station_close(a,0);
    if(NtClose(root))fail(246);
}
static HANDLE desktop_default_handle,desktop_main_handle;
static struct obj_locator desktop_default_locator,desktop_main_locator;
static struct obj_locator desktop_set(HANDLE handle)
{
    struct obj_locator locator={0};
    SERVER_START_REQ(set_thread_desktop) {
        req->handle=wine_server_obj_handle(handle);if(wine_server_call(req))fail(247);locator=reply->locator;
    } SERVER_END_REQ;
    if(!locator.id || !locator.offset)fail(248);return locator;
}
static HANDLE desktop_create(const WCHAR *name,unsigned bytes)
{
    HANDLE handle=0;
    SERVER_START_REQ(create_desktop) {
        req->flags=0;req->access=STANDARD_RIGHTS_REQUIRED|0x1ff;req->attributes=OBJ_CASE_INSENSITIVE|OBJ_OPENIF;
        wine_server_add_data(req,name,bytes);if(wine_server_call(req))fail(249);handle=wine_server_ptr_handle(reply->handle);
    } SERVER_END_REQ;
    if(!handle)fail(250);return handle;
}
static UINT root_main[2],root_default[2];
static DWORD fixture_main_tid;
static void get_roots(unsigned force,UINT out[2])
{
    SERVER_START_REQ(get_desktop_window) {
        req->force=force;if(wine_server_call(req))fail(272);
        out[0]=reply->top_window;out[1]=reply->msg_window;
    } SERVER_END_REQ;
}
static const shared_object_t *root_shared(void *view,SIZE_T size,UINT handle,struct obj_locator class)
{
    unsigned index=((handle&0xffff)-FIRST_USER_HANDLE)>>1;
    if(!handle || index>=MAX_USER_HANDLES)fail(273);
    const struct user_entry *entry=&((const session_shm_t *)view)->user_entries[index];
    UINT64 uniq=__atomic_load_n((const volatile UINT64 *)&entry->uniq,__ATOMIC_ACQUIRE);
    if(entry->type!=NTUSER_OBJ_WINDOW || entry->generation!=handle>>16 || entry->pid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueProcess || entry->tid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread)fail(274);
    struct obj_locator loc={entry->id,entry->offset};const shared_object_t *obj=object(view,size,loc);
    if(obj->id!=entry->id || (obj->seq&1) || obj->shm.window.class.id!=class.id ||
       obj->shm.window.class.offset!=class.offset || obj->shm.window.dpi_context!=NTUSER_DPI_PER_MONITOR_AWARE ||
       uniq!=__atomic_load_n((const volatile UINT64 *)&entry->uniq,__ATOMIC_ACQUIRE))fail(275);
    return obj;
}
static void property_checks(UINT top,UINT other)
{
    WCHAR name[]=L"FixtureÉ",folded[]=L"fixtureé",display[]=L"__wine_display_device_guid";
    lparam_t value=(lparam_t)0xdeadbeef12345678ULL;
    SERVER_START_REQ(get_window_property) {req->window=top;req->atom=0;wine_server_add_data(req,display,sizeof(display)-2);
        if(wine_server_call(req) || reply->data)fail(300);} SERVER_END_REQ;
    SERVER_START_REQ(set_window_property) {req->window=top;req->atom=0;req->data=value;wine_server_add_data(req,name,sizeof(name)-2);
        if(wine_server_call(req))fail(301);} SERVER_END_REQ;
    SERVER_START_REQ(get_window_property) {req->window=top;req->atom=0;wine_server_add_data(req,folded,sizeof(folded)-2);
        if(wine_server_call(req) || reply->data!=value)fail(302);} SERVER_END_REQ;
    SERVER_START_REQ(get_window_property) {req->window=other;req->atom=0;wine_server_add_data(req,name,sizeof(name)-2);
        if(wine_server_call(req) || reply->data)fail(303);} SERVER_END_REQ;
    SERVER_START_REQ(set_window_property) {req->window=top;req->atom=42;req->data=0;if(wine_server_call(req))fail(304);} SERVER_END_REQ;
    struct property_data props[2];
    SERVER_START_REQ(get_window_properties) {req->window=top;wine_server_set_reply(req,props,sizeof(props));
        if(wine_server_call(req) || reply->total!=2 || wine_server_reply_size(reply)!=sizeof(props))fail(305);} SERVER_END_REQ;
    if(!props[0].string || props[0].data!=value || props[1].string || props[1].atom!=42 || props[1].data)fail(306);
    SERVER_START_REQ(remove_window_property) {req->window=top;req->atom=42;if(wine_server_call(req) || reply->data)fail(307);} SERVER_END_REQ;
    SERVER_START_REQ(remove_window_property) {req->window=top;req->atom=0;wine_server_add_data(req,folded,sizeof(folded)-2);
        if(wine_server_call(req) || reply->data!=value)fail(308);} SERVER_END_REQ;
    /* Leave one real named value for destruction to release its global atom. */
    SERVER_START_REQ(set_window_property) {req->window=top;req->atom=0;req->data=value;wine_server_add_data(req,name,sizeof(name)-2);
        if(wine_server_call(req))fail(309);} SERVER_END_REQ;
}
static void desktop_root_checks(void *view,SIZE_T size)
{
    struct obj_locator classes[2]={{0}};UINT atoms[2]={0};WCHAR message[]=L"Message";
    for(unsigned i=0;i<2;++i) {
        SERVER_START_REQ(create_class) {
            req->local=0;req->atom=i?0:0x8001;req->style=0;req->instance=0;req->client_ptr=0;
            req->cls_extra=0;req->win_extra=0;req->name_offset=0;
            if(i)wine_server_add_data(req,message,sizeof(message)-2);
            if(wine_server_call(req))fail(276);classes[i]=reply->locator;atoms[i]=reply->atom;
        } SERVER_END_REQ;
    }
    UINT roots[2];get_roots(0,roots);if(roots[0] || roots[1])fail(277);
    get_roots(1,root_main);if(!root_main[0] || !root_main[1] || root_main[0]==root_main[1])fail(278);
    for(unsigned i=0;i<2;++i)root_shared(view,size,root_main[i],classes[i]);
    property_checks(root_main[0],root_main[1]);
    get_roots(1,roots);if(roots[0]!=root_main[0] || roots[1]!=root_main[1])fail(279);
    desktop_set(desktop_default_handle);get_roots(0,roots);if(roots[0] || roots[1])fail(280);
    get_roots(1,root_default);if(root_default[0]==root_main[0] || root_default[1]==root_main[1])fail(281);
    for(unsigned i=0;i<2;++i)root_shared(view,size,root_default[i],classes[i]);
    WCHAR name[]=L"RootRetirement";HANDLE temp=desktop_create(name,sizeof(name)-2);desktop_set(temp);get_roots(1,roots);
    property_checks(roots[0],roots[1]);
    const shared_object_t *old[2];for(unsigned i=0;i<2;++i)old[i]=root_shared(view,size,roots[i],classes[i]);
    desktop_set(desktop_main_handle);if(NtClose(temp))fail(282);
    for(unsigned i=0;i<2;++i) {
        const struct user_entry *entry=&((const session_shm_t *)view)->user_entries[((roots[i]&0xffff)-FIRST_USER_HANDLE)>>1];
        if(entry->type || old[i]->id || (old[i]->seq&1))fail(283);
    }
    for(unsigned i=0;i<2;++i) {
        SERVER_START_REQ(destroy_class) {req->atom=atoms[i];req->instance=0;if(wine_server_call(req))fail(284);} SERVER_END_REQ;
    }
}
static void desktop_thread_checks(void)
{
    DWORD tid=(DWORD)(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;
    HANDLE expected=tid==fixture_main_tid?desktop_main_handle:desktop_default_handle;
    struct obj_locator locator=tid==fixture_main_tid?desktop_main_locator:desktop_default_locator;
    SERVER_START_REQ(get_thread_desktop) {
        req->tid=tid;if(wine_server_call(req) || wine_server_ptr_handle(reply->handle)!=expected ||
           reply->locator.id!=locator.id || reply->locator.offset!=locator.offset)fail(251);
    } SERVER_END_REQ;
    UINT roots[2];get_roots(0,roots);UINT *expected_roots=tid==fixture_main_tid?root_main:root_default;
    if(roots[0]!=expected_roots[0] || roots[1]!=expected_roots[1])fail(285);
}
static UINT64 publish_monitor(BOOL increment,struct monitor_info *info)
{
    UINT64 serial=0;
    SERVER_START_REQ(set_winstation_monitors) {
        req->increment=increment;wine_server_add_data(req,info,sizeof(*info));
        if(wine_server_call(req))fail(411);serial=reply->serial;
    } SERVER_END_REQ;
    return serial;
}
static UINT native_window_create(UINT parent,UINT owner,const WCHAR *name,UINT style)
{
    UINT handle=0;
    SERVER_START_REQ(create_window) {
        req->parent=parent;req->owner=owner;req->atom=0;req->class_instance=0x2233440000;
        wine_server_add_data(req,name,52);
        req->instance=0x2233440000;req->dpi_context=0x6010;req->style=style;req->ex_style=0;
        if(wine_server_call(req) || !reply->handle || reply->parent!=parent || reply->owner!=owner ||
           reply->extra!=16 || reply->class_ptr!=0xabcdef0123456789)fail(424);
        handle=reply->handle;
    } SERVER_END_REQ;
    return handle;
}
static void native_window_destroy(UINT handle,NTSTATUS expected)
{
    SERVER_START_REQ(destroy_window) {req->handle=handle;if(wine_server_call(req)!=expected)fail(425);} SERVER_END_REQ;
}
static UINT64 native_window_get(UINT handle,int offset,UINT size,NTSTATUS expected)
{
    UINT64 value=0;
    SERVER_START_REQ(get_window_info) {
        req->handle=handle;req->offset=offset;req->size=size;
        if(wine_server_call(req)!=expected || (!expected && reply->last_active!=handle))fail(428);
        value=reply->info;
    } SERVER_END_REQ;
    return value;
}
static UINT64 native_window_set(UINT handle,int offset,UINT size,UINT64 value,NTSTATUS expected)
{
    UINT64 old=0;
    SERVER_START_REQ(set_window_info) {
        req->handle=handle;req->offset=offset;req->size=size;req->new_info=value;
        if(wine_server_call(req)!=expected)fail(429);old=reply->old_info;
    } SERVER_END_REQ;
    return old;
}
static void native_custom_region(UINT window,BOOL surface)
{
    BYTE data[16];memset(data,0xaa,sizeof(data));
    SERVER_START_REQ(get_window_region) {
        req->window=window;req->surface=surface;wine_server_set_reply(req,data,sizeof(data));
        if(wine_server_call(req) || reply->total_size || wine_server_reply_size(reply) || data[0]!=0xaa ||
           reply->visible_rect.left || reply->visible_rect.top || reply->visible_rect.right || reply->visible_rect.bottom)fail(442);
    } SERVER_END_REQ;
}
static void native_visible_region(UINT window,UINT capacity,NTSTATUS expected)
{
    BYTE data[16];memset(data,0xaa,sizeof(data));
    SERVER_START_REQ(get_visible_region) {
        req->window=window;req->flags=0;wine_server_set_reply(req,data,capacity);
        if(wine_server_call(req)!=expected || reply->top_win!=window || reply->total_size!=16 || reply->paint_flags)fail(438);
        if(expected) {if(data[0]!=0xaa || wine_server_reply_size(reply))fail(439);}
        else {
            if(wine_server_reply_size(reply)!=16)fail(440);
            for(unsigned i=0;i<16;++i)if(data[i])fail(441);
        }
    } SERVER_END_REQ;
}
static void native_window_rectangles(UINT handle,UINT relative,UINT dpi,NTSTATUS expected)
{
    SERVER_START_REQ(get_window_rectangles) {
        req->handle=handle;req->relative=relative;req->dpi=dpi;
        if(wine_server_call(req)!=expected)fail(436);
        if(!expected && (reply->window.left || reply->window.top || reply->window.right || reply->window.bottom ||
            reply->client.left || reply->client.top || reply->client.right || reply->client.bottom))fail(437);
    } SERVER_END_REQ;
}
static void native_window_metadata(UINT handle)
{
    SERVER_START_REQ(init_window_info) {
        req->handle=handle;req->style=WS_OVERLAPPEDWINDOW;req->ex_style=WS_EX_DLGMODALFRAME;req->is_unicode=1;
        if(wine_server_call(req))fail(430);
    } SERVER_END_REQ;
    if(native_window_get(handle,GWL_STYLE,99,0)!=WS_OVERLAPPEDWINDOW ||
       native_window_set(handle,GWL_STYLE,99,0,0)!=WS_OVERLAPPEDWINDOW ||
       native_window_get(handle,GWL_EXSTYLE,0,0)!=(WS_EX_DLGMODALFRAME|WS_EX_WINDOWEDGE))fail(431);
    UINT64 value=0xfedcba9876543210;
    if(native_window_set(handle,GWLP_USERDATA,0,value,0) || native_window_get(handle,GWLP_USERDATA,0,0)!=value ||
       native_window_set(handle,GWLP_USERDATA,0,0,0)!=value)fail(432);
    if(native_window_set(handle,3,8,0x8877665544332211,0) || native_window_get(handle,4,3,0)!=0x443322 ||
       native_window_set(handle,5,2,0xaabb,0)!=0x4433 || native_window_get(handle,3,8,0)!=0x88776655aabb2211)fail(433);
    native_window_set(handle,9,8,1,0xc0010585u);native_window_get(handle,-1,1,0xc0010585u);
    if(native_window_get(handle,16,0,0) || native_window_get(handle,3,8,0)!=0x88776655aabb2211)fail(434);
    if(native_window_set(handle,GWLP_WNDPROC,0,0,0)!=1 || native_window_get(handle,GWLP_WNDPROC,0,0))fail(435);
    native_window_set(handle,GWLP_WNDPROC,0,1,0);
    native_window_set(handle,GWL_STYLE,0,WS_OVERLAPPEDWINDOW,0);
}
static void native_place(UINT handle,UINT flags,struct rectangle rect)
{
    struct rectangle extra[]={rect,rect,{0,0,0,0}};
    SERVER_START_REQ(set_window_pos) {
        req->swp_flags=flags;req->paint_flags=SET_WINPOS_PAINT_SURFACE;req->monitor_dpi=96;
        req->handle=handle;req->previous=0;req->window=rect;req->client=rect;wine_server_add_data(req,extra,sizeof(extra));
        if(wine_server_call(req))fail(443);
        if((flags&SWP_SHOWWINDOW) && (!(reply->new_style&WS_VISIBLE) || reply->surface_win!=handle))fail(444);
        if((flags&SWP_HIDEWINDOW) && ((reply->new_style&WS_VISIBLE) || reply->surface_win))fail(445);
    } SERVER_END_REQ;
}
static void native_point_hits(UINT main,UINT child,UINT dpi,int x,int y,UINT capacity,UINT expected_count)
{
    UINT handles[2]={0};
    SERVER_START_REQ(get_window_children_from_point) {
        req->parent=main;req->x=x;req->y=y;req->dpi=dpi;wine_server_set_reply(req,handles,capacity);
        if(wine_server_call(req) || reply->count!=expected_count || wine_server_reply_size(reply)!=(capacity<expected_count*4?capacity:expected_count*4))fail(450);
        if(expected_count==2 && handles[0]!=child)fail(451);
        if(expected_count==1 && handles[0]!=main)fail(452);
        if(expected_count==2 && capacity>=8 && handles[1]!=main)fail(453);
    } SERVER_END_REQ;
}
static void native_hierarchy_checks(UINT main,UINT child,UINT atom)
{
    UINT handles[4]={0};
    SERVER_START_REQ(get_window_parents) {
        req->handle=child;wine_server_set_reply(req,handles,sizeof(handles));
        if(wine_server_call(req) || reply->count!=2 || wine_server_reply_size(reply)!=8 || handles[0]!=main || handles[1]!=root_main[0])fail(454);
    } SERVER_END_REQ;
    SERVER_START_REQ(get_window_parents) {
        req->handle=child;wine_server_set_reply(req,handles,4);
        if(wine_server_call(req) || reply->count!=2 || wine_server_reply_size(reply)!=4 || handles[0]!=main)fail(455);
    } SERVER_END_REQ;
    SERVER_START_REQ(get_window_tree) {
        req->handle=child;
        if(wine_server_call(req) || reply->parent!=main || reply->owner || reply->next_sibling || reply->prev_sibling ||
           reply->first_sibling!=child || reply->last_sibling!=child || reply->first_child || reply->last_child)fail(456);
    } SERVER_END_REQ;
    SERVER_START_REQ(get_window_list) {
        req->desktop=0;req->handle=main;req->tid=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;req->children=TRUE;wine_server_set_reply(req,handles,sizeof(handles));
        if(wine_server_call(req) || reply->count!=1 || wine_server_reply_size(reply)!=4 || handles[0]!=child)fail(457);
    } SERVER_END_REQ;
    SERVER_START_REQ(get_window_list) {
        req->desktop=0;req->handle=main;req->tid=0;req->children=TRUE;
        if(wine_server_call(req)!=STATUS_BUFFER_TOO_SMALL || reply->count!=1 || wine_server_reply_size(reply))fail(458);
    } SERVER_END_REQ;
    SERVER_START_REQ(get_class_windows) {
        req->parent=main;req->child=0;req->atom=atom;wine_server_set_reply(req,handles,sizeof(handles));
        if(wine_server_call(req) || reply->count!=1 || wine_server_reply_size(reply)!=4 || handles[0]!=child)fail(459);
    } SERVER_END_REQ;
    native_point_hits(main,child,96,90,70,8,2);native_point_hits(main,child,96,90,70,4,2);
    native_point_hits(main,child,144,135,105,8,2);
    UINT64 style=native_window_set(child,GWL_STYLE,0,WS_CHILD|WS_VISIBLE|WS_DISABLED,0);
    native_point_hits(main,child,96,90,70,8,1);native_window_set(child,GWL_STYLE,0,style,0);
}
static void native_text_set(UINT handle,const void *text,UINT bytes)
{
    SERVER_START_REQ(set_window_text) {
        req->handle=handle;if(bytes)wine_server_add_data(req,text,bytes);
        if(wine_server_call(req))fail(460);
    } SERVER_END_REQ;
}
static void native_text_get(UINT handle,const void *expected,UINT units,UINT capacity)
{
    BYTE data[1028];memset(data,0xcc,sizeof(data));
    UINT bytes=units*2;if(bytes>capacity)bytes=capacity;
    SERVER_START_REQ(get_window_text) {
        req->handle=handle;wine_server_set_reply(req,data,capacity);
        if(wine_server_call(req) || reply->length!=units || wine_server_reply_size(reply)!=bytes ||
           memcmp(data,expected,bytes) || data[bytes]!=0xcc)fail(461);
    } SERVER_END_REQ;
}
static void native_text_checks(UINT main,UINT child)
{
    WCHAR text[513];for(unsigned i=0;i<513;++i)text[i]=L'A'+i%26;
    text[1]=0;text[2]=0x03a9;text[3]=0xd83d;text[4]=0xde80;
    native_text_set(main,text,sizeof(text));
    native_text_get(main,text,513,sizeof(text));native_text_get(main,text,513,3);native_text_get(main,text,513,0);
    native_text_get(child,text,0,16);
    native_text_set(child,text,5);native_text_get(child,text,2,16);
    native_text_get(main,text,513,sizeof(text));
    native_text_set(child,NULL,0);native_text_get(child,text,0,16);
    /* Main retains the fragmented UTF16 payload until recursive destruction. */
}
static void native_parent(UINT window,UINT parent,NTSTATUS expected,UINT old)
{
    SERVER_START_REQ(set_parent) {
        req->handle=window;req->parent=parent;
        if(wine_server_call(req)!=expected)fail(462);
        if(!expected && (reply->old_parent!=old || reply->full_parent!=parent))fail(463);
    } SERVER_END_REQ;
}
static void native_parent_checks(UINT main,UINT child,UINT owned)
{
    native_parent(root_main[0],main,STATUS_INVALID_PARAMETER,0);
    native_parent(main,child,STATUS_INVALID_PARAMETER,0);
    native_parent(child,owned,0,main);
    SERVER_START_REQ(get_window_tree) {
        req->handle=child;
        if(wine_server_call(req) || reply->parent!=owned || reply->first_sibling!=child || reply->last_sibling!=child)fail(464);
    } SERVER_END_REQ;
    native_parent(child,main,0,owned);
    native_parent(owned,0,0,root_main[0]);
    native_parent(owned,root_main[0],STATUS_INVALID_PARAMETER,0);
    native_parent(child,owned,STATUS_INVALID_PARAMETER,0);
}
static void native_redraw(UINT window,UINT flags,const struct rectangle *rect,NTSTATUS expected)
{
    SERVER_START_REQ(redraw_window) {
        req->window=window;req->flags=flags;if(rect)wine_server_add_data(req,rect,sizeof(*rect));
        if(wine_server_call(req)!=expected)fail(470);
    } SERVER_END_REQ;
}
static void native_redraw_checks(const shared_object_t *queue,UINT main,UINT child)
{
    native_redraw(main,RDW_VALIDATE|RDW_NOFRAME|RDW_NOCHILDREN,NULL,0);
    native_redraw(child,RDW_VALIDATE|RDW_NOFRAME,NULL,0);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(471);
    native_redraw(main,RDW_INTERNALPAINT|RDW_NOCHILDREN,NULL,0);
    if(!(queue->shm.queue.wake_bits&QS_PAINT))fail(472);
    SERVER_START_REQ(get_queue_status) {req->clear_bits=QS_PAINT;if(wine_server_call(req))fail(473);} SERVER_END_REQ;
    if(queue->shm.queue.changed_bits&QS_PAINT)fail(474);
    struct rectangle rect={1,1,40,30};
    /* Exchange one internal-paint owner for one region owner: total count
     * stays one, but Wine must observe a fresh changed bit. */
    native_redraw(main,RDW_INVALIDATE|RDW_ERASE|RDW_NOINTERNALPAINT|RDW_NOCHILDREN,&rect,0);
    if(!(queue->shm.queue.changed_bits&QS_PAINT) || !(queue->shm.queue.wake_bits&QS_PAINT) || (queue->seq&1))fail(475);
    native_redraw(main,RDW_VALIDATE|RDW_NOFRAME|RDW_NOCHILDREN,NULL,0);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(476);
    native_redraw(main,RDW_INVALIDATE|RDW_ERASE,&rect,0);
    if(!(queue->shm.queue.wake_bits&QS_PAINT))fail(477);
    native_redraw(main,RDW_VALIDATE|RDW_NOFRAME|RDW_ALLCHILDREN,NULL,0);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(478);
    native_redraw(0xdeadbeef,RDW_INVALIDATE,NULL,0xc0010578u);
}
extern UINT __wine_aros_server_packet(void *packet);
static void native_driver_packet(UINT action,UINT window,NTSTATUS expected)
{
    UINT64 packet[32]={31,action,window};
    if(__wine_aros_server_packet(packet)!=expected || (UINT)packet[0]!=(UINT)expected)fail(479);
}
static void native_post(UINT win,UINT msg,UINT64 wp,UINT64 lp,const void *data,UINT length)
{
    SERVER_START_REQ(send_message) {
        req->id=HandleToULong(NtCurrentTeb()->ClientId.UniqueThread);req->type=MSG_POSTED;
        req->win=win;req->msg=msg;req->wparam=wp;req->lparam=lp;req->timeout=TIMEOUT_INFINITE;
        if(length)wine_server_add_data(req,data,length);if(wine_server_call(req))fail(480);
    } SERVER_END_REQ;
}
static void native_get(UINT win,UINT flags,UINT first,UINT last,void *data,UINT capacity,NTSTATUS expected,
    UINT msg,UINT64 wp,UINT total)
{
    SERVER_START_REQ(get_message) {
        req->get_win=win;req->flags=flags;req->get_first=first;req->get_last=last;req->wake_mask=QS_POSTMESSAGE;req->changed_mask=QS_POSTMESSAGE;
        if(capacity)wine_server_set_reply(req,data,capacity);
        if(wine_server_call(req)!=expected)fail(481);
        if(!expected && (reply->msg!=msg || reply->wparam!=wp || reply->type!=MSG_POSTED || reply->total!=total || wine_server_reply_size(reply)!=total))fail(482);
        if(!expected && msg==WM_APP+1 && (reply->lparam!=0x1234567887654321 || !reply->win))fail(487);
        if(expected==STATUS_BUFFER_OVERFLOW && (reply->total!=total || wine_server_reply_size(reply)))fail(483);
    } SERVER_END_REQ;
}
static void native_posted_checks(UINT main,UINT child)
{
    BYTE source[1025],copy[1025];for(UINT i=0;i<sizeof(source);++i)source[i]=(BYTE)(i*37);
    native_get(0,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,NULL,0,STATUS_PENDING,0,0,0);
    native_post(child,WM_APP+1,0xfedcba9876543210,0x1234567887654321,source,sizeof(source));
    native_get(1,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,NULL,0,STATUS_PENDING,0,0,0);
    native_get(main,PM_REMOVE|PM_QS_POSTMESSAGE,WM_APP+2,WM_APP+10,NULL,0,STATUS_PENDING,0,0,0);
    native_get(main,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,NULL,0,STATUS_BUFFER_OVERFLOW,0,0,sizeof(source));
    native_get(main,PM_QS_POSTMESSAGE,0,~0u,copy,sizeof(copy),0,WM_APP+1,0xfedcba9876543210,sizeof(source));
    if(memcmp(source,copy,sizeof(source)))fail(484);
    memset(copy,0,sizeof(copy));
    native_get(main,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,copy,sizeof(copy),0,WM_APP+1,0xfedcba9876543210,sizeof(source));
    if(memcmp(source,copy,sizeof(source)))fail(485);
    native_post(0,WM_APP+2,42,0,NULL,0);
    native_get(~0u,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,NULL,0,0,WM_APP+2,42,0);
    SERVER_START_REQ(post_quit_message) {req->exit_code=-7;if(wine_server_call(req))fail(486);} SERVER_END_REQ;
    native_post(0,WM_APP+3,43,0,NULL,0);
    native_get(0,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,NULL,0,0,WM_APP+3,43,0);
    native_get(0,PM_QS_POSTMESSAGE,WM_APP,~0u,NULL,0,0,WM_QUIT,(UINT64)-7,0);
    native_get(0,PM_REMOVE|PM_QS_POSTMESSAGE,WM_APP,~0u,NULL,0,0,WM_QUIT,(UINT64)-7,0);
    native_get(0,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,NULL,0,STATUS_PENDING,0,0,0);
    native_post(child,WM_APP+4,44,0,source,17); /* recursive destruction must purge this owner */
}
static void native_set_layered(UINT window,UINT key,UINT alpha,UINT flags,NTSTATUS expected)
{
    SERVER_START_REQ(set_window_layered_info) {
        req->handle=window;req->color_key=key;req->alpha=alpha;req->flags=flags;
        if(wine_server_call(req)!=expected)fail(490);
    } SERVER_END_REQ;
}
static void native_get_layered(UINT window,UINT key,UINT alpha,UINT flags,NTSTATUS expected)
{
    SERVER_START_REQ(get_window_layered_info) {
        req->handle=window;if(wine_server_call(req)!=expected)fail(491);
        if(!expected && (reply->color_key!=key || reply->alpha!=alpha || reply->flags!=flags))fail(492);
    } SERVER_END_REQ;
}
static void native_layered_checks(const void *view,UINT main)
{
    struct obj_locator locator={0};
    SERVER_START_REQ(get_msg_queue) {if(wine_server_call(req))fail(493);locator=reply->locator;} SERVER_END_REQ;
    const shared_object_t *queue=(const void *)((const char *)view+locator.offset);
    if(queue->id!=locator.id || (queue->shm.queue.wake_bits&QS_PAINT) || (queue->seq&1))fail(494);
    native_get_layered(main,0,0,0,0xc0010578u);
    native_set_layered(main,1,2,3,0xc0010578u);
    native_get_layered(0xdeadbeef,0,0,0,0xc0010578u);
    UINT ex=(UINT)native_window_get(main,GWL_EXSTYLE,0,0);
    native_window_set(main,GWL_EXSTYLE,0,ex|WS_EX_LAYERED,0);
    struct rectangle rect={80,60,560,380};native_place(main,SWP_SHOWWINDOW|SWP_NOZORDER,rect);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(495);
    native_set_layered(main,0x12345678,99,LWA_COLORKEY,0);
    native_get_layered(main,0x12345678,0,LWA_COLORKEY,0);
    if(!(queue->shm.queue.wake_bits&QS_PAINT) || (queue->seq&1))fail(496);
    native_redraw(main,RDW_VALIDATE|RDW_NOFRAME|RDW_ALLCHILDREN,NULL,0);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(497);
    native_set_layered(main,0xaabbccdd,77,LWA_ALPHA,0);
    native_set_layered(main,0xffffffff,99,0x40000001,0);
    native_get_layered(main,0xffffffff,77,0x40000001,0);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(498);
    native_window_set(main,GWL_EXSTYLE,0,ex,0);
    native_get_layered(main,0,0,0,0xc0010578u);
    native_window_set(main,GWL_EXSTYLE,0,ex|WS_EX_LAYERED,0);
    native_place(main,SWP_HIDEWINDOW|SWP_NOZORDER,rect);
    native_set_layered(main,7,88,LWA_COLORKEY,0);
    native_get_layered(main,7,0,LWA_COLORKEY,0);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(499);
    native_window_set(main,GWL_EXSTYLE,0,ex,0);
}
static void native_update(UINT window,UINT from,UINT flags,struct rectangle *rects,UINT capacity,
    NTSTATUS expected,UINT selected,UINT result,UINT total)
{
    SERVER_START_REQ(get_update_region) {
        req->window=window;req->from_child=from;req->flags=flags;
        if(capacity)wine_server_set_reply(req,rects,capacity);
        if(wine_server_call(req)!=expected || reply->child!=selected || reply->flags!=result || reply->total_size!=total)fail(500);
        if(wine_server_reply_size(reply)!=(expected?0:total))fail(501);
    } SERVER_END_REQ;
}
static void native_get_paint(UINT filter,UINT flags,NTSTATUS expected,UINT window)
{
    SERVER_START_REQ(get_message) {
        req->get_win=filter;req->flags=flags|PM_QS_PAINT;req->get_last=~0u;req->wake_mask=QS_PAINT;req->changed_mask=QS_PAINT;
        if(wine_server_call(req)!=expected)fail(502);
        if(!expected && (reply->win!=window || reply->msg!=WM_PAINT || reply->wparam || reply->lparam || reply->type!=MSG_POSTED || reply->total || wine_server_reply_size(reply)))fail(503);
    } SERVER_END_REQ;
}
static void native_update_checks(const void *view,UINT main,UINT child)
{
    struct obj_locator locator={0};
    SERVER_START_REQ(get_msg_queue) {if(wine_server_call(req))fail(504);locator=reply->locator;} SERVER_END_REQ;
    const shared_object_t *queue=(const void *)((const char *)view+locator.offset);
    if(queue->id!=locator.id || (queue->shm.queue.wake_bits&QS_PAINT))fail(505);
    struct rectangle rect={80,60,560,380},data[4];native_place(main,SWP_SHOWWINDOW|SWP_NOZORDER|SWP_NOREDRAW,rect);
    native_redraw(main,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_ALLCHILDREN,NULL,0);
    native_get_paint(child,PM_REMOVE,STATUS_PENDING,0);
    native_get_paint(0,PM_REMOVE,0,main);
    native_update(main,0,UPDATE_NONCLIENT|UPDATE_ERASE|UPDATE_NOREGION,NULL,0,0,main,3,0);
    native_update(child,0,UPDATE_NONCLIENT|UPDATE_ERASE,data,16,0,child,0,16);
    if(data[0].left!=88 || data[0].top!=68 || data[0].right!=288 || data[0].bottom!=168)fail(506);
    native_update(main,0,UPDATE_NONCLIENT|UPDATE_ERASE,NULL,0,STATUS_BUFFER_OVERFLOW,main,3,16);
    native_update(main,0,UPDATE_NONCLIENT|UPDATE_ERASE,data,16,0,main,3,16);
    if(memcmp(data,&rect,sizeof(rect)))fail(507);
    native_update(main,0,UPDATE_NONCLIENT|UPDATE_ERASE|UPDATE_NOREGION,NULL,0,0,main,0,0);
    native_get_paint(0,PM_NOREMOVE,0,main);
    native_update(main,0,UPDATE_PAINT|UPDATE_INTERNALPAINT,data,16,0,main,UPDATE_PAINT,16);
    native_get_paint(0,PM_REMOVE,0,child);
    native_update(child,0,UPDATE_PAINT,data,16,0,child,UPDATE_PAINT,16);
    if(queue->shm.queue.wake_bits&QS_PAINT)fail(508);
    native_redraw(main,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_NOCHILDREN,NULL,0);
    native_update(main,0,UPDATE_PAINT|UPDATE_DELAYED_ERASE,NULL,0,STATUS_BUFFER_OVERFLOW,main,UPDATE_PAINT|UPDATE_DELAYED_ERASE,16);
    native_update(main,0,UPDATE_PAINT|UPDATE_NOREGION,NULL,0,0,main,UPDATE_PAINT|UPDATE_DELAYED_ERASE,0);
    native_update(main,0,UPDATE_PAINT,data,16,0,main,UPDATE_PAINT|UPDATE_DELAYED_ERASE,16);
    native_redraw(main,RDW_INTERNALPAINT|RDW_NOCHILDREN,NULL,0);
    if(!(queue->shm.queue.wake_bits&QS_PAINT))fail(509);
    native_get_paint(0,PM_NOREMOVE,0,main);
    if(queue->shm.queue.wake_bits&QS_PAINT || (queue->seq&1))fail(510);
    native_get_paint(0,PM_REMOVE,STATUS_PENDING,0);
    UINT style=(UINT)native_window_get(main,GWL_STYLE,0,0);native_window_set(main,GWL_STYLE,0,style|WS_CLIPCHILDREN,0);
    native_redraw(main,RDW_INVALIDATE|RDW_FRAME|RDW_NOCHILDREN,NULL,0);
    native_update(main,0,UPDATE_PAINT|UPDATE_CLIPCHILDREN,data,16,STATUS_BUFFER_OVERFLOW,main,UPDATE_PAINT,64);
    native_update(main,0,UPDATE_PAINT|UPDATE_CLIPCHILDREN,data,sizeof(data),0,main,UPDATE_PAINT,64);
    UINT64 area=0;for(UINT i=0;i<4;++i)area+=(UINT64)(data[i].right-data[i].left)*(data[i].bottom-data[i].top);
    if(area!=133600 || (queue->shm.queue.wake_bits&QS_PAINT))fail(511);
    native_window_set(main,GWL_STYLE,0,style,0);native_place(main,SWP_HIDEWINDOW|SWP_NOZORDER,rect);
}
static UINT64 native_surface_packet(UINT action,UINT main,UINT64 token,UINT64 a,UINT64 b,UINT64 c,UINT64 d,const void *data,UINT size,NTSTATUS expected)
{
    UINT64 packet[32]={31,action,main,token,a,b,c,d};
    if(data){if(size>208)fail(560);memcpy((BYTE *)packet+48,data,size);}
    if(__wine_aros_server_packet(packet)!=expected || packet[0]!=(UINT)expected)fail(561);
    return packet[1];
}
static UINT64 native_surface_checks(UINT main)
{
    UINT64 token=native_surface_packet(4,main,4,3,1,2,0,NULL,0,0);
    BYTE pixels[24];for(UINT i=0;i<sizeof(pixels);++i)pixels[i]=(BYTE)(i*7);
    if(!token)fail(562);
    native_surface_packet(5,main,token,1,0,5,2,NULL,0,STATUS_INVALID_PARAMETER);
    native_surface_packet(5,main,token,1,0,4,2,NULL,0,0);
    native_surface_packet(7,main,token,0,0,0,0,NULL,0,STATUS_INVALID_PARAMETER);
    native_surface_packet(6,main,token,1,9,0,0,pixels,9,STATUS_INVALID_PARAMETER);
    native_surface_packet(6,main,token,0,9,0,0,pixels,9,0);
    native_surface_packet(6,main,token,9,15,0,0,pixels+9,15,0);
    native_surface_packet(7,main,token,0,0,0,0,NULL,0,0);
    return token;
}
#ifdef WGUI_NATIVE_EVENT_PROOF
static void native_event_checks(UINT window)
{
    HANDLE queue=NULL;
    SERVER_START_REQ(get_msg_queue_handle) {if(wine_server_call(req))fail(580);queue=wine_server_ptr_handle(reply->handle);} SERVER_END_REQ;
    ULONG start=NtGetTickCount();unsigned adown=0,aup=0,leftdown=0,leftup=0,wakes=0;
    UINT64 last=0;
    for(unsigned step=0;step<4096 && (ULONG)(NtGetTickCount()-start)<15000;++step) {
        if(step==2){UINT64 snapshot[32]={31,12,window};if(__wine_aros_server_packet(snapshot))fail(588);}
        UINT64 packet[32]={31,10};if(__wine_aros_server_packet(packet))fail(581);
        if(!packet[1]) {
            LARGE_INTEGER timeout;timeout.QuadPart=-10000000;
            NTSTATUS status=NtWaitForSingleObject(queue,FALSE,&timeout);
            if(status && status!=STATUS_TIMEOUT)fail(582);if(!status)++wakes;continue;
        }
        UINT64 serial=packet[1];UINT hwnd=(UINT)packet[2],kind=(UINT)packet[3],code=(UINT)packet[4];
        if(serial<=last || hwnd!=window || !packet[6])fail(583);last=serial;
        if(kind==5 && (code&0x7f)==0x20){if(code&0x80)++aup;else ++adown;}
        if(kind==4 && (code&0x7f)==0x68){if(code&0x80)++leftup;else ++leftdown;}
        UINT64 ack[32]={31,11,hwnd,serial};if(__wine_aros_server_packet(ack))fail(584);
        if(adown && aup && leftdown && leftup) {
            if(!wakes)fail(585);
            if(NtClose(queue))fail(586);return;
        }
    }
    fail(587);
}
#endif
static void native_placement_checks(const void *view,UINT main,UINT child,UINT atom)
{
    struct rectangle rect={80,60,560,380},inside={8,8,208,108};
    native_place(main,SWP_NOZORDER|SWP_NOREDRAW|SWP_NOACTIVATE|SWP_FRAMECHANGED,rect);
    native_place(main,SWP_SHOWWINDOW,rect);native_place(child,SWP_SHOWWINDOW,inside);
    struct obj_locator locator={0};
    SERVER_START_REQ(get_msg_queue) {if(wine_server_call(req))fail(446);locator=reply->locator;} SERVER_END_REQ;
    const shared_object_t *queue=(const void *)((const char *)view+locator.offset);
    if(queue->id!=locator.id || !(queue->shm.queue.wake_bits&QS_PAINT) || (queue->seq&1))fail(447);
    SERVER_START_REQ(get_window_rectangles) {
        req->handle=child;req->relative=COORDS_SCREEN;req->dpi=96;
        if(wine_server_call(req) || reply->window.left!=88 || reply->window.top!=68 || reply->window.right!=288 || reply->window.bottom!=168)fail(448);
    } SERVER_END_REQ;
    native_hierarchy_checks(main,child,atom);
    native_text_checks(main,child);
    native_redraw_checks(queue,main,child);
    native_driver_packet(1,0xdeadbeef,0xc0010578u);
    native_driver_packet(99,main,STATUS_NOT_SUPPORTED);
    UINT64 surface_token=native_surface_checks(main); /* pixels before native creation */
    native_driver_packet(3,main,0); /* pre-create placement */
    native_driver_packet(1,main,0);
    native_driver_packet(1,main,STATUS_INVALID_PARAMETER);
    native_surface_packet(8,main,surface_token,0,0,0,0,NULL,0,0);
    native_surface_packet(7,main,surface_token,0,0,0,0,NULL,0,STATUS_INVALID_HANDLE);
    surface_token=native_surface_checks(main);
    native_surface_packet(5,main,surface_token,0,0,4,3,NULL,0,0); /* retirement cancels pending upload */
    native_driver_packet(1,child,0);
    native_driver_packet(3,main,0);
#ifdef WGUI_NATIVE_EVENT_PROOF
    native_event_checks(main);
#endif
    native_place(main,SWP_HIDEWINDOW|SWP_NOZORDER,rect);
    native_driver_packet(3,main,0);
    native_driver_packet(2,child,0);
    native_driver_packet(2,main,0);
    native_driver_packet(2,main,0); /* idempotent retired presentation */
    native_surface_packet(8,main,surface_token,0,0,0,0,NULL,0,0);
    if(queue->shm.queue.wake_bits&QS_PAINT || (queue->seq&1))fail(449);
}
static void native_caret_query(UINT handle,int x,int y,int right,int bottom,int hide,int state)
{
    SERVER_START_REQ(set_caret_info) {
        req->flags=0;req->handle=handle;
        if(wine_server_call(req) || reply->full_handle!=handle || reply->old_rect.left!=x || reply->old_rect.top!=y ||
           reply->old_rect.right!=right || reply->old_rect.bottom!=bottom || reply->old_hide!=hide || reply->old_state!=state)fail(550);
    } SERVER_END_REQ;
}
static void native_caret_checks(const void *view,UINT main)
{
    native_caret_query(0,0,0,0,0,1,0);
    SERVER_START_REQ(set_caret_info) {req->flags=6;req->handle=main;req->hide=1;req->state=0;
        if(wine_server_call(req)!=STATUS_ACCESS_DENIED)fail(551);} SERVER_END_REQ;
    SERVER_START_REQ(set_caret_window) {req->handle=main;req->width=2;req->height=12;
        if(wine_server_call(req) || reply->previous || reply->old_hide!=1)fail(552);} SERVER_END_REQ;
    native_caret_query(main,0,0,2,12,1,0);
    SERVER_START_REQ(set_caret_info) {req->flags=7;req->handle=main;req->x=17;req->y=-4;req->hide=-5;req->state=1;
        if(wine_server_call(req) || reply->old_rect.left || reply->old_hide!=1 || reply->old_state)fail(553);} SERVER_END_REQ;
    native_caret_query(main,17,-4,19,8,0,1);
    struct obj_locator locator={0};
    SERVER_START_REQ(get_thread_input) {req->tid=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;
        if(wine_server_call(req))fail(554);locator=reply->locator;} SERVER_END_REQ;
    const shared_object_t *input=(const void *)((const char *)view+locator.offset);
    if(!locator.id || input->id!=locator.id || (input->seq&1) || input->shm.input.caret!=main ||
       input->shm.input.caret_rect.left!=17 || input->shm.input.caret_rect.bottom!=8)fail(555);
    SERVER_START_REQ(set_caret_info) {req->flags=SET_CARET_STATE;req->handle=main;req->state=CARET_STATE_TOGGLE;
        if(wine_server_call(req) || reply->old_state!=1)fail(556);} SERVER_END_REQ;
    native_caret_query(main,17,-4,19,8,0,0);
    SERVER_START_REQ(set_caret_window) {req->handle=main;req->width=3;req->height=9;
        if(wine_server_call(req) || reply->previous!=main || reply->old_hide)fail(557);} SERVER_END_REQ;
    native_caret_query(main,17,-4,20,5,1,0);
}
static void native_input_change(BOOL active,UINT window,NTSTATUS expected,UINT previous)
{
    if(active) {
        SERVER_START_REQ(set_active_window) {req->handle=window;
            if(wine_server_call(req)!=expected || reply->previous!=previous)fail(570);} SERVER_END_REQ;
    } else {
        SERVER_START_REQ(set_focus_window) {req->handle=window;
            if(wine_server_call(req)!=expected || reply->previous!=previous)fail(571);} SERVER_END_REQ;
    }
}
static void native_input_state(const void *view,UINT active,UINT focus)
{
    struct obj_locator locator={0};
    SERVER_START_REQ(get_thread_input) {req->tid=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;
        if(wine_server_call(req))fail(572);locator=reply->locator;} SERVER_END_REQ;
    const shared_object_t *input=(const void *)((const char *)view+locator.offset);
    if(!locator.id || input->id!=locator.id || (input->seq&1) || input->shm.input.active!=active ||
       input->shm.input.focus!=focus || input->shm.input.foreground)fail(573);
}
static void native_focus_checks(const void *view,UINT main,UINT child,UINT popup)
{
    native_input_state(view,0,0);
    native_input_change(FALSE,main&0xffff,0,0);native_input_state(view,0,main);
    native_input_change(FALSE,child,0,main);native_input_state(view,0,child);
    native_input_change(TRUE,popup,0,0);native_input_state(view,popup,child);
    SERVER_START_REQ(get_window_info) {req->handle=main;req->offset=GWL_STYLE;req->size=4;
        if(wine_server_call(req) || reply->last_active!=popup)fail(574);} SERVER_END_REQ;
    native_input_change(FALSE,0xdead,STATUS_INVALID_HANDLE,0);
    native_input_change(TRUE,0xdead,STATUS_INVALID_HANDLE,0);native_input_state(view,popup,child);
    native_input_change(TRUE,0,0,popup);native_input_state(view,0,child);
    native_input_change(TRUE,main,0,0);native_input_state(view,main,child);
    SERVER_START_REQ(get_window_info) {req->handle=main;req->offset=GWL_STYLE;req->size=4;
        if(wine_server_call(req) || reply->last_active!=main)fail(575);} SERVER_END_REQ;
    native_input_change(FALSE,main,0,child);native_input_state(view,main,main);
}
static struct obj_locator qualified_foreground_input;
static void native_window_checks(const void *view)
{
    WCHAR name[32]=L"v1!Native-0000000000000000";UINT atom=0;
    struct obj_locator cls=create(name,0x2233440000,&atom,0);
    UINT main=native_window_create(root_main[0],0,name,WS_OVERLAPPEDWINDOW);
    native_window_metadata(main);native_custom_region(main,FALSE);native_custom_region(main,TRUE);native_visible_region(main,16,0);native_visible_region(main,0,STATUS_BUFFER_OVERFLOW);
    for(unsigned relative=0;relative<4;++relative) {
        native_window_rectangles(main,relative,96,0);native_window_rectangles(main,relative,144,0);
    }
    native_window_rectangles(main,3,0,0);native_window_rectangles(main,4,96,STATUS_INVALID_PARAMETER);
    native_window_rectangles(0,3,96,0xc0010578u);
    UINT child=native_window_create(main,0,name,WS_CHILD);
    UINT owned=native_window_create(root_main[0],main,name,WS_POPUP);
    const struct user_entry *entry=(const struct user_entry *)view+(((main&0xffff)-FIRST_USER_HANDLE)/2);
    const shared_object_t *shared=(const void *)((const char *)view+entry->offset);
    if(entry->tid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread || entry->pid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueProcess ||
       entry->uniq!=(1|((UINT64)(main>>16)<<16)) || shared->id!=entry->id ||
       shared->shm.window.class.id!=cls.id || shared->shm.window.class.offset!=cls.offset ||
       shared->shm.window.dpi_context!=0x6010 || (shared->seq&1))fail(426);
    native_placement_checks(view,main,child,atom);
    native_layered_checks(view,main);
    native_update_checks(view,main,child);
    native_focus_checks(view,main,child,owned);
    native_parent_checks(main,child,owned);
    native_posted_checks(main,child);
    native_caret_checks(view,main);
    destroy(name,0x2233440000,0xc0010000u|1412);
    native_window_destroy(main,0);
    native_caret_query(0,0,0,0,0,1,0);
    native_input_state(view,0,0);
    native_get(0,PM_REMOVE|PM_QS_POSTMESSAGE,0,~0u,NULL,0,STATUS_PENDING,0,0,0);
    if(entry->uniq&0xffff)fail(427);
    native_window_rectangles(main,3,96,0xc0010578u);
    native_window_destroy(child,0xc0010578u);native_window_destroy(main,0xc0010578u);
    /* Real wire calls qualify desktop foreground independently of focus. */
    struct obj_locator input_locator={0},foreground_locator={0};
    SERVER_START_REQ(get_thread_input) {req->tid=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;
        if(wine_server_call(req))fail(590);input_locator=reply->locator;} SERVER_END_REQ;
    SERVER_START_REQ(get_thread_input) {req->tid=0;
        if(wine_server_call(req) || reply->locator.id)fail(591);} SERVER_END_REQ;
    SERVER_START_REQ(set_foreground_window) {req->handle=root_main[0];req->internal=1;
        if(wine_server_call(req)!=0xc0010578u)fail(592);} SERVER_END_REQ;
    SERVER_START_REQ(set_foreground_window) {req->handle=owned&0xffff;req->internal=1;
        if(wine_server_call(req) || reply->previous || reply->send_msg_old || reply->send_msg_new)fail(593);} SERVER_END_REQ;
    SERVER_START_REQ(get_thread_input) {req->tid=0;
        if(wine_server_call(req))fail(594);foreground_locator=reply->locator;} SERVER_END_REQ;
    if(foreground_locator.id!=input_locator.id || foreground_locator.offset!=input_locator.offset)fail(595);
    const shared_object_t *foreground=(const void *)((const char *)view+input_locator.offset);
    if(foreground->id!=input_locator.id || (foreground->seq&1) || !foreground->shm.input.foreground)fail(596);
    native_input_change(TRUE,owned,0,0);
    SERVER_START_REQ(set_foreground_window) {req->handle=owned;req->internal=0;
        if(wine_server_call(req) || reply->previous!=owned || reply->send_msg_old || reply->send_msg_new)fail(597);} SERVER_END_REQ;
    native_window_destroy(owned,0);
    if(!foreground->shm.input.foreground || foreground->shm.input.active)fail(598);
    qualified_foreground_input=input_locator;
    destroy(name,0x2233440000,0);
}
static UINT client_alloc(USHORT type,NTSTATUS expected)
{
    UINT handle=0;
    SERVER_START_REQ(alloc_user_handle) {
        req->type=type;NTSTATUS status=wine_server_call(req);
        if(status!=expected)fail(417);handle=reply->handle;
    } SERVER_END_REQ;
    return handle;
}
static void client_free(USHORT type,UINT handle,NTSTATUS expected)
{
    SERVER_START_REQ(free_user_handle) {
        req->type=type;req->handle=handle;
        if(wine_server_call(req)!=expected)fail(418);
    } SERVER_END_REQ;
}
static void cursor_call(UINT flags,UINT handle,int delta,NTSTATUS expected,UINT previous,int count)
{
    SERVER_START_REQ(set_cursor) {
        req->flags=flags;req->handle=handle;req->show_count=delta;
        if(wine_server_call(req)!=expected)fail(465);
        if(!expected && (reply->prev_handle!=previous || reply->prev_count!=count || reply->prev_x || reply->prev_y ||
           reply->new_x || reply->new_y || reply->last_change || reply->new_clip.left || reply->new_clip.top || reply->new_clip.right || reply->new_clip.bottom))fail(466);
    } SERVER_END_REQ;
}
static void cursor_checks(const void *view,UINT icon,UINT menu)
{
    cursor_call(0,0,0,0,0,0);
    cursor_call(SET_CURSOR_HANDLE|SET_CURSOR_COUNT,icon,-1,0,0,0);
    cursor_call(0,0,0,0,icon,-1);
    cursor_call(SET_CURSOR_HANDLE,menu,0,0xc001057au,0,0);
    cursor_call(SET_CURSOR_HANDLE,0xdead,0,0xc001057au,0,0);
    cursor_call(SET_CURSOR_COUNT,0,2,0,icon,-1);
    struct obj_locator locator={0};
    SERVER_START_REQ(get_thread_input) {
        req->tid=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;
        if(wine_server_call(req))fail(467);locator=reply->locator;
    } SERVER_END_REQ;
    const shared_object_t *input=(const void *)((const char *)view+locator.offset);
    if(!locator.id || input->id!=locator.id || input->shm.input.cursor!=icon || input->shm.input.cursor_count!=1 || (input->seq&1))fail(468);
    cursor_call(SET_CURSOR_HANDLE|SET_CURSOR_COUNT,0,-1,0,icon,1);
    cursor_call(0,0,0,0,0,0);
}
static void user_identity_check(UINT alias,UINT canonical,UINT type,NTSTATUS expected)
{
    SERVER_START_REQ(get_user_handle_info) {
        req->handle=alias;req->type=type;
        if(wine_server_call(req)!=expected)fail(720);
        if(!expected && (reply->handle!=canonical || reply->type!=type ||
            reply->pid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueProcess ||
            reply->tid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread))fail(721);
        if(expected && (reply->handle || reply->pid || reply->tid || reply->type))fail(722);
    } SERVER_END_REQ;
}
static void client_user_checks(const void *view)
{
    const USHORT types[]={NTUSER_OBJ_MENU,NTUSER_OBJ_ICON,NTUSER_OBJ_WINPOS,NTUSER_OBJ_ACCEL,NTUSER_OBJ_IMC};
    UINT handles[5];
    for(unsigned i=0;i<5;++i) {
        handles[i]=client_alloc(types[i],0);
        UINT index=((handles[i]&0xffff)-FIRST_USER_HANDLE)/2;
        const struct user_entry *entry=(const struct user_entry *)view+index;
        if(!handles[i] || entry->offset || entry->id || entry->pid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueProcess ||
           entry->tid!=(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread ||
           entry->uniq!=(types[i]|((UINT64)(handles[i]>>16)<<16)))fail(419);
        for(unsigned j=0;j<i;++j)if(handles[i]==handles[j])fail(420);
        user_identity_check(handles[i],handles[i],types[i],0);
        user_identity_check((handles[i]&0xffff)|1,handles[i],types[i],0);
        user_identity_check(handles[i]|0xffff0000,handles[i],types[i],0);
        user_identity_check(handles[i],0,NTUSER_OBJ_WINDOW,STATUS_INVALID_HANDLE);
    }
    cursor_checks(view,handles[1],handles[0]);
    client_free(NTUSER_OBJ_MENU,handles[1],STATUS_INVALID_HANDLE);
    client_free(NTUSER_OBJ_ICON,handles[1]|1,0);
    user_identity_check(handles[1],0,NTUSER_OBJ_ICON,STATUS_INVALID_HANDLE);
    client_free(NTUSER_OBJ_ICON,handles[1],STATUS_INVALID_HANDLE);
    UINT next=client_alloc(NTUSER_OBJ_ICON,0);
    if(next==handles[1])fail(421);
    user_identity_check(handles[1],0,NTUSER_OBJ_ICON,STATUS_INVALID_HANDLE);
    user_identity_check(next,next,NTUSER_OBJ_ICON,0);
    client_free(NTUSER_OBJ_ICON,handles[1],STATUS_INVALID_HANDLE);
    client_free(NTUSER_OBJ_ICON,next,0);
    for(unsigned i=0;i<5;++i)if(i!=1)client_free(types[i],handles[i],0);
    if(client_alloc(NTUSER_OBJ_WINDOW,STATUS_INVALID_PARAMETER) ||
       client_alloc(NTUSER_OBJ_HOOK,STATUS_INVALID_PARAMETER))fail(422);
    /* Deliberately leave one client identity for native stopped-process rundown. */
    if(!client_alloc(NTUSER_OBJ_ICON,0))fail(423);
}
static void monitor_checks(const void *view)
{
    struct monitor_info info={{0,0,1024,768},{0,0,1024,768},MONITOR_FLAG_PRIMARY,96};
    const shared_object_t *first=(const void *)((const char *)view+desktop_default_locator.offset);
    const shared_object_t *second=(const void *)((const char *)view+desktop_main_locator.offset);
    if(publish_monitor(FALSE,&info)!=2 || first->shm.desktop.monitor_serial!=2 || second->shm.desktop.monitor_serial!=2 || (first->seq&1) || (second->seq&1))fail(412);
    if(publish_monitor(FALSE,&info)!=2 || publish_monitor(TRUE,&info)!=3)fail(413);
    info.dpi=144;if(publish_monitor(FALSE,&info)!=4 || first->shm.desktop.monitor_serial!=4 || second->shm.desktop.monitor_serial!=4)fail(414);
    WCHAR name[]=L"AfterMonitorChange";HANDLE late=desktop_create(name,sizeof(name)-2);struct obj_locator locator=desktop_set(late);
    const shared_object_t *shared=(const void *)((const char *)view+locator.offset);
    if(shared->id!=locator.id || shared->shm.desktop.monitor_serial!=4 || (shared->seq&1))fail(415);
    desktop_set(desktop_main_handle);if(NtClose(late))fail(416);
}
static void desktop_checks(void)
{
    HANDLE station=0;
    SERVER_START_REQ(get_process_winstation) {if(wine_server_call(req))fail(252);station=wine_server_ptr_handle(reply->handle);} SERVER_END_REQ;
    SERVER_START_REQ(set_user_object_info) {
        req->handle=wine_server_obj_handle(station);req->flags=SET_USER_OBJECT_SET_FLAGS;req->obj_flags=WSF_VISIBLE;
        if(wine_server_call(req))fail(253);
    } SERVER_END_REQ;
    SERVER_START_REQ(get_thread_desktop) {req->tid=fixture_main_tid;if(wine_server_call(req) || reply->handle || reply->locator.id)fail(254);} SERVER_END_REQ;
    WCHAR initial[]=L"Default",second[]=L"Bureau\u00c9",folded[]=L"bureau\u00e9",temporary[]=L"Temporary";
    desktop_default_handle=desktop_create(initial,sizeof(initial)-2);desktop_default_locator=desktop_set(desktop_default_handle);
    WCHAR section_text[]=L"\\KernelObjects\\__wine_session";UNICODE_STRING path={sizeof(section_text)-2,sizeof(section_text),section_text};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&path,0,0,0};HANDLE section;void *view=NULL;SIZE_T size=0;
    if(NtOpenSection(&section,SECTION_MAP_READ,&attr) || NtMapViewOfSection(section,(HANDLE)-1,&view,0,0,NULL,&size,ViewUnmap,0,PAGE_READONLY) || NtClose(section))fail(255);
    const shared_object_t *shared=(const shared_object_t *)((const char *)view+desktop_default_locator.offset);
    if(shared->id!=desktop_default_locator.id || (shared->seq&1) || shared->shm.desktop.flags || shared->shm.desktop.monitor_serial!=1 || shared->shm.desktop.keystate_serial!=1)fail(256);
    for(unsigned i=0;i<256;++i)if(shared->shm.desktop.keystate[i])fail(257);
    desktop_main_handle=desktop_create(second,sizeof(second)-2);desktop_main_locator=desktop_set(desktop_main_handle);
    SERVER_START_REQ(close_desktop) {req->handle=wine_server_obj_handle(desktop_default_handle);if(wine_server_call(req)!=STATUS_DEVICE_BUSY)fail(258);} SERVER_END_REQ;
    if(NtClose(desktop_default_handle)!=STATUS_HANDLE_NOT_CLOSABLE || NtClose(desktop_main_handle)!=STATUS_HANDLE_NOT_CLOSABLE)fail(259);
    HANDLE temp=desktop_create(temporary,sizeof(temporary)-2);struct obj_locator old=desktop_set(temp);desktop_set(desktop_main_handle);
    const shared_object_t *stale=(const shared_object_t *)((const char *)view+old.offset);UINT64 seq=stale->seq;
    if(NtClose(temp) || stale->id || stale->seq<=seq || (stale->seq&1))fail(260);
    temp=desktop_create(temporary,sizeof(temporary)-2);struct obj_locator reused=desktop_set(temp);
    if(reused.offset!=old.offset || reused.id==old.id || stale->id!=reused.id)fail(261);desktop_set(desktop_main_handle);
    SERVER_START_REQ(close_desktop) {req->handle=wine_server_obj_handle(temp);if(wine_server_call(req))fail(262);} SERVER_END_REQ;
    HANDLE alias=0;
    SERVER_START_REQ(open_desktop) {
        req->winsta=wine_server_obj_handle(station);req->flags=0;req->access=MAXIMUM_ALLOWED;req->attributes=OBJ_CASE_INSENSITIVE;
        wine_server_add_data(req,folded,sizeof(folded)-2);if(wine_server_call(req))fail(263);alias=wine_server_ptr_handle(reply->handle);
    } SERVER_END_REQ;
    if(!alias || alias==desktop_main_handle)fail(264);
    SERVER_START_REQ(set_user_object_info) {
        req->handle=wine_server_obj_handle(alias);req->flags=SET_USER_OBJECT_SET_FLAGS;req->obj_flags=1;
        if(wine_server_call(req) || !reply->is_desktop || reply->old_obj_flags)fail(265);
    } SERVER_END_REQ;
    shared=(const shared_object_t *)((const char *)view+desktop_main_locator.offset);
    if(shared->id!=desktop_main_locator.id || shared->shm.desktop.flags!=1 || (shared->seq&1))fail(266);
    WCHAR full[64],expected[]=L"WineFixtureOther\\Bureau\u00c9";
    SERVER_START_REQ(set_user_object_info) {
        req->handle=wine_server_obj_handle(alias);req->flags=SET_USER_OBJECT_GET_FULL_NAME;req->obj_flags=0;wine_server_set_reply(req,full,sizeof(full));
        if(wine_server_call(req) || !reply->is_desktop || reply->old_obj_flags!=1 || wine_server_reply_size(reply)!=sizeof(expected)-2 || memcmp(full,expected,sizeof(expected)-2))fail(267);
    } SERVER_END_REQ;
    if(NtClose(alias))fail(268);
    SERVER_START_REQ(set_input_desktop) {req->handle=wine_server_obj_handle(desktop_main_handle);if(wine_server_call(req))fail(269);} SERVER_END_REQ;
    SERVER_START_REQ(open_input_desktop) {req->flags=0;req->access=MAXIMUM_ALLOWED;req->attributes=0;if(wine_server_call(req))fail(270);alias=wine_server_ptr_handle(reply->handle);} SERVER_END_REQ;
    if(!alias || NtClose(alias))fail(271);
    desktop_root_checks(view,size);monitor_checks(view);client_user_checks(view);native_window_checks(view);
    if(NtUnmapViewOfSection((HANDLE)-1,view))fail(271);
    desktop_thread_checks();
}
static void registry_value_checks(void)
{
    HANDLE root,key,readonly;ULONG disposition,required=0;
    WCHAR path_text[]=L"WguiValues",value_text[131];
    UNICODE_STRING path={sizeof(path_text)-2,sizeof(path_text),path_text},name={260,262,value_text};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&path,0,0,0};
    unsigned char bytes[1025],result[1038];
    for(unsigned i=0;i<130;++i)value_text[i]=(WCHAR)('a'+i%26);value_text[130]=0;
    for(unsigned i=0;i<sizeof(bytes);++i)bytes[i]=(unsigned char)(i*37);
    if(RtlOpenCurrentUser(MAXIMUM_ALLOWED,&root))fail(216);attr.RootDirectory=root;
    if(NtCreateKey(&key,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition))fail(217);
    if(NtSetValueKey(key,&name,0,REG_BINARY,bytes,sizeof(bytes)))fail(218);
    if(NtQueryValueKey(key,&name,KeyValuePartialInformation,result,1037,&required) || required!=1037 ||
       *(ULONG *)(result+4)!=REG_BINARY || *(ULONG *)(result+8)!=sizeof(bytes))fail(219);
    for(unsigned i=0;i<sizeof(bytes);++i)if(result[12+i]!=bytes[i])fail(220);
    for(unsigned size=0;size<=14;++size) {
        memset(result,0xa5,sizeof(result));
        if(NtQueryValueKey(key,&name,KeyValuePartialInformation,result,size,&required)!=(size<12?STATUS_BUFFER_TOO_SMALL:STATUS_BUFFER_OVERFLOW) ||
           required!=1037 || result[size]!=0xa5)fail(221);
        const unsigned char header[12]={0,0,0,0,REG_BINARY,0,0,0,1,4,0,0};
        for(unsigned i=0;i<size;++i)if(result[i]!=(i<12?header[i]:bytes[i-12]))fail(232);
    }
    memset(result,0xa5,sizeof(result));
    if(NtQueryValueKey(key,&name,KeyValuePartialInformation,result,234,&required)!=STATUS_BUFFER_OVERFLOW || result[234]!=0xa5)fail(222);
    for(unsigned i=0;i<222;++i)if(result[12+i]!=bytes[i])fail(223);
    if(NtSetValueKey(key,&name,0,REG_SZ,bytes,3))fail(224);
    value_text[0]='A';
    if(NtQueryValueKey(key,&name,KeyValuePartialInformation,result,sizeof(result),NULL)!=STATUS_ACCESS_VIOLATION)fail(233);
    if(NtQueryValueKey(key,&name,KeyValuePartialInformation,result,sizeof(result),&required) || *(ULONG *)(result+4)!=REG_SZ ||
       *(ULONG *)(result+8)!=3 || result[12]!=bytes[0] || result[13]!=bytes[1] || result[14]!=bytes[2])fail(225);
    if(NtOpenKeyEx(&readonly,KEY_READ,&attr,0))fail(226);
    if(NtSetValueKey(readonly,&name,0,REG_BINARY,bytes,4)!=STATUS_ACCESS_DENIED || NtClose(readonly))fail(227);
    if(NtSetValueKey(key,&name,0,REG_BINARY,NULL,1)!=STATUS_ACCESS_VIOLATION)fail(228);
    static unsigned char large[65534],large_result[65546];
    for(unsigned i=0;i<sizeof(large);++i)large[i]=(unsigned char)(i*17+(i>>8));
    if(NtSetValueKey(key,&name,0,REG_BINARY,large,sizeof(large)) ||
       NtQueryValueKey(key,&name,KeyValuePartialInformation,large_result,sizeof(large_result),&required) ||
       required!=sizeof(large_result) || *(ULONG *)(large_result+8)!=sizeof(large))fail(230);
    for(unsigned i=0;i<sizeof(large);++i)if(large_result[12+i]!=large[i])fail(231);
    name.Length=name.MaximumLength=0;name.Buffer=NULL;
    if(NtSetValueKey(key,&name,0,REG_SZ,NULL,0) || NtQueryValueKey(key,&name,KeyValuePartialInformation,result,sizeof(result),&required) ||
       required!=12 || *(ULONG *)(result+8) || NtClose(key) || NtClose(root))fail(229);
}
static void registry_delete_checks(void)
{
    HANDLE root,key,readonly;ULONG disposition,required;LARGE_INTEGER before,after;
    WCHAR parent_text[]=L"WguiDelete",long_name[131];unsigned char bytes[513],result[600];
    UNICODE_STRING name={sizeof(parent_text)-2,sizeof(parent_text),parent_text},value={260,262,long_name};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&name,0,0,0};
    for(unsigned i=0;i<130;++i)long_name[i]='a'+i%26;long_name[130]=0;
    for(unsigned i=0;i<sizeof(bytes);++i)bytes[i]=(unsigned char)(i*19);
    if(RtlOpenCurrentUser(MAXIMUM_ALLOWED,&root))fail(403);attr.RootDirectory=root;
    if(NtCreateKey(&key,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || NtOpenKeyEx(&readonly,KEY_READ,&attr,0) ||
       NtSetValueKey(key,&value,0,REG_BINARY,bytes,sizeof(bytes)))fail(404);
    if(NtDeleteValueKey(readonly,&value)!=STATUS_ACCESS_DENIED || NtDeleteValueKey(NULL,&value)!=STATUS_INVALID_HANDLE)fail(405);
    if(NtQueryValueKey(key,&value,KeyValuePartialInformation,result,sizeof(result),&required) || required!=525 || memcmp(result+12,bytes,513))fail(406);
    long_name[0]='A';
    if(NtQuerySystemTime(&before) || NtDeleteValueKey(key,&value) || NtQuerySystemTime(&after))fail(407);
    if(NtQueryValueKey(key,&value,KeyValuePartialInformation,result,sizeof(result),&required)!=STATUS_OBJECT_NAME_NOT_FOUND ||
       NtDeleteValueKey(key,&value)!=STATUS_OBJECT_NAME_NOT_FOUND || NtQueryKey(key,KeyFullInformation,result,sizeof(result),&required))fail(408);
    KEY_FULL_INFORMATION *full=(void *)result;
    if(full->Values || full->LastWriteTime.QuadPart<before.QuadPart || full->LastWriteTime.QuadPart>after.QuadPart)fail(409);
    value.Buffer=NULL;value.Length=value.MaximumLength=0;
    if(NtSetValueKey(key,&value,0,REG_BINARY,bytes,1) || NtDeleteValueKey(key,&value) ||
       NtDeleteValueKey(key,&value)!=STATUS_OBJECT_NAME_NOT_FOUND || NtClose(readonly) || NtClose(key) || NtClose(root))fail(410);
}
static void registry_link_checks(void)
{
    HANDLE root,parent,one,two,link,old,opened,child;ULONG disposition,required;
    WCHAR parent_text[]=L"WguiLinks",one_text[]=L"One",two_text[]=L"Two",alias_text[]=L"Alias",child_text[]=L"Child",path_text[]=L"Alias\\Child";
    WCHAR value_text[]=L"ID",symbol_text[]=L"SymbolicLinkValue";
    UNICODE_STRING name={sizeof(parent_text)-2,sizeof(parent_text),parent_text};
    UNICODE_STRING value={sizeof(value_text)-2,sizeof(value_text),value_text},symbol={sizeof(symbol_text)-2,sizeof(symbol_text),symbol_text};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&name,0,0,0};unsigned char target1[512],target2[512],self[512],result[32];
    if(RtlOpenCurrentUser(MAXIMUM_ALLOWED,&root))fail(382);attr.RootDirectory=root;
    if(NtCreateKey(&parent,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition))fail(383);attr.RootDirectory=parent;
    name.Buffer=one_text;name.Length=sizeof(one_text)-2;name.MaximumLength=sizeof(one_text);
    if(NtCreateKey(&one,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || NtQueryKey(one,KeyNameInformation,target1,sizeof(target1),&required))fail(384);
    name.Buffer=two_text;name.Length=sizeof(two_text)-2;name.MaximumLength=sizeof(two_text);
    if(NtCreateKey(&two,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || NtQueryKey(two,KeyNameInformation,target2,sizeof(target2),&required))fail(385);
    ULONG marker=123;if(NtSetValueKey(one,&value,0,REG_DWORD,&marker,4))fail(386);
    marker=456;if(NtSetValueKey(two,&value,0,REG_DWORD,&marker,4))fail(387);
    name.Buffer=alias_text;name.Length=sizeof(alias_text)-2;name.MaximumLength=sizeof(alias_text);
    if(NtCreateKey(&link,MAXIMUM_ALLOWED,&attr,0,NULL,REG_OPTION_VOLATILE|REG_OPTION_CREATE_LINK,&disposition) || disposition!=REG_CREATED_NEW_KEY ||
       NtQueryKey(link,KeyNameInformation,self,sizeof(self),&required))fail(388);
    opened=(HANDLE)0xdead;
    if(NtOpenKey(&opened,KEY_READ,&attr)!=STATUS_OBJECT_NAME_NOT_FOUND || opened)fail(389);
    KEY_NAME_INFORMATION *first=(void *)target1,*second=(void *)target2,*self_name=(void *)self;
    if(NtSetValueKey(link,&symbol,0,REG_LINK,first->Name,first->NameLength) || NtOpenKey(&old,KEY_READ,&attr) ||
       NtQueryValueKey(old,&value,KeyValuePartialInformation,result,sizeof(result),&required) || *(ULONG *)(result+12)!=123)fail(390);
    if(NtSetValueKey(link,&symbol,0,REG_SZ,second->Name,second->NameLength)!=STATUS_ACCESS_DENIED ||
       NtSetValueKey(link,&value,0,REG_LINK,second->Name,second->NameLength)!=STATUS_ACCESS_DENIED)fail(391);
    if(NtOpenKeyEx(&opened,KEY_READ,&attr,REG_OPTION_OPEN_LINK) || NtQueryValueKey(opened,&value,KeyValuePartialInformation,result,sizeof(result),&required) ||
       *(ULONG *)(result+12)!=123 || NtClose(opened))fail(392);
    attr.Attributes=OBJ_OPENLINK;
    if(NtOpenKeyEx(&opened,MAXIMUM_ALLOWED,&attr,0) || NtSetValueKey(opened,&symbol,0,REG_LINK,second->Name,second->NameLength) || NtClose(opened))fail(393);
    attr.Attributes=0;
    if(NtOpenKey(&opened,KEY_READ,&attr) || NtQueryValueKey(opened,&value,KeyValuePartialInformation,result,sizeof(result),&required) ||
       *(ULONG *)(result+12)!=456 || NtClose(opened) || NtQueryValueKey(old,&value,KeyValuePartialInformation,result,sizeof(result),&required) ||
       *(ULONG *)(result+12)!=123)fail(394);
    opened=(HANDLE)0xdead;
    if(NtCreateKey(&opened,KEY_READ,&attr,0,NULL,REG_OPTION_CREATE_LINK,NULL)!=STATUS_OBJECT_NAME_COLLISION || opened)fail(395);
    attr.RootDirectory=two;name.Buffer=child_text;name.Length=sizeof(child_text)-2;name.MaximumLength=sizeof(child_text);
    if(NtCreateKey(&child,MAXIMUM_ALLOWED,&attr,0,NULL,0,NULL) || NtClose(child))fail(396);
    attr.RootDirectory=parent;attr.Attributes=OBJ_OPENLINK;name.Buffer=path_text;name.Length=sizeof(path_text)-2;name.MaximumLength=sizeof(path_text);
    if(NtOpenKey(&opened,KEY_READ,&attr) || NtClose(opened))fail(397);
    name.Buffer=alias_text;name.Length=sizeof(alias_text)-2;name.MaximumLength=sizeof(alias_text);attr.Attributes=0;
    if(NtSetValueKey(link,&symbol,0,REG_LINK,self_name->Name,self_name->NameLength))fail(398);
    opened=(HANDLE)0xdead;
    if(NtOpenKey(&opened,KEY_READ,&attr)!=STATUS_INVALID_PARAMETER || opened ||
       NtSetValueKey(link,&symbol,0,REG_LINK,second->Name,second->NameLength))fail(399);
    if(NtDeleteValueKey(link,&symbol))fail(401);opened=(HANDLE)0xdead;
    if(NtOpenKey(&opened,KEY_READ,&attr)!=STATUS_OBJECT_NAME_NOT_FOUND || opened ||
       NtQueryValueKey(old,&value,KeyValuePartialInformation,result,sizeof(result),&required) || *(ULONG *)(result+12)!=123)fail(402);
    if(NtClose(old) || NtClose(link) || NtClose(one) || NtClose(two) || NtClose(parent) || NtClose(root))fail(400);
}
static void registry_enumeration_checks(void)
{
    HANDLE root,key,denied;ULONG disposition,required;WCHAR parent[]=L"WguiEnumeration",alpha[]=L"Alpha",zulu[]=L"Zulu";
    UNICODE_STRING name={sizeof(parent)-2,sizeof(parent),parent};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&name,0,0,0};
    unsigned char bytes[513],buffer[1024];
    for(unsigned i=0;i<sizeof(bytes);++i)bytes[i]=(unsigned char)(i*37);
    if(RtlOpenCurrentUser(MAXIMUM_ALLOWED,&root))fail(356);attr.RootDirectory=root;
    if(NtCreateKey(&key,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || NtOpenKeyEx(&denied,KEY_ENUMERATE_SUB_KEYS,&attr,0))fail(357);
    name.Buffer=zulu;name.Length=sizeof(zulu)-2;name.MaximumLength=sizeof(zulu);
    if(NtSetValueKey(key,&name,0,REG_SZ,bytes,3))fail(358);
    name.Buffer=alpha;name.Length=sizeof(alpha)-2;name.MaximumLength=sizeof(alpha);
    if(NtSetValueKey(key,&name,0,REG_BINARY,bytes,sizeof(bytes)))fail(359);
    name.Buffer=NULL;name.Length=name.MaximumLength=0;
    if(NtSetValueKey(key,&name,0,REG_BINARY,bytes,1))fail(360);
    if(NtEnumerateValueKey(key,0,KeyValueBasicInformation,buffer,sizeof(buffer),&required) || required!=12 || ((KEY_VALUE_BASIC_INFORMATION *)buffer)->NameLength)fail(361);
    memset(buffer,0xa5,sizeof(buffer));
    if(NtEnumerateValueKey(key,1,KeyValueFullInformation,buffer,sizeof(buffer),&required) || required!=543 || buffer[543]!=0xa5)fail(362);
    KEY_VALUE_FULL_INFORMATION *full=(void *)buffer;
    if(full->Type!=REG_BINARY || full->DataOffset!=30 || full->DataLength!=513 || full->NameLength!=10 || memcmp(full->Name,alpha,10) || memcmp(buffer+30,bytes,513))fail(363);
    memset(buffer,0xa5,sizeof(buffer));
    if(NtEnumerateValueKey(key,1,KeyValueFullInformation,buffer,249,&required)!=STATUS_BUFFER_OVERFLOW || required!=543 ||
       full->DataLength!=219 || full->NameLength!=10 || full->DataOffset!=30 || memcmp(buffer+30,bytes,219) || buffer[249]!=0xa5)fail(364);
    if(NtEnumerateValueKey(key,1,KeyValueFullInformation,buffer,23,&required)!=STATUS_BUFFER_OVERFLOW || full->NameLength!=3 || full->DataLength || full->DataOffset!=23)fail(365);
    for(unsigned size=0;size<12;++size) {
        memset(buffer,0xa5,sizeof(buffer));
        if(NtEnumerateValueKey(key,1,KeyValuePartialInformation,buffer,size,&required)!=STATUS_BUFFER_OVERFLOW || required!=525 || buffer[size]!=0xa5)fail(366);
    }
    if(NtEnumerateValueKey(key,1,KeyValuePartialInformation,buffer,sizeof(buffer),&required) || required!=525 ||
       ((KEY_VALUE_PARTIAL_INFORMATION *)buffer)->DataLength!=513 || memcmp(buffer+12,bytes,513))fail(367);
    required=0xa5a5a5a5;memset(buffer,0xa5,sizeof(buffer));
    if(NtEnumerateValueKey(NULL,0,KeyValueFullInformation,buffer,sizeof(buffer),&required)!=STATUS_INVALID_HANDLE || required!=0xa5a5a5a5 || buffer[0]!=0xa5)fail(368);
    if(NtEnumerateValueKey(NULL,~0u,KeyValueFullInformation,buffer,sizeof(buffer),&required)!=STATUS_INVALID_HANDLE ||
       NtEnumerateValueKey(key,3,KeyValueFullInformation,buffer,sizeof(buffer),&required)!=STATUS_NO_MORE_ENTRIES ||
       NtEnumerateValueKey(denied,0,KeyValueFullInformation,buffer,sizeof(buffer),&required)!=STATUS_ACCESS_DENIED || required!=0xa5a5a5a5)fail(369);
    if(NtClose(denied) || NtClose(key) || NtClose(root))fail(370);
}
static void registry_metadata_checks(void)
{
    HANDLE root,key,child,read;ULONG disposition,required;LARGE_INTEGER before,after;
    WCHAR parent[]=L"WguiMetadata",alpha[]=L"Alpha",zulu[]=L"Zulu",longname[181];
    UNICODE_STRING name={sizeof(parent)-2,sizeof(parent),parent};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&name,0,0,0};
    unsigned char buffer[1024];
    if(NtQuerySystemTime(&before) || RtlOpenCurrentUser(MAXIMUM_ALLOWED,&root))fail(337);
    attr.RootDirectory=root;
    if(NtCreateKey(&key,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition))fail(338);
    attr.RootDirectory=key;name.Buffer=zulu;name.Length=sizeof(zulu)-2;name.MaximumLength=sizeof(zulu);
    if(NtCreateKey(&child,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || NtClose(child))fail(339);
    name.Buffer=alpha;name.Length=sizeof(alpha)-2;name.MaximumLength=sizeof(alpha);
    if(NtCreateKey(&child,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || NtClose(child))fail(340);
    for(unsigned i=0;i<180;++i)longname[i]='Q';longname[180]=0;
    name.Buffer=longname;name.Length=360;name.MaximumLength=362;
    if(NtCreateKey(&child,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || NtClose(child))fail(341);
    if(NtQuerySystemTime(&after) || NtQueryKey(key,KeyFullInformation,buffer,sizeof(buffer),&required) || required!=44)fail(342);
    KEY_FULL_INFORMATION *full=(void *)buffer;
    if(full->SubKeys!=3 || full->MaxNameLen!=360 || full->Values || full->LastWriteTime.QuadPart<before.QuadPart || full->LastWriteTime.QuadPart>after.QuadPart)fail(343);
    if(NtQueryKey(key,KeyCachedInformation,buffer,sizeof(buffer),&required) || required!=sizeof(KEY_CACHED_INFORMATION) ||
       ((KEY_CACHED_INFORMATION *)buffer)->SubKeys!=3 || ((KEY_CACHED_INFORMATION *)buffer)->NameLength!=24)fail(344);
    if(NtEnumerateKey(key,0,KeyNodeInformation,buffer,sizeof(buffer),&required) || required!=34)fail(345);
    KEY_NODE_INFORMATION *node=(void *)buffer;
    if(node->NameLength!=10 || node->ClassLength || node->ClassOffset!=~0u || memcmp(node->Name,alpha,10))fail(346);
    memset(buffer,0xa5,sizeof(buffer));
    if(NtEnumerateKey(key,1,KeyNodeInformation,buffer,sizeof(buffer),&required) || required!=384 ||
       node->NameLength!=360 || memcmp(node->Name,longname,360) || buffer[384]!=0xa5)fail(347);
    memset(buffer,0xa5,sizeof(buffer));
    if(NtEnumerateKey(key,1,KeyNodeInformation,buffer,249,&required)!=STATUS_BUFFER_OVERFLOW || required!=384 ||
       node->NameLength!=225 || memcmp(node->Name,longname,225) || buffer[249]!=0xa5)fail(348);
    if(NtEnumerateKey(key,0,KeyBasicInformation,buffer,7,&required)!=STATUS_BUFFER_TOO_SMALL || required!=26)fail(349);
    required=0xa5a5a5a5;memset(buffer,0xa5,sizeof(buffer));
    if(NtEnumerateKey(NULL,0,KeyNodeInformation,buffer,sizeof(buffer),&required)!=STATUS_INVALID_HANDLE || required!=0xa5a5a5a5 || buffer[0]!=0xa5)fail(350);
    if(NtEnumerateKey(NULL,~0u,KeyNodeInformation,buffer,sizeof(buffer),&required)!=STATUS_NO_MORE_ENTRIES || required!=0xa5a5a5a5)fail(351);
    if(NtEnumerateKey(key,3,KeyNodeInformation,buffer,sizeof(buffer),&required)!=STATUS_NO_MORE_ENTRIES || required!=0xa5a5a5a5)fail(352);
    name.Buffer=parent;name.Length=sizeof(parent)-2;name.MaximumLength=sizeof(parent);attr.RootDirectory=root;
    if(NtOpenKeyEx(&read,KEY_QUERY_VALUE,&attr,0))fail(353);
    if(NtEnumerateKey(read,0,KeyBasicInformation,buffer,sizeof(buffer),&required)!=STATUS_ACCESS_DENIED || required!=0xa5a5a5a5)fail(354);
    if(NtQueryKey(read,KeyFullInformation,buffer,sizeof(buffer),&required) || NtClose(read) || NtClose(key) || NtClose(root))fail(355);
}
static void registry_create_checks(void)
{
    HANDLE root,parent,child;ULONG disposition=0;
    if(RtlOpenCurrentUser(MAXIMUM_ALLOWED,&root))fail(208);
    WCHAR nested[]=L"WguiMutable\\Child";
    UNICODE_STRING name={sizeof(nested)-2,sizeof(nested),nested};
    OBJECT_ATTRIBUTES attr={sizeof(attr),root,&name,0,0,0};
    child=(HANDLE)0xdead;
    if(NtCreateKey(&child,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition)!=STATUS_OBJECT_NAME_NOT_FOUND || child)fail(209);
    WCHAR parent_text[]=L"WguiMutable";
    name.Buffer=parent_text;name.Length=sizeof(parent_text)-2;name.MaximumLength=sizeof(parent_text);
    if(NtCreateKey(&parent,MAXIMUM_ALLOWED,&attr,0,NULL,0,&disposition) || disposition!=REG_CREATED_NEW_KEY)fail(210);
    WCHAR child_text[]=L"Child";
    name.Buffer=child_text;name.Length=sizeof(child_text)-2;name.MaximumLength=sizeof(child_text);attr.RootDirectory=parent;
    if(NtCreateKey(&child,MAXIMUM_ALLOWED,&attr,0,NULL,REG_OPTION_VOLATILE,&disposition) || disposition!=REG_CREATED_NEW_KEY)fail(211);
    HANDLE leaf=(HANDLE)0xdead;attr.RootDirectory=child;
    if(NtCreateKey(&leaf,KEY_READ,&attr,0,NULL,0,&disposition)!=STATUS_CHILD_MUST_BE_VOLATILE || leaf)fail(214);
    if(NtCreateKey(&leaf,KEY_READ,&attr,0,NULL,REG_OPTION_VOLATILE,&disposition) || disposition!=REG_CREATED_NEW_KEY || NtClose(leaf) || NtClose(child))fail(215);
    attr.RootDirectory=parent;
    if(NtCreateKey(&child,KEY_READ,&attr,0,NULL,0,&disposition) || disposition!=REG_OPENED_EXISTING_KEY || NtClose(child) || NtClose(parent))fail(212);
    attr.RootDirectory=root;name.Buffer=nested;name.Length=sizeof(nested)-2;name.MaximumLength=sizeof(nested);
    if(NtOpenKeyEx(&child,KEY_READ,&attr,0) || NtClose(child) || NtClose(root))fail(213);
}
static void registry_open_ex_checks(void)
{
    WCHAR text[]=L"\\Registry\\Machine\\System\\CurrentControlSet\\Control\\Session Manager";
    UNICODE_STRING path={sizeof(text)-2,sizeof(text),text};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&path,0,0,0};
    HANDLE key=(HANDLE)0xdead;ULONG result=0;unsigned char value[16];
    WCHAR value_text[]=L"SafeDllSearchMode";
    UNICODE_STRING name={sizeof(value_text)-2,sizeof(value_text),value_text};
    if(NtOpenKeyEx(&key,MAXIMUM_ALLOWED,&attr,0) || !key)fail(202);
    if(NtQueryValueKey(key,&name,KeyValuePartialInformation,value,sizeof(value),&result) || result!=16 ||
       *(ULONG *)(value+4)!=REG_DWORD || *(ULONG *)(value+8)!=4 || *(ULONG *)(value+12)!=1 || NtClose(key))fail(203);
    key=(HANDLE)0xdead;
    if(NtOpenKeyEx(&key,MAXIMUM_ALLOWED|KEY_SET_VALUE,&attr,0)!=STATUS_ACCESS_DENIED || key)fail(204);
    key=(HANDLE)0xdead;
    if(NtOpenKeyEx(&key,KEY_READ,&attr,REG_OPTION_BACKUP_RESTORE)!=STATUS_NOT_SUPPORTED || key)fail(205);
    WCHAR missing[]=L"Missing-Wine-GUI-Key";
    UNICODE_STRING missing_name={sizeof(missing)-2,sizeof(missing),missing};
    if(NtOpenKeyEx(&key,KEY_READ,&attr,0))fail(206);
    attr.RootDirectory=key;attr.ObjectName=&missing_name;HANDLE absent=(HANDLE)0xdead;
    if(NtOpenKeyEx(&absent,KEY_READ,&attr,0)!=STATUS_OBJECT_NAME_NOT_FOUND || absent || NtClose(key))fail(207);
}
static void system_basic_checks(void)
{
    SYSTEM_BASIC_INFORMATION info={0};ULONG required=0;
    for(ULONG size=0;size<=65;++size) {
        if(size==64)continue;
        if(NtQuerySystemInformation(SystemBasicInformation,&info,size,&required)!=STATUS_INFO_LENGTH_MISMATCH || required!=64 || info.PageSize)fail(197);
    }
    if(NtQuerySystemInformation(SystemBasicInformation,&info,sizeof(info),&required) || required!=64)fail(198);
    if(info.unknown || info.KeMaximumIncrement || info.PageSize!=4096 || info.AllocationGranularity!=65536 ||
       (ULONG_PTR)info.LowestUserAddress!=0x10000 || (ULONG_PTR)info.HighestUserAddress!=0x4ffffffffULL ||
       info.MmLowestPhysicalPage!=1 || info.MmHighestPhysicalPage<=1 ||
       info.MmNumberOfPhysicalPages!=info.MmHighestPhysicalPage-1)fail(199);
    unsigned count=0;for(ULONG_PTR mask=info.ActiveProcessorsAffinityMask;mask;mask>>=1)count+=(unsigned)(mask&1);
    if(!count || count!=info.NumberOfProcessors || count!=NtCurrentTeb()->Peb->NumberOfProcessors)fail(200);
    if(NtQuerySystemInformation(SystemBasicInformation,NULL,64,&required)!=STATUS_ACCESS_VIOLATION)fail(201);
    unsigned char random1[256],random2[256];unsigned length=count*sizeof(SYSTEM_INTERRUPT_INFORMATION);
    if(length>sizeof(random1)-2)fail(371);
    for(unsigned capacity=0;capacity<length;++capacity) {
        memset(random1,0xa5,sizeof(random1));required=0;
        if(NtQuerySystemInformation(SystemInterruptInformation,random1,capacity,&required)!=STATUS_INFO_LENGTH_MISMATCH ||
           required!=length || random1[0]!=0xa5)fail(372);
    }
    memset(random1,0xa5,sizeof(random1));memset(random2,0xa5,sizeof(random2));
    if(NtQuerySystemInformation(SystemInterruptInformation,random1+1,sizeof(random1)-1,&required) || required!=length ||
       random1[0]!=0xa5 || random1[length+1]!=0xa5)fail(373);
    if(NtQuerySystemInformation(SystemInterruptInformation,random2,length,NULL) || !memcmp(random1+1,random2,length) || random2[length]!=0xa5)fail(374);
    required=0xa5a5a5a5;
    if(NtQuerySystemInformation(SystemInterruptInformation,NULL,length,&required)!=STATUS_ACCESS_VIOLATION || required!=0xa5a5a5a5)fail(375);

}
static LUID allocated_luids[3][16];
static void luid_checks(unsigned slot)
{
    if(!slot) {
        unsigned char bytes[10];memset(bytes,0xa5,sizeof(bytes));
        if(NtAllocateLocallyUniqueId((LUID *)(bytes+1)) || bytes[0]!=0xa5 || bytes[9]!=0xa5)fail(380);
        LUID copy;memcpy(&copy,bytes+1,sizeof(copy));if(copy.HighPart<1)fail(381);
    }

    for(unsigned i=0;i<16;++i) {
        if(NtAllocateLocallyUniqueId(&allocated_luids[slot][i]) || allocated_luids[slot][i].HighPart<1)fail(376);
        if(i && ((ULONGLONG)allocated_luids[slot][i].HighPart<<32|allocated_luids[slot][i].LowPart)<=
                ((ULONGLONG)allocated_luids[slot][i-1].HighPart<<32|allocated_luids[slot][i-1].LowPart))fail(377);
    }
    if(NtAllocateLocallyUniqueId(NULL)!=STATUS_ACCESS_VIOLATION)fail(378);
}
static HANDLE shared_mutant,mutant_owned,mutant_attempt,mutant_pause;
static unsigned mutant_launch_count;
struct mutant_launch {LPTHREAD_START_ROUTINE start;void *arg;};
static struct mutant_launch mutant_launches[2];
static void mutant_worker_finish(ULONG_PTR role)
{
    LARGE_INTEGER timeout;timeout.QuadPart=-100000000;
    if(!role) {
        if(NtWaitForSingleObject(shared_mutant,FALSE,&timeout) || !SetEvent(mutant_owned) ||
           NtWaitForSingleObject(mutant_attempt,FALSE,&timeout))fail(322);
        timeout.QuadPart=-1000000;
        if(NtWaitForSingleObject(mutant_pause,FALSE,&timeout)!=STATUS_TIMEOUT)fail(323);
        /* Actual thread retirement must abandon this owned mutant. */
    } else {
        if(NtWaitForSingleObject(mutant_owned,FALSE,&timeout))fail(324);
        LONG previous=99;
        if(NtReleaseMutant(shared_mutant,&previous)!=STATUS_MUTANT_NOT_OWNED || previous!=0 || !SetEvent(mutant_attempt))fail(325);
        if(NtWaitForSingleObject(shared_mutant,FALSE,&timeout)!=STATUS_ABANDONED_WAIT_0)fail(326);
        MUTANT_BASIC_INFORMATION info;ULONG size=0;
        if(NtQueryMutant(shared_mutant,MutantBasicInformation,&info,sizeof(info),&size) || size!=sizeof(info) ||
           info.CurrentCount || !info.OwnedByCaller || info.AbandonedState || NtReleaseMutant(shared_mutant,NULL))fail(327);
    }
}
static DWORD WINAPI mutant_worker_entry(void *arg)
{
    struct mutant_launch *launch=arg;DWORD result=launch->start(launch->arg);
    if(!result) {luid_checks((unsigned)(ULONG_PTR)launch->arg+1);mutant_worker_finish((ULONG_PTR)launch->arg);}return result;
}
static HANDLE WINAPI mutant_create_thread(LPSECURITY_ATTRIBUTES attr,SIZE_T stack,LPTHREAD_START_ROUTINE start,LPVOID arg,DWORD flags,LPDWORD tid)
{
    unsigned i=mutant_launch_count++;if(i>=2)fail(328);
    mutant_launches[i].start=start;mutant_launches[i].arg=arg;
    return CreateThread(attr,stack,mutant_worker_entry,&mutant_launches[i],flags,tid);
}
static void mutant_init(void)
{
    WCHAR text[]=L"\\Sessions\\0\\BaseNamedObjects\\WineFixtureÉ",alias[]=L"\\Sessions\\0\\BaseNamedObjects\\winefixtureé";
    UNICODE_STRING name={sizeof(text)-2,sizeof(text),text};OBJECT_ATTRIBUTES attr={sizeof(attr),0,&name,OBJ_CASE_INSENSITIVE|OBJ_OPENIF,0,0};
    HANDLE first=0,second=0,third=0;MUTANT_BASIC_INFORMATION info;ULONG size=0;LONG previous=99;LARGE_INTEGER poll;poll.QuadPart=0;
    if(NtCreateMutant(&first,MUTANT_ALL_ACCESS,&attr,TRUE) || !first || NtWaitForSingleObject(first,FALSE,&poll) ||
       NtQueryMutant(first,MutantBasicInformation,&info,sizeof(info),&size) || info.CurrentCount!=-1 || !info.OwnedByCaller || size!=sizeof(info))fail(329);
    if(NtReleaseMutant(first,&previous) || previous!=-1 || NtReleaseMutant(first,&previous) || previous)fail(330);
    name.Buffer=alias;
    if(NtCreateMutant(&second,MUTANT_ALL_ACCESS,&attr,TRUE)!=STATUS_OBJECT_NAME_EXISTS || !second || second==first ||
       NtQueryMutant(second,MutantBasicInformation,&info,sizeof(info),NULL) || info.CurrentCount!=1 || info.OwnedByCaller)fail(331);
    attr.Attributes=OBJ_CASE_INSENSITIVE;
    if(NtOpenMutant(&third,SYNCHRONIZE|MUTANT_QUERY_STATE,&attr) || !third || NtWaitForSingleObject(third,FALSE,&poll) || NtReleaseMutant(third,NULL))fail(332);
    size=0xdeadbeef;
    if(NtQueryMutant(first,MutantBasicInformation,&info,7,&size)!=STATUS_INFO_LENGTH_MISMATCH || size!=0xdeadbeef ||
       NtClose(first) || NtClose(second) || NtClose(third))fail(333);
    if(NtCreateMutant(&shared_mutant,MUTANT_ALL_ACCESS,NULL,FALSE))fail(334);
    mutant_owned=CreateEventW(NULL,TRUE,FALSE,NULL);mutant_attempt=CreateEventW(NULL,TRUE,FALSE,NULL);mutant_pause=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!mutant_owned || !mutant_attempt || !mutant_pause)fail(335);
}
static void atom_query_checks(void)
{
    WCHAR profile_path[]=L"\\Registry\\Machine\\System\\CurrentControlSet\\WineGuiProfile";
    UNICODE_STRING path={sizeof(profile_path)-2,sizeof(profile_path),profile_path};
    OBJECT_ATTRIBUTES attr={sizeof(attr),0,&path,0,0,0};HANDLE key;ULONG disposition;
    if(NtCreateKey(&key,KEY_READ|KEY_WRITE,&attr,0,NULL,0,&disposition) || NtClose(key))fail(321);
    WCHAR name[256];for(unsigned i=0;i<255;++i)name[i]=(WCHAR)(L'A'+i%26);name[255]=0;
    UINT64 tid=(UINT64)NtCurrentTeb()->ClientId.UniqueThread;
    for(unsigned i=0;i<8;++i)name[247+i]=L"0123456789abcdef"[(tid>>(4*(7-i)))&15];
    atom_t atom=0;
    SERVER_START_REQ(add_atom) {wine_server_add_data(req,name,510);if(wine_server_call(req))fail(310);atom=reply->atom;} SERVER_END_REQ;
    BYTE storage[522];memset(storage,0xaa,sizeof(storage));ATOM_BASIC_INFORMATION *info=(void *)storage;ULONG length=0;
    if(NtQueryInformationAtom(atom,AtomBasicInformation,info,520,&length) || length!=518 || info->ReferenceCount!=1 || info->Pinned ||
       info->NameLength!=510 || memcmp(info->Name,name,510) || info->Name[255] || storage[518]!=0xaa || storage[519]!=0xaa)fail(311);
    memset(storage,0xaa,sizeof(storage));length=0;
    if(NtQueryInformationAtom(atom,AtomBasicInformation,info,8,&length)!=STATUS_BUFFER_TOO_SMALL || length!=518 ||
       info->NameLength!=510 || storage[6]!=0xaa || storage[7]!=0xaa)fail(312);
    length=0xdeadbeef;
    if(NtQueryInformationAtom(atom,AtomBasicInformation,info,7,&length)!=STATUS_INVALID_PARAMETER || length!=0xdeadbeef)fail(313);
    memset(storage,0xaa,sizeof(storage));length=0;
    if(NtQueryInformationAtom(0,AtomBasicInformation,info,520,&length)!=STATUS_INVALID_PARAMETER || length!=520 || storage[0]!=0xaa)fail(314);
    length=0xdeadbeef;
    if(NtQueryInformationAtom(atom,(ATOM_INFORMATION_CLASS)1,info,520,&length)!=STATUS_INVALID_INFO_CLASS || length!=0xdeadbeef)fail(315);
    if(NtQueryInformationAtom(42,AtomBasicInformation,info,520,&length) || length!=520 || info->ReferenceCount!=1 || !info->Pinned ||
       info->NameLength!=6 || info->Name[0]!=L'#' || info->Name[1]!=L'4' || info->Name[2]!=L'2' || info->Name[3])fail(316);
    if(NtQueryInformationAtom(atom,AtomBasicInformation,info,12,&length) || length!=12 || info->NameLength!=4 || memcmp(info->Name,name,4) || info->Name[2])fail(317);
    if(NtQueryInformationAtom(atom,AtomBasicInformation,info,520,NULL) || info->NameLength!=510 || memcmp(info->Name,name,510))fail(318);
    SERVER_START_REQ(delete_atom) {req->atom=atom;if(wine_server_call(req))fail(319);} SERVER_END_REQ;
    if(NtQueryInformationAtom(atom,AtomBasicInformation,info,520,&length)!=STATUS_INVALID_HANDLE || length!=8)fail(320);
}
static void queue_checks(void *view,SIZE_T size)
{
    struct obj_locator locator={0},input={0};DWORD tid=(DWORD)(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;
    SERVER_START_REQ(get_msg_queue) {if(wine_server_call(req))fail(286);locator=reply->locator;} SERVER_END_REQ;
    const shared_object_t *queue=object(view,size,locator);
    if(queue->id!=locator.id || (queue->seq&1) || queue->shm.queue.access_time<=0 || queue->shm.queue.wake_bits || queue->shm.queue.changed_bits)fail(287);
    for(unsigned i=0;i<NB_HOOKS;++i)if(queue->shm.queue.hooks_count[i])fail(288);
    SERVER_START_REQ(get_msg_queue) {if(wine_server_call(req) || reply->locator.id!=locator.id || reply->locator.offset!=locator.offset)fail(289);} SERVER_END_REQ;
    SERVER_START_REQ(get_thread_input) {req->tid=tid;if(wine_server_call(req))fail(290);input=reply->locator;} SERVER_END_REQ;
    const shared_object_t *state=object(view,size,input);
    if(state->id!=input.id || (state->seq&1) || state->shm.input.keystate_serial!=1 || state->shm.input.foreground!=(input.id==qualified_foreground_input.id) ||
       state->shm.input.active || state->shm.input.focus || state->shm.input.capture || state->shm.input.cursor_count)fail(291);
    for(unsigned i=0;i<256;++i)if(state->shm.input.keystate[i])fail(292);
    HANDLE handle=0;
    SERVER_START_REQ(get_msg_queue_handle) {if(wine_server_call(req) || reply->idle_event)fail(293);handle=wine_server_ptr_handle(reply->handle);} SERVER_END_REQ;
    LARGE_INTEGER timeout;timeout.QuadPart=0;
    if(!handle || NtWaitForSingleObject(handle,FALSE,&timeout)!=STATUS_TIMEOUT || NtSetEvent(handle,NULL)!=STATUS_INVALID_HANDLE)fail(294);
    SERVER_START_REQ(set_queue_mask) {req->wake_mask=QS_POSTMESSAGE;req->changed_mask=QS_POSTMESSAGE;req->poll_events=0;
        if(wine_server_call(req) || reply->wake_bits || reply->changed_bits)fail(295);} SERVER_END_REQ;
    if(queue->shm.queue.wake_mask!=QS_POSTMESSAGE || queue->shm.queue.changed_mask!=QS_POSTMESSAGE)fail(296);
    SERVER_START_REQ(get_queue_status) {req->clear_bits=~0u;if(wine_server_call(req) || reply->wake_bits || reply->changed_bits)fail(297);} SERVER_END_REQ;
    SERVER_START_REQ(set_queue_mask) {req->wake_mask=0;req->changed_mask=0;req->poll_events=0;if(wine_server_call(req))fail(298);} SERVER_END_REQ;
    if(NtClose(handle))fail(299);
}
static void class_checks(void)
{
    desktop_thread_checks();
    registry_open_ex_checks();
    system_basic_checks();
    utf8_checks();
    WCHAR section_name[]=L"\\KernelObjects\\__wine_session";
    UNICODE_STRING path={sizeof(section_name)-2,sizeof(section_name),section_name};
    OBJECT_ATTRIBUTES attr;InitializeObjectAttributes(&attr,&path,0,NULL,NULL);
    HANDLE section;void *one=NULL,*two=NULL;SIZE_T first=0,second=0;
    if(NtOpenSection(&section,SECTION_MAP_READ,&attr))fail(146);
    if(NtMapViewOfSection(section,(HANDLE)-1,&one,0,0,NULL,&first,ViewUnmap,0,PAGE_READONLY) ||
       NtMapViewOfSection(section,(HANDLE)-1,&two,0,0,NULL,&second,ViewUnmap,0,PAGE_READONLY) ||
       one==two || first!=second || NtClose(section))fail(147);
    atom_query_checks();
    queue_checks(one,first);
    WCHAR name[32]=L"v1!Editor-0000000000000000";
    UINT64 thread=(UINT64)NtCurrentTeb()->ClientId.UniqueThread;
    for(unsigned i=0;i<16;++i)name[10+i]=(WCHAR)(L"0123456789abcdef"[(thread>>(4*(15-i)))&15]);
    UINT atom=0,bad=0;UINT64 instance=0x12340000+(thread<<16);
    struct obj_locator locator=create(name,instance,&atom,0);
    if(!atom)fail(148);
    const shared_object_t *a=object(one,first,locator),*b=object(two,second,locator);
    check(a,locator.id,atom,instance,name);check(b,locator.id,atom,instance,name);
    UINT64 seq=__atomic_load_n((const volatile UINT64 *)&a->seq,__ATOMIC_ACQUIRE);
    create(name,instance+1,&bad,0xc0010000u|1410);
    destroy(name,instance+2,0);
    invalidated(a,locator.id);invalidated(b,locator.id);
    if(__atomic_load_n((const volatile UINT64 *)&a->seq,__ATOMIC_ACQUIRE)<=seq)fail(149);
    destroy(name,instance,0xc0010000u|1411);
    struct obj_locator reused=create(name,instance,&atom,0);
    if(reused.id<=locator.id)fail(150);
    check(object(one,first,reused),reused.id,atom,instance,name);
    check(object(two,second,reused),reused.id,atom,instance,name);
    /* A reused slot must change its identity; an old locator cannot validate. */
    if(reused.offset==locator.offset && a->id==locator.id)fail(151);
    destroy(name,instance,0);
    invalidated(object(one,first,reused),reused.id);invalidated(object(two,second,reused),reused.id);
    if(NtUnmapViewOfSection((HANDLE)-1,one) || NtUnmapViewOfSection((HANDLE)-1,two))fail(152);
}
static DWORD WINAPI class_wait(HANDLE event,DWORD timeout)
{class_checks();
#ifdef WGUI_TLS_PROOF
 tls_worker_checks();
#endif
 reader_checks();return WaitForSingleObject(event,timeout);}
static void keyboard_state_checks(void)
{
    BYTE keys[300]={0};keys[65]=0xc1;keys[255]=0x81;
    SERVER_START_REQ(set_key_state) {req->async=0;wine_server_add_data(req,keys,sizeof(keys));
        if(wine_server_call(req))fail(600);} SERVER_END_REQ;
    SERVER_START_REQ(get_key_state) {req->async=0;req->key=65+256;
        if(wine_server_call(req) || reply->state!=0xc1)fail(601);} SERVER_END_REQ;
    SERVER_START_REQ(get_key_state) {req->async=1;req->key=65;
        if(wine_server_call(req) || reply->state)fail(602);} SERVER_END_REQ;
    SERVER_START_REQ(set_key_state) {req->async=1;wine_server_add_data(req,keys,sizeof(keys));
        if(wine_server_call(req))fail(603);} SERVER_END_REQ;
    SERVER_START_REQ(get_key_state) {req->async=1;req->key=65;
        if(wine_server_call(req) || reply->state!=0xc1)fail(604);} SERVER_END_REQ;
    SERVER_START_REQ(get_key_state) {req->async=1;req->key=65;
        if(wine_server_call(req) || reply->state!=0x81)fail(605);} SERVER_END_REQ;
    SERVER_START_REQ(get_key_state) {req->async=0;req->key=65;
        if(wine_server_call(req) || reply->state!=0x81)fail(606);} SERVER_END_REQ;
#ifdef WGUI_DLL_PROOF
    HMODULE module=LoadLibraryW(L"win32u.dll");
    BOOL (WINAPI *set_state)(BYTE *)=(void *)GetProcAddress(module,"NtUserSetKeyboardState");
    if(!module || !set_state)fail(607);
    keys[65]=0x33;if(!set_state(keys))fail(608);
    SERVER_START_REQ(get_key_state) {req->async=0;req->key=65;
        if(wine_server_call(req) || reply->state!=0x33)fail(609);} SERVER_END_REQ;
    if(!FreeLibrary(module))fail(610);
#endif
    memset(keys,0,sizeof(keys));
    SERVER_START_REQ(set_key_state) {req->async=1;wine_server_add_data(req,keys,256);
        if(wine_server_call(req))fail(611);} SERVER_END_REQ;
    SERVER_START_REQ(get_key_state) {req->async=0;req->key=255;
        if(wine_server_call(req) || reply->state)fail(612);} SERVER_END_REQ;
}
static void hardware_keyboard_checks(void)
{
    WCHAR name[32]=L"v1!HWKeys-0000000000000000";UINT atom=0;
    create(name,0x2233440000,&atom,0);
    UINT win=native_window_create(root_main[0],0,name,WS_OVERLAPPEDWINDOW);
    native_input_change(FALSE,win,0,0);native_input_change(TRUE,win,0,0);
    SERVER_START_REQ(set_foreground_window) {req->handle=win;req->internal=1;
        if(wine_server_call(req))fail(620);} SERVER_END_REQ;
    HANDLE queue;
    SERVER_START_REQ(get_msg_queue_handle) {if(wine_server_call(req))fail(621);queue=wine_server_ptr_handle(reply->handle);} SERVER_END_REQ;
    SERVER_START_REQ(set_queue_mask) {req->wake_mask=QS_KEY;req->changed_mask=QS_KEY;req->poll_events=0;
        if(wine_server_call(req))fail(622);} SERVER_END_REQ;
    for(unsigned up=0;up<2;++up) {
        SERVER_START_REQ(send_hardware_message) {
            req->win=0;req->flags=0;req->input.kbd.type=INPUT_KEYBOARD;req->input.kbd.vkey='A';req->input.kbd.scan=0x1e;
            req->input.kbd.flags=up?KEYEVENTF_KEYUP:0;req->input.kbd.time=1234;req->input.kbd.info=0x123456789abcdef0ULL;
            if(wine_server_call(req) || reply->wait)fail(623);
        } SERVER_END_REQ;
        LARGE_INTEGER timeout;timeout.QuadPart=0;
        if(NtWaitForSingleObject(queue,FALSE,&timeout))fail(624);
        struct hardware_msg_data data;UINT id=0;
        for(unsigned peek=0;peek<2;++peek) {
            SERVER_START_REQ(get_message) {
                req->flags=PM_REMOVE|PM_QS_INPUT;req->get_win=0;req->get_first=WM_KEYFIRST;req->get_last=WM_KEYLAST;
                req->hw_id=0;req->wake_mask=QS_KEY;req->changed_mask=QS_KEY;req->internal=0;wine_server_set_reply(req,&data,sizeof(data));
                if(wine_server_call(req) || reply->type!=MSG_HARDWARE || reply->win!=win || reply->msg!=(up?WM_KEYUP:WM_KEYDOWN) ||
                   reply->wparam!='A' || reply->lparam!=(up?0xc01e0001u:0x001e0001u) || reply->time!=1234 ||
                   reply->total!=sizeof(data) || wine_server_reply_size(reply)!=sizeof(data))fail(625);
            } SERVER_END_REQ;
            if(data.info!=0x123456789abcdef0ULL || data.size || !data.hw_id || data.source.device!=IMDT_KEYBOARD ||
               data.source.origin!=IMO_HARDWARE || data.flags!=(up?LLKHF_UP:0))fail(626);
            if(peek && data.hw_id!=id)fail(627);id=data.hw_id;
        }
        SERVER_START_REQ(get_key_state) {req->async=0;req->key='A';
            if(wine_server_call(req) || !!(reply->state&0x80)!=!!up)fail(628);} SERVER_END_REQ;
        SERVER_START_REQ(accept_hardware_message) {req->hw_id=id;if(wine_server_call(req))fail(629);} SERVER_END_REQ;
        SERVER_START_REQ(get_key_state) {req->async=0;req->key='A';
            if(wine_server_call(req) || !!(reply->state&0x80)==!!up)fail(630);} SERVER_END_REQ;
    }
    SERVER_START_REQ(get_message) {
        req->flags=PM_REMOVE|PM_QS_INPUT;req->get_win=0;req->get_first=WM_KEYFIRST;req->get_last=WM_KEYLAST;
        req->hw_id=0;req->wake_mask=0;req->changed_mask=0;req->internal=0;
        if(wine_server_call(req)!=STATUS_PENDING)fail(631);
    } SERVER_END_REQ;
    if(NtClose(queue))fail(632);native_window_destroy(win,0);destroy(name,0x2233440000,0);
}
static void WINAPI class_exit(UINT code)
{
    if(!code) {
        for(unsigned i=0;i<48;++i)for(unsigned j=0;j<i;++j)
            if(allocated_luids[i/16][i%16].LowPart==allocated_luids[j/16][j%16].LowPart &&
               allocated_luids[i/16][i%16].HighPart==allocated_luids[j/16][j%16].HighPart)fail(379);
#ifdef WGUI_TLS_PROOF
        tls_cleanup();
#endif
        if(mutant_launch_count!=2 || NtClose(shared_mutant) || !CloseHandle(mutant_owned) || !CloseHandle(mutant_attempt) || !CloseHandle(mutant_pause))fail(336);
        if(readers!=2 || pthread_rwlock_wrlock(&rwlock))fail(170);
        if(pthread_rwlock_tryrdlock(&rwlock)!=16 || pthread_rwlock_destroy(&rwlock)!=16)fail(171);
        if(pthread_rwlock_unlock(&rwlock) || pthread_rwlock_destroy(&rwlock))fail(172);
        if(!CloseHandle(readers_ready) || !CloseHandle(readers_release))fail(173);
        keyboard_state_checks();hardware_keyboard_checks();
    }
    ExitProcess(code);
}
#ifdef WGUI_DLL_PROOF
static void module_checks(void)
{
    HMODULE module=LoadLibraryW(L"win32u.dll");
    if(!module)fail(176);
    FARPROC init=GetProcAddress(module,"NtUserInitializeClientPfnArrays");
    FARPROC window=GetProcAddress(module,"NtUserCreateWindowEx");
    if(!init || !window || init==window)fail(177);
    MEMORY_BASIC_INFORMATION memory;SIZE_T returned=0;
    if(NtQueryVirtualMemory((HANDLE)-1,(const void *)init,MemoryBasicInformation,&memory,sizeof(memory),&returned) ||
       memory.Type!=MEM_IMAGE || memory.Protect!=PAGE_EXECUTE_READ || memory.AllocationBase!=module)fail(178);
    if(!FreeLibrary(module))fail(179);
}
#endif
#ifdef WGUI_DLL_PROOF
static void raw_file_checks(void)
{
    static const BYTE bytes[]={0x46,0x4f,0x4e,0x54,0,0xff,0x20,0x03,0x41,0x52,0x4f,0x53,0x19,0,0x80,0x7f,0x01};
    HANDLE file=CreateFileW(L"C:\\font-section.bin",GENERIC_READ|GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    DWORD wrote=0;
    if(file==INVALID_HANDLE_VALUE || !WriteFile(file,bytes,sizeof(bytes),&wrote,NULL) || wrote!=sizeof(bytes) || !CloseHandle(file))fail(469);
    WCHAR name[]=L"\\??\\C:\\font-section.bin";UNICODE_STRING path={sizeof(name)-2,sizeof(name),name};
    OBJECT_ATTRIBUTES attr;IO_STATUS_BLOCK io;InitializeObjectAttributes(&attr,&path,OBJ_CASE_INSENSITIVE,NULL,NULL);
    if(NtOpenFile(&file,GENERIC_READ|SYNCHRONIZE,&attr,&io,FILE_SHARE_READ|FILE_SHARE_WRITE,FILE_NON_DIRECTORY_FILE|FILE_SYNCHRONOUS_IO_NONALERT))fail(470);
    WCHAR folder[]=L"\\??\\C:\\windows";UNICODE_STRING directory={sizeof(folder)-2,sizeof(folder),folder};
    OBJECT_ATTRIBUTES folder_attr;InitializeObjectAttributes(&folder_attr,&directory,OBJ_CASE_INSENSITIVE,NULL,NULL);
    HANDLE root;
    if(NtOpenFile(&root,GENERIC_READ|SYNCHRONIZE,&folder_attr,&io,FILE_SHARE_READ|FILE_SHARE_WRITE,
                  FILE_DIRECTORY_FILE|FILE_SYNCHRONOUS_IO_NONALERT|FILE_OPEN_FOR_BACKUP_INTENT) || NtClose(root))fail(491);
    HANDLE section=0;
    if(NtCreateSection(&section,SECTION_MAP_READ|SECTION_QUERY,NULL,NULL,PAGE_READONLY,SEC_COMMIT,file) || NtClose(file))fail(471);
    SECTION_IMAGE_INFORMATION image;
    if(NtQuerySection(section,SectionImageInformation,&image,sizeof(image),NULL)!=STATUS_SECTION_NOT_IMAGE)fail(472);
    void *view=NULL;SIZE_T size=0;
    if(NtMapViewOfSection(section,(HANDLE)-1,&view,0,0,NULL,&size,ViewShare,0,PAGE_READONLY) || size!=4096 || NtClose(section))fail(473);
    if(memcmp(view,bytes,sizeof(bytes)))fail(474);
    for(unsigned i=sizeof(bytes);i<4096;++i)if(((BYTE *)view)[i])fail(475);
    MEMORY_BASIC_INFORMATION memory;SIZE_T returned=0;
    if(NtQueryVirtualMemory((HANDLE)-1,view,MemoryBasicInformation,&memory,sizeof(memory),&returned) ||
       memory.Type!=MEM_MAPPED || memory.Protect!=PAGE_READONLY || memory.RegionSize!=4096)fail(476);
    void *protect=view;SIZE_T length=4096;ULONG old=0;
    if(NtProtectVirtualMemory((HANDLE)-1,&protect,&length,PAGE_READWRITE,&old)!=STATUS_SECTION_PROTECTION || memcmp(view,bytes,sizeof(bytes)))fail(477);
    if(NtUnmapViewOfSection((HANDLE)-1,(BYTE *)view+7) || NtUnmapViewOfSection((HANDLE)-1,view)!=STATUS_NOT_MAPPED_VIEW)fail(478);
}
#endif
#ifdef WGUI_DLL_PROOF
#include "kuser-proof.h"
#endif
#ifdef WGUI_FONT_PROOF
#include "font-memory.h"
#endif
static void path_attribute_checks(void)
{
    static WCHAR root[]=L"\\??\\C:\\",file[]=L"\\??\\C:\\windows\\system32\\locale.nls";
    static WCHAR missing[]=L"\\??\\C:\\__wcon_missing_attribute_fixture__";
    UNICODE_STRING name={sizeof(root)-sizeof(WCHAR),sizeof(root),root};
    OBJECT_ATTRIBUTES attr;FILE_BASIC_INFORMATION info,unchanged;
    InitializeObjectAttributes(&attr,&name,OBJ_CASE_INSENSITIVE,NULL,NULL);
    if(NtQueryAttributesFile(&attr,&info) || !(info.FileAttributes&FILE_ATTRIBUTE_DIRECTORY))fail(493);
    name.Buffer=file;name.Length=sizeof(file)-sizeof(WCHAR);name.MaximumLength=sizeof(file);
    if(NtQueryAttributesFile(&attr,&info) || (info.FileAttributes&FILE_ATTRIBUTE_DIRECTORY) ||
       !info.LastWriteTime.QuadPart || info.CreationTime.QuadPart || info.LastAccessTime.QuadPart || info.ChangeTime.QuadPart)fail(494);
    memset(&info,0xa5,sizeof(info));unchanged=info;
    name.Buffer=missing;name.Length=sizeof(missing)-sizeof(WCHAR);name.MaximumLength=sizeof(missing);
    if(NtQueryAttributesFile(&attr,&info)!=STATUS_OBJECT_NAME_NOT_FOUND || memcmp(&info,&unchanged,sizeof(info)))fail(495);
}
void mainCRTStartup(void)
{
    fixture_main_tid=(DWORD)(ULONG_PTR)NtCurrentTeb()->ClientId.UniqueThread;
    path_attribute_checks();
    pthread_rwlockattr_t bad=1;
    if(pthread_rwlock_init(&rwlock,&bad)!=22 || pthread_rwlock_init(&rwlock,NULL))fail(174);
    readers_ready=CreateEventW(NULL,TRUE,FALSE,NULL);readers_release=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!readers_ready || !readers_release)fail(175);
#ifdef WGUI_DLL_PROOF
    kuser_checks();
    module_checks();
#endif
#ifdef WGUI_TLS_PROOF
    tls_init();
#endif
    station_checks();desktop_checks();luid_checks(0);mutant_init();registry_value_checks();registry_delete_checks();registry_link_checks();registry_enumeration_checks();registry_metadata_checks();registry_create_checks();class_checks();
#ifdef WGUI_DLL_PROOF
    raw_file_checks();
#ifdef WGUI_FONT_PROOF
    font_memory_checks();
#endif
#endif
    wcon_mainCRTStartup();
}

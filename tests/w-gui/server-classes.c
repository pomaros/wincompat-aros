/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define __WINESRC__
#include <ntstatus.h>
#define WIN32_NO_STATUS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
#include <wine/server.h>
static DWORD WINAPI class_wait(HANDLE,DWORD);
#define WaitForSingleObject class_wait
#define mainCRTStartup wcon_mainCRTStartup
#include "../w-con/console.c"
#undef mainCRTStartup
#undef WaitForSingleObject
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
static void class_checks(void)
{
    WCHAR section_name[]=L"\\KernelObjects\\__wine_session";
    UNICODE_STRING path={sizeof(section_name)-2,sizeof(section_name),section_name};
    OBJECT_ATTRIBUTES attr;InitializeObjectAttributes(&attr,&path,0,NULL,NULL);
    HANDLE section;void *one=NULL,*two=NULL;SIZE_T first=0,second=0;
    if(NtOpenSection(&section,SECTION_MAP_READ,&attr))fail(146);
    if(NtMapViewOfSection(section,(HANDLE)-1,&one,0,0,NULL,&first,ViewUnmap,0,PAGE_READONLY) ||
       NtMapViewOfSection(section,(HANDLE)-1,&two,0,0,NULL,&second,ViewUnmap,0,PAGE_READONLY) ||
       one==two || first!=second || NtClose(section))fail(147);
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
{class_checks();return WaitForSingleObject(event,timeout);}
void mainCRTStartup(void)
{class_checks();wcon_mainCRTStartup();}

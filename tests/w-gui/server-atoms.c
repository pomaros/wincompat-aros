/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define __WINESRC__
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wine/server.h>
static DWORD WINAPI atom_wait(HANDLE,DWORD);
static void WINAPI atom_exit(UINT);
#define WaitForSingleObject atom_wait
#define ExitProcess atom_exit
#define mainCRTStartup wcon_mainCRTStartup
#include "../w-con/console.c"
#undef mainCRTStartup
#undef WaitForSingleObject
#undef ExitProcess
static WCHAR upper[250],lower[250];static atom_t shared_atom;
static atom_t add(const WCHAR *name)
{
    atom_t atom=0;
    SERVER_START_REQ(add_atom)
    {wine_server_add_data(req,name,500);if(wine_server_call(req))fail(90);atom=reply->atom;}
    SERVER_END_REQ;
    return atom;
}
static void remove_atom(atom_t atom)
{
    SERVER_START_REQ(delete_atom)
    {req->atom=atom;if(wine_server_call(req))fail(91);}
    SERVER_END_REQ;
}
static unsigned query(unsigned capacity)
{
    unsigned char name[500];unsigned count=0;
    SERVER_START_REQ(get_atom_information)
    {
        req->atom=shared_atom;wine_server_set_reply(req,name,capacity);
        if(wine_server_call(req) || reply->total!=500 || reply->pinned || wine_server_reply_size(reply)!=capacity)fail(92);
        for(unsigned i=0;i<capacity;++i)if(name[i]!=((unsigned char *)upper)[i])fail(93);
        count=reply->count;
    }
    SERVER_END_REQ;
    return count;
}
static DWORD WINAPI atom_wait(HANDLE h,DWORD timeout)
{
    DWORD status=WaitForSingleObject(h,timeout);
    if(status==WAIT_OBJECT_0)
    {
        if(add(lower)!=shared_atom)fail(94);
        unsigned count=query(500);if(count<2 || count>3)fail(95);
        remove_atom(shared_atom);
    }
    return status;
}
static void WINAPI atom_exit(UINT code)
{
    if(!code)
    {
        if(query(500)!=1)ExitProcess(96);
        remove_atom(shared_atom);
        SERVER_START_REQ(find_atom)
        {wine_server_add_data(req,lower,500);if(wine_server_call(req)!=0xc0000034u)ExitProcess(97);}
        SERVER_END_REQ;
        SERVER_START_REQ(get_atom_information)
        {req->atom=shared_atom;if(wine_server_call(req)!=0xc0000008u || reply->count!=-1)ExitProcess(98);}
        SERVER_END_REQ;
    }
    ExitProcess(code);
}
void mainCRTStartup(void)
{
    for(unsigned i=0;i<250;++i){upper[i]=(WCHAR)('A'+i%26);lower[i]=(WCHAR)('a'+i%26);}
    upper[0]=0xc9;lower[0]=0xe9;upper[1]=0x3a3;lower[1]=0x3c3;
    shared_atom=add(upper);if(shared_atom<=0xc000 || add(lower)!=shared_atom)fail(99);
    if(query(500)!=2 || query(5)!=2)fail(100);
    remove_atom(shared_atom);
    SERVER_START_REQ(find_atom)
    {wine_server_add_data(req,lower,500);if(wine_server_call(req) || reply->atom!=shared_atom)fail(101);}
    SERVER_END_REQ;
    wcon_mainCRTStartup();
}

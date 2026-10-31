/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define __WINESRC__
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wine/server.h>
static DWORD WINAPI server_wait(HANDLE,DWORD);
#define WaitForSingleObject server_wait
#define mainCRTStartup wcon_mainCRTStartup
#include "../w-con/console.c"
#undef mainCRTStartup
#undef WaitForSingleObject
static void call_server(void)
{
    WCHAR name[250];for(unsigned i=0;i<250;++i)name[i]=(WCHAR)('a'+i%26);
    for(unsigned attempt=0;attempt<2;++attempt)
    {
        SERVER_START_REQ(add_atom)
        {
            wine_server_add_data(req,name,200);
            wine_server_add_data(req,(unsigned char *)name+200,300);
            if(wine_server_call(req)!=0xc00000bbu)fail(90);
            /* Transport refusal must not replace the original request union. */
            if(req->__header.req!=REQ_add_atom || req->__header.request_size!=500)fail(91);
        }
        SERVER_END_REQ;
    }
}
static DWORD WINAPI server_wait(HANDLE h,DWORD timeout)
{
    DWORD status=WaitForSingleObject(h,timeout);
    if(status==WAIT_OBJECT_0)call_server();return status;
}
void mainCRTStartup(void)
{call_server();wcon_mainCRTStartup();}

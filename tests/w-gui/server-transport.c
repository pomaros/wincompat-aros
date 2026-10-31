/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static DWORD WINAPI server_wait(HANDLE,DWORD);
#define WaitForSingleObject server_wait
#define mainCRTStartup wcon_mainCRTStartup
#include "../w-con/console.c"
#undef mainCRTStartup
#undef WaitForSingleObject
extern unsigned __wine_aros_server_packet(void *);
static unsigned exchange(ULONGLONG p[32],unsigned op,ULONGLONG token,unsigned off,unsigned n,const unsigned char *bytes)
{
    for(unsigned i=0;i<32;++i)p[i]=0;
    p[0]=30;p[1]=1;p[2]=op;p[3]=token;p[4]=off;p[5]=n;
    if(bytes)for(unsigned i=0;i<n;++i)((unsigned char *)p)[64+i]=bytes[i];
    return __wine_aros_server_packet(p);
}
static DWORD WINAPI server_wait(HANDLE h,DWORD timeout)
{
    DWORD status=WaitForSingleObject(h,timeout);ULONGLONG packet[32];
    if(status==WAIT_OBJECT_0 && exchange(packet,1,0,64,64,NULL))fail(90);
    /* Worker termination must cancel this deliberately unfinished transfer. */
    return status;
}
void mainCRTStartup(void)
{
    ULONGLONG p[32],token;unsigned char request[364]={0};
    request[4]=44;request[5]=1; /* 300 bytes of variable request data */
    for(unsigned i=64;i<364;++i)request[i]=(unsigned char)i;
    if(exchange(p,1,0,364,64,NULL))fail(91);token=p[1];
    if(!token || exchange(p,2,token,0,192,request))fail(92);
    if(exchange(p,2,token,0,192,request)!=0xc000000du)fail(93);
    if(exchange(p,2,token,192,172,request+192))fail(94);
    /* No provider is installed: never accept manufactured server success. */
    if(exchange(p,3,token,0,0,NULL)!=0xc00000bbu)fail(95);
    if(exchange(p,3,token,0,0,NULL)!=0xc000000du)fail(96);
    if(exchange(p,5,token,0,0,NULL))fail(97);
    if(exchange(p,4,token,0,1,NULL)!=0xc0000008u)fail(98);
    wcon_mainCRTStartup();
}

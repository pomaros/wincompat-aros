/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <proto/exec.h>
#include <aros/libcall.h>
#include <stdio.h>
#include <string.h>
#include "service.h"
#include "server_clipboard.h"
static uint32_t provider(void *base, struct PomClipRequest *r)
{
    return AROS_LC1(ULONG, PomClipboardRequest,
        AROS_LCA(struct PomClipRequest *, r, A0), struct Library *, base, 5, PomClipboard);
}
static uint32_t window(void *base, uint64_t client, uint32_t win, uint32_t *mapped)
{
    (void)base;
    if (!client || win != 42) return 0xc0000008u;
    *mapped = win; return 0;
}
static void put(unsigned char *p, unsigned n)
{for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(n>>(8*i));}
static unsigned get(const unsigned char *p)
{return p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);}
static int exchange(struct wine_aros_clipboard *s, unsigned op, unsigned arg, unsigned capacity,
                    const void *data, unsigned size, unsigned char reply[128], size_t *length)
{
    unsigned char req[128]={0};
    put(req,op);put(req+4,size);put(req+8,capacity-64);put(req+12,arg);
    if(size)memcpy(req+64,data,size);
    return !wine_aros_clipboard_execute(s,17,req,64+size,reply,capacity,length);
}
int main(int argc,char **argv)
{
    static const unsigned char text[]={65,0,0xac,0x20,0,0};
    struct wine_aros_clipboard s={0};
    struct Library *base=NULL;
    unsigned char reply[128];size_t length=0;unsigned seq=0;
    int result=20;const char *phase="open";
    if(argc!=2)return 20;
    base=OpenLibrary((CONST_STRPTR)argv[1],1);if(!base)goto done;
    phase="attach";if(!wine_aros_clipboard_init(&s,base,provider,window))goto done;
#define EX(op,arg,cap,data,size,status) do {if(!exchange(&s,op,arg,cap,data,size,reply,&length) || get(reply)!=(status))goto done;}while(0)
    phase="ownership";EX(209,0,64,NULL,0,0xc001058au);
    EX(207,42,64,NULL,0,0);EX(209,0,64,NULL,0,0);
    phase="publish";EX(210,13,64,text,sizeof(text),0);seq=get(reply+8);
    EX(208,0,64,NULL,0,0);if(get(reply+12)!=42)goto done;
    phase="formats";EX(212,13,64,NULL,0,0);if(get(reply+8)!=1)goto done;
    EX(212,0,64,NULL,0,0xc0000023u);if(get(reply+8)!=1)goto done;
    EX(212,0,128,NULL,0,0);if(length!=68 || get(reply+64)!=13)goto done;
    phase="read";EX(207,42,64,NULL,0,0);
    EX(211,13,65,NULL,0,0x80000005u);if(get(reply+20)!=sizeof(text) || get(reply+16)!=seq)goto done;
    EX(211,13,128,NULL,0,0);if(length!=64+sizeof(text) || memcmp(reply+64,text,sizeof(text)))goto done;
    phase="unsupported";EX(217,42,64,NULL,0,0xc00000bbu);
    phase="cleanup";EX(209,0,64,NULL,0,0);EX(208,0,64,NULL,0,0);
    if(wine_aros_clipboard_destroy(&s))goto done;
    result=0;
done:
    if(s.client)wine_aros_clipboard_destroy(&s);
    if(base)CloseLibrary(base);
    if(!result)puts("[WCLIPPROTO] PASS native_provider=1 ownership=1 formats=1 bytes=1 bounds=1 detached=1");
    else printf("[WCLIPPROTO] FAIL phase=%s\n",phase);
    return result;
}

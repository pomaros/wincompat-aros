/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "../surface/store.h"
#include <proto/cybergraphics.h>
#include <cybergraphx/cybergraphics.h>
struct Library *CyberGfxBase;
static struct wc_surface_store native_surfaces;
static void *native_surface_alloc(void *unused,size_t bytes)
{(void)unused;return AllocVec(bytes,MEMF_PUBLIC);}
static void native_surface_free(void *unused,void *p)
{(void)unused;FreeVec(p);}
static uint32_t native_surface_authorize(void *unused,uint64_t channel,uint32_t hwnd)
{
    (void)unused;struct wine_aros_root_info info;
    struct wine_aros_thread *thread=wine_aros_thread_by_channel(&threads,channel);
    if(!thread || !wine_aros_desktop_root_info(&server_desktops,hwnd,&info))return 0xc0000008u;
    if(info.tid!=wine_aros_thread_id(thread))return 0xc0000022u;
    if(info.style&0x40000000u)return 0xc00000bbu; /* children use the parent's DIB */
    return 0;
}
#ifdef WCON_VENUS
/* What the AROS window shows after a present: its pixels read back from the
 * window, as a CRC-32 of their RGB bytes (the screen may have no alpha) */
static void native_surface_verify(struct native_window *w,UWORD x,UWORD y,UWORD width,UWORD height)
{
    UBYTE *back=AllocVec((ULONG)width*height*4,MEMF_PUBLIC);uint32_t crc=0xffffffffu;
    if(!back)return;
    /* RECTFMT_ARGB: bytes A, R, G, B */
    ReadPixelArray(back,0,0,(UWORD)(width*4),w->window->RPort,x,y,width,height,RECTFMT_ARGB);
    for(ULONG i=0;i<(ULONG)width*height*4;++i) {
        if(!(i&3))continue;
        crc^=back[i];
        for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^(0xedb88320u&-(crc&1u));
    }
    FreeVec(back);
    bug("[WGFXWINDOW] hwnd=%lx rect=%u,%u %ux%u rgb_crc=%08lx\n",(unsigned long)w->hwnd,x,y,width,height,(unsigned long)~crc);
}
#endif
static uint32_t native_surface_present(void *unused,uint64_t channel,uint32_t hwnd,const void *pixels,
                                       uint32_t width,uint32_t height,int32_t x,int32_t y)
{
    (void)unused;struct native_window *w=native_windows;
    while(w && (w->hwnd!=hwnd || w->channel!=channel))w=w->next;
    if(!w || !w->window)return 0; /* retained until native creation */
    int64_t l=x,t=y,r=(int64_t)x+width,b=(int64_t)y+height;
    if(l<0)l=0;if(t<0)t=0;if(r>w->window->Width)r=w->window->Width;if(b>w->window->Height)b=w->window->Height;
    if(l>=r || t>=b)return 0;
    if(!CyberGfxBase)CyberGfxBase=OpenLibrary((CONST_STRPTR)"cybergraphics.library",0);
    if(!CyberGfxBase)return 0xc00000bbu;
    /* Entire copied backing is MEMF_PUBLIC. Coordinates/stride fit UWORD. */
    WritePixelArray((APTR)pixels,(UWORD)(l-x),(UWORD)(t-y),(UWORD)(width*4),w->window->RPort,
                    (UWORD)l,(UWORD)t,(UWORD)(r-l),(UWORD)(b-t),RECTFMT_BGR032);
#ifdef WCON_VENUS
    native_surface_verify(w,(UWORD)l,(UWORD)t,(UWORD)(r-l),(UWORD)(b-t));
#endif
    return 0;
}
static int native_surfaces_init(void)
{
    const struct wc_surface_ops ops={NULL,native_surface_alloc,native_surface_free,native_surface_authorize,native_surface_present};
    return wc_surface_init(&native_surfaces,&ops);
}
static void native_surfaces_close(void)
{
    unsigned left=native_surfaces.live,uploads=native_surfaces.uploads;
    wc_surface_close(&native_surfaces);
    if(CyberGfxBase){CloseLibrary(CyberGfxBase);CyberGfxBase=NULL;}
    bug("[WGUISURFACE] rundown live=%u bytes=%lu uploads=%u forced=%u pending=%u commits=%u\n",
        native_surfaces.live,(unsigned long)native_surfaces.bytes,native_surfaces.uploads,left,uploads,native_surfaces.commits);
    CHECK(!left && !uploads && !native_surfaces.bytes);
}
static uint32_t native_surface_repaint(uint64_t channel,uint32_t hwnd)
{return wc_surface_present(&native_surfaces,channel,hwnd);}
static void native_surface_retire(uint64_t channel,uint32_t hwnd)
{wc_surface_retire(&native_surfaces,channel,hwnd);}

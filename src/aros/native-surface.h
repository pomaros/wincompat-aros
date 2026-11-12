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
#ifdef WCON_WINDOW_REFERENCE
#include "../../tests/w-gfx/d3d12tri_reference.h"
#endif
/* What the AROS window shows after a present: its pixels read back from the
 * window. A Vulkan frame must match the test's exact image, pixel by pixel. The
 * CRC-32 of the RGB bytes (the screen may have no alpha) identifies it in the log. */
static unsigned native_vulkan_frames,native_vulkan_pixels,native_vulkan_mismatches;
static void native_surface_verify(struct native_window *w,UWORD x,UWORD y,UWORD width,UWORD height,int vulkan)
{
    UBYTE *back=AllocVec((ULONG)width*height*4,MEMF_PUBLIC);uint32_t crc=0xffffffffu;unsigned mismatches=0;
    if(!back)return;
    /* RECTFMT_ARGB: bytes A, R, G, B */
    ReadPixelArray(back,0,0,(UWORD)(width*4),w->window->RPort,x,y,width,height,RECTFMT_ARGB);
    for(ULONG i=0;i<(ULONG)width*height*4;++i) {
        if(!(i&3))continue;
        crc^=back[i];
        for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^(0xedb88320u&-(crc&1u));
    }
#ifdef WCON_WINDOW_REFERENCE
    if(vulkan) {
        if(width!=W_GFX_SIZE || height!=W_GFX_SIZE)mismatches=(unsigned)width*height;
        else for(int row=0;row<height;++row)for(int column=0;column<width;++column) {
            const UBYTE *p=back+((size_t)row*width+column)*4;
            if((unsigned)((p[1]<<16)|(p[2]<<8)|p[3])!=w_gfx_expected_rgb(column,row))++mismatches;
        }
    }
#endif
    FreeVec(back);
    bug("[WGFXWINDOW] source=%s hwnd=%lx rect=%u,%u %ux%u pixels=%u mismatches=%u rgb_crc=%08lx\n",vulkan?"vulkan":"dib",
        (unsigned long)w->hwnd,x,y,width,height,(unsigned)width*height,mismatches,(unsigned long)~crc);
    if(vulkan){++native_vulkan_frames;native_vulkan_pixels+=(unsigned)width*height;native_vulkan_mismatches+=mismatches;}
}
#endif
static uint32_t native_pixels_draw(struct native_window *w,const void *pixels,uint32_t width,uint32_t height,int32_t x,int32_t y,int vulkan)
{
    (void)vulkan;
    int64_t l=x,t=y,r=(int64_t)x+width,b=(int64_t)y+height;
    if(l<0)l=0;if(t<0)t=0;if(r>w->window->Width)r=w->window->Width;if(b>w->window->Height)b=w->window->Height;
    if(l>=r || t>=b)return 0;
    if(!CyberGfxBase)CyberGfxBase=OpenLibrary((CONST_STRPTR)"cybergraphics.library",0);
    if(!CyberGfxBase)return 0xc00000bbu;
    /* Entire copied backing is MEMF_PUBLIC. Coordinates/stride fit UWORD. */
    struct wine_aros_root_info info;
    int alpha=!vulkan && wine_aros_desktop_root_info(&server_desktops,w->hwnd,&info) && (info.ex_style&0x80000u);
    WritePixelArray((APTR)pixels,(UWORD)(l-x),(UWORD)(t-y),(UWORD)(width*4),w->window->RPort,
                    (UWORD)l,(UWORD)t,(UWORD)(r-l),(UWORD)(b-t),alpha?RECTFMT_BGRA32:RECTFMT_BGR032);
#ifdef WCON_VENUS
    native_surface_verify(w,(UWORD)l,(UWORD)t,(UWORD)(r-l),(UWORD)(b-t),vulkan);
#endif
    return 0;
}
static uint32_t native_surface_present(void *unused,uint64_t channel,uint32_t hwnd,const void *pixels,
                                       uint32_t width,uint32_t height,int32_t x,int32_t y)
{
    (void)unused;struct native_window *w=native_windows;
    while(w && (w->hwnd!=hwnd || w->channel!=channel))w=w->next;
    if(!w || !w->window)return 0; /* retained until native creation */
    /* A Vulkan client owns the window: its last frame stands in for the DIB */
    if(w->vulkan_frame)return native_pixels_draw(w,w->vulkan_frame,w->vulkan_width,w->vulkan_height,w->vulkan_x,w->vulkan_y,1);
    return native_pixels_draw(w,pixels,width,height,x,y,0);
}
#ifdef WCON_VENUS
/* Packet 14 of the AROS user driver's Vulkan surface: a rendered frame in a
 * Venus region of the guest, which the native side reads through its own alias
 * of the region. It may come from any thread of the process, as Venus's
 * presentation thread is not the window's owner. */
static const void *venus_guest_range(uint64_t guest,uint64_t bytes);
static uint32_t native_vulkan_present(uint32_t hwnd,uint64_t guest,uint64_t pitch,uint32_t width,uint32_t height,int32_t x,int32_t y)
{
    struct native_window *w=native_windows;
    while(w && w->hwnd!=hwnd)w=w->next;
    if(!w)return 0xc0000008u;
    if(!width || !height || width>4096 || height>4096 || pitch<(uint64_t)width*4 || pitch>UINT64_C(0x10000))return 0xc000000du;
    const UBYTE *source=venus_guest_range(guest,pitch*height);
    if(!source)return 0xc0000022u;
    if(!w->vulkan_frame || w->vulkan_width!=width || w->vulkan_height!=height) {
        UBYTE *frame=AllocVec((ULONG)width*height*4,MEMF_PUBLIC);
        if(!frame)return 0xc0000017u;
        if(w->vulkan_frame)FreeVec(w->vulkan_frame);
        w->vulkan_frame=frame;w->vulkan_width=width;w->vulkan_height=height;
    }
    for(uint32_t row=0;row<height;++row)
        memcpy(w->vulkan_frame+(size_t)row*width*4,source+row*pitch,(size_t)width*4);
    w->vulkan_x=x;w->vulkan_y=y;
    return w->window ? native_pixels_draw(w,w->vulkan_frame,width,height,x,y,1) : 0; /* drawn when the window opens */
}
#endif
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
#ifdef WCON_VENUS
    bug("[WGFXPRESENT] frames=%u pixels=%u window_mismatches=%u\n",native_vulkan_frames,native_vulkan_pixels,native_vulkan_mismatches);
    CHECK(!native_vulkan_mismatches);
#endif
    CHECK(!left && !uploads && !native_surfaces.bytes);
}
static uint32_t native_surface_repaint(uint64_t channel,uint32_t hwnd)
{
    struct native_window *w=native_windows;
    while(w && (w->hwnd!=hwnd || w->channel!=channel))w=w->next;
    if(w && w->window && w->vulkan_frame)
        return native_pixels_draw(w,w->vulkan_frame,w->vulkan_width,w->vulkan_height,w->vulkan_x,w->vulkan_y,1);
    return wc_surface_present(&native_surfaces,channel,hwnd);
}
static void native_surface_retire(uint64_t channel,uint32_t hwnd)
{wc_surface_retire(&native_surfaces,channel,hwnd);}

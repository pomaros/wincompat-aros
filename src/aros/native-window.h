/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Coordinator-owned Intuition resources. No guest pointer crosses this API. */
#include <proto/intuition.h>
#include <intuition/intuitionbase.h>
#include <utility/tagitem.h>
struct IntuitionBase *IntuitionBase;
struct native_window {
    struct native_window *next;
    uint32_t hwnd;
    uint64_t channel;
    unsigned shown,events,alpha;
    struct Window *window;
    char *title;
    /* The last Vulkan frame, top-down BGRX, drawn in place of the window's DIB */
    UBYTE *vulkan_frame;
    uint32_t vulkan_width,vulkan_height;
    int32_t vulkan_x,vulkan_y;
};
static struct native_window *native_windows;
static unsigned native_window_count,native_opened,native_closed;
static uint32_t native_surface_repaint(uint64_t,uint32_t);
static void native_surface_retire(uint64_t,uint32_t);
static uint32_t native_input_open(struct native_window *);
static void native_input_detach(struct native_window *);
static void native_input_announced(struct native_window *);
static void native_window_release(struct native_window *w)
{
    if(w->window){native_input_detach(w);CloseWindow(w->window);++native_closed;w->shown=0;}
    if(w->title)FreeVec(w->title);
    if(w->vulkan_frame)FreeVec(w->vulkan_frame);
    free(w);
}
static void native_windows_close(void)
{
    while(native_windows){struct native_window *w=native_windows;native_windows=w->next;native_window_release(w);--native_window_count;}
    if(IntuitionBase){CloseLibrary((struct Library *)IntuitionBase);IntuitionBase=NULL;}
}
static uint32_t native_query(uint64_t channel,uint32_t hwnd,uint32_t op,unsigned char reply[64])
{
    uint32_t req[16]={0};size_t written=0;req[0]=op;req[3]=hwnd;
    if(op==156){req[4]=3;req[5]=96;} /* screen-relative physical profile */
    uint32_t status=wine_aros_desktops_execute(&server_desktops,channel,(const unsigned char *)req,64,reply,64,&written);
    return status?status:written==64?le32(reply):0xc0000001u;
}
static uint32_t native_window_dispatch(uint64_t channel,uint64_t action,uint32_t hwnd,
                                       uint32_t flags,uint32_t after)
{
    struct native_window **link=&native_windows;while(*link && (*link)->hwnd!=hwnd)link=&(*link)->next;
    struct native_window *w=*link;
    if(action==2) {
        if(!w)return 0;
        if(w->channel!=channel)return 0xc0000022u;
        native_surface_retire(channel,hwnd);*link=w->next;native_window_release(w);--native_window_count;
        bug("[WGUIWINDOW] destroy hwnd=%lx live=%u\n",(unsigned long)hwnd,native_window_count);return 0;
    }
    if(action!=1 && action!=3 && action!=13)return 0xc00000bbu;
    struct wine_aros_root_info info;
    struct wine_aros_thread *thread=wine_aros_thread_by_channel(&threads,channel);
    if(!thread || !wine_aros_desktop_root_info(&server_desktops,hwnd,&info))return 0xc0010578u;
    if(!info.tid)return 0; /* Wine Desktop/Message roots have no native window. */
    if(info.tid!=wine_aros_thread_id(thread))return 0xc0000022u;
    if(w && w->channel!=channel)return 0xc0000022u;
    if((action==3 || action==13) && !w)return 0; /* Wine positions before pCreateWindow. */
    if(action==1 && w)return 0xc000000du;
    unsigned char reply[64];uint32_t status=native_query(channel,hwnd,154,reply);if(status)return status;
    uint32_t parent=le32(reply+8);struct wine_aros_root_info pi={0};
    if(parent && !wine_aros_desktop_root_info(&server_desktops,parent,&pi))return 0xc0010578u;
    int top=parent && !pi.tid && (pi.style&0x10000000) && !(info.style&0x40000000);
    if(action==1) {
        if(native_window_count>=128)return 0xc0000017u;
        w=calloc(1,sizeof(*w));if(!w)return 0xc0000017u;
        w->hwnd=hwnd;w->channel=channel;
    }
    if(!top && w->window){native_input_detach(w);w->shown=0;CloseWindow(w->window);++native_closed;w->window=NULL;FreeVec(w->title);w->title=NULL;}
    /* SWP_NOZORDER makes insert-after irrelevant. Topmost bands and sibling
     * insertion need a shared native ordering service; refuse those requests
     * before mutating geometry rather than reporting a false success. */
    unsigned order=0;
    if(action==13 && top && !(flags&0x0004)) {
        if(after==0 || after==0xfffffffeu)order=1; /* TOP / NOTOPMOST */
        else if(after==1)order=2; /* BOTTOM */
        else {status=0xc00000bbu;goto failed;}
    }
    if(top) {
        status=native_query(channel,hwnd,156,reply);if(status)goto failed;
        int32_t x=(int32_t)le32(reply+8),y=(int32_t)le32(reply+12);
        int64_t width=(int64_t)(int32_t)le32(reply+16)-x,height=(int64_t)(int32_t)le32(reply+20)-y;
        if(x<INT16_MIN || x>INT16_MAX || y<INT16_MIN || y>INT16_MAX || width<0 || width>INT16_MAX || height<0 || height>INT16_MAX){status=0xc0000095u;goto failed;}
        unsigned alpha=!!(info.ex_style&0x80000u);
        /* Ordinary windows keep the established direct drawing path. A
         * layered-style transition needs a native layer with matching storage. */
        if(w->window && w->alpha!=alpha) {
            native_input_detach(w);CloseWindow(w->window);++native_closed;
            w->window=NULL;w->shown=0;
        }
        /* A zero-size Windows window has no visible native extent. */
        if(!width || !height){if(w->window)HideWindow(w->window);w->shown=0;goto success;}
        if(!w->window) {
            if(!IntuitionBase)IntuitionBase=(struct IntuitionBase *)OpenLibrary((CONST_STRPTR)"intuition.library",0);
            if(!IntuitionBase){status=0xc00000bbu;goto failed;}
            if(!w->title)w->title=AllocVec(5,MEMF_PUBLIC);if(!w->title){status=0xc0000017u;goto failed;}
            memcpy(w->title,"Wine",5);
            struct TagItem tags[]={
                {WA_Left,x},{WA_Top,y},{WA_Width,width},{WA_Height,height},
                {WA_Borderless,TRUE},{WA_AlphaSurface,alpha},{WA_Hidden,TRUE},{WA_Activate,FALSE},
                {WA_Title,(IPTR)w->title},{WA_IDCMP,0},{TAG_DONE,0}};
            w->window=OpenWindowTagList(NULL,tags);
            if(!w->window){status=0xc0000001u;goto failed;}
            w->alpha=alpha;++native_opened;status=native_input_open(w);if(status)goto failed;
            bug("[WGUIWINDOW] native-open hwnd=%lx rect=%ld,%ld,%ld,%ld\n",(unsigned long)hwnd,(long)x,(long)y,(long)width,(long)height);
        } else ChangeWindowBox(w->window,x,y,(LONG)width,(LONG)height);
        if(info.style&0x10000000) {
            /* A newly shown Wine top-level must enter the visible native stack.
             * Later geometry notifications preserve native ordering. */
            if(!w->shown) {
                /* NULL is WINDOW_BACKMOST for ordinary windows, while bound
                 * ShowWindow only admits NULL. Show once, then explicitly front
                 * using the public API; never reorder on geometry-only updates. */
                if(!ShowWindow(w->window,NULL)){status=0xc0000001u;goto failed;}
                WindowToFront(w->window);native_input_announced(w);w->shown=1;
            }
            if(order==1)WindowToFront(w->window);
            else if(order==2)WindowToBack(w->window);
            if(action==13)bug("[WGUIDEPTH] hwnd=%lx flags=%x after=%lx order=%u\n",(unsigned long)hwnd,(unsigned)flags,(unsigned long)after,order);
        } else {HideWindow(w->window);w->shown=0;}
    }
success:
    if(action==1){w->next=native_windows;native_windows=w;++native_window_count;
        bug("[WGUIWINDOW] create hwnd=%lx top=%d live=%u\n",(unsigned long)hwnd,top,native_window_count);}
    return native_surface_repaint(channel,hwnd);
failed:
    if(action==1)native_window_release(w);
    return status;
}

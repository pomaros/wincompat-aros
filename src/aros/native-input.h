/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 * Raw native source and driver handshake; no translated Windows messages. */
#include "../input/events.h"
#ifdef WCON_NATIVE_EVENTS
static const unsigned native_events_enabled=1;
#else
static const unsigned native_events_enabled=0;
#endif
static struct wc_events native_events;
static unsigned native_event_ports,native_event_errors,native_a_down,native_a_up,native_left_down,native_left_up;
static void *native_event_alloc(void *unused,size_t bytes){(void)unused;return malloc(bytes);}
static void native_event_free(void *unused,void *p){(void)unused;free(p);}
static uint32_t native_event_ready(void *unused,uint64_t channel,unsigned ready)
{(void)unused;return wine_aros_queue_driver(&server_queues,channel,ready);}
static int native_inputs_start(void)
{
    if(!native_events_enabled)return 1;
    const struct wc_event_ops ops={NULL,native_event_alloc,native_event_free,native_event_ready};
    return wc_events_init(&native_events,&ops);
}
static uint32_t native_input_open(struct native_window *w)
{
    if(!native_events_enabled)return 0;
    uint32_t status=wine_aros_queue_driver(&server_queues,w->channel,0);if(status)return status;
    ULONG idcmp=IDCMP_ACTIVEWINDOW|IDCMP_INACTIVEWINDOW|IDCMP_MOUSEMOVE|IDCMP_MOUSEBUTTONS|IDCMP_RAWKEY;
#ifdef WCON_NATIVE_KEYBOARD
    /* First keyboard delivery profile: no unsupported mouse events are
     * generated or silently dropped by the keyboard-only Wine consumer. */
    idcmp=IDCMP_ACTIVEWINDOW|IDCMP_INACTIVEWINDOW|IDCMP_RAWKEY;
#ifdef WCON_NATIVE_POINTER
    idcmp|=IDCMP_MOUSEMOVE|IDCMP_MOUSEBUTTONS;
#endif
#endif
    if(!ModifyIDCMP(w->window,idcmp))return 0xc0000017u;
    ReportMouse(!!(idcmp&IDCMP_MOUSEMOVE),w->window);w->events=1;++native_event_ports;return 0;
}
static void native_input_announced(struct native_window *w)
{
    if(w->events)bug("[WGUIINPUT] ready hwnd=%lx x=%ld y=%ld width=%ld height=%ld\n",(unsigned long)w->hwnd,
        (long)w->window->LeftEdge,(long)w->window->TopEdge,(long)w->window->Width,(long)w->window->Height);
}
static void native_input_detach(struct native_window *w)
{
    if(!w->events)return;
    if(wc_events_retire(&native_events,w->channel,w->hwnd))++native_event_errors;
    w->events=0;CHECK(native_event_ports);--native_event_ports;
    /* CloseWindow synchronously stops delivery, replies outstanding messages
     * and disposes its automatically allocated UserPort. Do not delete it here. */
}
static int native_inputs_poll(void)
{
    if(!native_events_enabled)return 1;
    for(struct native_window *w=native_windows;w;w=w->next)if(w->events) {
        CHECK(w->window->UserPort && w->window->UserPort->mp_SigTask==FindTask(NULL));
        struct IntuiMessage *msg;
        while((msg=(struct IntuiMessage *)GetMsg(w->window->UserPort))) {
            struct wc_input_event event={0};event.channel=w->channel;event.hwnd=w->hwnd;
            event.code=msg->Code;event.qualifier=msg->Qualifier;event.x=msg->MouseX;event.y=msg->MouseY;
            unsigned class=msg->Class;int owned=msg->IDCMPWindow==w->window;
            /* Intuition mouse positions are local to the borderless native
             * window. The Wine driver contract uses absolute desktop pixels. */
            if(class==IDCMP_MOUSEMOVE || class==IDCMP_MOUSEBUTTONS) {
                event.x+=(int32_t)w->window->LeftEdge;
                event.y+=(int32_t)w->window->TopEdge;
            }
            switch(class) {
            case IDCMP_ACTIVEWINDOW:
                /* Windows raises the window the user activates; Intuition only
                 * activates. Bring an active shown Wine top-level to the front,
                 * so stacking follows activation rather than which process
                 * happened to show its window last. Native windows are untouched. */
                event.kind=WC_ACTIVATE;
                if(w->shown)WindowToFront(w->window);
                break;
            case IDCMP_INACTIVEWINDOW:event.kind=WC_DEACTIVATE;break;
            case IDCMP_MOUSEMOVE:event.kind=WC_MOUSEMOVE;break;
            case IDCMP_MOUSEBUTTONS:event.kind=WC_MOUSEBUTTON;break;
            case IDCMP_RAWKEY:event.kind=WC_RAWKEY;break;
            }
            ReplyMsg((struct Message *)msg);
            if(!owned){++native_event_errors;return 0;}
            if(!event.kind)continue;
            event.us=server_queues.clock_us(server_queues.clock_opaque);
            if(event.us==UINT64_MAX || wc_events_push(&native_events,&event)){++native_event_errors;return 0;}
        }
        /* These ports belong exclusively to this coordinator. Polling does not
         * use Wait(), so retire the signal after draining; next loop also polls. */
        SetSignal(0,1UL<<w->window->UserPort->mp_SigBit);
    }
    return !native_events.failed;
}
static uint32_t native_input_packet(uint64_t channel,unsigned char packet[256])
{
    uint64_t words[32];memcpy(words,packet,256);uint64_t reply[32]={0};uint32_t status=0xc00000bbu;
    if(native_events_enabled) {
        if(words[1]==10) {
            struct wc_input_event event;status=wc_events_peek(&native_events,channel,&event);
            if(!status){reply[1]=event.serial;reply[2]=event.hwnd;reply[3]=event.kind;
                reply[4]=(uint64_t)event.code|((uint64_t)event.qualifier<<32);
                reply[5]=(uint32_t)event.x|((uint64_t)(uint32_t)event.y<<32);reply[6]=event.us;}
        } else if(words[1]==12 && words[2]<=UINT32_MAX) {
            struct native_window *w=native_windows;
            while(w && (w->hwnd!=(uint32_t)words[2] || w->channel!=channel))w=w->next;
            status=0xc0000008u;
            if(w && w->window) {
                ULONG lock=LockIBase(0);
                reply[1]=(IS_VISIBLE(w->window->WLayer)?1u:0u)|(IntuitionBase->ActiveWindow==w->window?2u:0u)|(w->shown?8u:0u);
                reply[2]=w->window->Flags;reply[3]=w->window->IDCMPFlags;
                reply[4]=(uint32_t)(int32_t)w->window->LeftEdge|((uint64_t)(uint32_t)(int32_t)w->window->TopEdge<<32);
                reply[5]=(uint32_t)w->window->Width|((uint64_t)(uint32_t)w->window->Height<<32);
                reply[6]=(uint32_t)(int32_t)IntuitionBase->MouseX|((uint64_t)(uint32_t)(int32_t)IntuitionBase->MouseY<<32);
                struct Layer *layer=w->window->WLayer;unsigned depth=0;
                while(layer->front && depth<1024){layer=layer->front;++depth;}reply[7]=depth;
                UnlockIBase(lock);status=0;
                bug("[WGUIINPUT] snapshot hwnd=%lx state=%lx flags=%lx idcmp=%lx xy=%lx size=%lx mouse=%lx depth=%u pending=%u\n",
                    (unsigned long)w->hwnd,(unsigned long)reply[1],(unsigned long)reply[2],(unsigned long)reply[3],
                    (unsigned long)reply[4],(unsigned long)reply[5],(unsigned long)reply[6],depth,native_events.live);
            }
        } else if(words[1]==11 && words[2]<=UINT32_MAX) {
            struct wc_input_event event;status=wc_events_peek(&native_events,channel,&event);
            if(!status)status=wc_events_ack(&native_events,channel,(uint32_t)words[2],words[3]);
            if(!status) {
                if(event.kind==WC_RAWKEY && (event.code&0x7f)==0x20){if(event.code&0x80)++native_a_up;else ++native_a_down;}
                if(event.kind==WC_MOUSEBUTTON && (event.code&0x7f)==SELECTDOWN){if(event.code&0x80)++native_left_up;else ++native_left_down;}
            }
        }
    }
    reply[0]=status;memcpy(packet,reply,256);return status;
}
static void native_inputs_close(void)
{
    unsigned pending=wc_events_close(&native_events);
    bug("[WGUIINPUT] rundown enabled=%u ports=%u events=%u forced=%u errors=%u pushed=%u acked=%u retired=%u a_down=%u a_up=%u left_down=%u left_up=%u\n",
        native_events_enabled,native_event_ports,native_events.live,pending,native_event_errors,native_events.pushed,native_events.acked,native_events.retired,native_a_down,native_a_up,native_left_down,native_left_up);
    CHECK(!pending && !native_event_ports && !native_event_errors && !native_events.failed);
}

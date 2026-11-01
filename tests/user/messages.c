/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "messages.h"
#include <assert.h>
#include <stdio.h>
struct fixture {
    struct PURegistry users;
    struct PUIdentity identities[3];
    struct PUMBroker broker;
    struct PUMRecord records[4];
    uint32_t window;
};
static void init(struct fixture *f)
{
    *f = (struct fixture){0};
    assert(pu_init(&f->users, f->identities, 3));
    assert(pu_allocate(&f->users, 10, 101, 1001, 1, &f->window) == PU_OK);
    assert(pum_init(&f->broker, f->records, 4));
}
static struct PUMessage message(struct fixture *f)
{
    return (struct PUMessage){.source_client=20,.source_tid=2002,
        .window=f->window,.code=0x307,.deadline_us=1000};
}
static uint64_t submit(struct fixture *f)
{
    struct PUMessage m=message(f);uint64_t token=0;
    assert(pum_submit(&f->broker,&f->users,&m,10,&token)==PUM_OK && token);
    return token;
}
static uint64_t take(struct fixture *f)
{
    uint64_t token=0;struct PUMessage m={0};
    assert(pum_take(&f->broker,&f->users,10,1001,20,&token,&m)==PUM_OK);
    assert(m.source_client==20 && m.source_tid==2002 && m.target_client==10 && m.target_tid==1001);
    assert(m.window==f->window && m.code==0x307);
    return token;
}
static void collect(struct fixture *f,uint64_t token,uint32_t outcome,uint64_t value)
{
    struct PUMResult result={99,99};
    assert(pum_result(&f->broker,&f->users,20,2002,token,1,30,&result)==PUM_OK);
    assert(result.outcome==outcome && result.value==value);
}
static void normal_and_early_reply(void)
{
    struct fixture f;init(&f);uint64_t token=submit(&f);struct PUMResult result={99,99};
    assert(pum_result(&f.broker,&f.users,20,2002,token,0,20,&result)==PUM_PENDING);
    assert(result.outcome==99 && result.value==99);
    assert(pum_result(&f.broker,&f.users,21,2002,token,1,20,&result)==PUM_DENIED);
    assert(pum_result(&f.broker,&f.users,20,2003,token,1,20,&result)==PUM_DENIED);
    assert(take(&f)==token);
    assert(pum_reply(&f.broker,&f.users,11,1001,token,42,1,21)==PUM_DENIED);
    assert(pum_reply(&f.broker,&f.users,10,1002,token,42,1,21)==PUM_DENIED);
    assert(pum_reply(&f.broker,&f.users,10,1001,token,UINT64_C(0xfedcba9876543210),1,21)==PUM_OK);
    collect(&f,token,PUM_SUCCESS,UINT64_C(0xfedcba9876543210));assert(!f.broker.live);
    assert(pum_reply(&f.broker,&f.users,10,1001,token,1,1,22)==PUM_NOT_FOUND);
    token=submit(&f);assert(take(&f)==token);
    assert(pum_reply(&f.broker,&f.users,10,1001,token,42,0,21)==PUM_OK);
    assert(pum_reply(&f.broker,&f.users,10,1001,token,99,0,22)==PUM_OK);
    collect(&f,token,PUM_SUCCESS,42);assert(f.broker.live==1);
    assert(pum_reply(&f.broker,&f.users,10,1001,token,99,1,23)==PUM_OK);
    assert(!f.broker.live);
}
static void timeout_cancel_and_late_reply(void)
{
    for(unsigned dispatched=0;dispatched<2;++dispatched) {
        struct fixture f;init(&f);uint64_t token=submit(&f);
        if(dispatched)assert(take(&f)==token);
        pum_tick(&f.broker,&f.users,999);struct PUMResult r={99,99};
        assert(pum_result(&f.broker,&f.users,20,2002,token,0,100,&r)==PUM_PENDING);
        assert(f.broker.now_us==999);
        pum_tick(&f.broker,&f.users,1000);
        assert(pum_reply(&f.broker,&f.users,10,1001,token,123,1,1001)==PUM_NOT_FOUND);
        collect(&f,token,PUM_TIMEOUT,0);assert(!f.broker.live);
        struct PUMessage m=message(&f);m.deadline_us=2000;uint64_t next=0;
        assert(pum_submit(&f.broker,&f.users,&m,1001,&next)==PUM_OK && next!=token);
        assert(pum_reply(&f.broker,&f.users,10,1001,token,999,1,1002)==PUM_NOT_FOUND);
        assert(pum_cancel(&f.broker,21,2002,next)==PUM_DENIED);
        assert(pum_cancel(&f.broker,20,2002,next)==PUM_OK);
        collect(&f,next,PUM_CANCELLED,0);assert(!f.broker.live);
    }
}
static void lifetime_and_generation(void)
{
    for(unsigned dispatched=0;dispatched<2;++dispatched) {
        struct fixture f;init(&f);uint64_t token=submit(&f);uint32_t old=f.window;
        if(dispatched)assert(take(&f)==token);
        assert(pu_release(&f.users,10,old)==PU_OK);
        assert(pu_allocate(&f.users,10,101,1001,1,&f.window)==PU_OK && f.window!=old);
        pum_tick(&f.broker,&f.users,25);
        collect(&f,token,PUM_TARGET_GONE,0);
        assert(pum_reply(&f.broker,&f.users,10,1001,token,8,1,26)==PUM_NOT_FOUND);
        struct PUMessage m=message(&f);m.window=old;uint64_t unchanged=123;
        assert(pum_submit(&f.broker,&f.users,&m,30,&unchanged)==PUM_NOT_FOUND && unchanged==123);
        token=submit(&f);pum_retire_window(&f.broker,f.window);
        collect(&f,token,PUM_TARGET_GONE,0);assert(!f.broker.live);
    }
    struct fixture f;init(&f);uint64_t token=submit(&f);assert(take(&f)==token);
    assert(pum_reply(&f.broker,&f.users,10,1001,token,42,0,22)==PUM_OK);
    pum_retire_window(&f.broker,f.window);
    collect(&f,token,PUM_SUCCESS,42);assert(!f.broker.live);
}
static void endpoint_retirement(void)
{
    for(unsigned dispatch=0;dispatch<2;++dispatch) {
        struct fixture f;init(&f);uint64_t token=submit(&f);
        if(dispatch)assert(take(&f)==token);
        pum_detach(&f.broker,20);assert(!f.broker.live);
        assert(pum_reply(&f.broker,&f.users,10,1001,token,1,1,30)==PUM_NOT_FOUND);
        token=submit(&f);if(dispatch)assert(take(&f)==token);
        pum_detach(&f.broker,10);collect(&f,token,PUM_TARGET_GONE,0);assert(!f.broker.live);
    }
    struct fixture f;init(&f);uint64_t a=submit(&f),b=submit(&f);
    pum_retire_thread(&f.broker,20,2003);assert(f.broker.live==2);
    pum_retire_thread(&f.broker,10,1001);
    collect(&f,a,PUM_TARGET_GONE,0);collect(&f,b,PUM_TARGET_GONE,0);assert(!f.broker.live);
    submit(&f);pum_retire_thread(&f.broker,20,2002);assert(!f.broker.live);
}
static void independent_threads(void)
{
    struct fixture f;init(&f);uint64_t first=submit(&f),second=0,third=0;
    struct PUMessage m=message(&f);m.source_tid=2004;
    assert(pum_submit(&f.broker,&f.users,&m,10,&second)==PUM_OK);
    uint32_t other=0;assert(pu_allocate(&f.users,10,101,1003,1,&other)==PU_OK);
    m.window=other;assert(pum_submit(&f.broker,&f.users,&m,10,&third)==PUM_OK);
    pum_retire_thread(&f.broker,20,2002);assert(f.broker.live==2);
    struct PUMResult result={0};
    assert(pum_result(&f.broker,&f.users,20,2002,first,1,20,&result)==PUM_NOT_FOUND);
    pum_retire_thread(&f.broker,10,1001);
    assert(pum_result(&f.broker,&f.users,20,2004,second,1,20,&result)==PUM_OK);
    assert(result.outcome==PUM_TARGET_GONE && f.broker.live==1);
    uint64_t delivered=0;struct PUMessage received;
    assert(pum_take(&f.broker,&f.users,10,1003,20,&delivered,&received)==PUM_OK && delivered==third);
    assert(pum_reply(&f.broker,&f.users,10,1003,third,17,1,21)==PUM_OK);
    assert(pum_result(&f.broker,&f.users,20,2004,third,1,22,&result)==PUM_OK);
    assert(result.outcome==PUM_SUCCESS && result.value==17 && !f.broker.live);
}
static void fifo_capacity_and_tokens(void)
{
    struct fixture f;init(&f);uint64_t a=submit(&f),b=submit(&f);
    assert(take(&f)==a);
    assert(pum_reply(&f.broker,&f.users,10,1001,a,1,1,21)==PUM_OK);collect(&f,a,PUM_SUCCESS,1);
    uint64_t c=submit(&f);assert(take(&f)==b && take(&f)==c);
    submit(&f);submit(&f);uint64_t unchanged=99;struct PUMessage m=message(&f);
    assert(pum_submit(&f.broker,&f.users,&m,25,&unchanged)==PUM_LIMIT && unchanged==99);
    pum_detach(&f.broker,20);assert(!f.broker.live);
    f.broker.next_token=UINT64_MAX;
    uint64_t last=submit(&f);assert(last==UINT64_MAX && !f.broker.next_token);
    assert(pum_submit(&f.broker,&f.users,&m,25,&unchanged)==PUM_LIMIT && unchanged==99);
    pum_detach(&f.broker,20);assert(!f.broker.live);
}
static void peek_does_not_dispatch(void)
{
    struct fixture f;init(&f);uint64_t token=submit(&f),seen=0;struct PUMessage m={0};
    for(unsigned i=0;i<3;++i) {
        assert(pum_peek(&f.broker,&f.users,10,1001,20,&seen,&m)==PUM_OK && seen==token);
        assert(!f.records[0].dispatched && !f.records[0].receiver_live && f.broker.live==1);
    }
    assert(pum_reply(&f.broker,&f.users,10,1001,token,1,1,21)==PUM_NOT_FOUND);
    pum_tick(&f.broker,&f.users,1000);
    seen=99;m=(struct PUMessage){0};
    assert(pum_peek(&f.broker,&f.users,10,1001,1000,&seen,&m)==PUM_PENDING && seen==99 && !m.window);
    collect(&f,token,PUM_TIMEOUT,0);assert(!f.broker.live);
    init(&f);token=submit(&f);
    assert(pum_peek(&f.broker,&f.users,10,1001,20,&seen,&m)==PUM_OK);
    assert(pum_cancel(&f.broker,20,2002,token)==PUM_OK);
    assert(pum_take(&f.broker,&f.users,10,1001,20,&seen,&m)==PUM_PENDING);
    collect(&f,token,PUM_CANCELLED,0);assert(!f.broker.live);
    token=submit(&f);
    assert(pum_peek(&f.broker,&f.users,10,1001,20,&seen,&m)==PUM_OK && take(&f)==token);
    assert(pum_peek(&f.broker,&f.users,10,1001,20,&seen,&m)==PUM_PENDING);
    assert(pum_reply(&f.broker,&f.users,10,1001,token,42,1,21)==PUM_OK);
    collect(&f,token,PUM_SUCCESS,42);assert(!f.broker.live);
}
static void admission_and_copies(void)
{
    struct fixture f;init(&f);struct PUMessage m=message(&f);uint64_t token=99;
    m.target_client=999;
    assert(pum_submit(&f.broker,&f.users,&m,10,&token)==PUM_DENIED && token==99);
    m.target_client=0;m.target_tid=999;
    assert(pum_submit(&f.broker,&f.users,&m,10,&token)==PUM_DENIED && token==99);
    m.target_tid=0;m.window|=1;
    assert(pum_submit(&f.broker,&f.users,&m,10,&token)==PUM_NOT_FOUND && token==99);
    m.window=f.window;m.wparam=UINT64_MAX;m.lparam=UINT64_C(0x8877665544332211);
    assert(pum_submit(&f.broker,&f.users,&m,10,&token)==PUM_OK);
    m.window=0;m.wparam=m.lparam=0;
    struct PUMessage received={0};uint64_t delivered=0;
    assert(pum_take(&f.broker,&f.users,10,999,20,&delivered,&received)==PUM_PENDING && !delivered && !received.window);
    assert(pum_take(&f.broker,&f.users,10,1001,20,&delivered,&received)==PUM_OK && delivered==token);
    assert(received.window==f.window && received.wparam==UINT64_MAX && received.lparam==UINT64_C(0x8877665544332211));
    pum_detach(&f.broker,20);assert(!f.broker.live);
    uint32_t icon=0;assert(pu_allocate(&f.users,10,101,1001,3,&icon)==PU_OK);
    m=message(&f);m.window=icon;token=99;
    assert(pum_submit(&f.broker,&f.users,&m,20,&token)==PUM_NOT_FOUND && token==99);
}
int main(void)
{
    normal_and_early_reply();timeout_cancel_and_late_reply();lifetime_and_generation();
    endpoint_retirement();independent_threads();fifo_capacity_and_tokens();peek_does_not_dispatch();admission_and_copies();
    puts("PASS USER copied messages ownership=1 reply=1 early=1 timeout=1 cancellation=1 stale=1 detach=1 fifo=1 bounded=1 live=0");
    return 0;
}

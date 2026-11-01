/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "queue-activity.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    struct PUQueueActivities s={0};struct PURegistry users={0};struct PUIdentity ids[8]={0};
    uint32_t window,other;unsigned hung=99;
    assert(pu_init(&users,ids,8));
    assert(pu_allocate(&users,7,11,13,1,&window)==PU_OK);
    assert(pu_allocate(&users,8,12,14,2,&other)==PU_OK);
    assert(puq_hung(&s,&users,window,0,&hung)==PU_NOT_FOUND && hung==99);
    assert(puq_publish(&s,7,13,100,1,100)==PU_OK && s.live==1);
    assert(puq_hung(&s,&users,window,5000100,&hung)==PU_OK && !hung);
    assert(puq_hung(&s,&users,window,5000101,&hung)==PU_OK && hung);
    assert(puq_publish(&s,7,13,100,0,6000000)==PU_OK);
    assert(puq_hung(&s,&users,window,6000000,&hung)==PU_OK && !hung);
    assert(puq_publish(&s,7,13,99,1,6000000)==PU_INVALID);
    assert(puq_publish(&s,7,13,6000001,1,6000000)==PU_INVALID);
    assert(puq_publish(&s,7,13,6000000,2,6000000)==PU_INVALID);
    assert(puq_hung(&s,&users,window,99,&hung)==PU_INVALID);
    assert(puq_hung(&s,&users,other,6000000,&hung)==PU_INVALID);
    assert(puq_publish(&s,8,13,0,1,0)==PU_OK && s.live==2);
    puq_detach(&s,8);assert(s.live==1);
    puq_forget(&s,8,13);assert(s.live==1);
    assert(pu_release(&users,7,window)==PU_OK);
    assert(puq_hung(&s,&users,window,6000000,&hung)==PU_NOT_FOUND);
    puq_detach(&s,7);assert(!s.live);
    for(unsigned i=0;i<PUQ_MAX;++i)assert(puq_publish(&s,1,i+1,0,0,0)==PU_OK);
    assert(puq_publish(&s,1,PUQ_MAX+1,0,0,0)==PU_LIMIT);
    assert(puq_publish(&s,1,1,1,1,1)==PU_OK && s.live==PUQ_MAX);
    puq_detach(&s,1);assert(!s.live);
    assert(puq_publish(&s,2,1,0,0,0)==PU_OK);puq_forget(&s,2,1);assert(!s.live);
    puts("QUEUE_ACTIVITY_OWNERSHIP_THRESHOLD_RETIREMENT_PASS");return 0;
}

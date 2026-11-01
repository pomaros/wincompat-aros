/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "queue-activity.h"
enum PUStatus puq_publish(struct PUQueueActivities *s,uint64_t client,uint32_t tid,
                         uint64_t access,unsigned signaled,uint64_t now)
{
    if(!s || !client || !tid || signaled>1 || now==UINT64_MAX || access>now)return PU_INVALID;
    struct PUQueueActivity *slot=NULL;
    for(size_t i=0;i<PUQ_MAX;++i) {
        struct PUQueueActivity *q=&s->entries[i];
        if(q->client==client && q->tid==tid) {
            if(access<q->access_us)return PU_INVALID;
            q->access_us=access;q->signaled=signaled;return PU_OK;
        }
        if(!q->client && !slot)slot=q;
    }
    if(!slot)return PU_LIMIT;
    *slot=(struct PUQueueActivity){client,access,tid,signaled};++s->live;return PU_OK;
}
enum PUStatus puq_hung(const struct PUQueueActivities *s,const struct PURegistry *users,
                      uint32_t window,uint64_t now,unsigned *hung)
{
    if(!s || !users || !hung || now==UINT64_MAX)return PU_INVALID;
    struct PUIdentity id;enum PUStatus status=pu_query(users,window,&id);
    if(status!=PU_OK)return status;
    if(id.type!=1)return PU_INVALID;
    for(size_t i=0;i<PUQ_MAX;++i) {
        const struct PUQueueActivity *q=&s->entries[i];
        if(q->client!=id.client || q->tid!=id.tid)continue;
        if(now<q->access_us)return PU_INVALID;
        *hung=q->signaled && now-q->access_us>5000000;return PU_OK;
    }
    return PU_NOT_FOUND;
}
void puq_forget(struct PUQueueActivities *s,uint64_t client,uint32_t tid)
{
    if(!s || !client || !tid)return;
    for(size_t i=0;i<PUQ_MAX;++i)if(s->entries[i].client==client && s->entries[i].tid==tid) {
        s->entries[i].client=0;s->entries[i].access_us=0;
        s->entries[i].tid=0;s->entries[i].signaled=0;--s->live;return;
    }
}
void puq_detach(struct PUQueueActivities *s,uint64_t client)
{
    if(!s || !client)return;
    for(size_t i=0;i<PUQ_MAX;++i)if(s->entries[i].client==client)
        puq_forget(s,client,s->entries[i].tid);
}

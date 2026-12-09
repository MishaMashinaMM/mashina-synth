/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze_slots.h"
static int ms_range_overlap(const void *a,size_t an,const void *b,size_t bn)
{
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    if(!an||!bn) return 0;
    return x<=y ? y-x<an : x-y<bn;
}
void ms_slots_init(ms_slots *s) { *s=(ms_slots){0}; }
void ms_slots_cancel(ms_slots *s) { s->busy=0; s->job.active=0; }
void ms_slots_bank(ms_slots *s,ms_pool *p,const ms_bank *b)
{
    ms_slots_cancel(s);
    ms_pool_bank(p,b);
    for(unsigned i=0;i<MS_TRACKS;++i) s->cache[i].valid=0;
}
int ms_slots_unfreeze(ms_slots *s,ms_pool *p,unsigned track)
{
    if(track>=MS_TRACKS || (s->busy && s->track==track)) return 0;
    return ms_pool_patch(p,track,&p->part[track].recipe,0);
}
int ms_slots_activate(ms_slots *s,ms_pool *p,unsigned track)
{
    if(track>=MS_TRACKS || (s->busy && s->track==track)) return 0;
    return ms_pool_patch(p,track,&p->part[track].recipe,&s->cache[track]);
}
int ms_slots_begin(ms_slots *s,ms_pool *p,unsigned track,int16_t *dst,size_t cap,
                   uint32_t frames,unsigned loop,uint32_t lo,uint32_t xf)
{
    if(s->busy||track>=MS_TRACKS||!dst||!frames||frames>UINT32_MAX/2u||frames>cap||
       !p->bank||p->bank->generation!=p->generation) return 0;
    ms_part *t=&p->part[track];
    if(!t->configured||!ms_plan_current(&t->plan)) return 0;
    size_t bytes=(size_t)frames*2u;
    for(unsigned i=0;i<MS_SAMPLE_SLOTS;++i) {
        const ms_pcm_sample *x=&p->bank->slot[i];
        if(ms_pcm_valid(x)&&ms_range_overlap(dst,bytes,x->data,(size_t)x->frames*2u)) return 0;
    }
    for(unsigned i=0;i<MS_TRACKS;++i) {
        if(i==track) continue;
        const ms_cache *c=&s->cache[i];
        if(c->valid&&ms_range_overlap(dst,bytes,c->sample.data,(size_t)c->sample.frames*2u)) return 0;
        c=p->part[i].cache;
        if(c&&c->valid&&ms_range_overlap(dst,bytes,c->sample.data,(size_t)c->sample.frames*2u)) return 0;
        /* Do not overwrite a descriptor borrowed by another track. */
        if(c==&s->cache[track]) return 0;
    }
    if(!ms_freeze_begin(&s->job,&t->plan,dst,cap,frames,loop,lo,xf)) return 0;
    /* Detach the old cache before the first write. Other tracks stay intact.
     * A cancelled render leaves this track editable, not a partial cache. */
    if(!ms_pool_patch(p,track,&t->recipe,0)) { ms_slots_cancel(s); return 0; }
    s->cache[track].valid=0; s->track=(uint8_t)track; s->busy=1;
    return 1;
}
int ms_slots_step(ms_slots *s,ms_pool *p,uint32_t budget)
{
    if(!s->busy) return -1;
    if(p->bank!=s->job.plan.bank||p->generation!=s->job.plan.generation||
       !p->bank||p->bank->generation!=p->generation) { ms_slots_cancel(s); return -1; }
    int rc=ms_freeze_step(&s->job,budget);
    if(rc<0) { ms_slots_cancel(s); return -1; }
    if(!rc) return 0;
    unsigned track=s->track;
    ms_cache *c=&s->cache[track];
    if(!ms_freeze_finish(&s->job,c)||
       !ms_cache_matches(c,&p->part[track].plan)||
       !ms_pool_patch(p,track,&p->part[track].recipe,c)) {
        c->valid=0; ms_slots_cancel(s); return -1;
    }
    ms_slots_cancel(s);
    return 1;
}

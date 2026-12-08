/* SPDX-License-Identifier: GPL-3.0-only */
#include "freeze.h"
int ms_freeze_begin(ms_freeze_job *j,const ms_plan *p,int16_t *dst,size_t cap,
                    uint32_t frames,unsigned loop,uint32_t lo,uint32_t xf)
{
    if(!j) return 0;
    *j=(ms_freeze_job){0};
    if(!ms_plan_current(p)||!dst||!frames||frames>cap||frames>UINT32_MAX/2u ||
       (loop?(lo>=frames||xf>65535u||xf>(frames-lo-1)/2): (lo||xf))) return 0;
    j->plan=*p;
    if(!ms_voice_start(&j->voice,&j->plan,65536,32768)) return 0;
    j->dst=dst; j->frames=frames; j->loop=loop!=0; j->loop_start=lo; j->crossfade=xf; j->active=1;
    return 1;
}
int ms_freeze_step(ms_freeze_job *j,uint32_t budget)
{
    if(!j||!j->active||!ms_plan_current(&j->plan)) {
        if(j) j->active=0;
        return -1;
    }
    ms_pcm_voice *osc[MS_PCM_OSCS];
    for(unsigned i=0;i<j->voice.count;++i) osc[i]=&j->voice.osc[i];
    while(budget && j->done<j->frames) {
        unsigned sounding;
        int32_t x=ms_dry_tick(&j->plan,&j->voice.mod,osc,j->voice.gain,
                              j->voice.count,j->voice.interaction,&sounding);
        j->dst[j->done++]=(int16_t)x; --budget;
    }
    while(budget && j->faded<j->crossfade) {
        uint32_t i=j->faded++, at=j->frames-j->crossfade+i;
        /* Span bounded to 65535 for a 32-bit Q15 numerator. */
        uint32_t w=((i+1)*32768u)/j->crossfade;
        int32_t a=j->dst[at],b=j->dst[j->loop_start+i];
        j->dst[at]=(int16_t)((a*(int32_t)(32768-w)+b*(int32_t)w)/32768);
        --budget;
    }
    return j->done==j->frames && j->faded==j->crossfade;
}
int ms_freeze_finish(ms_freeze_job *j,ms_cache *c)
{
    if(!j||!c||!j->active||!ms_plan_current(&j->plan)||
       j->done!=j->frames||j->faded!=j->crossfade) return 0;
    *c=(ms_cache){0}; c->bank=j->plan.bank; c->generation=j->plan.generation;
    c->recipe=j->plan.recipe;
    c->sample=(ms_pcm_sample){j->dst,j->frames,j->loop_start+j->crossfade,j->loop?j->frames:0};
    c->valid=1; j->active=0;
    return 1;
}

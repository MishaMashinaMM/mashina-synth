/* SPDX-License-Identifier: GPL-3.0-only */
#include "filter_page.h"
#include "pool.h"
#include "freeze.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned absval(int32_t x) {return (unsigned)(x<0?-x:x);}
int main(void)
{
    ms_synth_filter filter;ms_filter_default(&filter);
    assert(ms_filter_set(&filter,0,MS_FILTER_LP)&&ms_filter_get(&filter,0)==MS_FILTER_LP);
    assert(!ms_filter_set(&filter,0,5)&&!ms_filter_set(&filter,3,32769));
    ms_filter_state s={0};
    assert(ms_filter_tick(&s,MS_FILTER_OFF,-12345,0,0,0)==-12345);
    int32_t lo=0,hi=0,bp=0,notch=0;
    ms_filter_state a={0},b={0},c={0},d={0};
    for(unsigned i=0;i<8192;++i) {
        lo=ms_filter_tick(&a,MS_FILTER_LP,12000,8192,0,0);
        hi=ms_filter_tick(&b,MS_FILTER_HP,12000,8192,0,0);
        bp=ms_filter_tick(&c,MS_FILTER_BP,12000,8192,0,0);
        notch=ms_filter_tick(&d,MS_FILTER_NOTCH,12000,8192,0,0);
    }
    assert(lo>11900&&absval(hi)<100&&absval(bp)<100&&notch>11900);
    a=(ms_filter_state){0};b=a;
    uint32_t low_energy=0,high_energy=0;
    for(unsigned i=0;i<8192;++i) {
        int32_t x=(i&1u)?12000:-12000;
        lo=ms_filter_tick(&a,MS_FILTER_LP,x,4096,0,0);
        hi=ms_filter_tick(&b,MS_FILTER_HP,x,4096,0,0);
        if(i>1024) {low_energy+=absval(lo);high_energy+=absval(hi);}
    }
    assert(high_energy>low_energy*8u);
    /* Ringing from an impulse increases with resonance. */
    a=(ms_filter_state){0}; b=a;
    uint32_t damped=0,resonant=0;
    for(unsigned i=0;i<256;++i) {
        int32_t x=i?0:16000;
        damped+=absval(ms_filter_tick(&a,MS_FILTER_BP,x,8192,0,0));
        resonant+=absval(ms_filter_tick(&b,MS_FILTER_BP,x,8192,32768,0));
    }
    assert(resonant>damped);
    uint32_t rng=5;
    for(unsigned mode=MS_FILTER_LP;mode<=MS_FILTER_NOTCH;++mode) {
        s=(ms_filter_state){0};
        for(unsigned i=0;i<65536;++i) {
            rng=rng*1664525u+1013904223u;
            int32_t x=(int32_t)(rng>>16)-32768;
            int32_t y=ms_filter_tick(&s,mode,x,(int32_t)(rng&65535u)-10000,
                 (int32_t)(rng>>15)-20000,(int32_t)(rng>>17));
            assert(y>=-32768&&y<=32767);
        }
    }
    static const int16_t source[]={-22000,15000,30000,-17000,-1000,12000};
    ms_bank bank={0};bank.generation=1;bank.slot[0]=(ms_pcm_sample){source,6,0,6};
    ms_recipe r={0};r.osc[0]=(ms_osc_recipe){1,0,32768,65536};
    r.filter=(ms_synth_filter){8192,20000,5000,MS_FILTER_LP};
    r.routes=3;r.lfo[0]=(ms_lfo){1u<<25,MS_TRI};
    r.env[0]=(ms_mod_env){32,64,256,4096};
    r.route[0]=(ms_route){MS_SOURCE_ENV,MS_MOD_CUTOFF,255,10000};
    r.route[1]=(ms_route){0,MS_MOD_RESONANCE,255,6000};
    r.route[2]=(ms_route){MS_SOURCE_OSC,MS_MOD_DRIVE,255,8000};
    ms_plan p;assert(ms_plan_compile(&p,&bank,&r));
    ms_freeze_job job;ms_cache cache;int16_t frozen[1024];
    assert(ms_freeze_begin(&job,&p,frozen,1024,1024,0,0,0));
    int rc;do {rc=ms_freeze_step(&job,73);}while(!rc);
    assert(rc==1&&ms_freeze_finish(&job,&cache));
    ms_voice v,w;ms_live live={32768,32768,32768,64};
    assert(ms_voice_start(&v,&p,65536,32768)&&ms_voice_start_frozen(&w,&p,&cache,65536,32768));
    for(unsigned i=0;i<1024;++i) assert(ms_voice_next(&v,&live)==ms_voice_next(&w,&live));
    ms_pool pool;ms_pool_init(&pool,24,48);ms_pool_bank(&pool,&bank);
    assert(ms_pool_patch(&pool,0,&r,0)&&ms_pool_patch(&pool,1,&r,&cache));
    pool.part[0].live=pool.part[1].live=(ms_live){32768,10000,32768,64};
    assert(ms_pool_note_on(&pool,0,60,127,65536)&&ms_pool_note_on(&pool,1,60,127,65536));
    int32_t x[128],y[128];
    for(unsigned j=0;j<8;++j) {
        ms_pool_render_track(&pool,0,x,128);ms_pool_render_track(&pool,1,y,128);
        assert(!memcmp(x,y,sizeof x));
    }
    pool.part[1].live.cutoff=2000;
    assert(ms_cache_matches(&cache,&pool.part[1].plan));
    r.filter.resonance=0;assert(ms_plan_compile(&p,&bank,&r)&&!ms_cache_matches(&cache,&p));
    r.filter.mode=MS_FILTER_OFF;assert(ms_plan_compile(&p,&bank,&r)&&!p.route_mask);
    r.filter.mode=MS_FILTER_LP;assert(ms_plan_compile(&p,&bank,&r)&&p.route_mask==7);
    r.routes=0;r.filter.mode=MS_FILTER_BP;assert(ms_plan_compile(&p,&bank,&r));
    assert(!ms_freeze_root(&cache,&p,frozen,1024));
    puts("Resonant multimode filter: DC and high-frequency response, ringing, bounded modulation stress, freeze equality and live cutoff independence passed");
    return 0;
}
